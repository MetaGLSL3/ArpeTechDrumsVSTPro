#include "Core/Dsp/Reverb.h"

#include "Core/Dsp/Math.h"

namespace ATD::Dsp
{
namespace
{
constexpr std::array<int, Reverb::lineCount> referenceLengths{1423, 1601, 1867, 2053, 2251, 2399, 2617, 2797};
constexpr float referenceRate = 48000.0f;
constexpr float shortestDecaySeconds = 0.2f;
constexpr float longestDecaySeconds = 8.0f;
constexpr float maximumDamping = 0.85f;
constexpr float decayDecibels = -60.0f;
constexpr float outputGain = 0.35f;
}

void Reverb::prepare(float newSampleRate)
{
    sampleRate = newSampleRate;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        const auto length = static_cast<float>(referenceLengths[i]) * sampleRate / referenceRate;
        lines[i].buffer.assign(static_cast<std::size_t>(std::lround(length)), 0.0f);
    }
    reset();
    set(roomSize, dampingAmount);
}

void Reverb::set(float size, float damping) noexcept
{
    roomSize = std::clamp(size, 0.0f, 1.0f);
    dampingAmount = std::clamp(damping, 0.0f, 1.0f);
    const auto seconds = shortestDecaySeconds * std::pow(longestDecaySeconds / shortestDecaySeconds, roomSize);
    for (auto& line : lines)
    {
        const auto lineSeconds = static_cast<float>(line.buffer.size()) / sampleRate;
        line.gain = decibelsToGain(decayDecibels * lineSeconds / seconds);
    }
}

StereoSample Reverb::process(StereoSample input) noexcept
{
    if (lines.front().buffer.empty())
        return {};

    std::array<float, lineCount> outputs{};
    const auto coefficient = dampingAmount * maximumDamping;
    auto sum = 0.0f;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        auto& line = lines[i];
        const auto delayed = line.buffer[line.index];
        line.lowPass = flushDenormal(delayed + coefficient * (line.lowPass - delayed));
        outputs[i] = line.lowPass;
        sum += line.lowPass;
    }

    StereoSample result;
    const auto reflection = sum * 2.0f / static_cast<float>(lineCount);
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        auto& line = lines[i];
        const auto source = i % 2 == 0 ? input.left : input.right;
        line.buffer[line.index] = flushDenormal(source + line.gain * (outputs[i] - reflection));
        line.index = line.index + 1 == line.buffer.size() ? 0 : line.index + 1;

        const auto sign = (i / 2) % 2 == 0 ? 1.0f : -1.0f;
        auto& channel = i % 2 == 0 ? result.left : result.right;
        channel += sign * outputs[i] * outputGain;
    }
    result.left = flushDenormal(result.left);
    result.right = flushDenormal(result.right);
    return result;
}

void Reverb::reset() noexcept
{
    for (auto& line : lines)
    {
        std::fill(line.buffer.begin(), line.buffer.end(), 0.0f);
        line.index = 0;
        line.lowPass = 0.0f;
    }
}
}
