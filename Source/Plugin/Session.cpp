#include "Plugin/Session.h"

#include "Core/Product.h"
#include "Plugin/Parameters.h"

namespace ATD
{
namespace
{
constexpr std::size_t maximumJsonBytes = 8 * 1024 * 1024;
constexpr int maximumNesting = 16;
constexpr int stepFieldCount = 14;

using Sequencer::Step;
using Sequencer::Track;

juce::var makeObject(std::initializer_list<std::pair<const char*, juce::var>> properties)
{
    auto* object = new juce::DynamicObject();
    for (const auto& [name, value] : properties)
        object->setProperty(name, value);
    return juce::var{object};
}

double finite(const juce::var& value, double fallback)
{
    if (!(value.isInt() || value.isInt64() || value.isDouble() || value.isBool()))
        return fallback;
    const auto number = static_cast<double>(value);
    return std::isfinite(number) ? number : fallback;
}

int boundedInt(const juce::var& value, int minimum, int maximum, int fallback)
{
    return static_cast<int>(
        juce::jlimit(static_cast<double>(minimum), static_cast<double>(maximum), finite(value, fallback)));
}

float boundedFloat(const juce::var& value, float minimum, float maximum, float fallback)
{
    return static_cast<float>(
        juce::jlimit(static_cast<double>(minimum), static_cast<double>(maximum), finite(value, fallback)));
}

const juce::Array<juce::var>& arrayOf(const juce::var& value)
{
    static const juce::Array<juce::var> empty;
    const auto* array = value.getArray();
    return array != nullptr ? *array : empty;
}

juce::var stepToVar(int index, const Step& step)
{
    return juce::Array<juce::var>{index,
                                  step.on,
                                  static_cast<int>(step.velocity),
                                  static_cast<int>(step.probability),
                                  static_cast<int>(step.microTiming),
                                  static_cast<int>(step.ratchet),
                                  static_cast<int>(step.condition),
                                  step.accent,
                                  static_cast<int>(step.locks.mask),
                                  step.locks.pitchSemitones,
                                  step.locks.decaySeconds,
                                  step.locks.cutoff,
                                  step.locks.pan,
                                  step.locks.startFraction};
}

void stepFromVar(const juce::var& value, Track& track)
{
    const auto& fields = arrayOf(value);
    if (fields.size() != stepFieldCount)
        return;
    const auto index = boundedInt(fields[0], 0, Sequencer::maximumSteps - 1, 0);
    auto& step = track.steps[static_cast<std::size_t>(index)];
    step.on = finite(fields[1], 0.0) != 0.0;
    step.velocity = static_cast<std::uint8_t>(boundedInt(fields[2], 1, Sequencer::maximumVelocity, 100));
    step.probability = static_cast<std::uint8_t>(boundedInt(fields[3], 0, 100, 100));
    step.microTiming = static_cast<std::int8_t>(boundedInt(fields[4], -50, 50, 0));
    step.ratchet = static_cast<std::uint8_t>(boundedInt(fields[5], 1, Sequencer::maximumRatchet, 1));
    step.condition = static_cast<Sequencer::Condition>(boundedInt(fields[6], 0, 6, 0));
    step.accent = finite(fields[7], 0.0) != 0.0;
    step.locks.mask = static_cast<std::uint8_t>(boundedInt(fields[8], 0, 31, 0));
    step.locks.pitchSemitones = boundedFloat(fields[9], -24.0f, 24.0f, 0.0f);
    step.locks.decaySeconds = boundedFloat(fields[10], 0.0f, 8.0f, 0.0f);
    step.locks.cutoff = boundedFloat(fields[11], 0.0f, 20000.0f, 0.0f);
    step.locks.pan = boundedFloat(fields[12], -1.0f, 1.0f, 0.0f);
    step.locks.startFraction = boundedFloat(fields[13], 0.0f, 0.9f, 0.0f);
}

juce::var patternsToVar(const Sequencer::Bank& bank)
{
    juce::Array<juce::var> patterns;
    for (int patternIndex = 0; patternIndex < Sequencer::patternCount; ++patternIndex)
    {
        const auto& pattern = bank[static_cast<std::size_t>(patternIndex)];
        juce::Array<juce::var> tracks;
        for (int trackIndex = 0; trackIndex < Sequencer::trackCount; ++trackIndex)
        {
            const auto& track = pattern.tracks[static_cast<std::size_t>(trackIndex)];
            if (track == Track{})
                continue;
            juce::Array<juce::var> steps;
            for (int i = 0; i < Sequencer::maximumSteps; ++i)
                if (track.steps[static_cast<std::size_t>(i)] != Step{})
                    steps.add(stepToVar(i, track.steps[static_cast<std::size_t>(i)]));
            tracks.add(makeObject({{"index", trackIndex},
                                   {"length", track.length},
                                   {"rate", static_cast<int>(track.rate)},
                                   {"direction", static_cast<int>(track.direction)},
                                   {"mute", track.mute},
                                   {"solo", track.solo},
                                   {"steps", steps}}));
        }
        if (!tracks.isEmpty())
            patterns.add(makeObject({{"index", patternIndex}, {"tracks", tracks}}));
    }
    return patterns;
}

void patternsFromVar(const juce::var& value, Sequencer::Bank& bank)
{
    for (const auto& patternValue : arrayOf(value))
    {
        const auto patternIndex = boundedInt(patternValue["index"], 0, Sequencer::patternCount - 1, 0);
        auto& pattern = bank[static_cast<std::size_t>(patternIndex)];
        for (const auto& trackValue : arrayOf(patternValue["tracks"]))
        {
            const auto trackIndex = boundedInt(trackValue["index"], 0, Sequencer::trackCount - 1, 0);
            auto& track = pattern.tracks[static_cast<std::size_t>(trackIndex)];
            track.length = boundedInt(trackValue["length"], 1, Sequencer::maximumSteps, 16);
            track.rate = static_cast<Sequencer::Rate>(boundedInt(trackValue["rate"], 0, 3, 1));
            track.direction = static_cast<Sequencer::Direction>(boundedInt(trackValue["direction"], 0, 3, 0));
            track.mute = finite(trackValue["mute"], 0.0) != 0.0;
            track.solo = finite(trackValue["solo"], 0.0) != 0.0;
            for (const auto& step : arrayOf(trackValue["steps"]))
                stepFromVar(step, track);
        }
    }
}

juce::var padsToVar(const PadSources& pads)
{
    juce::Array<juce::var> result;
    for (const auto& pad : pads)
    {
        juce::Array<juce::var> layers;
        for (const auto& layer : pad)
            layers.add(makeObject({{"sample", layer.sample}, {"gain", layer.gain}, {"tune", layer.tuneSemitones}}));
        result.add(juce::var{layers});
    }
    return result;
}

void padsFromVar(const juce::var& value, PadSources& pads)
{
    const auto& source = arrayOf(value);
    for (int pad = 0; pad < juce::jmin(source.size(), Engine::padCount); ++pad)
    {
        const auto& layers = arrayOf(source.getReference(pad));
        for (int layer = 0; layer < juce::jmin(layers.size(), Engine::layerCount); ++layer)
        {
            const auto& stored = layers.getReference(layer);
            auto& target = pads[static_cast<std::size_t>(pad)][static_cast<std::size_t>(layer)];
            target.sample = stored["sample"].toString();
            target.gain = boundedFloat(stored["gain"], 0.0f, 2.0f, 1.0f);
            target.tuneSemitones = boundedFloat(stored["tune"], -24.0f, 24.0f, 0.0f);
        }
    }
}

juce::var parametersToVar(const juce::AudioProcessorValueTreeState& state)
{
    auto* object = new juce::DynamicObject();
    for (auto* parameter : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter))
        {
            const auto& range = ranged->getNormalisableRange();
            const auto value = range.snapToLegalValue(ranged->convertFrom0to1(ranged->getValue()));
            object->setProperty(ranged->getParameterID(), value);
        }
    return juce::var{object};
}

void parametersFromVar(const juce::var& value, juce::AudioProcessorValueTreeState& state,
                       const ParameterFilter& accepts)
{
    for (auto* parameter : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter))
        {
            if (accepts && !accepts(ranged->getParameterID()))
                continue;
            const auto stored = value[juce::Identifier{ranged->getParameterID()}];
            const auto fallback = ranged->convertFrom0to1(ranged->getDefaultValue());
            const auto& range = ranged->getNormalisableRange();
            const auto number = boundedFloat(stored, range.start, range.end, fallback);
            ranged->setValueNotifyingHost(ranged->convertTo0to1(number));
        }
}

bool isShallow(const juce::String& json)
{
    auto depth = 0;
    auto quote = juce::juce_wchar{0};
    auto escaped = false;
    for (auto cursor = json.getCharPointer(); !cursor.isEmpty();)
    {
        const auto character = cursor.getAndAdvance();
        if (escaped)
            escaped = false;
        else if (quote != 0 && character == '\\')
            escaped = true;
        else if (quote != 0)
            quote = character == quote ? juce::juce_wchar{0} : quote;
        else if (character == '"' || character == '\'')
            quote = character;
        else if (character == '[' || character == '{')
        {
            if (++depth > maximumNesting)
                return false;
        }
        else if (character == ']' || character == '}')
            --depth;
    }
    return true;
}
}

Session::Session()
{
    constexpr std::array<const char*, Engine::padCount> initialKit{
        "KCK001", "RIM001", "SNR001", "CLP001", "SUB001", "TOM021", "CHH001", "TOM041",
        "PRC001", "PRC021", "OHH001", "PRC051", "RDE001", "CRS001", "FXS001", "FXS021"};
    for (std::size_t pad = 0; pad < initialKit.size(); ++pad)
        pads[pad][0].sample = initialKit[pad];
}

juce::String sessionToJson(const Session& session, const juce::AudioProcessorValueTreeState& parameters)
{
    juce::Array<juce::var> song;
    for (int i = 0; i < session.sequence->song.length; ++i)
    {
        const auto& entry = session.sequence->song.entries[static_cast<std::size_t>(i)];
        song.add(juce::var{juce::Array<juce::var>{entry.pattern, entry.repeats}});
    }
    juce::Array<juce::var> controllers;
    for (int i = 0; i < controllerCount; ++i)
        if (session.controllers[static_cast<std::size_t>(i)].isNotEmpty())
            controllers.add(juce::var{juce::Array<juce::var>{i, session.controllers[static_cast<std::size_t>(i)]}});

    return juce::JSON::toString(
        makeObject({{"schema", schemaVersion},
                    {"seed", static_cast<juce::int64>(session.sequence->seed)},
                    {"midiOutput", session.midiOutput},
                    {"quantize", session.quantize},
                    {"interfaceScale", session.interfaceScale},
                    {"lockedPads", static_cast<int>(session.lockedPads)},
                    {"parameters", parametersToVar(parameters)},
                    {"pads", padsToVar(session.pads)},
                    {"patterns", patternsToVar(session.sequence->bank)},
                    {"song", song},
                    {"controllers", controllers}}),
        true);
}

bool presetAppliesTo(const juce::String& parameter, PresetScope scope)
{
    using G = GlobalParameter;
    if (parameter == parameterId(G::hostSync) || parameter == parameterId(G::fill))
        return false;
    if (scope == PresetScope::everything)
        return true;
    const auto sequencing = parameter == parameterId(G::tempo) || parameter == parameterId(G::swing) ||
                            parameter == parameterId(G::humanize) || parameter == parameterId(G::songMode) ||
                            parameter == parameterId(G::pattern);
    return sequencing == (scope == PresetScope::patternOnly);
}

bool sessionFromJson(const juce::String& json, Session& session, juce::AudioProcessorValueTreeState& parameters,
                     const ParameterFilter& accepts)
{
    if (json.getNumBytesAsUTF8() > maximumJsonBytes || !isShallow(json))
        return false;
    const auto root = juce::JSON::parse(json);
    if (root.getDynamicObject() == nullptr || boundedInt(root["schema"], 0, 1000, 0) < 1)
        return false;

    session = Session{};
    session.sequence->seed = static_cast<std::uint64_t>(boundedInt(root["seed"], 0, 1 << 30, 1));
    session.midiOutput = finite(root["midiOutput"], 0.0) != 0.0;
    session.quantize = boundedInt(root["quantize"], 0, 2, 2);
    session.interfaceScale = boundedFloat(root["interfaceScale"], 0.75f, 2.0f, 1.0f);
    session.lockedPads = static_cast<std::uint32_t>(boundedInt(root["lockedPads"], 0, 0xFFFF, 0));
    padsFromVar(root["pads"], session.pads);
    patternsFromVar(root["patterns"], session.sequence->bank);

    auto& song = session.sequence->song;
    for (const auto& entry : arrayOf(root["song"]))
    {
        const auto& fields = arrayOf(entry);
        if (fields.size() != 2 || song.length >= Sequencer::songCapacity)
            continue;
        song.entries[static_cast<std::size_t>(song.length++)] = {
            boundedInt(fields[0], 0, Sequencer::patternCount - 1, 0),
            boundedInt(fields[1], 1, Sequencer::maximumRepeats, 1)};
    }
    for (const auto& entry : arrayOf(root["controllers"]))
    {
        const auto& fields = arrayOf(entry);
        if (fields.size() == 2)
            session.controllers[static_cast<std::size_t>(boundedInt(fields[0], 0, controllerCount - 1, 0))] =
                fields[1].toString();
    }
    parametersFromVar(root["parameters"], parameters, accepts);
    return true;
}
}
