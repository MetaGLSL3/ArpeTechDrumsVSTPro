#include "Core/Sequencer/Pattern.h"

#include <algorithm>

namespace ATD::Sequencer
{
double patternQuarters(const Pattern& pattern) noexcept
{
    auto longest = 0.0;
    for (const auto& track : pattern.tracks)
        longest = std::max(longest, std::clamp(track.length, 1, maximumSteps) * stepQuarters(track.rate));
    return longest;
}
}
