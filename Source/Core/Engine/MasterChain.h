#pragma once

#include "Core/Dsp/Dynamics.h"
#include "Core/Dsp/Eq.h"
#include "Core/Engine/Voice.h"

namespace ATD::Engine
{
struct MasterSettings
{
    float lowDecibels{};
    float midDecibels{};
    float highDecibels{};
    float compression{0.25f};
    float saturation{};
    float volumeDecibels{};
};

class MasterChain
{
public:
    static constexpr float ceilingDecibels = -0.3f;

    void prepare(float newSampleRate) noexcept;
    void set(const MasterSettings& newSettings) noexcept;
    Dsp::StereoSample process(Dsp::StereoSample input) noexcept;
    void reset() noexcept;

private:
    std::array<Dsp::ThreeBandEq, 2> equalisers{};
    std::array<AntialiasedSaturator, 2> saturators{};
    Dsp::Compressor compressor;
    Dsp::Limiter limiter;
    MasterSettings settings;
    float sampleRate{48000.0f};
    float volume{1.0f};
};
}
