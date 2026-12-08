#include "Core/Forge/Forge.h"

#include <algorithm>

namespace ATD::Forge
{
using Dsp::FilterMode;
using Dsp::ShaperType;

namespace
{
struct KickStyle
{
    float startFrequency;
    float pitchTau;
    float decay;
    float drive;
    ShaperType shaper;
    float click;
    float noise;
    float noiseFrequency;
};

constexpr std::array<KickStyle, familyCount> kickStyles{{
    {260.0f, 0.028f, 0.30f, 1.8f, ShaperType::soft, 0.35f, 0.00f, 1000.0f},
    {340.0f, 0.040f, 0.55f, 5.0f, ShaperType::soft, 0.30f, 0.15f, 1800.0f},
    {300.0f, 0.022f, 0.35f, 2.4f, ShaperType::hard, 0.25f, 0.45f, 700.0f},
    {420.0f, 0.018f, 0.45f, 8.0f, ShaperType::hard, 0.40f, 0.20f, 2500.0f},
    {130.0f, 0.045f, 0.40f, 0.8f, ShaperType::soft, 0.05f, 0.06f, 300.0f},
    {200.0f, 0.012f, 0.22f, 1.0f, ShaperType::soft, 0.20f, 0.00f, 1000.0f},
    {280.0f, 0.030f, 0.28f, 1.6f, ShaperType::soft, 0.50f, 0.05f, 4000.0f},
    {390.0f, 0.007f, 0.30f, 1.4f, ShaperType::soft, 0.45f, 0.00f, 1000.0f},
    {360.0f, 0.032f, 0.50f, 3.5f, ShaperType::soft, 0.45f, 0.10f, 3000.0f},
    {230.0f, 0.034f, 0.26f, 1.2f, ShaperType::soft, 0.25f, 0.08f, 1500.0f},
}};

enum class SubLayer
{
    none,
    harmonic,
    saw,
    square,
    reese,
    frequencyModulation
};

struct SubStyle
{
    SubLayer layer;
    float level;
    float cutoff;
    float cutoffEnvelope;
    float resonance;
    float decay;
    float attack;
    float noise;
};

constexpr std::array<SubStyle, familyCount> subStyles{{
    {SubLayer::none, 0.00f, 200.0f, 0.0f, 0.7f, 0.60f, 0.001f, 0.0f},
    {SubLayer::harmonic, 0.30f, 600.0f, 0.0f, 0.7f, 0.55f, 0.001f, 0.0f},
    {SubLayer::saw, 0.45f, 220.0f, 900.0f, 1.4f, 0.55f, 0.0005f, 0.0f},
    {SubLayer::saw, 0.50f, 300.0f, 1500.0f, 2.0f, 0.60f, 0.0005f, 0.0f},
    {SubLayer::harmonic, 0.20f, 400.0f, 0.0f, 0.7f, 0.50f, 0.001f, 0.5f},
    {SubLayer::square, 0.55f, 250.0f, 2400.0f, 8.0f, 0.45f, 0.001f, 0.0f},
    {SubLayer::reese, 0.45f, 700.0f, 0.0f, 1.0f, 0.70f, 0.001f, 0.0f},
    {SubLayer::frequencyModulation, 0.40f, 900.0f, 0.0f, 0.7f, 0.40f, 0.001f, 0.0f},
    {SubLayer::reese, 0.25f, 300.0f, 200.0f, 0.9f, 2.50f, 0.001f, 0.12f},
    {SubLayer::saw, 0.60f, 400.0f, 3000.0f, 2.5f, 0.18f, 0.0005f, 0.0f},
}};

Buffer subLayer(const SubStyle& style, Voice& voice, std::size_t size, float frequency)
{
    Buffer layer(size, 0.0f);
    const auto full = [](float) { return 1.0f; };
    const auto pitch = [frequency](float) { return frequency; };
    switch (style.layer)
    {
        case SubLayer::harmonic:
            addSine(layer, [frequency](float) { return 2.0f * frequency; }, full);
            addSine(layer, [frequency](float) { return 3.0f * frequency; }, [](float) { return 0.4f; });
            break;
        case SubLayer::saw:
            addOscillator<Dsp::SawOscillator>(layer, pitch, full);
            break;
        case SubLayer::square:
            addOscillator<Dsp::SquareOscillator>(layer, pitch, full);
            break;
        case SubLayer::reese:
        {
            const auto detune = voice.between(0.006f, 0.016f);
            addOscillator<Dsp::SawOscillator>(layer, [=](float) { return frequency * (1.0f + detune); }, full);
            addOscillator<Dsp::SawOscillator>(layer, [=](float) { return frequency * (1.0f - detune); }, full);
            break;
        }
        case SubLayer::frequencyModulation:
        {
            const auto depth = voice.between(1.0f, 4.0f);
            addFm(layer, pitch, 2.0f, [depth](float time) { return depth * fall(time, 0.12f); }, full);
            break;
        }
        case SubLayer::none:
            break;
    }
    return layer;
}
}

void renderKick(Buffer& buffer, Voice& voice)
{
    const auto& style = kickStyles[static_cast<std::size_t>(voice.spec.family)];
    const auto seconds = voice.spec.seconds;
    const auto end = noteToFrequency(voice.spec.rootNote);
    const auto start = style.startFrequency * voice.tune(0.4f) * voice.jitter(0.05f);
    const auto tau = std::min(style.pitchTau * voice.jitter(0.25f), seconds / 14.0f);
    const auto decay = seconds * style.decay * voice.jitter(0.15f);

    addSine(buffer, [=](float time) { return end + (start - end) * fall(time, tau); },
            [=](float time) { return fall(time, decay); });
    applyDrive(buffer, style.shaper, style.drive * voice.jitter(0.2f));

    const auto clickLevel = style.click * voice.between(0.6f, 1.3f);
    addNoise(buffer, voice.seed, FilterMode::highPass, [](float) { return 2500.0f; }, 0.7f,
             [=](float time) { return time < 0.02f ? clickLevel * fall(time, 0.0018f) : 0.0f; });
    const auto noiseFrequency = style.noiseFrequency * voice.jitter(0.3f);
    addNoise(buffer, voice.seed + 1, FilterMode::bandPass, [=](float) { return noiseFrequency; }, 1.2f,
             [=](float time) { return style.noise * fall(time, seconds * 0.07f); });
}

void renderSub(Buffer& buffer, Voice& voice)
{
    const auto& style = subStyles[static_cast<std::size_t>(voice.spec.family)];
    const auto seconds = voice.spec.seconds;
    const auto frequency = noteToFrequency(voice.spec.rootNote);
    const auto decay = seconds * style.decay * voice.jitter(0.2f);
    const auto attack = style.attack * voice.between(1.0f, 3.0f);
    const auto envelope = [=](float time) { return std::min(1.0f, (time + 0.0001f) / attack) * fall(time, decay); };

    addSine(buffer, [=](float) { return frequency; }, envelope);

    auto layer = subLayer(style, voice, buffer.size(), frequency);
    const auto cutoff = style.cutoff * voice.tune(1.2f);
    const auto sweepDepth = style.cutoffEnvelope * voice.jitter(0.3f);
    filterBuffer(layer, FilterMode::lowPass,
                 [=](float time) { return cutoff + sweepDepth * fall(time, seconds * 0.15f); }, style.resonance);
    filterFixed(layer, FilterMode::highPass, frequency * 1.7f);
    filterFixed(layer, FilterMode::highPass, frequency * 1.7f);
    const auto level = style.level * voice.between(0.7f, 1.2f);
    for (std::size_t i = 0; i < buffer.size(); ++i)
        buffer[i] += level * layer[i] * envelope(timeOf(i));

    const auto harmonic = 0.02f * static_cast<float>(voice.spec.variation);
    addSine(buffer, [=](float) { return 2.0f * frequency; },
            [=](float time) { return harmonic * envelope(time); });
    addNoise(buffer, voice.seed, FilterMode::lowPass, [](float) { return 160.0f; }, 0.7f,
             [=](float time) { return style.noise * envelope(time); });
}
}
