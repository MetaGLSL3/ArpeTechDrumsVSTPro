#pragma once

#include <cstdint>

namespace ATD::Dsp
{
class Random
{
public:
    explicit Random(std::uint64_t seed = 0) noexcept;

    void setSeed(std::uint64_t seed) noexcept;
    std::uint64_t next() noexcept;
    float nextUnit() noexcept;
    float nextBipolar() noexcept;

private:
    std::uint64_t first{};
    std::uint64_t second{};
};
}
