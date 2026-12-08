#pragma once

#include <array>
#include <cstdint>

namespace ATD::Sequencer
{
inline constexpr int clockTicksPerQuarter = 24;
inline constexpr std::uint8_t clockTick = 0xF8;
inline constexpr std::uint8_t clockStart = 0xFA;
inline constexpr std::uint8_t clockContinue = 0xFB;
inline constexpr std::uint8_t clockStop = 0xFC;

class ClockGenerator
{
public:
    void locate(double quarters) noexcept;

    template <typename Emit>
    void process(double quarters, double samplesPerQuarter, int sampleCount, Emit&& emit) noexcept
    {
        const auto end = quarters + static_cast<double>(sampleCount) / samplesPerQuarter;
        for (auto position = tickPosition(); position < end - tolerance; position = tickPosition())
        {
            const auto offset = static_cast<int>((position - quarters) * samplesPerQuarter + 0.5);
            emit(offset < 0 ? 0 : (offset >= sampleCount ? sampleCount - 1 : offset));
            ++next;
        }
    }

private:
    static constexpr double tolerance = 1.0e-9;

    double tickPosition() const noexcept { return static_cast<double>(next) / clockTicksPerQuarter; }

    std::int64_t next{};
};

class ClockFollower
{
public:
    void reset() noexcept;
    void receive(std::uint8_t status, std::int64_t sampleTime, double sampleRate) noexcept;

    bool isRunning() const noexcept { return running; }
    double tempo() const noexcept { return bpm; }
    double quarters() const noexcept;
    bool takeStart() noexcept;

private:
    static constexpr int window = clockTicksPerQuarter;

    std::array<std::int64_t, window + 1> times{};
    int count{};
    int head{};
    std::int64_t ticks{};
    double bpm{};
    bool running{};
    bool started{};
};
}
