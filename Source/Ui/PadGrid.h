#pragma once

#include "Ui/Controls.h"

namespace ATD
{
class PadButton final : public juce::Button, public juce::FileDragAndDropTarget
{
public:
    PadButton();

    void setPad(int number);
    void setSound(const juce::String& name);
    void setSelected(bool shouldBeSelected);
    void setActivity(float amount);

    std::function<void(float)> onTrigger;
    std::function<void(const juce::File&)> onFile;
    std::function<void()> onMenu;

    void paintButton(juce::Graphics& graphics, bool highlighted, bool down) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void clicked() override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

private:
    int pad{};
    juce::String sound;
    bool selected{};
    float activity{};
    float pendingVelocity{-1.0f};
};

class PadGrid final : public View
{
public:
    static constexpr int columns = 4;

    PadGrid();

    PadButton& button(int pad) noexcept { return buttons[static_cast<std::size_t>(pad)]; }
    void update(const UiSnapshot& snapshot) override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    juce::SharedResourcePointer<Resources> resources;
    std::array<PadButton, Engine::padCount> buttons;
    std::array<std::uint32_t, Engine::padCount> hits{};
    std::array<float, Engine::padCount> glow{};
};
}
