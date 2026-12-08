#pragma once

#include "Core/Dsp/Envelope.h"
#include "Core/Dsp/Shaper.h"
#include "Core/Dsp/Stereo.h"
#include "Core/Dsp/Svf.h"
#include "Core/Engine/Pad.h"

namespace ATD::Engine
{
class AntialiasedSaturator
{
public:
    void set(float amount) noexcept;
    float process(float input) noexcept;
    void reset() noexcept;
    bool isActive() const noexcept { return gain > 0.0f; }

private:
    float gain{};
    float normaliser{1.0f};
    float previousInput{};
    float previousIntegral{};
};

class Voice
{
public:
    void start(const PadSettings& settings, int padIndex, float velocity, float outputRate,
               const StepLocks& locks = {}) noexcept;
    Dsp::StereoSample next() noexcept;
    void fadeOut(int samples) noexcept;
    void stop() noexcept { active = false; }

    bool isActive() const noexcept { return active; }
    bool isFading() const noexcept { return fadeRemaining > 0; }
    bool isReleasing() const noexcept { return envelope.isDecaying(); }
    bool hasSounded() const noexcept { return age > 0; }
    float loudness() const noexcept { return level; }
    int pad() const noexcept { return padNumber; }
    int chokeGroup() const noexcept { return group; }

private:
    struct LayerState
    {
        const Sample* sample{};
        double position{};
        double increment{};
        float gain{};
    };

    struct Channel
    {
        Dsp::Svf filter;
        AntialiasedSaturator saturator;
        Dsp::BitCrusher crusher;
    };

    float shapeChannel(Channel& channel, float input) noexcept;

    std::array<LayerState, layerCount> layers{};
    std::array<Channel, 2> channels{};
    Dsp::Envelope envelope;
    bool active{};
    bool reversed{};
    bool stereo{};
    bool filtered{};
    bool crushed{};
    float velocityGain{1.0f};
    float level{};
    float leftBalance{1.0f};
    float rightBalance{1.0f};
    int padNumber{};
    int group{};
    int age{};
    int fadeLength{};
    int fadeRemaining{};
};
}
