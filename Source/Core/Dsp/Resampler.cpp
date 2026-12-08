#include "Core/Dsp/Resampler.h"

#include <cmath>
#include <cstddef>

namespace ATD::Dsp
{
float readHermiteEdge(std::span<const float> samples, double position) noexcept
{
    const auto base = std::floor(position);
    const auto index = static_cast<std::ptrdiff_t>(base);
    const auto size = static_cast<std::ptrdiff_t>(samples.size());
    const auto at = [&](std::ptrdiff_t i) noexcept
    { return i >= 0 && i < size ? samples[static_cast<std::size_t>(i)] : 0.0f; };

    return hermite(at(index - 1), at(index), at(index + 1), at(index + 2), static_cast<float>(position - base));
}
}
