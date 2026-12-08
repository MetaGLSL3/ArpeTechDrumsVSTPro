#include "Plugin/PresetManager.h"
#include "Ui/Editor.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <set>

using namespace ATD;

namespace
{
constexpr int blockSize = 512;

struct Rig
{
    juce::ScopedJuceInitialiser_GUI juceRuntime;
    std::unique_ptr<Processor> processor = std::make_unique<Processor>();
    juce::File userDirectory = juce::File::createTempFile("editor");
    std::unique_ptr<Editor> editor;
    juce::AudioBuffer<float> buffer{2, blockSize};
    juce::MidiBuffer midi;

    Rig()
    {
        processor->library().setContentDirectory(juce::File{ATD_TEST_CONTENT_DIR});
        processor->prepareToPlay(48000.0, blockSize);
        processor->parameters().getParameter("hostsync")->setValueNotifyingHost(0.0f);
        processor->usePresetDirectories(juce::File{ATD_TEST_PRESET_DIR}, userDirectory);
        editor = std::make_unique<Editor>(*processor);
    }

    ~Rig()
    {
        editor.reset();
        userDirectory.deleteRecursively();
    }

    EditorContent& content() { return editor->instrument(); }

    void run(int blocks)
    {
        for (int i = 0; i < blocks; ++i)
        {
            midi.clear();
            processor->processBlock(buffer, midi);
        }
    }

    float value(const juce::String& id) const
    {
        auto* parameter = processor->parameters().getParameter(id);
        return parameter->convertFrom0to1(parameter->getValue());
    }

    const Sequencer::Step& step(int pattern, int track, int index) const
    {
        return processor->session()
            .sequence->bank[static_cast<std::size_t>(pattern)]
            .tracks[static_cast<std::size_t>(track)]
            .steps[static_cast<std::size_t>(index)];
    }
};

bool isControl(juce::Component& component)
{
    return dynamic_cast<juce::Button*>(&component) != nullptr || dynamic_cast<juce::Slider*>(&component) != nullptr ||
           dynamic_cast<juce::ComboBox*>(&component) != nullptr ||
           dynamic_cast<juce::TextEditor*>(&component) != nullptr ||
           dynamic_cast<juce::ListBox*>(&component) != nullptr || dynamic_cast<StepGrid*>(&component) != nullptr ||
           dynamic_cast<StepLane*>(&component) != nullptr;
}

template <typename Visit>
void walk(juce::Component& parent, bool visibleOnly, const Visit& visit)
{
    for (auto* child : parent.getChildren())
    {
        if (visibleOnly && !child->isVisible())
            continue;
        visit(parent, *child);
        if (!isControl(*child))
            walk(*child, visibleOnly, visit);
    }
}

std::vector<ParameterControl*> parameterControls(juce::Component& root)
{
    std::vector<ParameterControl*> found;
    walk(root, false,
         [&found](juce::Component&, juce::Component& child)
         {
             if (auto* control = dynamic_cast<ParameterControl*>(&child))
                 found.push_back(control);
         });
    return found;
}

void checkRoundTrip(Rig& rig, ParameterControl& control)
{
    const auto id = control.parameterIdentifier();
    INFO(id);
    auto* parameter = rig.processor->parameters().getParameter(id);
    REQUIRE(parameter != nullptr);
    const auto before = parameter->getValue();

    if (auto* button = dynamic_cast<juce::ToggleButton*>(control.widget()))
    {
        parameter->setValueNotifyingHost(1.0f);
        REQUIRE(button->getToggleState());
        button->setToggleState(false, juce::sendNotificationSync);
        REQUIRE(parameter->getValue() == 0.0f);
    }
    else if (auto* box = dynamic_cast<juce::ComboBox*>(control.widget()))
    {
        parameter->setValueNotifyingHost(1.0f);
        REQUIRE(box->getSelectedItemIndex() == box->getNumItems() - 1);
        box->setSelectedItemIndex(1, juce::sendNotificationSync);
        REQUIRE(juce::roundToInt(parameter->convertFrom0to1(parameter->getValue())) == 1);
    }
    else
    {
        auto* slider = dynamic_cast<juce::Slider*>(control.widget());
        REQUIRE(slider != nullptr);
        parameter->setValueNotifyingHost(1.0f);
        REQUIRE(std::abs(slider->getValue() - slider->getMaximum()) < 0.01);
        slider->setValue(slider->getMinimum(), juce::sendNotificationSync);
        REQUIRE(parameter->getValue() < 0.001f);
    }
    parameter->setValueNotifyingHost(before);
}

void checkLayout(juce::Component& root)
{
    walk(root, true,
         [](juce::Component& parent, juce::Component& child)
         {
             INFO(child.getTitle() << " " << child.getBounds().toString() << " in "
                                   << parent.getLocalBounds().toString());
             REQUIRE_FALSE(child.getBounds().isEmpty());
             REQUIRE(parent.getLocalBounds().contains(child.getBounds()));
             for (auto* sibling : parent.getChildren())
                 if (sibling != &child && sibling->isVisible())
                 {
                     INFO("overlaps " << sibling->getTitle() << " " << sibling->getBounds().toString());
                     REQUIRE_FALSE(sibling->getBounds().intersects(child.getBounds()));
                 }
         });
}

void checkKeyboardAccess(juce::Component& root)
{
    const auto reachable = juce::KeyboardFocusTraverser{}.getAllComponents(&root);
    const std::set<juce::Component*> order{reachable.begin(), reachable.end()};
    walk(root, true,
         [&order](juce::Component&, juce::Component& child)
         {
             if (!isControl(child))
                 return;
             auto* tooltip = dynamic_cast<juce::SettableTooltipClient*>(&child);
             INFO(child.getTitle() << " " << child.getBounds().toString());
             REQUIRE(child.getTitle().isNotEmpty());
             REQUIRE(tooltip != nullptr);
             REQUIRE(tooltip->getTooltip().isNotEmpty());
             REQUIRE(child.getWantsKeyboardFocus());
             if (child.isEnabled())
                 REQUIRE(order.count(&child) == 1);
         });
}

void snapshot(juce::Component& component, const juce::String& name)
{
    const auto image = component.createComponentSnapshot(component.getLocalBounds(), true, 1.0f);
    const juce::File directory{ATD_TEST_SNAPSHOT_DIR};
    directory.createDirectory();
    const auto file = directory.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
}

template <typename Visit>
void forEveryScreen(Rig& rig, const Visit& visit)
{
    const std::array<const char*, 5> views{"steps", "mixer", "effects", "song", "visual"};
    rig.content().showPage(Page::instrument);
    for (int i = 0; i < static_cast<int>(views.size()); ++i)
    {
        rig.content().showView(static_cast<BottomView>(i));
        visit(juce::String(views[static_cast<std::size_t>(i)]));
    }
    rig.content().showView(BottomView::steps);
    rig.content().showPage(Page::browser);
    visit(juce::String("browser"));
    rig.content().showPage(Page::about);
    visit(juce::String("about"));
    rig.content().showPage(Page::instrument);
}

juce::Button* buttonNamed(juce::Component& root, const juce::String& title)
{
    juce::Button* found = nullptr;
    walk(root, false,
         [&found, &title](juce::Component&, juce::Component& child)
         {
             if (auto* button = dynamic_cast<juce::Button*>(&child))
                 if (button->getTitle() == title && found == nullptr)
                     found = button;
         });
    return found;
}

juce::KeyPress key(int code, int modifiers = 0)
{
    return juce::KeyPress{code, juce::ModifierKeys{modifiers}, 0};
}
}

TEST_CASE("every parameter has a control that round-trips with the state", "[editor]")
{
    Rig rig;
    std::set<juce::String> covered;
    for (int pad = 0; pad < Engine::padCount; ++pad)
    {
        rig.content().selectPad(pad);
        for (auto* control : parameterControls(rig.content()))
        {
            const auto id = control->parameterIdentifier();
            const auto padPrefix = "p" + juce::String(pad + 1).paddedLeft('0', 2) + "_";
            if (pad > 0 && !id.startsWith(padPrefix))
                continue;
            checkRoundTrip(rig, *control);
            covered.insert(id);
        }
    }
    for (auto* parameter : rig.processor->getParameters())
    {
        const auto id = dynamic_cast<juce::AudioProcessorParameterWithID&>(*parameter).paramID;
        INFO(id);
        REQUIRE(covered.count(id) == 1);
    }
}

TEST_CASE("every screen fits at every scale without overlap", "[editor]")
{
    Rig rig;
    REQUIRE(rig.processor->presets().load(0));
    rig.content().reloadAll();
    for (const int percent : {75, 100, 200})
    {
        rig.editor->setSize(1280 * percent / 100, 800 * percent / 100);
        forEveryScreen(rig,
                       [&](const juce::String& name)
                       {
                           INFO(name << " " << percent);
                           for (int tab = 0; tab < PadEditor::tabCount; ++tab)
                           {
                               rig.content().pads().selectTab(tab);
                               checkLayout(rig.content());
                           }
                           rig.content().pads().selectTab(0);
                           snapshot(*rig.editor, "editor_" + name + "_" + juce::String(percent));
                       });
    }
}

TEST_CASE("every control is named, explained and reachable by keyboard", "[editor]")
{
    Rig rig;
    forEveryScreen(rig,
                   [&](const juce::String& name)
                   {
                       INFO(name);
                       for (int tab = 0; tab < PadEditor::tabCount; ++tab)
                       {
                           rig.content().pads().selectTab(tab);
                           checkKeyboardAccess(rig.content());
                       }
                   });
}

TEST_CASE("the interface scale is remembered", "[editor]")
{
    Rig rig;
    rig.editor->setSize(1920, 1200);
    REQUIRE(std::abs(rig.processor->session().interfaceScale - 1.5) < 0.001);

    juce::MemoryBlock state;
    rig.processor->getStateInformation(state);
    rig.editor.reset();
    rig.processor->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    rig.editor = std::make_unique<Editor>(*rig.processor);
    REQUIRE(rig.editor->getWidth() == 1920);
    REQUIRE(rig.editor->getHeight() == 1200);
}

TEST_CASE("keyboard shortcuts drive transport, pads and presets", "[editor]")
{
    Rig rig;
    auto& content = rig.content();
    REQUIRE(content.handleKey(key(juce::KeyPress::spaceKey)));
    REQUIRE(rig.processor->isPlayRequested());
    REQUIRE(content.handleKey(key(juce::KeyPress::spaceKey)));
    REQUIRE_FALSE(rig.processor->isPlayRequested());

    REQUIRE(content.handleKey(key('3')));
    REQUIRE(content.pads().selectedPad() == 2);
    REQUIRE(content.handleKey(key('Q')));
    REQUIRE(content.pads().selectedPad() == 8);
    REQUIRE(content.handleKey(key('I')));
    REQUIRE(content.pads().selectedPad() == 15);
    REQUIRE(content.handleKey(key(juce::KeyPress::upKey)));
    REQUIRE(content.pads().selectedPad() == 0);

    UiSnapshot snapshotAfter;
    rig.run(4);
    rig.processor->readSnapshot(snapshotAfter);
    REQUIRE(snapshotAfter.padHits[2] == 1);
    REQUIRE(snapshotAfter.padHits[15] == 1);

    REQUIRE(content.handleKey(key(juce::KeyPress::rightKey)));
    REQUIRE(rig.processor->presets().currentIndex() == 0);
}

TEST_CASE("steps are painted, undone and redone", "[editor]")
{
    Rig rig;
    auto& view = rig.content().sequencer();
    view.rememberForUndo();
    view.setStepOn({2, 4}, true);
    REQUIRE(rig.step(0, 2, 4).on);
    rig.content().handleKey(key('Z', juce::ModifierKeys::ctrlModifier));
    REQUIRE_FALSE(rig.step(0, 2, 4).on);
    rig.content().handleKey(key('Y', juce::ModifierKeys::ctrlModifier));
    REQUIRE(rig.step(0, 2, 4).on);

    view.select({2, 4});
    view.setLaneValue({2, 4}, 55);
    REQUIRE(rig.step(0, 2, 4).velocity == 55);
    REQUIRE(rig.content().pads().selectedPad() == 2);

    auto* pitch = buttonNamed(view, "Pitch");
    REQUIRE(pitch != nullptr);
    pitch->setToggleState(true, juce::dontSendNotification);
    pitch->onClick();
    REQUIRE(rig.step(0, 2, 4).locks.has(Engine::StepLocks::pitchBit));
}

TEST_CASE("pads can be copied, pasted, reset and locked", "[editor]")
{
    Rig rig;
    auto& content = rig.content();
    content.selectPad(2);
    content.pads().load("SNR042");
    rig.processor->parameters().getParameter("p03_tune")->setValueNotifyingHost(0.75f);
    content.copyPad(2);
    content.pastePad(3);
    REQUIRE(rig.processor->session().pads[3][0].sample == "SNR042");
    REQUIRE(rig.value("p04_tune") == rig.value("p03_tune"));
    content.resetPad(3);
    REQUIRE(rig.processor->session().pads[3][0].sample == "CLP001");
    REQUIRE(rig.value("p04_tune") == 0.0f);

    auto* lock = buttonNamed(content.pads(), "Lock");
    REQUIRE(lock != nullptr);
    lock->setToggleState(true, juce::dontSendNotification);
    lock->onClick();
    REQUIRE(rig.processor->session().lockedPads == 4U);

    REQUIRE(rig.processor->presets().load(0));
    content.reloadAll();
    const auto locked = rig.processor->session().pads[2][0].sample;
    const auto before = rig.processor->session().pads;
    content.pads().runSmartKit();
    const auto& after = rig.processor->session().pads;
    REQUIRE(after[2][0].sample == locked);

    const auto styleKits = rig.processor->presets().kitsOfCategory(rig.processor->presets().presets()[0].category);
    REQUIRE(styleKits.size() == 5);
    auto changed = 0;
    for (std::size_t pad = 0; pad < after.size(); ++pad)
    {
        changed += after[pad][0].sample != before[pad][0].sample ? 1 : 0;
        const auto* sound = findSound(after[pad][0].sample);
        REQUIRE(sound != nullptr);
        auto inStyle = false;
        for (const auto& kit : styleKits)
        {
            const auto* reference = findSound(kit[pad][0].sample);
            inStyle = inStyle || (reference->category == sound->category && reference->family == sound->family);
        }
        REQUIRE(inStyle);
    }
    REQUIRE(changed >= 10);

    const auto* kick = findSound(after[0][0].sample);
    const auto* sub = findSound(after[4][0].sample);
    REQUIRE(kick->rootNote + juce::roundToInt(rig.value("p01_tune")) ==
            sub->rootNote + juce::roundToInt(rig.value("p05_tune")));
}

TEST_CASE("the visual feed follows pad hits without driving them", "[visual]")
{
    VisualFeed feed;
    UiSnapshot snapshot;
    auto frame = feed.next(snapshot, 0.033f);
    REQUIRE((frame.kick == 0.0f && frame.hat == 0.0f));

    snapshot.playing = true;
    snapshot.quarters = 2.0;
    snapshot.padHits[0] = 1;
    snapshot.padHits[6] = 1;
    frame = feed.next(snapshot, 0.033f);
    REQUIRE(frame.kick == 1.0f);
    REQUIRE(frame.hat == 1.0f);
    REQUIRE(frame.groups[static_cast<std::size_t>(Theme::seriesIndexForPad(0))] == 1.0f);
    REQUIRE(frame.groups[static_cast<std::size_t>(Theme::seriesIndexForPad(14))] == 0.0f);

    const auto travelled = frame.travel;
    snapshot.quarters = 2.5;
    frame = feed.next(snapshot, 0.033f);
    REQUIRE(frame.kick < 1.0f);
    REQUIRE(std::abs(frame.travel - travelled - 0.5f) < 0.001f);
}

TEST_CASE("the visual view creates nothing until shown and falls back", "[visual]")
{
    Rig rig;
    auto& view = rig.content().visual();
    REQUIRE(view.canvasIfShown() == nullptr);
    rig.content().showView(BottomView::visual);
    REQUIRE(view.canvasIfShown() != nullptr);
    rig.content().showPage(Page::browser);
    REQUIRE(view.canvasIfShown() == nullptr);
    rig.content().showPage(Page::instrument);
    REQUIRE(view.canvasIfShown() != nullptr);

    view.reportUnavailable();
    REQUIRE(view.isUnavailable());
    REQUIRE(view.canvasIfShown() == nullptr);
    rig.content().showView(BottomView::steps);
    rig.content().showView(BottomView::visual);
    REQUIRE(view.canvasIfShown() == nullptr);
    snapshot(*rig.editor, "editor_visual_unavailable");
}

TEST_CASE("the visual view opens and closes 100 times on screen", "[visual]")
{
    Rig rig;
    rig.editor->setTopLeftPosition(40, 40);
    rig.editor->addToDesktop(juce::ComponentPeer::windowIsTemporary);
    rig.editor->setVisible(true);

    for (int i = 0; i < 100; ++i)
    {
        rig.content().showView(BottomView::visual);
        REQUIRE(rig.content().visual().canvasIfShown() != nullptr);
        rig.content().refresh();
        if (i % 10 == 0)
            juce::Thread::sleep(30);
        rig.content().showView(BottomView::steps);
        REQUIRE(rig.content().visual().canvasIfShown() == nullptr);
    }

    rig.content().showView(BottomView::visual);
    auto* canvas = rig.content().visual().canvasIfShown();
    for (int i = 0; i < 100 && canvas->state() == VisualState::waiting; ++i)
        juce::Thread::sleep(30);

    if (canvas->state() != VisualState::rendering)
    {
        WARN("OpenGL rendering is not available on this machine");
        return;
    }

    UiSnapshot snapshotWithHits;
    snapshotWithHits.padHits.fill(1);
    snapshotWithHits.rms.fill(0.4f);
    VisualFeed feed;
    const auto frame = feed.next(snapshotWithHits, 0.033f);
    const auto scale = canvas->openGL().getRenderingScale();
    const auto width = juce::roundToInt(scale * canvas->getWidth());
    const auto height = juce::roundToInt(scale * canvas->getHeight());
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width * height * 4));
    canvas->openGL().executeOnGLThread(
        [&](juce::OpenGLContext&)
        {
            canvas->painter().push(frame);
            canvas->painter().renderOpenGL();
            juce::gl::glReadPixels(0, 0, width, height, juce::gl::GL_RGBA, juce::gl::GL_UNSIGNED_BYTE,
                                   pixels.data());
        },
        true);

    juce::Image image{juce::Image::RGB, width, height, true};
    std::set<juce::uint32> colours;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
        {
            const auto* pixel = pixels.data() + static_cast<std::size_t>((height - 1 - y) * width + x) * 4;
            const juce::Colour colour{pixel[0], pixel[1], pixel[2]};
            image.setPixelAt(x, y, colour);
            if (x % 8 == 0 && y % 8 == 0)
                colours.insert(colour.getARGB());
        }
    const auto file = juce::File{ATD_TEST_SNAPSHOT_DIR}.getChildFile("visual_tunnel.png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
    REQUIRE(colours.size() > 100);
}

TEST_CASE("the song chain is edited from its view", "[editor]")
{
    Rig rig;
    rig.content().showView(BottomView::song);
    auto* add = buttonNamed(rig.content(), "Add");
    auto* remove = buttonNamed(rig.content(), "Remove");
    REQUIRE((add != nullptr && remove != nullptr));
    add->onClick();
    add->onClick();
    REQUIRE(rig.processor->session().sequence->song.length == 2);
    remove->onClick();
    REQUIRE(rig.processor->session().sequence->song.length == 1);
}

TEST_CASE("MIDI out, MIDI learn and MIDI export are reachable from the editor", "[editor]")
{
    Rig rig;
    auto& tools = rig.content().midiTools();
    REQUIRE_FALSE(rig.processor->session().midiOutput);
    tools.toggleMidiOutput();
    REQUIRE(rig.processor->session().midiOutput);

    tools.startLearning();
    REQUIRE(tools.isWaitingForControl());
    auto* master = rig.processor->parameters().getParameter("master");
    master->beginChangeGesture();
    master->endChangeGesture();
    REQUIRE_FALSE(tools.isWaitingForControl());
    REQUIRE(rig.processor->isLearning());

    rig.midi.clear();
    rig.midi.addEvent(juce::MidiMessage::controllerEvent(1, 21, 0), 0);
    rig.processor->processBlock(rig.buffer, rig.midi);
    rig.processor->applyPendingControllers();
    REQUIRE_FALSE(rig.processor->isLearning());
    REQUIRE(master->getValue() == 0.0f);
    REQUIRE(rig.processor->session().controllers[21] == "master");

    const auto file = juce::File::createTempFile(".mid");
    REQUIRE(rig.content().midiExport().writeMidiFile(file));
    juce::MidiFile parsed;
    juce::FileInputStream stream{file};
    REQUIRE(parsed.readFrom(stream));
    REQUIRE(parsed.getTimeFormat() == 960);
    file.deleteFile();
}

