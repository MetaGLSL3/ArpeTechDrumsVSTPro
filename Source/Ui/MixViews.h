#pragma once

#include "Ui/Controls.h"

namespace ATD
{
class Meter final : public juce::Component
{
public:
    explicit Meter(bool shouldBeVertical) : vertical(shouldBeVertical) {}

    void setLevels(float firstPeak, float secondPeak, float firstBody, float secondBody);
    void paint(juce::Graphics& graphics) override;

private:
    bool vertical;
    std::array<float, 2> peaks{};
    std::array<float, 2> bodies{};
};

class MixerView final : public View
{
public:
    explicit MixerView(Processor& owner);

    void update(const UiSnapshot& snapshot) override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    struct Strip
    {
        ParameterControl pan;
        ParameterControl level;
        ParameterControl mute;
        ParameterControl solo;
        Meter meter{false};
    };

    juce::SharedResourcePointer<Resources> resources;
    std::array<Strip, Engine::padCount> strips;
    ParameterControl master;
    Meter masterMeter{true};
};

class EffectsView final : public View
{
public:
    explicit EffectsView(Processor& owner);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    static constexpr std::size_t controlCount = 13;

    juce::SharedResourcePointer<Resources> resources;
    std::array<ParameterControl, controlCount> controls;
};

class SongView final : public View, private juce::ListBoxModel
{
public:
    explicit SongView(Processor& owner);

    void addEntry();
    void removeEntry();
    void moveEntry(int direction);
    void reload() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    int getNumRows() override;
    void paintListBoxItem(int row, juce::Graphics& graphics, int width, int height, bool isSelected) override;
    void selectedRowsChanged(int row) override;
    void editEntry();

    Processor& processor;
    juce::SharedResourcePointer<Resources> resources;
    ParameterControl songMode;
    juce::ListBox list;
    juce::ComboBox pattern;
    juce::Slider repeats;
    juce::TextButton add;
    juce::TextButton remove;
    juce::TextButton up;
    juce::TextButton down;
};

class VisualView final : public View
{
public:
    void paint(juce::Graphics& graphics) override;

private:
    juce::SharedResourcePointer<Resources> resources;
};
}
