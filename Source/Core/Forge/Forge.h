#pragma once

#include "Core/Dsp/Random.h"
#include "Core/Forge/Catalog.h"
#include "Core/Forge/Synth.h"

namespace ATD::Forge
{
struct Voice
{
    const SoundSpec& spec;
    Dsp::Random random;
    std::uint64_t seed;
    bool rightChannel;

    float between(float low, float high) noexcept { return low + (high - low) * random.nextUnit(); }
    float jitter(float amount) noexcept { return 1.0f + amount * random.nextBipolar(); }
    float step() const noexcept { return static_cast<float>(spec.variation) - 4.5f; }
    float tune(float semitonesPerStep) const noexcept { return std::exp2(step() * semitonesPerStep / 12.0f); }
};

void renderKick(Buffer& buffer, Voice& voice);
void renderSub(Buffer& buffer, Voice& voice);
void renderSnare(Buffer& buffer, Voice& voice);
void renderClap(Buffer& buffer, Voice& voice);
void renderRim(Buffer& buffer, Voice& voice);
void renderMetal(Buffer& buffer, Voice& voice);
void renderTom(Buffer& buffer, Voice& voice);
void renderPercussion(Buffer& buffer, Voice& voice);
void renderFx(Buffer& buffer, Voice& voice);

Audio renderSound(const SoundSpec& spec);
}
