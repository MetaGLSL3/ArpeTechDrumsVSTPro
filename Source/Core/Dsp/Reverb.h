#pragma once

#include "Core/Dsp/Stereo.h"

#include <array>
#include <vector>

namespace ATD::Dsp
{
class Reverb
{
public:
    static constexpr int lineCount = 8;

    void prepare(float newSampleRate);
    void set(float size, float damping) noexcept;
    StereoSample process(StereoSample input) noexcept;
    void reset() noexcept;

private:
    struct Line
    {
        std::vector<float> buffer;
        std::size_t index{};
        float gain{};
        float lowPass{};
    };

    std::array<Line, lineCount> lines;
    float sampleRate{48000.0f};
    float roomSize{0.5f};
    float dampingAmount{0.5f};
};
}
