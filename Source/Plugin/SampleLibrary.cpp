#include "Plugin/SampleLibrary.h"

#include "Core/Forge/Catalog.h"

namespace ATD
{
namespace
{
constexpr int idleWaitMilliseconds = 100;
constexpr int stopTimeoutMilliseconds = 4000;
constexpr auto contentVariable = "ATD_CONTENT_DIR";

juce::String toString(std::string_view text)
{
    return juce::String::fromUTF8(text.data(), static_cast<int>(text.size()));
}

const std::map<juce::String, juce::String>& factoryFiles()
{
    static const auto files = []
    {
        std::map<juce::String, juce::String> result;
        for (const auto& spec : Forge::buildCatalog())
            result[juce::String{Forge::soundId(spec)}] = toString(Forge::categoryInfo(spec.category).folder) + "/" +
                                                         juce::String{Forge::soundFileName(spec)};
        return result;
    }();
    return files;
}
}

SampleLibrary::SampleLibrary() : juce::Thread("ATD sample loader"), contentDirectory(defaultContentDirectory())
{
    formats.registerBasicFormats();
}

SampleLibrary::~SampleLibrary()
{
    stopThread(stopTimeoutMilliseconds);
}

juce::File SampleLibrary::defaultContentDirectory()
{
    const auto custom = juce::SystemStats::getEnvironmentVariable(contentVariable, {});
    if (juce::File::isAbsolutePath(custom))
        return juce::File{custom};
    return juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory)
        .getChildFile("MetaGLSL")
        .getChildFile(JucePlugin_Name)
        .getChildFile("Samples");
}

void SampleLibrary::setContentDirectory(const juce::File& directory)
{
    const juce::ScopedLock lock{requestLock};
    contentDirectory = directory;
    ++requestedGeneration;
}

juce::File SampleLibrary::contentRoot() const
{
    const juce::ScopedLock lock{requestLock};
    return contentDirectory;
}

juce::File SampleLibrary::resolve(const juce::String& reference) const
{
    if (reference.isEmpty())
        return {};
    if (juce::File::isAbsolutePath(reference))
        return juce::File{reference};
    const auto found = factoryFiles().find(reference);
    return found == factoryFiles().end() ? juce::File{} : contentDirectory.getChildFile(found->second);
}

void SampleLibrary::request(const PadSources& sources)
{
    {
        const juce::ScopedLock lock{requestLock};
        requested = sources;
        ++requestedGeneration;
    }
    notify();
}

void SampleLibrary::start()
{
    if (!isThreadRunning())
        startThread();
    notify();
}

bool SampleLibrary::waitUntilIdle(int timeoutMilliseconds) const
{
    const auto deadline = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(timeoutMilliseconds);
    while (loadedGeneration.load() != requestedGeneration.load())
    {
        if (juce::Time::getMillisecondCounter() > deadline)
            return false;
        juce::Thread::sleep(1);
    }
    return true;
}

void SampleLibrary::run()
{
    while (!threadShouldExit())
    {
        const auto generation = requestedGeneration.load();
        if (generation != loadedGeneration.load())
        {
            PadSources sources;
            juce::File directory;
            {
                const juce::ScopedLock lock{requestLock};
                sources = requested;
                directory = contentDirectory;
            }
            mailbox.publish(load(sources, directory));
            loadedGeneration = generation;
            continue;
        }
        mailbox.collect();
        wait(idleWaitMilliseconds);
    }
}

std::unique_ptr<Kit> SampleLibrary::load(const PadSources& sources, const juce::File& directory)
{
    auto kit = std::make_unique<Kit>();
    std::uint32_t absent = 0;
    for (std::size_t pad = 0; pad < sources.size(); ++pad)
        for (std::size_t layer = 0; layer < sources[pad].size(); ++layer)
        {
            const auto& source = sources[pad][layer];
            if (source.sample.isEmpty())
                continue;
            auto file = juce::File{};
            if (juce::File::isAbsolutePath(source.sample))
                file = juce::File{source.sample};
            else if (const auto found = factoryFiles().find(source.sample); found != factoryFiles().end())
                file = directory.getChildFile(found->second);

            auto& slot = kit->pads[pad][layer];
            slot = {read(file), source.gain, source.tuneSemitones};
            if (slot.sample == nullptr)
                absent |= 1U << pad;
        }
    missing = absent;
    std::erase_if(cache, [](const auto& entry) { return entry.second.expired(); });
    return kit;
}

std::shared_ptr<const Engine::Sample> SampleLibrary::read(const juce::File& file)
{
    if (!file.existsAsFile())
        return nullptr;
    const auto key = file.getFullPathName();
    if (auto cached = cache[key].lock())
        return cached;

    const std::unique_ptr<juce::AudioFormatReader> reader{formats.createReaderFor(file)};
    if (reader == nullptr || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0 ||
        static_cast<double>(reader->lengthInSamples) > maximumUserSeconds * reader->sampleRate)
        return nullptr;

    const auto length = static_cast<int>(reader->lengthInSamples);
    const auto channels = reader->numChannels > 1 ? 2 : 1;
    juce::AudioBuffer<float> buffer(channels, length);
    if (!reader->read(&buffer, 0, length, 0, true, channels > 1))
        return nullptr;

    auto sample = std::make_shared<Engine::Sample>();
    sample->sampleRate = static_cast<float>(reader->sampleRate);
    sample->left.assign(buffer.getReadPointer(0), buffer.getReadPointer(0) + length);
    if (channels > 1)
        sample->right.assign(buffer.getReadPointer(1), buffer.getReadPointer(1) + length);
    cache[key] = sample;
    return sample;
}
}
