#include "Plugin/PresetManager.h"

#include <algorithm>

namespace ATD
{
namespace
{
constexpr const char* presetExtension = ".preset";
constexpr const char* presetPattern = "*.preset";
constexpr const char* favouritesName = "favourites.txt";
constexpr const char* productName = "ArpeTechDrumsVST Pro";
constexpr const char* userCategory = "User";
constexpr const char* initPreset = "{\"schema\":1}";
constexpr juce::int64 maximumPresetBytes = 8 * 1024 * 1024;
}

PresetManager::PresetManager(Processor& target, juce::File factoryDirectory, juce::File userDirectory)
    : processor(target), factoryRoot(std::move(factoryDirectory)), userRoot(std::move(userDirectory))
{
    scan();
}

juce::File PresetManager::defaultFactoryDirectory()
{
    const auto overridden = juce::SystemStats::getEnvironmentVariable("ATD_PRESET_DIR", {});
    if (juce::File::isAbsolutePath(overridden))
        return juce::File{overridden};
    return juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory)
        .getChildFile("MetaGLSL")
        .getChildFile(productName)
        .getChildFile("Presets");
}

juce::File PresetManager::defaultUserDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile(productName)
        .getChildFile("Presets");
}

void PresetManager::scan()
{
    const auto selected = isValidIndex(current) ? entries[static_cast<std::size_t>(current)].file : juce::File{};
    favourites = juce::StringArray::fromLines(favouritesFile().loadFileAsString());
    favourites.removeEmptyStrings();
    entries.clear();
    addPresets(factoryRoot, true);
    addPresets(userRoot, false);

    current = -1;
    for (std::size_t i = 0; i < entries.size(); ++i)
        if (entries[i].file == selected)
            current = static_cast<int>(i);
}

void PresetManager::addPresets(const juce::File& directory, bool factory)
{
    auto files = directory.findChildFiles(juce::File::findFiles, true, presetPattern);
    files.sort();
    for (const auto& file : files)
    {
        if (file.getSize() > maximumPresetBytes)
            continue;
        const auto root = juce::JSON::parse(file.loadFileAsString());
        if (root.getDynamicObject() == nullptr || !root.hasProperty("schema"))
            continue;

        PresetInfo info;
        info.file = file;
        info.factory = factory;
        info.name = root.getProperty("name", file.getFileNameWithoutExtension()).toString();
        info.category = root.getProperty("category", userCategory).toString();
        if (const auto* tags = root["tags"].getArray())
            for (const auto& tag : *tags)
                info.tags.add(tag.toString());
        info.favourite = favourites.contains(keyOf(info));
        entries.push_back(std::move(info));
    }
}

juce::String PresetManager::keyOf(const PresetInfo& info) const
{
    const auto& root = info.factory ? factoryRoot : userRoot;
    return juce::String(info.factory ? "factory:" : "user:") +
           info.file.getRelativePathFrom(root).replaceCharacter('\\', '/');
}

juce::File PresetManager::favouritesFile() const
{
    return userRoot.getChildFile(favouritesName);
}

bool PresetManager::isValidIndex(int index) const noexcept
{
    return index >= 0 && index < static_cast<int>(entries.size());
}

juce::StringArray PresetManager::categories() const
{
    juce::StringArray result;
    for (const auto& entry : entries)
        result.addIfNotAlreadyThere(entry.category);
    return result;
}

std::vector<int> PresetManager::find(const PresetQuery& query) const
{
    const auto words = juce::StringArray::fromTokens(query.text, " ", "");
    std::vector<int> result;
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        const auto& entry = entries[i];
        if (query.favouritesOnly && !entry.favourite)
            continue;
        if (query.category.isNotEmpty() && entry.category != query.category)
            continue;
        const auto searched = entry.name + " " + entry.category + " " + entry.tags.joinIntoString(" ");
        if (std::all_of(words.begin(), words.end(),
                        [&searched](const juce::String& word) { return searched.containsIgnoreCase(word); }))
            result.push_back(static_cast<int>(i));
    }
    return result;
}

std::vector<PadSources> PresetManager::kitsOfCategory(const juce::String& category) const
{
    std::vector<PadSources> kits;
    for (const auto& entry : entries)
    {
        if (!entry.factory || entry.category != category)
            continue;
        const auto root = juce::JSON::parse(entry.file.loadFileAsString());
        const auto* pads = root["pads"].getArray();
        if (pads == nullptr)
            continue;
        PadSources kit;
        for (int pad = 0; pad < juce::jmin(pads->size(), Engine::padCount); ++pad)
            kit[static_cast<std::size_t>(pad)][0].sample = pads->getReference(pad)[0]["sample"].toString();
        kits.push_back(std::move(kit));
    }
    return kits;
}

bool PresetManager::load(int index, PresetScope scope)
{
    if (!isValidIndex(index))
        return false;
    const auto& file = entries[static_cast<std::size_t>(index)].file;
    if (!processor.loadPreset(file.loadFileAsString(), scope))
        return false;
    current = index;
    return true;
}

bool PresetManager::loadNext(int direction)
{
    const auto count = static_cast<int>(entries.size());
    if (count == 0)
        return false;
    const auto start = isValidIndex(current) ? current : (direction > 0 ? -1 : 0);
    return load(((start + direction) % count + count) % count);
}

void PresetManager::loadInit()
{
    processor.loadPreset(initPreset, PresetScope::everything);
    current = -1;
}

bool PresetManager::save(const juce::String& name, const juce::String& category, const juce::StringArray& tags)
{
    const auto fileName = juce::File::createLegalFileName(name.trim());
    if (fileName.isEmpty() || userRoot.createDirectory().failed())
        return false;

    juce::MemoryBlock state;
    processor.getStateInformation(state);
    auto root = juce::JSON::parse(state.toString());
    auto* object = root.getDynamicObject();
    if (object == nullptr)
        return false;
    for (const auto* local : {"midiOutput", "quantize", "interfaceScale", "controllers", "lockedPads"})
        object->removeProperty(local);
    object->setProperty("name", name.trim());
    object->setProperty("category", category.isEmpty() ? juce::String(userCategory) : category);
    juce::Array<juce::var> storedTags;
    for (const auto& tag : tags)
        storedTags.add(tag);
    object->setProperty("tags", storedTags);

    const auto file = userRoot.getChildFile(fileName + presetExtension);
    if (!file.replaceWithText(juce::JSON::toString(root, true)))
        return false;
    processor.markSaved();
    scan();
    for (std::size_t i = 0; i < entries.size(); ++i)
        if (entries[i].file == file)
            current = static_cast<int>(i);
    return true;
}

void PresetManager::setFavourite(int index, bool favourite)
{
    if (!isValidIndex(index))
        return;
    auto& entry = entries[static_cast<std::size_t>(index)];
    entry.favourite = favourite;
    if (favourite)
        favourites.addIfNotAlreadyThere(keyOf(entry));
    else
        favourites.removeString(keyOf(entry));
    if (userRoot.createDirectory().wasOk())
        favouritesFile().replaceWithText(favourites.joinIntoString("\n"));
}
}
