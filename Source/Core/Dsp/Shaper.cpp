#include "Core/Dsp/Shaper.h"

#include "Core/Dsp/Math.h"

namespace ATD::Dsp
{
namespace
{
constexpr float cutoffRatio = 0.9f * 0.5f / static_cast<float>(OversampledShaper::factor);
constexpr float minimumBits = 1.0f;
constexpr float maximumBits = 16.0f;

float sinc(float x) noexcept
{
    return std::abs(x) < 1.0e-6f ? 1.0f : std::sin(pi * x) / (pi * x);
}

float blackman(int index, int length) noexcept
{
    const auto phase = twoPi * static_cast<float>(index) / static_cast<float>(length - 1);
    return 0.42f - 0.5f * std::cos(phase) + 0.08f * std::cos(2.0f * phase);
}
}

float shape(ShaperType type, float input) noexcept
{
    switch (type)
    {
        case ShaperType::hard:
            return std::clamp(input, -1.0f, 1.0f);
        case ShaperType::fold:
            return std::asin(std::sin(input * pi * 0.5f)) * 2.0f / pi;
        case ShaperType::soft:
            break;
    }
    return std::tanh(input);
}

FirLowPass::FirLowPass() noexcept
{
    auto sum = 0.0f;
    const auto centre = 0.5f * static_cast<float>(length - 1);
    for (int i = 0; i < length; ++i)
    {
        const auto offset = static_cast<float>(i) - centre;
        coefficients[static_cast<std::size_t>(i)] = sinc(2.0f * cutoffRatio * offset) * blackman(i, length);
        sum += coefficients[static_cast<std::size_t>(i)];
    }
    for (auto& coefficient : coefficients)
        coefficient /= sum;
}

float FirLowPass::process(float input) noexcept
{
    history[static_cast<std::size_t>(writeIndex)] = input;
    auto output = 0.0f;
    auto readIndex = writeIndex;
    for (const auto coefficient : coefficients)
    {
        output += coefficient * history[static_cast<std::size_t>(readIndex)];
        readIndex = readIndex == 0 ? length - 1 : readIndex - 1;
    }
    writeIndex = (writeIndex + 1) % length;
    return flushDenormal(output);
}

void FirLowPass::reset() noexcept
{
    history.fill(0.0f);
    writeIndex = 0;
}

float OversampledShaper::process(ShaperType type, float input, float drive) noexcept
{
    auto output = 0.0f;
    for (int i = 0; i < factor; ++i)
    {
        const auto stuffed = i == 0 ? input * static_cast<float>(factor) : 0.0f;
        const auto shaped = shape(type, interpolator.process(stuffed) * drive);
        const auto filtered = decimator.process(shaped);
        if (i == 0)
            output = filtered;
    }
    return output;
}

void OversampledShaper::reset() noexcept
{
    interpolator.reset();
    decimator.reset();
}

void BitCrusher::set(float bits, int holdSamples) noexcept
{
    levels = std::exp2(std::clamp(bits, minimumBits, maximumBits) - 1.0f);
    period = std::max(1, holdSamples);
}

float BitCrusher::process(float input) noexcept
{
    if (counter == 0)
        held = std::round(input * levels) / levels;
    counter = counter + 1 >= period ? 0 : counter + 1;
    return held;
}

void BitCrusher::reset() noexcept
{
    counter = 0;
    held = 0.0f;
}
}
