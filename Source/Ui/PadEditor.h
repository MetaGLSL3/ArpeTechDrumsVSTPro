#pragma once

#include "Plugin/SmartKit.h"
#include "Ui/Controls.h"

namespace ATD
{
class Waveform final : public juce::Component
{
public:
    void show(const juce::File& file, juce::Colour colour);
    void paint(juce::Graphics& graphics) override;

private:
    juce::File shown;
    std::vector<float> peaks;
    juce::Colour tint{Theme::amber};
};

class PadEditor final : public View
{
public:
    static constexpr int tabCount = 4;

    explicit PadEditor(Processor& owner);

    void selectPad(int number);
    void selectTab(int number);
    int selectedPad() const noexcept { return pad; }
    void reload() override;
    void load(const juce::String& reference);
    void chooseFile();
    void randomiseSound();
    void runSmartKit();

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    void step(int direction);
    void fillFamilies();
    void fillSounds();
    juce::String currentReference() const;
    std::uint64_t nextSeed();

    Processor& processor;
    juce::SharedResourcePointer<Resources> resources;
    int pad{};
    int tab{};
    juce::String shownReference{"\n"};
    juce::Random random;
    std::unique_ptr<juce::FileChooser> chooser;

    Waveform waveform;
    juce::ComboBox category;
    juce::ComboBox family;
    juce::ComboBox sound;
    juce::TextEditor search;
    IconButton previous{"Previous sound", Icon::previous};
    IconButton next{"Next sound", Icon::next};
    IconButton audition{"Audition", Icon::play};
    IconButton browse{"Load a sample file", Icon::folder};
    IconButton randomise{"Random sound in category", Icon::dice};
    juce::ToggleButton lock;
    juce::TextButton smart;
    std::array<juce::TextButton, tabCount> tabs;
    std::array<std::vector<std::unique_ptr<ParameterControl>>, tabCount> pages;
};
}
