#include "Ui/Pages.h"

#include "BinaryData.h"

namespace ATD
{
namespace
{
constexpr int allStylesId = 1;

void setUpField(juce::TextEditor& field, const juce::String& title, const juce::String& help)
{
    field.setTitle(title);
    field.setTooltip(help);
    field.setTextToShowWhenEmpty(title, Theme::steelMid);
    field.setWantsKeyboardFocus(true);
}

juce::String asset(const char* data, int size)
{
    return juce::String::fromUTF8(data, size);
}
}

Header::Header(Processor& owner) : processor(owner)
{
    tempo.bind(owner, parameterId(GlobalParameter::tempo), "BPM");
    swing.bind(owner, parameterId(GlobalParameter::swing), "Swing");
    sync.bind(owner, parameterId(GlobalParameter::hostSync), "Sync");
    describe(name, "Init", "Current preset: open the preset browser");
    name.setTitle("Current preset");
    previous.onClick = [this] { stepPreset(-1); };
    next.onClick = [this] { stepPreset(1); };
    for (auto* button : {static_cast<juce::Button*>(&name), static_cast<juce::Button*>(&browse),
                         static_cast<juce::Button*>(&save)})
        button->onClick = [this]
        {
            if (onBrowse)
                onBrowse();
        };
    play.onClick = [this] { processor.setPlaying(true); };
    stop.onClick = [this]
    {
        if (!processor.isPlayRequested())
            processor.panic();
        processor.setPlaying(false);
    };
    about.onClick = [this]
    {
        if (onAbout)
            onAbout();
    };
    for (auto* component : std::initializer_list<juce::Component*>{
             &previous, &name, &next, &save, &browse, &play, &stop, &tempo, &swing, &sync, &meter, &about})
        addAndMakeVisible(component);
    reload();
}

void Header::stepPreset(int direction)
{
    guard(
        [this, direction]
        {
            if (processor.presets().loadNext(direction) && onPresetChanged)
                onPresetChanged();
        });
}

void Header::reload()
{
    auto& manager = processor.presets();
    const auto current = manager.currentIndex();
    name.setButtonText(current >= 0 ? manager.presets()[static_cast<std::size_t>(current)].name : "Init");
}

void Header::update(const UiSnapshot& snapshot)
{
    play.setToggleState(processor.isPlayRequested() || snapshot.playing, juce::dontSendNotification);
    meter.setLevels(snapshot.peak[0], snapshot.peak[1], snapshot.rms[0], snapshot.rms[1]);
    const auto text = "CPU " + juce::String(juce::roundToInt(snapshot.cpuLoad * 100.0f)) + "%";
    if (text != load)
    {
        load = text;
        repaint();
    }
}

void Header::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds(), *resources, Theme::Surface::header, false);
    resources->logo().drawWithin(graphics, {10.0f, 8.0f, 48.0f, 48.0f}, juce::RectanglePlacement::centred, 1.0f);
    graphics.setColour(Theme::ink);
    graphics.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    graphics.drawText("ArpeTechDrums", 66, 10, 150, 24, juce::Justification::centredLeft);
    drawCaption(graphics, "VST Pro", {66, 34, 150, 18}, juce::Justification::centredLeft);
    drawCaption(graphics, load, {1130, 40, 90, 18}, juce::Justification::centred);
}

void Header::resized()
{
    previous.setBounds(218, 16, 28, 32);
    name.setBounds(250, 16, 170, 32);
    next.setBounds(424, 16, 28, 32);
    save.setBounds(460, 16, 34, 32);
    browse.setBounds(498, 16, 34, 32);
    play.setBounds(548, 14, 40, 36);
    stop.setBounds(592, 14, 40, 36);
    tempo.setBounds(642, 18, 206, 28);
    swing.setBounds(856, 18, 180, 28);
    sync.setBounds(1042, 18, 78, 28);
    meter.setBounds(1130, 18, 90, 20);
    about.setBounds(1232, 16, 34, 32);
}

PresetBrowser::PresetBrowser(Processor& owner) : processor(owner)
{
    setUpField(search, "Search presets", "Words matched against preset names, styles and tags");
    setUpField(saveName, "Preset name", "Name of the preset to save");
    setUpField(saveCategory, "Style", "Style of the preset to save");
    setUpField(saveTags, "Tags", "Comma separated tags of the preset to save");
    describe(style, "Style filter", "Show the presets of one style");
    describe(favouritesOnly, "Favourites", "Show favourite presets only");
    describe(scope, "Load scope", "Choose what loading a preset replaces");
    scope.addItemList({"Everything", "Sound only", "Patterns only"}, 1);
    scope.setSelectedId(1, juce::dontSendNotification);
    describe(load, "Load", "Load the selected preset");
    describe(favourite, "Toggle favourite", "Add or remove the selected preset from favourites");
    describe(save, "Save", "Save the current sound and patterns as a user preset");
    describe(initialise, "Init preset", "Start from an empty preset");
    describe(close, "Close", "Return to the instrument");
    list.setModel(this);
    list.setRowHeight(24);
    list.setTitle("Presets");
    list.setTooltip("Double-click or press Return to load a preset");
    list.setWantsKeyboardFocus(true);

    search.onTextChange = [this] { applyQuery(); };
    style.onChange = [this] { applyQuery(); };
    favouritesOnly.onClick = [this] { applyQuery(); };
    load.onClick = [this] { loadRow(list.getSelectedRow()); };
    favourite.onClick = [this] { toggleFavourite(); };
    save.onClick = [this] { savePreset(); };
    initialise.onClick = [this]
    {
        guard(
            [this]
            {
                processor.presets().loadInit();
                if (onPresetChanged)
                    onPresetChanged();
            });
    };
    close.onClick = [this]
    {
        if (onClose)
            onClose();
    };
    for (auto* component : std::initializer_list<juce::Component*>{
             &search, &style, &favouritesOnly, &list, &scope, &load, &favourite, &saveName, &saveCategory, &saveTags,
             &save, &initialise, &close})
        addAndMakeVisible(component);
}

void PresetBrowser::reload()
{
    const auto selected = style.getText();
    style.clear(juce::dontSendNotification);
    style.addItem("All styles", allStylesId);
    style.addItemList(processor.presets().categories(), allStylesId + 1);
    style.setSelectedId(allStylesId, juce::dontSendNotification);
    for (int i = 0; i < style.getNumItems(); ++i)
        if (style.getItemText(i) == selected)
            style.setSelectedItemIndex(i, juce::dontSendNotification);
    applyQuery();
}

void PresetBrowser::applyQuery()
{
    PresetQuery query;
    query.text = search.getText();
    query.category = style.getSelectedId() > allStylesId ? style.getText() : juce::String{};
    query.favouritesOnly = favouritesOnly.getToggleState();
    results = processor.presets().find(query);
    list.updateContent();
    list.repaint();
}

int PresetBrowser::getNumRows()
{
    return static_cast<int>(results.size());
}

void PresetBrowser::paintListBoxItem(int row, juce::Graphics& graphics, int width, int height, bool isSelected)
{
    if (row < 0 || row >= getNumRows())
        return;
    auto& manager = processor.presets();
    const auto index = results[static_cast<std::size_t>(row)];
    const auto& info = manager.presets()[static_cast<std::size_t>(index)];
    if (isSelected)
        graphics.fillAll(Theme::bevelDark);
    const auto colour = index == manager.currentIndex() ? Theme::amber : Theme::steelLight;
    drawCaption(graphics, info.favourite ? "*" : "", {8, 0, 14, height}, juce::Justification::centred, Theme::amber);
    drawCaption(graphics, info.name, {28, 0, width / 2, height}, juce::Justification::centredLeft, colour);
    drawCaption(graphics, info.category + (info.factory ? "" : "  (user)"), {width / 2 + 40, 0, width / 2 - 60, height},
                juce::Justification::centredLeft, colour);
}

void PresetBrowser::listBoxItemDoubleClicked(int row, const juce::MouseEvent&)
{
    loadRow(row);
}

void PresetBrowser::returnKeyPressed(int row)
{
    loadRow(row);
}

void PresetBrowser::loadRow(int row)
{
    if (row < 0 || row >= getNumRows())
        return;
    const auto chosen = static_cast<PresetScope>(juce::jmax(0, scope.getSelectedId() - 1));
    const auto index = results[static_cast<std::size_t>(row)];
    guard(
        [this, index, chosen]
        {
            if (processor.presets().load(index, chosen) && onPresetChanged)
                onPresetChanged();
            list.repaint();
        });
}

void PresetBrowser::toggleFavourite()
{
    const auto row = list.getSelectedRow();
    if (row < 0 || row >= getNumRows())
        return;
    auto& manager = processor.presets();
    const auto index = results[static_cast<std::size_t>(row)];
    manager.setFavourite(index, !manager.presets()[static_cast<std::size_t>(index)].favourite);
    applyQuery();
}

void PresetBrowser::savePreset()
{
    auto tags = juce::StringArray::fromTokens(saveTags.getText(), ",", "");
    tags.trim();
    tags.removeEmptyStrings();
    const auto saved = processor.presets().save(saveName.getText(), saveCategory.getText().trim(), tags);
    status = saved ? "Preset saved" : "Enter a preset name";
    repaint();
    reload();
    if (saved && onPresetChanged)
        onPresetChanged();
}

void PresetBrowser::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds(), *resources, Theme::Surface::panel, true);
    drawCaption(graphics, "Save as user preset", {900, 250, 320, 20}, juce::Justification::centredLeft);
    drawCaption(graphics, status, {900, 430, 320, 20}, juce::Justification::centredLeft);
}

void PresetBrowser::resized()
{
    search.setBounds(40, 30, 420, 30);
    style.setBounds(472, 30, 220, 30);
    favouritesOnly.setBounds(704, 30, 130, 30);
    list.setBounds(40, 72, 820, getHeight() - 100);
    scope.setBounds(900, 72, 320, 30);
    load.setBounds(900, 114, 154, 32);
    favourite.setBounds(1066, 114, 154, 32);
    saveName.setBounds(900, 278, 320, 28);
    saveCategory.setBounds(900, 314, 320, 28);
    saveTags.setBounds(900, 350, 320, 28);
    save.setBounds(900, 390, 154, 32);
    initialise.setBounds(1066, 390, 154, 32);
    close.setBounds(1066, 30, 154, 30);
}

AboutPanel::AboutPanel()
{
    notices.setMultiLine(true, true);
    notices.setReadOnly(true);
    notices.setScrollbarsShown(true);
    notices.setTitle("License and notices");
    notices.setTooltip("License and third-party notices");
    notices.setWantsKeyboardFocus(true);
    notices.setText(asset(ATDAssets::NOTICE, ATDAssets::NOTICESize) + "\n" +
                        asset(ATDAssets::LICENSE, ATDAssets::LICENSESize),
                    false);
    describe(close, "Close", "Return to the instrument");
    close.onClick = [this]
    {
        if (onClose)
            onClose();
    };
    addAndMakeVisible(notices);
    addAndMakeVisible(close);
}

void AboutPanel::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds(), *resources, Theme::Surface::panel, true);
    resources->logo().drawWithin(graphics, {60.0f, 50.0f, 128.0f, 128.0f}, juce::RectanglePlacement::centred, 1.0f);
    graphics.setColour(Theme::ink);
    graphics.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    graphics.drawFittedText(JucePlugin_Name, 40, 200, 340, 30, juce::Justification::centredLeft, 1);
    drawCaption(graphics, "Version " JucePlugin_VersionString, {40, 240, 340, 20}, juce::Justification::centredLeft);
    drawCaption(graphics, "Copyright (c) 2026 Patrick JAILLET - MetaGLSL", {40, 264, 340, 20},
                juce::Justification::centredLeft);
    graphics.drawFittedText("ASIO is a trademark of Steinberg Media Technologies GmbH, registered in Europe and "
                            "other countries.",
                            40, 356, 360, 54, juce::Justification::topLeft, 3);
    graphics.drawFittedText("VST is a registered trademark of Steinberg Media Technologies GmbH.", 40, 416, 360, 40,
                            juce::Justification::topLeft, 2);
}

void AboutPanel::resized()
{
    notices.setBounds(420, 30, getWidth() - 460, getHeight() - 60);
    close.setBounds(40, 310, 154, 32);
}
}
