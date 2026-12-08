#pragma once

#include "Plugin/Processor.h"
#include "Ui/LookAndFeel.h"

#include <functional>

namespace ATD
{
void describe(juce::Button& button, const juce::String& text, const juce::String& help);
void describe(juce::ComboBox& box, const juce::String& title, const juce::String& help);
void describe(juce::Slider& slider, const juce::String& title, const juce::String& help);
void drawCaption(juce::Graphics& graphics, const juce::String& text, juce::Rectangle<int> area,
                 juce::Justification justification, juce::Colour colour = Theme::ink);
void configureBar(juce::Slider& slider);

class ParameterControl final : public juce::Component
{
public:
    ParameterControl() = default;

    void bind(Processor& owner, const juce::String& id, const juce::String& caption);
    const juce::String& parameterIdentifier() const noexcept { return identifier; }
    juce::Component* widget() const noexcept { return control.get(); }

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    bool isHorizontal() const noexcept;

    juce::String identifier;
    juce::String label;
    std::unique_ptr<juce::Component> control;
    std::unique_ptr<juce::SliderParameterAttachment> sliderLink;
    std::unique_ptr<juce::ComboBoxParameterAttachment> comboLink;
    std::unique_ptr<juce::ButtonParameterAttachment> buttonLink;
};

class View : public juce::Component
{
public:
    virtual void update(const UiSnapshot&) {}
    virtual void reload() {}
};
}
