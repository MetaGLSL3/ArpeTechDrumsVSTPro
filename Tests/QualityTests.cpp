#include "AllocationGuard.h"
#include "Plugin/Processor.h"

#include <catch2/catch_test_macros.hpp>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>

#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <random>
#include <thread>
#include <vector>

using namespace ATD;

namespace
{
constexpr double standardRate = 48000.0;
constexpr int standardBlock = 128;
constexpr int largestBlock = 2048;
constexpr int midiCapacity = 65536;
constexpr int loadTimeout = 10000;
constexpr int stereo = 2;

class TestPlayHead final : public juce::AudioPlayHead
{
public:
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying(playing);
        info.setBpm(bpm);
        info.setPpqPosition(quarters);
        return info;
    }

    void advance(int samples, double sampleRate) noexcept
    {
        if (playing)
            quarters += samples * bpm / (60.0 * sampleRate);
    }

    bool playing{true};
    double bpm{138.0};
    double quarters{};
};

juce::Array<juce::File> presetFiles()
{
    auto files = juce::File{ATD_TEST_PRESET_DIR}.findChildFiles(juce::File::findFiles, true, "*.preset");
    files.sort();
    return files;
}

void useTestContent(Processor& processor)
{
    processor.library().setContentDirectory(juce::File{ATD_TEST_CONTENT_DIR});
}

void prepare(Processor& processor, double sampleRate, int blockSize)
{
    processor.setRateAndBufferSizeDetails(sampleRate, blockSize);
    processor.prepareToPlay(sampleRate, blockSize);
    REQUIRE(processor.library().waitUntilIdle(loadTimeout));
}

void set(Processor& processor, const juce::String& id, float value)
{
    auto* parameter = processor.parameters().getParameter(id);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

void randomise(Processor& processor, std::mt19937& random)
{
    const auto& parameters = processor.getParameters();
    auto* parameter = parameters[static_cast<int>(random() % static_cast<unsigned>(parameters.size()))];
    parameter->setValueNotifyingHost(std::uniform_real_distribution<float>{0.0f, 1.0f}(random));
}

void addRandomMidi(juce::MidiBuffer& midi, std::mt19937& random, int samples)
{
    const auto events = static_cast<int>(random() % 5);
    for (int i = 0; i < events; ++i)
    {
        const auto offset = static_cast<int>(random() % static_cast<unsigned>(samples));
        const auto note = static_cast<int>(random() % 80);
        switch (random() % 4)
        {
        case 0:
            midi.addEvent(juce::MidiMessage::controllerEvent(1, note, static_cast<int>(random() % 128)), offset);
            break;
        case 1:
            midi.addEvent(juce::MidiMessage::midiClock(), offset);
            break;
        case 2:
            midi.addEvent(juce::MidiMessage::midiStart(), offset);
            break;
        default:
            midi.addEvent(juce::MidiMessage::noteOn(1, Engine::firstPadNote + note % 40, 0.8f), offset);
        }
    }
}

int threadCount()
{
    const auto snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    REQUIRE(snapshot != INVALID_HANDLE_VALUE);
    THREADENTRY32 entry{};
    entry.dwSize = sizeof(entry);
    auto count = 0;
    for (auto found = Thread32First(snapshot, &entry); found != 0; found = Thread32Next(snapshot, &entry))
        count += entry.th32OwnerProcessID == GetCurrentProcessId() ? 1 : 0;
    CloseHandle(snapshot);
    return count;
}

std::uint64_t writeOperations()
{
    IO_COUNTERS counters{};
    REQUIRE(GetProcessIoCounters(GetCurrentProcess(), &counters) != 0);
    return counters.WriteOperationCount;
}

std::vector<float> renderPreset(const juce::File& preset, bool offline)
{
    constexpr int blocks = 1500;
    Processor processor;
    useTestContent(processor);
    REQUIRE(processor.loadPreset(preset.loadFileAsString(), PresetScope::everything));
    set(processor, parameterId(GlobalParameter::hostSync), 0.0f);
    set(processor, parameterId(GlobalParameter::humanize), 60.0f);
    processor.setNonRealtime(offline);
    prepare(processor, standardRate, standardBlock);
    processor.setPlaying(true);

    juce::AudioBuffer<float> buffer{stereo, standardBlock};
    juce::MidiBuffer midi;
    std::vector<float> rendered;
    rendered.reserve(static_cast<std::size_t>(blocks * standardBlock * stereo));
    for (int block = 0; block < blocks; ++block)
    {
        midi.clear();
        processor.processBlock(buffer, midi);
        for (int channel = 0; channel < stereo; ++channel)
            rendered.insert(rendered.end(), buffer.getReadPointer(channel),
                            buffer.getReadPointer(channel) + standardBlock);
    }
    return rendered;
}
}

TEST_CASE("the allocation guard sees heap operations", "[realtime]")
{
    if (!Testing::allocationGuardAvailable())
        SKIP("the allocator belongs to the sanitizer");
    const auto before = Testing::guardedOperations();
    {
        const Testing::AllocationGuard guard;
        ::operator delete(::operator new(32));
    }
    REQUIRE(Testing::guardedOperations() - before == 2);
}

TEST_CASE("processBlock never allocates across random calls and preset changes", "[realtime]")
{
    if (!Testing::allocationGuardAvailable())
        SKIP("the allocator belongs to the sanitizer");
    constexpr int calls = 20000;
    constexpr int callsPerPreset = 200;
    constexpr int callsPerPause = 50;

    juce::ScopedJuceInitialiser_GUI runtime;
    Processor processor;
    useTestContent(processor);
    TestPlayHead head;
    processor.setPlayHead(&head);
    prepare(processor, standardRate, largestBlock);
    processor.setMidiOutput(true);

    const auto presets = presetFiles();
    REQUIRE(presets.size() == 100);

    std::mt19937 random{20260101};
    juce::AudioBuffer<float> storage{stereo, largestBlock};
    juce::MidiBuffer midi;
    midi.ensureSize(midiCapacity);
    const auto before = Testing::guardedOperations();

    for (int call = 0; call < calls; ++call)
    {
        if (call % callsPerPreset == 0)
        {
            const auto& preset = presets[(call / callsPerPreset) % presets.size()];
            const auto scope = static_cast<PresetScope>(random() % 3);
            REQUIRE(processor.loadPreset(preset.loadFileAsString(), scope));
        }
        if (call % callsPerPause == 0)
            juce::Thread::sleep(1);
        randomise(processor, random);
        if (random() % 16 == 0)
            processor.previewPad(static_cast<int>(random() % Engine::padCount), 1.0f);
        if (random() % 32 == 0)
        {
            EditCommand command;
            command.type = static_cast<EditCommand::Type>(random() %
                                                       static_cast<unsigned>(EditCommand::Type::previewPad));
            command.value.on = random() % 2 == 0;
            command.hits = static_cast<int>(random() % 16);
            command.seed = random();
            command.pattern = static_cast<int>(random() % 4);
            command.track = static_cast<int>(random() % Engine::padCount);
            command.step = static_cast<int>(random() % 16);
            processor.edit(command);
        }
        if (random() % 500 == 0)
            processor.panic();
        if (random() % 200 == 0)
        {
            head.playing = !head.playing;
            head.quarters = static_cast<double>(random() % 256);
        }
        processor.setClockOutput(call % 3000 < 1500);
        processor.setClockInput(call % 5000 > 4000);
        processor.setPlaying(call % 700 < 600);

        const auto samples = 1 + static_cast<int>(random() % largestBlock);
        juce::AudioBuffer<float> buffer(storage.getArrayOfWritePointers(), stereo, samples);
        midi.clear();
        addRandomMidi(midi, random, samples);
        {
            const Testing::AllocationGuard guard;
            processor.processBlock(buffer, midi);
        }
        head.advance(samples, standardRate);
    }

    REQUIRE(Testing::guardedOperations() - before == 0);
}

TEST_CASE("64 voices with all effects stay under 25 percent of real time", "[benchmark]")
{
#if !defined(NDEBUG)
    SKIP("timing is only meaningful in optimised builds");
#endif
    constexpr int warmUpBlocks = 1000;
    constexpr int measuredBlocks = 4000;
    constexpr int blocksPerRetrigger = 94;
    constexpr int notesPerPad = 4;
    constexpr int crashPad = 13;
    constexpr double budget = 0.25;
    constexpr int attempts = 3;

    juce::ScopedJuceInitialiser_GUI runtime;
    Processor processor;
    useTestContent(processor);
    PadSources pads{};
    for (auto& pad : pads)
        pad[0] = processor.session().pads[crashPad][0];
    processor.setKit(pads);
    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        using enum PadParameter;
        for (const auto parameter : {delaySend, reverbSend, rumbleSend, duck})
            set(processor, parameterId(pad, parameter), 60.0f);
        set(processor, parameterId(pad, choke), 0.0f);
        set(processor, parameterId(pad, decay), 4000.0f);
        set(processor, parameterId(pad, filterType), 1.0f);
        set(processor, parameterId(pad, drive), 40.0f);
        set(processor, parameterId(pad, crush), 20.0f);
    }
    using G = GlobalParameter;
    set(processor, parameterId(G::equaliserLow), 3.0f);
    set(processor, parameterId(G::equaliserMid), -3.0f);
    set(processor, parameterId(G::equaliserHigh), 3.0f);
    set(processor, parameterId(G::compression), 70.0f);
    set(processor, parameterId(G::saturation), 50.0f);
    set(processor, parameterId(G::rumbleAmount), 60.0f);
    prepare(processor, standardRate, standardBlock);

    juce::AudioBuffer<float> buffer{stereo, standardBlock};
    juce::MidiBuffer midi;
    midi.ensureSize(midiCapacity);
    auto fewestVoices = Engine::VoiceEngine::maximumVoices;
    auto render = [&](int blocks, bool observe)
    {
        for (int block = 0; block < blocks; ++block)
        {
            midi.clear();
            if (block % blocksPerRetrigger == 0)
                for (int note = 0; note < notesPerPad * Engine::padCount; ++note)
                    midi.addEvent(juce::MidiMessage::noteOn(1, Engine::firstPadNote + note % Engine::padCount, 1.0f), 0);
            processor.processBlock(buffer, midi);
            if (observe)
                fewestVoices = std::min(fewestVoices, processor.activeVoiceCount());
        }
    };

    render(warmUpBlocks, false);
    auto best = 1.0;
    for (int attempt = 0; attempt < attempts; ++attempt)
    {
        const auto start = juce::Time::getHighResolutionTicks();
        render(measuredBlocks, true);
        const auto elapsed = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
        best = std::min(best, elapsed / (measuredBlocks * standardBlock / standardRate));
    }

    WARN("load " << best * 100.0 << " percent with at least " << fewestVoices << " voices");
    REQUIRE(fewestVoices == Engine::VoiceEngine::maximumVoices);
    REQUIRE(best < budget);
}

TEST_CASE("constructing the processor shows no dialog, writes nothing and starts no thread", "[host]")
{
    juce::ScopedJuceInitialiser_GUI runtime;
    const Processor warmUp;
    juce::Thread::sleep(200);

    const auto threads = threadCount();
    const auto writes = writeOperations();
    const auto processor = std::make_unique<Processor>();
    const auto writesAfter = writeOperations();
    const auto threadsAfter = threadCount();

    REQUIRE(writesAfter == writes);
    REQUIRE(threadsAfter <= threads);
    REQUIRE(juce::TopLevelWindow::getNumTopLevelWindows() == 0);
    REQUIRE(juce::Desktop::getInstance().getNumComponents() == 0);
    REQUIRE(processor->getActiveEditor() == nullptr);
}

TEST_CASE("repeated prepare and release survive every sample rate without an editor", "[host]")
{
    juce::ScopedJuceInitialiser_GUI runtime;
    Processor processor;
    useTestContent(processor);
    juce::MidiBuffer midi;
    for (int cycle = 0; cycle < 3; ++cycle)
        for (const auto rate : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0})
        {
            prepare(processor, rate, 512);
            juce::AudioBuffer<float> buffer{stereo, 512};
            processor.setPlaying(true);
            set(processor, parameterId(GlobalParameter::hostSync), 0.0f);
            auto peak = 0.0f;
            for (int block = 0; block < 100; ++block)
            {
                midi.clear();
                midi.addEvent(juce::MidiMessage::noteOn(1, Engine::firstPadNote, 1.0f), 0);
                processor.processBlock(buffer, midi);
                peak = std::max(peak, buffer.getMagnitude(0, 512));
            }
            REQUIRE(std::isfinite(peak));
            REQUIRE(peak > 0.01f);
            processor.releaseResources();
            processor.releaseResources();
        }
}

TEST_CASE("eight instances play at the same time", "[host]")
{
    constexpr int instances = 8;
    juce::ScopedJuceInitialiser_GUI runtime;
    std::array<std::unique_ptr<Processor>, instances> processors;
    for (auto& processor : processors)
    {
        processor = std::make_unique<Processor>();
        useTestContent(*processor);
        set(*processor, parameterId(GlobalParameter::hostSync), 0.0f);
        prepare(*processor, standardRate, standardBlock);
        processor->setPlaying(true);
    }

    std::array<float, instances> peaks{};
    std::vector<std::thread> workers;
    for (std::size_t i = 0; i < instances; ++i)
        workers.emplace_back(
            [&, i]
            {
                juce::AudioBuffer<float> buffer{stereo, standardBlock};
                juce::MidiBuffer midi;
                for (int block = 0; block < 2000; ++block)
                {
                    midi.clear();
                    midi.addEvent(juce::MidiMessage::noteOn(1, Engine::firstPadNote, 1.0f), 0);
                    processors[i]->processBlock(buffer, midi);
                    peaks[i] = std::max(peaks[i], buffer.getMagnitude(0, standardBlock));
                }
            });
    for (auto& worker : workers)
        worker.join();

    for (const auto peak : peaks)
    {
        REQUIRE(peak > 0.01f);
        REQUIRE(peak == peaks.front());
    }
}

TEST_CASE("offline and real-time renders are identical", "[host]")
{
    juce::ScopedJuceInitialiser_GUI runtime;
    const auto presets = presetFiles();
    for (int index = 0; index < presets.size(); index += 20)
    {
        const auto realtime = renderPreset(presets[index], false);
        const auto offline = renderPreset(presets[index], true);
        REQUIRE(realtime.size() == offline.size());
        REQUIRE(std::memcmp(realtime.data(), offline.data(), realtime.size() * sizeof(float)) == 0);
    }
}
