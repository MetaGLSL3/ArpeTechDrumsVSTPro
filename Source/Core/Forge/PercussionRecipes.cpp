#include "Core/Forge/Forge.h"

#include <algorithm>

namespace ATD::Forge
{
using Dsp::FilterMode;
using Dsp::ShaperType;

namespace
{
struct TomStyle
{
    float ratio;
    float drop;
    float decay;
    float noise;
    float drive;
    float modulation;
};

constexpr std::array<TomStyle, familyCount> tomStyles{{
    {1.6f, 0.8f, 0.30f, 0.15f, 1.2f, 0.0f},
    {1.4f, 0.3f, 0.40f, 0.02f, 1.0f, 0.0f},
    {1.0f, 0.5f, 0.35f, 0.08f, 1.0f, 0.0f},
    {1.8f, 0.5f, 0.30f, 0.08f, 1.0f, 0.0f},
    {2.7f, 0.5f, 0.28f, 0.08f, 1.0f, 0.0f},
    {1.5f, 0.2f, 0.25f, 0.35f, 1.4f, 0.8f},
    {1.5f, 0.7f, 0.30f, 0.10f, 5.0f, 0.0f},
    {2.0f, 0.4f, 0.30f, 0.00f, 1.0f, 3.0f},
    {1.3f, 0.1f, 0.45f, 0.05f, 1.3f, 1.2f},
    {2.2f, 2.5f, 0.25f, 0.05f, 1.8f, 0.0f},
}};

void addMode(Buffer& buffer, float frequency, float decay, float level, float drop = 0.0f)
{
    addSine(buffer, [=](float time) { return frequency * (1.0f + drop * fall(time, 0.012f)); },
            [=](float time) { return level * fall(time, decay); });
}

void addBand(Buffer& buffer, std::uint64_t seed, float frequency, float q, float decay, float level)
{
    addNoise(buffer, seed, FilterMode::bandPass, [=](float) { return frequency; }, q,
             [=](float time) { return level * fall(time, decay); });
}

void renderShaker(Buffer& buffer, Voice& voice, float tune)
{
    const auto seconds = voice.spec.seconds;
    const auto second = seconds * voice.between(0.35f, 0.55f);
    addNoise(buffer, voice.seed, FilterMode::bandPass, [=](float) { return 7000.0f * tune; }, 1.3f,
             [=](float time)
             {
                 const auto first = fall(time, seconds * 0.14f);
                 return time < second ? first : first + 0.6f * fall(time - second, seconds * 0.1f);
             });
}
}

void renderTom(Buffer& buffer, Voice& voice)
{
    const auto& style = tomStyles[static_cast<std::size_t>(voice.spec.family)];
    const auto seconds = voice.spec.seconds;
    const auto frequency = noteToFrequency(voice.spec.rootNote) * style.ratio;
    const auto drop = style.drop * voice.jitter(0.25f);
    const auto decay = seconds * style.decay * voice.jitter(0.15f);

    addFm(buffer, [=](float time) { return frequency * (1.0f + drop * fall(time, 0.03f)); }, 1.41f,
          [=](float time) { return style.modulation * fall(time, decay * 0.5f); },
          [=](float time) { return fall(time, decay); });
    addMode(buffer, frequency * 1.59f, decay * 0.4f, 0.18f * voice.between(0.5f, 1.5f));
    addBand(buffer, voice.seed, frequency * 8.0f, 0.8f, seconds * 0.05f, style.noise);
    applyDrive(buffer, ShaperType::soft, style.drive);
}

void renderPercussion(Buffer& buffer, Voice& voice)
{
    const auto seconds = voice.spec.seconds;
    const auto tune = voice.tune(1.0f) * voice.jitter(0.04f);
    const auto decay = seconds * 0.2f * voice.jitter(0.2f);

    switch (voice.spec.family)
    {
        case 0:
            addMode(buffer, 220.0f * tune, decay, 1.0f, 0.2f);
            addMode(buffer, 352.0f * tune, decay * 0.5f, 0.4f);
            addBand(buffer, voice.seed, 2500.0f, 1.0f, 0.004f, 0.6f);
            break;
        case 1:
            addMode(buffer, 390.0f * tune, decay * 0.8f, 1.0f, 0.15f);
            addMode(buffer, 640.0f * tune, decay * 0.4f, 0.45f);
            addBand(buffer, voice.seed, 3500.0f, 1.0f, 0.003f, 0.6f);
            break;
        case 2:
            renderShaker(buffer, voice, tune);
            break;
        case 3:
            renderShaker(buffer, voice, tune * 1.2f);
            addMode(buffer, 6100.0f * tune, decay, 0.25f);
            addMode(buffer, 8350.0f * tune, decay * 0.8f, 0.2f);
            break;
        case 4:
            addOscillator<Dsp::SquareOscillator>(buffer, [=](float) { return 540.0f * tune; },
                                                 [=](float time) { return fall(time, decay); });
            addOscillator<Dsp::SquareOscillator>(buffer, [=](float) { return 800.0f * tune; },
                                                 [=](float time) { return fall(time, decay); });
            filterFixed(buffer, FilterMode::bandPass, 850.0f * tune, 1.5f);
            break;
        case 5:
            addMode(buffer, 2450.0f * tune, decay, 1.0f);
            addBand(buffer, voice.seed, 2450.0f * tune, 8.0f, 0.004f, 0.4f);
            break;
        case 6:
            addMode(buffer, 1200.0f * tune, decay, 1.0f, voice.between(0.0f, 0.6f));
            break;
        case 7:
            addSine(buffer, [=](float time) { return 200.0f * tune + 5000.0f * tune * fall(time, seconds * 0.07f); },
                    [=](float time) { return fall(time, decay); });
            break;
        case 8:
            addFm(buffer, [=](float) { return 430.0f * tune; }, voice.between(1.3f, 2.8f),
                  [=](float time) { return 6.0f * fall(time, decay); }, [=](float time) { return fall(time, decay); });
            break;
        default:
            for (int mode = 0; mode < 4; ++mode)
                addMode(buffer, voice.between(180.0f, 1900.0f) * tune, decay * voice.between(0.3f, 1.0f),
                        voice.between(0.2f, 1.0f), 0.05f);
            addBand(buffer, voice.seed, 1800.0f * tune, 1.0f, decay * 0.2f, 0.5f);
            break;
    }
}
}
