#include "Core/Engine/MasterChain.h"

#include "Core/Dsp/Math.h"

namespace ATD::Engine
{
namespace
{
constexpr float limiterReleaseSeconds = 0.08f;
constexpr float thresholdAtRest = -6.0f;
constexpr float thresholdRange = 18.0f;
constexpr float ratioRange = 3.0f;
constexpr float makeupRange = 4.0f;
constexpr float saturationScale = 0.4f;
}

void MasterChain::prepare(float newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    limiter.set(ceilingDecibels, limiterReleaseSeconds, sampleRate);
    set(settings);
    reset();
}

void MasterChain::set(const MasterSettings& newSettings) noexcept
{
    settings = newSettings;
    for (auto& equaliser : equalisers)
        equaliser.set(settings.lowDecibels, settings.midDecibels, settings.highDecibels, sampleRate);
    for (auto& saturator : saturators)
        saturator.set(settings.saturation * saturationScale);

    const auto amount = std::clamp(settings.compression, 0.0f, 1.0f);
    compressor.set({thresholdAtRest - thresholdRange * amount, 1.0f + ratioRange * amount, 0.01f, 0.12f,
                    makeupRange * amount},
                   sampleRate);
    volume = Dsp::decibelsToGain(settings.volumeDecibels);
}

Dsp::StereoSample MasterChain::process(Dsp::StereoSample input) noexcept
{
    Dsp::StereoSample signal{equalisers[0].process(input.left), equalisers[1].process(input.right)};
    if (settings.compression > 0.0f)
        signal = compressor.process(signal);
    if (saturators[0].isActive())
        signal = {saturators[0].process(signal.left), saturators[1].process(signal.right)};
    return limiter.process({signal.left * volume, signal.right * volume});
}

void MasterChain::reset() noexcept
{
    for (auto& equaliser : equalisers)
        equaliser.reset();
    for (auto& saturator : saturators)
        saturator.reset();
    compressor.reset();
    limiter.reset();
}
}
