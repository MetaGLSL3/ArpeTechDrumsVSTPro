#include "Core/Sequencer/Clock.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace ATD::Sequencer
{
namespace
{
constexpr std::int64_t continuityTolerance = 1;
constexpr double slowestHostTempo = 20.0;
constexpr double fastestHostTempo = 999.0;
}

void Clock::prepare(double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    sample = 0;
}

void Clock::setTempo(double beatsPerMinute) noexcept
{
    const auto position = quarters();
    tempo = std::clamp(beatsPerMinute, minimumTempo, maximumTempo);
    setPosition(position);
}

void Clock::setPosition(double position) noexcept
{
    sample = std::llround(position * samplesPerQuarter());
}

bool Clock::followHost(double position, double beatsPerMinute) noexcept
{
    tempo = std::clamp(beatsPerMinute, slowestHostTempo, fastestHostTempo);
    const auto target = std::llround(position * samplesPerQuarter());
    if (std::llabs(target - sample) <= continuityTolerance)
        return false;
    sample = target;
    return true;
}
}
