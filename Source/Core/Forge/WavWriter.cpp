#include "Core/Forge/WavWriter.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace ATD::Forge
{
namespace
{
constexpr int bytesPerSample = factoryBits / 8;
constexpr float fullScale = 8388607.0f;
constexpr std::uint32_t formatChunkSize = 16;
constexpr std::uint32_t headerAfterRiffSize = 36;

void append(std::vector<std::uint8_t>& bytes, std::uint32_t value, int count)
{
    for (int i = 0; i < count; ++i)
        bytes.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFFU));
}

void appendTag(std::vector<std::uint8_t>& bytes, std::string_view tag)
{
    for (const auto character : tag)
        bytes.push_back(static_cast<std::uint8_t>(character));
}
}

std::vector<std::uint8_t> encodeWav(const Audio& audio)
{
    const auto channels = audio.right.empty() ? 1U : 2U;
    const auto frames = audio.left.size();
    const auto blockAlign = channels * bytesPerSample;
    const auto dataSize = static_cast<std::uint32_t>(frames) * blockAlign;

    std::vector<std::uint8_t> bytes;
    bytes.reserve(headerAfterRiffSize + 8 + dataSize);
    appendTag(bytes, "RIFF");
    append(bytes, headerAfterRiffSize + dataSize + dataSize % 2, 4);
    appendTag(bytes, "WAVEfmt ");
    append(bytes, formatChunkSize, 4);
    append(bytes, 1, 2);
    append(bytes, channels, 2);
    append(bytes, factorySampleRate, 4);
    append(bytes, factorySampleRate * blockAlign, 4);
    append(bytes, blockAlign, 2);
    append(bytes, factoryBits, 2);
    appendTag(bytes, "data");
    append(bytes, dataSize, 4);

    const auto write = [&bytes](float value)
    {
        const auto scaled = std::lround(std::clamp(value, -1.0f, 1.0f) * fullScale);
        append(bytes, static_cast<std::uint32_t>(scaled), bytesPerSample);
    };
    for (std::size_t i = 0; i < frames; ++i)
    {
        write(audio.left[i]);
        if (channels == 2)
            write(audio.right[i]);
    }
    if (dataSize % 2 != 0)
        bytes.push_back(0);
    return bytes;
}
}
