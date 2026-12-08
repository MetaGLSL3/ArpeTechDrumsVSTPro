#include "Core/Sequencer/MidiClock.h"
#include "Plugin/PresetManager.h"
#include "Standalone/StandalonePanel.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>

using namespace ATD;

namespace
{
struct Rig
{
    juce::ScopedJuceInitialiser_GUI juceRuntime;
    juce::File directory = juce::File::createTempFile("standalone");
    std::unique_ptr<DeviceHost> host;

    Rig()
    {
        directory.createDirectory();
        recreate();
    }

    ~Rig()
    {
        host.reset();
        directory.deleteRecursively();
    }

    void recreate()
    {
        host.reset();
        host = std::make_unique<DeviceHost>();
        processor().library().setContentDirectory(juce::File{ATD_TEST_CONTENT_DIR});
        processor().usePresetDirectories(juce::File{ATD_TEST_PRESET_DIR}, directory.getChildFile("user"));
    }

    Processor& processor() { return host->processor(); }

    void set(const juce::String& id, float value)
    {
        auto* parameter = processor().parameters().getParameter(id);
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    }

    float value(const juce::String& id)
    {
        auto* parameter = processor().parameters().getParameter(id);
        return parameter->convertFrom0to1(parameter->getValue());
    }
};

struct ClockCount
{
    int ticks{};
    int starts{};
    int stops{};
};

ClockCount runClock(Processor& processor, int blockSize, int samples)
{
    juce::AudioBuffer<float> buffer{processor.getTotalNumOutputChannels(), blockSize};
    juce::MidiBuffer midi;
    ClockCount count;
    for (int position = 0; position < samples; position += blockSize)
    {
        midi.clear();
        juce::AudioBuffer<float> view(buffer.getArrayOfWritePointers(), buffer.getNumChannels(),
                                      std::min(blockSize, samples - position));
        processor.processBlock(view, midi);
        for (const auto metadata : midi)
        {
            count.ticks += metadata.data[0] == Sequencer::clockTick ? 1 : 0;
            count.starts += metadata.data[0] == Sequencer::clockStart ? 1 : 0;
            count.stops += metadata.data[0] == Sequencer::clockStop ? 1 : 0;
        }
    }
    return count;
}
}

TEST_CASE("the standalone owns its transport with host sync off", "[standalone]")
{
    Rig rig;
    REQUIRE(rig.processor().wrapperType == juce::AudioProcessor::wrapperType_Standalone);
    REQUIRE(rig.value("hostsync") == 0.0f);
}

TEST_CASE("ASIO is a listed device type and the host starts without a driver", "[standalone]")
{
    Rig rig;
    rig.host->open(nullptr);
    juce::StringArray names;
    for (auto* type : rig.host->devices().getAvailableDeviceTypes())
        names.add(type->getTypeName());
    REQUIRE(names.contains("ASIO"));
    REQUIRE(names.contains("DirectSound"));
    REQUIRE(names.contains("Windows Audio"));

    auto* asio = rig.host->devices().getAvailableDeviceTypes()[names.indexOf("ASIO")];
    asio->scanForDevices();
    if (asio->getDeviceNames().isEmpty())
        REQUIRE(names[0] != "ASIO");
    else
        REQUIRE(names[0] == "ASIO");
    rig.host->close();
}

TEST_CASE("output pairs enable the matching buses and a rate change releases voices", "[standalone]")
{
    Rig rig;
    rig.host->prepare(48000.0, 256, 3);
    REQUIRE(rig.processor().getTotalNumOutputChannels() == 6);
    rig.processor().library().waitUntilIdle(10000);
    rig.set("p01_output", 2.0f);

    std::array<std::array<float, 256>, 8> data{};
    std::array<float*, 8> outputs{};
    for (std::size_t i = 0; i < data.size(); ++i)
        outputs[i] = data[i].data();
    REQUIRE(rig.processor().previewPad(0, 1.0f));
    auto first = 0.0f;
    auto third = 0.0f;
    for (int block = 0; block < 10; ++block)
    {
        rig.host->audioDeviceIOCallbackWithContext(nullptr, 0, outputs.data(), 8, 256, {});
        first = std::max(first, juce::FloatVectorOperations::findMaximum(data[0].data(), 256));
        third = std::max(third, juce::FloatVectorOperations::findMaximum(data[4].data(), 256));
        REQUIRE(juce::FloatVectorOperations::findMaximum(data[6].data(), 256) == 0.0f);
    }
    REQUIRE(third > 0.1f);
    REQUIRE(first < third);
    REQUIRE(rig.processor().activeVoiceCount() > 0);

    rig.host->prepare(44100.0, 128, 1);
    rig.host->audioDeviceIOCallbackWithContext(nullptr, 0, outputs.data(), 2, 128, {});
    REQUIRE(rig.processor().getTotalNumOutputChannels() == 2);
    REQUIRE(rig.processor().activeVoiceCount() == 0);
}

TEST_CASE("MIDI clock at 120 BPM emits 48 ticks per second at any block size", "[standalone]")
{
    for (const int blockSize : {1, 64, 441, 2048})
    {
        Rig rig;
        rig.set("tempo", 120.0f);
        rig.processor().prepareToPlay(48000.0, blockSize);
        rig.processor().setClockOutput(true);
        rig.processor().setPlaying(true);
        const auto count = runClock(rig.processor(), blockSize, 96000);
        INFO(blockSize);
        REQUIRE(count.ticks == 96);
        REQUIRE(count.starts == 1);

        rig.processor().setPlaying(false);
        const auto stopped = runClock(rig.processor(), blockSize, 4096);
        REQUIRE(stopped.stops == 1);
        REQUIRE(stopped.ticks == 0);
    }
}

TEST_CASE("incoming MIDI clock drives start, tempo and stop", "[standalone]")
{
    Rig rig;
    constexpr int blockSize = 100;
    rig.processor().prepareToPlay(48000.0, blockSize);
    rig.processor().setClockInput(true);

    juce::AudioBuffer<float> buffer{rig.processor().getTotalNumOutputChannels(), blockSize};
    juce::MidiBuffer midi;
    UiSnapshot snapshot;
    const auto send = [&](std::uint8_t status)
    {
        midi.clear();
        midi.addEvent(&status, 1, 0);
        rig.processor().processBlock(buffer, midi);
    };
    const auto idle = [&]
    {
        midi.clear();
        rig.processor().processBlock(buffer, midi);
    };

    send(Sequencer::clockStart);
    for (int tick = 0; tick < 96; ++tick)
    {
        send(Sequencer::clockTick);
        for (int i = 0; i < 9; ++i)
            idle();
    }
    rig.processor().readSnapshot(snapshot);
    REQUIRE(snapshot.playing);
    REQUIRE(std::abs(snapshot.quarters - 4.0) < 0.15);

    send(Sequencer::clockStop);
    rig.processor().readSnapshot(snapshot);
    REQUIRE_FALSE(snapshot.playing);

    Sequencer::ClockFollower follower;
    for (int tick = 0; tick < 48; ++tick)
        follower.receive(Sequencer::clockTick, tick * 1000, 48000.0);
    REQUIRE(std::abs(follower.tempo() - 120.0) < 0.01);
}

TEST_CASE("tap tempo averages recent taps", "[standalone]")
{
    TapTempo tap;
    REQUIRE_FALSE(tap.tap(1000.0).has_value());
    REQUIRE(std::abs(*tap.tap(1500.0) - 120.0) < 0.001);
    REQUIRE(std::abs(*tap.tap(2000.0) - 120.0) < 0.001);
    REQUIRE_FALSE(tap.tap(9000.0).has_value());
    REQUIRE(std::abs(*tap.tap(9400.0) - 150.0) < 0.001);
}

TEST_CASE("exported WAV files equal the offline render", "[standalone]")
{
    Rig rig;
    REQUIRE(rig.processor().presets().load(0));
    for (const double rate : {44100.0, 48000.0, 96000.0})
    {
        INFO(rate);
        const ExportSettings settings{rate, false, false};
        const auto render = renderOffline(rig.processor(), settings);
        const auto files = exportAudio(rig.processor(), settings, rig.directory.getChildFile("loop.wav"));
        REQUIRE(files.size() == 1);

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        const std::unique_ptr<juce::AudioFormatReader> reader{formats.createReaderFor(files.front())};
        REQUIRE(reader != nullptr);
        REQUIRE(reader->sampleRate == rate);
        REQUIRE(reader->bitsPerSample == 24);
        REQUIRE(reader->lengthInSamples == render.buses.front().getNumSamples());
        const auto bars = 4.0 * 60.0 / static_cast<double>(rig.value("tempo"));
        REQUIRE(std::abs(static_cast<double>(reader->lengthInSamples) / rate - bars) < 0.001);

        juce::AudioBuffer<float> audio(2, static_cast<int>(reader->lengthInSamples));
        reader->read(&audio, 0, audio.getNumSamples(), 0, true, true);
        auto difference = 0.0f;
        for (int channel = 0; channel < 2; ++channel)
            for (int i = 0; i < audio.getNumSamples(); ++i)
                difference = std::max(difference, std::abs(audio.getSample(channel, i) -
                                                           render.buses.front().getSample(channel, i)));
        REQUIRE(difference < 3.0e-7f);
        REQUIRE(audio.getMagnitude(0, audio.getNumSamples()) > 0.1f);
    }
}

TEST_CASE("stems follow the output routing and songs are longer than loops", "[standalone]")
{
    Rig rig;
    REQUIRE(rig.processor().presets().load(0));
    rig.set("p01_output", 1.0f);
    const auto files = exportAudio(rig.processor(), {48000.0, false, true}, rig.directory.getChildFile("stems.wav"));
    REQUIRE(files.size() == 2);
    REQUIRE(files[0].getFileName() == "stems_Main.wav");
    REQUIRE(files[1].getFileName() == "stems_Aux1.wav");

    const auto loop = renderOffline(rig.processor(), {48000.0, false, false});
    const auto song = renderOffline(rig.processor(), {48000.0, true, false});
    REQUIRE(song.buses.front().getNumSamples() > 10 * loop.buses.front().getNumSamples());
}

TEST_CASE("the last session is restored with its unsaved state", "[standalone]")
{
    Rig rig;
    juce::PropertiesFile::Options options;
    juce::PropertiesFile settings{rig.directory.getChildFile("app.settings"), options};
    rig.set("tempo", 150.0f);
    rig.processor().setClockOutput(true);
    REQUIRE(rig.processor().hasUnsavedChanges());
    rig.host->store(settings);

    rig.recreate();
    rig.host->restore(settings);
    REQUIRE(rig.value("tempo") == 150.0f);
    REQUIRE(rig.processor().sendsClock());
    REQUIRE(rig.processor().hasUnsavedChanges());
    rig.host->close();
}

TEST_CASE("loading over unsaved changes asks first", "[standalone]")
{
    Rig rig;
    StandalonePanel panel{*rig.host};
    auto& content = panel.editor().instrument();
    std::function<void()> pending;
    content.askToDiscard = [&pending](std::function<void()> action) { pending = std::move(action); };
    const juce::KeyPress forward{juce::KeyPress::rightKey};

    content.handleKey(forward);
    REQUIRE_FALSE(pending);
    REQUIRE(rig.processor().presets().currentIndex() == 0);
    REQUIRE_FALSE(rig.processor().hasUnsavedChanges());

    rig.set("tempo", 101.0f);
    content.handleKey(forward);
    REQUIRE(pending);
    REQUIRE(rig.processor().presets().currentIndex() == 0);
    pending();
    REQUIRE(rig.processor().presets().currentIndex() == 1);
    REQUIRE_FALSE(rig.processor().hasUnsavedChanges());

    rig.set("tempo", 101.0f);
    REQUIRE(rig.processor().presets().save("Mine", {}, {}));
    REQUIRE_FALSE(rig.processor().hasUnsavedChanges());

    panel.tapAt(1000.0);
    panel.tapAt(1400.0);
    REQUIRE(std::abs(rig.value("tempo") - 150.0f) < 0.01f);

    for (auto* child : panel.getChildren())
    {
        if (!child->isVisible())
            continue;
        INFO(child->getTitle());
        REQUIRE(panel.getLocalBounds().contains(child->getBounds()));
        for (auto* sibling : panel.getChildren())
            if (sibling != child && sibling->isVisible())
                REQUIRE_FALSE(sibling->getBounds().intersects(child->getBounds()));
    }
    const auto image = panel.createComponentSnapshot(panel.getLocalBounds(), true, 1.0f);
    const auto file = juce::File{ATD_TEST_SNAPSHOT_DIR}.getChildFile("standalone.png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
}
