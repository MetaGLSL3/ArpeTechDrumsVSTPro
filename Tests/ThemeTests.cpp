#include "Ui/LookAndFeel.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <set>

using namespace ATD;

namespace
{
double linear(float channel)
{
    return channel <= 0.04045f ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
}

double luminance(juce::Colour colour)
{
    return 0.2126 * linear(colour.getFloatRed()) + 0.7152 * linear(colour.getFloatGreen()) +
           0.0722 * linear(colour.getFloatBlue());
}

double contrast(juce::Colour first, juce::Colour second)
{
    const auto a = luminance(first) + 0.05;
    const auto b = luminance(second) + 0.05;
    return a > b ? a / b : b / a;
}

struct Showcase final : juce::Component
{
    explicit Showcase(Theme::Surface shown) : surface(shown) {}

    void paint(juce::Graphics& graphics) override
    {
        drawPanel(graphics, getLocalBounds(), *resources, surface, true);
    }

    Theme::Surface surface;
    juce::SharedResourcePointer<Resources> resources;
};

int save(juce::Component& component, const juce::String& name)
{
    const auto image = component.createComponentSnapshot(component.getLocalBounds(), true, 2.0f);
    const juce::File directory{ATD_TEST_SNAPSHOT_DIR};
    directory.createDirectory();
    const auto file = directory.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));

    std::set<juce::uint32> colours;
    for (int y = 0; y < image.getHeight(); y += 2)
        for (int x = 0; x < image.getWidth(); x += 2)
            colours.insert(image.getPixelAt(x, y).getARGB());
    return static_cast<int>(colours.size());
}

void snapshot(juce::Component& control, const juce::String& name, int width, int height)
{
    MetalLookAndFeel look;
    Showcase stage{Theme::Surface::panel};
    stage.setLookAndFeel(&look);
    stage.setSize(width + 40, height + 40);
    stage.addAndMakeVisible(control);
    control.setBounds(20, 20, width, height);
    stage.sendLookAndFeelChange();
    INFO(name);
    REQUIRE(save(stage, name) > 40);
    stage.removeChildComponent(&control);
    stage.setLookAndFeel(nullptr);
}
}

TEST_CASE("every flat text and background pair is readable", "[theme]")
{
    for (const auto& pair : Theme::flatTextPairs())
    {
        INFO(pair.text.toString() << " on " << pair.background.toString());
        REQUIRE(contrast(pair.text, pair.background) >= 4.5);
    }
}

TEST_CASE("text stays readable on every pixel of the metal textures", "[theme]")
{
    const juce::ScopedJuceInitialiser_GUI runtime;
    const juce::SharedResourcePointer<Resources> resources;
    for (const auto surface : {Theme::Surface::panel, Theme::Surface::header, Theme::Surface::dark})
    {
        const auto& texture = resources->texture(surface);
        REQUIRE(texture.getWidth() == 512);
        REQUIRE(texture.getHeight() == 512);
        auto worst = 21.0;
        for (int y = 0; y < texture.getHeight(); ++y)
            for (int x = 0; x < texture.getWidth(); ++x)
            {
                const auto shown = texture.getPixelAt(x, y).overlaidWith(Theme::veilOn(surface));
                worst = std::min(worst, contrast(Theme::textColourOn(surface), shown));
            }
        INFO(static_cast<int>(surface) << " worst " << worst);
        REQUIRE(worst >= 4.5);
    }
}

TEST_CASE("resources are decoded once and complete", "[theme]")
{
    const juce::ScopedJuceInitialiser_GUI runtime;
    const juce::SharedResourcePointer<Resources> first;
    const juce::SharedResourcePointer<Resources> second;
    REQUIRE(&first.get() == &second.get());
    for (int i = 0; i < static_cast<int>(Icon::count); ++i)
    {
        REQUIRE_FALSE(first->icon(static_cast<Icon>(i)).getDrawableBounds().isEmpty());
        REQUIRE_FALSE(first->lightIcon(static_cast<Icon>(i)).getDrawableBounds().isEmpty());
    }
    REQUIRE_FALSE(first->knobCap().getDrawableBounds().isEmpty());
    REQUIRE_FALSE(first->screw().getDrawableBounds().isEmpty());
    REQUIRE_FALSE(first->logo().getDrawableBounds().isEmpty());

    std::set<int> groups;
    for (int pad = 0; pad < Engine::padCount; ++pad)
        groups.insert(Theme::seriesIndexForPad(pad));
    REQUIRE(groups.size() == Theme::series.size());
}

TEST_CASE("a rotary value sits in a dark readable field", "[theme]")
{
    const juce::ScopedJuceInitialiser_GUI runtime;
    MetalLookAndFeel look;
    juce::Slider rotary;
    rotary.setLookAndFeel(&look);
    configureRotary(rotary);
    rotary.setSize(80, 96);

    auto fields = 0;
    for (auto* child : rotary.getChildren())
        if (auto* label = dynamic_cast<juce::Label*>(child))
        {
            ++fields;
            REQUIRE(label->findColour(juce::Label::backgroundColourId).isOpaque());
            REQUIRE(contrast(label->findColour(juce::Label::textColourId),
                             label->findColour(juce::Label::backgroundColourId)) >= 4.5);
        }
    REQUIRE(fields == 1);
    rotary.setLookAndFeel(nullptr);
}

TEST_CASE("every styled control renders to a snapshot", "[theme]")
{
    const juce::ScopedJuceInitialiser_GUI runtime;

    juce::Slider rotary;
    configureRotary(rotary);
    rotary.setRange(0.0, 100.0, 1.0);
    rotary.setValue(68.0, juce::dontSendNotification);
    snapshot(rotary, "rotary", 80, 96);

    juce::Slider fader{juce::Slider::LinearVertical, juce::Slider::NoTextBox};
    fader.setRange(0.0, 1.0);
    fader.setValue(0.7, juce::dontSendNotification);
    snapshot(fader, "fader", 32, 140);

    juce::Slider horizontal{juce::Slider::LinearHorizontal, juce::Slider::NoTextBox};
    horizontal.setRange(0.0, 1.0);
    horizontal.setValue(0.4, juce::dontSendNotification);
    snapshot(horizontal, "slider", 160, 32);

    juce::ComboBox combo;
    combo.addItem("Peak Time", 1);
    combo.setSelectedId(1, juce::dontSendNotification);
    snapshot(combo, "combobox", 160, 26);

    juce::TextButton button{"Browse"};
    snapshot(button, "button", 100, 28);

    juce::TextButton selected{"Pattern A"};
    selected.setToggleState(true, juce::dontSendNotification);
    snapshot(selected, "button_on", 100, 28);

    juce::ToggleButton off{"Sync"};
    snapshot(off, "toggle_off", 90, 28);

    juce::ToggleButton on{"Sync"};
    on.setToggleState(true, juce::dontSendNotification);
    snapshot(on, "toggle_on", 90, 28);

    juce::TextEditor field;
    field.setColour(juce::TextEditor::backgroundColourId, Theme::well);
    field.setText("Search presets");
    snapshot(field, "text_editor", 180, 26);

    juce::SharedResourcePointer<Resources> resources;
    struct Sheet final : juce::Component
    {
        juce::OwnedArray<IconButton> buttons;
        void resized() override
        {
            for (int i = 0; i < buttons.size(); ++i)
                buttons[i]->setBounds(i * 40, 0, 34, 34);
        }
    } sheet;
    const juce::StringArray titles{"Play", "Stop", "Record", "Fill",  "Previous", "Next",
                                   "Save", "Browse", "About", "Randomise", "Undo", "Redo"};
    for (int i = 0; i < titles.size(); ++i)
        sheet.addAndMakeVisible(sheet.buttons.add(new IconButton(titles[i], static_cast<Icon>(i))));
    snapshot(sheet, "icon_buttons", 40 * titles.size(), 34);

    struct Logo final : juce::Component
    {
        juce::SharedResourcePointer<Resources> shared;
        void paint(juce::Graphics& graphics) override
        {
            shared->logo().drawWithin(graphics, getLocalBounds().toFloat(), juce::RectanglePlacement::centred, 1.0f);
        }
    } logo;
    snapshot(logo, "logo", 128, 128);

    for (const auto& [surface, name] : {std::pair{Theme::Surface::header, "panel_header"},
                                        std::pair{Theme::Surface::dark, "panel_dark"}})
    {
        Showcase panel{surface};
        panel.setSize(220, 100);
        REQUIRE(save(panel, name) > 40);
    }
}
