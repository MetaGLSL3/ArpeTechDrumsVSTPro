#pragma once

#include "Core/Engine/Pad.h"

#include <array>
#include <cstdint>

namespace ATD::Sequencer
{
inline constexpr int trackCount = Engine::padCount;
inline constexpr int maximumSteps = 64;
inline constexpr int patternCount = 16;
inline constexpr int songCapacity = 64;
inline constexpr int maximumRepeats = 16;
inline constexpr int maximumRatchet = 8;
inline constexpr int maximumVelocity = 127;

enum class Rate : std::uint8_t
{
    eighth,
    sixteenth,
    sixteenthTriplet,
    thirtySecond
};

enum class Direction : std::uint8_t
{
    forward,
    reverse,
    pingPong,
    random
};

enum class Condition : std::uint8_t
{
    always,
    firstOfTwo,
    secondOfTwo,
    firstOfFour,
    fourthOfFour,
    fill,
    notFill
};

struct Step
{
    bool on{};
    std::uint8_t velocity{100};
    std::uint8_t probability{100};
    std::int8_t microTiming{};
    std::uint8_t ratchet{1};
    Condition condition{Condition::always};
    bool accent{};
    Engine::StepLocks locks{};

    bool operator==(const Step&) const = default;
};

struct Track
{
    std::array<Step, maximumSteps> steps{};
    int length{16};
    Rate rate{Rate::sixteenth};
    Direction direction{Direction::forward};
    bool mute{};
    bool solo{};

    bool operator==(const Track&) const = default;
};

struct Pattern
{
    std::array<Track, trackCount> tracks{};

    bool operator==(const Pattern&) const = default;
};

using Bank = std::array<Pattern, patternCount>;

struct SongEntry
{
    int pattern{};
    int repeats{1};
};

struct Song
{
    std::array<SongEntry, songCapacity> entries{};
    int length{};
};

constexpr double stepQuarters(Rate rate) noexcept
{
    switch (rate)
    {
        case Rate::eighth: return 0.5;
        case Rate::sixteenthTriplet: return 1.0 / 6.0;
        case Rate::thirtySecond: return 0.125;
        case Rate::sixteenth: break;
    }
    return 0.25;
}

double patternQuarters(const Pattern& pattern) noexcept;
}
