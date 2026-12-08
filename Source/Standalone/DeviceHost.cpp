#include "Standalone/DeviceHost.h"

namespace ATD
{
namespace
{
constexpr int midiBytes = 16384;
constexpr int senderStopMilliseconds = 1000;
constexpr int allNotesOff = 123;
constexpr auto devicesKey = "audioDevices";
constexpr auto sessionKey = "session";
constexpr auto unsavedKey = "unsavedChanges";
constexpr auto clockInputKey = "clockInput";
constexpr auto clockOutputKey = "clockOutput";

std::unique_ptr<Processor> createInstrument()
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    auto result = std::make_unique<Processor>();
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    return result;
}
}

void OrderedDeviceManager::createAudioDeviceTypes(juce::OwnedArray<juce::AudioIODeviceType>& types)
{
    juce::AudioDeviceManager::createAudioDeviceTypes(types);
    for (int i = 0; i < types.size(); ++i)
        if (types[i]->getTypeName() == "ASIO")
        {
            types[i]->scanForDevices();
            if (!types[i]->getDeviceNames().isEmpty())
                types.move(i, 0);
            return;
        }
}

MidiSender::MidiSender() : juce::Thread("ATD MIDI output")
{
}

MidiSender::~MidiSender()
{
    stop();
}

void MidiSender::start(juce::MidiOutput* target)
{
    stop();
    output = target;
    fifo.reset();
    if (output != nullptr)
        startThread(juce::Thread::Priority::highest);
}

void MidiSender::stop()
{
    stopThread(senderStopMilliseconds);
    silence();
    output = nullptr;
}

void MidiSender::silence()
{
    if (output == nullptr)
        return;
    output->sendMessageNow(juce::MidiMessage::controllerEvent(1, allNotesOff, 0));
    output->sendMessageNow(juce::MidiMessage::midiStop());
}

void MidiSender::queue(const juce::MidiBuffer& messages, double sampleRate) noexcept
{
    if (output == nullptr)
        return;
    const auto now = juce::Time::getMillisecondCounterHiRes();
    for (const auto metadata : messages)
    {
        if (metadata.numBytes > 3)
            continue;
        const auto scope = fifo.write(1);
        if (scope.blockSize1 == 0)
            return;
        auto& slot = pending[static_cast<std::size_t>(scope.startIndex1)];
        std::copy_n(metadata.data, metadata.numBytes, slot.data.begin());
        slot.size = metadata.numBytes;
        slot.due = now + 1000.0 * metadata.samplePosition / sampleRate;
    }
}

void MidiSender::run()
{
    while (!threadShouldExit())
    {
        int start1 = 0;
        int size1 = 0;
        int start2 = 0;
        int size2 = 0;
        fifo.prepareToRead(1, start1, size1, start2, size2);
        if (size1 > 0 && pending[static_cast<std::size_t>(start1)].due <= juce::Time::getMillisecondCounterHiRes())
        {
            const auto& slot = pending[static_cast<std::size_t>(start1)];
            output->sendMessageNow(juce::MidiMessage{slot.data.data(), slot.size});
            fifo.finishedRead(1);
            continue;
        }
        wait(1);
    }
}

DeviceHost::DeviceHost() : instrument(createInstrument())
{
    instrument->setConfirmsDiscard(true);
    midi.ensureSize(midiBytes);
    collector.reset(rate);
}

DeviceHost::~DeviceHost()
{
    close();
}

void DeviceHost::open(const juce::XmlElement* savedDevices)
{
    close();
    manager.initialise(0, standaloneOutputChannels, savedDevices, true);
    if (manager.getCurrentAudioDevice() == nullptr)
        fallBackToWindowsAudio();
    manager.addMidiInputDeviceCallback({}, this);
    manager.addAudioCallback(this);
    manager.addChangeListener(this);
    opened = true;
}

void DeviceHost::close()
{
    if (!opened)
        return;
    opened = false;
    cancelPendingUpdate();
    manager.removeChangeListener(this);
    manager.removeAudioCallback(this);
    manager.removeMidiInputDeviceCallback({}, this);
    manager.closeAudioDevice();
}

void DeviceHost::fallBackToWindowsAudio()
{
    for (const auto* type : {"Windows Audio", "DirectSound"})
    {
        manager.setCurrentAudioDeviceType(type, true);
        manager.initialiseWithDefaultDevices(0, 2);
        if (manager.getCurrentAudioDevice() != nullptr)
            return;
    }
}

void DeviceHost::restore(juce::PropertiesFile& settings)
{
    juce::MemoryBlock state;
    if (state.fromBase64Encoding(settings.getValue(sessionKey)) && state.getSize() > 0)
    {
        instrument->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        if (settings.getBoolValue(unsavedKey))
            instrument->markUnsaved();
        else
            instrument->markSaved();
    }
    instrument->setClockInput(settings.getBoolValue(clockInputKey));
    instrument->setClockOutput(settings.getBoolValue(clockOutputKey));
    open(settings.getXmlValue(devicesKey).get());
}

void DeviceHost::store(juce::PropertiesFile& settings)
{
    juce::MemoryBlock state;
    instrument->getStateInformation(state);
    settings.setValue(sessionKey, state.toBase64Encoding());
    settings.setValue(unsavedKey, instrument->hasUnsavedChanges());
    settings.setValue(clockInputKey, instrument->followsClock());
    settings.setValue(clockOutputKey, instrument->sendsClock());
    if (const auto xml = manager.createStateXml())
        settings.setValue(devicesKey, xml.get());
    settings.saveIfNeeded();
}

void DeviceHost::prepare(double sampleRate, int blockSize, int outputPairs)
{
    instrument->releaseResources();
    auto layout = instrument->getBusesLayout();
    for (int bus = 1; bus < layout.outputBuses.size(); ++bus)
        layout.outputBuses.getReference(bus) =
            bus < outputPairs ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled();
    instrument->setBusesLayout(layout);
    rate = sampleRate;
    instrument->setRateAndBufferSizeDetails(sampleRate, blockSize);
    instrument->prepareToPlay(sampleRate, blockSize);
    buffer.setSize(instrument->getTotalNumOutputChannels(), juce::jmax(1, blockSize));
    collector.reset(sampleRate);
}

void DeviceHost::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    const auto channels = device->getActiveOutputChannels().countNumberOfSetBits();
    prepare(device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples(), juce::jmax(1, channels / 2));
    sender.start(manager.getDefaultMidiOutput());
}

void DeviceHost::audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs, int outputCount,
                                                  int sampleCount, const juce::AudioIODeviceCallbackContext&)
{
    for (int channel = 0; channel < outputCount; ++channel)
        if (outputs[channel] != nullptr)
            juce::FloatVectorOperations::clear(outputs[channel], sampleCount);
    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() < 2)
        return;

    for (int start = 0; start < sampleCount; start += buffer.getNumSamples())
    {
        const auto count = juce::jmin(buffer.getNumSamples(), sampleCount - start);
        juce::AudioBuffer<float> view(buffer.getArrayOfWritePointers(), buffer.getNumChannels(), count);
        view.clear();
        midi.clear();
        collector.removeNextBlockOfMessages(midi, count);
        instrument->processBlock(view, midi);
        sender.queue(midi, rate);

        if (outputCount == 1 && outputs[0] != nullptr)
        {
            juce::FloatVectorOperations::addWithMultiply(outputs[0] + start, view.getReadPointer(0), 0.5f, count);
            juce::FloatVectorOperations::addWithMultiply(outputs[0] + start, view.getReadPointer(1), 0.5f, count);
            continue;
        }
        for (int channel = 0; channel < juce::jmin(outputCount, view.getNumChannels()); ++channel)
            if (outputs[channel] != nullptr)
                juce::FloatVectorOperations::copy(outputs[channel] + start, view.getReadPointer(channel), count);
    }
}

void DeviceHost::audioDeviceStopped()
{
    sender.stop();
    instrument->releaseResources();
}

void DeviceHost::audioDeviceError(const juce::String&)
{
    triggerAsyncUpdate();
}

void DeviceHost::handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message)
{
    collector.addMessageToQueue(message);
}

void DeviceHost::changeListenerCallback(juce::ChangeBroadcaster*)
{
    if (manager.getCurrentAudioDevice() == nullptr)
        triggerAsyncUpdate();
}

void DeviceHost::handleAsyncUpdate()
{
    if (auto* device = manager.getCurrentAudioDevice(); device != nullptr && device->isOpen())
        return;
    manager.closeAudioDevice();
    fallBackToWindowsAudio();
}
}
