#pragma once

#include "Visual/VisualRenderer.h"

namespace ATD
{
class VisualCanvas final : public juce::Component
{
public:
    explicit VisualCanvas(std::function<void()> failureHandler);
    ~VisualCanvas() override;

    void push(const VisualFrame& frame) noexcept { renderer.push(frame); }
    VisualState state() const noexcept { return renderer.state(); }
    juce::OpenGLContext& openGL() noexcept { return context; }
    VisualRenderer& painter() noexcept { return renderer; }

    void resized() override;

private:
    void notifyFailure();

    std::function<void()> onUnavailable;
    juce::OpenGLContext context;
    VisualRenderer renderer;
};
}
