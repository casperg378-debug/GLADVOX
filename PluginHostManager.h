#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

namespace gladvox
{
class PluginEditorWindow : public juce::DocumentWindow
{
public:
    PluginEditorWindow(const juce::String& title, juce::AudioProcessorEditor* editor)
        : juce::DocumentWindow(title, juce::Colour(0xFF0B0E12), juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar(true);
        setContentOwned(editor, true);
        if (getWidth() < 260 || getHeight() < 160)
            setSize(680, 460);
        setResizable(true, true);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
        toFront(true);
    }

    void closeButtonPressed() override
    {
        setVisible(false);
    }
};

/**
 * Manages VST3 plugin discovery with background-threaded safe scanning,
 * XML cache persistence (%APPDATA%/GLADVOX/vst3_known_plugins.xml),
 * and safe plugin instance creation.
 */
class PluginHostManager
{
public:
    PluginHostManager()
    {
        formatManager.addDefaultFormats();
        loadKnownPluginsCache();
    }

    ~PluginHostManager()
    {
        stopScan();
    }

    juce::KnownPluginList& getKnownPlugins() noexcept { return knownPlugins; }
    const juce::KnownPluginList& getKnownPlugins() const noexcept { return knownPlugins; }
    juce::AudioPluginFormatManager& getFormatManager() noexcept { return formatManager; }

    static juce::File getCacheFile()
    {
        auto appData = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
        auto dir = appData.getChildFile("GLADVOX");
        dir.createDirectory();
        return dir.getChildFile("vst3_known_plugins.xml");
    }

    void loadKnownPluginsCache()
    {
        auto file = getCacheFile();
        if (file.existsAsFile())
        {
            if (auto xml = juce::XmlDocument::parse(file))
                knownPlugins.recreateFromXml(*xml);
        }
    }

    void saveKnownPluginsCache() const
    {
        if (auto xml = knownPlugins.createXml())
            xml->writeTo(getCacheFile());
    }

    bool isScanning() const noexcept
    {
        return scanThread != nullptr && scanThread->isThreadRunning();
    }

    void stopScan()
    {
        if (scanThread != nullptr)
        {
            scanThread->signalThreadShouldExit();
            scanThread->stopThread(3000);
            scanThread.reset();
        }
    }

    /** Non-blocking safe VST3 scan running on a background thread. */
    void startSafeScanAsync(std::function<void(const juce::String& status, bool finished)> onProgress)
    {
        if (isScanning())
            return;

        scanThread = std::make_unique<SafeScanThread>(*this, std::move(onProgress));
        scanThread->startThread();
    }

    std::unique_ptr<juce::AudioPluginInstance> createInstance(const juce::PluginDescription& desc,
                                                              double sampleRate,
                                                              int blockSize,
                                                              juce::String& errorOut)
    {
        auto instance = formatManager.createPluginInstance(desc, sampleRate, blockSize, errorOut);
        if (instance != nullptr)
        {
            instance->enableAllBuses();
            instance->prepareToPlay(sampleRate, blockSize);
        }
        return instance;
    }

private:
    class SafeScanThread : public juce::Thread
    {
    public:
        SafeScanThread(PluginHostManager& owner,
                       std::function<void(const juce::String&, bool)> cb)
            : juce::Thread("GLADVOX_SafeVST3Scan"), host(owner), callback(std::move(cb)) {}

        void run() override
        {
            juce::FileSearchPath searchPaths;
           #if JUCE_WINDOWS
            searchPaths.add(juce::File("C:\\Program Files\\Common Files\\VST3"));
            searchPaths.add(juce::File("C:\\Program Files (x86)\\Common Files\\VST3"));
           #endif

            int scanned = 0;
            for (int i = 0; i < host.formatManager.getNumFormats() && !threadShouldExit(); ++i)
            {
                auto* format = host.formatManager.getFormat(i);
                if (format == nullptr || !format->getName().containsIgnoreCase("VST3"))
                    continue;

                juce::File deadMansPedal = getCacheFile().getSiblingFile("vst3_deadmans_pedal.txt");
                juce::PluginDirectoryScanner scanner(host.knownPlugins, *format, searchPaths, true, deadMansPedal);
                juce::String pluginBeingScanned;
                while (!threadShouldExit() && scanner.scanNextFile(true, pluginBeingScanned))
                {
                    ++scanned;
                    auto msg = "Scanning: " + juce::File(pluginBeingScanned).getFileNameWithoutExtension();
                    juce::MessageManager::callAsync([cb = callback, msg] {
                        if (cb) cb(msg, false);
                    });
                }
            }

            host.saveKnownPluginsCache();
            auto finalMsg = juce::String(host.knownPlugins.getNumTypes()) + " plugins cached.";
            juce::MessageManager::callAsync([cb = callback, finalMsg] {
                if (cb) cb(finalMsg, true);
            });
        }

    private:
        PluginHostManager& host;
        std::function<void(const juce::String&, bool)> callback;
    };

    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPlugins;
    std::unique_ptr<SafeScanThread> scanThread;
};

} // namespace gladvox
