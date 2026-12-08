#include "Ui/LookAndFeel.h"

namespace ATD
{
namespace
{
constexpr int screwSize = 12;
constexpr int screwMargin = 6;
constexpr float arcThickness = 3.0f;
constexpr float capProportion = 0.78f;
constexpr float pointerThickness = 2.5f;
constexpr float trackThickness = 6.0f;
constexpr float thumbLength = 14.0f;
constexpr float thumbBreadth = 26.0f;
constexpr float fontHeight = 14.0f;
constexpr int chevronArea = 22;

juce::Font plainFont()
{
    return juce::Font{juce::FontOptions(fontHeight)};
}
}

void drawPanel(juce::Graphics& graphics, juce::Rectangle<int> bounds, const Resources& resources,
               Theme::Surface surface, bool screws)
{
    {
        const juce::Graphics::ScopedSaveState state{graphics};
        graphics.reduceClipRegion(bounds);
        graphics.setTiledImageFill(resources.texture(surface), bounds.getX(), bounds.getY(), 1.0f);
        graphics.fillRect(bounds);
        graphics.setColour(Theme::veilOn(surface));
        graphics.fillRect(bounds);
    }
    graphics.setColour(Theme::bevelLight.withAlpha(surface == Theme::Surface::dark ? 0.25f : 0.9f));
    graphics.fillRect(bounds.withHeight(1));
    graphics.fillRect(bounds.withWidth(1));
    graphics.setColour(Theme::bevelDark);
    graphics.fillRect(bounds.withTop(bounds.getBottom() - 1));
    graphics.fillRect(bounds.withLeft(bounds.getRight() - 1));

    if (!screws || bounds.getWidth() < 4 * screwSize || bounds.getHeight() < 4 * screwSize)
        return;
    const auto inner = bounds.reduced(screwMargin);
    for (const auto x : {inner.getX(), inner.getRight() - screwSize})
        for (const auto y : {inner.getY(), inner.getBottom() - screwSize})
            resources.screw().drawWithin(graphics, juce::Rectangle<int>{x, y, screwSize, screwSize}.toFloat(),
                                         juce::RectanglePlacement::centred, 1.0f);
}

void drawWell(juce::Graphics& graphics, juce::Rectangle<float> bounds)
{
    graphics.setColour(Theme::bevelLight.withAlpha(0.7f));
    graphics.fillRoundedRectangle(bounds, Theme::cornerSize);
    graphics.setColour(Theme::bevelDark);
    graphics.fillRoundedRectangle(bounds.withTrimmedRight(1.0f).withTrimmedBottom(1.0f), Theme::cornerSize);
    graphics.setColour(Theme::well);
    graphics.fillRoundedRectangle(bounds.reduced(1.0f), Theme::cornerSize);
}

void drawPlate(juce::Graphics& graphics, juce::Rectangle<float> bounds, bool down, bool highlighted, bool focused)
{
    const auto plate = bounds.reduced(1.0f).translated(0.0f, down ? 1.0f : 0.0f).withTrimmedBottom(1.0f);
    graphics.setColour(down ? Theme::bevelLight : Theme::bevelDark);
    graphics.fillRoundedRectangle(plate.expanded(1.0f), Theme::cornerSize);
    graphics.setColour(down ? Theme::bevelDark : Theme::bevelLight);
    graphics.fillRoundedRectangle(plate.expanded(1.0f).withTrimmedRight(1.0f).withTrimmedBottom(1.0f),
                                  Theme::cornerSize);
    const auto top = highlighted ? Theme::bevelLight : Theme::steelLight;
    const auto bottom = highlighted ? Theme::steelLight : Theme::steelMid;
    graphics.setGradientFill({top, 0.0f, plate.getY(), bottom, 0.0f, plate.getBottom(), false});
    graphics.fillRoundedRectangle(plate, Theme::cornerSize);
    if (focused)
    {
        graphics.setColour(Theme::ink);
        graphics.drawRoundedRectangle(plate.reduced(2.0f), Theme::cornerSize, 1.5f);
    }
}

void drawLed(juce::Graphics& graphics, juce::Rectangle<float> bounds, juce::Colour colour, bool lit)
{
    graphics.setColour(Theme::bevelDark);
    graphics.fillEllipse(bounds);
    graphics.setColour(lit ? colour : Theme::well);
    graphics.fillEllipse(bounds.reduced(1.5f));
    if (lit)
    {
        graphics.setColour(colour.withAlpha(0.25f));
        graphics.fillEllipse(bounds.expanded(2.0f));
    }
}

void configureRotary(juce::Slider& slider)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters(Theme::rotaryStart, Theme::rotaryEnd, true);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
    slider.setWantsKeyboardFocus(true);
}

IconButton::IconButton(const juce::String& title, Icon symbol) : juce::Button(title), icon(symbol)
{
    setTitle(title);
    setTooltip(title);
    setWantsKeyboardFocus(true);
}

void IconButton::paintButton(juce::Graphics& graphics, bool highlighted, bool down)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto pressed = down || getToggleState();
    drawPlate(graphics, bounds, pressed, highlighted, hasKeyboardFocus(false));
    const auto side = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.66f;
    const auto area = bounds.withSizeKeepingCentre(side, side).translated(0.0f, pressed ? 1.0f : 0.0f);
    resources->icon(icon).drawWithin(graphics, area, juce::RectanglePlacement::centred, isEnabled() ? 1.0f : 0.4f);
    if (getToggleState())
        drawLed(graphics, {bounds.getRight() - 11.0f, 4.0f, 7.0f, 7.0f}, Theme::amber, true);
}

MetalLookAndFeel::MetalLookAndFeel()
{
    using namespace Theme;
    setColour(juce::ResizableWindow::backgroundColourId, well);
    setColour(juce::Label::textColourId, ink);
    setColour(juce::Slider::textBoxTextColourId, amber);
    setColour(juce::Slider::textBoxBackgroundColourId, well);
    setColour(juce::Slider::textBoxOutlineColourId, bevelDark);
    setColour(juce::Slider::textBoxHighlightColourId, bevelDark);
    setColour(juce::ComboBox::textColourId, amber);
    setColour(juce::TextButton::textColourOffId, ink);
    setColour(juce::TextButton::textColourOnId, ink);
    setColour(juce::ToggleButton::textColourId, ink);
    setColour(juce::TextEditor::backgroundColourId, well);
    setColour(juce::TextEditor::textColourId, steelLight);
    setColour(juce::TextEditor::highlightColourId, bevelDark);
    setColour(juce::TextEditor::highlightedTextColourId, amber);
    setColour(juce::TextEditor::outlineColourId, bevelDark);
    setColour(juce::TextEditor::focusedOutlineColourId, amber);
    setColour(juce::CaretComponent::caretColourId, amber);
    setColour(juce::PopupMenu::backgroundColourId, well);
    setColour(juce::PopupMenu::textColourId, steelLight);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, amber);
    setColour(juce::PopupMenu::highlightedTextColourId, ink);
    setColour(juce::TooltipWindow::backgroundColourId, well);
    setColour(juce::TooltipWindow::textColourId, steelLight);
    setColour(juce::TooltipWindow::outlineColourId, amber);
    setColour(juce::ListBox::backgroundColourId, well);
    setColour(juce::ListBox::textColourId, steelLight);
    setColour(juce::ScrollBar::thumbColourId, steelMid);
}

void MetalLookAndFeel::drawRotarySlider(juce::Graphics& graphics, int x, int y, int width, int height,
                                        float position, float startAngle, float endAngle, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int>{x, y, width, height}.toFloat();
    const auto radius = juce::jmin(area.getWidth(), area.getHeight()) * 0.5f - arcThickness;
    const auto centre = area.getCentre();
    const auto angle = startAngle + position * (endAngle - startAngle);
    const juce::PathStrokeType stroke{arcThickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded};

    juce::Path track;
    track.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    graphics.setColour(Theme::well);
    graphics.strokePath(track, juce::PathStrokeType{arcThickness + 2.0f});
    juce::Path value;
    value.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
    graphics.setColour(slider.isEnabled() ? Theme::amber : Theme::steelMid);
    graphics.strokePath(value, stroke);

    const auto capRadius = radius * capProportion;
    const auto cap = juce::Rectangle<float>{capRadius * 2.0f, capRadius * 2.0f}.withCentre(centre);
    resources->knobCap().drawWithin(graphics, cap, juce::RectanglePlacement::centred, 1.0f);
    graphics.setColour(Theme::ink);
    graphics.drawLine({centre.getPointOnCircumference(capRadius * 0.3f, angle),
                       centre.getPointOnCircumference(capRadius * 0.82f, angle)},
                      pointerThickness);
    if (slider.hasKeyboardFocus(true))
    {
        graphics.setColour(Theme::ink);
        graphics.drawEllipse(cap.expanded(1.0f), 1.5f);
    }
}

void MetalLookAndFeel::drawLinearSlider(juce::Graphics& graphics, int x, int y, int width, int height,
                                        float position, float, float, juce::Slider::SliderStyle,
                                        juce::Slider& slider)
{
    const auto area = juce::Rectangle<int>{x, y, width, height}.toFloat();
    const auto vertical = slider.isVertical();
    const auto track = vertical ? area.withSizeKeepingCentre(trackThickness, area.getHeight())
                                : area.withSizeKeepingCentre(area.getWidth(), trackThickness);
    drawWell(graphics, track.expanded(1.0f));
    graphics.setColour(Theme::amber);
    graphics.fillRect(vertical ? track.withTop(position) : track.withRight(position));

    const auto thumb = vertical ? juce::Rectangle<float>{thumbBreadth, thumbLength}.withCentre(
                                      {area.getCentreX(), position})
                                : juce::Rectangle<float>{thumbLength, thumbBreadth}.withCentre(
                                      {position, area.getCentreY()});
    drawPlate(graphics, thumb, false, slider.isMouseOverOrDragging(), slider.hasKeyboardFocus(true));
    graphics.setColour(Theme::ink);
    graphics.fillRect(vertical ? thumb.withSizeKeepingCentre(thumb.getWidth() - 8.0f, 1.5f)
                               : thumb.withSizeKeepingCentre(1.5f, thumb.getHeight() - 8.0f));
}

juce::Label* MetalLookAndFeel::createSliderTextBox(juce::Slider& slider)
{
    auto* label = juce::LookAndFeel_V4::createSliderTextBox(slider);
    label->setColour(juce::Label::textColourId, Theme::amber);
    label->setColour(juce::Label::backgroundColourId, Theme::well);
    label->setColour(juce::Label::outlineColourId, Theme::bevelDark);
    label->setColour(juce::TextEditor::textColourId, Theme::amber);
    label->setColour(juce::TextEditor::backgroundColourId, Theme::well);
    label->setFont(plainFont());
    return label;
}

void MetalLookAndFeel::drawComboBox(juce::Graphics& graphics, int width, int height, bool, int, int, int, int,
                                    juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<int>{width, height}.toFloat();
    drawWell(graphics, bounds);
    if (box.hasKeyboardFocus(true))
    {
        graphics.setColour(Theme::amber);
        graphics.drawRoundedRectangle(bounds.reduced(1.5f), Theme::cornerSize, 1.0f);
    }
    const auto centre = juce::Point<float>{bounds.getRight() - chevronArea * 0.5f, bounds.getCentreY()};
    juce::Path chevron;
    chevron.startNewSubPath(centre.x - 4.0f, centre.y - 2.0f);
    chevron.lineTo(centre.x, centre.y + 2.5f);
    chevron.lineTo(centre.x + 4.0f, centre.y - 2.0f);
    graphics.setColour(Theme::steelLight);
    graphics.strokePath(chevron, juce::PathStrokeType{1.8f});
}

void MetalLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    label.setBounds(4, 1, box.getWidth() - chevronArea - 4, box.getHeight() - 2);
    label.setFont(plainFont());
}

void MetalLookAndFeel::drawButtonBackground(juce::Graphics& graphics, juce::Button& button, const juce::Colour&,
                                            bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const auto pressed = down || button.getToggleState();
    drawPlate(graphics, bounds, pressed, highlighted, button.hasKeyboardFocus(false));
    if (button.getToggleState())
        drawLed(graphics, {bounds.getRight() - 11.0f, 4.0f, 7.0f, 7.0f}, Theme::amber, true);
}

void MetalLookAndFeel::drawButtonText(juce::Graphics& graphics, juce::TextButton& button, bool, bool down)
{
    graphics.setColour(Theme::ink.withAlpha(button.isEnabled() ? 1.0f : 0.5f));
    graphics.setFont(plainFont());
    const auto offset = down || button.getToggleState() ? 1 : 0;
    graphics.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(4, 2).translated(0, offset),
                            juce::Justification::centred, 1);
}

void MetalLookAndFeel::drawToggleButton(juce::Graphics& graphics, juce::ToggleButton& button, bool highlighted,
                                        bool down)
{
    const auto bounds = button.getLocalBounds().toFloat();
    drawPlate(graphics, bounds, down, highlighted, button.hasKeyboardFocus(false));
    drawLed(graphics, {8.0f, bounds.getCentreY() - 5.0f, 10.0f, 10.0f}, Theme::amber, button.getToggleState());
    graphics.setColour(Theme::ink);
    graphics.setFont(plainFont());
    graphics.drawFittedText(button.getButtonText(), button.getLocalBounds().withTrimmedLeft(24).reduced(2),
                            juce::Justification::centredLeft, 1);
}
}
