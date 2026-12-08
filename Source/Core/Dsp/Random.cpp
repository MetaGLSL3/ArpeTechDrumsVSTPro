#include "Core/Dsp/Random.h"

namespace ATD::Dsp
{
namespace
{
std::uint64_t splitMix(std::uint64_t& state) noexcept
{
    state += 0x9E3779B97F4A7C15ULL;
    auto mixed = state;
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9ULL;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBULL;
    return mixed ^ (mixed >> 31);
}

constexpr int floatMantissaBits = 24;
constexpr float unitScale = 1.0f / static_cast<float>(1 << floatMantissaBits);
}

Random::Random(std::uint64_t seed) noexcept
{
    setSeed(seed);
}

void Random::setSeed(std::uint64_t seed) noexcept
{
    first = splitMix(seed);
    second = splitMix(seed);
}

std::uint64_t Random::next() noexcept
{
    auto x = first;
    const auto y = second;
    first = y;
    x ^= x << 23;
    second = x ^ y ^ (x >> 17) ^ (y >> 26);
    return second + y;
}

float Random::nextUnit() noexcept
{
    return static_cast<float>(next() >> (64 - floatMantissaBits)) * unitScale;
}

float Random::nextBipolar() noexcept
{
    return 2.0f * nextUnit() - 1.0f;
}
}
