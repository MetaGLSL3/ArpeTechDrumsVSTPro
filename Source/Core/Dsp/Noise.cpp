#include "Core/Dsp/Noise.h"

#include "Core/Dsp/Math.h"

namespace ATD::Dsp
{
namespace
{
struct PinkPole
{
    float feedback;
    float gain;
};

constexpr std::array<PinkPole, 6> pinkPoles{{{0.99886f, 0.0555179f},
                                             {0.99332f, 0.0750759f},
                                             {0.96900f, 0.1538520f},
                                             {0.86650f, 0.3104856f},
                                             {0.55000f, 0.5329522f},
                                             {-0.7616f, -0.0168980f}}};
constexpr float directGain = 0.5362f;
constexpr float delayedGain = 0.115926f;
constexpr float outputGain = 0.11f;
}

float PinkNoise::next() noexcept
{
    const auto input = white.next();
    auto sum = input * directGain + state.back();
    for (std::size_t i = 0; i < pinkPoles.size(); ++i)
    {
        state[i] = flushDenormal(pinkPoles[i].feedback * state[i] + input * pinkPoles[i].gain);
        sum += state[i];
    }
    state.back() = input * delayedGain;
    return sum * outputGain;
}
}
