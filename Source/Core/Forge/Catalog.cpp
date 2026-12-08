#include "Core/Forge/Catalog.h"

#include "Core/Dsp/Random.h"
#include "Core/Product.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace ATD::Forge
{
namespace
{
constexpr std::array<CategoryInfo, categoryCount> categories{{
    {"KCK", "Kick", 0.2f, 1.2f, false,
     {"PeakPunch", "HardTechno", "Industrial", "Schranz", "DubDeep", "Minimal", "Uplifting", "Psy", "HardTrance",
      "Analog909"}},
    {"SUB", "Sub", 0.1f, 2.0f, false,
     {"PureSine", "Warm", "RollingPsy", "FullOnTriplet", "Rumble", "Acid", "Reese", "FmSub", "Drone", "Stab"}},
    {"SNR", "Snare", 0.1f, 0.6f, false,
     {"Classic909", "Tight", "Trance", "BigRoom", "Industrial", "Lofi", "Psy", "Noise", "Layered", "Roll"}},
    {"CLP", "Clap", 0.1f, 0.8f, false,
     {"Classic909", "Tight", "Wide", "Reverb", "Distorted", "Snap", "Minimal", "Trance", "Dub", "Layered"}},
    {"RIM", "Rim", 0.03f, 0.3f, false,
     {"Classic", "Wood", "Metal", "Click", "Dub", "Detroit", "Psy", "Fm", "Noise", "Echo"}},
    {"CHH", "ClosedHat", 0.02f, 0.2f, false,
     {"Analog909", "Analog808", "Tight", "Crisp", "Dark", "Metallic", "Noise", "Psy", "Shuffle", "Lofi"}},
    {"OHH", "OpenHat", 0.2f, 1.0f, false,
     {"Analog909", "Analog808", "Sizzle", "Dark", "Bright", "Metallic", "Washed", "Offbeat", "Industrial", "Lofi"}},
    {"RDE", "Ride", 0.6f, 3.0f, true,
     {"Classic909", "Bell", "Dark", "Bright", "Washed", "Industrial", "Ping", "Trance", "Fm", "Lofi"}},
    {"CRS", "Crash", 1.5f, 4.0f, true,
     {"Classic", "Bright", "Dark", "Reversed", "NoiseWash", "Gated", "Impact", "Trance", "Industrial", "Short"}},
    {"TOM", "Tom", 0.15f, 0.9f, false,
     {"Analog909", "Analog808", "Low", "Mid", "High", "Tribal", "Distorted", "Fm", "Hypnotic", "Psy"}},
    {"PRC", "Percussion", 0.03f, 0.8f, false,
     {"Conga", "Bongo", "Shaker", "Tambourine", "Cowbell", "Clave", "Blip", "Zap", "Metal", "Organic"}},
    {"FXS", "FX", 0.2f, 8.0f, true,
     {"Riser", "Downlifter", "Impact", "Sweep", "ReverseCrash", "PsyZap", "Laser", "NoiseHit", "Atmosphere",
      "VocalFormant"}},
}};

constexpr std::array<std::array<float, familyCount>, categoryCount> familyLengths{{
    {0.30f, 0.35f, 0.45f, 0.20f, 0.85f, 0.12f, 0.40f, 0.10f, 0.45f, 0.40f},
    {0.45f, 0.45f, 0.05f, 0.04f, 0.70f, 0.15f, 0.55f, 0.30f, 0.90f, 0.12f},
    {0.35f, 0.15f, 0.40f, 0.90f, 0.40f, 0.30f, 0.20f, 0.45f, 0.55f, 0.75f},
    {0.30f, 0.10f, 0.40f, 0.90f, 0.35f, 0.08f, 0.12f, 0.45f, 0.75f, 0.50f},
    {0.15f, 0.20f, 0.45f, 0.03f, 0.55f, 0.20f, 0.12f, 0.35f, 0.15f, 0.90f},
    {0.35f, 0.25f, 0.12f, 0.30f, 0.30f, 0.45f, 0.35f, 0.15f, 0.60f, 0.40f},
    {0.40f, 0.45f, 0.65f, 0.40f, 0.50f, 0.55f, 0.90f, 0.20f, 0.55f, 0.40f},
    {0.55f, 0.45f, 0.50f, 0.55f, 0.90f, 0.50f, 0.15f, 0.65f, 0.45f, 0.35f},
    {0.55f, 0.60f, 0.55f, 0.45f, 0.75f, 0.20f, 0.75f, 0.80f, 0.50f, 0.05f},
    {0.35f, 0.65f, 0.60f, 0.40f, 0.25f, 0.45f, 0.45f, 0.35f, 0.55f, 0.20f},
    {0.35f, 0.25f, 0.20f, 0.40f, 0.35f, 0.08f, 0.08f, 0.25f, 0.65f, 0.30f},
    {0.80f, 0.60f, 0.40f, 0.55f, 0.35f, 0.04f, 0.10f, 0.12f, 0.90f, 0.20f},
}};

constexpr int lowestKickNote = 28;
constexpr int kickNoteSpan = 8;
constexpr int subNoteSpan = 6;
constexpr int lowestTomNote = 40;
constexpr std::uint64_t lengthSeed = 0x4154444C454E0000ULL;

float soundSeconds(const SoundSpec& spec)
{
    const auto& info = categoryInfo(spec.category);
    const auto categoryIndex = static_cast<std::size_t>(spec.category);
    Dsp::Random random{lengthSeed + categoryIndex * 1000 + static_cast<std::uint64_t>(spec.family * 10 + spec.variation)};
    const auto fraction = familyLengths[categoryIndex][static_cast<std::size_t>(spec.family)] *
                          (0.8f + 0.04f * static_cast<float>(spec.variation) + 0.05f * random.nextUnit());
    const auto range = info.maximumSeconds - info.minimumSeconds;
    return info.minimumSeconds + range * std::clamp(fraction, 0.02f, 0.99f);
}

int rootNoteFor(const SoundSpec& spec)
{
    const auto spread = spec.variation * 3 + spec.family;
    switch (spec.category)
    {
        case Category::kick:
            return lowestKickNote + spread % kickNoteSpan;
        case Category::sub:
            return lowestKickNote + spread % subNoteSpan;
        case Category::tom:
            return lowestTomNote + spread % kickNoteSpan;
        default:
            return noRootNote;
    }
}

bool startsSlowly(const SoundSpec& spec)
{
    const auto name = categoryInfo(spec.category).families[static_cast<std::size_t>(spec.family)];
    return name == "Reversed" || name == "Riser" || name == "Sweep" || name == "ReverseCrash" || name == "Atmosphere";
}

std::string paddedNumber(int value, std::size_t width)
{
    auto text = std::to_string(value);
    return std::string(width - std::min(width, text.size()), '0') + text;
}

int soundNumber(const SoundSpec& spec)
{
    return spec.family * variationCount + spec.variation + 1;
}

std::string familyName(const SoundSpec& spec)
{
    return std::string{categoryInfo(spec.category).families[static_cast<std::size_t>(spec.family)]};
}
}

const CategoryInfo& categoryInfo(Category category) noexcept
{
    return categories[static_cast<std::size_t>(category)];
}

std::vector<SoundSpec> buildCatalog()
{
    std::vector<SoundSpec> specs;
    specs.reserve(categoryCount * soundsPerCategory);
    for (int category = 0; category < categoryCount; ++category)
        for (int family = 0; family < familyCount; ++family)
            for (int variation = 0; variation < variationCount; ++variation)
            {
                SoundSpec spec{static_cast<Category>(category), family, variation};
                spec.seconds = soundSeconds(spec);
                spec.rootNote = rootNoteFor(spec);
                spec.slowStart = startsSlowly(spec);
                specs.push_back(spec);
            }
    return specs;
}

std::string soundId(const SoundSpec& spec)
{
    return std::string{categoryInfo(spec.category).code} + paddedNumber(soundNumber(spec), 3);
}

std::string soundName(const SoundSpec& spec)
{
    return std::string{categoryInfo(spec.category).folder} + " " + familyName(spec) + " " +
           paddedNumber(spec.variation + 1, 2);
}

std::string soundFileName(const SoundSpec& spec)
{
    return std::string{categoryInfo(spec.category).code} + "_" + paddedNumber(soundNumber(spec), 3) + "_" +
           familyName(spec) + ".wav";
}

std::string catalogJson(const std::vector<SoundSpec>& specs)
{
    std::ostringstream json;
    json << "{\n  \"schema\": " << schemaVersion << ",\n  \"samples\": [";
    auto separator = "";
    for (const auto& spec : specs)
    {
        const auto& info = categoryInfo(spec.category);
        json << separator << "\n    {\"id\": \"" << soundId(spec) << "\", \"name\": \"" << soundName(spec)
             << "\", \"category\": \"" << info.folder << "\", \"family\": \"" << familyName(spec)
             << "\", \"file\": \"" << info.folder << "/" << soundFileName(spec) << "\", \"rootNote\": "
             << spec.rootNote << ", \"seconds\": " << spec.seconds << "}";
        separator = ",";
    }
    json << "\n  ]\n}\n";
    return json.str();
}

std::string soundListMarkdown(const std::vector<SoundSpec>& specs)
{
    std::ostringstream text;
    text << "# Factory sound list\n";
    for (const auto& spec : specs)
    {
        if (spec.family == 0 && spec.variation == 0)
            text << "\n## " << categoryInfo(spec.category).folder << "\n\n";
        text << "- `" << soundId(spec) << "` " << soundName(spec) << "\n";
    }
    return text.str();
}

float noteToFrequency(int note) noexcept
{
    return 440.0f * std::exp2(static_cast<float>(note - 69) / 12.0f);
}
}
