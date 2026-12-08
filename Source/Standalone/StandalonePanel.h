#pragma once

#include "Plugin/Exporter.h"
#include "Standalone/DeviceHost.h"
#include "Standalone/TapTempo.h"
#include "Ui/Editor.h"

namespace ATD
{
class StandalonePanel final : public juce::Component
{
public:
    static constexpr int toolbarHeight = 34;

    explicit StandalonePanel(DeviceHost& owner);
    ~StandalonePanel() override;

    Editor& editor() noexcept { return *instrumentEditor; }
    void tapAt(double milliseconds);

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    void childBoundsChanged(juce::Component* child) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void showSettings();
    void showExportMenu();
    void chooseExport(const ExportSettings& settings);

    DeviceHost& host;
    juce::SharedResourcePointer<Resources> resources;
    MetalLookAndFeel look;
    TapTempo tempo;
    std::unique_ptr<Editor> instrumentEditor;
    juce::TextButton tap;
    juce::TextButton setup;
    juce::ToggleButton clockIn;
    juce::ToggleButton clockOut;
    juce::TextButton exportButton;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltips{this};
};
}
