#pragma once

#include "Core/Dsp/Delay.h"
#include "Core/Dsp/Reverb.h"
#include "Core/Engine/Ducker.h"
#include "Core/Engine/MasterChain.h"
#include "Core/Engine/VoiceEngine.h"

#include <span>

namespace ATD::Engine
{
inline constexpr int auxCount = 8;
inline constexpr int busCount = auxCount + 1;
inline constexpr int duckingPad = 0;

using OutputBuses = std::array<StereoBuffer, busCount>;

inline constexpr std::array<double, 13> delayDivisionQuarters{
    0.125, 1.0 / 6.0, 0.1875, 0.25, 1.0 / 3.0, 0.375, 0.5, 2.0 / 3.0, 0.75, 1.0, 4.0 / 3.0, 1.5, 2.0};
inline constexpr int defaultDelayDivision = 8;

struct StripSettings
{
    float levelDecibels{};
    float pan{};
    float delaySend{};
    float reverbSend{};
    float rumbleSend{};
    float duck{};
    int output{};
    bool mute{};
    bool solo{};
};

struct EffectSettings
{
    int delayDivision{defaultDelayDivision};
    float delayFeedback{0.35f};
    float reverbSize{0.55f};
    float reverbDamping{0.5f};
    float rumbleAmount{};
    float rumbleTone{110.0f};
    float duckReleaseSeconds{0.18f};
};

class Mixer
{
public:
    void prepare(float newSampleRate);
    void setStrip(int pad, const StripSettings& settings) noexcept;
    void setEffects(const EffectSettings& settings, double tempo) noexcept;
    void setMaster(const MasterSettings& settings) noexcept { master.set(settings); }
    void process(std::span<const TriggerEvent> events, const PadBuffers& pads, const OutputBuses& outputs,
                 int sampleCount) noexcept;
    void reset() noexcept;

private:
    struct Gains
    {
        float left{};
        float right{};
        float delay{};
        float reverb{};
        float rumble{};
        float duck{};
    };

    struct Strip
    {
        StripSettings settings;
        Gains current;
        Gains target;
    };

    void updateTargets() noexcept;
    float processRumble(float input, float duckDepth) noexcept;

    std::array<Strip, padCount> strips{};
    Ducker ducker;
    Dsp::PingPongDelay delay;
    Dsp::Reverb reverb;
    Dsp::Reverb rumbleReverb;
    std::array<Dsp::Svf, 2> rumbleLowPass{};
    Dsp::Svf rumbleHighPass;
    AntialiasedSaturator rumbleSaturator;
    MasterChain master;
    float sampleRate{48000.0f};
    float rumbleAmount{};
    float smoothing{};
    bool snap{true};
};
}
