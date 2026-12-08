#include "Plugin/Parameters.h"

namespace ATD
{
namespace
{
constexpr int parameterVersion = 1;

enum class Kind
{
    number,
    toggle,
    choice
};

struct Definition
{
    const char* id;
    const char* name;
    Kind kind;
    float minimum;
    float maximum;
    float interval;
    float initial;
    float centre;
    const char* unit;
    const char* choices;
};

constexpr const char* filterChoices = "Off|LP|HP|BP";
constexpr const char* outputChoices = "Main|Aux 1|Aux 2|Aux 3|Aux 4|Aux 5|Aux 6|Aux 7|Aux 8";
constexpr const char* patternChoices = "A|B|C|D|E|F|G|H|I|J|K|L|M|N|O|P";
constexpr const char* divisionChoices =
    "1/32|1/16T|1/32D|1/16|1/8T|1/16D|1/8|1/4T|1/8D|1/4|1/2T|1/4D|1/2";

constexpr Definition number(const char* id, const char* name, float minimum, float maximum, float interval,
                            float initial, const char* unit, float centre = 0.0f)
{
    return {id, name, Kind::number, minimum, maximum, interval, initial, centre, unit, ""};
}

constexpr Definition toggle(const char* id, const char* name, bool initial)
{
    return {id, name, Kind::toggle, 0.0f, 1.0f, 1.0f, initial ? 1.0f : 0.0f, 0.0f, "", ""};
}

constexpr Definition choice(const char* id, const char* name, const char* choices, int initial)
{
    return {id, name, Kind::choice, 0.0f, 0.0f, 1.0f, static_cast<float>(initial), 0.0f, "", choices};
}

constexpr std::array<Definition, padParameterCount> padDefinitions{{
    number("level", "Level", -60.0f, 6.0f, 0.01f, 0.0f, "dB"),
    number("pan", "Pan", -100.0f, 100.0f, 0.1f, 0.0f, ""),
    number("tune", "Tune", -24.0f, 24.0f, 0.01f, 0.0f, "st"),
    number("fine", "Fine", -100.0f, 100.0f, 0.1f, 0.0f, "ct"),
    number("start", "Start", 0.0f, 90.0f, 0.1f, 0.0f, "%"),
    toggle("reverse", "Reverse", false),
    number("attack", "Attack", 0.0f, 500.0f, 0.1f, 0.0f, "ms", 50.0f),
    number("hold", "Hold", 0.0f, 2000.0f, 0.1f, 2000.0f, "ms", 250.0f),
    number("decay", "Decay", 5.0f, 8000.0f, 0.1f, 8000.0f, "ms", 400.0f),
    choice("ftype", "Filter", filterChoices, 0),
    number("cutoff", "Cutoff", 20.0f, 20000.0f, 0.01f, 20000.0f, "Hz", 640.0f),
    number("reso", "Resonance", 0.5f, 12.0f, 0.001f, 0.707f, "", 2.0f),
    number("drive", "Drive", 0.0f, 100.0f, 0.1f, 0.0f, "%"),
    number("crush", "Crush", 0.0f, 100.0f, 0.1f, 0.0f, "%"),
    number("velsens", "Velocity", 0.0f, 100.0f, 0.1f, 70.0f, "%"),
    number("choke", "Choke", 0.0f, 8.0f, 1.0f, 0.0f, ""),
    number("delaysend", "Delay Send", 0.0f, 100.0f, 0.1f, 0.0f, "%"),
    number("reverbsend", "Reverb Send", 0.0f, 100.0f, 0.1f, 0.0f, "%"),
    number("rumblesend", "Rumble Send", 0.0f, 100.0f, 0.1f, 0.0f, "%"),
    number("duck", "Duck", 0.0f, 100.0f, 0.1f, 0.0f, "%"),
    choice("output", "Output", outputChoices, 0),
    toggle("mute", "Mute", false),
    toggle("solo", "Solo", false),
}};

constexpr std::array<Definition, globalParameterCount> globalDefinitions{{
    number("tempo", "Tempo", 60.0f, 200.0f, 0.01f, 138.0f, "BPM"),
    toggle("hostsync", "Host Sync", true),
    number("swing", "Swing", 50.0f, 75.0f, 0.1f, 50.0f, "%"),
    number("humanize", "Humanize", 0.0f, 100.0f, 0.1f, 0.0f, "%"),
    choice("pattern", "Pattern", patternChoices, 0),
    toggle("songmode", "Song Mode", false),
    toggle("fill", "Fill", false),
    choice("dly_time", "Delay Time", divisionChoices, Engine::defaultDelayDivision),
    number("dly_fb", "Feedback", 0.0f, 95.0f, 0.1f, 35.0f, "%"),
    number("rev_size", "Reverb Size", 0.0f, 100.0f, 0.1f, 55.0f, "%"),
    number("rev_damp", "Damping", 0.0f, 100.0f, 0.1f, 50.0f, "%"),
    number("rmb_amount", "Rumble", 0.0f, 100.0f, 0.1f, 0.0f, "%"),
    number("rmb_tone", "Rumble Tone", 40.0f, 250.0f, 0.1f, 110.0f, "Hz"),
    number("duck_release", "Duck Release", 20.0f, 500.0f, 0.1f, 180.0f, "ms"),
    number("eq_low", "EQ Low", -12.0f, 12.0f, 0.01f, 0.0f, "dB"),
    number("eq_mid", "EQ Mid", -12.0f, 12.0f, 0.01f, 0.0f, "dB"),
    number("eq_high", "EQ High", -12.0f, 12.0f, 0.01f, 0.0f, "dB"),
    number("comp_amount", "Glue", 0.0f, 100.0f, 0.1f, 25.0f, "%"),
    number("sat_amount", "Saturation", 0.0f, 100.0f, 0.1f, 0.0f, "%"),
    number("master", "Master", -60.0f, 6.0f, 0.01f, 0.0f, "dB"),
}};

std::unique_ptr<juce::RangedAudioParameter> makeParameter(const Definition& definition, const juce::String& id,
                                                          const juce::String& name, float initial)
{
    const juce::ParameterID parameter{id, parameterVersion};
    if (definition.kind == Kind::toggle)
        return std::make_unique<juce::AudioParameterBool>(parameter, name, initial > 0.5f);
    if (definition.kind == Kind::choice)
        return std::make_unique<juce::AudioParameterChoice>(
            parameter, name, juce::StringArray::fromTokens(definition.choices, "|", ""), juce::roundToInt(initial));

    juce::NormalisableRange<float> range{definition.minimum, definition.maximum, definition.interval};
    if (definition.centre > 0.0f)
        range.setSkewForCentre(definition.centre);
    return std::make_unique<juce::AudioParameterFloat>(
        parameter, name, range, initial, juce::AudioParameterFloatAttributes().withLabel(definition.unit));
}
}

juce::String parameterId(int pad, PadParameter parameter)
{
    return "p" + juce::String(pad + 1).paddedLeft('0', 2) + "_" +
           padDefinitions[static_cast<std::size_t>(parameter)].id;
}

juce::String parameterId(GlobalParameter parameter)
{
    return globalDefinitions[static_cast<std::size_t>(parameter)].id;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout(bool standalone)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int pad = 0; pad < Engine::padCount; ++pad)
        for (int i = 0; i < padParameterCount; ++i)
        {
            const auto parameter = static_cast<PadParameter>(i);
            const auto& definition = padDefinitions[static_cast<std::size_t>(i)];
            const auto& padDefault = Engine::padDefaults[static_cast<std::size_t>(pad)];
            const auto initial = parameter == PadParameter::choke ? static_cast<float>(padDefault.chokeGroup)
                                                                  : definition.initial;
            const auto name = juce::String(padDefault.name.data(), padDefault.name.size()) + " " + definition.name;
            layout.add(makeParameter(definition, parameterId(pad, parameter), name, initial));
        }

    for (int i = 0; i < globalParameterCount; ++i)
    {
        const auto parameter = static_cast<GlobalParameter>(i);
        const auto& definition = globalDefinitions[static_cast<std::size_t>(i)];
        const auto initial = parameter == GlobalParameter::hostSync && standalone ? 0.0f : definition.initial;
        layout.add(makeParameter(definition, parameterId(parameter), definition.name, initial));
    }
    return layout;
}

ParameterValues::ParameterValues(juce::AudioProcessorValueTreeState& state)
{
    for (int pad = 0; pad < Engine::padCount; ++pad)
        for (int i = 0; i < padParameterCount; ++i)
            padValues[static_cast<std::size_t>(pad)][static_cast<std::size_t>(i)] =
                state.getRawParameterValue(parameterId(pad, static_cast<PadParameter>(i)));
    for (int i = 0; i < globalParameterCount; ++i)
        globalValues[static_cast<std::size_t>(i)] =
            state.getRawParameterValue(parameterId(static_cast<GlobalParameter>(i)));
}

float ParameterValues::get(int pad, PadParameter parameter) const noexcept
{
    return padValues[static_cast<std::size_t>(pad)][static_cast<std::size_t>(parameter)]->load(
        std::memory_order_relaxed);
}

float ParameterValues::get(GlobalParameter parameter) const noexcept
{
    return globalValues[static_cast<std::size_t>(parameter)]->load(std::memory_order_relaxed);
}
}
