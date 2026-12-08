#include "Standalone/StandalonePanel.h"

namespace ATD
{
namespace
{
constexpr int settingsWidth = 520;
constexpr int settingsHeight = 640;
constexpr std::array<int, 3> exportRates{44100, 48000, 96000};

struct ExportChoice
{
    const char* name;
    bool wholeSong;
    bool stems;
};

constexpr std::array<ExportChoice, 4> exportChoices{{{"Pattern loop, full mix", false, false},
                                                     {"Pattern loop, stems", false, true},
                                                     {"Song, full mix", true, false},
                                                     {"Song, stems", true, true}}};
}

StandalonePanel::StandalonePanel(DeviceHost& owner) : host(owner)
{
    instrumentEditor = std::make_unique<Editor>(host.processor());
    describe(tap, "Tap tempo", "Click repeatedly on the beat to set the tempo");
    describe(setup, "Audio and MIDI", "Choose the audio driver, buffer size, outputs and MIDI devices");
    describe(clockIn, "Clock in", "Follow the MIDI clock received from an input");
    describe(clockOut, "Clock out", "Send MIDI clock to the selected MIDI output");
    describe(exportButton, "Export audio", "Render the pattern or the song to WAV files");
    tap.onClick = [this] { tapAt(juce::Time::getMillisecondCounterHiRes()); };
    setup.onClick = [this] { showSettings(); };
    exportButton.onClick = [this] { showExportMenu(); };
    clockIn.setToggleState(host.processor().followsClock(), juce::dontSendNotification);
    clockOut.setToggleState(host.processor().sendsClock(), juce::dontSendNotification);
    clockIn.onClick = [this] { host.processor().setClockInput(clockIn.getToggleState()); };
    clockOut.onClick = [this] { host.processor().setClockOutput(clockOut.getToggleState()); };

    addAndMakeVisible(*instrumentEditor);
    for (auto* component : std::initializer_list<juce::Component*>{&tap, &setup, &clockIn, &clockOut, &exportButton})
    {
        addAndMakeVisible(component);
        component->setLookAndFeel(&look);
    }
    setSize(instrumentEditor->getWidth(), instrumentEditor->getHeight() + toolbarHeight);
}

StandalonePanel::~StandalonePanel()
{
    for (auto* component : std::initializer_list<juce::Component*>{&tap, &setup, &clockIn, &clockOut, &exportButton})
        component->setLookAndFeel(nullptr);
}

void StandalonePanel::tapAt(double milliseconds)
{
    if (const auto bpm = tempo.tap(milliseconds))
        if (auto* parameter = host.processor().parameters().getParameter(parameterId(GlobalParameter::tempo)))
            parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(*bpm)));
}

void StandalonePanel::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds().removeFromTop(toolbarHeight), *resources, Theme::Surface::header, false);
}

void StandalonePanel::resized()
{
    auto toolbar = getLocalBounds().removeFromTop(toolbarHeight).reduced(8, 4);
    const auto place = [&toolbar](juce::Component& component, int width)
    {
        component.setBounds(toolbar.removeFromLeft(width));
        toolbar.removeFromLeft(6);
    };
    place(tap, 100);
    place(setup, 130);
    place(clockIn, 100);
    place(clockOut, 100);
    place(exportButton, 120);
    instrumentEditor->setTopLeftPosition(0, toolbarHeight);
}

void StandalonePanel::childBoundsChanged(juce::Component* child)
{
    if (child == instrumentEditor.get())
        setSize(instrumentEditor->getWidth(), instrumentEditor->getHeight() + toolbarHeight);
}

bool StandalonePanel::keyPressed(const juce::KeyPress& key)
{
    return instrumentEditor->keyPressed(key);
}

void StandalonePanel::showSettings()
{
    auto selector = std::make_unique<juce::AudioDeviceSelectorComponent>(
        host.devices(), 0, 0, 2, standaloneOutputChannels, true, true, true, false);
    selector->setSize(settingsWidth, settingsHeight);
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned(selector.release());
    options.dialogTitle = "Audio and MIDI";
    options.dialogBackgroundColour = Theme::well;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.launchAsync();
}

void StandalonePanel::showExportMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&look);
    for (const auto& choice : exportChoices)
    {
        juce::PopupMenu rates;
        for (const auto rate : exportRates)
        {
            const ExportSettings settings{static_cast<double>(rate), choice.wholeSong, choice.stems};
            rates.addItem(juce::String(rate) + " Hz, 24-bit", [this, settings] { chooseExport(settings); });
        }
        menu.addSubMenu(choice.name, rates);
    }
    menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(exportButton));
}

void StandalonePanel::chooseExport(const ExportSettings& settings)
{
    const auto initial = juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("Export.wav");
    chooser = std::make_unique<juce::FileChooser>("Export audio", initial, "*.wav");
    chooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
            juce::FileBrowserComponent::warnAboutOverwriting,
        [this, settings](const juce::FileChooser& finished)
        {
            const auto destination = finished.getResult();
            if (destination == juce::File{})
                return;
            juce::MouseCursor::showWaitCursor();
            const auto written = exportAudio(host.processor(), settings, destination);
            juce::MouseCursor::hideWaitCursor();
            const auto message = written.empty() ? juce::String("Nothing was exported")
                                                 : juce::String(static_cast<int>(written.size())) + " file(s) written";
            juce::AlertWindow::showAsync(juce::MessageBoxOptions{}
                                             .withTitle("Export audio")
                                             .withMessage(message)
                                             .withButton("OK", 0)
                                             .withAssociatedComponent(this),
                                         nullptr);
        });
}
}
