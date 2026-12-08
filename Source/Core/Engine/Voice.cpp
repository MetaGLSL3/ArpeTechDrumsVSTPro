#include "Core/Engine/Voice.h"

#include "Core/Dsp/Math.h"
#include "Core/Dsp/Resampler.h"

#include <numbers>

namespace ATD::Engine
{
namespace
{
constexpr float maximumDriveGain = 15.0f;
constexpr float integralTolerance = 1.0e-3f;
constexpr float fullBits = 16.0f;
constexpr float crushedBitRange = 12.0f;
constexpr float crushedHoldRange = 7.0f;
constexpr float velocityCutoffOctaves = 4.0f;
constexpr float semitonesPerOctave = 12.0f;
constexpr float maximumStartFraction = 0.9f;

float logCosh(float x) noexcept
{
    const auto magnitude = std::abs(x);
    return magnitude + std::log1p(std::exp(-2.0f * magnitude)) - std::numbers::ln2_v<float>;
}

Dsp::FilterMode filterMode(PadFilter filter) noexcept
{
    switch (filter)
    {
        case PadFilter::highPass: return Dsp::FilterMode::highPass;
        case PadFilter::bandPass: return Dsp::FilterMode::bandPass;
        default: return Dsp::FilterMode::lowPass;
    }
}

PadSettings applyLocks(PadSettings settings, const StepLocks& locks) noexcept
{
    if (locks.has(StepLocks::pitchBit))
        settings.tuneSemitones += locks.pitchSemitones;
    if (locks.has(StepLocks::decayBit))
    {
        settings.holdSeconds = 0.0f;
        settings.decaySeconds = locks.decaySeconds;
    }
    if (locks.has(StepLocks::cutoffBit))
    {
        settings.cutoff = locks.cutoff;
        if (settings.filter == PadFilter::off)
            settings.filter = PadFilter::lowPass;
    }
    if (locks.has(StepLocks::startBit))
        settings.startFraction = locks.startFraction;
    return settings;
}
}

void AntialiasedSaturator::set(float amount) noexcept
{
    const auto clamped = std::clamp(amount, 0.0f, 1.0f);
    gain = clamped > 0.0f ? 1.0f + clamped * maximumDriveGain : 0.0f;
    normaliser = clamped > 0.0f ? 1.0f / std::tanh(gain) : 1.0f;
}

float AntialiasedSaturator::process(float input) noexcept
{
    const auto driven = input * gain;
    const auto integral = logCosh(driven);
    const auto difference = driven - previousInput;
    const auto output = std::abs(difference) > integralTolerance
                            ? (integral - previousIntegral) / difference
                            : std::tanh(0.5f * (driven + previousInput));
    previousInput = driven;
    previousIntegral = integral;
    return output * normaliser;
}

void AntialiasedSaturator::reset() noexcept
{
    previousInput = 0.0f;
    previousIntegral = 0.0f;
}

void Voice::start(const PadSettings& pad, int padIndex, float velocity, float outputRate,
                  const StepLocks& locks) noexcept
{
    const auto settings = applyLocks(pad, locks);
    const auto pan = locks.has(StepLocks::panBit) ? std::clamp(locks.pan, -1.0f, 1.0f) : 0.0f;
    leftBalance = std::min(1.0f, 1.0f - pan);
    rightBalance = std::min(1.0f, 1.0f + pan);
    const auto strength = std::clamp(velocity, 0.0f, 1.0f);
    const auto softness = strength - 1.0f;
    padNumber = padIndex;
    group = settings.chokeGroup;
    reversed = settings.reverse;
    velocityGain = 1.0f + std::clamp(settings.velocitySensitivity, 0.0f, 1.0f) * softness;
    stereo = false;
    age = 0;
    fadeLength = 0;
    fadeRemaining = 0;
    level = velocityGain;

    const auto semitones = settings.tuneSemitones + settings.velocityToPitchSemitones * softness;
    active = false;
    for (std::size_t i = 0; i < layers.size(); ++i)
    {
        const auto& source = settings.layers[i];
        auto& layer = layers[i];
        layer = {};
        if (source.sample == nullptr || source.sample->left.empty())
            continue;
        layer.sample = source.sample;
        layer.gain = source.gain;
        layer.increment = static_cast<double>(source.sample->sampleRate / outputRate) *
                          std::exp2(static_cast<double>(semitones + source.tuneSemitones) / semitonesPerOctave);
        layer.position = std::floor(static_cast<double>(std::clamp(settings.startFraction, 0.0f, maximumStartFraction)) *
                                    static_cast<double>(source.sample->left.size()));
        stereo = stereo || !source.sample->right.empty();
        active = true;
    }

    filtered = settings.filter != PadFilter::off;
    crushed = settings.crush > 0.0f;
    const auto cutoff = settings.cutoff * std::exp2(settings.velocityToCutoff * velocityCutoffOctaves * softness);
    const auto bits = fullBits - crushedBitRange * settings.crush;
    const auto hold = 1 + static_cast<int>(std::lround(crushedHoldRange * settings.crush));
    for (auto& channel : channels)
    {
        channel.filter.reset();
        channel.filter.set(filterMode(settings.filter), cutoff, settings.resonance, outputRate);
        channel.saturator.reset();
        channel.saturator.set(settings.drive);
        channel.crusher.reset();
        channel.crusher.set(bits, hold);
    }

    envelope.trigger({settings.attackSeconds, settings.holdSeconds, settings.decaySeconds}, outputRate);
}

float Voice::shapeChannel(Channel& channel, float input) noexcept
{
    auto value = filtered ? channel.filter.process(input) : input;
    if (channel.saturator.isActive())
        value = channel.saturator.process(value);
    if (crushed)
        value = channel.crusher.process(value);
    return value;
}

Dsp::StereoSample Voice::next() noexcept
{
    if (!active)
        return {};

    Dsp::StereoSample sum;
    auto playing = false;
    for (auto& layer : layers)
    {
        if (layer.sample == nullptr)
            continue;
        const auto frames = static_cast<double>(layer.sample->left.size());
        if (layer.position >= frames)
            continue;
        const auto position = reversed ? frames - 1.0 - layer.position : layer.position;
        const auto left = Dsp::readHermite(layer.sample->left, position);
        const auto right = layer.sample->right.empty() ? left : Dsp::readHermite(layer.sample->right, position);
        sum.left += layer.gain * left;
        sum.right += layer.gain * right;
        layer.position += layer.increment;
        playing = playing || layer.position < frames;
    }

    auto amplitude = envelope.next() * velocityGain;
    if (fadeLength > 0)
    {
        --fadeRemaining;
        amplitude *= static_cast<float>(fadeRemaining) / static_cast<float>(fadeLength);
        playing = playing && fadeRemaining > 0;
    }
    level = amplitude;
    ++age;
    active = playing && envelope.isActive();

    const auto left = shapeChannel(channels[0], sum.left);
    const auto right = stereo ? shapeChannel(channels[1], sum.right) : left;
    return {left * amplitude * leftBalance, right * amplitude * rightBalance};
}

void Voice::fadeOut(int samples) noexcept
{
    const auto length = std::max(1, samples);
    if (fadeLength > 0 && fadeRemaining <= length)
        return;
    fadeLength = length;
    fadeRemaining = length;
}
}
