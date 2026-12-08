#include "Ui/Resources.h"

#include "BinaryData.h"

namespace ATD
{
namespace
{
std::unique_ptr<juce::Drawable> vector(const char* data, int size)
{
    return juce::Drawable::createFromImageData(data, static_cast<std::size_t>(size));
}

juce::Image bitmap(const char* data, int size)
{
    return juce::ImageFileFormat::loadFrom(data, static_cast<std::size_t>(size));
}
}

Resources::Resources()
    : textures{bitmap(ATDAssets::metal_panel_png, ATDAssets::metal_panel_pngSize),
               bitmap(ATDAssets::metal_header_png, ATDAssets::metal_header_pngSize),
               bitmap(ATDAssets::metal_dark_png, ATDAssets::metal_dark_pngSize)},
      knob(vector(ATDAssets::knob_cap_svg, ATDAssets::knob_cap_svgSize)),
      screwHead(vector(ATDAssets::screw_svg, ATDAssets::screw_svgSize)),
      brand(vector(ATDAssets::logo_svg, ATDAssets::logo_svgSize))
{
    using namespace ATDAssets;
    const std::array<std::pair<const char*, int>, iconCount> sources{{{play_svg, play_svgSize},
                                                                     {stop_svg, stop_svgSize},
                                                                     {record_svg, record_svgSize},
                                                                     {fill_svg, fill_svgSize},
                                                                     {previous_svg, previous_svgSize},
                                                                     {next_svg, next_svgSize},
                                                                     {save_svg, save_svgSize},
                                                                     {folder_svg, folder_svgSize},
                                                                     {info_svg, info_svgSize},
                                                                     {dice_svg, dice_svgSize},
                                                                     {undo_svg, undo_svgSize},
                                                                     {redo_svg, redo_svgSize}}};
    for (std::size_t i = 0; i < sources.size(); ++i)
    {
        darkIcons[i] = vector(sources[i].first, sources[i].second);
        lightIcons[i] = vector(sources[i].first, sources[i].second);
        lightIcons[i]->replaceColour(Theme::ink, Theme::steelLight);
    }
}

const juce::Image& Resources::texture(Theme::Surface surface) const noexcept
{
    return textures[static_cast<std::size_t>(surface)];
}

const juce::Drawable& Resources::icon(Icon icon) const noexcept
{
    return *darkIcons[static_cast<std::size_t>(icon)];
}

const juce::Drawable& Resources::lightIcon(Icon icon) const noexcept
{
    return *lightIcons[static_cast<std::size_t>(icon)];
}
}
