#include "Plugin/Exporter.h"

#include "Core/Sequencer/Sequencer.h"

namespace ATD
{
namespace
{
constexpr int renderBlock = 512;
constexpr int bitsPerSample = 24;
constexpr double songTailSeconds = 3.0;
constexpr double maximumSeconds = 1200.0;
constexpr int loadTimeoutMilliseconds = 60000;
constexpr float silence = 1.0e-6f;

float plainValue(Processor& processor, GlobalParameter parameter)
{
    return processor.parameters().getRawParameterValue(parameterId(parameter))->load();
}

void setValue(Processor& processor, GlobalParameter parameter, float value)
{
    auto* target = processor.parameters().getParameter(parameterId(parameter));
    target->setValueNotifyingHost(target->convertTo0to1(value));
}

double renderQuarters(Processor& processor, bool wholeSong)
{
    const auto& sequence = *processor.session().sequence;
    if (!wholeSong)
    {
        const auto index = juce::jlimit(0, Sequencer::patternCount - 1,
                                        juce::roundToInt(plainValue(processor, GlobalParameter::pattern)));
        return Sequencer::patternQuarters(sequence.bank[static_cast<std::size_t>(index)]);
    }
    auto total = 0.0;
    for (int i = 0; i < sequence.song.length; ++i)
    {
        const auto& entry = sequence.song.entries[static_cast<std::size_t>(i)];
        total += Sequencer::patternQuarters(sequence.bank[static_cast<std::size_t>(entry.pattern)]) * entry.repeats;
    }
    return total;
}

bool writeWav(const juce::File& file, const juce::AudioBuffer<float>& audio, double sampleRate)
{
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (stream == nullptr)
        return false;
    juce::WavAudioFormat format;
    const auto writer = format.createWriterFor(stream, juce::AudioFormatWriterOptions{}
                                                           .withSampleRate(sampleRate)
                                                           .withNumChannels(audio.getNumChannels())
                                                           .withBitsPerSample(bitsPerSample));
    return writer != nullptr && writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}
}

ExportRender renderOffline(Processor& source, const ExportSettings& settings)
{
    juce::MemoryBlock state;
    source.getStateInformation(state);

    const auto offline = std::make_unique<Processor>();
    offline->library().setContentDirectory(source.library().contentRoot());
    if (settings.stems)
        offline->enableAllBuses();
    offline->setNonRealtime(true);
    offline->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    offline->setMidiOutput(false);
    setValue(*offline, GlobalParameter::hostSync, 0.0f);
    setValue(*offline, GlobalParameter::songMode, settings.wholeSong ? 1.0f : 0.0f);

    const auto quarters = renderQuarters(*offline, settings.wholeSong);
    const auto tempo = static_cast<double>(plainValue(*offline, GlobalParameter::tempo));
    const auto tail = settings.wholeSong ? songTailSeconds : 0.0;
    const auto seconds = juce::jmin(maximumSeconds, quarters * 60.0 / tempo + tail);
    const auto length = juce::roundToInt(seconds * settings.sampleRate);
    ExportRender result;
    if (quarters <= 0.0 || length <= 0)
        return result;

    offline->prepareToPlay(settings.sampleRate, renderBlock);
    offline->library().waitUntilIdle(loadTimeoutMilliseconds);

    const auto busCount = offline->getTotalNumOutputChannels() / 2;
    for (int bus = 0; bus < busCount; ++bus)
        result.buses.emplace_back(2, length);

    juce::AudioBuffer<float> block(offline->getTotalNumOutputChannels(), renderBlock);
    juce::MidiBuffer midi;
    offline->setPlaying(true);
    const auto musical = juce::roundToInt(quarters * 60.0 / tempo * settings.sampleRate);
    for (int position = 0; position < length;)
    {
        const auto limit = position < musical ? juce::jmin(musical, length) : length;
        const auto count = juce::jmin(renderBlock, limit - position);
        juce::AudioBuffer<float> view(block.getArrayOfWritePointers(), block.getNumChannels(), count);
        midi.clear();
        offline->processBlock(view, midi);
        for (int bus = 0; bus < busCount; ++bus)
            for (int channel = 0; channel < 2; ++channel)
                result.buses[static_cast<std::size_t>(bus)].copyFrom(channel, position, view, bus * 2 + channel, 0,
                                                                      count);
        position += count;
        if (position == musical && position < length)
            offline->stopSequencing();
    }
    offline->releaseResources();
    return result;
}

std::vector<juce::File> exportAudio(Processor& source, const ExportSettings& settings, const juce::File& destination)
{
    const auto render = renderOffline(source, settings);
    std::vector<juce::File> written;
    for (std::size_t bus = 0; bus < render.buses.size(); ++bus)
    {
        const auto& audio = render.buses[bus];
        if (bus > 0 && audio.getMagnitude(0, audio.getNumSamples()) < silence)
            continue;
        auto file = destination.withFileExtension("wav");
        if (settings.stems)
            file = destination.getSiblingFile(destination.getFileNameWithoutExtension() + "_" +
                                              (bus == 0 ? juce::String("Main") : "Aux" + juce::String(bus)) + ".wav");
        if (!writeWav(file, audio, settings.sampleRate))
            return {};
        written.push_back(file);
    }
    return written;
}
}
