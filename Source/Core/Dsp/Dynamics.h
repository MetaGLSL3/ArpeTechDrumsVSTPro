#pragma once

#include "Core/Dsp/Stereo.h"

namespace ATD::Dsp
{
struct CompressorSettings
{
    float thresholdDecibels{-12.0f};
    float ratio{4.0f};
    float attackSeconds{0.01f};
    float releaseSeconds{0.12f};
    float makeupDecibels{};
};

class Compressor
{
public:
    void set(const CompressorSettings& newSettings, float sampleRate) noexcept;
    StereoSample process(StereoSample input) noexcept;
    void reset() noexcept { reduction = 0.0f; }

private:
    CompressorSettings settings;
    float attackCoefficient{};
    float releaseCoefficient{};
    float reduction{};
};

class Limiter
{
public:
    void set(float ceilingDecibels, float releaseSeconds, float sampleRate) noexcept;
    StereoSample process(StereoSample input) noexcept;
    void reset() noexcept { gain = 1.0f; }

private:
    float ceiling{1.0f};
    float releaseCoefficient{};
    float gain{1.0f};
};
}
