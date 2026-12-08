#include "Plugin/SmartKit.h"

#include "Core/Dsp/Random.h"
#include "Core/Forge/Catalog.h"

#include <map>
#include <set>

namespace ATD
{
namespace
{
constexpr std::size_t kickPad = 0;
constexpr std::size_t subPad = 4;

std::size_t pick(Dsp::Random& random, std::size_t count)
{
    const auto index = static_cast<std::size_t>(random.nextUnit() * static_cast<float>(count));
    return std::min(index, count - 1);
}

const SoundEntry& soundOfFamily(int category, int family, Dsp::Random& random)
{
    const auto first = category * Forge::soundsPerCategory + family * Forge::variationCount;
    const auto variation = pick(random, Forge::variationCount);
    return soundCatalogue()[static_cast<std::size_t>(first) + variation];
}
}

const std::vector<SoundEntry>& soundCatalogue()
{
    static const auto entries = []
    {
        std::vector<SoundEntry> result;
        for (const auto& spec : Forge::buildCatalog())
            result.push_back({juce::String(Forge::soundId(spec)), juce::String(Forge::soundName(spec)),
                              static_cast<int>(spec.category), spec.family, spec.rootNote});
        return result;
    }();
    return entries;
}

const SoundEntry* findSound(const juce::String& id)
{
    static const auto index = []
    {
        std::map<juce::String, const SoundEntry*> result;
        for (const auto& entry : soundCatalogue())
            result[entry.id] = &entry;
        return result;
    }();
    const auto found = index.find(id);
    return found == index.end() ? nullptr : found->second;
}

juce::String randomSoundInCategory(int category, std::uint64_t seed)
{
    Dsp::Random random{seed};
    const auto family = static_cast<int>(pick(random, Forge::familyCount));
    return soundOfFamily(category, family, random).id;
}

PadSources smartKit(const PadSources& current, std::uint32_t lockedPads, const std::vector<PadSources>& styleKits,
                    std::uint64_t seed)
{
    auto result = current;
    Dsp::Random random{seed};
    for (std::size_t pad = 0; pad < result.size(); ++pad)
    {
        if ((lockedPads & (1U << pad)) != 0)
            continue;
        std::set<std::pair<int, int>> families;
        for (const auto& kit : styleKits)
            if (const auto* sound = findSound(kit[pad][0].sample))
                families.insert({sound->category, sound->family});
        if (families.empty())
            if (const auto* sound = findSound(current[pad][0].sample))
                families.insert({sound->category, sound->family});
        if (families.empty())
            continue;
        const auto chosen = std::next(families.begin(), static_cast<std::ptrdiff_t>(pick(random, families.size())));
        result[pad][0].sample = soundOfFamily(chosen->first, chosen->second, random).id;
    }
    return result;
}

bool subTuneForKick(const PadSources& pads, float kickTune, float& subTune)
{
    const auto* kick = findSound(pads[kickPad][0].sample);
    const auto* sub = findSound(pads[subPad][0].sample);
    if (kick == nullptr || sub == nullptr || kick->rootNote < 0 || sub->rootNote < 0)
        return false;
    subTune = static_cast<float>(kick->rootNote - sub->rootNote) + kickTune;
    return true;
}
}
