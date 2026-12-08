#pragma once

#include "Ui/Resources.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace ATD
{
void drawPanel(juce::Graphics& graphics, juce::Rectangle<int> bounds, const Resources& resources,
               Theme::Surface surface, bool screws);
void drawWell(juce::Graphics& graphics, juce::Rectangle<float> bounds);
void drawPlate(juce::Graphics& graphics, juce::Rectangle<float> bounds, bool down, bool highlighted,
               bool focused);
void drawLed(juce::Graphics& graphics, juce::Rectangle<float> bounds, juce::Colour colour, bool lit);
void configureRotary(juce::Slider& slider);

class IconButton final : public juce::Button
{
public:
    IconButton(const juce::String& title, Icon symbol);

    void paintButton(juce::Graphics& graphics, bool highlighted, bool down) override;

private:
    juce::SharedResourcePointer<Resources> resources;
    Icon icon;
};

class MetalLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    MetalLookAndFeel();

    void drawRotarySlider(juce::Graphics& graphics, int x, int y, int width, int height, float position,
                          float startAngle, float endAngle, juce::Slider& slider) override;
    void drawLinearSlider(juce::Graphics& graphics, int x, int y, int width, int height, float position,
                          float minimumPosition, float maximumPosition, juce::Slider::SliderStyle style,
                          juce::Slider& slider) override;
    juce::Label* createSliderTextBox(juce::Slider& slider) override;
    void drawComboBox(juce::Graphics& graphics, int width, int height, bool down, int buttonX, int buttonY,
                      int buttonWidth, int buttonHeight, juce::ComboBox& box) override;
    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override;
    void drawButtonBackground(juce::Graphics& graphics, juce::Button& button, const juce::Colour& colour,
                              bool highlighted, bool down) override;
    void drawButtonText(juce::Graphics& graphics, juce::TextButton& button, bool highlighted, bool down) override;
    void drawToggleButton(juce::Graphics& graphics, juce::ToggleButton& button, bool highlighted,
                          bool down) override;

private:
    juce::SharedResourcePointer<Resources> resources;
};
}
