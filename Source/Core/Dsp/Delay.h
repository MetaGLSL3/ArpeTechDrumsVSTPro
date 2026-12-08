#pragma once

#include "Core/Dsp/Stereo.h"

#include <vector>

namespace ATD::Dsp
{
class PingPongDelay
{
public:
    static constexpr float maximumFeedback = 0.95f;

    void prepare(float sampleRate, float maximumSeconds);
    void setDelaySamples(int samples) noexcept;
    void setFeedback(float amount) noexcept;
    StereoSample process(StereoSample input) noexcept;
    void reset() noexcept;

private:
    std::vector<float> left;
    std::vector<float> right;
    int delay{1};
    int writeIndex{};
    float feedback{};
};
}
