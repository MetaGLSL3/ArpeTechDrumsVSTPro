#include "Plugin/Processor.h"

#include "Ui/Editor.h"

namespace ATD
{
Processor::Processor() : AudioProcessor(BusesProperties().withOutput("Main", juce::AudioChannelSet::stereo(), true))
{
}

void Processor::prepareToPlay(double, int)
{
}

void Processor::releaseResources()
{
}

bool Processor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    midi.clear();
}

juce::AudioProcessorEditor* Processor::createEditor()
{
    return new Editor(*this);
}

bool Processor::hasEditor() const
{
    return true;
}

const juce::String Processor::getName() const
{
    return JucePlugin_Name;
}

bool Processor::acceptsMidi() const
{
    return true;
}

bool Processor::producesMidi() const
{
    return true;
}

double Processor::getTailLengthSeconds() const
{
    return 0.0;
}

int Processor::getNumPrograms()
{
    return 1;
}

int Processor::getCurrentProgram()
{
    return 0;
}

void Processor::setCurrentProgram(int)
{
}

const juce::String Processor::getProgramName(int)
{
    return "Default";
}

void Processor::changeProgramName(int, const juce::String&)
{
}

void Processor::getStateInformation(juce::MemoryBlock&)
{
}

void Processor::setStateInformation(const void*, int)
{
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ATD::Processor();
}
