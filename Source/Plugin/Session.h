#pragma once

#include "Core/Sequencer/Pattern.h"
#include "Plugin/SampleLibrary.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace ATD
{
struct SequenceData
{
    Sequencer::Bank bank{};
    Sequencer::Song song{};
    std::uint64_t seed{1};
    std::uint32_t generation{};
};

inline constexpr int controllerCount = 128;
using ControllerMap = std::array<juce::String, controllerCount>;

enum class PresetScope
{
    everything,
    soundOnly,
    patternOnly
};

bool presetAppliesTo(const juce::String& parameter, PresetScope scope);

struct Session
{
    Session();

    PadSources pads;
    std::unique_ptr<SequenceData> sequence = std::make_unique<SequenceData>();
    ControllerMap controllers;
    bool midiOutput{};
    int quantize{2};
    double interfaceScale{1.0};
    std::uint32_t lockedPads{};
};

using ParameterFilter = std::function<bool(const juce::String&)>;

juce::String sessionToJson(const Session& session, const juce::AudioProcessorValueTreeState& parameters);
bool sessionFromJson(const juce::String& json, Session& session, juce::AudioProcessorValueTreeState& parameters,
                     const ParameterFilter& accepts = {});
}
