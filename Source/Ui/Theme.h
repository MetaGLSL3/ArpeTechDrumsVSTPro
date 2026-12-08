#pragma once

#include "Core/Engine/Pad.h"

#include <juce_graphics/juce_graphics.h>

#include <array>

namespace ATD::Theme
{
inline const juce::Colour ink{0xff1c1e22};
inline const juce::Colour steelLight{0xffd9dde2};
inline const juce::Colour steelMid{0xff8d939b};
inline const juce::Colour well{0xff14161a};
inline const juce::Colour amber{0xffffb347};
inline const juce::Colour cyan{0xff38d9ff};
inline const juce::Colour magenta{0xffff4fa3};
inline const juce::Colour green{0xff7cffb2};
inline const juce::Colour bevelLight{0xfff2f4f7};
inline const juce::Colour bevelDark{0xff3a3e45};

inline const std::array<juce::Colour, 8> series{
    juce::Colour{0xffffb347}, juce::Colour{0xffffd966}, juce::Colour{0xffb8f26b}, juce::Colour{0xff5fe3c0},
    juce::Colour{0xff5bc8ff}, juce::Colour{0xff8f9bff}, juce::Colour{0xffc58bff}, juce::Colour{0xffff8a8a}};

inline constexpr float panelVeil = 0.35f;
inline constexpr float cornerSize = 4.0f;
inline constexpr float rotaryStart = juce::MathConstants<float>::pi * 1.25f;
inline constexpr float rotaryEnd = juce::MathConstants<float>::pi * 2.75f;

enum class Surface
{
    panel,
    header,
    dark
};

constexpr int seriesIndexForPad(int pad) noexcept
{
    constexpr std::array<int, Engine::padCount> groups{0, 2, 2, 2, 1, 4, 3, 4, 5, 5, 3, 5, 6, 6, 7, 7};
    return pad >= 0 && pad < Engine::padCount ? groups[static_cast<std::size_t>(pad)] : 0;
}

inline juce::Colour padColour(int pad)
{
    return series[static_cast<std::size_t>(seriesIndexForPad(pad))];
}

inline juce::Colour textColourOn(Surface surface)
{
    return surface == Surface::dark ? steelLight : ink;
}

inline juce::Colour veilOn(Surface surface)
{
    return surface == Surface::dark ? juce::Colours::transparentBlack : steelLight.withAlpha(panelVeil);
}

struct TextPair
{
    juce::Colour text;
    juce::Colour background;
};

inline std::vector<TextPair> flatTextPairs()
{
    std::vector<TextPair> pairs{{ink, steelLight},   {ink, steelMid},   {ink, bevelLight}, {ink, amber},
                                {steelLight, well},  {amber, well},     {cyan, well},      {magenta, well},
                                {green, well},       {steelLight, ink}, {amber, ink}};
    for (const auto& colour : series)
    {
        pairs.push_back({ink, colour});
        pairs.push_back({colour, well});
    }
    return pairs;
}
}
