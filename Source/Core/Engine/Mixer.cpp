#include "Core/Engine/Mixer.h"

#include "Core/Dsp/Math.h"

#include <algorithm>

namespace ATD::Engine
{
namespace
{
constexpr float maximumDelaySeconds = 4.0f;
constexpr float smoothingSeconds = 0.005f;
constexpr float rumbleRoomSize = 0.6f;
constexpr float rumbleDamping = 0.7f;
constexpr float rumbleDrive = 0.25f;
constexpr float rumbleSubsonic = 30.0f;
constexpr float butterworth = 0.707f;
}

void Mixer::prepare(float newSampleRate)
{
    sampleRate = newSampleRate;
    delay.prepare(sampleRate, maximumDelaySeconds);
    reverb.prepare(sampleRate);
    rumbleReverb.prepare(sampleRate);
    rumbleReverb.set(rumbleRoomSize, rumbleDamping);
    rumbleHighPass.set(Dsp::FilterMode::highPass, rumbleSubsonic, butterworth, sampleRate);
    rumbleSaturator.set(rumbleDrive);
    ducker.prepare(sampleRate);
    master.prepare(sampleRate);
    smoothing = Dsp::onePoleCoefficient(smoothingSeconds, sampleRate);
    setEffects({}, 138.0);
    updateTargets();
    reset();
}

void Mixer::setStrip(int pad, const StripSettings& settings) noexcept
{
    if (pad < 0 || pad >= padCount)
        return;
    strips[static_cast<std::size_t>(pad)].settings = settings;
    updateTargets();
}

void Mixer::updateTargets() noexcept
{
    const auto anySolo =
        std::any_of(strips.begin(), strips.end(), [](const Strip& strip) { return strip.settings.solo; });
    for (auto& strip : strips)
    {
        const auto& settings = strip.settings;
        const auto audible = !settings.mute && (!anySolo || settings.solo);
        const auto gain = audible ? Dsp::decibelsToGain(settings.levelDecibels) : 0.0f;
        const auto angle = (std::clamp(settings.pan, -1.0f, 1.0f) + 1.0f) * Dsp::pi * 0.25f;
        strip.target = {gain * std::cos(angle), gain * std::sin(angle), settings.delaySend, settings.reverbSend,
                        settings.rumbleSend, settings.duck};
    }
}

void Mixer::setEffects(const EffectSettings& settings, double tempo) noexcept
{
    const auto division = std::clamp(settings.delayDivision, 0, static_cast<int>(delayDivisionQuarters.size()) - 1);
    const auto seconds = delayDivisionQuarters[static_cast<std::size_t>(division)] * 60.0 / std::max(tempo, 1.0);
    delay.setDelaySamples(static_cast<int>(std::lround(seconds * sampleRate)));
    delay.setFeedback(settings.delayFeedback);
    reverb.set(settings.reverbSize, settings.reverbDamping);
    for (auto& filter : rumbleLowPass)
        filter.set(Dsp::FilterMode::lowPass, settings.rumbleTone, butterworth, sampleRate);
    rumbleAmount = std::clamp(settings.rumbleAmount, 0.0f, 1.0f);
    ducker.setRelease(settings.duckReleaseSeconds);
}

float Mixer::processRumble(float input, float duckDepth) noexcept
{
    const auto wet = rumbleReverb.process({input, input});
    auto value = 0.5f * (wet.left + wet.right);
    for (auto& filter : rumbleLowPass)
        value = filter.process(value);
    value = rumbleSaturator.process(rumbleHighPass.process(value));
    return Dsp::flushDenormal(value * rumbleAmount * (1.0f - duckDepth));
}

void Mixer::process(std::span<const TriggerEvent> events, const PadBuffers& pads, const OutputBuses& outputs,
                    int sampleCount) noexcept
{
    if (snap)
    {
        for (auto& strip : strips)
            strip.current = strip.target;
        snap = false;
    }

    const auto approach = [this](float& current, float target) noexcept
    { current = target + Dsp::flushDenormal(smoothing * (current - target)); };

    std::size_t nextEvent = 0;
    for (int i = 0; i < sampleCount; ++i)
    {
        for (; nextEvent < events.size() && events[nextEvent].offset <= i; ++nextEvent)
            if (events[nextEvent].pad == duckingPad)
                ducker.trigger();
        const auto duckDepth = ducker.next();

        std::array<Dsp::StereoSample, busCount> buses{};
        Dsp::StereoSample delayInput;
        Dsp::StereoSample reverbInput;
        auto rumbleInput = 0.0f;

        for (std::size_t pad = 0; pad < strips.size(); ++pad)
        {
            auto& strip = strips[pad];
            auto& gains = strip.current;
            approach(gains.left, strip.target.left);
            approach(gains.right, strip.target.right);
            approach(gains.delay, strip.target.delay);
            approach(gains.reverb, strip.target.reverb);
            approach(gains.rumble, strip.target.rumble);
            approach(gains.duck, strip.target.duck);
            if (pads[pad].left == nullptr || pads[pad].right == nullptr)
                continue;

            const auto duck = pad == duckingPad ? 1.0f : 1.0f - gains.duck * duckDepth;
            const Dsp::StereoSample signal{pads[pad].left[i] * gains.left * duck,
                                           pads[pad].right[i] * gains.right * duck};

            auto bus = std::clamp(strip.settings.output, 0, auxCount);
            if (outputs[static_cast<std::size_t>(bus)].left == nullptr)
                bus = 0;
            buses[static_cast<std::size_t>(bus)].left += signal.left;
            buses[static_cast<std::size_t>(bus)].right += signal.right;

            delayInput.left += signal.left * gains.delay;
            delayInput.right += signal.right * gains.delay;
            reverbInput.left += signal.left * gains.reverb;
            reverbInput.right += signal.right * gains.reverb;
            rumbleInput += 0.5f * (signal.left + signal.right) * gains.rumble;
        }

        const auto echo = delay.process(delayInput);
        const auto tail = reverb.process(reverbInput);
        const auto rumble = processRumble(rumbleInput, duckDepth);
        buses[0] = master.process({buses[0].left + echo.left + tail.left + rumble,
                                   buses[0].right + echo.right + tail.right + rumble});

        for (std::size_t bus = 0; bus < outputs.size(); ++bus)
        {
            if (outputs[bus].left != nullptr)
                outputs[bus].left[i] = buses[bus].left;
            if (outputs[bus].right != nullptr)
                outputs[bus].right[i] = buses[bus].right;
        }
    }
}

void Mixer::reset() noexcept
{
    ducker.reset();
    delay.reset();
    reverb.reset();
    rumbleReverb.reset();
    for (auto& filter : rumbleLowPass)
        filter.reset();
    rumbleHighPass.reset();
    rumbleSaturator.reset();
    master.reset();
    snap = true;
}
}
