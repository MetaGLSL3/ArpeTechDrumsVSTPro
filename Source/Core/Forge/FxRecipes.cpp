#include "Core/Forge/Forge.h"

#include <algorithm>

namespace ATD::Forge
{
using Dsp::FilterMode;
using Dsp::ShaperType;

namespace
{
void renderLift(Buffer& buffer, Voice& voice, bool upwards)
{
    const auto seconds = voice.spec.seconds;
    const auto low = 200.0f * voice.tune(1.5f);
    const auto high = 9000.0f * voice.jitter(0.2f);
    const auto progress = [=](float time)
    {
        const auto position = std::min(1.0f, time / seconds);
        return upwards ? position : 1.0f - position;
    };
    const auto level = [=](float time) { return 0.05f + 0.95f * progress(time) * progress(time); };

    addNoise(buffer, voice.seed, FilterMode::bandPass,
             [=](float time) { return sweep(low, high, progress(time)); }, voice.between(1.0f, 4.0f), level);
    const auto base = 110.0f * voice.tune(1.0f);
    addOscillator<Dsp::SawOscillator>(
        buffer, [=](float time) { return sweep(base, base * 8.0f, progress(time)); },
        [=](float time) { return 0.25f * level(time); });
    applyReverb(buffer, 0.5f, 0.25f, voice.rightChannel);
}

void renderImpact(Buffer& buffer, Voice& voice)
{
    const auto seconds = voice.spec.seconds;
    const auto end = 38.0f * voice.tune(0.6f);
    addSine(buffer, [=](float time) { return end + 160.0f * fall(time, 0.06f); },
            [=](float time) { return fall(time, seconds * 0.2f); });
    addNoise(buffer, voice.seed, FilterMode::lowPass,
             [=](float time) { return 200.0f + 6000.0f * fall(time, seconds * 0.08f); }, 0.8f,
             [=](float time) { return 0.8f * fall(time, seconds * 0.15f); });
    applyDrive(buffer, ShaperType::soft, voice.between(1.0f, 3.0f));
    applyReverb(buffer, voice.between(0.6f, 0.9f), 0.35f, voice.rightChannel);
}

void renderSweep(Buffer& buffer, Voice& voice)
{
    const auto seconds = voice.spec.seconds;
    const auto top = 7000.0f * voice.tune(1.2f);
    const auto turn = voice.between(0.35f, 0.65f);
    const auto arc = [=](float time)
    {
        const auto position = std::min(1.0f, time / seconds);
        return position < turn ? position / turn : (1.0f - position) / (1.0f - turn);
    };
    addNoise(buffer, voice.seed, FilterMode::lowPass, [=](float time) { return sweep(150.0f, top, arc(time)); },
             voice.between(2.0f, 7.0f), [=](float time) { return 0.1f + 0.9f * arc(time); });
}

void renderReverseCrash(Buffer& buffer, Voice& voice)
{
    const auto seconds = voice.spec.seconds;
    const auto tune = 2.5f * voice.tune(0.8f) * (voice.rightChannel ? 1.007f : 1.0f);
    addCluster(buffer, tune, [=](float time) { return fall(time, seconds * 0.25f); });
    addNoise(buffer, voice.seed, FilterMode::highPass, [](float) { return 3000.0f; }, 0.7f,
             [=](float time) { return fall(time, seconds * 0.25f); });
    filterFixed(buffer, FilterMode::highPass, 2500.0f);
    applyReverb(buffer, 0.6f, 0.4f, voice.rightChannel);
    std::reverse(buffer.begin(), buffer.end());
}

void renderZap(Buffer& buffer, Voice& voice)
{
    const auto seconds = voice.spec.seconds;
    const auto tune = voice.tune(1.5f);
    const auto speed = seconds * voice.between(0.05f, 0.12f);
    const auto pitch = [=](float time) { return 60.0f * tune + 7000.0f * tune * fall(time, speed); };
    addFm(buffer, pitch, voice.between(0.5f, 2.0f), [=](float time) { return 2.0f * fall(time, speed * 2.0f); },
          [=](float time) { return fall(time, seconds * 0.3f); });
    filterBuffer(buffer, FilterMode::lowPass, [=](float time) { return pitch(time) * 3.0f; }, 5.0f);
    applyDrive(buffer, ShaperType::fold, voice.between(1.0f, 1.8f));
}

void renderLaser(Buffer& buffer, Voice& voice)
{
    const auto seconds = voice.spec.seconds;
    const auto tune = voice.tune(1.5f);
    const auto repeat = seconds / static_cast<float>(2 + voice.spec.variation % 4);
    addOscillator<Dsp::SquareOscillator>(
        buffer, [=](float time) { return sweep(3500.0f * tune, 250.0f * tune, std::fmod(time, repeat) / repeat); },
        [=](float time) { return fall(time, seconds * 0.4f); });
    filterFixed(buffer, FilterMode::lowPass, 9000.0f);
    applyEcho(buffer, seconds * 0.17f, 0.4f);
}

void renderNoiseHit(Buffer& buffer, Voice& voice)
{
    const auto seconds = voice.spec.seconds;
    const auto frequency = voice.between(500.0f, 5000.0f) * voice.tune(1.0f);
    addNoise(buffer, voice.seed, FilterMode::bandPass, [=](float) { return frequency; }, voice.between(0.7f, 3.0f),
             [=](float time) { return fall(time, seconds * 0.15f); });
    applyDrive(buffer, ShaperType::soft, 2.0f);
    applyReverb(buffer, 0.45f, 0.3f, voice.rightChannel);
}

void renderAtmosphere(Buffer& buffer, Voice& voice)
{
    const auto seconds = voice.spec.seconds;
    const auto root = noteToFrequency(45 + (voice.spec.variation * 5) % 12);
    const auto swell = [=](float time)
    { return std::min({1.0f, 0.15f + time / (seconds * 0.3f), (seconds - time) / (seconds * 0.25f)}); };
    const auto spread = voice.rightChannel ? 1.004f : 0.996f;
    for (const auto interval : {1.0f, 1.4983f, 2.0f, 2.3784f})
        addOscillator<Dsp::SawOscillator>(buffer, [=](float) { return root * interval * spread; },
                                          [=](float time) { return 0.25f * swell(time); });
    const auto cutoff = voice.between(500.0f, 2000.0f);
    const auto wobble = voice.between(0.08f, 0.4f);
    filterBuffer(buffer, FilterMode::lowPass,
                 [=](float time) { return cutoff * (1.0f + 0.5f * std::sin(Dsp::twoPi * wobble * time)); }, 1.5f);
    addNoise(buffer, voice.seed, FilterMode::bandPass, [=](float) { return cutoff * 2.0f; }, 2.0f,
             [=](float time) { return 0.08f * swell(time); });
    applyReverb(buffer, 0.85f, 0.5f, voice.rightChannel);
}

void renderFormant(Buffer& buffer, Voice& voice)
{
    constexpr std::array<std::array<float, 3>, 5> vowels{{{730.0f, 1090.0f, 2440.0f},
                                                          {530.0f, 1840.0f, 2480.0f},
                                                          {270.0f, 2290.0f, 3010.0f},
                                                          {570.0f, 840.0f, 2410.0f},
                                                          {300.0f, 870.0f, 2240.0f}}};
    const auto seconds = voice.spec.seconds;
    const auto pitch = 110.0f * voice.tune(1.0f);
    Buffer source(buffer.size(), 0.0f);
    addOscillator<Dsp::SawOscillator>(
        source, [=](float time) { return pitch * (1.0f + 0.01f * std::sin(Dsp::twoPi * 5.5f * time)); },
        [=](float time) { return fall(time, seconds * 0.35f); });
    for (const auto frequency : vowels[static_cast<std::size_t>(voice.spec.variation) % vowels.size()])
    {
        auto band = source;
        filterFixed(band, FilterMode::bandPass, frequency * voice.jitter(0.05f), 9.0f);
        mix(buffer, band, 0.5f);
    }
    applyReverb(buffer, 0.55f, 0.3f, voice.rightChannel);
}
}

void renderFx(Buffer& buffer, Voice& voice)
{
    switch (voice.spec.family)
    {
        case 0: renderLift(buffer, voice, true); break;
        case 1: renderLift(buffer, voice, false); break;
        case 2: renderImpact(buffer, voice); break;
        case 3: renderSweep(buffer, voice); break;
        case 4: renderReverseCrash(buffer, voice); break;
        case 5: renderZap(buffer, voice); break;
        case 6: renderLaser(buffer, voice); break;
        case 7: renderNoiseHit(buffer, voice); break;
        case 8: renderAtmosphere(buffer, voice); break;
        default: renderFormant(buffer, voice); break;
    }
}
}
