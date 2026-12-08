#include "Core/Dsp/Oscillators.h"

#include "Core/Dsp/Math.h"

namespace ATD::Dsp
{
namespace
{
constexpr float maximumIncrement = 0.49f;

float polyBlep(float position, float increment) noexcept
{
    if (increment <= 0.0f)
        return 0.0f;
    if (position < increment)
    {
        const auto t = position / increment;
        return t + t - t * t - 1.0f;
    }
    if (position > 1.0f - increment)
    {
        const auto t = (position - 1.0f) / increment;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}
}

void Phase::setIncrement(float frequency, float sampleRate) noexcept
{
    step = std::clamp(frequency / sampleRate, 0.0f, maximumIncrement);
}

float Phase::advance() noexcept
{
    const auto position = current;
    current += step;
    if (current >= 1.0f)
        current -= 1.0f;
    return position;
}

float SineOscillator::next(float phaseModulation) noexcept
{
    return std::sin(twoPi * phase.advance() + phaseModulation);
}

float SawOscillator::next() noexcept
{
    const auto position = phase.advance();
    return 2.0f * position - 1.0f - polyBlep(position, phase.increment());
}

float SquareOscillator::next() noexcept
{
    const auto position = phase.advance();
    const auto shifted = position < 0.5f ? position + 0.5f : position - 0.5f;
    const auto naive = position < 0.5f ? 1.0f : -1.0f;
    return naive + polyBlep(position, phase.increment()) - polyBlep(shifted, phase.increment());
}

void FmOscillator::setFrequencies(float carrier, float modulator, float sampleRate) noexcept
{
    carrierOscillator.setFrequency(carrier, sampleRate);
    modulatorOscillator.setFrequency(modulator, sampleRate);
}

void FmOscillator::reset() noexcept
{
    carrierOscillator.reset();
    modulatorOscillator.reset();
}

float FmOscillator::next(float index) noexcept
{
    return carrierOscillator.next(index * modulatorOscillator.next());
}

void MetallicCluster::setTune(float tune, float sampleRate) noexcept
{
    for (std::size_t i = 0; i < oscillators.size(); ++i)
        oscillators[i].setFrequency(baseFrequencies[i] * tune, sampleRate);
}

void MetallicCluster::reset() noexcept
{
    for (auto& oscillator : oscillators)
        oscillator.reset();
}

float MetallicCluster::next() noexcept
{
    auto sum = 0.0f;
    for (auto& oscillator : oscillators)
        sum += oscillator.next();
    return sum / static_cast<float>(oscillators.size());
}
}
