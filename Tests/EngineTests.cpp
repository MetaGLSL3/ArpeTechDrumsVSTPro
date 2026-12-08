#include "Core/Dsp/Math.h"
#include "Core/Dsp/Noise.h"
#include "Core/Engine/VoiceEngine.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace ATD::Engine;

namespace
{
constexpr float sampleRate = 48000.0f;

struct Rig
{
    std::vector<std::vector<float>> left;
    std::vector<std::vector<float>> right;
    VoiceEngine engine;

    explicit Rig(int length)
        : left(padCount, std::vector<float>(static_cast<std::size_t>(length), 0.0f)), right(left)
    {
        engine.prepare(sampleRate);
    }

    PadBuffers buffers(int offset)
    {
        PadBuffers result{};
        for (std::size_t pad = 0; pad < result.size(); ++pad)
            result[pad] = {left[pad].data() + offset, right[pad].data() + offset};
        return result;
    }

    void run(const std::vector<TriggerEvent>& events, int offset, int count)
    {
        engine.process(events, buffers(offset), count);
    }
};

Sample constantSample(std::size_t length, float value, std::size_t rampLength = 0)
{
    Sample sample;
    sample.left.assign(length, value);
    for (std::size_t i = 0; i < rampLength; ++i)
        sample.left[i] = value * static_cast<float>(i + 1) / static_cast<float>(rampLength);
    return sample;
}

PadSettings settingsFor(const Sample& sample)
{
    PadSettings settings;
    settings.layers[0].sample = &sample;
    return settings;
}

std::size_t firstSounding(const std::vector<float>& data)
{
    return static_cast<std::size_t>(
        std::find_if(data.begin(), data.end(), [](float v) { return v != 0.0f; }) - data.begin());
}

std::size_t soundingLength(const std::vector<float>& data)
{
    return static_cast<std::size_t>(std::count_if(data.begin(), data.end(), [](float v) { return v != 0.0f; }));
}
}

TEST_CASE("trigger starts on its exact sample", "[engine]")
{
    const auto sample = constantSample(100, 0.5f);
    for (const auto offset : {0, 1, 37, 255})
    {
        Rig rig{512};
        rig.engine.setPad(0, settingsFor(sample));
        rig.run({{offset, 0, 1.0f}}, 0, 512);
        REQUIRE(firstSounding(rig.left[0]) == static_cast<std::size_t>(offset));
        REQUIRE(rig.left[0][static_cast<std::size_t>(offset)] == 0.5f);
        REQUIRE(rig.right[0] == rig.left[0]);
    }
}

TEST_CASE("one octave up halves the length", "[engine]")
{
    const auto sample = constantSample(4801, 0.5f);
    Rig rig{8192};
    auto settings = settingsFor(sample);
    rig.engine.setPad(0, settings);
    settings.tuneSemitones = 12.0f;
    rig.engine.setPad(1, settings);
    rig.run({{0, 0, 1.0f}, {0, 1, 1.0f}}, 0, 8192);

    REQUIRE(soundingLength(rig.left[0]) == 4801);
    REQUIRE(std::abs(static_cast<int>(soundingLength(rig.left[1])) - 2400) <= 1);
}

TEST_CASE("closed hat chokes the open hat within five milliseconds", "[engine]")
{
    const auto sample = constantSample(48000, 0.5f);
    Rig rig{4096};
    auto settings = settingsFor(sample);
    settings.chokeGroup = padDefaults[10].chokeGroup;
    rig.engine.setPad(10, settings);
    settings.chokeGroup = padDefaults[6].chokeGroup;
    rig.engine.setPad(6, settings);
    rig.run({{0, 10, 1.0f}, {1000, 6, 1.0f}}, 0, 4096);

    REQUIRE(rig.left[10][999] == 0.5f);
    REQUIRE(rig.left[10][1100] > 0.0f);
    for (std::size_t i = 1240; i < 4096; ++i)
        REQUIRE(std::abs(rig.left[10][i]) < 1.0e-4f);
    REQUIRE(rig.left[6][4000] == 0.5f);
}

TEST_CASE("voice stealing is bounded and free of clicks", "[engine]")
{
    const auto sample = constantSample(48000, 1.0f / 64.0f, 480);
    Rig rig{4096};
    rig.engine.setPad(0, settingsFor(sample));
    rig.engine.setPad(1, settingsFor(sample));

    std::vector<TriggerEvent> first(64, {0, 0, 1.0f});
    rig.run(first, 0, 2048);
    REQUIRE(rig.engine.activeVoiceCount() == 64);

    std::vector<TriggerEvent> burst(200, {0, 1, 1.0f});
    rig.run(burst, 2048, 2048);
    REQUIRE(rig.engine.activeVoiceCount() == VoiceEngine::maximumVoices);

    auto worst = 0.0f;
    for (std::size_t i = 1; i < 4096; ++i)
    {
        const auto current = rig.left[0][i] + rig.left[1][i];
        const auto previous = rig.left[0][i - 1] + rig.left[1][i - 1];
        worst = std::max(worst, std::abs(current - previous));
    }
    REQUIRE(worst <= 0.5f);
    REQUIRE_FALSE(rig.engine.isPadSounding(0));
}

TEST_CASE("stealing prefers the quietest releasing voice", "[engine]")
{
    const auto sample = constantSample(48000, 0.01f);
    Rig rig{2048};
    auto held = settingsFor(sample);
    rig.engine.setPad(0, held);
    auto releasing = held;
    releasing.holdSeconds = 0.0f;
    releasing.decaySeconds = 1.0f;
    rig.engine.setPad(1, releasing);

    std::vector<TriggerEvent> events(63, {0, 0, 1.0f});
    events.push_back({0, 1, 1.0f});
    rig.run(events, 0, 1024);
    rig.run({{0, 0, 1.0f}}, 1024, 1024);

    REQUIRE_FALSE(rig.engine.isPadSounding(1));
}

TEST_CASE("pad processing options shape the voice", "[engine]")
{
    Sample ramp;
    for (int i = 0; i < 1000; ++i)
        ramp.left.push_back(static_cast<float>(i + 1) / 1000.0f);

    Rig rig{2048};
    auto reversed = settingsFor(ramp);
    reversed.reverse = true;
    rig.engine.setPad(0, reversed);
    auto offset = settingsFor(ramp);
    offset.startFraction = 0.5f;
    rig.engine.setPad(1, offset);
    auto soft = settingsFor(ramp);
    soft.velocitySensitivity = 1.0f;
    rig.engine.setPad(2, soft);
    auto layered = settingsFor(ramp);
    layered.layers[1] = {&ramp, 0.5f, 0.0f};
    rig.engine.setPad(3, layered);
    auto driven = settingsFor(ramp);
    driven.drive = 1.0f;
    driven.crush = 0.5f;
    driven.filter = PadFilter::lowPass;
    driven.cutoff = 500.0f;
    rig.engine.setPad(4, driven);
    rig.run({{0, 0, 1.0f}, {0, 1, 1.0f}, {0, 2, 0.5f}, {0, 3, 1.0f}, {0, 4, 1.0f}}, 0, 2048);

    REQUIRE(rig.left[0][0] == 1.0f);
    REQUIRE(rig.left[1][0] == 0.501f);
    REQUIRE(rig.left[2][999] == 0.5f);
    REQUIRE(rig.left[3][999] == 1.5f);
    for (const auto value : rig.left[4])
        REQUIRE((std::isfinite(value) && std::abs(value) <= 1.2f));
}

TEST_CASE("block size never changes the output", "[engine]")
{
    ATD::Dsp::WhiteNoise noise{4};
    Sample sample;
    sample.sampleRate = 44100.0f;
    for (int i = 0; i < 6000; ++i)
    {
        sample.left.push_back(0.3f * noise.next());
        sample.right.push_back(0.3f * noise.next());
    }
    auto settings = settingsFor(sample);
    settings.tuneSemitones = 3.5f;
    settings.filter = PadFilter::bandPass;
    settings.cutoff = 2000.0f;
    settings.drive = 0.4f;
    settings.crush = 0.3f;
    settings.holdSeconds = 0.02f;
    settings.decaySeconds = 0.1f;
    settings.chokeGroup = 2;

    constexpr int length = 16384;
    std::vector<TriggerEvent> timeline;
    for (int i = 0; i < 90; ++i)
        timeline.push_back({i * 181, i % 3, 0.2f + 0.8f * static_cast<float>(i % 5) / 4.0f});

    const auto renderWith = [&](auto nextSize)
    {
        Rig rig{length};
        for (int pad = 0; pad < 3; ++pad)
            rig.engine.setPad(pad, settings);
        for (int position = 0; position < length;)
        {
            const auto count = std::min(nextSize(), length - position);
            std::vector<TriggerEvent> events;
            for (const auto& event : timeline)
                if (event.offset >= position && event.offset < position + count)
                    events.push_back({event.offset - position, event.pad, event.velocity});
            rig.run(events, position, count);
            position += count;
        }
        return std::pair{rig.left, rig.right};
    };

    const auto reference = renderWith([] { return length; });
    for (const auto size : {1, 32, 128, 1024})
        REQUIRE(renderWith([size] { return size; }) == reference);
    ATD::Dsp::Random random{8};
    REQUIRE(renderWith([&] { return 1 + static_cast<int>(random.next() % 700); }) == reference);
}

TEST_CASE("default pad map follows the note layout", "[engine]")
{
    REQUIRE(padForNote(36) == 0);
    REQUIRE(padForNote(51) == 15);
    REQUIRE(padForNote(35) == -1);
    REQUIRE(padForNote(52) == -1);
    REQUIRE(padDefaults[6].chokeGroup == 1);
    REQUIRE(padDefaults[10].chokeGroup == 1);
}
