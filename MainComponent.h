#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <array>
#include <memory>
#include <vector>

#include "AudioHostEngine.h"

namespace gladvox
{
enum class ActiveTab
{
    VocalChain,
    BackingBgm,
    MasterBus
};

class SettingsPopupComponent : public juce::Component
{
public:
    explicit SettingsPopupComponent(AudioHostEngine& engine);
    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    AudioHostEngine& host;
    juce::AudioDeviceSelectorComponent selector;
    juce::TextButton scanVst3Button { "SCAN VST3 FOLDER" };
    juce::Label statusLabel;
};

class MainComponent : public juce::Component,
                      public juce::Timer,
                      public juce::KeyListener
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void timerCallback() override;
    bool keyPressed(const juce::KeyPress& key, juce::Component* originatingComponent) override;

private:
    void setupHeaderAndTabs();
    void setupGateControls();
    void setupLooperAndCueControls();
    void switchTab(ActiveTab tab);
    void showAudioSettingsPopup();
    void showSlotMenu(SlotBus bus, int index, juce::Component* anchor);
    void openPluginEditor(SlotBus bus, int index);
    void toggleStageFullscreen();
    void updateSlotButtons();

    AudioHostEngine engine;
    ActiveTab activeTab = ActiveTab::VocalChain;

    // Header
    juce::ToggleButton autoFxToggle { "AUTO-FX" };
    juce::TextButton mcModeButton   { "MC MODE [F12]" };
    juce::TextButton guestButton    { "GUEST [F10]" };
    juce::TextButton recMixButton   { "REC MIX" };
    juce::TextButton stageButton    { "STAGE [F11]" };
    juce::TextButton settingsButton { "WASAPI / ASIO" };
    juce::Slider masterKnob;

    // Persistent tab bar + VOX / BGM quick-balance sliders
    juce::TextButton tabVocalButton  { "VOCAL CHAIN [8]" };
    juce::TextButton tabBgmButton    { "BACKING / BGM [2]" };
    juce::TextButton tabMasterButton { "MASTER BUS [2]" };
    juce::TextButton voxMuteButton   { "M" };
    juce::TextButton bgmMuteButton   { "M" };
    juce::Slider voxQuickSlider;
    juce::Slider bgmQuickSlider;

    // Vocal chain slot controls (8)
    std::array<juce::TextButton, ChainConfig::kVocalSlots> vocalBypassButtons;
    std::array<juce::TextButton, ChainConfig::kVocalSlots> vocalMenuButtons;

    // Built-in Noise Gate controls (inside slot 01 GATE)
    juce::Slider gateThrSlider, gateAtkSlider, gateHldSlider, gateRelSlider, gateRngSlider;

    // BGM & Master insert buttons (6 each)
    std::array<juce::TextButton, ChainConfig::kBgmSlots> bgmSlotButtons;
    std::array<juce::TextButton, ChainConfig::kMasterSlots> masterSlotButtons;
    juce::ToggleButton autoGateStreamToggle { "AUTO-GATE STREAM (-38 dB / 1.5s)" };

    // Choir Looper controls
    std::array<juce::TextButton, ChoirLooper::kNumLayers> looperTrigButtons;
    std::array<juce::TextButton, ChoirLooper::kNumLayers> looperOvdButtons;
    std::array<juce::TextButton, ChoirLooper::kNumLayers> looperClrButtons;
    juce::TextButton looperSyncButton { "ALL SYNC [F4]" };
    juce::ToggleButton autoArmToggle  { "AUTO-ARM" };
    juce::ToggleButton autoTrimToggle { "AUTO-TRIM" };

    // Auto-Cue OLED controls
    juce::TextButton cuePlayButton  { "PLAY [SPACE]" };
    juce::TextButton cueDryButton   { "DRY / MC [1]" };
    juce::TextButton cueResetButton { "RESET" };

    // Active VST3 editor windows
    std::vector<std::unique_ptr<PluginEditorWindow>> editorWindows;

    // Live UI telemetry
    double lastCueTickSec = 0.0;
    bool stageFullscreen = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

} // namespace gladvox
