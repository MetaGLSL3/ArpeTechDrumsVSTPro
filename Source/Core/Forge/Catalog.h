#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace ATD::Forge
{
enum class Category
{
    kick,
    sub,
    snare,
    clap,
    rim,
    closedHat,
    openHat,
    ride,
    crash,
    tom,
    percussion,
    fx
};

inline constexpr int categoryCount = 12;
inline constexpr int familyCount = 10;
inline constexpr int variationCount = 10;
inline constexpr int soundsPerCategory = familyCount * variationCount;
inline constexpr int noRootNote = -1;

struct CategoryInfo
{
    std::string_view code;
    std::string_view folder;
    float minimumSeconds;
    float maximumSeconds;
    bool stereo;
    std::array<std::string_view, familyCount> families;
};

struct SoundSpec
{
    Category category{};
    int family{};
    int variation{};
    float seconds{};
    int rootNote{noRootNote};
    bool slowStart{};
};

const CategoryInfo& categoryInfo(Category category) noexcept;
std::vector<SoundSpec> buildCatalog();
std::string soundId(const SoundSpec& spec);
std::string soundName(const SoundSpec& spec);
std::string soundFileName(const SoundSpec& spec);
std::string catalogJson(const std::vector<SoundSpec>& specs);
std::string soundListMarkdown(const std::vector<SoundSpec>& specs);
float noteToFrequency(int note) noexcept;
}
