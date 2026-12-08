#pragma once

#include <cstdint>
#include <vector>

namespace ATD::Forge
{
struct Audio
{
    std::vector<float> left;
    std::vector<float> right;
};

inline constexpr int factorySampleRate = 48000;
inline constexpr int factoryBits = 24;

std::vector<std::uint8_t> encodeWav(const Audio& audio);
}
