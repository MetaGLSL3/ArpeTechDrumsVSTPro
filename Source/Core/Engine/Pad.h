#pragma once

#include "Core/Forge/Catalog.h"

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace ATD::Engine
{
inline constexpr int padCount = 16;
inline constexpr int layerCount = 2;
inline constexpr int chokeGroupCount = 8;
inline constexpr int firstPadNote = 36;

struct Sample
{
    std::vector<float> left;
    std::vector<float> right;
    float sampleRate{48000.0f};
};

struct Layer
{
    const Sample* sample{};
    float gain{1.0f};
    float tuneSemitones{};
};

struct StepLocks
{
    static constexpr std::uint8_t pitchBit = 1;
    static constexpr std::uint8_t decayBit = 2;
    static constexpr std::uint8_t cutoffBit = 4;
    static constexpr std::uint8_t panBit = 8;
    static constexpr std::uint8_t startBit = 16;

    std::uint8_t mask{};
    float pitchSemitones{};
    float decaySeconds{};
    float cutoff{};
    float pan{};
    float startFraction{};

    bool has(std::uint8_t bit) const noexcept { return (mask & bit) != 0; }
    bool operator==(const StepLocks&) const = default;
};

enum class PadFilter
{
    off,
    lowPass,
    highPass,
    bandPass
};

struct PadSettings
{
    std::array<Layer, layerCount> layers{};
    float tuneSemitones{};
    float startFraction{};
    bool reverse{};
    float attackSeconds{};
    float holdSeconds{2.0f};
    float decaySeconds{8.0f};
    PadFilter filter{PadFilter::off};
    float cutoff{20000.0f};
    float resonance{0.707f};
    float drive{};
    float crush{};
    float velocitySensitivity{0.7f};
    float velocityToCutoff{};
    float velocityToPitchSemitones{};
    int chokeGroup{};
};

struct PadDefault
{
    std::string_view name;
    Forge::Category category;
    int chokeGroup;
};

inline constexpr std::array<PadDefault, padCount> padDefaults{{
    {"Kick", Forge::Category::kick, 0},
    {"Rim", Forge::Category::rim, 0},
    {"Snare", Forge::Category::snare, 0},
    {"Clap", Forge::Category::clap, 0},
    {"Sub", Forge::Category::sub, 0},
    {"Low Tom", Forge::Category::tom, 0},
    {"Closed Hat", Forge::Category::closedHat, 1},
    {"High Tom", Forge::Category::tom, 0},
    {"Perc 1", Forge::Category::percussion, 0},
    {"Perc 2", Forge::Category::percussion, 0},
    {"Open Hat", Forge::Category::openHat, 1},
    {"Perc 3", Forge::Category::percussion, 0},
    {"Ride", Forge::Category::ride, 0},
    {"Crash", Forge::Category::crash, 0},
    {"FX 1", Forge::Category::fx, 0},
    {"FX 2", Forge::Category::fx, 0},
}};

constexpr int padForNote(int note) noexcept
{
    return note >= firstPadNote && note < firstPadNote + padCount ? note - firstPadNote : -1;
}
}
