#pragma once

#include "Core/Sequencer/Clock.h"
#include "Core/Sequencer/Pattern.h"

#include <span>

namespace ATD::Sequencer
{
struct Event
{
    int offset{};
    int track{};
    float velocity{};
    Engine::StepLocks locks{};

    bool operator==(const Event&) const = default;
};

struct Settings
{
    float swingPercent{50.0f};
    float humanize{};
    bool fill{};
    std::uint64_t seed{1};
};

enum class Quantize
{
    step,
    beat,
    bar
};

class Sequencer
{
public:
    void setSettings(const Settings& newSettings) noexcept { settings = newSettings; }
    void setSongMode(bool enabled) noexcept { songMode = enabled; }
    void selectPattern(int index) noexcept;
    void queuePattern(int index, double nowQuarters, Quantize quantize) noexcept;
    void commitQueued() noexcept;
    int currentPattern() const noexcept { return audible; }
    int queuedPattern() const noexcept { return queued; }

    int playhead(const Bank& bank, const Song& song, double quarters,
                 std::array<int, trackCount>& steps) const noexcept;
    int process(const Bank& bank, const Song& song, const Clock& clock, int sampleCount,
                std::span<Event> output) noexcept;

private:
    struct Segment
    {
        int pattern;
        double origin;
        double begin;
        double end;
    };

    struct Window
    {
        std::int64_t first;
        std::int64_t last;
        double samplesPerQuarter;
        double sampleRate;
    };

    void generate(const Pattern& pattern, const Segment& segment, const Window& window, std::span<Event> output,
                  int& count) const noexcept;
    void generateSong(const Bank& bank, const Song& song, const Window& window, std::span<Event> output,
                      int& count) const noexcept;

    Settings settings;
    bool songMode{};
    int current{};
    int queued{-1};
    int audible{};
    double switchQuarters{};
};
}
