#include <juce_gui_basics/juce_gui_basics.h>
#include "MainComponent.h"

class GladvoxApplication : public juce::JUCEApplication
{
public:
    GladvoxApplication() = default;

    const juce::String getApplicationName() override       { return "GLADVOX"; }
    const juce::String getApplicationVersion() override    { return "0.2.0"; }
    bool moreThanOneInstanceAllowed() override             { return false; }

    void initialise(const juce::String&) override
    {
        mainWindow = std::make_unique<MainWindow>("GLADVOX v0.2.0 — Vocal Stage");
    }

    void shutdown() override
    {
        mainWindow.reset();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

private:
    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow(juce::String name)
            : DocumentWindow(name, juce::Colour(0xFF0E1217), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar(true);
            setContentOwned(new gladvox::MainComponent(), true);
            setResizable(true, true);
            setResizeLimits(1024, 640, 3840, 2160);
            centreWithSize(getWidth(), getHeight());
            setVisible(true);
        }

        void closeButtonPressed() override
        {
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
    };

    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION(GladvoxApplication)
