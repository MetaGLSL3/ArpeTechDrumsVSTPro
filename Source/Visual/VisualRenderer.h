#pragma once

#include "Plugin/TripleBuffer.h"
#include "Visual/VisualFrame.h"

#include <juce_opengl/juce_opengl.h>

#include <atomic>
#include <functional>

namespace ATD
{
enum class VisualState
{
    waiting,
    rendering,
    unavailable
};

class VisualRenderer final : public juce::OpenGLRenderer
{
public:
    VisualRenderer(juce::OpenGLContext& target, std::function<void()> failureHandler);

    void push(const VisualFrame& frame) noexcept { frames.write(frame); }
    void resize(int width, int height) noexcept;
    VisualState state() const noexcept { return current.load(); }

    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override;

private:
    struct Locations
    {
        int resolution{-1};
        int travel{-1};
        int seconds{-1};
        int kick{-1};
        int hat{-1};
        int level{-1};
        int groups{-1};
        int colours{-1};
    };

    bool isSupported() const;
    bool build();
    void fail();

    juce::OpenGLContext& context;
    std::function<void()> onFailure;
    TripleBuffer<VisualFrame> frames;
    std::unique_ptr<juce::OpenGLShaderProgram> program;
    Locations locations;
    GLuint vertexArray{};
    std::atomic<int> logicalWidth{1};
    std::atomic<int> logicalHeight{1};
    std::atomic<VisualState> current{VisualState::waiting};
};
}
