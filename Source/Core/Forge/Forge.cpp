#include "Core/Forge/Forge.h"

#include <algorithm>

namespace ATD::Forge
{
namespace
{
constexpr float peakDecibels = -1.0f;
constexpr float fadeSeconds = 0.005f;
constexpr float blockerFrequency = 8.0f;
constexpr std::uint64_t soundSeed = 0x415444534E440000ULL;

void blockDirectCurrent(Buffer& buffer)
{
    const auto pole = 1.0f - Dsp::twoPi * blockerFrequency / rate;
    auto previousInput = 0.0f;
    auto previousOutput = 0.0f;
    for (auto& value : buffer)
    {
        const auto input = value;
        previousOutput = Dsp::flushDenormal(input - previousInput + pole * previousOutput);
        previousInput = input;
        value = previousOutput;
    }
}

float fadeWindow(std::size_t index, std::size_t size) noexcept
{
    const auto fade = std::min(static_cast<std::size_t>(fadeSeconds * rate), size / 2);
    const auto remaining = size - 1 - index;
    return remaining < fade ? static_cast<float>(remaining) / static_cast<float>(fade) : 1.0f;
}

void removeOffset(Buffer& buffer)
{
    auto sum = 0.0;
    auto weight = 0.0;
    for (std::size_t i = 0; i < buffer.size(); ++i)
    {
        buffer[i] *= fadeWindow(i, buffer.size());
        sum += buffer[i];
        weight += fadeWindow(i, buffer.size());
    }
    const auto offset = static_cast<float>(sum / weight);
    for (std::size_t i = 0; i < buffer.size(); ++i)
        buffer[i] -= offset * fadeWindow(i, buffer.size());
}

void normalise(Audio& audio)
{
    auto peak = 0.0f;
    for (const auto* channel : {&audio.left, &audio.right})
        for (const auto value : *channel)
            peak = std::max(peak, std::abs(value));
    if (peak <= 0.0f)
        return;
    const auto gain = Dsp::decibelsToGain(peakDecibels) / peak;
    for (auto* channel : {&audio.left, &audio.right})
        for (auto& value : *channel)
            value *= gain;
}

Buffer renderChannel(const SoundSpec& spec, bool rightChannel)
{
    const auto seed = soundSeed + static_cast<std::uint64_t>(spec.category) * 1000 +
                      static_cast<std::uint64_t>(spec.family * variationCount + spec.variation);
    Voice voice{spec, Dsp::Random{seed}, seed * 31 + (rightChannel ? 7919U : 0U), rightChannel};
    Buffer buffer(static_cast<std::size_t>(std::lround(spec.seconds * rate)), 0.0f);

    switch (spec.category)
    {
        case Category::kick: renderKick(buffer, voice); break;
        case Category::sub: renderSub(buffer, voice); break;
        case Category::snare: renderSnare(buffer, voice); break;
        case Category::clap: renderClap(buffer, voice); break;
        case Category::rim: renderRim(buffer, voice); break;
        case Category::closedHat:
        case Category::openHat:
        case Category::ride:
        case Category::crash: renderMetal(buffer, voice); break;
        case Category::tom: renderTom(buffer, voice); break;
        case Category::percussion: renderPercussion(buffer, voice); break;
        case Category::fx: renderFx(buffer, voice); break;
    }

    blockDirectCurrent(buffer);
    removeOffset(buffer);
    return buffer;
}
}

Audio renderSound(const SoundSpec& spec)
{
    Audio audio;
    audio.left = renderChannel(spec, false);
    if (categoryInfo(spec.category).stereo)
        audio.right = renderChannel(spec, true);
    normalise(audio);
    return audio;
}
}
