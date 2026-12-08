#include "Core/Dsp/Eq.h"

#include "Core/Dsp/Math.h"

namespace ATD::Dsp
{
namespace
{
constexpr float midQ = 0.8f;

struct Design
{
    float amplitude;
    float cosine;
    float sine;
};

Design makeDesign(float frequency, float gainDecibels, float sampleRate) noexcept
{
    const auto omega = twoPi * std::min(frequency, 0.45f * sampleRate) / sampleRate;
    return {std::pow(10.0f, gainDecibels / 40.0f), std::cos(omega), std::sin(omega)};
}
}

void Biquad::normalise(float b0, float b1, float b2, float a0, float a1, float a2) noexcept
{
    c0 = b0 / a0;
    c1 = b1 / a0;
    c2 = b2 / a0;
    d1 = a1 / a0;
    d2 = a2 / a0;
}

void Biquad::setLowShelf(float frequency, float gainDecibels, float sampleRate) noexcept
{
    const auto [a, cosine, sine] = makeDesign(frequency, gainDecibels, sampleRate);
    const auto beta = std::sqrt(2.0f * a) * sine;
    normalise(a * ((a + 1.0f) - (a - 1.0f) * cosine + beta), 2.0f * a * ((a - 1.0f) - (a + 1.0f) * cosine),
              a * ((a + 1.0f) - (a - 1.0f) * cosine - beta), (a + 1.0f) + (a - 1.0f) * cosine + beta,
              -2.0f * ((a - 1.0f) + (a + 1.0f) * cosine), (a + 1.0f) + (a - 1.0f) * cosine - beta);
}

void Biquad::setPeak(float frequency, float q, float gainDecibels, float sampleRate) noexcept
{
    const auto [a, cosine, sine] = makeDesign(frequency, gainDecibels, sampleRate);
    const auto alpha = sine / (2.0f * q);
    normalise(1.0f + alpha * a, -2.0f * cosine, 1.0f - alpha * a, 1.0f + alpha / a, -2.0f * cosine, 1.0f - alpha / a);
}

void Biquad::setHighShelf(float frequency, float gainDecibels, float sampleRate) noexcept
{
    const auto [a, cosine, sine] = makeDesign(frequency, gainDecibels, sampleRate);
    const auto beta = std::sqrt(2.0f * a) * sine;
    normalise(a * ((a + 1.0f) + (a - 1.0f) * cosine + beta), -2.0f * a * ((a - 1.0f) + (a + 1.0f) * cosine),
              a * ((a + 1.0f) + (a - 1.0f) * cosine - beta), (a + 1.0f) - (a - 1.0f) * cosine + beta,
              2.0f * ((a - 1.0f) - (a + 1.0f) * cosine), (a + 1.0f) - (a - 1.0f) * cosine - beta);
}

float Biquad::process(float input) noexcept
{
    const auto output = flushDenormal(c0 * input + first);
    first = flushDenormal(c1 * input - d1 * output + second);
    second = flushDenormal(c2 * input - d2 * output);
    return output;
}

void Biquad::reset() noexcept
{
    first = 0.0f;
    second = 0.0f;
}

void ThreeBandEq::set(float lowDecibels, float midDecibels, float highDecibels, float sampleRate) noexcept
{
    low.setLowShelf(lowFrequency, lowDecibels, sampleRate);
    mid.setPeak(midFrequency, midQ, midDecibels, sampleRate);
    high.setHighShelf(highFrequency, highDecibels, sampleRate);
}

float ThreeBandEq::process(float input) noexcept
{
    return high.process(mid.process(low.process(input)));
}

void ThreeBandEq::reset() noexcept
{
    low.reset();
    mid.reset();
    high.reset();
}
}
