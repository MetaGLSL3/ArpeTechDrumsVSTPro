#pragma once

#include "Core/Engine/Mixer.h"
#include "Core/Sequencer/MidiClock.h"
#include "Core/Sequencer/Sequencer.h"
#include "Plugin/EditCommand.h"
#include "Plugin/Parameters.h"
#include "Plugin/Session.h"
#include "Plugin/TripleBuffer.h"
#include "Plugin/UiSnapshot.h"

#include <deque>

namespace ATD
{
class PresetManager;

class Processor final : public juce::AudioProcessor, private juce::Timer
{
public:
    Processor();
    ~Processor() override;

    void prepareToPlay(double sampleRate, int maximumBlockSize) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destination) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& parameters() noexcept { return state; }
    SampleLibrary& library() noexcept { return samples; }
    const Session& session() const noexcept { return model; }

    bool loadPreset(const juce::String& json, PresetScope scope);
    PresetManager& presets();
    void usePresetDirectories(const juce::File& factory, const juce::File& user);
    void setKit(const PadSources& pads);
    void setPadLock(int pad, bool locked) noexcept;
    void setInterfaceScale(double scale) noexcept { model.interfaceScale = scale; }
    bool isPlayRequested() const noexcept { return playRequested.load(); }
    std::uint32_t contentRevision() const noexcept { return revision.load(); }
    void setPattern(int index, const Sequencer::Pattern& pattern);
    void setSong(const Sequencer::Song& song);
    void edit(const EditCommand& command);
    bool previewPad(int pad, float velocity) noexcept;
    bool flushEdits() noexcept;
    bool readSnapshot(UiSnapshot& snapshot) noexcept { return snapshots.read(snapshot); }
    void setPadSample(int pad, int layer, const LayerSource& source);
    void setMidiOutput(bool enabled);
    void setPlaying(bool shouldPlay) noexcept { playRequested = shouldPlay; }
    void panic() noexcept { panicRequested = true; }
    void stopSequencing() noexcept { sequencingStopped = true; }
    void setClockOutput(bool enabled) noexcept { clockOutput = enabled; }
    void setClockInput(bool enabled) noexcept { clockInput = enabled; }
    bool sendsClock() const noexcept { return clockOutput.load(); }
    bool followsClock() const noexcept { return clockInput.load(); }
    juce::String fingerprint() const;
    bool hasUnsavedChanges() const { return fingerprint() != savedFingerprint; }
    void markSaved() { savedFingerprint = fingerprint(); }
    void markUnsaved() { savedFingerprint.clear(); }
    void setConfirmsDiscard(bool enabled) noexcept { confirmsDiscard = enabled; }
    bool needsDiscardConfirmation() const { return confirmsDiscard && hasUnsavedChanges(); }
    void learnController(const juce::String& parameter);
    void applyPendingControllers();
    bool isLearning() const noexcept { return learningParameter.load() >= 0; }
    void cancelLearning() noexcept { learningParameter = -1; }
    std::vector<std::uint8_t> exportMidi(bool wholeSong) const;
    int activeVoiceCount() const noexcept { return voiceCount.load(); }
    int playingPattern() const noexcept { return shownPattern.load(); }

private:
    static constexpr int chunkSize = 256;
    static constexpr std::size_t eventCapacity = 2048;
    static constexpr int controllerQueueSize = 256;

    struct ControllerChange
    {
        int parameter;
        float value;
    };

    static BusesProperties makeBuses();

    void timerCallback() override;
    void publishSequence();
    void publishControllers();
    void receiveContent(int sampleCount) noexcept;
    std::size_t receiveEdits() noexcept;
    void publishSnapshot(const juce::AudioBuffer<float>& buffer, juce::int64 startTicks) noexcept;
    void updateEngine() noexcept;
    void updateTransport() noexcept;
    bool followClock(const juce::MidiBuffer& input, int sampleCount) noexcept;
    void sendClock(int start, int count) noexcept;
    void changePattern(int index) noexcept;
    void processChunk(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& input, int start, int count,
                      std::size_t previews) noexcept;
    std::size_t gatherEvents(const juce::MidiBuffer& input, int start, int count, std::size_t total) noexcept;
    void handleController(int controller, int value) noexcept;
    void sendNotes(int sequenced, int start, int count) noexcept;
    void releaseSentNotes(int offset) noexcept;
    Sequencer::Settings sequencerSettings() const noexcept;

    juce::AudioProcessorValueTreeState state;
    ParameterValues values;
    Session model;
    SampleLibrary samples;
    Mailbox<SequenceData> sequences;
    CommandQueue commands;
    std::unique_ptr<PresetManager> presetManager;
    std::atomic<std::uint32_t> revision{0};
    std::deque<EditCommand> unsentEdits;
    std::uint32_t generation{};
    TripleBuffer<UiSnapshot> snapshots;
    UiSnapshot meters;

    std::unique_ptr<SequenceData> sequence;
    std::unique_ptr<SequenceData> oldSequence;
    std::unique_ptr<Kit> kit;
    std::unique_ptr<Kit> oldKit;
    int oldKitCountdown{};

    Engine::VoiceEngine voices;
    Engine::Mixer mixer;
    Sequencer::Sequencer sequencer;
    Sequencer::Clock clock;

    std::array<std::array<std::array<float, chunkSize>, 2>, Engine::padCount> padAudio{};
    std::array<Sequencer::Event, eventCapacity> sequencedEvents{};
    std::array<Engine::TriggerEvent, eventCapacity> triggers{};
    std::array<int, Engine::padCount> noteSamplesLeft{};
    juce::MidiBuffer outgoing;

    bool running{};
    bool sequencingStopped{};
    bool clockSending{};
    bool clockFollowing{};
    Sequencer::ClockGenerator clockGenerator;
    Sequencer::ClockFollower clockFollower;
    std::int64_t receivedSamples{};
    std::atomic<bool> clockOutput{false};
    std::atomic<bool> clockInput{false};
    juce::String savedFingerprint;
    bool confirmsDiscard{};
    int lastPatternParameter{-1};
    std::atomic<bool> playRequested{false};
    std::atomic<bool> panicRequested{false};
    std::atomic<bool> releaseNotesRequested{false};
    std::atomic<bool> midiOutputEnabled{false};
    std::atomic<int> quantizeMode{2};
    std::atomic<int> voiceCount{0};
    std::atomic<int> shownPattern{0};

    std::array<std::atomic<int>, controllerCount> controllerTargets{};
    std::atomic<int> learningParameter{-1};
    std::atomic<int> learnedController{-1};
    std::atomic<int> learnedParameter{-1};
    juce::AbstractFifo controllerFifo{controllerQueueSize};
    std::array<ControllerChange, controllerQueueSize> controllerQueue{};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};
}
