#pragma once

#include "Plugin/PresetManager.h"
#include "Ui/MixViews.h"

namespace ATD
{
using DiscardGuard = std::function<void(std::function<void()>)>;

class Header final : public View
{
public:
    explicit Header(Processor& owner);

    std::function<void()> onBrowse;
    std::function<void()> onAbout;
    std::function<void()> onPresetChanged;
    DiscardGuard guard = [](const std::function<void()>& action) { action(); };

    void update(const UiSnapshot& snapshot) override;
    void reload() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    void stepPreset(int direction);

    Processor& processor;
    juce::SharedResourcePointer<Resources> resources;
    IconButton previous{"Previous preset", Icon::previous};
    IconButton next{"Next preset", Icon::next};
    IconButton save{"Save preset", Icon::save};
    IconButton browse{"Browse presets", Icon::folder};
    IconButton play{"Play", Icon::play};
    IconButton stop{"Stop", Icon::stop};
    IconButton about{"About", Icon::info};
    juce::TextButton name;
    ParameterControl tempo;
    ParameterControl swing;
    ParameterControl sync;
    Meter meter{false};
    juce::String load;
};

class PresetBrowser final : public View, private juce::ListBoxModel
{
public:
    explicit PresetBrowser(Processor& owner);

    std::function<void()> onClose;
    std::function<void()> onPresetChanged;
    DiscardGuard guard = [](const std::function<void()>& action) { action(); };

    void reload() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    int getNumRows() override;
    void paintListBoxItem(int row, juce::Graphics& graphics, int width, int height, bool isSelected) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent& event) override;
    void returnKeyPressed(int row) override;
    void loadRow(int row);
    void toggleFavourite();
    void savePreset();
    void applyQuery();

    Processor& processor;
    juce::SharedResourcePointer<Resources> resources;
    std::vector<int> results;
    juce::TextEditor search;
    juce::ComboBox style;
    juce::ToggleButton favouritesOnly;
    juce::ListBox list;
    juce::ComboBox scope;
    juce::TextButton load;
    juce::TextButton favourite;
    juce::TextEditor saveName;
    juce::TextEditor saveCategory;
    juce::TextEditor saveTags;
    juce::TextButton save;
    juce::TextButton initialise;
    juce::TextButton close;
    juce::String status;
};

class AboutPanel final : public View
{
public:
    AboutPanel();

    std::function<void()> onClose;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    juce::SharedResourcePointer<Resources> resources;
    juce::TextEditor notices;
    juce::TextButton close;
};
}
