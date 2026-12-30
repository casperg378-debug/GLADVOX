#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

namespace gladvox
{
class PluginEditorWindow : public juce::DocumentWindow
{
public:
    PluginEditorWindow(const juce::String& title, juce::AudioProcessorEditor* editor)
        : juce::DocumentWindow(title, juce::Colour(0xFF14181E), juce::DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar(true);
        setContentOwned(editor, true);
        setResizable(true, false);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }

    void closeButtonPressed() override
    {
        setVisible(false);
    }
};

/**
 * Manages VST3 plugin discovery, XML cache persistence, and per-slot plugin instances.
 * Cache path: %APPDATA%/GLADVOX/vst3_known_plugins.xml
 */
class PluginHostManager
{
public:
    PluginHostManager()
    {
        formatManager.addDefaultFormats();
        loadKnownPluginsCache();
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

    int scanDefaultVst3Folders(juce::String& statusOut)
    {
        juce::FileSearchPath searchPaths;
       #if JUCE_WINDOWS
        searchPaths.add(juce::File("C:\\Program Files\\Common Files\\VST3"));
        searchPaths.add(juce::File("C:\\Program Files (x86)\\Common Files\\VST3"));
       #endif

        int foundCount = 0;
        for (int i = 0; i < formatManager.getNumFormats(); ++i)
        {
            auto* format = formatManager.getFormat(i);
            if (format == nullptr || !format->getName().containsIgnoreCase("VST3"))
                continue;

            juce::PluginDirectoryScanner scanner(knownPlugins, *format, searchPaths, true, juce::File());
            juce::String pluginName;
            while (scanner.scanNextFile(true, pluginName))
                ++foundCount;
        }

        saveKnownPluginsCache();
        statusOut = "VST3 scan complete: " + juce::String(knownPlugins.getNumTypes()) + " plugins cached.";
        return foundCount;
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
    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPlugins;
};

} // namespace gladvox
