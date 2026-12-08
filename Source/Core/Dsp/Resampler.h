#pragma once

#include <span>

namespace ATD::Dsp
{
float hermite(float previous, float current, float next, float afterNext, float fraction) noexcept;
float readHermite(std::span<const float> samples, double position) noexcept;
}
