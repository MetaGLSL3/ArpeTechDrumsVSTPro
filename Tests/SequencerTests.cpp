#include "Core/Engine/VoiceEngine.h"
#include "Core/Sequencer/Editing.h"
#include "Core/Sequencer/Sequencer.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <set>
#include <vector>

using namespace ATD::Sequencer;

namespace
{
struct TimedEvent
{
    std::int64_t sample;
    int track;
    float velocity;

    bool operator==(const TimedEvent&) const = default;
};

struct Rig
{
    std::unique_ptr<Bank> bank = std::make_unique<Bank>();
    Song song;
    Sequencer sequencer;
    Clock clock;

    explicit Rig(double tempo = 120.0)
    {
        clock.prepare(48000.0);
        clock.setTempo(tempo);
    }

    Track& track(int pattern, int number)
    {
        return (*bank)[static_cast<std::size_t>(pattern)].tracks[static_cast<std::size_t>(number)];
    }

    void fill(int pattern, int number, std::initializer_list<int> steps)
    {
        for (const auto step : steps)
            track(pattern, number).steps[static_cast<std::size_t>(step)].on = true;
    }

    template <typename NextSize>
    std::vector<TimedEvent> run(std::int64_t length, NextSize nextSize)
    {
        std::vector<TimedEvent> result;
        std::vector<Event> block(8192);
        for (std::int64_t done = 0; done < length;)
        {
            const auto count = static_cast<int>(std::min<std::int64_t>(nextSize(), length - done));
            const auto found = sequencer.process(*bank, song, clock, count, block);
            for (int i = 0; i < found; ++i)
            {
                const auto& event = block[static_cast<std::size_t>(i)];
                REQUIRE((event.offset >= 0 && event.offset < count));
                result.push_back({clock.samplePosition() + event.offset, event.track, event.velocity});
            }
            clock.advance(count);
            done += count;
        }
        return result;
    }

    std::vector<TimedEvent> run(std::int64_t length) { return run(length, [] { return 512; }); }
};

std::vector<std::int64_t> samplesOf(const std::vector<TimedEvent>& events, int track = 0)
{
    std::vector<std::int64_t> result;
    for (const auto& event : events)
        if (event.track == track)
            result.push_back(event.sample);
    return result;
}

std::set<int> activeSteps(const Track& track)
{
    std::set<int> result;
    for (int i = 0; i < track.length; ++i)
        if (track.steps[static_cast<std::size_t>(i)].on)
            result.insert(i);
    return result;
}

void makeBusy(Rig& rig)
{
    for (int number = 0; number < 6; ++number)
    {
        auto& track = rig.track(0, number);
        track.length = 5 + number * 3;
        track.direction = static_cast<Direction>(number % 4);
        track.rate = static_cast<Rate>(number % 4);
        for (int i = 0; i < track.length; ++i)
        {
            auto& step = track.steps[static_cast<std::size_t>(i)];
            step.on = true;
            step.probability = static_cast<std::uint8_t>(40 + (i * 13) % 61);
            step.ratchet = static_cast<std::uint8_t>(1 + i % 4);
            step.microTiming = static_cast<std::int8_t>((i * 17) % 101 - 50);
            step.condition = static_cast<Condition>((i + number) % 7);
        }
    }
    rig.sequencer.setSettings({62.0f, 0.8f, false, 99});
}
}

TEST_CASE("sixteenth steps land on exact samples", "[sequencer]")
{
    Rig rig;
    for (int i = 0; i < 16; ++i)
        rig.fill(0, 0, {i});
    const auto samples = samplesOf(rig.run(96000 * 2));
    REQUIRE(samples.size() == 32);
    for (std::size_t i = 0; i < samples.size(); ++i)
        REQUIRE(samples[i] == static_cast<std::int64_t>(i) * 6000);
}

TEST_CASE("timing does not drift", "[sequencer]")
{
    Rig rig{140.0};
    rig.fill(0, 0, {0});
    auto samples = samplesOf(rig.run(90000));
    REQUIRE(samples.size() == 2);
    REQUIRE(std::llabs(samples[1] - 82286) <= 1);

    rig.clock.setPosition(4000.0 - 1.0);
    samples = samplesOf(rig.run(48000));
    REQUIRE(samples.size() == 1);
    REQUIRE(std::llabs(samples[0] - std::llround(4000.0 * 48000.0 * 60.0 / 140.0)) <= 1);
}

TEST_CASE("swing delays odd steps", "[sequencer]")
{
    Rig rig;
    rig.fill(0, 0, {0, 1, 2, 3});
    rig.sequencer.setSettings({75.0f});
    REQUIRE(samplesOf(rig.run(24000)) == std::vector<std::int64_t>{0, 9000, 12000, 21000});
}

TEST_CASE("ratchet subdivides the step", "[sequencer]")
{
    Rig rig;
    rig.fill(0, 0, {1});
    rig.track(0, 0).steps[1].ratchet = 4;
    REQUIRE(samplesOf(rig.run(24000)) == std::vector<std::int64_t>{6000, 7500, 9000, 10500});
}

TEST_CASE("micro timing shifts and never starts before zero", "[sequencer]")
{
    Rig rig;
    rig.fill(0, 0, {0, 4, 8});
    rig.track(0, 0).steps[0].microTiming = -50;
    rig.track(0, 0).steps[4].microTiming = -50;
    rig.track(0, 0).steps[8].microTiming = 25;
    REQUIRE(samplesOf(rig.run(60000)) == std::vector<std::int64_t>{0, 21000, 49500});
}

TEST_CASE("conditions follow the loop count and fill", "[sequencer]")
{
    Rig rig;
    for (int number = 0; number < 7; ++number)
    {
        rig.fill(0, number, {0});
        rig.track(0, number).steps[0].condition = static_cast<Condition>(number);
    }
    const auto events = rig.run(96000 * 4);
    const auto bars = [&](int track)
    {
        std::vector<int> result;
        for (const auto sample : samplesOf(events, track))
            result.push_back(static_cast<int>(sample / 96000));
        return result;
    };
    REQUIRE(bars(0) == std::vector<int>{0, 1, 2, 3});
    REQUIRE(bars(1) == std::vector<int>{0, 2});
    REQUIRE(bars(2) == std::vector<int>{1, 3});
    REQUIRE(bars(3) == std::vector<int>{0});
    REQUIRE(bars(4) == std::vector<int>{3});
    REQUIRE(bars(5).empty());
    REQUIRE(bars(6) == std::vector<int>{0, 1, 2, 3});
}

TEST_CASE("directions reorder the steps", "[sequencer]")
{
    Rig rig;
    for (const auto number : {0, 1})
    {
        rig.track(0, number).length = 4;
        rig.fill(0, number, {0});
    }
    rig.track(0, 0).direction = Direction::reverse;
    rig.track(0, 1).direction = Direction::pingPong;
    const auto events = rig.run(6000 * 12);
    REQUIRE(samplesOf(events, 0) == std::vector<std::int64_t>{18000, 42000, 66000});
    REQUIRE(samplesOf(events, 1) == std::vector<std::int64_t>{0, 36000});
}

TEST_CASE("mute, solo, accent and probability apply", "[sequencer]")
{
    Rig rig;
    for (int number = 0; number < 3; ++number)
        rig.fill(0, number, {0});
    rig.track(0, 1).mute = true;
    rig.track(0, 0).steps[0].accent = true;
    rig.track(0, 2).steps[0].probability = 0;
    auto events = rig.run(6000);
    REQUIRE(events.size() == 1);
    REQUIRE(events[0].velocity == 1.0f);

    rig.track(0, 2).solo = true;
    rig.track(0, 2).steps[0].probability = 100;
    rig.clock.setPosition(0.0);
    events = rig.run(6000);
    REQUIRE(events.size() == 1);
    REQUIRE(events[0].track == 2);
}

TEST_CASE("a jump gives the same events as linear playback", "[sequencer]")
{
    constexpr std::int64_t bar = 96000;
    Rig linear;
    makeBusy(linear);
    auto expected = linear.run(38 * bar);
    std::erase_if(expected, [](const TimedEvent& event) { return event.sample < 37 * bar; });

    Rig jumped;
    makeBusy(jumped);
    jumped.clock.setPosition(37.0 * 4.0);
    const auto found = jumped.run(bar);
    REQUIRE(expected.size() > 20);
    REQUIRE(found == expected);
}

TEST_CASE("block size never changes the events", "[sequencer]")
{
    constexpr std::int64_t length = 96000 * 3;
    Rig reference;
    makeBusy(reference);
    const auto expected = reference.run(length, [] { return 8192; });
    REQUIRE(expected.size() > 60);
    for (const auto size : {1, 32, 128, 1024})
    {
        Rig rig;
        makeBusy(rig);
        REQUIRE(rig.run(length, [size] { return size; }) == expected);
    }
}

TEST_CASE("pattern change waits for the quantize point", "[sequencer]")
{
    for (const auto& [quantize, expected] : {std::pair{Quantize::step, std::int64_t{36000}},
                                             std::pair{Quantize::beat, std::int64_t{48000}},
                                             std::pair{Quantize::bar, std::int64_t{96000}}})
    {
        Rig rig;
        for (int i = 0; i < 16; ++i)
        {
            rig.fill(0, 0, {i});
            rig.fill(1, 1, {i});
        }
        auto events = rig.run(31000);
        rig.sequencer.queuePattern(1, rig.clock.quarters(), quantize);
        const auto later = rig.run(150000);
        events.insert(events.end(), later.begin(), later.end());

        REQUIRE(samplesOf(events, 1).front() == expected);
        REQUIRE(samplesOf(events, 0).back() == expected - 6000);
        REQUIRE(rig.sequencer.currentPattern() == 1);
    }
}

TEST_CASE("current pattern follows what is heard", "[sequencer]")
{
    Rig rig;
    rig.fill(0, 0, {0});
    rig.run(1000);
    rig.sequencer.queuePattern(1, rig.clock.quarters(), Quantize::bar);
    rig.run(94000);
    REQUIRE(rig.sequencer.currentPattern() == 0);
    rig.run(2000);
    REQUIRE(rig.sequencer.currentPattern() == 1);
    rig.sequencer.queuePattern(2, rig.clock.quarters(), Quantize::bar);
    rig.fill(0, 5, {0});
    REQUIRE(samplesOf(rig.run(20000), 5).empty());
}

TEST_CASE("song mode chains patterns and loops", "[sequencer]")
{
    Rig rig;
    rig.fill(0, 0, {0});
    rig.fill(1, 1, {0});
    rig.song.entries[0] = {0, 2};
    rig.song.entries[1] = {1, 1};
    rig.song.length = 2;
    rig.sequencer.setSongMode(true);
    const auto events = rig.run(96000 * 6);
    REQUIRE(samplesOf(events, 0) == std::vector<std::int64_t>{0, 96000, 288000, 384000});
    REQUIRE(samplesOf(events, 1) == std::vector<std::int64_t>{192000, 480000});
}

TEST_CASE("clock ignores one sample of host jitter", "[sequencer]")
{
    Clock clock;
    clock.prepare(48000.0);
    clock.followHost(1.0, 120.0);
    REQUIRE(clock.samplePosition() == 24000);
    clock.advance(512);
    clock.followHost(24513.0 / 24000.0, 120.0);
    REQUIRE(clock.samplePosition() == 24512);
    clock.followHost(8.0, 120.0);
    REQUIRE(clock.samplePosition() == 192000);
}

TEST_CASE("euclidean fill spreads the hits", "[sequencer]")
{
    Track track;
    euclideanFill(track, 4, 16, 0);
    REQUIRE(activeSteps(track) == std::set<int>{0, 4, 8, 12});
    euclideanFill(track, 3, 8, 0);
    REQUIRE(activeSteps(track) == std::set<int>{0, 3, 6});
    euclideanFill(track, 3, 8, 1);
    REQUIRE(activeSteps(track) == std::set<int>{1, 4, 7});
}

TEST_CASE("track editing operations", "[sequencer]")
{
    Track track;
    track.length = 8;
    track.steps[7].on = true;
    rotateTrack(track, 1);
    REQUIRE(activeSteps(track) == std::set<int>{0});
    rotateTrack(track, -1);
    REQUIRE(activeSteps(track) == std::set<int>{7});
    doubleTrack(track);
    REQUIRE(activeSteps(track) == std::set<int>{7, 15});

    randomiseTrack(track, 1.0f, 5);
    REQUIRE(activeSteps(track).size() == 16);
    randomiseTrack(track, 0.0f, 5);
    REQUIRE(activeSteps(track).empty());
}

TEST_CASE("history keeps sixty four levels", "[sequencer]")
{
    auto bank = std::make_unique<Bank>();
    History history;
    for (int i = 0; i < 70; ++i)
    {
        history.remember(2, (*bank)[2]);
        (*bank)[2].tracks[0].length = 1 + i % 64;
    }
    auto undone = 0;
    while (history.undo(*bank))
        ++undone;
    REQUIRE(undone == 64);
    REQUIRE((*bank)[2].tracks[0].length == 6);
    REQUIRE(history.redo(*bank));
    REQUIRE((*bank)[2].tracks[0].length == 7);
}

TEST_CASE("step locks change the voice", "[sequencer]")
{
    using namespace ATD::Engine;
    Sample sample;
    sample.left.assign(4000, 0.5f);
    PadSettings pad;
    pad.layers[0].sample = &sample;

    VoiceEngine engine;
    engine.prepare(48000.0f);
    engine.setPad(0, pad);
    std::vector<float> left(8192, 0.0f);
    std::vector<float> right(8192, 0.0f);
    PadBuffers buffers{};
    buffers[0] = {left.data(), right.data()};

    StepLocks locks;
    locks.mask = StepLocks::pitchBit | StepLocks::panBit | StepLocks::startBit;
    locks.pitchSemitones = 12.0f;
    locks.pan = 1.0f;
    locks.startFraction = 0.5f;
    const std::vector<TriggerEvent> events{{0, 0, 1.0f, locks}};
    engine.process(events, buffers, 8192);

    REQUIRE(std::all_of(left.begin(), left.end(), [](float v) { return v == 0.0f; }));
    REQUIRE(std::count_if(right.begin(), right.end(), [](float v) { return v != 0.0f; }) == 1000);
}
