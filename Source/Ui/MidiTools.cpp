#include "Ui/MidiTools.h"

namespace ATD
{
namespace
{
constexpr int dragThreshold = 6;
}

MidiExportButton::MidiExportButton(Processor& owner) : processor(owner)
{
    describe(*this, "Drag MIDI", "Drag to your DAW, or click to save the pattern (or the song in song mode)");
}

bool MidiExportButton::exportsSong() const
{
    const auto* value = processor.parameters().getRawParameterValue(parameterId(GlobalParameter::songMode));
    return value->load() > 0.5f;
}

juce::String MidiExportButton::suggestedName() const
{
    if (exportsSong())
        return "Song.mid";
    const auto* value = processor.parameters().getRawParameterValue(parameterId(GlobalParameter::pattern));
    return "Pattern " + juce::String::charToString(static_cast<juce::juce_wchar>('A' + juce::roundToInt(value->load()))) +
           ".mid";
}

bool MidiExportButton::writeMidiFile(const juce::File& destination) const
{
    const auto data = processor.exportMidi(exportsSong());
    return !data.empty() && destination.replaceWithData(data.data(), data.size());
}

void MidiExportButton::mouseDown(const juce::MouseEvent& event)
{
    dragged = false;
    juce::TextButton::mouseDown(event);
}

void MidiExportButton::mouseDrag(const juce::MouseEvent& event)
{
    juce::TextButton::mouseDrag(event);
    if (dragged || event.getDistanceFromDragStart() < dragThreshold)
        return;
    dragged = true;
    const auto folder =
        juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("ArpeTechDrumsVSTPro");
    folder.createDirectory();
    const auto file = folder.getChildFile(suggestedName());
    if (writeMidiFile(file))
        juce::DragAndDropContainer::performExternalDragDropOfFiles({file.getFullPathName()}, false, this);
}

void MidiExportButton::clicked()
{
    if (dragged)
        return;
    const auto initial =
        juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile(suggestedName());
    chooser = std::make_unique<juce::FileChooser>("Export MIDI", initial, "*.mid");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                             juce::FileBrowserComponent::warnAboutOverwriting,
                         [this](const juce::FileChooser& finished)
                         {
                             const auto destination = finished.getResult();
                             if (destination != juce::File{})
                                 writeMidiFile(destination);
                         });
}

MidiMenuButton::MidiMenuButton(Processor& owner) : processor(owner)
{
    describe(*this, "MIDI", "MIDI out and MIDI learn");
    processor.addListener(this);
}

MidiMenuButton::~MidiMenuButton()
{
    processor.removeListener(this);
}

void MidiMenuButton::toggleMidiOutput()
{
    processor.setMidiOutput(!processor.session().midiOutput);
}

void MidiMenuButton::startLearning()
{
    waitingForControl = true;
    refresh();
}

void MidiMenuButton::cancelLearning()
{
    waitingForControl = false;
    processor.cancelLearning();
    refresh();
}

void MidiMenuButton::refresh()
{
    const juce::String caption = waitingForControl ? "Move..." : processor.isLearning() ? "Send CC" : "MIDI";
    if (getButtonText() != caption)
        setButtonText(caption);
}

void MidiMenuButton::audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int index)
{
    if (!waitingForControl)
        return;
    if (auto* parameter = dynamic_cast<juce::AudioProcessorParameterWithID*>(processor.getParameters()[index]))
    {
        waitingForControl = false;
        processor.learnController(parameter->paramID);
        refresh();
    }
}

void MidiMenuButton::clicked()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    menu.addItem("Send sequencer notes to MIDI out", true, processor.session().midiOutput,
                 [this] { toggleMidiOutput(); });
    menu.addSeparator();
    if (waitingForControl || processor.isLearning())
        menu.addItem("Cancel MIDI learn", [this] { cancelLearning(); });
    else
        menu.addItem("MIDI learn: move a control, then a controller", [this] { startLearning(); });
    menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(this));
}
}
