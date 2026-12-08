#pragma once

#include "Plugin/UiSnapshot.h"
#include "Ui/Theme.h"

#include <cmath>

namespace ATD
{
struct VisualFrame
{
    float travel{};
    float seconds{};
    float kick{};
    float hat{};
    float level{};
    std::array<float, 8> groups{};
};

class VisualFeed
{
public:
    VisualFrame next(const UiSnapshot& snapshot, float elapsedSeconds) noexcept
    {
        frame.seconds = std::fmod(frame.seconds + elapsedSeconds, wrapSeconds);
        const auto advance = snapshot.playing ? static_cast<float>(std::fmod(snapshot.quarters, wrapQuarters)) -
                                                    lastQuarters
                                              : elapsedSeconds * idleSpeed;
        if (snapshot.playing)
            lastQuarters = static_cast<float>(std::fmod(snapshot.quarters, wrapQuarters));
        frame.travel = std::fmod(frame.travel + std::max(advance, 0.0f), wrapSeconds);

        frame.kick *= std::exp(-elapsedSeconds / kickRelease);
        frame.hat *= std::exp(-elapsedSeconds / hatRelease);
        for (auto& group : frame.groups)
            group *= std::exp(-elapsedSeconds / groupRelease);

        for (int pad = 0; pad < Engine::padCount; ++pad)
        {
            const auto index = static_cast<std::size_t>(pad);
            if (snapshot.padHits[index] == hits[index])
                continue;
            hits[index] = snapshot.padHits[index];
            frame.groups[static_cast<std::size_t>(Theme::seriesIndexForPad(pad))] = 1.0f;
            if (pad == kickPad)
                frame.kick = 1.0f;
            if (pad == closedHatPad || pad == openHatPad)
                frame.hat = 1.0f;
        }
        frame.level = std::clamp(std::max(snapshot.rms[0], snapshot.rms[1]), 0.0f, 1.0f);
        return frame;
    }

private:
    static constexpr int kickPad = 0;
    static constexpr int closedHatPad = 6;
    static constexpr int openHatPad = 10;
    static constexpr float wrapSeconds = 1024.0f;
    static constexpr double wrapQuarters = 1024.0;
    static constexpr float idleSpeed = 0.25f;
    static constexpr float kickRelease = 0.18f;
    static constexpr float hatRelease = 0.25f;
    static constexpr float groupRelease = 0.3f;

    VisualFrame frame;
    std::array<std::uint32_t, Engine::padCount> hits{};
    float lastQuarters{};
};
}
