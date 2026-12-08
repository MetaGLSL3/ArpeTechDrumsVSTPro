#include "Plugin/Processor.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>

TEST_CASE("processor reports its identity", "[plugin]")
{
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    ATD::Processor processor;

    REQUIRE(processor.getName() == "ArpeTechDrumsVST Pro");
    REQUIRE(processor.getProgramName(0) == "Default");
    REQUIRE(processor.acceptsMidi());
    REQUIRE(processor.producesMidi());
}

TEST_CASE("processor outputs silence", "[plugin]")
{
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    ATD::Processor processor;
    processor.prepareToPlay(48000.0, 128);

    juce::AudioBuffer<float> buffer(2, 128);
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        juce::FloatVectorOperations::fill(buffer.getWritePointer(channel), 1.0f, buffer.getNumSamples());
    juce::MidiBuffer midi;
    processor.processBlock(buffer, midi);

    REQUIRE(buffer.getMagnitude(0, buffer.getNumSamples()) == 0.0f);
}
