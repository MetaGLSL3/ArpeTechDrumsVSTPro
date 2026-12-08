#include "Core/Forge/Forge.h"

#include <algorithm>

namespace ATD::Forge
{
using Dsp::FilterMode;
using Dsp::ShaperType;

namespace
{
struct SnareStyle
{
    float low;
    float high;
    float tone;
    float noise;
    float noiseFrequency;
    float noiseDecay;
    float drive;
    float reverb;
    float crushBits;
    int hits;
};

constexpr std::array<SnareStyle, familyCount> snareStyles{{
    {185.0f, 330.0f, 0.8f, 0.8f, 4500.0f, 0.22f, 1.2f, 0.00f, 0.0f, 1},
    {220.0f, 390.0f, 0.7f, 0.7f, 6000.0f, 0.12f, 1.0f, 0.00f, 0.0f, 1},
    {200.0f, 360.0f, 0.5f, 1.0f, 5500.0f, 0.25f, 1.0f, 0.25f, 0.0f, 1},
    {170.0f, 300.0f, 0.7f, 0.9f, 3500.0f, 0.18f, 1.6f, 0.60f, 0.0f, 1},
    {155.0f, 445.0f, 0.6f, 0.9f, 2200.0f, 0.20f, 4.0f, 0.10f, 0.0f, 1},
    {180.0f, 310.0f, 0.8f, 0.7f, 3000.0f, 0.18f, 1.5f, 0.00f, 6.0f, 1},
    {250.0f, 440.0f, 0.6f, 0.8f, 7000.0f, 0.15f, 1.4f, 0.00f, 0.0f, 1},
    {160.0f, 285.0f, 0.15f, 1.2f, 5000.0f, 0.28f, 1.0f, 0.05f, 0.0f, 1},
    {195.0f, 350.0f, 0.9f, 1.0f, 4000.0f, 0.25f, 2.0f, 0.20f, 0.0f, 2},
    {210.0f, 370.0f, 0.7f, 0.8f, 5000.0f, 0.05f, 1.2f, 0.08f, 0.0f, 6},
}};

struct ClapStyle
{
    int bursts;
    float spacing;
    float frequency;
    float resonance;
    float tail;
    float reverb;
    float drive;
    float snap;
};

constexpr std::array<ClapStyle, familyCount> clapStyles{{
    {4, 0.010f, 1200.0f, 1.4f, 0.20f, 0.05f, 1.0f, 0.0f},
    {3, 0.008f, 1500.0f, 1.6f, 0.12f, 0.00f, 1.0f, 0.0f},
    {5, 0.012f, 1300.0f, 0.8f, 0.22f, 0.20f, 1.0f, 0.0f},
    {4, 0.011f, 1100.0f, 1.2f, 0.20f, 0.80f, 1.0f, 0.0f},
    {4, 0.010f, 1000.0f, 1.5f, 0.22f, 0.10f, 5.0f, 0.0f},
    {3, 0.008f, 2400.0f, 2.5f, 0.10f, 0.00f, 1.2f, 0.8f},
    {3, 0.009f, 1700.0f, 2.0f, 0.10f, 0.00f, 1.0f, 0.2f},
    {5, 0.011f, 1600.0f, 1.0f, 0.25f, 0.40f, 1.3f, 0.0f},
    {3, 0.014f, 900.0f, 2.2f, 0.18f, 0.35f, 1.0f, 0.0f},
    {5, 0.013f, 1250.0f, 1.1f, 0.25f, 0.20f, 2.0f, 0.4f},
}};

struct RimStyle
{
    float low;
    float high;
    float decay;
    float click;
    float noise;
    float modulation;
    float echo;
};

constexpr std::array<RimStyle, familyCount> rimStyles{{
    {480.0f, 1750.0f, 0.12f, 0.5f, 0.2f, 0.0f, 0.0f},
    {820.0f, 1230.0f, 0.18f, 0.2f, 0.1f, 0.0f, 0.0f},
    {1900.0f, 3170.0f, 0.22f, 0.3f, 0.1f, 1.5f, 0.0f},
    {2600.0f, 5200.0f, 0.08f, 1.0f, 0.3f, 0.0f, 0.0f},
    {520.0f, 1480.0f, 0.12f, 0.4f, 0.2f, 0.0f, 0.5f},
    {700.0f, 2100.0f, 0.15f, 0.5f, 0.3f, 0.6f, 0.0f},
    {1300.0f, 4100.0f, 0.14f, 0.4f, 0.1f, 2.5f, 0.0f},
    {900.0f, 2000.0f, 0.18f, 0.2f, 0.0f, 4.0f, 0.0f},
    {600.0f, 1600.0f, 0.12f, 0.3f, 1.2f, 0.0f, 0.0f},
    {560.0f, 1900.0f, 0.06f, 0.5f, 0.2f, 0.0f, 0.6f},
}};
}

void renderSnare(Buffer& buffer, Voice& voice)
{
    const auto& style = snareStyles[static_cast<std::size_t>(voice.spec.family)];
    const auto seconds = voice.spec.seconds;
    const auto tune = voice.tune(0.5f) * voice.jitter(0.03f);
    const auto noiseFrequency = style.noiseFrequency * voice.jitter(0.2f);
    const auto spacing = seconds / static_cast<float>(style.hits + 1);

    for (int hit = 0; hit < style.hits; ++hit)
    {
        Buffer single(buffer.size(), 0.0f);
        const auto low = style.low * tune;
        const auto high = style.high * tune;
        addSine(single, [=](float time) { return low * (1.0f + 0.6f * fall(time, 0.008f)); },
                [=](float time) { return style.tone * fall(time, seconds * 0.14f); });
        addSine(single, [=](float) { return high; },
                [=](float time) { return 0.5f * style.tone * fall(time, seconds * 0.09f); });
        addNoise(single, voice.seed + static_cast<std::uint64_t>(hit), FilterMode::bandPass,
                 [=](float) { return noiseFrequency; }, 0.6f,
                 [=](float time) { return style.noise * 1.6f * fall(time, seconds * style.noiseDecay); });

        const auto offset = static_cast<std::size_t>(static_cast<float>(hit) * spacing * rate);
        const auto level = style.hits > 2 ? 0.5f + 0.5f * static_cast<float>(hit + 1) / static_cast<float>(style.hits)
                                          : 1.0f;
        for (auto i = offset; i < buffer.size(); ++i)
            buffer[i] += level * single[i - offset];
    }

    applyDrive(buffer, ShaperType::soft, style.drive);
    if (style.reverb > 0.0f)
        applyReverb(buffer, 0.25f, style.reverb, voice.rightChannel);
    if (style.crushBits > 0.0f)
        applyCrush(buffer, style.crushBits, 2 + voice.spec.variation % 3);
}

void renderClap(Buffer& buffer, Voice& voice)
{
    const auto& style = clapStyles[static_cast<std::size_t>(voice.spec.family)];
    const auto seconds = voice.spec.seconds;
    const auto frequency = style.frequency * voice.tune(0.6f) * voice.jitter(0.05f);
    const auto spacing = std::min(style.spacing * voice.jitter(0.12f), seconds / 10.0f);
    const auto bursts = style.bursts;

    addNoise(buffer, voice.seed, FilterMode::bandPass, [=](float) { return frequency; }, style.resonance,
             [=](float time)
             {
                 const auto lastStart = spacing * static_cast<float>(bursts - 1);
                 if (time < lastStart)
                     return 1.5f * fall(std::fmod(time, spacing), spacing * 0.35f);
                 return 1.5f * fall(time - lastStart, seconds * style.tail);
             });
    addNoise(buffer, voice.seed + 1, FilterMode::highPass, [](float) { return 5000.0f; }, 0.7f,
             [=](float time) { return style.snap * fall(time, 0.006f); });
    applyDrive(buffer, ShaperType::soft, style.drive);
    if (style.reverb > 0.0f)
        applyReverb(buffer, 0.3f, style.reverb, voice.rightChannel);
}

void renderRim(Buffer& buffer, Voice& voice)
{
    const auto& style = rimStyles[static_cast<std::size_t>(voice.spec.family)];
    const auto seconds = voice.spec.seconds;
    const auto tune = voice.tune(0.8f) * voice.jitter(0.04f);
    const auto low = style.low * tune;
    const auto high = style.high * tune * voice.jitter(0.04f);
    const auto decay = seconds * style.decay;

    addFm(buffer, [=](float) { return low; }, 1.53f,
          [=](float time) { return style.modulation * fall(time, decay); },
          [=](float time) { return fall(time, decay); });
    addSine(buffer, [=](float) { return high; }, [=](float time) { return 0.7f * fall(time, decay * 0.6f); });
    addNoise(buffer, voice.seed, FilterMode::highPass, [](float) { return 3500.0f; }, 0.7f,
             [=](float time) { return style.click * fall(time, 0.0012f); });
    addNoise(buffer, voice.seed + 1, FilterMode::bandPass, [=](float) { return high; }, 1.0f,
             [=](float time) { return style.noise * fall(time, decay); });
    if (style.echo > 0.0f)
        applyEcho(buffer, seconds * 0.28f, style.echo);
}
}
