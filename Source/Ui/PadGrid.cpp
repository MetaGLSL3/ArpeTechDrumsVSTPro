#include "Ui/PadGrid.h"

namespace ATD
{
namespace
{
constexpr float minimumVelocity = 0.2f;
constexpr float keyboardVelocity = 0.8f;
constexpr float glowDecay = 0.78f;
constexpr int gridMargin = 24;
constexpr int gap = 6;
}

PadButton::PadButton() : juce::Button({})
{
    setWantsKeyboardFocus(true);
}

void PadButton::setPad(int number)
{
    pad = number;
    const auto& defaults = Engine::padDefaults[static_cast<std::size_t>(pad)];
    const auto name = juce::String(defaults.name.data(), defaults.name.size());
    setButtonText(name);
    setTitle("Pad " + name);
    setTooltip("Play " + name + ": click higher for more velocity, right-click for options, drop a sample file");
}

void PadButton::setSound(const juce::String& name)
{
    if (sound == name)
        return;
    sound = name;
    repaint();
}

void PadButton::setSelected(bool shouldBeSelected)
{
    if (selected == shouldBeSelected)
        return;
    selected = shouldBeSelected;
    repaint();
}

void PadButton::setActivity(float amount)
{
    if (juce::approximatelyEqual(activity, amount))
        return;
    activity = amount;
    repaint();
}

void PadButton::paintButton(juce::Graphics& graphics, bool highlighted, bool down)
{
    const auto bounds = getLocalBounds().toFloat();
    drawPlate(graphics, bounds, down, highlighted, hasKeyboardFocus(false));
    const auto strip = bounds.reduced(5.0f).removeFromTop(6.0f);
    graphics.setColour(Theme::padColour(pad));
    graphics.fillRoundedRectangle(strip, 2.0f);
    drawLed(graphics, {bounds.getRight() - 15.0f, 15.0f, 9.0f, 9.0f}, Theme::padColour(pad), activity > 0.1f);
    if (selected)
    {
        graphics.setColour(Theme::ink);
        graphics.drawRoundedRectangle(bounds.reduced(3.0f), Theme::cornerSize, 2.5f);
    }
    auto labels = getLocalBounds().reduced(8, 4).withTrimmedTop(18);
    drawCaption(graphics, getButtonText(), labels.removeFromTop(labels.getHeight() / 2), juce::Justification::centred);
    drawCaption(graphics, sound, labels, juce::Justification::centred);
}

void PadButton::mouseDown(const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu())
    {
        if (onMenu)
            onMenu();
        return;
    }
    const auto height = static_cast<float>(juce::jmax(1, getHeight()));
    pendingVelocity = juce::jlimit(minimumVelocity, 1.0f, 1.0f - event.position.y / height * (1.0f - minimumVelocity));
    juce::Button::mouseDown(event);
    if (onTrigger)
        onTrigger(pendingVelocity);
}

void PadButton::mouseUp(const juce::MouseEvent& event)
{
    juce::Button::mouseUp(event);
    pendingVelocity = -1.0f;
}

void PadButton::clicked()
{
    if (pendingVelocity < 0.0f && onTrigger)
        onTrigger(keyboardVelocity);
    pendingVelocity = -1.0f;
}

bool PadButton::isInterestedInFileDrag(const juce::StringArray& files)
{
    return files.size() == 1 && juce::File{files[0]}.hasFileExtension("wav;aif;aiff;flac");
}

void PadButton::filesDropped(const juce::StringArray& files, int, int)
{
    if (isInterestedInFileDrag(files) && onFile)
        onFile(juce::File{files[0]});
}

PadGrid::PadGrid()
{
    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        auto& item = button(pad);
        item.setPad(pad);
        addAndMakeVisible(item);
    }
}

void PadGrid::update(const UiSnapshot& snapshot)
{
    for (std::size_t pad = 0; pad < buttons.size(); ++pad)
    {
        glow[pad] = snapshot.padHits[pad] != hits[pad] ? 1.0f : glow[pad] * glowDecay;
        hits[pad] = snapshot.padHits[pad];
        buttons[pad].setActivity(glow[pad] > 0.1f ? glow[pad] : 0.0f);
    }
}

void PadGrid::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds(), *resources, Theme::Surface::panel, true);
}

void PadGrid::resized()
{
    const auto area = getLocalBounds().reduced(gridMargin, gridMargin);
    const auto width = (area.getWidth() - gap * (columns - 1)) / columns;
    const auto height = (area.getHeight() - gap * (columns - 1)) / columns;
    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        const auto column = pad % columns;
        const auto row = columns - 1 - pad / columns;
        button(pad).setBounds(area.getX() + column * (width + gap), area.getY() + row * (height + gap), width, height);
    }
}
}
