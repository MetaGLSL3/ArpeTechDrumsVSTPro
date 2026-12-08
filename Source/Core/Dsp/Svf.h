#pragma once

namespace ATD::Dsp
{
enum class FilterMode
{
    lowPass,
    highPass,
    bandPass
};

class Svf
{
public:
    static constexpr float minimumFrequency = 20.0f;
    static constexpr float maximumFrequencyRatio = 0.45f;
    static constexpr float minimumQ = 0.5f;
    static constexpr float maximumQ = 12.0f;

    void set(FilterMode newMode, float frequency, float q, float sampleRate) noexcept;
    float process(float input) noexcept;
    void reset() noexcept;

private:
    FilterMode mode{FilterMode::lowPass};
    float damping{1.0f};
    float a1{1.0f};
    float a2{};
    float a3{};
    float first{};
    float second{};
};
}
