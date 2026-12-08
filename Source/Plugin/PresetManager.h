#pragma once

#include "Plugin/Processor.h"

#include <vector>

namespace ATD
{
struct PresetInfo
{
    juce::String name;
    juce::String category;
    juce::StringArray tags;
    juce::File file;
    bool factory{};
    bool favourite{};
};

struct PresetQuery
{
    juce::String text;
    juce::String category;
    bool favouritesOnly{};
};

class PresetManager
{
public:
    PresetManager(Processor& target, juce::File factoryDirectory, juce::File userDirectory);

    static juce::File defaultFactoryDirectory();
    static juce::File defaultUserDirectory();

    void scan();
    const std::vector<PresetInfo>& presets() const noexcept { return entries; }
    juce::StringArray categories() const;
    std::vector<int> find(const PresetQuery& query) const;
    int currentIndex() const noexcept { return current; }
    std::vector<PadSources> kitsOfCategory(const juce::String& category) const;

    bool load(int index, PresetScope scope = PresetScope::everything);
    bool loadNext(int direction);
    void loadInit();
    bool save(const juce::String& name, const juce::String& category, const juce::StringArray& tags);
    void setFavourite(int index, bool favourite);

private:
    void addPresets(const juce::File& directory, bool factory);
    juce::String keyOf(const PresetInfo& info) const;
    juce::File favouritesFile() const;
    bool isValidIndex(int index) const noexcept;

    Processor& processor;
    juce::File factoryRoot;
    juce::File userRoot;
    std::vector<PresetInfo> entries;
    juce::StringArray favourites;
    int current{-1};
};
}
