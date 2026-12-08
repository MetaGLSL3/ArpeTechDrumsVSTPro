#pragma once

#include "Ui/Theme.h"

#include <memory>

namespace ATD
{
enum class Icon
{
    play,
    stop,
    record,
    fill,
    previous,
    next,
    save,
    folder,
    info,
    dice,
    undo,
    redo,
    count
};

class Resources
{
public:
    Resources();

    const juce::Image& texture(Theme::Surface surface) const noexcept;
    const juce::Drawable& icon(Icon icon) const noexcept;
    const juce::Drawable& lightIcon(Icon icon) const noexcept;
    const juce::Drawable& knobCap() const noexcept { return *knob; }
    const juce::Drawable& screw() const noexcept { return *screwHead; }
    const juce::Drawable& logo() const noexcept { return *brand; }

private:
    static constexpr std::size_t iconCount = static_cast<std::size_t>(Icon::count);

    std::array<juce::Image, 3> textures;
    std::array<std::unique_ptr<juce::Drawable>, iconCount> darkIcons;
    std::array<std::unique_ptr<juce::Drawable>, iconCount> lightIcons;
    std::unique_ptr<juce::Drawable> knob;
    std::unique_ptr<juce::Drawable> screwHead;
    std::unique_ptr<juce::Drawable> brand;
};
}
