#include "Core/Dsp/Svf.h"

#include "Core/Dsp/Math.h"

namespace ATD::Dsp
{
void Svf::set(FilterMode newMode, float frequency, float q, float sampleRate) noexcept
{
    mode = newMode;
    const auto cutoff = std::clamp(frequency, minimumFrequency, maximumFrequencyRatio * sampleRate);
    const auto g = std::tan(pi * cutoff / sampleRate);
    damping = 1.0f / std::clamp(q, minimumQ, maximumQ);
    a1 = 1.0f / (1.0f + g * (g + damping));
    a2 = g * a1;
    a3 = g * a2;
}

float Svf::process(float input) noexcept
{
    const auto v3 = input - second;
    const auto band = a1 * first + a2 * v3;
    const auto low = second + a2 * first + a3 * v3;
    first = flushDenormal(2.0f * band - first);
    second = flushDenormal(2.0f * low - second);

    switch (mode)
    {
        case FilterMode::highPass:
            return flushDenormal(input - damping * band - low);
        case FilterMode::bandPass:
            return flushDenormal(band);
        case FilterMode::lowPass:
            break;
    }
    return flushDenormal(low);
}

void Svf::reset() noexcept
{
    first = 0.0f;
    second = 0.0f;
}
}
