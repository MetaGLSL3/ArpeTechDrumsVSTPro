#pragma once

#include "Plugin/SampleLibrary.h"

#include <vector>

namespace ATD
{
struct SoundEntry
{
    juce::String id;
    juce::String name;
    int category{};
    int family{};
    int rootNote{};
};

const std::vector<SoundEntry>& soundCatalogue();
const SoundEntry* findSound(const juce::String& id);
juce::String randomSoundInCategory(int category, std::uint64_t seed);
PadSources smartKit(const PadSources& current, std::uint32_t lockedPads, const std::vector<PadSources>& styleKits,
                    std::uint64_t seed);
bool subTuneForKick(const PadSources& pads, float kickTune, float& subTune);
}
