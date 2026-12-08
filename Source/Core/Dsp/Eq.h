#pragma once

namespace ATD::Dsp
{
class Biquad
{
public:
    void setLowShelf(float frequency, float gainDecibels, float sampleRate) noexcept;
    void setPeak(float frequency, float q, float gainDecibels, float sampleRate) noexcept;
    void setHighShelf(float frequency, float gainDecibels, float sampleRate) noexcept;
    float process(float input) noexcept;
    void reset() noexcept;

private:
    void normalise(float b0, float b1, float b2, float a0, float a1, float a2) noexcept;

    float c0{1.0f};
    float c1{};
    float c2{};
    float d1{};
    float d2{};
    float first{};
    float second{};
};

class ThreeBandEq
{
public:
    static constexpr float lowFrequency = 120.0f;
    static constexpr float midFrequency = 1000.0f;
    static constexpr float highFrequency = 8000.0f;

    void set(float lowDecibels, float midDecibels, float highDecibels, float sampleRate) noexcept;
    float process(float input) noexcept;
    void reset() noexcept;

private:
    Biquad low;
    Biquad mid;
    Biquad high;
};
}
