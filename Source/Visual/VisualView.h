#pragma once

#include "Ui/Controls.h"
#include "Visual/VisualCanvas.h"

namespace ATD
{
class VisualView final : public View
{
public:
    bool isUnavailable() const noexcept { return unavailable; }
    VisualCanvas* canvasIfShown() noexcept { return canvas.get(); }
    void reportUnavailable();

    void update(const UiSnapshot& snapshot) override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void visibilityChanged() override;

private:
    juce::SharedResourcePointer<Resources> resources;
    VisualFeed feed;
    std::unique_ptr<VisualCanvas> canvas;
    double lastUpdate{};
    double waitingSeconds{};
    bool unavailable{};
};
}
