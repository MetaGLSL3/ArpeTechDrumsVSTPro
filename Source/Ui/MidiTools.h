#pragma once

#include "Ui/Controls.h"

#include <memory>

namespace ATD
{
class MidiExportButton final : public juce::TextButton
{
public:
    explicit MidiExportButton(Processor& owner);

    bool writeMidiFile(const juce::File& destination) const;

    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void clicked() override;

private:
    juce::String suggestedName() const;
    bool exportsSong() const;

    Processor& processor;
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragged{};
};

class MidiMenuButton final : public juce::TextButton, private juce::AudioProcessorListener
{
public:
    explicit MidiMenuButton(Processor& owner);
    ~MidiMenuButton() override;

    void toggleMidiOutput();
    void startLearning();
    void cancelLearning();
    void refresh();
    bool isWaitingForControl() const noexcept { return waitingForControl; }

    void clicked() override;

private:
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor* source, int index) override;

    Processor& processor;
    bool waitingForControl{};
};
}
