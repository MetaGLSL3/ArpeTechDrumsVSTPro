#pragma once

#include "Core/Dsp/Random.h"

#include <array>

namespace ATD::Dsp
{
class WhiteNoise
{
public:
    explicit WhiteNoise(std::uint64_t seed = 0) noexcept : random(seed) {}
    float next() noexcept { return random.nextBipolar(); }

private:
    Random random;
};

class PinkNoise
{
public:
    explicit PinkNoise(std::uint64_t seed = 0) noexcept : white(seed) {}
    float next() noexcept;

private:
    WhiteNoise white;
    std::array<float, 7> state{};
};
}
