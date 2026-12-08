#include "Visual/VisualRenderer.h"

#include "BinaryData.h"

namespace ATD
{
namespace
{
using namespace juce::gl;

constexpr int requiredMajor = 3;
constexpr int requiredMinor = 2;

juce::String source(const char* data, int size)
{
    return juce::String::fromUTF8(data, size);
}
}

VisualRenderer::VisualRenderer(juce::OpenGLContext& target, std::function<void()> failureHandler)
    : context(target), onFailure(std::move(failureHandler))
{
}

void VisualRenderer::resize(int width, int height) noexcept
{
    logicalWidth = std::max(1, width);
    logicalHeight = std::max(1, height);
}

bool VisualRenderer::isSupported() const
{
    if (context.getVersion() < juce::OpenGLContext::Version{requiredMajor, requiredMinor})
        return false;
    return glClear != nullptr && glClearColor != nullptr && glViewport != nullptr && glDrawArrays != nullptr &&
           glCreateProgram != nullptr && glCreateShader != nullptr && glShaderSource != nullptr &&
           glCompileShader != nullptr && glGetShaderiv != nullptr && glGetShaderInfoLog != nullptr &&
           glAttachShader != nullptr && glLinkProgram != nullptr && glGetProgramiv != nullptr &&
           glGetProgramInfoLog != nullptr && glDeleteShader != nullptr && glDeleteProgram != nullptr &&
           glUseProgram != nullptr && glGetUniformLocation != nullptr && glUniform1f != nullptr &&
           glUniform2f != nullptr && glUniform1fv != nullptr && glUniform3fv != nullptr &&
           glGenVertexArrays != nullptr && glBindVertexArray != nullptr && glDeleteVertexArrays != nullptr;
}

bool VisualRenderer::build()
{
    auto candidate = std::make_unique<juce::OpenGLShaderProgram>(context);
    if (!candidate->addVertexShader(source(ATDAssets::tunnel_vert, ATDAssets::tunnel_vertSize)) ||
        !candidate->addFragmentShader(source(ATDAssets::tunnel_frag, ATDAssets::tunnel_fragSize)) ||
        !candidate->link())
        return false;

    const auto id = candidate->getProgramID();
    locations = {glGetUniformLocation(id, "resolution"), glGetUniformLocation(id, "travel"),
                 glGetUniformLocation(id, "seconds"),    glGetUniformLocation(id, "kick"),
                 glGetUniformLocation(id, "hat"),        glGetUniformLocation(id, "level"),
                 glGetUniformLocation(id, "groups"),     glGetUniformLocation(id, "colours")};
    program = std::move(candidate);
    glGenVertexArrays(1, &vertexArray);
    return true;
}

void VisualRenderer::fail()
{
    current = VisualState::unavailable;
    if (onFailure)
        onFailure();
}

void VisualRenderer::newOpenGLContextCreated()
{
    current = VisualState::waiting;
    if (!isSupported() || !build())
        fail();
}

void VisualRenderer::renderOpenGL()
{
    if (program == nullptr)
        return;
    VisualFrame frame;
    frames.read(frame);

    const auto scale = context.getRenderingScale();
    const auto width = juce::roundToInt(scale * logicalWidth.load());
    const auto height = juce::roundToInt(scale * logicalHeight.load());
    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    std::array<float, 3 * 8> colours{};
    for (std::size_t i = 0; i < Theme::series.size(); ++i)
    {
        colours[i * 3] = Theme::series[i].getFloatRed();
        colours[i * 3 + 1] = Theme::series[i].getFloatGreen();
        colours[i * 3 + 2] = Theme::series[i].getFloatBlue();
    }

    program->use();
    glUniform2f(locations.resolution, static_cast<float>(width), static_cast<float>(height));
    glUniform1f(locations.travel, frame.travel);
    glUniform1f(locations.seconds, frame.seconds);
    glUniform1f(locations.kick, frame.kick);
    glUniform1f(locations.hat, frame.hat);
    glUniform1f(locations.level, frame.level);
    glUniform1fv(locations.groups, static_cast<GLsizei>(frame.groups.size()), frame.groups.data());
    glUniform3fv(locations.colours, static_cast<GLsizei>(Theme::series.size()), colours.data());
    glBindVertexArray(vertexArray);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    current = VisualState::rendering;
}

void VisualRenderer::openGLContextClosing()
{
    program.reset();
    if (vertexArray != 0)
        glDeleteVertexArrays(1, &vertexArray);
    vertexArray = 0;
}
}
