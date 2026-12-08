#pragma once

#include "Ui/MidiTools.h"
#include "Ui/PadEditor.h"
#include "Ui/PadGrid.h"
#include "Ui/Pages.h"
#include "Ui/StepView.h"
#include "Visual/VisualView.h"

#include <optional>

namespace ATD
{
enum class BottomView
{
    steps,
    mixer,
    effects,
    song,
    visual
};

enum class Page
{
    instrument,
    browser,
    about
};

class EditorContent final : public juce::Component
{
public:
    static constexpr int referenceWidth = 1280;
    static constexpr int referenceHeight = 800;
    static constexpr int viewCount = 5;

    explicit EditorContent(Processor& owner);

    void showView(BottomView view);
    void showPage(Page page);
    void selectPad(int pad);
    void triggerPad(int pad, float velocity);
    void copyPad(int pad);
    void pastePad(int pad);
    void resetPad(int pad);
    void reloadAll();
    void refresh();
    bool handleKey(const juce::KeyPress& key);
    void guardDiscard(std::function<void()> action);

    std::function<void(std::function<void()>)> askToDiscard;

    PadEditor& pads() noexcept { return padEditor; }
    StepView& sequencer() noexcept { return stepView; }
    VisualView& visual() noexcept { return visualView; }
    MidiMenuButton& midiTools() noexcept { return midiMenu; }
    MidiExportButton& midiExport() noexcept { return midiDrag; }

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    struct PadClipboard
    {
        std::array<LayerSource, Engine::layerCount> layers;
        std::array<float, static_cast<std::size_t>(padParameterCount)> values{};
    };

    void showPadMenu(int pad);
    void refreshPadNames();
    View& viewFor(BottomView view) noexcept;

    Processor& processor;
    Sequencer::History history;
    juce::SharedResourcePointer<Resources> resources;
    std::optional<PadClipboard> clipboard;
    BottomView currentView{BottomView::steps};
    Page currentPage{Page::instrument};
    std::uint32_t revision{};

    Header header;
    PadGrid padGrid;
    PadEditor padEditor;
    std::array<juce::TextButton, viewCount> viewButtons;
    ParameterControl pattern;
    ParameterControl fill;
    ParameterControl humanize;
    MidiExportButton midiDrag;
    MidiMenuButton midiMenu;
    StepView stepView;
    MixerView mixerView;
    EffectsView effectsView;
    SongView songView;
    VisualView visualView;
    PresetBrowser browser;
    AboutPanel aboutPanel;
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor(Processor& owner);
    ~Editor() override;

    EditorContent& instrument() noexcept { return content; }

    void paint(juce::Graphics& graphics) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void timerCallback() override;

    Processor& target;
    MetalLookAndFeel look;
    EditorContent content;
    juce::TooltipWindow tooltips{this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Editor)
};
}
