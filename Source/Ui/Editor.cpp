#include "Ui/Editor.h"

namespace ATD
{
namespace
{
constexpr int referenceWidth = 1280;
constexpr int referenceHeight = 800;
constexpr float titleHeight = 32.0f;
const juce::Colour wellColour{0xff14161a};
const juce::Colour amberColour{0xffffb347};
}

Editor::Editor(juce::AudioProcessor& owner) : AudioProcessorEditor(owner)
{
    setSize(referenceWidth, referenceHeight);
}

void Editor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(wellColour);
    graphics.setColour(amberColour);
    graphics.setFont(juce::FontOptions(titleHeight));
    graphics.drawText(JucePlugin_Name, getLocalBounds(), juce::Justification::centred);
}
}
