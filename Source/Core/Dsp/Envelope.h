#pragma once

namespace ATD::Dsp
{
struct EnvelopeSettings
{
    float attackSeconds{};
    float holdSeconds{};
    float decaySeconds{0.1f};
    float curve{4.0f};
};

class Envelope
{
public:
    void trigger(const EnvelopeSettings& settings, float sampleRate) noexcept;
    float next() noexcept;
    bool isActive() const noexcept { return position < totalSamples; }
    bool isDecaying() const noexcept { return position > attackSamples + holdSamples; }
    void reset() noexcept { position = totalSamples; }

private:
    int attackSamples{};
    int holdSamples{};
    int decaySamples{};
    int totalSamples{};
    int position{};
    float decayCurve{1.0f};
};
}
