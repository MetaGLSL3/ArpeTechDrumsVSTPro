#include "Core/Dsp/Math.h"
#include "Core/Dsp/Noise.h"
#include "Core/Engine/Mixer.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

using namespace ATD::Engine;
using ATD::Dsp::decibelsToGain;
using ATD::Dsp::gainToDecibels;

namespace
{
constexpr float sampleRate = 48000.0f;

using Channels = std::vector<std::vector<float>>;

struct Rig
{
    int length;
    Channels padLeft;
    Channels padRight;
    Channels busLeft;
    Channels busRight;
    std::unique_ptr<Mixer> mixer = std::make_unique<Mixer>();

    explicit Rig(int sampleCount)
        : length(sampleCount),
          padLeft(padCount, std::vector<float>(static_cast<std::size_t>(sampleCount), 0.0f)), padRight(padLeft),
          busLeft(busCount, std::vector<float>(static_cast<std::size_t>(sampleCount), 0.0f)), busRight(busLeft)
    {
        mixer->prepare(sampleRate);
        MasterSettings transparent;
        transparent.compression = 0.0f;
        mixer->setMaster(transparent);
    }

    void feed(std::size_t pad, float value, int from = 0, int to = -1)
    {
        const auto end = to < 0 ? length : to;
        for (int i = from; i < end; ++i)
        {
            padLeft[pad][static_cast<std::size_t>(i)] = value;
            padRight[pad][static_cast<std::size_t>(i)] = value;
        }
    }

    void run(const std::vector<TriggerEvent>& events = {}, int blockSize = 0, bool auxEnabled = true)
    {
        const auto step = blockSize > 0 ? blockSize : length;
        for (int position = 0; position < length; position += step)
        {
            const auto count = std::min(step, length - position);
            PadBuffers pads{};
            OutputBuses outputs{};
            for (std::size_t i = 0; i < pads.size(); ++i)
                pads[i] = {padLeft[i].data() + position, padRight[i].data() + position};
            for (std::size_t i = 0; i < outputs.size(); ++i)
                if (i == 0 || auxEnabled)
                    outputs[i] = {busLeft[i].data() + position, busRight[i].data() + position};
            std::vector<TriggerEvent> local;
            for (const auto& event : events)
                if (event.offset >= position && event.offset < position + count)
                    local.push_back({event.offset - position, event.pad, event.velocity});
            mixer->process(local, pads, outputs, count);
        }
    }
};

float peakOf(const std::vector<float>& data, std::size_t from = 0)
{
    auto peak = 0.0f;
    for (auto i = from; i < data.size(); ++i)
        peak = std::max(peak, std::abs(data[i]));
    return peak;
}
}

TEST_CASE("centre pan is three decibels down on each side", "[mixer]")
{
    Rig rig{4800};
    rig.feed(2, 0.25f);
    rig.run();
    REQUIRE(std::abs(gainToDecibels(rig.busLeft[0].back() / 0.25f) + 3.01f) <= 0.1f);
    REQUIRE(std::abs(gainToDecibels(rig.busRight[0].back() / 0.25f) + 3.01f) <= 0.1f);
}

TEST_CASE("level, pan, mute and solo set the strip gain", "[mixer]")
{
    Rig rig{480};
    rig.feed(2, 0.25f);
    rig.feed(3, 0.25f);
    rig.mixer->setStrip(2, {-6.0f, -1.0f});
    StripSettings muted;
    muted.mute = true;
    rig.mixer->setStrip(3, muted);
    rig.run();
    REQUIRE(std::abs(rig.busLeft[0].back() - 0.25f * decibelsToGain(-6.0f)) < 1.0e-4f);
    REQUIRE(std::abs(rig.busRight[0].back()) < 1.0e-6f);

    Rig soloed{480};
    soloed.feed(2, 0.25f);
    soloed.feed(3, 0.25f);
    StripSettings solo{0.0f, -1.0f};
    solo.solo = true;
    soloed.mixer->setStrip(3, solo);
    soloed.run();
    REQUIRE(std::abs(soloed.busLeft[0].back() - 0.25f) < 1.0e-4f);
}

TEST_CASE("kick ducks other pads and releases them", "[mixer]")
{
    Rig rig{24000};
    rig.feed(4, 0.25f);
    StripSettings ducked{0.0f, -1.0f};
    ducked.duck = 1.0f;
    rig.mixer->setStrip(4, ducked);
    EffectSettings effects;
    effects.duckReleaseSeconds = 0.18f;
    rig.mixer->setEffects(effects, 138.0);
    rig.run({{1000, duckingPad, 1.0f}});

    REQUIRE(rig.busLeft[0][999] == 0.25f);
    REQUIRE(std::abs(rig.busLeft[0][1047]) < 0.25f * decibelsToGain(-60.0f));
    REQUIRE(gainToDecibels(rig.busLeft[0][1000 + 48 + 8640] / 0.25f) > -1.0f);
}

TEST_CASE("the kick does not duck itself", "[mixer]")
{
    Rig rig{2000};
    rig.feed(duckingPad, 0.25f);
    StripSettings kick{0.0f, -1.0f};
    kick.duck = 1.0f;
    rig.mixer->setStrip(duckingPad, kick);
    rig.run({{500, duckingPad, 1.0f}});
    REQUIRE(rig.busLeft[0][600] == 0.25f);
}

TEST_CASE("aux routing leaves the main output silent", "[mixer]")
{
    Rig rig{2000};
    rig.feed(5, 0.25f);
    StripSettings routed{0.0f, -1.0f};
    routed.output = 3;
    rig.mixer->setStrip(5, routed);
    rig.run();
    REQUIRE(peakOf(rig.busLeft[0]) == 0.0f);
    REQUIRE(std::abs(rig.busLeft[3].back() - 0.25f) < 1.0e-6f);
    for (const auto bus : {1u, 2u, 4u, 8u})
        REQUIRE(peakOf(rig.busLeft[bus]) == 0.0f);

    Rig disabled{2000};
    disabled.feed(5, 0.25f);
    disabled.mixer->setStrip(5, routed);
    disabled.run({}, 0, false);
    REQUIRE(std::abs(disabled.busLeft[0].back() - 0.25f) < 1.0e-6f);
}

TEST_CASE("eighth note delay echoes at the tempo", "[mixer]")
{
    Rig rig{20000};
    rig.feed(2, 0.5f, 0, 1);
    StripSettings sent{0.0f, -1.0f};
    sent.delaySend = 1.0f;
    rig.mixer->setStrip(2, sent);
    EffectSettings effects;
    effects.delayDivision = 6;
    effects.delayFeedback = 0.0f;
    rig.mixer->setEffects(effects, 120.0);
    rig.run();

    REQUIRE(rig.busLeft[0][0] == 0.5f);
    for (std::size_t i = 1; i < 12000; ++i)
        REQUIRE(rig.busLeft[0][i] == 0.0f);
    REQUIRE(rig.busLeft[0][12000] > 0.2f);
}

TEST_CASE("reverb and rumble add tails, rumble stays low and ducked", "[mixer]")
{
    Rig dry{48000};
    dry.feed(2, 0.5f, 0, 2400);
    dry.run();
    REQUIRE(peakOf(dry.busLeft[0], 2400) == 0.0f);

    Rig wet{48000};
    wet.feed(2, 0.5f, 0, 2400);
    StripSettings sent;
    sent.reverbSend = 1.0f;
    wet.mixer->setStrip(2, sent);
    wet.run();
    REQUIRE(peakOf(wet.busLeft[0], 4800) > 0.001f);

    ATD::Dsp::WhiteNoise noise{3};
    Rig rumble{48000};
    for (int i = 0; i < 2400; ++i)
        rumble.feed(duckingPad, 0.5f * noise.next(), i, i + 1);
    StripSettings kick;
    kick.rumbleSend = 1.0f;
    rumble.mixer->setStrip(duckingPad, kick);
    EffectSettings effects;
    effects.rumbleAmount = 1.0f;
    effects.rumbleTone = 100.0f;
    rumble.mixer->setEffects(effects, 138.0);
    rumble.run({{24000, duckingPad, 1.0f}});

    const auto& output = rumble.busLeft[0];
    REQUIRE(peakOf(output, 4800) > 0.001f);
    auto steps = 0.0f;
    for (std::size_t i = 4801; i < 20000; ++i)
        steps = std::max(steps, std::abs(output[i] - output[i - 1]));
    REQUIRE(steps < 0.1f * peakOf(output, 4800));
    REQUIRE(std::abs(output[24047]) < 1.0e-6f);
}

TEST_CASE("everything at maximum stays finite and under the ceiling", "[mixer]")
{
    Rig rig{96000};
    ATD::Dsp::WhiteNoise noise{9};
    std::vector<TriggerEvent> events;
    for (std::size_t pad = 0; pad < static_cast<std::size_t>(padCount); ++pad)
    {
        for (int i = 0; i < rig.length; ++i)
            rig.feed(pad, noise.next(), i, i + 1);
        StripSettings loud{6.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f};
        rig.mixer->setStrip(static_cast<int>(pad), loud);
    }
    for (int i = 0; i < rig.length; i += 6000)
        events.push_back({i, duckingPad, 1.0f});
    rig.mixer->setEffects({0, 0.95f, 1.0f, 0.0f, 1.0f, 250.0f, 0.02f}, 200.0);
    rig.mixer->setMaster({12.0f, 12.0f, 12.0f, 1.0f, 1.0f, 6.0f});
    rig.run(events);

    const auto ceiling = decibelsToGain(MasterChain::ceilingDecibels);
    for (const auto* channel : {&rig.busLeft[0], &rig.busRight[0]})
    {
        REQUIRE(std::all_of(channel->begin(), channel->end(), [](float v) { return std::isfinite(v); }));
        REQUIRE(peakOf(*channel) <= ceiling);
    }
}

TEST_CASE("mixer output does not depend on the block size", "[mixer]")
{
    const auto render = [](int blockSize)
    {
        Rig rig{16384};
        ATD::Dsp::WhiteNoise noise{12};
        for (const auto pad : {0u, 4u, 6u})
            for (int i = 0; i < rig.length; ++i)
                rig.feed(pad, 0.3f * noise.next(), i, i + 1);
        StripSettings strip{-3.0f, 0.4f, 0.5f, 0.5f, 0.5f, 0.8f};
        for (const auto pad : {0, 4, 6})
            rig.mixer->setStrip(pad, strip);
        rig.mixer->setEffects({3, 0.6f, 0.7f, 0.4f, 0.8f, 120.0f, 0.1f}, 140.0);
        rig.mixer->setMaster({3.0f, -2.0f, 4.0f, 0.7f, 0.5f, 0.0f});
        rig.run({{0, 0, 1.0f}, {5000, 0, 1.0f}, {11111, 0, 1.0f}}, blockSize);
        return std::pair{rig.busLeft, rig.busRight};
    };
    const auto reference = render(0);
    for (const auto size : {1, 33, 128, 1024})
        REQUIRE(render(size) == reference);
}
