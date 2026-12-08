#pragma once

#include "Plugin/Processor.h"

#include <vector>

namespace ATD
{
struct ExportSettings
{
    double sampleRate{48000.0};
    bool wholeSong{};
    bool stems{};
};

struct ExportRender
{
    std::vector<juce::AudioBuffer<float>> buses;
};

ExportRender renderOffline(Processor& source, const ExportSettings& settings);
std::vector<juce::File> exportAudio(Processor& source, const ExportSettings& settings, const juce::File& destination);
}
