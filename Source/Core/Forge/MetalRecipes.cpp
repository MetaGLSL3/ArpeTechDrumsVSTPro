#include "Core/Forge/Forge.h"

#include <algorithm>

namespace ATD::Forge
{
using Dsp::FilterMode;
using Dsp::ShaperType;

namespace
{
enum class MetalShape
{
    decaying,
    reversed,
    gated,
    impact,
    shuffle
};

struct MetalStyle
{
    float tune;
    float cluster;
    float noise;
    float modulation;
    float highPass;
    float lowPass;
    float decay;
    float bell;
    float drive;
    float crushBits;
    MetalShape shape;
};

using MetalStyles = std::array<MetalStyle, familyCount>;
using enum MetalShape;

constexpr MetalStyles closedStyles{{
    {1.00f, 0.7f, 0.6f, 0.0f, 7000.0f, 18000.0f, 0.22f, 0.0f, 1.2f, 0.0f, decaying},
    {1.00f, 1.0f, 0.1f, 0.0f, 7500.0f, 15000.0f, 0.22f, 0.0f, 1.0f, 0.0f, decaying},
    {1.30f, 0.6f, 0.7f, 0.0f, 8500.0f, 19000.0f, 0.12f, 0.0f, 1.0f, 0.0f, decaying},
    {1.60f, 0.6f, 0.9f, 0.2f, 9500.0f, 21000.0f, 0.20f, 0.0f, 1.8f, 0.0f, decaying},
    {0.80f, 0.8f, 0.5f, 0.0f, 4500.0f, 9000.0f, 0.22f, 0.0f, 1.0f, 0.0f, decaying},
    {1.20f, 0.9f, 0.1f, 0.8f, 6000.0f, 18000.0f, 0.28f, 0.0f, 1.0f, 0.0f, decaying},
    {1.00f, 0.0f, 1.0f, 0.0f, 8000.0f, 20000.0f, 0.22f, 0.0f, 1.0f, 0.0f, decaying},
    {1.90f, 0.4f, 0.8f, 0.5f, 9000.0f, 20000.0f, 0.14f, 0.0f, 2.0f, 0.0f, decaying},
    {1.10f, 0.5f, 0.8f, 0.0f, 7000.0f, 17000.0f, 0.20f, 0.0f, 1.0f, 0.0f, shuffle},
    {0.90f, 0.7f, 0.6f, 0.0f, 5500.0f, 12000.0f, 0.22f, 0.0f, 1.5f, 6.0f, decaying},
}};

constexpr MetalStyles openStyles{{
    {1.00f, 0.7f, 0.7f, 0.0f, 6500.0f, 18000.0f, 0.35f, 0.0f, 1.2f, 0.0f, decaying},
    {1.00f, 1.0f, 0.1f, 0.0f, 7000.0f, 15000.0f, 0.38f, 0.0f, 1.0f, 0.0f, decaying},
    {1.40f, 0.5f, 1.0f, 0.3f, 8000.0f, 20000.0f, 0.45f, 0.0f, 1.3f, 0.0f, decaying},
    {0.75f, 0.8f, 0.5f, 0.0f, 4000.0f, 8500.0f, 0.35f, 0.0f, 1.0f, 0.0f, decaying},
    {1.70f, 0.6f, 0.9f, 0.0f, 9000.0f, 21000.0f, 0.35f, 0.0f, 1.4f, 0.0f, decaying},
    {1.15f, 0.9f, 0.1f, 1.0f, 5500.0f, 17000.0f, 0.40f, 0.0f, 1.0f, 0.0f, decaying},
    {1.00f, 0.3f, 1.2f, 0.0f, 5000.0f, 14000.0f, 0.70f, 0.0f, 1.0f, 0.0f, decaying},
    {1.20f, 0.6f, 0.8f, 0.0f, 7500.0f, 18000.0f, 0.30f, 0.0f, 1.5f, 0.0f, decaying},
    {0.65f, 0.8f, 0.6f, 1.2f, 3500.0f, 13000.0f, 0.38f, 0.0f, 4.0f, 0.0f, decaying},
    {0.95f, 0.7f, 0.7f, 0.0f, 5000.0f, 11000.0f, 0.35f, 0.0f, 1.5f, 6.0f, decaying},
}};

constexpr MetalStyles rideStyles{{
    {1.50f, 0.6f, 0.5f, 0.3f, 4500.0f, 17000.0f, 0.38f, 0.25f, 1.0f, 0.0f, decaying},
    {1.30f, 0.4f, 0.2f, 0.3f, 3000.0f, 15000.0f, 0.38f, 0.90f, 1.0f, 0.0f, decaying},
    {1.00f, 0.7f, 0.4f, 0.2f, 2500.0f, 8000.0f, 0.38f, 0.30f, 1.0f, 0.0f, decaying},
    {2.00f, 0.5f, 0.7f, 0.4f, 7000.0f, 20000.0f, 0.35f, 0.20f, 1.2f, 0.0f, decaying},
    {1.40f, 0.3f, 1.0f, 0.2f, 4000.0f, 14000.0f, 0.70f, 0.10f, 1.0f, 0.0f, decaying},
    {0.90f, 0.7f, 0.4f, 1.2f, 3000.0f, 14000.0f, 0.38f, 0.20f, 3.5f, 0.0f, decaying},
    {1.70f, 0.2f, 0.1f, 0.4f, 3500.0f, 16000.0f, 0.22f, 1.00f, 1.0f, 0.0f, decaying},
    {1.80f, 0.5f, 0.8f, 0.2f, 6000.0f, 19000.0f, 0.45f, 0.25f, 1.0f, 0.0f, decaying},
    {1.20f, 0.1f, 0.2f, 1.2f, 3500.0f, 17000.0f, 0.38f, 0.40f, 1.0f, 0.0f, decaying},
    {1.30f, 0.6f, 0.5f, 0.3f, 4000.0f, 11000.0f, 0.35f, 0.25f, 1.4f, 7.0f, decaying},
}};

constexpr MetalStyles crashStyles{{
    {1.40f, 0.6f, 0.9f, 0.3f, 3500.0f, 17000.0f, 0.28f, 0.0f, 1.0f, 0.0f, decaying},
    {1.90f, 0.5f, 1.0f, 0.4f, 6000.0f, 20000.0f, 0.28f, 0.0f, 1.0f, 0.0f, decaying},
    {0.90f, 0.7f, 0.7f, 0.2f, 2000.0f, 8000.0f, 0.28f, 0.0f, 1.0f, 0.0f, decaying},
    {1.50f, 0.5f, 0.9f, 0.3f, 4000.0f, 18000.0f, 0.28f, 0.0f, 1.0f, 0.0f, reversed},
    {1.00f, 0.0f, 1.2f, 0.0f, 1500.0f, 15000.0f, 0.35f, 0.0f, 1.0f, 0.0f, decaying},
    {1.40f, 0.6f, 0.9f, 0.3f, 3500.0f, 16000.0f, 0.60f, 0.0f, 1.5f, 0.0f, gated},
    {1.20f, 0.6f, 0.8f, 0.3f, 2500.0f, 16000.0f, 0.28f, 0.0f, 1.2f, 0.0f, impact},
    {1.70f, 0.5f, 1.1f, 0.2f, 5000.0f, 19000.0f, 0.35f, 0.0f, 1.0f, 0.0f, decaying},
    {0.80f, 0.8f, 0.6f, 1.4f, 2200.0f, 14000.0f, 0.28f, 0.0f, 4.0f, 0.0f, decaying},
    {1.50f, 0.6f, 0.9f, 0.3f, 4500.0f, 18000.0f, 0.20f, 0.0f, 1.0f, 0.0f, decaying},
}};

const MetalStyles& stylesFor(Category category) noexcept
{
    switch (category)
    {
        case Category::openHat: return openStyles;
        case Category::ride: return rideStyles;
        case Category::crash: return crashStyles;
        default: return closedStyles;
    }
}
}

void renderMetal(Buffer& buffer, Voice& voice)
{
    const auto& style = stylesFor(voice.spec.category)[static_cast<std::size_t>(voice.spec.family)];
    const auto seconds = voice.spec.seconds;
    const auto spread = voice.rightChannel ? 1.006f : 1.0f;
    const auto tune = style.tune * voice.tune(0.7f) * voice.jitter(0.03f) * spread;
    const auto decay = seconds * style.decay * voice.jitter(0.1f);
    const auto envelope = [=](float time) { return fall(time, decay); };

    addCluster(buffer, tune * 2.0f, [=](float time) { return style.cluster * 1.5f * envelope(time); });
    addFm(buffer, [=](float) { return 3100.0f * tune; }, 1.4142f,
          [=](float) { return 6.0f; }, [=](float time) { return style.modulation * 0.5f * envelope(time); });
    addNoise(buffer, voice.seed, FilterMode::highPass, [=](float) { return style.highPass; }, 0.7f,
             [=](float time) { return style.noise * envelope(time); });

    const auto highPass = style.highPass * voice.jitter(0.1f);
    filterFixed(buffer, FilterMode::highPass, highPass);
    filterFixed(buffer, FilterMode::lowPass, style.lowPass * voice.jitter(0.08f));
    applyDrive(buffer, ShaperType::soft, style.drive);

    if (style.bell > 0.0f)
        for (const auto partial : {1.0f, 1.47f, 2.09f})
            addSine(buffer, [=](float) { return 780.0f * tune * partial; },
                    [=](float time) { return style.bell * 0.35f / partial * fall(time, decay * 0.8f); });
    if (style.crushBits > 0.0f)
        applyCrush(buffer, style.crushBits, 2 + voice.spec.variation % 3);

    if (style.shape == reversed)
        std::reverse(buffer.begin(), buffer.end());
    if (style.shape == gated)
        for (std::size_t i = 0; i < buffer.size(); ++i)
            buffer[i] *= timeOf(i) < seconds * 0.55f ? 1.0f : fall(timeOf(i) - seconds * 0.55f, 0.012f);
    if (style.shape == impact)
        addSine(buffer, [](float time) { return 45.0f + 90.0f * fall(time, 0.05f); },
                [=](float time) { return 1.2f * fall(time, seconds * 0.12f); });
    if (style.shape == shuffle)
        applyEcho(buffer, seconds * 0.4f, 0.55f);
}
}
