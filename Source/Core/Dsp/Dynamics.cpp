#include "Core/Dsp/Dynamics.h"

#include "Core/Dsp/Math.h"

namespace ATD::Dsp
{
namespace
{
float peakOf(StereoSample sample) noexcept
{
    return std::max(std::abs(sample.left), std::abs(sample.right));
}
}

void Compressor::set(const CompressorSettings& newSettings, float sampleRate) noexcept
{
    settings = newSettings;
    settings.ratio = std::max(settings.ratio, 1.0f);
    attackCoefficient = onePoleCoefficient(settings.attackSeconds, sampleRate);
    releaseCoefficient = onePoleCoefficient(settings.releaseSeconds, sampleRate);
}

StereoSample Compressor::process(StereoSample input) noexcept
{
    const auto over = std::max(0.0f, gainToDecibels(peakOf(input)) - settings.thresholdDecibels);
    const auto target = over * (1.0f - 1.0f / settings.ratio);
    const auto coefficient = target > reduction ? attackCoefficient : releaseCoefficient;
    reduction = flushDenormal(target + coefficient * (reduction - target));
    const auto gain = decibelsToGain(settings.makeupDecibels - reduction);
    return {flushDenormal(input.left * gain), flushDenormal(input.right * gain)};
}

void Limiter::set(float ceilingDecibels, float releaseSeconds, float sampleRate) noexcept
{
    ceiling = decibelsToGain(ceilingDecibels);
    releaseCoefficient = onePoleCoefficient(releaseSeconds, sampleRate);
}

StereoSample Limiter::process(StereoSample input) noexcept
{
    const auto peak = peakOf(input);
    const auto target = peak > ceiling ? ceiling / peak : 1.0f;
    const auto released = 1.0f + releaseCoefficient * (gain - 1.0f);
    gain = std::min(target, released);
    return {std::clamp(input.left * gain, -ceiling, ceiling), std::clamp(input.right * gain, -ceiling, ceiling)};
}
}
