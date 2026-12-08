#pragma once

#include "Core/Sequencer/Editing.h"
#include "Ui/Controls.h"

namespace ATD
{
inline constexpr int visibleSteps = 16;
inline constexpr int pageCount = Sequencer::maximumSteps / visibleSteps;

struct StepCursor
{
    int track{};
    int step{};
};

class StepView;

class StepGrid final : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int labelWidth = 96;

    explicit StepGrid(StepView& owner);

    void paint(juce::Graphics& graphics) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    bool cellAt(juce::Point<int> position, StepCursor& cell) const;

    StepView& view;
    bool painting{};
};

class StepLane final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepLane(StepView& owner);

    void paint(juce::Graphics& graphics) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    StepView& view;
};

class StepView final : public View
{
public:
    StepView(Processor& owner, Sequencer::History& shared);

    int shownPattern() const;
    int page() const noexcept { return currentPage; }
    StepCursor cursor() const noexcept { return selected; }
    int playhead(int number) const noexcept { return playing[static_cast<std::size_t>(number)]; }
    bool showsProbability() const noexcept { return lane.getSelectedId() == 2; }
    const Sequencer::Track& track(int number) const;
    const Sequencer::Step& step(StepCursor cell) const;

    void select(StepCursor cell);
    void setStepOn(StepCursor cell, bool on);
    void setLaneValue(StepCursor cell, int value);
    void rememberForUndo();
    void undo();
    void redo();

    std::function<void(int)> onTrackSelected;

    void update(const UiSnapshot& snapshot) override;
    void reload() override;
    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    static constexpr std::size_t lockCount = 5;

    void writeStep(StepCursor cell, const Sequencer::Step& value);
    void editCurrentStep(int source, const std::function<void(Sequencer::Step&)>& change);
    void editTrack();
    void applyToTrack(EditCommand::Type type, int rotation);
    void restore(bool forward);
    void setPage(int number);

    Processor& processor;
    Sequencer::History& history;
    juce::SharedResourcePointer<Resources> resources;
    StepCursor selected;
    int currentPage{};
    int loadedPattern{-1};
    int coalescing{-1};
    std::array<int, Engine::padCount> playing{};
    juce::Random random;

    StepGrid grid{*this};
    StepLane laneView{*this};
    std::array<juce::TextButton, pageCount> pages;
    juce::ComboBox lane;
    juce::Slider length;
    juce::ComboBox rate;
    juce::ComboBox direction;
    juce::ToggleButton mute;
    juce::ToggleButton solo;
    juce::TextButton clear;
    juce::TextButton rotateLeft;
    juce::TextButton rotateRight;
    juce::TextButton twice;
    juce::TextButton randomise;
    juce::Slider hits;
    juce::TextButton euclid;
    IconButton undoButton{"Undo", Icon::undo};
    IconButton redoButton{"Redo", Icon::redo};

    juce::Slider velocity;
    juce::Slider probability;
    juce::Slider timing;
    juce::Slider ratchet;
    juce::ComboBox condition;
    juce::ToggleButton accent;
    std::array<juce::ToggleButton, lockCount> lockToggles;
    std::array<juce::Slider, lockCount> lockValues;
};
}
