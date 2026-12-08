#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ATD::Dsp
{
inline constexpr float pi = std::numbers::pi_v<float>;
inline constexpr float twoPi = 2.0f * pi;
inline constexpr float denormalThreshold = 1.0e-15f;

inline float flushDenormal(float value) noexcept
{
    return std::abs(value) < denormalThreshold ? 0.0f : value;
}

inline float decibelsToGain(float decibels) noexcept
{
    return std::pow(10.0f, decibels / 20.0f);
}

inline float gainToDecibels(float gain) noexcept
{
    return 20.0f * std::log10(std::max(gain, denormalThreshold));
}

inline float onePoleCoefficient(float seconds, float sampleRate) noexcept
{
    return seconds <= 0.0f ? 0.0f : std::exp(-1.0f / (seconds * sampleRate));
}
}
