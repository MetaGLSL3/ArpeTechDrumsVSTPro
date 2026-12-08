#pragma once

#include "Core/Engine/Voice.h"

#include <cstdint>
#include <span>

namespace ATD::Engine
{
struct TriggerEvent
{
    int offset{};
    int pad{};
    float velocity{1.0f};
    StepLocks locks{};
};

struct StereoBuffer
{
    float* left{};
    float* right{};
};

using PadBuffers = std::array<StereoBuffer, padCount>;

class VoiceEngine
{
public:
    static constexpr int maximumVoices = 64;
    static constexpr float stealFadeSeconds = 0.002f;
    static constexpr float chokeFadeSeconds = 0.005f;

    void prepare(float newSampleRate) noexcept;
    void setPad(int pad, const PadSettings& settings) noexcept;
    void process(std::span<const TriggerEvent> events, const PadBuffers& outputs, int sampleCount) noexcept;
    void releaseAll() noexcept;
    void releasePad(int pad) noexcept;
    void reset() noexcept;
    int activeVoiceCount() const noexcept;
    bool isPadSounding(int pad) const noexcept;

private:
    static constexpr int slotCount = 2 * maximumVoices;

    void trigger(const TriggerEvent& event) noexcept;
    void render(const PadBuffers& outputs, int first, int last) noexcept;
    void choke(int group) noexcept;
    void makeRoom() noexcept;
    Voice& freeSlot() noexcept;
    int samplesFor(float seconds) const noexcept;

    std::array<Voice, slotCount> voices{};
    std::array<std::uint32_t, slotCount> order{};
    std::array<PadSettings, padCount> pads{};
    std::uint32_t triggerCounter{};
    float sampleRate{48000.0f};
};
}
