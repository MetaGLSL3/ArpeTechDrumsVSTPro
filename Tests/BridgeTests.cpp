#include "Plugin/Processor.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <memory>
#include <thread>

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
    UiSnapshot snapshot;

    Rig()
    {
        processor.library().setContentDirectory(juce::File{ATD_TEST_CONTENT_DIR});
        processor.prepareToPlay(48000.0, blockSize);
        auto* sync = processor.parameters().getParameter("hostsync");
        sync->setValueNotifyingHost(0.0f);
    }

    float run(int blocks)
    {
        auto peak = 0.0f;
        for (int i = 0; i < blocks; ++i)
        {
            midi.clear();
            processor.processBlock(buffer, midi);
            peak = std::max(peak, buffer.getMagnitude(0, blockSize));
        }
        processor.readSnapshot(snapshot);
        return peak;
    }
};

EditCommand stepOn(int track, int step)
{
    EditCommand command;
    command.track = track;
    command.step = step;
    command.value.on = true;
    return command;
}

UiSnapshot numbered(std::uint32_t number)
{
    UiSnapshot snapshot;
    snapshot.playing = number % 2 == 0;
    snapshot.quarters = number;
    snapshot.pattern = static_cast<int>(number);
    snapshot.steps.fill(static_cast<int>(number));
    snapshot.padLevels.fill(static_cast<float>(number));
    snapshot.padHits.fill(number);
    snapshot.voices = static_cast<int>(number);
    snapshot.cpuLoad = static_cast<float>(number);
    return snapshot;
}

bool isWhole(const UiSnapshot& snapshot)
{
    const auto number = static_cast<std::uint32_t>(snapshot.voices);
    const auto expected = numbered(number);
    return snapshot.quarters == expected.quarters && snapshot.pattern == expected.pattern &&
           snapshot.steps == expected.steps && snapshot.padLevels == expected.padLevels &&
           snapshot.padHits == expected.padHits && snapshot.cpuLoad == expected.cpuLoad;
}
}

TEST_CASE("snapshots are never torn between threads", "[bridge]")
{
    constexpr std::uint32_t count = 1000000;
    const auto buffer = std::make_unique<TripleBuffer<UiSnapshot>>();
    std::atomic<bool> finished{false};
    std::thread writer{[&]
                       {
                           for (std::uint32_t number = 1; number <= count; ++number)
                               buffer->write(numbered(number));
                           finished = true;
                       }};

    auto torn = 0;
    auto backwards = 0;
    auto previous = 0;
    UiSnapshot snapshot;
    while (!finished.load())
        if (buffer->read(snapshot))
        {
            torn += isWhole(snapshot) ? 0 : 1;
            backwards += snapshot.voices < previous ? 1 : 0;
            previous = snapshot.voices;
        }
    writer.join();
    buffer->read(snapshot);

    REQUIRE(torn == 0);
    REQUIRE(backwards == 0);
    REQUIRE(snapshot.voices == static_cast<int>(count));
}

TEST_CASE("a full command queue reports failure and keeps order", "[bridge]")
{
    const auto queue = std::make_unique<CommandQueue>();
    for (int i = 0; i < CommandQueue::capacity; ++i)
        REQUIRE(queue->push(stepOn(0, i)));
    REQUIRE_FALSE(queue->push(stepOn(0, 9999)));

    for (int i = 0; i < CommandQueue::capacity; ++i)
    {
        REQUIRE(queue->front() != nullptr);
        REQUIRE(queue->front()->step == i);
        queue->pop();
    }
    REQUIRE(queue->front() == nullptr);
}

TEST_CASE("edits beyond the queue capacity are retried, not lost", "[bridge]")
{
    Rig rig;
    for (int i = 0; i < CommandQueue::capacity + 500; ++i)
    {
        auto command = stepOn(1, 0);
        command.value.on = false;
        rig.processor.edit(command);
    }
    rig.processor.edit(stepOn(0, 0));
    REQUIRE_FALSE(rig.processor.flushEdits());
    rig.run(1);
    REQUIRE(rig.processor.flushEdits());
    rig.run(1);

    rig.processor.setPlaying(true);
    REQUIRE(rig.run(20) > 0.1f);
}

TEST_CASE("step edits reach the audio thread and the saved model", "[bridge]")
{
    Rig rig;
    rig.processor.setPlaying(true);
    REQUIRE(rig.run(20) == 0.0f);
    rig.processor.setPlaying(false);
    rig.run(1);

    rig.processor.edit(stepOn(0, 0));
    REQUIRE(rig.processor.session().sequence->bank[0].tracks[0].steps[0].on);
    rig.processor.setPlaying(true);
    REQUIRE(rig.run(20) > 0.1f);

    EditCommand clear;
    clear.type = EditCommand::Type::clearTrack;
    rig.processor.edit(clear);
    REQUIRE_FALSE(rig.processor.session().sequence->bank[0].tracks[0].steps[0].on);
}

TEST_CASE("a full reload discards older edits", "[bridge]")
{
    Rig rig;
    rig.run(1);
    rig.processor.edit(stepOn(0, 0));
    rig.processor.setPattern(0, Sequencer::Pattern{});
    rig.processor.setPlaying(true);
    REQUIRE(rig.run(20) == 0.0f);

    rig.processor.setPlaying(false);
    rig.run(1);
    rig.processor.setPattern(1, Sequencer::Pattern{});
    rig.processor.edit(stepOn(0, 0));
    rig.processor.setPlaying(true);
    REQUIRE(rig.run(20) > 0.1f);
}

TEST_CASE("pad preview plays without the transport", "[bridge]")
{
    Rig rig;
    REQUIRE(rig.processor.previewPad(0, 1.0f));
    REQUIRE(rig.run(10) > 0.1f);
    REQUIRE(rig.snapshot.padHits[0] == 1);
    REQUIRE(rig.snapshot.padLevels[0] > 0.1f);
    REQUIRE_FALSE(rig.snapshot.playing);
    REQUIRE(rig.snapshot.steps[0] == -1);
}

TEST_CASE("snapshot follows the transport", "[bridge]")
{
    Rig rig;
    EditCommand triplets;
    triplets.type = EditCommand::Type::setTrack;
    triplets.track = 1;
    triplets.length = 6;
    triplets.rate = Sequencer::Rate::eighth;
    rig.processor.edit(triplets);
    rig.processor.edit(stepOn(0, 0));
    rig.processor.setPlaying(true);
    rig.run(200);

    const auto quarters = 200.0 * blockSize * 138.0 / (60.0 * 48000.0);
    REQUIRE(rig.snapshot.playing);
    REQUIRE(std::abs(rig.snapshot.quarters - quarters) < 0.001);
    REQUIRE(rig.snapshot.pattern == 0);
    REQUIRE(rig.snapshot.steps[0] == static_cast<int>(quarters * 4.0) % 16);
    REQUIRE(rig.snapshot.steps[1] == static_cast<int>(quarters * 2.0) % 6);
    REQUIRE(rig.snapshot.peak[0] > 0.0f);
    REQUIRE(rig.snapshot.rms[0] > 0.0f);
    REQUIRE((rig.snapshot.cpuLoad > 0.0f && rig.snapshot.cpuLoad < 1.0f));
}
