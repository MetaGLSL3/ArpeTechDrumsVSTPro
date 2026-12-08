#include "Standalone/StandalonePanel.h"

namespace ATD
{
namespace
{
class MainWindow final : public juce::DocumentWindow
{
public:
    explicit MainWindow(DeviceHost& host)
        : juce::DocumentWindow(JucePlugin_Name, Theme::well,
                               juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar(true);
        setContentOwned(new StandalonePanel(host), true);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }

    void closeButtonPressed() override { juce::JUCEApplicationBase::quit(); }
};

class StandaloneApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return JucePlugin_Name; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise(const juce::String&) override
    {
        juce::PropertiesFile::Options options;
        options.applicationName = JucePlugin_Name;
        options.folderName = "MetaGLSL";
        options.filenameSuffix = ".settings";
        settings = std::make_unique<juce::PropertiesFile>(options);
        host = std::make_unique<DeviceHost>();
        host->restore(*settings);
        window = std::make_unique<MainWindow>(*host);
    }

    void shutdown() override
    {
        window.reset();
        if (host != nullptr)
        {
            host->store(*settings);
            host.reset();
        }
        settings.reset();
    }

    void anotherInstanceStarted(const juce::String&) override
    {
        if (window != nullptr)
            window->toFront(true);
    }

private:
    std::unique_ptr<juce::PropertiesFile> settings;
    std::unique_ptr<DeviceHost> host;
    std::unique_ptr<MainWindow> window;
};
}
}

juce::JUCEApplicationBase* juce_CreateApplication()
{
    return new ATD::StandaloneApplication();
}
