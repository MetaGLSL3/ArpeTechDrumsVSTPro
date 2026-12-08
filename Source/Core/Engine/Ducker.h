#pragma once

namespace ATD::Engine
{
class Ducker
{
public:
    static constexpr float attackSeconds = 0.001f;

    void prepare(float sampleRate) noexcept;
    void setRelease(float seconds) noexcept;
    void trigger() noexcept;
    float next() noexcept;
    void reset() noexcept;

private:
    float rate{48000.0f};
    int attackLength{48};
    int releaseLength{8640};
    int elapsed{};
    bool running{};
    float startDepth{};
    float depth{};
};
}
