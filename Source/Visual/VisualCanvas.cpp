#include "Visual/VisualCanvas.h"

namespace ATD
{
VisualCanvas::VisualCanvas(std::function<void()> failureHandler)
    : onUnavailable(std::move(failureHandler)), renderer(context, [this] { notifyFailure(); })
{
    setOpaque(true);
    context.setPreferredVersion({3, 2});
    context.setPreferredProfile(juce::OpenGLProfile::core);
    context.setRenderer(&renderer);
    context.setComponentPaintingEnabled(false);
    context.setContinuousRepainting(true);
    context.attachTo(*this);
}

VisualCanvas::~VisualCanvas()
{
    context.detach();
}

void VisualCanvas::notifyFailure()
{
    juce::MessageManager::callAsync(
        [safe = juce::Component::SafePointer<VisualCanvas>{this}]
        {
            if (safe != nullptr && safe->onUnavailable)
                safe->onUnavailable();
        });
}

void VisualCanvas::resized()
{
    renderer.resize(getWidth(), getHeight());
}
}
