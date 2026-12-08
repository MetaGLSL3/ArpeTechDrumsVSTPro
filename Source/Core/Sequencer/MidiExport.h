#pragma once

#include "Core/Sequencer/Sequencer.h"

#include <vector>

namespace ATD::Sequencer
{
inline constexpr int ticksPerQuarter = 960;
inline constexpr int exportedNoteTicks = 120;

struct ExportRequest
{
    Settings settings;
    double tempo{138.0};
    int pattern{};
    bool wholeSong{};
};

std::vector<std::uint8_t> exportMidiFile(const Bank& bank, const Song& song, const ExportRequest& request);
}
