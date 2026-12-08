#pragma once

#include <cmath>
#include <cstddef>
#include <span>

namespace ATD::Dsp
{
inline float hermite(float previous, float current, float next, float afterNext, float fraction) noexcept
{
    const auto c1 = 0.5f * (next - previous);
    const auto c2 = previous - 2.5f * current + 2.0f * next - 0.5f * afterNext;
    const auto c3 = 0.5f * (afterNext - previous) + 1.5f * (current - next);
    return ((c3 * fraction + c2) * fraction + c1) * fraction + current;
}

float readHermiteEdge(std::span<const float> samples, double position) noexcept;

inline float readHermite(std::span<const float> samples, double position) noexcept
{
    const auto index = static_cast<std::ptrdiff_t>(position);
    if (position < 1.0 || index + 2 >= static_cast<std::ptrdiff_t>(samples.size()))
        return readHermiteEdge(samples, position);

    const auto* centre = samples.data() + index;
    return hermite(centre[-1], centre[0], centre[1], centre[2],
                   static_cast<float>(position - static_cast<double>(index)));
}
}
