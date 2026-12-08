#include "Core/Dsp/Envelope.h"

#include "Core/Dsp/Math.h"

namespace ATD::Dsp
{
namespace
{
constexpr float minimumCurve = 0.01f;

int toSamples(float seconds, float sampleRate) noexcept
{
    return static_cast<int>(std::lround(std::max(seconds, 0.0f) * sampleRate));
}
}

void Envelope::trigger(const EnvelopeSettings& settings, float sampleRate) noexcept
{
    attackSamples = toSamples(settings.attackSeconds, sampleRate);
    holdSamples = toSamples(settings.holdSeconds, sampleRate);
    decaySamples = std::max(1, toSamples(settings.decaySeconds, sampleRate));
    totalSamples = attackSamples + holdSamples + decaySamples;
    decayCurve = std::max(settings.curve, minimumCurve);
    position = 0;
}

float Envelope::next() noexcept
{
    if (!isActive())
        return 0.0f;

    const auto index = position++;
    if (index < attackSamples)
        return static_cast<float>(index) / static_cast<float>(attackSamples);
    if (index < attackSamples + holdSamples)
        return 1.0f;

    const auto progress = static_cast<float>(index - attackSamples - holdSamples) / static_cast<float>(decaySamples);
    const auto floorValue = std::exp(-decayCurve);
    return (std::exp(-decayCurve * progress) - floorValue) / (1.0f - floorValue);
}
}
