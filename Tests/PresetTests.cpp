#include "Core/Forge/Catalog.h"
#include "Plugin/PresetManager.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <set>

using namespace ATD;

namespace
{
constexpr int blockSize = 512;
constexpr double sampleRate = 48000.0;
constexpr int styleCount = 20;
constexpr int presetsPerStyle = 5;
constexpr int kickPad = 0;
constexpr int subPad = 4;
constexpr int openHatPad = 10;

struct Range
{
    float minimumTempo;
    float maximumTempo;
    float minimumSwing;
    float maximumSwing;
};

const std::map<juce::String, Range> styleRanges{
    {"Peak Time", {128, 134, 50, 54}},    {"Hard Techno", {145, 160, 50, 50}},
    {"Industrial", {135, 150, 50, 50}},   {"Melodic Techno", {120, 126, 50, 56}},
    {"Minimal", {124, 130, 54, 62}},      {"Dub Techno", {116, 124, 52, 60}},
    {"Acid Techno", {130, 145, 50, 56}},  {"Detroit", {126, 134, 54, 60}},
    {"Hypnotic", {128, 136, 50, 54}},     {"Schranz", {150, 165, 50, 50}},
    {"Uplifting", {136, 142, 50, 50}},    {"Progressive", {128, 134, 50, 55}},
    {"Psytrance", {140, 146, 50, 50}},    {"Full-On", {143, 148, 50, 50}},
    {"Goa", {138, 148, 50, 52}},          {"Tech Trance", {134, 140, 50, 53}},
    {"Hard Trance", {140, 150, 50, 50}},  {"Vocal Trance", {132, 138, 50, 50}},
    {"Classic Trance", {134, 140, 50, 50}}, {"Dark Psy", {148, 160, 50, 50}}};

struct Rig
{
    juce::ScopedJuceInitialiser_GUI juceRuntime;
    std::unique_ptr<Processor> processor = std::make_unique<Processor>();
    juce::File userDirectory = juce::File::createTempFile("presets");
    std::unique_ptr<PresetManager> manager;
    juce::AudioBuffer<float> buffer{2, blockSize};
    juce::MidiBuffer midi;

    Rig()
    {
        processor->library().setContentDirectory(juce::File{ATD_TEST_CONTENT_DIR});
        processor->prepareToPlay(sampleRate, blockSize);
        processor->parameters().getParameter("hostsync")->setValueNotifyingHost(0.0f);
        manager = std::make_unique<PresetManager>(*processor, juce::File{ATD_TEST_PRESET_DIR}, userDirectory);
    }

    ~Rig() { userDirectory.deleteRecursively(); }

    float value(const juce::String& id) const
    {
        auto* parameter = processor->parameters().getParameter(id);
        return parameter->convertFrom0to1(parameter->getValue());
    }

    float run(int blocks)
    {
        auto peak = 0.0f;
        for (int i = 0; i < blocks; ++i)
        {
            midi.clear();
            processor->processBlock(buffer, midi);
            peak = std::max(peak, buffer.getMagnitude(0, blockSize));
        }
        return peak;
    }

    float renderTwoBars(int pattern)
    {
        processor->setPlaying(false);
        processor->panic();
        auto* selector = processor->parameters().getParameter("pattern");
        selector->setValueNotifyingHost(selector->convertTo0to1(static_cast<float>(pattern)));
        run(2);
        processor->setPlaying(true);
        const auto seconds = 8.0 * 60.0 / static_cast<double>(value("tempo"));
        return run(static_cast<int>(seconds * sampleRate / blockSize));
    }
};

juce::var contentOf(const PresetInfo& info)
{
    return juce::JSON::parse(info.file.loadFileAsString());
}

const Sequencer::Track& trackOf(const Processor& processor, int pattern, int track)
{
    return processor.session().sequence->bank[static_cast<std::size_t>(pattern)].tracks[static_cast<std::size_t>(track)];
}

bool isSilent(const Sequencer::Track& track)
{
    for (const auto& step : track.steps)
        if (step.on)
            return false;
    return true;
}

int rootNote(const juce::String& id)
{
    static const auto catalog = Forge::buildCatalog();
    for (const auto& spec : catalog)
        if (id == juce::String(Forge::soundId(spec)))
            return spec.rootNote;
    return -1;
}
}

TEST_CASE("the factory bank holds 20 styles of 5 unique presets", "[presets]")
{
    Rig rig;
    const auto& presets = rig.manager->presets();
    REQUIRE(presets.size() == styleCount * presetsPerStyle);
    REQUIRE(rig.manager->categories().size() == styleCount);

    std::set<juce::String> names;
    std::set<juce::String> contents;
    std::set<juce::String> samples;
    std::set<juce::String> pairs;
    for (const auto& preset : presets)
    {
        REQUIRE(preset.factory);
        REQUIRE(preset.category == preset.file.getParentDirectory().getFileName());
        REQUIRE(styleRanges.count(preset.category) == 1);
        const auto content = contentOf(preset);
        REQUIRE(static_cast<int>(content["schema"]) == 1);
        names.insert(preset.name);
        contents.insert(juce::JSON::toString(content["parameters"]) + juce::JSON::toString(content["pads"]) +
                        juce::JSON::toString(content["patterns"]));
        for (const auto& pad : *content["pads"].getArray())
            samples.insert(pad[0]["sample"].toString());
        pairs.insert(content["pads"][kickPad][0]["sample"].toString() + content["pads"][subPad][0]["sample"].toString());
    }
    for (const auto& category : rig.manager->categories())
        REQUIRE(rig.manager->find({{}, category, false}).size() == presetsPerStyle);
    REQUIRE(names.size() == presets.size());
    REQUIRE(contents.size() == presets.size());
    REQUIRE(pairs.size() == presets.size());
    REQUIRE(samples.size() >= 300);
}

TEST_CASE("every factory preset loads exactly and follows its style", "[presets]")
{
    Rig rig;
    for (int index = 0; index < static_cast<int>(rig.manager->presets().size()); ++index)
    {
        const auto info = rig.manager->presets()[static_cast<std::size_t>(index)];
        INFO(info.name);
        REQUIRE(rig.manager->load(index));
        const auto content = contentOf(info);

        for (auto* parameter : rig.processor->getParameters())
        {
            auto& ranged = dynamic_cast<juce::RangedAudioParameter&>(*parameter);
            const auto id = ranged.getParameterID();
            if (id == "hostsync")
                continue;
            const auto fallback = ranged.convertFrom0to1(ranged.getDefaultValue());
            const auto expected = static_cast<float>(content["parameters"].getProperty(id, fallback));
            INFO(id);
            REQUIRE(std::abs(rig.value(id) - expected) < 0.01f);
        }
        for (const auto& property : content["parameters"].getDynamicObject()->getProperties())
            REQUIRE(rig.processor->parameters().getParameter(property.name.toString()) != nullptr);

        const auto& range = styleRanges.at(info.category);
        REQUIRE((rig.value("tempo") >= range.minimumTempo && rig.value("tempo") <= range.maximumTempo));
        REQUIRE((rig.value("swing") >= range.minimumSwing && rig.value("swing") <= range.maximumSwing));

        const auto& pads = rig.processor->session().pads;
        const auto kickNote = rootNote(pads[kickPad][0].sample) + juce::roundToInt(rig.value("p01_tune"));
        const auto subNote = rootNote(pads[subPad][0].sample) + juce::roundToInt(rig.value("p05_tune"));
        REQUIRE(kickNote == subNote);

        for (int step = 2; step < 16; step += 4)
            REQUIRE(trackOf(*rig.processor, 0, openHatPad).steps[static_cast<std::size_t>(step)].on);
        for (int pattern = 0; pattern < 3; ++pattern)
            REQUIRE_FALSE(isSilent(trackOf(*rig.processor, pattern, kickPad)));
        REQUIRE(isSilent(trackOf(*rig.processor, 3, kickPad)));
        REQUIRE(rig.processor->session().sequence->song.length > 0);

        if (info.category == "Psytrance" || info.category == "Full-On" || info.category == "Dark Psy")
            for (int step = 0; step < 16; ++step)
                REQUIRE(trackOf(*rig.processor, 0, subPad).steps[static_cast<std::size_t>(step)].on == (step % 4 != 0));
        if (info.category == "Peak Time" || info.category == "Hypnotic")
            REQUIRE((rig.value("rmb_amount") > 0.0f && rig.value("p01_rumblesend") > 0.0f));
        if (info.category == "Dub Techno")
            REQUIRE((rig.value("p02_delaysend") > 0.0f && rig.value("p04_reverbsend") > 0.0f));
        if (info.category == "Minimal" || info.category == "Detroit")
            REQUIRE(rig.value("swing") > 50.0f);
    }
}

TEST_CASE("every factory pattern renders audibly under the ceiling", "[presets]")
{
    Rig rig;
    const auto floor = juce::Decibels::decibelsToGain(-30.0f);
    const auto ceiling = juce::Decibels::decibelsToGain(-0.3f);
    for (int index = 0; index < static_cast<int>(rig.manager->presets().size()); ++index)
    {
        INFO(rig.manager->presets()[static_cast<std::size_t>(index)].name);
        REQUIRE(rig.manager->load(index));
        REQUIRE(rig.processor->library().waitUntilIdle(10000));
        REQUIRE(rig.processor->library().missingPads() == 0);
        for (int pattern = 0; pattern < 4; ++pattern)
        {
            INFO(pattern);
            const auto peak = rig.renderTwoBars(pattern);
            REQUIRE(peak > floor);
            REQUIRE(peak <= ceiling + 0.0001f);
        }
    }
}

TEST_CASE("sound-only and pattern-only loads keep the other half", "[presets]")
{
    Rig rig;
    REQUIRE(rig.manager->load(0));
    const auto kick = rig.processor->session().pads[kickPad][0].sample;
    const auto tempo = rig.value("tempo");
    const auto bank = std::make_unique<Sequencer::Bank>(rig.processor->session().sequence->bank);

    REQUIRE(rig.manager->load(37, PresetScope::soundOnly));
    const auto otherKick = rig.processor->session().pads[kickPad][0].sample;
    REQUIRE(otherKick != kick);
    REQUIRE(rig.processor->session().sequence->bank == *bank);
    REQUIRE(rig.value("tempo") == tempo);

    REQUIRE(rig.manager->load(62, PresetScope::patternOnly));
    REQUIRE(rig.processor->session().pads[kickPad][0].sample == otherKick);
    REQUIRE_FALSE(rig.processor->session().sequence->bank == *bank);
    REQUIRE(rig.value("tempo") != tempo);
}

TEST_CASE("presets can be browsed, saved and marked as favourites", "[presets]")
{
    Rig rig;
    auto& manager = *rig.manager;
    REQUIRE(manager.loadNext(1));
    REQUIRE(manager.currentIndex() == 0);
    REQUIRE(manager.loadNext(-1));
    REQUIRE(manager.currentIndex() == 99);
    REQUIRE(manager.loadNext(1));
    REQUIRE(manager.currentIndex() == 0);
    REQUIRE(manager.find({"harbour fog", {}, false}).size() == 1);
    REQUIRE(manager.find({"trance", {}, false}).size() >= 40);
    REQUIRE(manager.find({"no such preset", {}, false}).empty());

    const auto factoryFile = manager.presets()[3].file;
    const auto factoryText = factoryFile.loadFileAsString();
    REQUIRE(manager.save(manager.presets()[3].name, "Mine", {"live"}));
    REQUIRE(factoryFile.loadFileAsString() == factoryText);
    REQUIRE(manager.presets().size() == 101);
    REQUIRE_FALSE(manager.presets()[static_cast<std::size_t>(manager.currentIndex())].factory);
    REQUIRE(manager.find({"live", "Mine", false}).size() == 1);
    REQUIRE_FALSE(manager.save("   ", {}, {}));

    manager.setFavourite(3, true);
    manager.setFavourite(100, true);
    PresetManager reopened{*rig.processor, juce::File{ATD_TEST_PRESET_DIR}, rig.userDirectory};
    REQUIRE(reopened.find({{}, {}, true}) == std::vector<int>{3, 100});
    reopened.setFavourite(3, false);
    REQUIRE(reopened.find({{}, {}, true}) == std::vector<int>{100});

    manager.loadInit();
    REQUIRE(manager.currentIndex() == -1);
    REQUIRE(rig.processor->session().pads[kickPad][0].sample == "KCK001");
    REQUIRE(isSilent(trackOf(*rig.processor, 0, kickPad)));
    REQUIRE(rig.value("tempo") == 138.0f);
    REQUIRE(rig.value("hostsync") == 0.0f);
}

TEST_CASE("presets of one style have clearly different rhythms", "[presets]")
{
    constexpr int minimumTracks = 5;
    constexpr int minimumSteps = 20;
    Rig rig;
    std::map<juce::String, std::vector<std::unique_ptr<Sequencer::Bank>>> banks;
    for (int index = 0; index < static_cast<int>(rig.manager->presets().size()); ++index)
    {
        REQUIRE(rig.manager->load(index));
        banks[rig.manager->presets()[static_cast<std::size_t>(index)].category].push_back(
            std::make_unique<Sequencer::Bank>(rig.processor->session().sequence->bank));
    }

    for (const auto& [style, group] : banks)
        for (std::size_t first = 0; first < group.size(); ++first)
            for (std::size_t second = first + 1; second < group.size(); ++second)
            {
                auto tracks = 0;
                auto steps = 0;
                for (std::size_t track = 0; track < (*group[first])[0].tracks.size(); ++track)
                {
                    const auto& left = (*group[first])[0].tracks[track].steps;
                    const auto& right = (*group[second])[0].tracks[track].steps;
                    auto changed = 0;
                    for (std::size_t step = 0; step < 16; ++step)
                        changed += left[step].on != right[step].on ? 1 : 0;
                    steps += changed;
                    tracks += changed > 0 ? 1 : 0;
                }
                INFO(style << " " << first << " " << second);
                REQUIRE(tracks >= minimumTracks);
                REQUIRE(steps >= minimumSteps);
            }
}

