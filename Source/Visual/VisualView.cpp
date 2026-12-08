#include "Visual/VisualView.h"

namespace ATD
{
namespace
{
constexpr double longestFrameSeconds = 0.1;
constexpr double startupPatienceSeconds = 3.0;
}

void VisualView::reportUnavailable()
{
    if (unavailable)
        return;
    unavailable = true;
    canvas.reset();
    repaint();
}

void VisualView::visibilityChanged()
{
    if (!isVisible())
    {
        canvas.reset();
        return;
    }
    if (canvas != nullptr || unavailable)
        return;
    waitingSeconds = 0.0;
    lastUpdate = juce::Time::getMillisecondCounterHiRes();
    canvas = std::make_unique<VisualCanvas>([this] { reportUnavailable(); });
    addAndMakeVisible(*canvas);
    resized();
}

void VisualView::update(const UiSnapshot& snapshot)
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto elapsed = juce::jlimit(0.0, longestFrameSeconds, (now - lastUpdate) * 0.001);
    lastUpdate = now;
    if (canvas == nullptr)
        return;
    canvas->push(feed.next(snapshot, static_cast<float>(elapsed)));

    if (canvas->state() == VisualState::waiting && canvas->isShowing())
        waitingSeconds += elapsed;
    if (canvas->state() == VisualState::unavailable || waitingSeconds > startupPatienceSeconds)
        reportUnavailable();
}

void VisualView::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds(), *resources, Theme::Surface::dark, false);
    if (unavailable)
        drawCaption(graphics, "Visual engine unavailable", getLocalBounds(), juce::Justification::centred,
                    Theme::steelLight);
}

void VisualView::resized()
{
    if (canvas != nullptr)
        canvas->setBounds(getLocalBounds());
}
}
