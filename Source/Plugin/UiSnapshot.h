#pragma once

#include "Core/Engine/Pad.h"

#include <array>
#include <cstdint>

namespace ATD
{
struct UiSnapshot
{
    bool playing{};
    double quarters{};
    int pattern{};
    std::array<int, Engine::padCount> steps{};
    std::array<float, Engine::padCount> padLevels{};
    std::array<std::uint32_t, Engine::padCount> padHits{};
    std::array<float, 2> peak{};
    std::array<float, 2> rms{};
    int voices{};
    float cpuLoad{};
};
}
