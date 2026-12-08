#include "Core/Engine/VoiceEngine.h"

#include <algorithm>
#include <cmath>

namespace ATD::Engine
{
void VoiceEngine::prepare(float newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    reset();
}

void VoiceEngine::setPad(int pad, const PadSettings& settings) noexcept
{
    if (pad >= 0 && pad < padCount)
        pads[static_cast<std::size_t>(pad)] = settings;
}

void VoiceEngine::process(std::span<const TriggerEvent> events, const PadBuffers& outputs, int sampleCount) noexcept
{
    auto rendered = 0;
    for (const auto& event : events)
    {
        const auto offset = std::clamp(event.offset, rendered, sampleCount);
        render(outputs, rendered, offset);
        rendered = offset;
        trigger(event);
    }
    render(outputs, rendered, sampleCount);
}

void VoiceEngine::releaseAll() noexcept
{
    for (auto& voice : voices)
        if (voice.isActive())
            voice.fadeOut(samplesFor(chokeFadeSeconds));
}

void VoiceEngine::releasePad(int pad) noexcept
{
    for (auto& voice : voices)
        if (voice.isActive() && voice.pad() == pad)
            voice.fadeOut(samplesFor(chokeFadeSeconds));
}

void VoiceEngine::reset() noexcept
{
    for (auto& voice : voices)
        voice.stop();
    order.fill(0);
    triggerCounter = 0;
}

int VoiceEngine::activeVoiceCount() const noexcept
{
    return static_cast<int>(std::count_if(voices.begin(), voices.end(),
                                          [](const Voice& voice) { return voice.isActive() && !voice.isFading(); }));
}

bool VoiceEngine::isPadSounding(int pad) const noexcept
{
    return std::any_of(voices.begin(), voices.end(),
                       [pad](const Voice& voice) { return voice.isActive() && voice.pad() == pad; });
}

void VoiceEngine::trigger(const TriggerEvent& event) noexcept
{
    if (event.pad < 0 || event.pad >= padCount)
        return;

    const auto& settings = pads[static_cast<std::size_t>(event.pad)];
    choke(settings.chokeGroup);
    makeRoom();
    auto& voice = freeSlot();
    voice.start(settings, event.pad, event.velocity, sampleRate, event.locks);
    order[static_cast<std::size_t>(&voice - voices.data())] = ++triggerCounter;
}

void VoiceEngine::render(const PadBuffers& outputs, int first, int last) noexcept
{
    if (first >= last)
        return;
    for (auto& voice : voices)
    {
        if (!voice.isActive())
            continue;
        const auto& output = outputs[static_cast<std::size_t>(voice.pad())];
        for (auto i = first; i < last && voice.isActive(); ++i)
        {
            const auto sample = voice.next();
            if (output.left != nullptr)
                output.left[i] += sample.left;
            if (output.right != nullptr)
                output.right[i] += sample.right;
        }
    }
}

void VoiceEngine::choke(int group) noexcept
{
    if (group <= 0)
        return;
    for (auto& voice : voices)
    {
        if (!voice.isActive() || voice.chokeGroup() != group)
            continue;
        if (voice.hasSounded())
            voice.fadeOut(samplesFor(chokeFadeSeconds));
        else
            voice.stop();
    }
}

void VoiceEngine::makeRoom() noexcept
{
    if (activeVoiceCount() < maximumVoices)
        return;

    Voice* victim = nullptr;
    auto victimReleasing = false;
    std::uint32_t victimOrder = 0;
    for (std::size_t i = 0; i < voices.size(); ++i)
    {
        auto& voice = voices[i];
        if (!voice.isActive() || voice.isFading())
            continue;
        const auto releasing = voice.isReleasing();
        const auto better = victim == nullptr || (releasing && !victimReleasing) ||
                            (releasing && victimReleasing && voice.loudness() < victim->loudness()) ||
                            (!releasing && !victimReleasing && order[i] < victimOrder);
        if (better)
        {
            victim = &voice;
            victimReleasing = releasing;
            victimOrder = order[i];
        }
    }

    if (victim == nullptr)
        return;
    if (victim->hasSounded())
        victim->fadeOut(samplesFor(stealFadeSeconds));
    else
        victim->stop();
}

Voice& VoiceEngine::freeSlot() noexcept
{
    for (auto& voice : voices)
        if (!voice.isActive())
            return voice;

    std::size_t oldest = 0;
    for (std::size_t i = 1; i < voices.size(); ++i)
        if (voices[i].isFading() && (!voices[oldest].isFading() || order[i] < order[oldest]))
            oldest = i;
    return voices[oldest];
}

int VoiceEngine::samplesFor(float seconds) const noexcept
{
    return static_cast<int>(std::lround(seconds * sampleRate));
}
}
