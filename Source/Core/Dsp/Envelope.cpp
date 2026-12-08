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
    const auto curve = std::max(settings.curve, minimumCurve);
    floorValue = std::exp(-curve);
    decayScale = 1.0f / (1.0f - floorValue);
    decayRatio = std::exp(-static_cast<double>(curve) / static_cast<double>(decaySamples));
    decayValue = 1.0;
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

    const auto value = (static_cast<float>(decayValue) - floorValue) * decayScale;
    decayValue *= decayRatio;
    return value;
}
}
