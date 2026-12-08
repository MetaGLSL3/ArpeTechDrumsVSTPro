#include "Ui/Editor.h"

namespace ATD
{
namespace
{
constexpr int refreshRate = 30;
constexpr int headerHeight = 64;
constexpr int middleHeight = 360;
constexpr int padAreaWidth = 440;
constexpr int tabHeight = 28;
constexpr float minimumScale = 0.75f;
constexpr float maximumScale = 2.0f;
constexpr float keyVelocity = 0.8f;
const juce::String padKeys{"12345678QWERTYUI"};
const std::array<const char*, EditorContent::viewCount> viewNames{"Steps", "Mixer", "Effects", "Song", "Visual"};

int scaled(int reference, float scale)
{
    return juce::roundToInt(static_cast<float>(reference) * scale);
}
}

EditorContent::EditorContent(Processor& owner)
    : processor(owner), header(owner), padEditor(owner), midiDrag(owner), midiMenu(owner), stepView(owner, history),
      mixerView(owner), effectsView(owner), songView(owner), browser(owner)
{
    setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);
    pattern.bind(owner, parameterId(GlobalParameter::pattern), "Pattern");
    fill.bind(owner, parameterId(GlobalParameter::fill), "Fill");
    humanize.bind(owner, parameterId(GlobalParameter::humanize), "Humanize");

    for (auto* component : std::initializer_list<juce::Component*>{&header, &padGrid, &padEditor, &pattern, &fill,
                                                                   &humanize, &midiDrag, &midiMenu})
        addAndMakeVisible(component);
    for (auto* component : std::initializer_list<juce::Component*>{&stepView, &mixerView, &effectsView, &songView,
                                                                   &visualView, &browser, &aboutPanel})
        addChildComponent(component);

    for (int i = 0; i < viewCount; ++i)
    {
        auto& button = viewButtons[static_cast<std::size_t>(i)];
        const juce::String name{viewNames[static_cast<std::size_t>(i)]};
        describe(button, name, "Show the " + name.toLowerCase() + " view");
        button.onClick = [this, i] { showView(static_cast<BottomView>(i)); };
        addAndMakeVisible(button);
    }

    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        auto& button = padGrid.button(pad);
        button.onTrigger = [this, pad](float velocity) { triggerPad(pad, velocity); };
        button.onMenu = [this, pad] { showPadMenu(pad); };
        button.onFile = [this, pad](const juce::File& file)
        {
            selectPad(pad);
            padEditor.load(file.getFullPathName());
        };
    }
    askToDiscard = [this](std::function<void()> action)
    {
        juce::AlertWindow::showAsync(
            juce::MessageBoxOptions{}
                .withTitle("Unsaved changes")
                .withMessage("Discard the changes made to the current sound and patterns?")
                .withButton("Discard", 1)
                .withButton("Cancel", 0)
                .withAssociatedComponent(this),
            [safe = juce::Component::SafePointer<EditorContent>{this}, action](int result)
            {
                if (safe != nullptr && result == 1)
                    action();
            });
    };
    const auto guard = [this](std::function<void()> action) { guardDiscard(std::move(action)); };
    header.guard = guard;
    browser.guard = guard;
    stepView.onTrackSelected = [this](int pad) { selectPad(pad); };
    header.onBrowse = [this] { showPage(Page::browser); };
    header.onAbout = [this] { showPage(Page::about); };
    header.onPresetChanged = [this] { reloadAll(); };
    browser.onPresetChanged = [this] { reloadAll(); };
    browser.onClose = [this] { showPage(Page::instrument); };
    aboutPanel.onClose = [this] { showPage(Page::instrument); };

    setSize(referenceWidth, referenceHeight);
    revision = processor.contentRevision();
    showView(BottomView::steps);
    selectPad(0);
    refreshPadNames();
}

View& EditorContent::viewFor(BottomView view) noexcept
{
    switch (view)
    {
        case BottomView::mixer: return mixerView;
        case BottomView::effects: return effectsView;
        case BottomView::song: return songView;
        case BottomView::visual: return visualView;
        case BottomView::steps: break;
    }
    return stepView;
}

void EditorContent::showView(BottomView view)
{
    currentView = view;
    for (int i = 0; i < viewCount; ++i)
    {
        const auto shown = static_cast<BottomView>(i);
        viewButtons[static_cast<std::size_t>(i)].setToggleState(shown == view, juce::dontSendNotification);
        viewFor(shown).setVisible(shown == view && currentPage == Page::instrument);
    }
    viewFor(view).reload();
}

void EditorContent::showPage(Page page)
{
    currentPage = page;
    const auto instrument = page == Page::instrument;
    for (auto* component : std::initializer_list<juce::Component*>{&padGrid, &padEditor, &pattern, &fill, &humanize,
                                                                   &midiDrag, &midiMenu})
        component->setVisible(instrument);
    for (auto& button : viewButtons)
        button.setVisible(instrument);
    browser.setVisible(page == Page::browser);
    aboutPanel.setVisible(page == Page::about);
    if (page == Page::browser)
        browser.reload();
    showView(currentView);
    repaint();
}

void EditorContent::selectPad(int pad)
{
    const auto changed = padEditor.selectedPad() != pad;
    if (changed)
        padEditor.selectPad(pad);
    for (int i = 0; i < Engine::padCount; ++i)
        padGrid.button(i).setSelected(i == pad);
    if (changed && stepView.cursor().track != pad)
        stepView.select({pad, stepView.cursor().step});
}

void EditorContent::triggerPad(int pad, float velocity)
{
    processor.previewPad(pad, velocity);
    selectPad(pad);
}

void EditorContent::copyPad(int pad)
{
    PadClipboard copy;
    copy.layers = processor.session().pads[static_cast<std::size_t>(pad)];
    for (int i = 0; i < padParameterCount; ++i)
        copy.values[static_cast<std::size_t>(i)] =
            processor.parameters().getParameter(parameterId(pad, static_cast<PadParameter>(i)))->getValue();
    clipboard = copy;
}

void EditorContent::pastePad(int pad)
{
    if (!clipboard.has_value())
        return;
    for (int layer = 0; layer < Engine::layerCount; ++layer)
        processor.setPadSample(pad, layer, clipboard->layers[static_cast<std::size_t>(layer)]);
    for (int i = 0; i < padParameterCount; ++i)
        processor.parameters()
            .getParameter(parameterId(pad, static_cast<PadParameter>(i)))
            ->setValueNotifyingHost(clipboard->values[static_cast<std::size_t>(i)]);
    padEditor.reload();
    refreshPadNames();
}

void EditorContent::resetPad(int pad)
{
    const Session initial;
    for (int layer = 0; layer < Engine::layerCount; ++layer)
        processor.setPadSample(pad, layer,
                               initial.pads[static_cast<std::size_t>(pad)][static_cast<std::size_t>(layer)]);
    for (int i = 0; i < padParameterCount; ++i)
    {
        auto* parameter = processor.parameters().getParameter(parameterId(pad, static_cast<PadParameter>(i)));
        parameter->setValueNotifyingHost(parameter->getDefaultValue());
    }
    padEditor.reload();
    refreshPadNames();
}

void EditorContent::showPadMenu(int pad)
{
    selectPad(pad);
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    menu.addItem("Replace with a file...", [this] { padEditor.chooseFile(); });
    menu.addItem("Random sound in category", [this] { padEditor.randomiseSound(); });
    menu.addSeparator();
    menu.addItem("Copy pad", [this, pad] { copyPad(pad); });
    menu.addItem("Paste pad", clipboard.has_value(), false, [this, pad] { pastePad(pad); });
    menu.addItem("Reset pad", [this, pad] { resetPad(pad); });
    menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetComponent(padGrid.button(pad)));
}

void EditorContent::refreshPadNames()
{
    const auto missing = processor.library().missingPads();
    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        const auto& reference = processor.session().pads[static_cast<std::size_t>(pad)][0].sample;
        auto name = reference;
        if (const auto* sound = findSound(reference))
            name = sound->name.fromFirstOccurrenceOf(" ", false, false);
        else if (juce::File::isAbsolutePath(reference))
            name = juce::File{reference}.getFileNameWithoutExtension();
        if ((missing & (1U << static_cast<unsigned>(pad))) != 0)
            name = "Missing";
        padGrid.button(pad).setSound(name);
    }
}

void EditorContent::reloadAll()
{
    revision = processor.contentRevision();
    history.clear();
    header.reload();
    padEditor.reload();
    refreshPadNames();
    viewFor(currentView).reload();
}

void EditorContent::refresh()
{
    UiSnapshot snapshot;
    processor.readSnapshot(snapshot);
    if (processor.contentRevision() != revision)
        reloadAll();
    header.update(snapshot);
    midiMenu.refresh();
    padGrid.update(snapshot);
    viewFor(currentView).update(snapshot);
    padEditor.reload();
    refreshPadNames();
}

bool EditorContent::handleKey(const juce::KeyPress& key)
{
    const auto modifiers = key.getModifiers();
    const auto code = juce::CharacterFunctions::toUpperCase(static_cast<juce::juce_wchar>(key.getKeyCode()));
    if (modifiers.isCommandDown())
    {
        if (code == 'Z')
            stepView.undo();
        else if (code == 'Y')
            stepView.redo();
        else
            return false;
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::spaceKey))
    {
        processor.setPlaying(!processor.isPlayRequested());
        return true;
    }
    const auto pad = padKeys.indexOfChar(code);
    if (pad >= 0)
    {
        triggerPad(pad, keyVelocity);
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::upKey) || key.isKeyCode(juce::KeyPress::downKey))
    {
        const auto direction = key.isKeyCode(juce::KeyPress::upKey) ? 1 : -1;
        selectPad((padEditor.selectedPad() + direction + Engine::padCount) % Engine::padCount);
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::leftKey) || key.isKeyCode(juce::KeyPress::rightKey))
    {
        const auto direction = key.isKeyCode(juce::KeyPress::rightKey) ? 1 : -1;
        guardDiscard(
            [this, direction]
            {
                if (processor.presets().loadNext(direction))
                    reloadAll();
            });
        return true;
    }
    return false;
}

void EditorContent::guardDiscard(std::function<void()> action)
{
    if (processor.needsDiscardConfirmation())
        askToDiscard(std::move(action));
    else
        action();
}

void EditorContent::paint(juce::Graphics& graphics)
{
    graphics.fillAll(Theme::well);
    if (currentPage == Page::instrument)
        drawPanel(graphics, {0, headerHeight + middleHeight, referenceWidth, tabHeight}, *resources,
                  Theme::Surface::header, false);
}

void EditorContent::resized()
{
    header.setBounds(0, 0, referenceWidth, headerHeight);
    padGrid.setBounds(0, headerHeight, padAreaWidth, middleHeight);
    padEditor.setBounds(padAreaWidth, headerHeight, referenceWidth - padAreaWidth, middleHeight);

    const auto tabTop = headerHeight + middleHeight;
    for (int i = 0; i < viewCount; ++i)
        viewButtons[static_cast<std::size_t>(i)].setBounds(8 + i * 104, tabTop + 1, 100, tabHeight - 2);
    pattern.setBounds(600, tabTop + 2, 170, tabHeight - 4);
    fill.setBounds(790, tabTop + 1, 80, tabHeight - 2);
    humanize.setBounds(900, tabTop + 2, 280, tabHeight - 4);
    midiDrag.setBounds(526, tabTop + 1, 72, tabHeight - 2);
    midiMenu.setBounds(1192, tabTop + 1, 80, tabHeight - 2);

    const juce::Rectangle<int> bottom{0, tabTop + tabHeight, referenceWidth, referenceHeight - tabTop - tabHeight};
    for (int i = 0; i < viewCount; ++i)
        viewFor(static_cast<BottomView>(i)).setBounds(bottom);
    const juce::Rectangle<int> page{0, headerHeight, referenceWidth, referenceHeight - headerHeight};
    browser.setBounds(page);
    aboutPanel.setBounds(page);
}

Editor::Editor(Processor& owner) : AudioProcessorEditor(owner), target(owner), content(owner)
{
    const auto scale = juce::jlimit(minimumScale, maximumScale, static_cast<float>(owner.session().interfaceScale));
    addAndMakeVisible(content);
    setLookAndFeel(&look);
    sendLookAndFeelChange();
    tooltips.setLookAndFeel(&look);
    setWantsKeyboardFocus(true);

    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio(static_cast<double>(EditorContent::referenceWidth) /
                                          EditorContent::referenceHeight);
    setResizeLimits(scaled(EditorContent::referenceWidth, minimumScale),
                    scaled(EditorContent::referenceHeight, minimumScale),
                    scaled(EditorContent::referenceWidth, maximumScale),
                    scaled(EditorContent::referenceHeight, maximumScale));
    setSize(scaled(EditorContent::referenceWidth, scale), scaled(EditorContent::referenceHeight, scale));
    startTimerHz(refreshRate);
}

Editor::~Editor()
{
    stopTimer();
    tooltips.setLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

void Editor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(Theme::well);
}

void Editor::resized()
{
    const auto scale = static_cast<float>(getWidth()) / EditorContent::referenceWidth;
    content.setTransform(juce::AffineTransform::scale(scale));
    content.setBounds(0, 0, EditorContent::referenceWidth, EditorContent::referenceHeight);
    target.setInterfaceScale(static_cast<double>(scale));
}

bool Editor::keyPressed(const juce::KeyPress& key)
{
    return content.handleKey(key);
}

void Editor::timerCallback()
{
    content.refresh();
}
}
