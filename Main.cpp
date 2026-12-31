#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_graphics/juce_graphics.h>
#include "BinaryData.h"
#include "MainComponent.h"

namespace gladvox
{
class SplashContent : public juce::Component,
                      private juce::Timer
{
public:
    explicit SplashContent(std::function<void()> onDone)
        : finishedCallback(std::move(onDone))
    {
        logo = juce::ImageCache::getFromMemory(
            BinaryData::gladmix_logo_png,
            BinaryData::gladmix_logo_pngSize);
        setSize(540, 340);
        startTimerHz(60);
    }

    ~SplashContent() override
    {
        stopTimer();
    }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xFF0B0E12));
        g.fillRoundedRectangle(b, 16.0f);

        g.setColour(juce::Colour(0xFF233042));
        g.drawRoundedRectangle(b.reduced(0.5f), 16.0f, 1.0f);

        // Subtle emerald/cyan ambient glow behind logo
        juce::ColourGradient glow(juce::Colour(0x2838BDF8), b.getCentreX(), 112.0f,
                                  juce::Colours::transparentBlack, b.getCentreX(), 215.0f, true);
        g.setGradientFill(glow);
        g.fillEllipse(b.getCentreX() - 105.0f, 8.0f, 210.0f, 210.0f);

        // Original circular GLADMIX G logo
        if (logo.isValid())
        {
            const float logoSize = 116.0f;
            auto logoRect = juce::Rectangle<float>(b.getCentreX() - logoSize * 0.5f, 44.0f, logoSize, logoSize);
            g.drawImageWithin(logo, static_cast<int>(logoRect.getX()), static_cast<int>(logoRect.getY()),
                              static_cast<int>(logoRect.getWidth()), static_cast<int>(logoRect.getHeight()),
                              juce::RectanglePlacement::centred, false);
        }

        // Brand title
        g.setColour(juce::Colour(0xFFF1F5F9));
        g.setFont(juce::Font(juce::FontOptions(32.0f, juce::Font::bold)));
        g.drawText("GLADVOX", 0, 176, getWidth(), 38, juce::Justification::centred);

        // Tagline
        g.setColour(juce::Colour(0xFF8B9BB0));
        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.drawText("TUNE YOUR VOICE. OWN YOUR LIVE.", 0, 214, getWidth(), 22, juce::Justification::centred);

        // Sleek emerald-to-cyan progress bar
        auto track = juce::Rectangle<float>(100.0f, 266.0f, static_cast<float>(getWidth() - 200), 5.0f);
        g.setColour(juce::Colour(0xFF1F2937));
        g.fillRoundedRectangle(track, 2.5f);

        const float fillW = track.getWidth() * juce::jlimit(0.0f, 1.0f, progress);
        if (fillW > 1.0f)
        {
            juce::ColourGradient barGrad(juce::Colour(0xFF10B981), track.getX(), track.getY(),
                                         juce::Colour(0xFF38BDF8), track.getRight(), track.getY(), false);
            g.setGradientFill(barGrad);
            g.fillRoundedRectangle(track.withWidth(fillW), 2.5f);
        }

        // Subtle version label
        g.setColour(juce::Colour(0xFF64748B));
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText("v0.2.1", 0, 286, getWidth(), 20, juce::Justification::centred);
    }

private:
    void timerCallback() override
    {
        progress += 1.0f / (60.0f * 3.8f); // ~3.8s matching opening futuristic audio
        repaint();
        if (progress >= 1.0f)
        {
            stopTimer();
            if (finishedCallback)
                finishedCallback();
        }
    }

    juce::Image logo;
    float progress = 0.0f;
    std::function<void()> finishedCallback;
};

class GladvoxSplashWindow : public juce::DocumentWindow
{
public:
    explicit GladvoxSplashWindow(std::function<void()> onDone)
        : juce::DocumentWindow("GLADVOX", juce::Colour(0xFF0B0E12), 0)
    {
        setUsingNativeTitleBar(false);
        setTitleBarHeight(0);
        setDropShadowEnabled(true);
        setContentOwned(new SplashContent(std::move(onDone)), true);
        centreWithSize(getWidth(), getHeight());
        setAlwaysOnTop(true);
        setVisible(true);
    }
};

class MainWindow : public juce::DocumentWindow
{
public:
    explicit MainWindow(juce::String name)
        : juce::DocumentWindow(name,
                               juce::Colour(0xFF0B0E12),
                               juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar(true);
        auto* comp = new MainComponent();
        mainComp = comp;
        setContentOwned(comp, true);
        setResizable(true, true);
        setResizeLimits(1060, 620, 3840, 2160);
        centreWithSize(1280, 720);
        setVisible(false);
    }

    void revealAndStartAudio()
    {
        setVisible(true);
        toFront(true);
    }

    void playOpeningAudio()
    {
        if (mainComp != nullptr)
            mainComp->getEngine().playStartupAudio();
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    MainComponent* mainComp = nullptr;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
};

class GladvoxApplication : public juce::JUCEApplication
{
public:
    GladvoxApplication() = default;

    const juce::String getApplicationName() override    { return "GLADVOX"; }
    const juce::String getApplicationVersion() override { return "0.2.1"; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise(const juce::String&) override
    {
        // ASCII dash to prevent title-bar encoding issues
        mainWindow = std::make_unique<MainWindow>("GLADVOX v0.2.1 - Vocal Stage");
        mainWindow->playOpeningAudio();

        splashWindow = std::make_unique<GladvoxSplashWindow>([this] {
            if (mainWindow != nullptr)
                mainWindow->revealAndStartAudio();
            splashWindow.reset();
        });
    }

    void shutdown() override
    {
        splashWindow.reset();
        mainWindow.reset();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

    void anotherInstanceStarted(const juce::String&) override {}

private:
    std::unique_ptr<GladvoxSplashWindow> splashWindow;
    std::unique_ptr<MainWindow> mainWindow;
};

} // namespace gladvox

START_JUCE_APPLICATION(gladvox::GladvoxApplication)
