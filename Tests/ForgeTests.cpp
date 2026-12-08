#include "Core/Forge/Forge.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <numbers>
#include <set>
#include <string>
#include <vector>

using namespace ATD::Forge;

namespace
{
namespace fs = std::filesystem;

const fs::path contentDirectory{ATD_TEST_CONTENT_DIR};

struct Wave
{
    int channels{};
    int sampleRate{};
    int bits{};
    std::vector<std::vector<float>> data;
};

fs::path pathOf(const SoundSpec& spec)
{
    return contentDirectory / categoryInfo(spec.category).folder / soundFileName(spec);
}

std::vector<std::uint8_t> readBytes(const fs::path& path)
{
    std::ifstream stream{path, std::ios::binary};
    return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

std::uint32_t readValue(const std::vector<std::uint8_t>& bytes, std::size_t offset, int count)
{
    std::uint32_t value = 0;
    for (int i = 0; i < count; ++i)
        value |= static_cast<std::uint32_t>(bytes.at(offset + static_cast<std::size_t>(i))) << (8 * i);
    return value;
}

Wave readWave(const fs::path& path)
{
    const auto bytes = readBytes(path);
    Wave wave;
    wave.channels = static_cast<int>(readValue(bytes, 22, 2));
    wave.sampleRate = static_cast<int>(readValue(bytes, 24, 4));
    wave.bits = static_cast<int>(readValue(bytes, 34, 2));
    const auto frames = readValue(bytes, 40, 4) / static_cast<std::uint32_t>(wave.channels * 3);
    wave.data.assign(static_cast<std::size_t>(wave.channels), std::vector<float>(frames));
    std::size_t offset = 44;
    for (std::uint32_t frame = 0; frame < frames; ++frame)
        for (auto& channel : wave.data)
        {
            auto value = static_cast<std::int32_t>(readValue(bytes, offset, 3) << 8) >> 8;
            channel[frame] = static_cast<float>(value) / 8388607.0f;
            offset += 3;
        }
    return wave;
}

double correlation(const std::vector<float>& first, const std::vector<float>& second)
{
    double cross = 0.0;
    double firstEnergy = 0.0;
    double secondEnergy = 0.0;
    for (std::size_t i = 0; i < std::min(first.size(), second.size()); ++i)
        cross += static_cast<double>(first[i]) * second[i];
    for (const auto value : first)
        firstEnergy += static_cast<double>(value) * value;
    for (const auto value : second)
        secondEnergy += static_cast<double>(value) * value;
    return cross / std::sqrt(firstEnergy * secondEnergy);
}

double magnitudeAt(const std::vector<float>& samples, std::size_t first, std::size_t last, double frequency)
{
    double real = 0.0;
    double imaginary = 0.0;
    const auto length = static_cast<double>(last - first);
    for (auto i = first; i < last; ++i)
    {
        const auto window = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i - first) / length);
        const auto phase = 2.0 * std::numbers::pi * frequency * static_cast<double>(i) / factorySampleRate;
        real += samples[i] * window * std::cos(phase);
        imaginary += samples[i] * window * std::sin(phase);
    }
    return std::hypot(real, imaginary);
}

double dominantFrequency(const std::vector<float>& samples, std::size_t first, std::size_t last, double expected)
{
    auto best = 0.0;
    auto bestMagnitude = -1.0;
    for (int step = -150; step <= 150; ++step)
    {
        const auto frequency = expected * (1.0 + 0.001 * step);
        const auto magnitude = magnitudeAt(samples, first, last, frequency);
        if (magnitude > bestMagnitude)
        {
            best = frequency;
            bestMagnitude = magnitude;
        }
    }
    return best;
}
}

TEST_CASE("catalog has twelve categories of one hundred unique sounds", "[forge]")
{
    const auto specs = buildCatalog();
    REQUIRE(specs.size() == 1200);

    std::set<std::string> ids;
    std::set<std::string> names;
    for (const auto& spec : specs)
    {
        ids.insert(soundId(spec));
        names.insert(soundName(spec));
    }
    REQUIRE(ids.size() == 1200);
    REQUIRE(names.size() == 1200);
    REQUIRE(soundFileName(specs.front()) == "KCK_001_PeakPunch.wav");
    REQUIRE(soundId(specs.back()) == "FXS100");

    for (int category = 0; category < categoryCount; ++category)
    {
        const auto folder = contentDirectory / categoryInfo(static_cast<Category>(category)).folder;
        REQUIRE(std::distance(fs::directory_iterator{folder}, fs::directory_iterator{}) == soundsPerCategory);
    }
    REQUIRE(fs::exists(contentDirectory / "catalog.json"));
}

TEST_CASE("every factory file respects the format rules", "[forge]")
{
    const auto peakTarget = std::pow(10.0f, -1.0f / 20.0f);
    std::vector<std::string> failures;
    for (const auto& spec : buildCatalog())
    {
        const auto& info = categoryInfo(spec.category);
        const auto wave = readWave(pathOf(spec));
        const auto fail = [&](const char* reason) { failures.push_back(soundFileName(spec) + ": " + reason); };

        if (wave.sampleRate != 48000 || wave.bits != 24 || wave.channels != (info.stereo ? 2 : 1))
            fail("format");
        const auto seconds = static_cast<float>(wave.data[0].size()) / 48000.0f;
        if (seconds < info.minimumSeconds - 0.001f || seconds > info.maximumSeconds + 0.001f)
            fail("duration");

        auto peak = 0.0f;
        auto attack = 0.0f;
        for (const auto& channel : wave.data)
        {
            double sum = 0.0;
            for (std::size_t i = 0; i < channel.size(); ++i)
            {
                peak = std::max(peak, std::abs(channel[i]));
                if (i < 48)
                    attack = std::max(attack, std::abs(channel[i]));
                sum += channel[i];
            }
            if (std::abs(sum / static_cast<double>(channel.size())) >= 0.001)
                fail("direct current");
            if (std::abs(channel.back()) > 1.0e-6f)
                fail("end not silent");
        }
        if (std::abs(20.0f * std::log10(peak / peakTarget)) > 0.05f)
            fail("peak");
        if (!spec.slowStart && attack < 0.01f)
            fail("late start");
    }
    INFO(failures.size() << " failures, first: " << (failures.empty() ? "" : failures.front()));
    for (std::size_t i = 0; i < std::min<std::size_t>(failures.size(), 30); ++i)
        UNSCOPED_INFO(failures[i]);
    REQUIRE(failures.empty());
}

TEST_CASE("variations of a family are distinct", "[forge]")
{
    const auto specs = buildCatalog();
    std::vector<std::string> tooClose;
    for (std::size_t start = 0; start < specs.size(); start += variationCount)
    {
        std::vector<std::vector<float>> family;
        for (std::size_t i = 0; i < variationCount; ++i)
            family.push_back(readWave(pathOf(specs[start + i])).data[0]);
        for (std::size_t i = 0; i < variationCount; ++i)
            for (auto j = i + 1; j < variationCount; ++j)
                if (correlation(family[i], family[j]) >= 0.999)
                    tooClose.push_back(soundFileName(specs[start + i]) + " ~ " + soundFileName(specs[start + j]));
    }
    for (const auto& pair : tooClose)
        UNSCOPED_INFO(pair);
    REQUIRE(tooClose.empty());
}

TEST_CASE("kick and sub pitch match their root note", "[forge]")
{
    std::vector<std::string> detuned;
    for (const auto& spec : buildCatalog())
    {
        if (spec.category != Category::kick && spec.category != Category::sub)
            continue;
        const auto samples = readWave(pathOf(spec)).data[0];
        const auto first = spec.category == Category::kick ? samples.size() * 55 / 100 : 0;
        const auto expected = static_cast<double>(noteToFrequency(spec.rootNote));
        const auto measured = dominantFrequency(samples, first, samples.size(), expected);
        if (std::abs(measured / expected - 1.0) > 0.02)
            detuned.push_back(soundFileName(spec) + " expected " + std::to_string(expected) + " got " +
                              std::to_string(measured));
    }
    INFO(detuned.size() << " detuned");
    for (std::size_t i = 0; i < std::min<std::size_t>(detuned.size(), 30); ++i)
        UNSCOPED_INFO(detuned[i]);
    REQUIRE(detuned.empty());
}

TEST_CASE("a second render is byte identical, fast and small", "[forge]")
{
    const auto start = std::chrono::steady_clock::now();
    std::vector<std::string> different;
    std::uintmax_t totalSize = 0;
    for (const auto& spec : buildCatalog())
    {
        const auto onDisk = readBytes(pathOf(spec));
        totalSize += onDisk.size();
        if (encodeWav(renderSound(spec)) != onDisk)
            different.push_back(soundFileName(spec));
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    REQUIRE(different.empty());
    REQUIRE(elapsed < std::chrono::minutes{3});
    REQUIRE(totalSize <= 450ULL * 1024 * 1024);
}

TEST_CASE("published sound list is up to date", "[forge]")
{
    const auto path = fs::path{ATD_TEST_PRESET_DIR}.parent_path() / "docs" / "SoundList.md";
    auto bytes = readBytes(path);
    std::erase(bytes, static_cast<std::uint8_t>('\r'));
    const auto expected = soundListMarkdown(buildCatalog());
    REQUIRE(std::string{bytes.begin(), bytes.end()} == expected);
}
