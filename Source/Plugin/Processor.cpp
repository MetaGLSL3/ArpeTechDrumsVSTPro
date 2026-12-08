#include "Plugin/Processor.h"

#include "Core/Sequencer/MidiExport.h"
#include "Plugin/PresetManager.h"
#include "Ui/Editor.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace ATD
{
namespace
{
constexpr int timerRate = 30;
constexpr int loadTimeoutMilliseconds = 2000;
constexpr int outgoingMidiBytes = 16384;
constexpr int firstPatternNote = 60;
constexpr double sentNoteQuarters = 0.125;
constexpr double tailSeconds = 8.0;
constexpr int kitFadeSamplesMargin = 8;
constexpr double meterSeconds = 0.3;
constexpr float loadSmoothing = 0.9f;
constexpr double clockDriftQuarters = 0.125;

int parameterIndex(const juce::AudioProcessor& processor, const juce::String& id)
{
    const auto& parameters = processor.getParameters();
    for (int i = 0; i < parameters.size(); ++i)
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameters[i]))
            if (withId->paramID == id)
                return i;
    return -1;
}
}

juce::AudioProcessor::BusesProperties Processor::makeBuses()
{
    auto buses = BusesProperties().withOutput("Main", juce::AudioChannelSet::stereo(), true);
    for (int i = 1; i <= Engine::auxCount; ++i)
        buses = buses.withOutput("Aux " + juce::String(i), juce::AudioChannelSet::stereo(), false);
    return buses;
}

Processor::Processor()
    : AudioProcessor(makeBuses()),
      state(*this, nullptr, "ArpeTechDrums",
            createParameterLayout(wrapperType == wrapperType_Standalone)),
      values(state)
{
    outgoing.ensureSize(outgoingMidiBytes);
    publishControllers();
    publishSequence();
    samples.request(model.pads);
    markSaved();
}

Processor::~Processor()
{
    stopTimer();
}

void Processor::prepareToPlay(double sampleRate, int)
{
    voices.prepare(static_cast<float>(sampleRate));
    mixer.prepare(static_cast<float>(sampleRate));
    clock.prepare(sampleRate);
    running = false;
    sequencingStopped = false;
    clockSending = false;
    clockFollower.reset();
    receivedSamples = 0;
    samples.start();
    samples.waitUntilIdle(loadTimeoutMilliseconds);
    startTimerHz(timerRate);
}

void Processor::releaseResources()
{
    voices.reset();
    mixer.reset();
    running = false;
    releaseNotesRequested = true;
}

bool Processor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    for (int bus = 1; bus < layouts.outputBuses.size(); ++bus)
    {
        const auto& set = layouts.outputBuses.getReference(bus);
        if (!set.isDisabled() && set != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void Processor::receiveContent(int sampleCount) noexcept
{
    if (oldSequence != nullptr)
        sequences.retire(oldSequence);
    if (oldSequence == nullptr)
        if (auto next = sequences.receive())
        {
            oldSequence = std::move(sequence);
            sequence = std::move(next);
        }

    if (oldKit != nullptr)
    {
        oldKitCountdown -= sampleCount;
        if (oldKitCountdown <= 0)
            samples.kits().retire(oldKit);
    }
    if (oldKit != nullptr)
        return;

    if (auto next = samples.kits().receive())
    {
        for (int pad = 0; pad < Engine::padCount; ++pad)
        {
            const auto index = static_cast<std::size_t>(pad);
            if (kit == nullptr || kit->pads[index][0].sample != next->pads[index][0].sample ||
                kit->pads[index][1].sample != next->pads[index][1].sample)
                voices.releasePad(pad);
        }
        oldKit = std::move(kit);
        kit = std::move(next);
        oldKitCountdown =
            static_cast<int>(Engine::VoiceEngine::chokeFadeSeconds * clock.rate()) + kitFadeSamplesMargin;
    }
}

void Processor::updateEngine() noexcept
{
    constexpr float percent = 0.01f;
    constexpr float milliseconds = 0.001f;

    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        using enum PadParameter;
        Engine::PadSettings settings;
        if (kit != nullptr)
            for (std::size_t layer = 0; layer < settings.layers.size(); ++layer)
            {
                const auto& slot = kit->pads[static_cast<std::size_t>(pad)][layer];
                settings.layers[layer] = {slot.sample.get(), slot.gain, slot.tuneSemitones};
            }
        settings.tuneSemitones = values.get(pad, tune) + values.get(pad, fine) * percent;
        settings.startFraction = values.get(pad, start) * percent;
        settings.reverse = values.isOn(pad, reverse);
        settings.attackSeconds = values.get(pad, attack) * milliseconds;
        settings.holdSeconds = values.get(pad, hold) * milliseconds;
        settings.decaySeconds = values.get(pad, decay) * milliseconds;
        settings.filter = static_cast<Engine::PadFilter>(values.index(pad, filterType));
        settings.cutoff = values.get(pad, cutoff);
        settings.resonance = values.get(pad, resonance);
        settings.drive = values.get(pad, drive) * percent;
        settings.crush = values.get(pad, crush) * percent;
        settings.velocitySensitivity = values.get(pad, velocity) * percent;
        settings.chokeGroup = values.index(pad, choke);
        voices.setPad(pad, settings);

        mixer.setStrip(pad, {values.get(pad, level), values.get(pad, pan) * percent,
                             values.get(pad, delaySend) * percent, values.get(pad, reverbSend) * percent,
                             values.get(pad, rumbleSend) * percent, values.get(pad, duck) * percent,
                             values.index(pad, output), values.isOn(pad, mute), values.isOn(pad, solo)});
    }

    using G = GlobalParameter;
    mixer.setEffects({values.index(G::delayTime), values.get(G::delayFeedback) * percent,
                      values.get(G::reverbSize) * percent, values.get(G::reverbDamping) * percent,
                      values.get(G::rumbleAmount) * percent, values.get(G::rumbleTone),
                      values.get(G::duckRelease) * milliseconds},
                     60.0 * clock.rate() / clock.samplesPerQuarter());
    mixer.setMaster({values.get(G::equaliserLow), values.get(G::equaliserMid), values.get(G::equaliserHigh),
                     values.get(G::compression) * percent, values.get(G::saturation) * percent,
                     values.get(G::master)});
}

Sequencer::Settings Processor::sequencerSettings() const noexcept
{
    return {values.get(GlobalParameter::swing), values.get(GlobalParameter::humanize) * 0.01f,
            values.isOn(GlobalParameter::fill), sequence != nullptr ? sequence->seed : 1};
}

void Processor::updateTransport() noexcept
{
    const auto wasRunning = running;
    auto jumped = false;
    auto synced = false;

    if (!clockFollowing && values.isOn(GlobalParameter::hostSync))
        if (auto* head = getPlayHead())
            if (const auto position = head->getPosition())
            {
                synced = true;
                running = position->getIsPlaying();
                const auto bpm =
                    position->getBpm().orFallback(static_cast<double>(values.get(GlobalParameter::tempo)));
                if (running)
                    jumped = clock.followHost(position->getPpqPosition().orFallback(0.0), bpm);
            }

    if (clockFollowing)
    {
        const auto tempo = clockFollower.tempo();
        clock.setTempo(tempo > 0.0 ? tempo : static_cast<double>(values.get(GlobalParameter::tempo)));
        running = clockFollower.isRunning();
        if (clockFollower.takeStart() || (running && !wasRunning))
        {
            clock.setPosition(clockFollower.quarters());
            jumped = wasRunning;
        }
        else if (running && std::abs(clock.quarters() - clockFollower.quarters()) > clockDriftQuarters)
        {
            clock.setPosition(clockFollower.quarters());
            jumped = true;
        }
    }
    else if (!synced)
    {
        clock.setTempo(values.get(GlobalParameter::tempo));
        running = playRequested.load();
        if (running && !wasRunning)
            clock.setPosition(0.0);
    }
    if (jumped || (running && !wasRunning))
        clockGenerator.locate(clock.quarters());

    if (running != wasRunning)
        sequencer.commitQueued();

    if (wasRunning && !running)
    {
        voices.releaseAll();
        releaseSentNotes(0);
    }
    else if (jumped && wasRunning)
    {
        releaseSentNotes(0);
    }

    const auto selected = values.index(GlobalParameter::pattern);
    if (selected != lastPatternParameter)
    {
        lastPatternParameter = selected;
        changePattern(selected);
    }
}

bool Processor::followClock(const juce::MidiBuffer& input, int sampleCount) noexcept
{
    const auto following = clockInput.load();
    if (following)
        for (const auto metadata : input)
            if (metadata.numBytes == 1)
                clockFollower.receive(metadata.data[0], receivedSamples + metadata.samplePosition, clock.rate());
    receivedSamples += sampleCount;
    if (!following)
        clockFollower.reset();
    return following;
}

void Processor::sendClock(int start, int count) noexcept
{
    const auto active = running && clockOutput.load();
    if (active != clockSending)
    {
        clockSending = active;
        const auto status = active ? Sequencer::clockStart : Sequencer::clockStop;
        outgoing.addEvent(&status, 1, start);
        if (active)
            clockGenerator.locate(clock.quarters());
    }
    if (active)
        clockGenerator.process(clock.quarters(), clock.samplesPerQuarter(), count,
                               [this, start](int offset)
                               {
                                   const auto status = Sequencer::clockTick;
                                   outgoing.addEvent(&status, 1, start + offset);
                               });
}

void Processor::changePattern(int index) noexcept
{
    if (running)
        sequencer.queuePattern(index, clock.quarters(), static_cast<Sequencer::Quantize>(quantizeMode.load()));
    else
        sequencer.selectPattern(index);
}

void Processor::releaseSentNotes(int offset) noexcept
{
    for (int pad = 0; pad < Engine::padCount; ++pad)
        if (noteSamplesLeft[static_cast<std::size_t>(pad)] > 0)
        {
            outgoing.addEvent(juce::MidiMessage::noteOff(1, Engine::firstPadNote + pad), offset);
            noteSamplesLeft[static_cast<std::size_t>(pad)] = 0;
        }
}

void Processor::handleController(int controller, int value) noexcept
{
    const auto armed = learningParameter.exchange(-1);
    if (armed >= 0)
    {
        controllerTargets[static_cast<std::size_t>(controller)] = armed;
        learnedParameter = armed;
        learnedController = controller;
    }
    const auto target = controllerTargets[static_cast<std::size_t>(controller)].load();
    if (target < 0)
        return;

    const auto scope = controllerFifo.write(1);
    if (scope.blockSize1 > 0)
        controllerQueue[static_cast<std::size_t>(scope.startIndex1)] = {target, static_cast<float>(value) / 127.0f};
}

std::size_t Processor::gatherEvents(const juce::MidiBuffer& input, int start, int count, std::size_t total) noexcept
{
    for (const auto metadata : input)
    {
        if (metadata.samplePosition < start || metadata.samplePosition >= start + count || metadata.numBytes < 3)
            continue;
        const auto status = metadata.data[0] & 0xF0;
        const int first = metadata.data[1] & 0x7F;
        const int second = metadata.data[2] & 0x7F;
        if (status == 0xB0)
        {
            handleController(first, second);
        }
        else if (status == 0x90 && second > 0)
        {
            const auto pad = Engine::padForNote(first);
            if (pad >= 0 && total < triggers.size())
                triggers[total++] = {metadata.samplePosition - start, pad, static_cast<float>(second) / 127.0f};
            else if (first >= firstPatternNote && first < firstPatternNote + Sequencer::patternCount)
                changePattern(first - firstPatternNote);
        }
    }
    return total;
}

void Processor::sendNotes(int sequenced, int start, int count) noexcept
{
    const auto length = std::max(1, static_cast<int>(sentNoteQuarters * clock.samplesPerQuarter()));
    const auto noteOff = [this](int pad, int offset)
    { outgoing.addEvent(juce::MidiMessage::noteOff(1, Engine::firstPadNote + pad), offset); };

    if (midiOutputEnabled.load())
        for (int i = 0; i < sequenced; ++i)
        {
            const auto& event = sequencedEvents[static_cast<std::size_t>(i)];
            auto& remaining = noteSamplesLeft[static_cast<std::size_t>(event.track)];
            if (remaining > 0)
                noteOff(event.track, start + std::min(event.offset, remaining - 1));
            outgoing.addEvent(juce::MidiMessage::noteOn(1, Engine::firstPadNote + event.track, event.velocity),
                              start + event.offset);
            remaining = event.offset + length;
        }

    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        auto& remaining = noteSamplesLeft[static_cast<std::size_t>(pad)];
        if (remaining <= 0)
            continue;
        if (remaining <= count)
            noteOff(pad, start + remaining - 1);
        remaining = std::max(0, remaining - count);
    }
}

void Processor::processChunk(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& input, int start, int count,
                             std::size_t previews) noexcept
{
    auto total = gatherEvents(input, start, count, previews);

    auto sequenced = 0;
    if (running && !sequencingStopped && sequence != nullptr)
    {
        sequencer.setSettings(sequencerSettings());
        sequencer.setSongMode(values.isOn(GlobalParameter::songMode));
        sequenced = sequencer.process(sequence->bank, sequence->song, clock, count, sequencedEvents);
        for (int i = 0; i < sequenced && total < triggers.size(); ++i)
        {
            const auto& event = sequencedEvents[static_cast<std::size_t>(i)];
            triggers[total++] = {event.offset, event.track, event.velocity, event.locks};
        }
    }
    std::sort(triggers.begin(), triggers.begin() + static_cast<std::ptrdiff_t>(total),
              [](const Engine::TriggerEvent& first, const Engine::TriggerEvent& second)
              { return std::tie(first.offset, first.pad) < std::tie(second.offset, second.pad); });

    Engine::PadBuffers pads{};
    for (std::size_t pad = 0; pad < pads.size(); ++pad)
    {
        padAudio[pad][0].fill(0.0f);
        padAudio[pad][1].fill(0.0f);
        pads[pad] = {padAudio[pad][0].data(), padAudio[pad][1].data()};
    }
    const std::span<const Engine::TriggerEvent> events{triggers.data(), total};
    for (const auto& event : events)
        ++meters.padHits[static_cast<std::size_t>(event.pad)];
    voices.process(events, pads, count);

    Engine::OutputBuses outputs{};
    auto channel = 0;
    for (int bus = 0; bus < juce::jmin(getBusCount(false), Engine::busCount); ++bus)
    {
        const auto channels = getChannelCountOfBus(false, bus);
        if (channels == 2 && channel + 1 < buffer.getNumChannels())
            outputs[static_cast<std::size_t>(bus)] = {buffer.getWritePointer(channel, start),
                                                      buffer.getWritePointer(channel + 1, start)};
        channel += channels;
    }
    mixer.process(events, pads, outputs, count);

    const auto decay = static_cast<float>(std::exp(-count / (meterSeconds * clock.rate())));
    for (std::size_t pad = 0; pad < pads.size(); ++pad)
    {
        const auto number = static_cast<int>(pad);
        const auto gain = values.isOn(number, PadParameter::mute)
                              ? 0.0f
                              : juce::Decibels::decibelsToGain(values.get(number, PadParameter::level));
        const auto peak = std::max(juce::FloatVectorOperations::findMaximum(pads[pad].left, count),
                                   -juce::FloatVectorOperations::findMinimum(pads[pad].left, count));
        meters.padLevels[pad] = std::max(peak * gain, meters.padLevels[pad] * decay);
    }
    sendNotes(sequenced, start, count);
    sendClock(start, count);
    if (running)
        clock.advance(count);
}

void Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals;
    const auto startTicks = juce::Time::getHighResolutionTicks();
    outgoing.clear();
    receiveContent(buffer.getNumSamples());
    if (releaseNotesRequested.exchange(false))
        releaseSentNotes(0);
    if (panicRequested.exchange(false))
    {
        voices.releaseAll();
        mixer.reset();
        releaseSentNotes(0);
    }
    clockFollowing = followClock(midi, buffer.getNumSamples());
    updateTransport();
    updateEngine();
    auto previews = receiveEdits();

    for (int start = 0; start < buffer.getNumSamples(); start += chunkSize)
    {
        processChunk(buffer, midi, start, juce::jmin(chunkSize, buffer.getNumSamples() - start), previews);
        previews = 0;
    }

    midi.clear();
    midi.addEvents(outgoing, 0, buffer.getNumSamples(), 0);
    voiceCount = voices.activeVoiceCount();
    shownPattern = sequencer.currentPattern();
    publishSnapshot(buffer, startTicks);
}

std::size_t Processor::receiveEdits() noexcept
{
    std::size_t previews = 0;
    for (const auto* command = commands.front(); command != nullptr; command = commands.front())
    {
        if (command->type == EditCommand::Type::previewPad)
        {
            if (command->track >= 0 && command->track < Engine::padCount && previews < triggers.size())
                triggers[previews++] = {0, command->track, command->amount};
        }
        else
        {
            if (sequence == nullptr || command->generation > sequence->generation)
                break;
            if (command->generation == sequence->generation)
                applyEdit(sequence->bank, *command);
        }
        commands.pop();
    }
    return previews;
}

void Processor::publishSnapshot(const juce::AudioBuffer<float>& buffer, juce::int64 startTicks) noexcept
{
    const auto count = buffer.getNumSamples();
    if (count <= 0)
        return;
    const auto decay = static_cast<float>(std::exp(-count / (meterSeconds * clock.rate())));
    for (std::size_t channel = 0; channel < meters.peak.size(); ++channel)
    {
        const auto index = juce::jmin(static_cast<int>(channel), buffer.getNumChannels() - 1);
        meters.peak[channel] = std::max(buffer.getMagnitude(index, 0, count), meters.peak[channel] * decay);
        const auto rms = buffer.getRMSLevel(index, 0, count);
        meters.rms[channel] = std::sqrt(decay * meters.rms[channel] * meters.rms[channel] + (1.0f - decay) * rms * rms);
    }

    meters.playing = running;
    meters.quarters = clock.quarters();
    meters.steps.fill(-1);
    meters.pattern = sequencer.currentPattern();
    if (running && sequence != nullptr)
        meters.pattern = sequencer.playhead(sequence->bank, sequence->song, meters.quarters, meters.steps);
    meters.voices = voices.activeVoiceCount();

    const auto elapsed = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - startTicks);
    const auto load = static_cast<float>(elapsed * clock.rate() / count);
    meters.cpuLoad = loadSmoothing * meters.cpuLoad + (1.0f - loadSmoothing) * load;
    snapshots.write(meters);
}

void Processor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    outgoing.clear();
    releaseSentNotes(0);
    voices.reset();
    mixer.reset();
    buffer.clear();
    midi.clear();
    midi.addEvents(outgoing, 0, buffer.getNumSamples(), 0);
}

void Processor::edit(const EditCommand& command)
{
    auto stamped = command;
    stamped.generation = generation;
    applyEdit(model.sequence->bank, stamped);
    unsentEdits.push_back(stamped);
    flushEdits();
}

bool Processor::previewPad(int pad, float velocity) noexcept
{
    EditCommand command;
    command.type = EditCommand::Type::previewPad;
    command.track = pad;
    command.amount = velocity;
    return commands.push(command);
}

bool Processor::flushEdits() noexcept
{
    while (!unsentEdits.empty() && commands.push(unsentEdits.front()))
        unsentEdits.pop_front();
    return unsentEdits.empty();
}

void Processor::publishSequence()
{
    unsentEdits.clear();
    model.sequence->generation = ++generation;
    sequences.publish(std::make_unique<SequenceData>(*model.sequence));
}

void Processor::publishControllers()
{
    for (std::size_t i = 0; i < controllerTargets.size(); ++i)
        controllerTargets[i] = model.controllers[i].isEmpty() ? -1 : parameterIndex(*this, model.controllers[i]);
}

void Processor::setPattern(int index, const Sequencer::Pattern& pattern)
{
    if (index < 0 || index >= Sequencer::patternCount)
        return;
    model.sequence->bank[static_cast<std::size_t>(index)] = pattern;
    publishSequence();
}

void Processor::setSong(const Sequencer::Song& song)
{
    model.sequence->song = song;
    publishSequence();
}

void Processor::setPadSample(int pad, int layer, const LayerSource& source)
{
    if (pad < 0 || pad >= Engine::padCount || layer < 0 || layer >= Engine::layerCount)
        return;
    model.pads[static_cast<std::size_t>(pad)][static_cast<std::size_t>(layer)] = source;
    samples.request(model.pads);
}

void Processor::setMidiOutput(bool enabled)
{
    model.midiOutput = enabled;
    midiOutputEnabled = enabled;
}

void Processor::learnController(const juce::String& parameter)
{
    learningParameter = parameterIndex(*this, parameter);
}

void Processor::applyPendingControllers()
{
    const auto controller = learnedController.exchange(-1);
    if (controller >= 0)
        if (auto* parameter =
                dynamic_cast<juce::AudioProcessorParameterWithID*>(getParameters()[learnedParameter.load()]))
            model.controllers[static_cast<std::size_t>(controller)] = parameter->paramID;

    const auto scope = controllerFifo.read(controllerFifo.getNumReady());
    scope.forEach(
        [this](int index)
        {
            const auto& change = controllerQueue[static_cast<std::size_t>(index)];
            if (auto* parameter = getParameters()[change.parameter])
                parameter->setValueNotifyingHost(change.value);
        });
}

void Processor::timerCallback()
{
    applyPendingControllers();
    flushEdits();
    sequences.collect();
}

std::vector<std::uint8_t> Processor::exportMidi(bool wholeSong) const
{
    auto settings = sequencerSettings();
    settings.seed = model.sequence->seed;
    return Sequencer::exportMidiFile(model.sequence->bank, model.sequence->song,
                                     {settings, values.get(GlobalParameter::tempo),
                                      values.index(GlobalParameter::pattern), wholeSong});
}

void Processor::getStateInformation(juce::MemoryBlock& destination)
{
    const auto json = sessionToJson(model, state);
    destination.replaceAll(json.toRawUTF8(), json.getNumBytesAsUTF8());
}

void Processor::setStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;
    const auto* text = static_cast<const char*>(data);
    if (!juce::CharPointer_UTF8::isValidString(text, sizeInBytes))
        return;
    Session loaded;
    if (!sessionFromJson(juce::String::fromUTF8(text, sizeInBytes), loaded, state))
        return;

    model = std::move(loaded);
    midiOutputEnabled = model.midiOutput;
    quantizeMode = model.quantize;
    publishControllers();
    publishSequence();
    samples.request(model.pads);
    ++revision;
}

bool Processor::loadPreset(const juce::String& json, PresetScope scope)
{
    Session loaded;
    const auto accepts = [scope](const juce::String& parameter) { return presetAppliesTo(parameter, scope); };
    if (!sessionFromJson(json, loaded, state, accepts))
        return false;

    if (scope != PresetScope::patternOnly)
    {
        model.pads = loaded.pads;
        samples.request(model.pads);
    }
    if (scope != PresetScope::soundOnly)
    {
        model.sequence = std::move(loaded.sequence);
        publishSequence();
    }
    ++revision;
    if (scope == PresetScope::everything)
        markSaved();
    else
        markUnsaved();
    return true;
}

juce::String Processor::fingerprint() const
{
    auto root = juce::JSON::parse(sessionToJson(model, state));
    auto* object = root.getDynamicObject();
    if (object == nullptr)
        return {};
    for (const auto* local : {"midiOutput", "quantize", "interfaceScale", "controllers", "lockedPads"})
        object->removeProperty(local);
    if (auto* parameters = root["parameters"].getDynamicObject())
        for (const auto parameter : {GlobalParameter::pattern, GlobalParameter::hostSync, GlobalParameter::fill})
            parameters->removeProperty(parameterId(parameter));
    return juce::JSON::toString(root, true);
}

PresetManager& Processor::presets()
{
    if (presetManager == nullptr)
        usePresetDirectories(PresetManager::defaultFactoryDirectory(), PresetManager::defaultUserDirectory());
    return *presetManager;
}

void Processor::usePresetDirectories(const juce::File& factory, const juce::File& user)
{
    presetManager = std::make_unique<PresetManager>(*this, factory, user);
}

void Processor::setKit(const PadSources& pads)
{
    model.pads = pads;
    samples.request(model.pads);
}

void Processor::setPadLock(int pad, bool locked) noexcept
{
    if (pad < 0 || pad >= Engine::padCount)
        return;
    const auto bit = 1U << static_cast<unsigned>(pad);
    model.lockedPads = locked ? model.lockedPads | bit : model.lockedPads & ~bit;
}

juce::AudioProcessorEditor* Processor::createEditor()
{
    return new Editor(*this);
}

bool Processor::hasEditor() const
{
    return true;
}

const juce::String Processor::getName() const
{
    return JucePlugin_Name;
}

bool Processor::acceptsMidi() const
{
    return true;
}

bool Processor::producesMidi() const
{
    return true;
}

double Processor::getTailLengthSeconds() const
{
    return tailSeconds;
}

int Processor::getNumPrograms()
{
    return 1;
}

int Processor::getCurrentProgram()
{
    return 0;
}

void Processor::setCurrentProgram(int)
{
}

const juce::String Processor::getProgramName(int)
{
    return "Default";
}

void Processor::changeProgramName(int, const juce::String&)
{
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ATD::Processor();
}
