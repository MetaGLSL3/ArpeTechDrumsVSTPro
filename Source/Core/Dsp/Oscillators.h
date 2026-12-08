#pragma once

#include <array>

namespace ATD::Dsp
{
class Phase
{
public:
    void setIncrement(float frequency, float sampleRate) noexcept;
    float advance() noexcept;
    float increment() const noexcept { return step; }
    void reset(float position = 0.0f) noexcept { current = position; }

private:
    float current{};
    float step{};
};

class SineOscillator
{
public:
    void setFrequency(float frequency, float sampleRate) noexcept { phase.setIncrement(frequency, sampleRate); }
    void reset() noexcept { phase.reset(); }
    float next(float phaseModulation = 0.0f) noexcept;

private:
    Phase phase;
};

class SawOscillator
{
public:
    void setFrequency(float frequency, float sampleRate) noexcept { phase.setIncrement(frequency, sampleRate); }
    void reset() noexcept { phase.reset(); }
    float next() noexcept;

private:
    Phase phase;
};

class SquareOscillator
{
public:
    void setFrequency(float frequency, float sampleRate) noexcept { phase.setIncrement(frequency, sampleRate); }
    void reset() noexcept { phase.reset(); }
    float next() noexcept;

private:
    Phase phase;
};

class FmOscillator
{
public:
    void setFrequencies(float carrier, float modulator, float sampleRate) noexcept;
    void reset() noexcept;
    float next(float index) noexcept;

private:
    SineOscillator carrierOscillator;
    SineOscillator modulatorOscillator;
};

class MetallicCluster
{
public:
    static constexpr std::array<float, 6> baseFrequencies{205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};

    void setTune(float tune, float sampleRate) noexcept;
    void reset() noexcept;
    float next() noexcept;

private:
    std::array<SquareOscillator, baseFrequencies.size()> oscillators;
};
}
