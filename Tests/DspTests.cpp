#include "Core/Dsp/Delay.h"
#include "Core/Dsp/Dynamics.h"
#include "Core/Dsp/Envelope.h"
#include "Core/Dsp/Eq.h"
#include "Core/Dsp/Math.h"
#include "Core/Dsp/Noise.h"
#include "Core/Dsp/Oscillators.h"
#include "Core/Dsp/Resampler.h"
#include "Core/Dsp/Reverb.h"
#include "Core/Dsp/Shaper.h"
#include "Core/Dsp/Svf.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <functional>
#include <numbers>
#include <vector>

using namespace ATD::Dsp;

namespace
{
constexpr float sampleRate = 48000.0f;
constexpr int oneSecond = 48000;

void fastFourierTransform(std::vector<std::complex<double>>& data)
{
    const auto size = data.size();
    for (std::size_t i = 1, j = 0; i < size; ++i)
    {
        auto bit = size >> 1;
        for (; (j & bit) != 0; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(data[i], data[j]);
    }
    for (std::size_t length = 2; length <= size; length <<= 1)
    {
        const auto root = std::polar(1.0, -2.0 * std::numbers::pi / static_cast<double>(length));
        for (std::size_t start = 0; start < size; start += length)
        {
            std::complex<double> twiddle{1.0, 0.0};
            for (std::size_t i = 0; i < length / 2; ++i)
            {
                const auto even = data[start + i];
                const auto odd = data[start + i + length / 2] * twiddle;
                data[start + i] = even + odd;
                data[start + i + length / 2] = even - odd;
                twiddle *= root;
            }
        }
    }
}

float steadyStateGainDecibels(Svf& filter, float frequency)
{
    SineOscillator sine;
    sine.setFrequency(frequency, sampleRate);
    double inputEnergy = 0.0;
    double outputEnergy = 0.0;
    for (int i = 0; i < 2 * oneSecond; ++i)
    {
        const auto input = sine.next();
        const auto output = filter.process(input);
        if (i >= oneSecond)
        {
            inputEnergy += input * input;
            outputEnergy += output * output;
        }
    }
    return static_cast<float>(10.0 * std::log10(outputEnergy / inputEnergy));
}

bool isClean(float value)
{
    return std::isfinite(value) && std::fpclassify(value) != FP_SUBNORMAL;
}
}

TEST_CASE("random sequences depend only on the seed", "[dsp]")
{
    Random first{42};
    Random second{42};
    Random other{43};
    auto differs = false;
    for (int i = 0; i < 1000; ++i)
    {
        const auto value = first.next();
        REQUIRE(value == second.next());
        differs = differs || value != other.next();
    }
    REQUIRE(differs);
}

TEST_CASE("sine oscillator frequency is exact", "[dsp]")
{
    SineOscillator sine;
    sine.setFrequency(1000.0f, sampleRate);
    auto crossings = 0;
    auto previous = sine.next(0.1f);
    for (int i = 0; i < oneSecond; ++i)
    {
        const auto current = sine.next(0.1f);
        crossings += (previous < 0.0f) != (current < 0.0f) ? 1 : 0;
        previous = current;
    }
    REQUIRE(std::abs(crossings - 2000) <= 1);
}

TEST_CASE("oscillators stay bounded", "[dsp]")
{
    SawOscillator saw;
    SquareOscillator square;
    FmOscillator fm;
    MetallicCluster cluster;
    saw.setFrequency(5000.0f, sampleRate);
    square.setFrequency(5000.0f, sampleRate);
    fm.setFrequencies(200.0f, 317.0f, sampleRate);
    cluster.setTune(2.0f, sampleRate);
    auto worst = 0.0f;
    for (int i = 0; i < oneSecond; ++i)
        worst = std::max({worst, std::abs(saw.next()), std::abs(square.next()), std::abs(fm.next(4.0f)),
                          std::abs(cluster.next())});
    REQUIRE(worst <= 1.01f);
}

TEST_CASE("pink noise falls three decibels per octave", "[dsp]")
{
    constexpr std::size_t size = 1 << 14;
    constexpr int blocks = 200;
    PinkNoise noise{7};
    std::vector<double> power(size / 2, 0.0);
    std::vector<std::complex<double>> data(size);
    for (int block = 0; block < blocks; ++block)
    {
        for (std::size_t i = 0; i < size; ++i)
        {
            const auto window = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / size);
            data[i] = {noise.next() * window, 0.0};
        }
        fastFourierTransform(data);
        for (std::size_t bin = 0; bin < power.size(); ++bin)
            power[bin] += std::norm(data[bin]);
    }

    std::vector<double> bands;
    for (const auto low : {100.0, 200.0, 400.0, 800.0, 1600.0, 3200.0, 5000.0})
    {
        const auto firstBin = static_cast<std::size_t>(low * size / sampleRate);
        const auto lastBin = static_cast<std::size_t>(2.0 * low * size / sampleRate);
        double energy = 0.0;
        for (auto bin = firstBin; bin < lastBin; ++bin)
            energy += power[bin];
        bands.push_back(10.0 * std::log10(energy));
    }
    double mean = 0.0;
    for (const auto band : bands)
        mean += band / static_cast<double>(bands.size());
    for (const auto band : bands)
        REQUIRE(std::abs(band - mean) <= 1.5);
}

TEST_CASE("envelope follows attack hold decay", "[dsp]")
{
    Envelope envelope;
    envelope.trigger({0.001f, 0.002f, 0.003f, 4.0f}, sampleRate);
    std::vector<float> values;
    while (envelope.isActive())
        values.push_back(envelope.next());

    REQUIRE(values.size() == 288);
    REQUIRE(values[0] == 0.0f);
    REQUIRE(values[48] == 1.0f);
    REQUIRE(values[143] == 1.0f);
    REQUIRE(std::is_sorted(values.begin() + 144, values.end(), std::greater<>()));
    REQUIRE(values.back() < 0.01f);
    REQUIRE(envelope.next() == 0.0f);
}

TEST_CASE("low pass is three decibels down at cutoff", "[dsp]")
{
    Svf filter;
    filter.set(FilterMode::lowPass, 1000.0f, 0.70710678f, sampleRate);
    REQUIRE(std::abs(steadyStateGainDecibels(filter, 1000.0f) + 3.01f) <= 0.5f);
}

TEST_CASE("filter stays stable at its limits", "[dsp]")
{
    for (const auto mode : {FilterMode::lowPass, FilterMode::highPass, FilterMode::bandPass})
        for (const auto frequency : {1.0f, 20.0f, 21600.0f, 96000.0f})
            for (const auto q : {0.5f, 12.0f})
            {
                Svf filter;
                filter.set(mode, frequency, q, sampleRate);
                WhiteNoise noise{3};
                auto worst = 0.0f;
                for (int i = 0; i < oneSecond; ++i)
                    worst = std::max(worst, std::abs(filter.process(noise.next())));
                REQUIRE(std::isfinite(worst));
                REQUIRE(worst < 100.0f);
            }
}

TEST_CASE("shapers bound their output", "[dsp]")
{
    for (const auto type : {ShaperType::soft, ShaperType::hard, ShaperType::fold})
        for (int step = -800; step <= 800; ++step)
            REQUIRE(std::abs(shape(type, static_cast<float>(step) * 0.01f)) <= 1.0001f);
}

TEST_CASE("oversampled shaper keeps the level of a quiet signal", "[dsp]")
{
    OversampledShaper shaper;
    SineOscillator sine;
    sine.setFrequency(1000.0f, sampleRate);
    auto peak = 0.0f;
    for (int i = 0; i < oneSecond; ++i)
    {
        const auto output = shaper.process(ShaperType::hard, 0.5f * sine.next(), 1.0f);
        if (i > 1000)
            peak = std::max(peak, std::abs(output));
    }
    REQUIRE(std::abs(peak - 0.5f) < 0.01f);
}

TEST_CASE("bit crusher quantizes and holds", "[dsp]")
{
    BitCrusher crusher;
    crusher.set(2.0f, 4);
    REQUIRE(crusher.process(0.6f) == 0.5f);
    for (int i = 0; i < 3; ++i)
        REQUIRE(crusher.process(-1.0f) == 0.5f);
    REQUIRE(crusher.process(-1.0f) == -1.0f);
}

TEST_CASE("hermite at unit ratio returns the input", "[dsp]")
{
    WhiteNoise noise{11};
    std::vector<float> samples(512);
    for (auto& sample : samples)
        sample = noise.next();
    for (std::size_t i = 0; i < samples.size(); ++i)
        REQUIRE(readHermite(samples, static_cast<double>(i)) == samples[i]);
    REQUIRE(readHermite(samples, 4000.0) == 0.0f);
}

TEST_CASE("ping pong delay alternates sides", "[dsp]")
{
    PingPongDelay delay;
    delay.prepare(sampleRate, 1.0f);
    delay.setDelaySamples(100);
    delay.setFeedback(0.5f);
    for (int i = 0; i <= 200; ++i)
    {
        const auto output = delay.process(i == 0 ? StereoSample{1.0f, 1.0f} : StereoSample{});
        REQUIRE(output.left == (i == 100 ? 1.0f : 0.0f));
        REQUIRE(output.right == (i == 200 ? 0.5f : 0.0f));
    }
}

TEST_CASE("limiter never exceeds its ceiling", "[dsp]")
{
    Limiter limiter;
    limiter.set(-0.3f, 0.05f, sampleRate);
    const auto ceiling = decibelsToGain(-0.3f);
    const auto loud = decibelsToGain(12.0f);
    WhiteNoise noise{5};
    auto worst = 0.0f;
    for (int i = 0; i < oneSecond; ++i)
    {
        const auto output = limiter.process({loud * noise.next(), loud * noise.next()});
        worst = std::max({worst, std::abs(output.left), std::abs(output.right)});
    }
    REQUIRE(worst <= ceiling);
}

TEST_CASE("compressor reduces gain above threshold", "[dsp]")
{
    Compressor compressor;
    compressor.set({-12.0f, 4.0f, 0.001f, 0.1f, 0.0f}, sampleRate);
    StereoSample output;
    for (int i = 0; i < oneSecond; ++i)
        output = compressor.process({1.0f, 1.0f});
    REQUIRE(std::abs(gainToDecibels(output.left) + 9.0f) < 0.1f);
}

TEST_CASE("equalizer is transparent when flat", "[dsp]")
{
    ThreeBandEq eq;
    eq.set(0.0f, 0.0f, 0.0f, sampleRate);
    WhiteNoise noise{9};
    auto worst = 0.0f;
    for (int i = 0; i < 1000; ++i)
    {
        const auto input = noise.next();
        worst = std::max(worst, std::abs(eq.process(input) - input));
    }
    REQUIRE(worst < 1.0e-4f);
}

TEST_CASE("recursive blocks end clean after silence", "[dsp]")
{
    Svf filter;
    OversampledShaper shaper;
    ThreeBandEq eq;
    PingPongDelay delay;
    Reverb reverb;
    Compressor compressor;
    Limiter limiter;
    PinkNoise pink{1};
    WhiteNoise noise{2};

    filter.set(FilterMode::lowPass, 200.0f, 12.0f, sampleRate);
    eq.set(12.0f, -12.0f, 12.0f, sampleRate);
    delay.prepare(sampleRate, 1.0f);
    delay.setDelaySamples(9000);
    delay.setFeedback(0.95f);
    reverb.prepare(sampleRate);
    reverb.set(1.0f, 0.5f);
    compressor.set({}, sampleRate);
    limiter.set(-0.3f, 0.05f, sampleRate);

    auto reverbEnergy = 0.0;
    auto clean = true;
    for (int i = 0; i < 11 * oneSecond; ++i)
    {
        const auto input = i < oneSecond ? noise.next() : 0.0f;
        const auto mono = eq.process(shaper.process(ShaperType::soft, filter.process(input), 4.0f));
        const auto echo = delay.process({mono, mono});
        const auto tail = reverb.process({input, input});
        const auto limited = limiter.process(compressor.process(tail));
        if (i >= oneSecond && i < 2 * oneSecond)
            reverbEnergy += tail.left * tail.left;
        clean = clean && isClean(mono) && isClean(echo.left) && isClean(echo.right) && isClean(tail.left) &&
                isClean(tail.right) && isClean(limited.left) && isClean(limited.right) && isClean(pink.next());
    }
    REQUIRE(clean);
    REQUIRE(reverbEnergy > 1.0);
}
