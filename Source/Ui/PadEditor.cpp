#include "Ui/PadEditor.h"

#include "Core/Forge/Catalog.h"
#include "Plugin/PresetManager.h"

namespace ATD
{
namespace
{
constexpr int waveformColumns = 400;
constexpr int searchResultLimit = 100;
constexpr int margin = 24;
constexpr float auditionVelocity = 0.9f;

struct Binding
{
    PadParameter parameter;
    const char* caption;
};

const std::array<std::vector<Binding>, PadEditor::tabCount> bindings{{
    {{PadParameter::tune, "Tune"}, {PadParameter::fine, "Fine"}, {PadParameter::start, "Start"},
     {PadParameter::reverse, "Reverse"}, {PadParameter::velocity, "Velocity"}, {PadParameter::choke, "Choke"}},
    {{PadParameter::attack, "Attack"}, {PadParameter::hold, "Hold"}, {PadParameter::decay, "Decay"},
     {PadParameter::level, "Level"}, {PadParameter::pan, "Pan"}},
    {{PadParameter::filterType, "Type"}, {PadParameter::cutoff, "Cutoff"}, {PadParameter::resonance, "Resonance"},
     {PadParameter::drive, "Drive"}, {PadParameter::crush, "Crush"}},
    {{PadParameter::delaySend, "Delay"}, {PadParameter::reverbSend, "Reverb"}, {PadParameter::rumbleSend, "Rumble"},
     {PadParameter::duck, "Duck"}, {PadParameter::output, "Output"}, {PadParameter::mute, "Mute"},
     {PadParameter::solo, "Solo"}},
}};

const std::array<const char*, PadEditor::tabCount> tabNames{"Sample", "Envelope", "Filter", "Sends"};

juce::String text(std::string_view view)
{
    return juce::String(view.data(), view.size());
}
}

void Waveform::show(const juce::File& file, juce::Colour colour)
{
    if (file == shown && colour == tint)
        return;
    shown = file;
    tint = colour;
    peaks.clear();

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader{
        file.existsAsFile() ? formats.createReaderFor(file) : nullptr};
    if (reader != nullptr && reader->lengthInSamples > 0 &&
        static_cast<double>(reader->lengthInSamples) <= SampleLibrary::maximumUserSeconds * reader->sampleRate)
    {
        const auto length = static_cast<int>(reader->lengthInSamples);
        juce::AudioBuffer<float> buffer(1, length);
        reader->read(&buffer, 0, length, 0, true, false);
        for (int column = 0; column < waveformColumns; ++column)
        {
            const auto start = static_cast<int>(static_cast<juce::int64>(column) * length / waveformColumns);
            const auto end = static_cast<int>(static_cast<juce::int64>(column + 1) * length / waveformColumns);
            peaks.push_back(buffer.getMagnitude(start, juce::jmax(1, juce::jmin(end, length) - start)));
        }
    }
    repaint();
}

void Waveform::paint(juce::Graphics& graphics)
{
    const auto bounds = getLocalBounds().toFloat();
    drawWell(graphics, bounds);
    if (peaks.empty())
    {
        drawCaption(graphics, "No sample", getLocalBounds(), juce::Justification::centred, Theme::steelLight);
        return;
    }
    const auto area = bounds.reduced(4.0f);
    const auto step = area.getWidth() / static_cast<float>(peaks.size());
    graphics.setColour(tint);
    for (std::size_t i = 0; i < peaks.size(); ++i)
    {
        const auto height = juce::jmax(1.0f, peaks[i] * area.getHeight());
        graphics.fillRect(area.getX() + static_cast<float>(i) * step, area.getCentreY() - height * 0.5f,
                          juce::jmax(1.0f, step), height);
    }
}

PadEditor::PadEditor(Processor& owner) : processor(owner)
{
    for (auto* component : std::initializer_list<juce::Component*>{&waveform, &category, &family, &sound, &search,
                                                                   &previous, &next, &audition, &browse, &randomise,
                                                                   &lock, &smart})
        addAndMakeVisible(component);

    describe(category, "Sound category", "Choose one of the 12 sound categories");
    describe(family, "Sound family", "Choose one of the 10 families of this category");
    describe(sound, "Sound", "Choose the sound of the selected pad");
    for (int i = 0; i < Forge::categoryCount; ++i)
        category.addItem(text(Forge::categoryInfo(static_cast<Forge::Category>(i)).folder), i + 1);
    category.onChange = [this]
    {
        fillFamilies();
        family.setSelectedId(1, juce::dontSendNotification);
        fillSounds();
    };
    family.onChange = [this] { fillSounds(); };
    sound.onChange = [this]
    {
        const auto index = sound.getSelectedId() - 1;
        if (index >= 0)
            load(soundCatalogue()[static_cast<std::size_t>(index)].id);
    };

    search.setTitle("Search sounds");
    search.setTooltip("Type part of a sound name, then press Return to load the first match");
    search.setTextToShowWhenEmpty("Search sounds", Theme::steelMid);
    search.onTextChange = [this] { fillSounds(); };
    search.onReturnKey = [this]
    {
        if (sound.getNumItems() > 0)
            sound.setSelectedItemIndex(0, juce::sendNotificationSync);
    };

    previous.onClick = [this] { step(-1); };
    next.onClick = [this] { step(1); };
    audition.onClick = [this] { processor.previewPad(pad, auditionVelocity); };
    browse.onClick = [this] { chooseFile(); };
    randomise.onClick = [this] { randomiseSound(); };
    describe(lock, "Lock", "Keep this pad when Smart Kit changes the kit");
    lock.onClick = [this] { processor.setPadLock(pad, lock.getToggleState()); };
    describe(smart, "Smart Kit", "Randomise all unlocked pads within the current style, tuned to the kick");
    smart.onClick = [this] { runSmartKit(); };

    for (int i = 0; i < tabCount; ++i)
    {
        auto& button = tabs[static_cast<std::size_t>(i)];
        describe(button, tabNames[static_cast<std::size_t>(i)],
                 juce::String(tabNames[static_cast<std::size_t>(i)]) + " settings of the selected pad");
        button.onClick = [this, i] { selectTab(i); };
        addAndMakeVisible(button);
        for (std::size_t control = 0; control < bindings[static_cast<std::size_t>(i)].size(); ++control)
        {
            auto& page = pages[static_cast<std::size_t>(i)];
            page.push_back(std::make_unique<ParameterControl>());
            addChildComponent(*page.back());
        }
    }
    selectPad(0);
    selectTab(0);
}

void PadEditor::selectPad(int number)
{
    pad = juce::jlimit(0, Engine::padCount - 1, number);
    for (std::size_t i = 0; i < pages.size(); ++i)
        for (std::size_t control = 0; control < pages[i].size(); ++control)
        {
            const auto& binding = bindings[i][control];
            pages[i][control]->bind(processor, parameterId(pad, binding.parameter), binding.caption);
        }
    sendLookAndFeelChange();
    search.setText({}, false);
    shownReference = "\n";
    reload();
}

void PadEditor::selectTab(int number)
{
    tab = juce::jlimit(0, tabCount - 1, number);
    for (int i = 0; i < tabCount; ++i)
    {
        tabs[static_cast<std::size_t>(i)].setToggleState(i == tab, juce::dontSendNotification);
        for (auto& control : pages[static_cast<std::size_t>(i)])
            control->setVisible(i == tab);
    }
}

juce::String PadEditor::currentReference() const
{
    return processor.session().pads[static_cast<std::size_t>(pad)][0].sample;
}

void PadEditor::reload()
{
    lock.setToggleState((processor.session().lockedPads & (1U << static_cast<unsigned>(pad))) != 0,
                        juce::dontSendNotification);
    const auto reference = currentReference();
    if (reference == shownReference)
        return;
    shownReference = reference;
    waveform.show(processor.library().resolve(reference), Theme::padColour(pad));

    const auto* entry = findSound(reference);
    const auto shownCategory =
        entry != nullptr ? entry->category : static_cast<int>(Engine::padDefaults[static_cast<std::size_t>(pad)].category);
    category.setSelectedId(shownCategory + 1, juce::dontSendNotification);
    fillFamilies();
    family.setSelectedId(entry != nullptr ? entry->family + 1 : 1, juce::dontSendNotification);
    fillSounds();
    if (entry == nullptr)
        sound.setText(juce::File::isAbsolutePath(reference) ? juce::File{reference}.getFileNameWithoutExtension()
                                                            : reference,
                      juce::dontSendNotification);
    repaint();
}

void PadEditor::fillFamilies()
{
    const auto index = juce::jmax(0, category.getSelectedId() - 1);
    const auto& info = Forge::categoryInfo(static_cast<Forge::Category>(index));
    family.clear(juce::dontSendNotification);
    for (int i = 0; i < Forge::familyCount; ++i)
        family.addItem(text(info.families[static_cast<std::size_t>(i)]), i + 1);
}

void PadEditor::fillSounds()
{
    sound.clear(juce::dontSendNotification);
    const auto query = search.getText().trim();
    const auto wantedCategory = category.getSelectedId() - 1;
    const auto wantedFamily = family.getSelectedId() - 1;
    const auto reference = currentReference();
    const auto& catalogue = soundCatalogue();
    auto count = 0;
    for (std::size_t i = 0; i < catalogue.size() && count < searchResultLimit; ++i)
    {
        const auto& entry = catalogue[i];
        const auto matches = query.isEmpty() ? entry.category == wantedCategory && entry.family == wantedFamily
                                             : entry.name.containsIgnoreCase(query);
        if (!matches)
            continue;
        sound.addItem(entry.name, static_cast<int>(i) + 1);
        ++count;
        if (entry.id == reference)
            sound.setSelectedId(static_cast<int>(i) + 1, juce::dontSendNotification);
    }
}

void PadEditor::load(const juce::String& reference)
{
    auto source = processor.session().pads[static_cast<std::size_t>(pad)][0];
    source.sample = reference;
    processor.setPadSample(pad, 0, source);
    reload();
}

void PadEditor::step(int direction)
{
    const auto& catalogue = soundCatalogue();
    const auto* entry = findSound(currentReference());
    const auto count = static_cast<int>(catalogue.size());
    const auto start = entry != nullptr
                           ? static_cast<int>(entry - catalogue.data())
                           : static_cast<int>(Engine::padDefaults[static_cast<std::size_t>(pad)].category) *
                                 Forge::soundsPerCategory;
    load(catalogue[static_cast<std::size_t>(((start + direction) % count + count) % count)].id);
    processor.previewPad(pad, auditionVelocity);
}

std::uint64_t PadEditor::nextSeed()
{
    return static_cast<std::uint64_t>(random.nextInt64());
}

void PadEditor::randomiseSound()
{
    const auto index = static_cast<int>(Engine::padDefaults[static_cast<std::size_t>(pad)].category);
    load(randomSoundInCategory(index, nextSeed()));
    processor.previewPad(pad, auditionVelocity);
}

void PadEditor::runSmartKit()
{
    auto& manager = processor.presets();
    const auto current = manager.currentIndex();
    std::vector<PadSources> styleKits;
    if (current >= 0)
        styleKits = manager.kitsOfCategory(manager.presets()[static_cast<std::size_t>(current)].category);

    const auto kit = smartKit(processor.session().pads, processor.session().lockedPads, styleKits, nextSeed());
    processor.setKit(kit);

    auto subTune = 0.0f;
    const auto kickTune =
        processor.parameters().getRawParameterValue(parameterId(0, PadParameter::tune))->load();
    const auto subLocked = (processor.session().lockedPads & (1U << 4U)) != 0;
    if (!subLocked && subTuneForKick(kit, kickTune, subTune))
        if (auto* parameter = processor.parameters().getParameter(parameterId(4, PadParameter::tune)))
            parameter->setValueNotifyingHost(parameter->convertTo0to1(subTune));
    reload();
}

void PadEditor::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser>("Load a sample", juce::File{}, "*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& finished)
                         {
                             const auto file = finished.getResult();
                             if (file.existsAsFile())
                                 load(file.getFullPathName());
                         });
}

void PadEditor::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds(), *resources, Theme::Surface::panel, true);
}

void PadEditor::resized()
{
    auto area = getLocalBounds().reduced(margin, 18);
    waveform.setBounds(area.removeFromTop(96));
    area.removeFromTop(8);

    auto pickers = area.removeFromTop(28);
    category.setBounds(pickers.removeFromLeft(140));
    pickers.removeFromLeft(6);
    family.setBounds(pickers.removeFromLeft(150));
    pickers.removeFromLeft(6);
    sound.setBounds(pickers.removeFromLeft(230));
    pickers.removeFromLeft(6);
    search.setBounds(pickers);
    area.removeFromTop(6);

    auto actions = area.removeFromTop(30);
    for (auto* button : {&previous, &next, &audition, &browse, &randomise})
    {
        button->setBounds(actions.removeFromLeft(34));
        actions.removeFromLeft(4);
    }
    actions.removeFromLeft(8);
    lock.setBounds(actions.removeFromLeft(80));
    actions.removeFromLeft(8);
    smart.setBounds(actions.removeFromLeft(110));
    area.removeFromTop(10);

    auto tabRow = area.removeFromTop(28);
    for (auto& button : tabs)
    {
        button.setBounds(tabRow.removeFromLeft(110));
        tabRow.removeFromLeft(4);
    }
    area.removeFromTop(8);

    for (auto& page : pages)
    {
        auto row = area;
        for (auto& control : page)
        {
            control->setBounds(row.removeFromLeft(104));
            row.removeFromLeft(8);
        }
    }
}
}
