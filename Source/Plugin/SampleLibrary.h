#pragma once

#include "Core/Engine/Pad.h"
#include "Plugin/Mailbox.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <map>

namespace ATD
{
struct LayerSource
{
    juce::String sample;
    float gain{1.0f};
    float tuneSemitones{};
};

using PadSources = std::array<std::array<LayerSource, Engine::layerCount>, Engine::padCount>;

struct Kit
{
    struct Slot
    {
        std::shared_ptr<const Engine::Sample> sample;
        float gain{1.0f};
        float tuneSemitones{};
    };

    std::array<std::array<Slot, Engine::layerCount>, Engine::padCount> pads;
};

class SampleLibrary final : private juce::Thread
{
public:
    static constexpr double maximumUserSeconds = 30.0;

    SampleLibrary();
    ~SampleLibrary() override;

    static juce::File defaultContentDirectory();

    void setContentDirectory(const juce::File& directory);
    juce::File contentRoot() const;
    juce::File resolve(const juce::String& reference) const;
    void request(const PadSources& sources);
    void start();
    bool waitUntilIdle(int timeoutMilliseconds) const;
    std::uint32_t missingPads() const noexcept { return missing.load(); }
    Mailbox<Kit>& kits() noexcept { return mailbox; }

private:
    void run() override;
    std::unique_ptr<Kit> load(const PadSources& sources, const juce::File& directory);
    std::shared_ptr<const Engine::Sample> read(const juce::File& file);

    juce::AudioFormatManager formats;
    mutable juce::CriticalSection requestLock;
    PadSources requested;
    juce::File contentDirectory;
    std::atomic<int> requestedGeneration{0};
    std::atomic<int> loadedGeneration{0};
    std::atomic<std::uint32_t> missing{0};
    std::map<juce::String, std::weak_ptr<const Engine::Sample>> cache;
    Mailbox<Kit> mailbox;
};
}
