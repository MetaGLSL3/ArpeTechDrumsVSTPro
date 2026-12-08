#include "Core/Sequencer/MidiExport.h"
#include "Plugin/Processor.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

using namespace ATD;

namespace
{
constexpr int blockSize = 128;

struct Rig
{
    juce::ScopedJuceInitialiser_GUI juceRuntime;
    Processor processor;
    juce::AudioBuffer<float> buffer{2, blockSize};
    juce::MidiBuffer midi;

    Rig()
    {
        midi.ensureSize(8192);
        processor.library().setContentDirectory(juce::File{ATD_TEST_CONTENT_DIR});
        processor.prepareToPlay(48000.0, blockSize);
    }

    void set(const juce::String& id, float value)
    {
        auto* parameter = processor.parameters().getParameter(id);
        REQUIRE(parameter != nullptr);
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    }

    float get(const juce::String& id)
    {
        return processor.parameters().getRawParameterValue(id)->load();
    }

    float run(int blocks)
    {
        auto peak = 0.0f;
        for (int i = 0; i < blocks; ++i)
        {
            processor.processBlock(buffer, midi);
            peak = std::max(peak, buffer.getMagnitude(0, blockSize));
            midi.clear();
        }
        return peak;
    }

    juce::MemoryBlock save()
    {
        juce::MemoryBlock block;
        processor.getStateInformation(block);
        return block;
    }

    void load(const juce::MemoryBlock& block)
    {
        processor.setStateInformation(block.getData(), static_cast<int>(block.getSize()));
    }
};

Sequencer::Pattern fourOnTheFloor()
{
    Sequencer::Pattern pattern;
    for (int step = 0; step < 16; step += 4)
        pattern.tracks[0].steps[static_cast<std::size_t>(step)].on = true;
    return pattern;
}
}

TEST_CASE("processor reports its identity", "[plugin]")
{
    Rig rig;
    REQUIRE(rig.processor.getName() == "ArpeTechDrumsVST Pro");
    REQUIRE(rig.processor.getProgramName(0) == "Default");
    REQUIRE(rig.processor.acceptsMidi());
    REQUIRE(rig.processor.producesMidi());
    REQUIRE(rig.processor.getBusCount(false) == 9);
}

TEST_CASE("processor exposes 388 parameters with documented defaults", "[plugin]")
{
    Rig rig;
    REQUIRE(rig.processor.getParameters().size() == 388);
    REQUIRE(totalParameterCount == 388);
    REQUIRE(rig.get("tempo") == 138.0f);
    REQUIRE(rig.get("p01_cutoff") == 20000.0f);
    REQUIRE(rig.get("p07_choke") == 1.0f);
    REQUIRE(rig.get("p11_choke") == 1.0f);
    REQUIRE(rig.get("p01_choke") == 0.0f);
    REQUIRE(rig.get("dly_time") == 8.0f);
}

TEST_CASE("processor is silent until something plays", "[plugin]")
{
    Rig rig;
    REQUIRE(rig.run(50) == 0.0f);
    REQUIRE(rig.processor.library().missingPads() == 0);
}

TEST_CASE("midi notes play every pad", "[plugin]")
{
    Rig rig;
    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        rig.processor.panic();
        rig.run(8);
        rig.midi.addEvent(juce::MidiMessage::noteOn(1, 36 + pad, 1.0f), 0);
        INFO("pad " << pad);
        REQUIRE(rig.run(400) > 0.01f);
    }
}

TEST_CASE("internal transport plays the pattern and stops", "[plugin]")
{
    Rig rig;
    rig.set("hostsync", 0.0f);
    rig.processor.setPattern(0, fourOnTheFloor());
    rig.processor.setPlaying(true);
    REQUIRE(rig.run(200) > 0.1f);
    rig.processor.setPlaying(false);
    rig.run(20);
    REQUIRE(rig.processor.activeVoiceCount() == 0);
}

TEST_CASE("midi output mirrors the sequencer and releases its notes", "[plugin]")
{
    Rig rig;
    rig.set("hostsync", 0.0f);
    rig.processor.setPattern(0, fourOnTheFloor());
    rig.processor.setMidiOutput(true);
    rig.processor.setPlaying(true);

    auto ons = 0;
    auto offs = 0;
    for (int i = 0; i < 700; ++i)
    {
        rig.processor.processBlock(rig.buffer, rig.midi);
        for (const auto metadata : rig.midi)
        {
            ons += metadata.getMessage().isNoteOn() ? 1 : 0;
            offs += metadata.getMessage().isNoteOff() ? 1 : 0;
        }
        rig.midi.clear();
        if (i == 650)
            rig.processor.setPlaying(false);
    }
    REQUIRE(ons >= 3);
    REQUIRE(offs == ons);
}

TEST_CASE("pattern notes select patterns", "[plugin]")
{
    Rig rig;
    rig.set("hostsync", 0.0f);
    rig.processor.setPlaying(true);
    rig.run(1);
    rig.midi.addEvent(juce::MidiMessage::noteOn(1, 63, 1.0f), 0);
    rig.run(800);
    REQUIRE(rig.processor.playingPattern() == 3);
}

TEST_CASE("a learned controller drives its parameter", "[plugin]")
{
    Rig rig;
    rig.processor.learnController("p01_level");
    rig.midi.addEvent(juce::MidiMessage::controllerEvent(1, 21, 0), 0);
    rig.run(1);
    rig.processor.applyPendingControllers();
    REQUIRE(rig.get("p01_level") == -60.0f);
    REQUIRE(rig.processor.session().controllers[21] == "p01_level");
}

TEST_CASE("a missing sample leaves its pad silent and flagged", "[plugin]")
{
    Rig rig;
    rig.processor.setPadSample(3, 0, {"C:\\does\\not\\exist.wav"});
    REQUIRE(rig.processor.library().waitUntilIdle(2000));
    rig.run(8);
    REQUIRE(rig.processor.library().missingPads() == (1U << 3));
    rig.midi.addEvent(juce::MidiMessage::noteOn(1, 39, 1.0f), 0);
    REQUIRE(rig.run(100) == 0.0f);
}

TEST_CASE("user samples load from wav, aiff and flac", "[plugin]")
{
    Rig rig;
    juce::WavAudioFormat wav;
    juce::AiffAudioFormat aiff;
    juce::FlacAudioFormat flac;
    const std::array<std::pair<juce::AudioFormat*, const char*>, 3> formats{
        {{&wav, ".wav"}, {&aiff, ".aif"}, {&flac, ".flac"}}};

    for (const auto& [format, extension] : formats)
    {
        const juce::TemporaryFile file{extension};
        {
            std::unique_ptr<juce::OutputStream> stream = file.getFile().createOutputStream();
            auto writer = format->createWriterFor(
                stream,
                juce::AudioFormatWriterOptions().withSampleRate(44100.0).withNumChannels(1).withBitsPerSample(16));
            REQUIRE(writer != nullptr);
            juce::AudioBuffer<float> tone(1, 4410);
            for (int i = 0; i < tone.getNumSamples(); ++i)
                tone.setSample(0, i, 0.5f);
            REQUIRE(writer->writeFromAudioSampleBuffer(tone, 0, tone.getNumSamples()));
        }
        rig.processor.panic();
        rig.processor.setPadSample(8, 0, {file.getFile().getFullPathName()});
        REQUIRE(rig.processor.library().waitUntilIdle(2000));
        rig.run(8);
        INFO(extension);
        REQUIRE(rig.processor.library().missingPads() == 0);
        rig.midi.addEvent(juce::MidiMessage::noteOn(1, 44, 1.0f), 0);
        REQUIRE(rig.run(40) > 0.1f);
    }
}

TEST_CASE("releasing resources ends the notes sent out", "[plugin]")
{
    Rig rig;
    rig.set("hostsync", 0.0f);
    rig.processor.setPattern(0, fourOnTheFloor());
    rig.processor.setMidiOutput(true);
    rig.processor.setPlaying(true);
    rig.processor.processBlock(rig.buffer, rig.midi);
    REQUIRE(rig.midi.getNumEvents() == 1);
    rig.midi.clear();

    rig.processor.releaseResources();
    rig.processor.setPlaying(false);
    rig.processor.prepareToPlay(48000.0, blockSize);
    rig.processor.processBlock(rig.buffer, rig.midi);
    REQUIRE(rig.midi.getNumEvents() == 1);
    REQUIRE((*rig.midi.begin()).getMessage().isNoteOff());
}

TEST_CASE("state survives a round trip byte for byte", "[plugin]")
{
    Rig rig;
    auto pattern = fourOnTheFloor();
    pattern.tracks[5].steps[7] = {true, 90, 60, -20, 3, Sequencer::Condition::fill, true,
                                  {31, 3.5f, 0.25f, 900.0f, -0.5f, 0.25f}};
    pattern.tracks[5].length = 12;
    rig.processor.setPattern(2, pattern);
    Sequencer::Song song;
    song.entries[0] = {2, 4};
    song.length = 1;
    rig.processor.setSong(song);
    rig.processor.setPadSample(0, 1, {"KCK042", 0.5f, -12.0f});
    rig.processor.setMidiOutput(true);
    rig.set("tempo", 145.5f);
    rig.set("p03_cutoff", 1234.5f);
    rig.set("p16_output", 8.0f);

    const auto first = rig.save();
    Rig other;
    other.load(first);

    REQUIRE(other.save() == first);
    REQUIRE(other.processor.session().sequence->bank[2] == pattern);
    REQUIRE(other.processor.session().sequence->song.length == 1);
    REQUIRE(std::abs(other.get("tempo") - 145.5f) < 0.01f);
    REQUIRE(other.processor.session().pads[0][1].sample == "KCK042");

    Rig fresh;
    const auto initial = fresh.save();
    fresh.load(initial);
    REQUIRE(fresh.save() == initial);
}

TEST_CASE("random state data never crashes the plugin", "[plugin]")
{
    Rig rig;
    const auto reference = rig.save();
    juce::Random random{1234};
    for (int i = 0; i < 10000; ++i)
    {
        juce::MemoryBlock block(static_cast<std::size_t>(1 + random.nextInt(400)));
        random.fillBitsRandomly(block.getData(), block.getSize());
        rig.load(block);
    }
    for (int i = 0; i < 200; ++i)
    {
        auto damaged = reference;
        for (int hit = 0; hit < 8; ++hit)
            damaged[random.nextInt(static_cast<int>(damaged.getSize()))] = "[]{}\",:09-e"[random.nextInt(11)];
        rig.load(damaged);
        rig.run(1);
    }
    const auto nested = juce::String::repeatedString("[", 200000);
    rig.processor.setStateInformation(nested.toRawUTF8(), static_cast<int>(nested.getNumBytesAsUTF8()));
    rig.load(reference);
    REQUIRE(rig.save() == reference);
}

TEST_CASE("exported midi file reads back identically", "[plugin]")
{
    Rig rig;
    auto pattern = fourOnTheFloor();
    pattern.tracks[0].steps[4].velocity = 64;
    pattern.tracks[2].steps[1].on = true;
    pattern.tracks[2].steps[1].ratchet = 2;
    rig.processor.setPattern(0, pattern);
    const auto bytes = rig.processor.exportMidi(false);

    juce::MemoryInputStream stream{bytes.data(), bytes.size(), false};
    juce::MidiFile file;
    REQUIRE(file.readFrom(stream));
    REQUIRE(file.getTimeFormat() == Sequencer::ticksPerQuarter);

    std::vector<std::array<int, 3>> notes;
    for (const auto* holder : *file.getTrack(0))
        if (holder->message.isNoteOn())
            notes.push_back({static_cast<int>(holder->message.getTimeStamp()), holder->message.getNoteNumber(),
                             holder->message.getVelocity()});
    const std::vector<std::array<int, 3>> expected{{0, 36, 100},   {240, 38, 100},  {360, 38, 100},
                                                   {960, 36, 64},  {1920, 36, 100}, {2880, 36, 100}};
    REQUIRE(notes == expected);
}
