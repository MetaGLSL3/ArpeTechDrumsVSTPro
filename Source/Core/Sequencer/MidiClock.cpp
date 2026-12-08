#include "Core/Sequencer/MidiClock.h"

#include <algorithm>
#include <cmath>

namespace ATD::Sequencer
{
namespace
{
constexpr double minimumTempo = 40.0;
constexpr double maximumTempo = 300.0;
constexpr int ticksBeforeEstimate = 6;
}

void ClockGenerator::locate(double quarters) noexcept
{
    next = static_cast<std::int64_t>(std::ceil(quarters * clockTicksPerQuarter - tolerance));
}

void ClockFollower::reset() noexcept
{
    count = 0;
    head = 0;
    ticks = 0;
    bpm = 0.0;
    running = false;
    started = false;
}

void ClockFollower::receive(std::uint8_t status, std::int64_t sampleTime, double sampleRate) noexcept
{
    if (status == clockStart)
    {
        ticks = 0;
        running = true;
        started = true;
    }
    else if (status == clockContinue)
    {
        running = true;
    }
    else if (status == clockStop)
    {
        running = false;
    }
    else if (status == clockTick)
    {
        times[static_cast<std::size_t>(head)] = sampleTime;
        head = (head + 1) % (window + 1);
        count = std::min(count + 1, window + 1);
        if (count > ticksBeforeEstimate)
        {
            const auto newest = times[static_cast<std::size_t>((head + window) % (window + 1))];
            const auto oldest = times[static_cast<std::size_t>((head + window + 1 - count) % (window + 1))];
            const auto span = static_cast<double>(newest - oldest) / (count - 1);
            if (span > 0.0)
                bpm = std::clamp(60.0 * sampleRate / (span * clockTicksPerQuarter), minimumTempo, maximumTempo);
        }
        if (running)
            ++ticks;
    }
}

double ClockFollower::quarters() const noexcept
{
    return static_cast<double>(std::max<std::int64_t>(ticks - 1, 0)) / clockTicksPerQuarter;
}

bool ClockFollower::takeStart() noexcept
{
    const auto result = started;
    started = false;
    return result;
}
}
