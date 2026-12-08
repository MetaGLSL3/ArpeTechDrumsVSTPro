#pragma once

#include <array>

namespace ATD::Dsp
{
enum class ShaperType
{
    soft,
    hard,
    fold
};

float shape(ShaperType type, float input) noexcept;

class FirLowPass
{
public:
    static constexpr int length = 64;

    FirLowPass() noexcept;
    float process(float input) noexcept;
    void reset() noexcept;

private:
    std::array<float, length> coefficients{};
    std::array<float, length> history{};
    int writeIndex{};
};

class OversampledShaper
{
public:
    static constexpr int factor = 4;

    float process(ShaperType type, float input, float drive) noexcept;
    void reset() noexcept;

private:
    FirLowPass interpolator;
    FirLowPass decimator;
};

class BitCrusher
{
public:
    void set(float bits, int holdSamples) noexcept;
    float process(float input) noexcept;
    void reset() noexcept;

private:
    float levels{32768.0f};
    int period{1};
    int counter{};
    float held{};
};
}
