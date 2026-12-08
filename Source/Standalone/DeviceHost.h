#pragma once

#include "Plugin/Processor.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace ATD
{
inline constexpr int standaloneOutputChannels = 2 * Engine::busCount;

class OrderedDeviceManager final : public juce::AudioDeviceManager
{
public:
    void createAudioDeviceTypes(juce::OwnedArray<juce::AudioIODeviceType>& types) override;
};

class MidiSender final : private juce::Thread
{
public:
    MidiSender();
    ~MidiSender() override;

    void start(juce::MidiOutput* target);
    void stop();
    void queue(const juce::MidiBuffer& messages, double sampleRate) noexcept;

private:
    struct Pending
    {
        std::array<std::uint8_t, 3> data{};
        int size{};
        double due{};
    };

    static constexpr int capacity = 2048;

    void run() override;
    void silence();

    juce::MidiOutput* output{};
    juce::AbstractFifo fifo{capacity};
    std::array<Pending, capacity> pending{};
};

class DeviceHost final : private juce::AudioIODeviceCallback,
                         private juce::MidiInputCallback,
                         private juce::ChangeListener,
                         private juce::AsyncUpdater
{
public:
    DeviceHost();
    ~DeviceHost() override;

    void open(const juce::XmlElement* savedDevices);
    void close();
    void restore(juce::PropertiesFile& settings);
    void store(juce::PropertiesFile& settings);
    void prepare(double sampleRate, int blockSize, int outputPairs);

    Processor& processor() noexcept { return *instrument; }
    juce::AudioDeviceManager& devices() noexcept { return manager; }

    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceIOCallbackWithContext(const float* const* inputs, int inputCount, float* const* outputs,
                                          int outputCount, int sampleCount,
                                          const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceStopped() override;
    void audioDeviceError(const juce::String& message) override;

private:
    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message) override;
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;
    void handleAsyncUpdate() override;
    void fallBackToWindowsAudio();

    std::unique_ptr<Processor> instrument;
    OrderedDeviceManager manager;
    juce::MidiMessageCollector collector;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buffer;
    MidiSender sender;
    double rate{48000.0};
    bool opened{};
};
}
