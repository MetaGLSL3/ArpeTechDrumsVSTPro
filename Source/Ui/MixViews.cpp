#include "Ui/MixViews.h"

namespace ATD
{
namespace
{
constexpr float meterFloor = -60.0f;
constexpr int stripWidth = 74;
constexpr int stripMargin = 8;

float meterProportion(float gain)
{
    return juce::jlimit(0.0f, 1.0f, 1.0f - juce::Decibels::gainToDecibels(gain, meterFloor) / meterFloor);
}

juce::String padName(int pad)
{
    const auto& name = Engine::padDefaults[static_cast<std::size_t>(pad)].name;
    return juce::String(name.data(), name.size());
}

struct EffectBinding
{
    GlobalParameter parameter;
    const char* caption;
    int group;
};

constexpr std::array<EffectBinding, 13> effects{{
    {GlobalParameter::delayTime, "Time", 0},
    {GlobalParameter::delayFeedback, "Feedback", 0},
    {GlobalParameter::reverbSize, "Size", 1},
    {GlobalParameter::reverbDamping, "Damping", 1},
    {GlobalParameter::rumbleAmount, "Amount", 2},
    {GlobalParameter::rumbleTone, "Tone", 2},
    {GlobalParameter::duckRelease, "Duck release", 2},
    {GlobalParameter::equaliserLow, "EQ low", 3},
    {GlobalParameter::equaliserMid, "EQ mid", 3},
    {GlobalParameter::equaliserHigh, "EQ high", 3},
    {GlobalParameter::compression, "Glue", 3},
    {GlobalParameter::saturation, "Saturation", 3},
    {GlobalParameter::master, "Volume", 3},
}};

constexpr std::array<const char*, 4> groupNames{"Delay", "Reverb", "Rumble", "Master"};
}

void Meter::setLevels(float firstPeak, float secondPeak, float firstBody, float secondBody)
{
    const std::array<float, 2> nextPeaks{meterProportion(firstPeak), meterProportion(secondPeak)};
    const std::array<float, 2> nextBodies{meterProportion(firstBody), meterProportion(secondBody)};
    if (nextPeaks == peaks && nextBodies == bodies)
        return;
    peaks = nextPeaks;
    bodies = nextBodies;
    repaint();
}

void Meter::paint(juce::Graphics& graphics)
{
    const auto bounds = getLocalBounds().toFloat();
    drawWell(graphics, bounds);
    auto area = bounds.reduced(3.0f);
    const auto thickness = (vertical ? area.getWidth() : area.getHeight()) * 0.5f;
    for (std::size_t channel = 0; channel < peaks.size(); ++channel)
    {
        const auto lane = (vertical ? area.removeFromLeft(thickness) : area.removeFromTop(thickness)).reduced(0.5f);
        const auto fill = [this, lane](float amount)
        {
            return vertical ? lane.withTop(lane.getBottom() - lane.getHeight() * amount)
                            : lane.withWidth(lane.getWidth() * amount);
        };
        graphics.setColour(Theme::green.withAlpha(0.45f));
        graphics.fillRect(fill(peaks[channel]));
        graphics.setColour(peaks[channel] > 0.99f ? Theme::magenta : Theme::green);
        graphics.fillRect(fill(bodies[channel]));
    }
}

MixerView::MixerView(Processor& owner)
{
    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        auto& strip = strips[static_cast<std::size_t>(pad)];
        strip.pan.bind(owner, parameterId(pad, PadParameter::pan), "Pan");
        strip.level.bind(owner, parameterId(pad, PadParameter::level), "Level");
        strip.mute.bind(owner, parameterId(pad, PadParameter::mute), "Mute");
        strip.solo.bind(owner, parameterId(pad, PadParameter::solo), "Solo");
        for (auto* component :
             std::initializer_list<juce::Component*>{&strip.pan, &strip.level, &strip.mute, &strip.solo, &strip.meter})
            addAndMakeVisible(component);
    }
    master.bind(owner, parameterId(GlobalParameter::master), "Master");
    addAndMakeVisible(master);
    addAndMakeVisible(masterMeter);
}

void MixerView::update(const UiSnapshot& snapshot)
{
    for (std::size_t pad = 0; pad < strips.size(); ++pad)
    {
        const auto level = snapshot.padLevels[pad];
        strips[pad].meter.setLevels(level, level, level, level);
    }
    masterMeter.setLevels(snapshot.peak[0], snapshot.peak[1], snapshot.rms[0], snapshot.rms[1]);
}

void MixerView::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds(), *resources, Theme::Surface::panel, false);
    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        const juce::Rectangle<int> area{stripMargin + pad * stripWidth, 6, stripWidth - 4, 18};
        graphics.setColour(Theme::padColour(pad));
        graphics.fillRoundedRectangle(area.toFloat(), 3.0f);
        drawCaption(graphics, padName(pad), area, juce::Justification::centred);
    }
}

void MixerView::resized()
{
    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        auto& strip = strips[static_cast<std::size_t>(pad)];
        juce::Rectangle<int> area{stripMargin + pad * stripWidth, 28, stripWidth - 4, getHeight() - 34};
        strip.pan.setBounds(area.removeFromTop(92));
        area.removeFromTop(4);
        strip.level.setBounds(area.removeFromTop(112));
        area.removeFromTop(6);
        strip.mute.setBounds(area.removeFromTop(28));
        area.removeFromTop(4);
        strip.solo.setBounds(area.removeFromTop(28));
        area.removeFromTop(8);
        strip.meter.setBounds(area.removeFromTop(16));
    }
    const auto left = stripMargin + Engine::padCount * stripWidth;
    juce::Rectangle<int> area{left, 6, getWidth() - left - stripMargin, getHeight() - 12};
    master.setBounds(area.removeFromTop(110));
    area.removeFromTop(8);
    masterMeter.setBounds(area.withSizeKeepingCentre(36, area.getHeight()));
}

EffectsView::EffectsView(Processor& owner)
{
    for (std::size_t i = 0; i < effects.size(); ++i)
    {
        controls[i].bind(owner, parameterId(effects[i].parameter), effects[i].caption);
        addAndMakeVisible(controls[i]);
    }
}

void EffectsView::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds(), *resources, Theme::Surface::panel, true);
    auto drawn = -1;
    for (std::size_t i = 0; i < effects.size(); ++i)
        if (effects[i].group != drawn)
        {
            drawn = effects[i].group;
            drawCaption(graphics, groupNames[static_cast<std::size_t>(drawn)],
                        controls[i].getBounds().translated(0, -26).withHeight(20), juce::Justification::centred);
        }
}

void EffectsView::resized()
{
    constexpr int width = 108;
    constexpr int height = 120;
    const std::array<juce::Point<int>, 4> origins{
        juce::Point<int>{40, 50}, juce::Point<int>{300, 50}, juce::Point<int>{560, 50}, juce::Point<int>{40, 214}};
    std::array<int, 4> used{};
    for (std::size_t i = 0; i < effects.size(); ++i)
    {
        const auto group = static_cast<std::size_t>(effects[i].group);
        controls[i].setBounds(origins[group].x + used[group] * width, origins[group].y, width - 8, height);
        ++used[group];
    }
}

SongView::SongView(Processor& owner) : processor(owner)
{
    songMode.bind(owner, parameterId(GlobalParameter::songMode), "Song mode");
    list.setModel(this);
    list.setRowHeight(22);
    list.setTitle("Song chain");
    list.setTooltip("Patterns played in order in song mode");
    list.setWantsKeyboardFocus(true);
    describe(pattern, "Entry pattern", "Pattern of the selected song entry");
    for (int i = 0; i < Sequencer::patternCount; ++i)
        pattern.addItem("Pattern " + juce::String::charToString(static_cast<juce::juce_wchar>('A' + i)), i + 1);
    configureBar(repeats);
    describe(repeats, "Repeats", "Times the selected entry plays");
    repeats.setRange(1, Sequencer::maximumRepeats, 1);
    repeats.setTextBoxStyle(juce::Slider::TextBoxRight, false, 90, 20);
    repeats.setTextValueSuffix(" repeats");
    describe(add, "Add", "Add an entry after the selected one");
    describe(remove, "Remove", "Remove the selected entry");
    describe(up, "Up", "Move the selected entry earlier");
    describe(down, "Down", "Move the selected entry later");
    pattern.onChange = [this] { editEntry(); };
    repeats.onValueChange = [this] { editEntry(); };
    add.onClick = [this] { addEntry(); };
    remove.onClick = [this] { removeEntry(); };
    up.onClick = [this] { moveEntry(-1); };
    down.onClick = [this] { moveEntry(1); };
    for (auto* component :
         std::initializer_list<juce::Component*>{&songMode, &list, &pattern, &repeats, &add, &remove, &up, &down})
        addAndMakeVisible(component);
    reload();
}

int SongView::getNumRows()
{
    return processor.session().sequence->song.length;
}

void SongView::paintListBoxItem(int row, juce::Graphics& graphics, int width, int height, bool isSelected)
{
    const auto& song = processor.session().sequence->song;
    if (row < 0 || row >= song.length)
        return;
    if (isSelected)
        graphics.fillAll(Theme::bevelDark);
    const auto& entry = song.entries[static_cast<std::size_t>(row)];
    const auto letter = juce::String::charToString(static_cast<juce::juce_wchar>('A' + entry.pattern));
    drawCaption(graphics, juce::String(row + 1) + ".   Pattern " + letter + "   x " + juce::String(entry.repeats),
                {10, 0, width - 20, height}, juce::Justification::centredLeft,
                isSelected ? Theme::amber : Theme::steelLight);
}

void SongView::selectedRowsChanged(int row)
{
    const auto& song = processor.session().sequence->song;
    if (row < 0 || row >= song.length)
        return;
    const auto& entry = song.entries[static_cast<std::size_t>(row)];
    pattern.setSelectedId(entry.pattern + 1, juce::dontSendNotification);
    repeats.setValue(entry.repeats, juce::dontSendNotification);
}

void SongView::editEntry()
{
    auto song = processor.session().sequence->song;
    const auto row = list.getSelectedRow();
    if (row < 0 || row >= song.length)
        return;
    song.entries[static_cast<std::size_t>(row)] = {juce::jmax(0, pattern.getSelectedId() - 1),
                                                   static_cast<int>(repeats.getValue())};
    processor.setSong(song);
    list.repaint();
}

void SongView::addEntry()
{
    auto song = processor.session().sequence->song;
    if (song.length >= Sequencer::songCapacity)
        return;
    const auto row = list.getSelectedRow() >= 0 ? list.getSelectedRow() + 1 : song.length;
    for (int i = song.length; i > row; --i)
        song.entries[static_cast<std::size_t>(i)] = song.entries[static_cast<std::size_t>(i - 1)];
    song.entries[static_cast<std::size_t>(row)] = {juce::jmax(0, pattern.getSelectedId() - 1),
                                                   static_cast<int>(repeats.getValue())};
    ++song.length;
    processor.setSong(song);
    reload();
    list.selectRow(row);
}

void SongView::removeEntry()
{
    auto song = processor.session().sequence->song;
    const auto row = list.getSelectedRow();
    if (row < 0 || row >= song.length)
        return;
    for (int i = row; i + 1 < song.length; ++i)
        song.entries[static_cast<std::size_t>(i)] = song.entries[static_cast<std::size_t>(i + 1)];
    --song.length;
    processor.setSong(song);
    reload();
    list.selectRow(juce::jmin(row, song.length - 1));
}

void SongView::moveEntry(int direction)
{
    auto song = processor.session().sequence->song;
    const auto row = list.getSelectedRow();
    const auto target = row + direction;
    if (row < 0 || row >= song.length || target < 0 || target >= song.length)
        return;
    std::swap(song.entries[static_cast<std::size_t>(row)], song.entries[static_cast<std::size_t>(target)]);
    processor.setSong(song);
    reload();
    list.selectRow(target);
}

void SongView::reload()
{
    if (pattern.getSelectedId() == 0)
        pattern.setSelectedId(1, juce::dontSendNotification);
    list.updateContent();
    list.repaint();
}

void SongView::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds(), *resources, Theme::Surface::panel, true);
}

void SongView::resized()
{
    auto area = getLocalBounds().reduced(30, 20);
    list.setBounds(area.removeFromLeft(380));
    area.removeFromLeft(30);
    auto column = area.removeFromLeft(300);
    const auto place = [&column](juce::Component& component)
    {
        component.setBounds(column.removeFromTop(28));
        column.removeFromTop(8);
    };
    place(songMode);
    place(pattern);
    place(repeats);
    place(add);
    place(remove);
    place(up);
    place(down);
}

void VisualView::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds(), *resources, Theme::Surface::dark, false);
    drawCaption(graphics, "Visual engine unavailable", getLocalBounds(), juce::Justification::centred,
                Theme::steelLight);
}
}
