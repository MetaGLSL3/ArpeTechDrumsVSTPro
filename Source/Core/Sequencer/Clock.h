#pragma once

#include <cstdint>

namespace ATD::Sequencer
{
class Clock
{
public:
    static constexpr double minimumTempo = 60.0;
    static constexpr double maximumTempo = 200.0;

    void prepare(double newSampleRate) noexcept;
    void setTempo(double beatsPerMinute) noexcept;
    void setPosition(double quarters) noexcept;
    void followHost(double quarters, double beatsPerMinute) noexcept;
    void advance(int samples) noexcept { sample += samples; }

    std::int64_t samplePosition() const noexcept { return sample; }
    double samplesPerQuarter() const noexcept { return sampleRate * 60.0 / tempo; }
    double rate() const noexcept { return sampleRate; }
    double quarters() const noexcept { return static_cast<double>(sample) / samplesPerQuarter(); }

private:
    double sampleRate{48000.0};
    double tempo{138.0};
    std::int64_t sample{};
};
}
