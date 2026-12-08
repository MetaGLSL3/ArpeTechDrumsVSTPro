#include "Core/Forge/Synth.h"

#include <algorithm>

namespace ATD::Forge
{
namespace
{
constexpr std::size_t shaperLatency = 15;
}

void applyDrive(Buffer& buffer, Dsp::ShaperType type, float drive)
{
    if (drive <= 0.0f)
        return;

    auto peak = 0.0f;
    for (const auto value : buffer)
        peak = std::max(peak, std::abs(value));
    if (peak <= 0.0f)
        return;

    Dsp::OversampledShaper shaper;
    Buffer shaped(buffer.size(), 0.0f);
    for (std::size_t i = 0; i < buffer.size() + shaperLatency; ++i)
    {
        const auto input = i < buffer.size() ? buffer[i] / peak : 0.0f;
        const auto output = shaper.process(type, input, drive);
        if (i >= shaperLatency)
            shaped[i - shaperLatency] = output;
    }
    buffer = std::move(shaped);
}

void applyCrush(Buffer& buffer, float bits, int hold)
{
    Dsp::BitCrusher crusher;
    crusher.set(bits, hold);
    auto peak = 0.0f;
    for (const auto value : buffer)
        peak = std::max(peak, std::abs(value));
    if (peak <= 0.0f)
        return;
    for (auto& value : buffer)
        value = crusher.process(value / peak) * peak;
}

void applyReverb(Buffer& buffer, float size, float amount, bool rightChannel)
{
    Dsp::Reverb reverb;
    reverb.prepare(rate);
    reverb.set(size, 0.45f);
    for (auto& value : buffer)
    {
        const auto wet = reverb.process({value, value});
        value += amount * (rightChannel ? wet.right : wet.left);
    }
}

void applyEcho(Buffer& buffer, float seconds, float gain)
{
    const auto delay = static_cast<std::size_t>(seconds * rate);
    for (auto i = delay; i < buffer.size(); ++i)
        buffer[i] += gain * buffer[i - delay];
}

void mix(Buffer& destination, const Buffer& source, float gain)
{
    for (std::size_t i = 0; i < std::min(destination.size(), source.size()); ++i)
        destination[i] += gain * source[i];
}
}
