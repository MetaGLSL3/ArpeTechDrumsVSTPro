#include "Ui/StepView.h"

namespace ATD
{
namespace
{
using Sequencer::Step;

constexpr int rowCount = Sequencer::trackCount;
constexpr int stepsPerBeat = 4;
constexpr float randomDensity = 0.35f;
constexpr int laneKeyStep = 5;

struct Lock
{
    const char* name;
    std::uint8_t bit;
    float Engine::StepLocks::*value;
    double minimum;
    double maximum;
    double interval;
    double initial;
};

const std::array<Lock, 5> locks{{
    {"Pitch", Engine::StepLocks::pitchBit, &Engine::StepLocks::pitchSemitones, -24.0, 24.0, 0.1, 0.0},
    {"Decay", Engine::StepLocks::decayBit, &Engine::StepLocks::decaySeconds, 0.005, 8.0, 0.001, 0.3},
    {"Cutoff", Engine::StepLocks::cutoffBit, &Engine::StepLocks::cutoff, 20.0, 20000.0, 1.0, 4000.0},
    {"Pan", Engine::StepLocks::panBit, &Engine::StepLocks::pan, -1.0, 1.0, 0.01, 0.0},
    {"Start", Engine::StepLocks::startBit, &Engine::StepLocks::startFraction, 0.0, 0.9, 0.01, 0.0},
}};

juce::String padName(int pad)
{
    const auto& name = Engine::padDefaults[static_cast<std::size_t>(pad)].name;
    return juce::String(name.data(), name.size());
}

float columnWidth(const juce::Component& component)
{
    return static_cast<float>(component.getWidth() - StepGrid::labelWidth) / visibleSteps;
}

void setUpBar(juce::Slider& slider, const juce::String& title, const juce::String& help, double minimum,
              double maximum, double interval)
{
    configureBar(slider);
    describe(slider, title, help);
    slider.setRange(minimum, maximum, interval);
}
}

StepGrid::StepGrid(StepView& owner) : view(owner)
{
    setTitle("Step grid");
    setTooltip("Click or drag to paint steps; arrows move, Return toggles, Delete clears");
    setWantsKeyboardFocus(true);
}

void StepGrid::paint(juce::Graphics& graphics)
{
    drawWell(graphics, getLocalBounds().toFloat());
    const auto rowHeight = static_cast<float>(getHeight()) / rowCount;
    const auto width = columnWidth(*this);
    for (int row = 0; row < rowCount; ++row)
    {
        const auto& shown = view.track(row);
        const auto top = static_cast<float>(row) * rowHeight;
        drawCaption(graphics, padName(row), {6, juce::roundToInt(top), labelWidth - 8, juce::roundToInt(rowHeight)},
                    juce::Justification::centredLeft,
                    view.cursor().track == row ? Theme::amber : Theme::steelLight);
        for (int column = 0; column < visibleSteps; ++column)
        {
            const auto index = view.page() * visibleSteps + column;
            const auto cell = juce::Rectangle<float>{labelWidth + static_cast<float>(column) * width, top, width,
                                                     rowHeight}
                                  .reduced(1.5f, 1.0f);
            const auto& step = shown.steps[static_cast<std::size_t>(index)];
            auto colour = (column / stepsPerBeat) % 2 == 0 ? Theme::bevelDark : Theme::bevelDark.darker(0.35f);
            if (step.on)
                colour = Theme::padColour(row).withMultipliedBrightness(step.accent ? 1.0f : 0.82f);
            graphics.setColour(colour.withAlpha(index < shown.length ? 1.0f : 0.25f));
            graphics.fillRoundedRectangle(cell, 2.0f);
            if (view.playhead(row) == index)
            {
                graphics.setColour(Theme::bevelLight.withAlpha(0.55f));
                graphics.fillRoundedRectangle(cell, 2.0f);
            }
            if (view.cursor().track == row && view.cursor().step == index)
            {
                graphics.setColour(hasKeyboardFocus(false) ? Theme::amber : Theme::steelLight);
                graphics.drawRoundedRectangle(cell, 2.0f, 1.5f);
            }
        }
    }
}

bool StepGrid::cellAt(juce::Point<int> position, StepCursor& cell) const
{
    if (position.x < labelWidth || position.x >= getWidth() || position.y < 0 || position.y >= getHeight())
        return false;
    cell.track = juce::jlimit(0, rowCount - 1, position.y * rowCount / getHeight());
    const auto column = static_cast<int>(static_cast<float>(position.x - labelWidth) / columnWidth(*this));
    cell.step = view.page() * visibleSteps + juce::jlimit(0, visibleSteps - 1, column);
    return true;
}

void StepGrid::mouseDown(const juce::MouseEvent& event)
{
    grabKeyboardFocus();
    StepCursor cell;
    if (!cellAt(event.getPosition(), cell))
    {
        const auto row = juce::jlimit(0, rowCount - 1, event.y * rowCount / juce::jmax(1, getHeight()));
        view.select({row, view.cursor().step});
        return;
    }
    view.select(cell);
    if (event.mods.isPopupMenu())
        return;
    painting = !view.step(cell).on;
    view.rememberForUndo();
    view.setStepOn(cell, painting);
}

void StepGrid::mouseDrag(const juce::MouseEvent& event)
{
    StepCursor cell;
    if (!event.mods.isPopupMenu() && cellAt(event.getPosition(), cell) && view.step(cell).on != painting)
    {
        view.select(cell);
        view.setStepOn(cell, painting);
    }
}

bool StepGrid::keyPressed(const juce::KeyPress& key)
{
    auto cell = view.cursor();
    if (key.isKeyCode(juce::KeyPress::leftKey))
        cell.step = juce::jmax(0, cell.step - 1);
    else if (key.isKeyCode(juce::KeyPress::rightKey))
        cell.step = juce::jmin(Sequencer::maximumSteps - 1, cell.step + 1);
    else if (key.isKeyCode(juce::KeyPress::upKey))
        cell.track = juce::jmax(0, cell.track - 1);
    else if (key.isKeyCode(juce::KeyPress::downKey))
        cell.track = juce::jmin(rowCount - 1, cell.track + 1);
    else if (key.isKeyCode(juce::KeyPress::returnKey) || key.isKeyCode(juce::KeyPress::deleteKey))
    {
        view.rememberForUndo();
        view.setStepOn(cell, key.isKeyCode(juce::KeyPress::returnKey) && !view.step(cell).on);
        return true;
    }
    else
        return false;
    view.select(cell);
    return true;
}

StepLane::StepLane(StepView& owner) : view(owner)
{
    setTitle("Velocity and probability lane");
    setTooltip("Drag to set the value of each step of the selected track; arrows move and adjust");
    setWantsKeyboardFocus(true);
}

void StepLane::paint(juce::Graphics& graphics)
{
    drawWell(graphics, getLocalBounds().toFloat());
    const auto probability = view.showsProbability();
    const auto row = view.cursor().track;
    drawCaption(graphics, probability ? "Probability" : "Velocity", {6, 0, StepGrid::labelWidth - 8, getHeight()},
                juce::Justification::centredLeft, Theme::steelLight);
    const auto width = columnWidth(*this);
    for (int column = 0; column < visibleSteps; ++column)
    {
        const auto index = view.page() * visibleSteps + column;
        const auto& step = view.track(row).steps[static_cast<std::size_t>(index)];
        const auto proportion = probability ? static_cast<float>(step.probability) / 100.0f
                                            : static_cast<float>(step.velocity) / Sequencer::maximumVelocity;
        const juce::Rectangle<float> slot{StepGrid::labelWidth + static_cast<float>(column) * width, 0.0f, width,
                                          static_cast<float>(getHeight())};
        auto area = slot.reduced(3.0f, 3.0f);
        graphics.setColour(Theme::padColour(row).withAlpha(step.on ? 1.0f : 0.25f));
        graphics.fillRect(area.removeFromBottom(area.getHeight() * proportion));
        if (view.cursor().step == index)
        {
            graphics.setColour(hasKeyboardFocus(false) ? Theme::amber : Theme::steelLight);
            graphics.drawRect(slot.reduced(0.0f, 1.0f), 1.0f);
        }
    }
}

void StepLane::mouseDown(const juce::MouseEvent& event)
{
    grabKeyboardFocus();
    view.rememberForUndo();
    mouseDrag(event);
}

void StepLane::mouseDrag(const juce::MouseEvent& event)
{
    if (event.x < StepGrid::labelWidth || event.x >= getWidth())
        return;
    const auto column = juce::jlimit(
        0, visibleSteps - 1, static_cast<int>(static_cast<float>(event.x - StepGrid::labelWidth) / columnWidth(*this)));
    const StepCursor cell{view.cursor().track, view.page() * visibleSteps + column};
    const auto maximum = view.showsProbability() ? 100 : Sequencer::maximumVelocity;
    const auto proportion = 1.0f - static_cast<float>(event.y) / static_cast<float>(juce::jmax(1, getHeight()));
    view.select(cell);
    view.setLaneValue(cell, juce::roundToInt(proportion * static_cast<float>(maximum)));
}

bool StepLane::keyPressed(const juce::KeyPress& key)
{
    auto cell = view.cursor();
    const int current = view.showsProbability() ? view.step(cell).probability : view.step(cell).velocity;
    if (key.isKeyCode(juce::KeyPress::leftKey))
        cell.step = juce::jmax(0, cell.step - 1);
    else if (key.isKeyCode(juce::KeyPress::rightKey))
        cell.step = juce::jmin(Sequencer::maximumSteps - 1, cell.step + 1);
    else if (key.isKeyCode(juce::KeyPress::upKey) || key.isKeyCode(juce::KeyPress::downKey))
    {
        view.rememberForUndo();
        view.setLaneValue(cell, current + (key.isKeyCode(juce::KeyPress::upKey) ? laneKeyStep : -laneKeyStep));
        return true;
    }
    else
        return false;
    view.select(cell);
    return true;
}

StepView::StepView(Processor& owner, Sequencer::History& shared) : processor(owner), history(shared)
{
    playing.fill(-1);
    for (auto* component : std::initializer_list<juce::Component*>{
             &grid, &laneView, &lane, &length, &rate, &direction, &mute, &solo, &clear, &rotateLeft, &rotateRight,
             &twice, &randomise, &hits, &euclid, &undoButton, &redoButton, &velocity, &probability, &timing,
             &ratchet, &condition, &accent})
        addAndMakeVisible(component);

    for (int i = 0; i < pageCount; ++i)
    {
        auto& button = pages[static_cast<std::size_t>(i)];
        describe(button, juce::String(i + 1),
                 "Show steps " + juce::String(i * visibleSteps + 1) + " to " + juce::String((i + 1) * visibleSteps));
        button.onClick = [this, i] { setPage(i); };
        addAndMakeVisible(button);
    }

    describe(lane, "Lane", "Choose what the lower lane edits");
    lane.addItemList({"Velocity", "Probability"}, 1);
    lane.setSelectedId(1, juce::dontSendNotification);
    lane.onChange = [this] { laneView.repaint(); };

    setUpBar(length, "Track length", "Number of steps of the selected track", 1, Sequencer::maximumSteps, 1);
    describe(rate, "Track rate", "Step duration of the selected track");
    rate.addItemList({"1/8", "1/16", "1/16T", "1/32"}, 1);
    describe(direction, "Direction", "Playing direction of the selected track");
    direction.addItemList({"Forward", "Reverse", "Ping-pong", "Random"}, 1);
    describe(mute, "Mute", "Mute the selected track in this pattern");
    describe(solo, "Solo", "Solo the selected track in this pattern");
    length.onValueChange = [this] { editTrack(); };
    rate.onChange = [this] { editTrack(); };
    direction.onChange = [this] { editTrack(); };
    mute.onClick = [this] { editTrack(); };
    solo.onClick = [this] { editTrack(); };

    describe(clear, "Clear", "Erase the selected track");
    describe(rotateLeft, "<", "Rotate the selected track left");
    describe(rotateRight, ">", "Rotate the selected track right");
    describe(twice, "x2", "Double the selected track");
    describe(randomise, "Random", "Fill the selected track at random");
    describe(euclid, "Euclid", "Spread the chosen number of hits evenly over the track length");
    setUpBar(hits, "Euclidean hits", "Number of hits for the Euclidean fill", 0, Sequencer::maximumSteps, 1);
    hits.setValue(4, juce::dontSendNotification);
    for (auto* slider : {&length, &hits})
        slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
    length.setTextValueSuffix(" steps");
    hits.setTextValueSuffix(" hits");
    clear.onClick = [this] { applyToTrack(EditCommand::Type::clearTrack, 0); };
    rotateLeft.onClick = [this] { applyToTrack(EditCommand::Type::rotateTrack, -1); };
    rotateRight.onClick = [this] { applyToTrack(EditCommand::Type::rotateTrack, 1); };
    twice.onClick = [this] { applyToTrack(EditCommand::Type::doubleTrack, 0); };
    randomise.onClick = [this] { applyToTrack(EditCommand::Type::randomiseTrack, 0); };
    euclid.onClick = [this] { applyToTrack(EditCommand::Type::euclideanFill, 0); };
    undoButton.onClick = [this] { undo(); };
    redoButton.onClick = [this] { redo(); };

    setUpBar(velocity, "Velocity", "Velocity of the selected step", 1, Sequencer::maximumVelocity, 1);
    setUpBar(probability, "Probability", "Chance that the selected step plays", 0, 100, 1);
    setUpBar(timing, "Micro timing", "Shift the selected step earlier or later", -50, 50, 1);
    setUpBar(ratchet, "Ratchet", "Repeats within the selected step", 1, Sequencer::maximumRatchet, 1);
    describe(condition, "Condition", "When the selected step is allowed to play");
    condition.addItemList({"Always", "1 of 2", "2 of 2", "1 of 4", "4 of 4", "Fill", "Not fill"}, 1);
    describe(accent, "Accent", "Accent the selected step");

    velocity.onValueChange = [this]
    { editCurrentStep(0, [this](Step& s) { s.velocity = static_cast<std::uint8_t>(velocity.getValue()); }); };
    probability.onValueChange = [this]
    { editCurrentStep(1, [this](Step& s) { s.probability = static_cast<std::uint8_t>(probability.getValue()); }); };
    timing.onValueChange = [this]
    { editCurrentStep(2, [this](Step& s) { s.microTiming = static_cast<std::int8_t>(timing.getValue()); }); };
    ratchet.onValueChange = [this]
    { editCurrentStep(3, [this](Step& s) { s.ratchet = static_cast<std::uint8_t>(ratchet.getValue()); }); };
    condition.onChange = [this]
    {
        editCurrentStep(4, [this](Step& s)
                        { s.condition = static_cast<Sequencer::Condition>(condition.getSelectedId() - 1); });
    };
    accent.onClick = [this] { editCurrentStep(5, [this](Step& s) { s.accent = accent.getToggleState(); }); };

    for (std::size_t i = 0; i < locks.size(); ++i)
    {
        const auto& lock = locks[i];
        const juce::String name{lock.name};
        describe(lockToggles[i], name, "Lock " + name.toLowerCase() + " on the selected step");
        setUpBar(lockValues[i], name + " lock", name + " used by the selected step when locked", lock.minimum,
                 lock.maximum, lock.interval);
        addAndMakeVisible(lockToggles[i]);
        addAndMakeVisible(lockValues[i]);
        const auto apply = [this, i]
        {
            editCurrentStep(6 + static_cast<int>(i),
                            [this, i](Step& s)
                            {
                                const int bit = locks[i].bit;
                                s.locks.mask = static_cast<std::uint8_t>(
                                    lockToggles[i].getToggleState() ? s.locks.mask | bit : s.locks.mask & ~bit);
                                s.locks.*(locks[i].value) = static_cast<float>(lockValues[i].getValue());
                            });
        };
        lockToggles[i].onClick = apply;
        lockValues[i].onValueChange = [this, i, apply]
        {
            lockToggles[i].setToggleState(true, juce::dontSendNotification);
            apply();
        };
    }
    setPage(0);
    reload();
}

int StepView::shownPattern() const
{
    const auto* value = processor.parameters().getRawParameterValue(parameterId(GlobalParameter::pattern));
    return juce::jlimit(0, Sequencer::patternCount - 1, juce::roundToInt(value->load()));
}

const Sequencer::Track& StepView::track(int number) const
{
    return processor.session()
        .sequence->bank[static_cast<std::size_t>(shownPattern())]
        .tracks[static_cast<std::size_t>(number)];
}

const Sequencer::Step& StepView::step(StepCursor cell) const
{
    return track(cell.track).steps[static_cast<std::size_t>(cell.step)];
}

void StepView::select(StepCursor cell)
{
    const auto trackChanged = cell.track != selected.track;
    if (trackChanged || cell.step != selected.step)
        coalescing = -1;
    selected = cell;
    if (cell.step / visibleSteps != currentPage)
        setPage(cell.step / visibleSteps);
    reload();
    if (trackChanged && onTrackSelected)
        onTrackSelected(cell.track);
}

void StepView::writeStep(StepCursor cell, const Sequencer::Step& value)
{
    EditCommand command;
    command.type = EditCommand::Type::setStep;
    command.pattern = shownPattern();
    command.track = cell.track;
    command.step = cell.step;
    command.value = value;
    processor.edit(command);
    reload();
}

void StepView::setStepOn(StepCursor cell, bool on)
{
    auto value = step(cell);
    value.on = on;
    writeStep(cell, value);
}

void StepView::setLaneValue(StepCursor cell, int value)
{
    auto changed = step(cell);
    if (showsProbability())
        changed.probability = static_cast<std::uint8_t>(juce::jlimit(0, 100, value));
    else
        changed.velocity = static_cast<std::uint8_t>(juce::jlimit(1, Sequencer::maximumVelocity, value));
    writeStep(cell, changed);
}

void StepView::editCurrentStep(int source, const std::function<void(Sequencer::Step&)>& change)
{
    if (coalescing != source)
    {
        rememberForUndo();
        coalescing = source;
    }
    auto value = step(selected);
    change(value);
    writeStep(selected, value);
}

void StepView::editTrack()
{
    rememberForUndo();
    EditCommand command;
    command.type = EditCommand::Type::setTrack;
    command.pattern = shownPattern();
    command.track = selected.track;
    command.length = static_cast<int>(length.getValue());
    command.rate = static_cast<Sequencer::Rate>(juce::jmax(0, rate.getSelectedId() - 1));
    command.direction = static_cast<Sequencer::Direction>(juce::jmax(0, direction.getSelectedId() - 1));
    command.mute = mute.getToggleState();
    command.solo = solo.getToggleState();
    processor.edit(command);
    reload();
}

void StepView::applyToTrack(EditCommand::Type type, int rotation)
{
    rememberForUndo();
    EditCommand command;
    command.type = type;
    command.pattern = shownPattern();
    command.track = selected.track;
    command.rotation = rotation;
    command.amount = randomDensity;
    command.seed = static_cast<std::uint64_t>(random.nextInt64());
    command.hits = static_cast<int>(hits.getValue());
    command.length = track(selected.track).length;
    processor.edit(command);
    reload();
}

void StepView::rememberForUndo()
{
    coalescing = -1;
    const auto index = shownPattern();
    history.remember(index, processor.session().sequence->bank[static_cast<std::size_t>(index)]);
}

void StepView::restore(bool forward)
{
    auto bank = std::make_unique<Sequencer::Bank>(processor.session().sequence->bank);
    if (!(forward ? history.redo(*bank) : history.undo(*bank)))
        return;
    for (int i = 0; i < Sequencer::patternCount; ++i)
    {
        const auto index = static_cast<std::size_t>(i);
        if (!((*bank)[index] == processor.session().sequence->bank[index]))
            processor.setPattern(i, (*bank)[index]);
    }
    coalescing = -1;
    reload();
}

void StepView::undo()
{
    restore(false);
}

void StepView::redo()
{
    restore(true);
}

void StepView::setPage(int number)
{
    currentPage = juce::jlimit(0, pageCount - 1, number);
    for (int i = 0; i < pageCount; ++i)
        pages[static_cast<std::size_t>(i)].setToggleState(i == currentPage, juce::dontSendNotification);
    grid.repaint();
    laneView.repaint();
}

void StepView::reload()
{
    loadedPattern = shownPattern();
    const auto& current = track(selected.track);
    const auto& value = step(selected);
    const auto quiet = juce::dontSendNotification;
    length.setValue(current.length, quiet);
    rate.setSelectedId(static_cast<int>(current.rate) + 1, quiet);
    direction.setSelectedId(static_cast<int>(current.direction) + 1, quiet);
    mute.setToggleState(current.mute, quiet);
    solo.setToggleState(current.solo, quiet);
    velocity.setValue(value.velocity, quiet);
    probability.setValue(value.probability, quiet);
    timing.setValue(value.microTiming, quiet);
    ratchet.setValue(value.ratchet, quiet);
    condition.setSelectedId(static_cast<int>(value.condition) + 1, quiet);
    accent.setToggleState(value.accent, quiet);
    for (std::size_t i = 0; i < locks.size(); ++i)
    {
        const auto locked = value.locks.has(locks[i].bit);
        lockToggles[i].setToggleState(locked, quiet);
        lockValues[i].setValue(locked ? static_cast<double>(value.locks.*(locks[i].value)) : locks[i].initial, quiet);
    }
    grid.repaint();
    laneView.repaint();
}

void StepView::update(const UiSnapshot& snapshot)
{
    if (shownPattern() != loadedPattern)
        reload();
    auto next = snapshot.steps;
    if (!snapshot.playing || snapshot.pattern != loadedPattern)
        next.fill(-1);
    if (next != playing)
    {
        playing = next;
        grid.repaint();
    }
}

void StepView::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds(), *resources, Theme::Surface::panel, false);
    const std::array<std::pair<const juce::Component*, const char*>, 5> captions{{{&velocity, "Velocity"},
                                                                                 {&probability, "Probability"},
                                                                                 {&timing, "Timing"},
                                                                                 {&ratchet, "Ratchet"},
                                                                                 {&condition, "Condition"}}};
    for (const auto& [component, caption] : captions)
        drawCaption(graphics, caption, component->getBounds().translated(0, -16).withHeight(16),
                    juce::Justification::centredLeft);
}

void StepView::resized()
{
    auto area = getLocalBounds().reduced(10, 4);
    auto toolbar = area.removeFromTop(26);
    const auto place = [&toolbar](juce::Component& component, int width)
    {
        component.setBounds(toolbar.removeFromLeft(width));
        toolbar.removeFromLeft(5);
    };
    for (auto& button : pages)
        place(button, 30);
    place(lane, 106);
    place(length, 128);
    place(rate, 76);
    place(direction, 100);
    place(mute, 66);
    place(solo, 62);
    place(clear, 52);
    place(rotateLeft, 28);
    place(rotateRight, 28);
    place(twice, 34);
    place(randomise, 66);
    place(hits, 110);
    place(euclid, 56);
    place(undoButton, 28);
    place(redoButton, 28);

    area.removeFromTop(4);
    auto row = area.removeFromTop(40);
    const auto slot = [&row](juce::Component& component, int width)
    {
        component.setBounds(row.removeFromLeft(width).withTrimmedTop(16));
        row.removeFromLeft(6);
    };
    slot(velocity, 126);
    slot(probability, 112);
    slot(timing, 112);
    slot(ratchet, 92);
    slot(condition, 92);
    slot(accent, 78);
    for (std::size_t i = 0; i < locks.size(); ++i)
    {
        auto column = row.removeFromLeft(116);
        row.removeFromLeft(6);
        lockToggles[i].setBounds(column.removeFromTop(18));
        lockValues[i].setBounds(column);
    }

    area.removeFromTop(4);
    laneView.setBounds(area.removeFromBottom(48));
    area.removeFromBottom(4);
    grid.setBounds(area);
}
}
