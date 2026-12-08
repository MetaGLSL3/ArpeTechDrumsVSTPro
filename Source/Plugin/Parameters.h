#pragma once

#include "Core/Engine/Mixer.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace ATD
{
enum class PadParameter
{
    level,
    pan,
    tune,
    fine,
    start,
    reverse,
    attack,
    hold,
    decay,
    filterType,
    cutoff,
    resonance,
    drive,
    crush,
    velocity,
    choke,
    delaySend,
    reverbSend,
    rumbleSend,
    duck,
    output,
    mute,
    solo,
    count
};

enum class GlobalParameter
{
    tempo,
    hostSync,
    swing,
    humanize,
    pattern,
    songMode,
    fill,
    delayTime,
    delayFeedback,
    reverbSize,
    reverbDamping,
    rumbleAmount,
    rumbleTone,
    duckRelease,
    equaliserLow,
    equaliserMid,
    equaliserHigh,
    compression,
    saturation,
    master,
    count
};

inline constexpr int padParameterCount = static_cast<int>(PadParameter::count);
inline constexpr int globalParameterCount = static_cast<int>(GlobalParameter::count);
inline constexpr int totalParameterCount = Engine::padCount * padParameterCount + globalParameterCount;

juce::String parameterId(int pad, PadParameter parameter);
juce::String parameterId(GlobalParameter parameter);
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout(bool standalone);

class ParameterValues
{
public:
    explicit ParameterValues(juce::AudioProcessorValueTreeState& state);

    float get(int pad, PadParameter parameter) const noexcept;
    float get(GlobalParameter parameter) const noexcept;
    bool isOn(int pad, PadParameter parameter) const noexcept { return get(pad, parameter) > 0.5f; }
    bool isOn(GlobalParameter parameter) const noexcept { return get(parameter) > 0.5f; }
    int index(int pad, PadParameter parameter) const noexcept { return juce::roundToInt(get(pad, parameter)); }
    int index(GlobalParameter parameter) const noexcept { return juce::roundToInt(get(parameter)); }

private:
    std::array<std::array<std::atomic<float>*, padParameterCount>, Engine::padCount> padValues{};
    std::array<std::atomic<float>*, globalParameterCount> globalValues{};
};
}
