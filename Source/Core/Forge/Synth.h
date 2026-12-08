#pragma once

#include "Core/Dsp/Math.h"
#include "Core/Dsp/Noise.h"
#include "Core/Dsp/Oscillators.h"
#include "Core/Dsp/Reverb.h"
#include "Core/Dsp/Shaper.h"
#include "Core/Dsp/Svf.h"
#include "Core/Forge/WavWriter.h"

#include <cmath>
#include <vector>

namespace ATD::Forge
{
using Buffer = std::vector<float>;

inline constexpr float rate = static_cast<float>(factorySampleRate);

inline float timeOf(std::size_t index) noexcept
{
    return static_cast<float>(index) / rate;
}

inline float fall(float time, float tau) noexcept
{
    return std::exp(-time / std::max(tau, 1.0e-4f));
}

inline float sweep(float from, float to, float progress) noexcept
{
    return from * std::pow(to / from, progress);
}

template <typename Frequency, typename Amplitude>
void addSine(Buffer& buffer, Frequency frequency, Amplitude amplitude, float start = 0.0f)
{
    auto phase = 0.0f;
    const auto first = static_cast<std::size_t>(start * rate);
    for (auto i = first; i < buffer.size(); ++i)
    {
        const auto time = timeOf(i - first);
        buffer[i] += std::sin(Dsp::twoPi * phase) * amplitude(time);
        phase += frequency(time) / rate;
        phase -= std::floor(phase);
    }
}

template <typename Oscillator, typename Frequency, typename Amplitude>
void addOscillator(Buffer& buffer, Frequency frequency, Amplitude amplitude)
{
    Oscillator oscillator;
    for (std::size_t i = 0; i < buffer.size(); ++i)
    {
        oscillator.setFrequency(frequency(timeOf(i)), rate);
        buffer[i] += oscillator.next() * amplitude(timeOf(i));
    }
}

template <typename Frequency, typename Index, typename Amplitude>
void addFm(Buffer& buffer, Frequency frequency, float ratio, Index index, Amplitude amplitude)
{
    Dsp::FmOscillator oscillator;
    for (std::size_t i = 0; i < buffer.size(); ++i)
    {
        const auto time = timeOf(i);
        oscillator.setFrequencies(frequency(time), frequency(time) * ratio, rate);
        buffer[i] += oscillator.next(index(time)) * amplitude(time);
    }
}

template <typename Frequency, typename Amplitude>
void addNoise(Buffer& buffer, std::uint64_t seed, Dsp::FilterMode mode, Frequency frequency, float q,
              Amplitude amplitude)
{
    Dsp::WhiteNoise noise{seed};
    Dsp::Svf filter;
    for (std::size_t i = 0; i < buffer.size(); ++i)
    {
        filter.set(mode, frequency(timeOf(i)), q, rate);
        buffer[i] += filter.process(noise.next()) * amplitude(timeOf(i));
    }
}

template <typename Amplitude>
void addCluster(Buffer& buffer, float tune, Amplitude amplitude)
{
    Dsp::MetallicCluster cluster;
    cluster.setTune(tune, rate);
    for (std::size_t i = 0; i < buffer.size(); ++i)
        buffer[i] += cluster.next() * amplitude(timeOf(i));
}

template <typename Frequency>
void filterBuffer(Buffer& buffer, Dsp::FilterMode mode, Frequency frequency, float q)
{
    Dsp::Svf filter;
    for (std::size_t i = 0; i < buffer.size(); ++i)
    {
        filter.set(mode, frequency(timeOf(i)), q, rate);
        buffer[i] = filter.process(buffer[i]);
    }
}

inline void filterFixed(Buffer& buffer, Dsp::FilterMode mode, float frequency, float q = 0.707f)
{
    filterBuffer(buffer, mode, [frequency](float) { return frequency; }, q);
}

void applyDrive(Buffer& buffer, Dsp::ShaperType type, float drive);
void applyCrush(Buffer& buffer, float bits, int hold);
void applyReverb(Buffer& buffer, float size, float mix, bool rightChannel);
void applyEcho(Buffer& buffer, float seconds, float gain);
void mix(Buffer& destination, const Buffer& source, float gain);
}
