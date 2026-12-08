#include "Ui/Controls.h"

namespace ATD
{
namespace
{
constexpr int horizontalLimit = 34;
constexpr int captionHeight = 16;
constexpr float captionFont = 13.0f;
constexpr int widestCaption = 56;

int captionWidth(int available)
{
    return juce::jmin(available * 2 / 5, widestCaption);
}
}

void describe(juce::Button& button, const juce::String& text, const juce::String& help)
{
    button.setButtonText(text);
    button.setTitle(text);
    button.setTooltip(help);
    button.setWantsKeyboardFocus(true);
}

void describe(juce::ComboBox& box, const juce::String& title, const juce::String& help)
{
    box.setTitle(title);
    box.setTooltip(help);
    box.setWantsKeyboardFocus(true);
}

void describe(juce::Slider& slider, const juce::String& title, const juce::String& help)
{
    slider.setTitle(title);
    slider.setTooltip(help);
    slider.setWantsKeyboardFocus(true);
}

void drawCaption(juce::Graphics& graphics, const juce::String& text, juce::Rectangle<int> area,
                 juce::Justification justification, juce::Colour colour)
{
    graphics.setColour(colour);
    graphics.setFont(juce::FontOptions(captionFont));
    graphics.drawFittedText(text, area, justification, 1);
}

void configureBar(juce::Slider& slider)
{
    slider.setSliderStyle(juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 42, 20);
}

void ParameterControl::bind(Processor& owner, const juce::String& id, const juce::String& caption)
{
    sliderLink.reset();
    comboLink.reset();
    buttonLink.reset();
    identifier = id;
    label = caption;
    auto* parameter = owner.parameters().getParameter(id);
    jassert(parameter != nullptr);
    const auto help = parameter->getName(64);

    if (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr)
    {
        if (control == nullptr)
            control = std::make_unique<juce::ToggleButton>();
        auto& button = static_cast<juce::ToggleButton&>(*control);
        describe(button, caption, help);
        addAndMakeVisible(button);
        buttonLink = std::make_unique<juce::ButtonParameterAttachment>(*parameter, button);
    }
    else if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(parameter))
    {
        if (control == nullptr)
            control = std::make_unique<juce::ComboBox>();
        auto& box = static_cast<juce::ComboBox&>(*control);
        box.clear(juce::dontSendNotification);
        box.addItemList(choice->choices, 1);
        describe(box, caption, help);
        addAndMakeVisible(box);
        comboLink = std::make_unique<juce::ComboBoxParameterAttachment>(*parameter, box);
    }
    else
    {
        if (control == nullptr)
            control = std::make_unique<juce::Slider>();
        auto& slider = static_cast<juce::Slider&>(*control);
        describe(slider, caption, help);
        addAndMakeVisible(slider);
        sliderLink = std::make_unique<juce::SliderParameterAttachment>(*parameter, slider);
    }
    resized();
    repaint();
}

bool ParameterControl::isHorizontal() const noexcept
{
    return getHeight() <= horizontalLimit;
}

void ParameterControl::paint(juce::Graphics& graphics)
{
    if (dynamic_cast<juce::ToggleButton*>(control.get()) != nullptr)
        return;
    auto area = getLocalBounds();
    if (isHorizontal())
        drawCaption(graphics, label, area.removeFromLeft(captionWidth(getWidth())), juce::Justification::centredRight);
    else
        drawCaption(graphics, label, area.removeFromTop(captionHeight), juce::Justification::centred);
}

void ParameterControl::resized()
{
    if (control == nullptr)
        return;
    auto area = getLocalBounds();
    if (dynamic_cast<juce::ToggleButton*>(control.get()) != nullptr)
    {
        control->setBounds(area.withSizeKeepingCentre(area.getWidth(), juce::jmin(area.getHeight(), 28)));
        return;
    }
    if (isHorizontal())
        area.removeFromLeft(captionWidth(getWidth()) + 4);
    else
        area.removeFromTop(captionHeight);

    if (auto* slider = dynamic_cast<juce::Slider*>(control.get()))
    {
        if (isHorizontal())
            configureBar(*slider);
        else
            configureRotary(*slider);
    }
    else if (!isHorizontal())
    {
        area = area.withSizeKeepingCentre(area.getWidth(), juce::jmin(area.getHeight(), 26));
    }
    control->setBounds(area);
}
}
