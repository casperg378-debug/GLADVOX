#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

#include "AudioHostEngine.h"
#include "GladvoxLookAndFeel.h"
#include "VstBrowserPopup.h"

namespace gladvox
{
class MainComponent : public juce::Component,
                      private juce::Timer
{
public:
    enum class Tab
    {
        LiveDeck,
        VocalChain,
        Bgm,
        Master,
        Soundpad
    };

    MainComponent();
    ~MainComponent() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

    AudioHostEngine& getEngine() noexcept { return engine; }

private:
    struct SlotCard
    {
        SlotBus bus = SlotBus::Vocal;
        int index = 0;
        juce::TextButton bypassBtn;
        juce::TextButton openBtn;     // Click to open VST3 editor (or browse if empty)
        juce::TextButton browseBtn;   // "..." button -> opens VstBrowserPopup
        juce::Slider mixSlider;
        juce::Label titleLbl;
        juce::Label badgeLbl;
    };

    struct GateControls
    {
        juce::Slider thr, atk, hld, rel, rng;
        juce::Label thrLbl, atkLbl, hldLbl, relLbl, rngLbl;
        juce::Label stateLbl;
    };

    struct LooperStrip
    {
        juce::TextButton ovdBtn;
        juce::TextButton clrBtn;
        juce::TextButton triggerBtn;
    };

    struct PadCard
    {
        juce::TextButton triggerBtn;
        juce::TextButton loadBtn;
        juce::TextButton loopBtn;
        juce::Label fileLbl;
    };

    void timerCallback() override;
    void setupSlotCard(SlotCard& card, SlotBus bus, int index, const ChainSlotInfo& info);
    void updateSlotCardUi(SlotCard& card, const ChainSlotInfo& info);
    void openVstBrowser(SlotBus bus, int index, juce::Component& targetBtn);
    void showAudioSettingsPopover();
    void switchTab(Tab tab);
    void refreshVisibility();
    void paintLiveDeck(juce::Graphics& g, juce::Rectangle<int> area);
    void paintChainHeader(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, const juce::String& sub);
    void paintMeter(juce::Graphics& g, juce::Rectangle<float> bounds, float peak, const juce::String& label, const juce::String& dbText);

    GladvoxLookAndFeel laf;
    AudioHostEngine engine;
    Tab currentTab = Tab::LiveDeck;

    // Top bar
    juce::ToggleButton autoFxToggle { "AUTO-FX" };
    juce::TextButton midiLearnBtn   { "MIDI LEARN" };
    juce::TextButton mcModeBtn      { "MC MODE [F12]" };
    juce::TextButton guestBtn       { "GUEST [F10]" };
    juce::TextButton recMixBtn      { "REC MIX" };
    juce::TextButton audioBtn       { "AUDIO" };
    juce::TextButton stageBtn       { "STAGE [F11]" };

    // Navigation tabs
    std::array<juce::TextButton, 5> tabBtns;

    // Live Deck controls
    juce::Slider deckVoxSlider, deckBgmSlider, deckPadSlider, deckMasterSlider;
    juce::TextButton deckVoxMute { "M" }, deckBgmMute { "M" };
    juce::ToggleButton autoTrimToggle { "AUTO-TRIM" }, autoArmToggle { "AUTO-ARM" };
    juce::TextButton allSyncBtn { "ALL SYNC [F4]" };
    std::array<LooperStrip, ChoirLooper::kNumLayers> looperStrips;
    std::array<juce::TextButton, 4> quickPadBtns;

    // Cue controls (Live Deck right column)
    juce::TextButton cuePlayBtn { "PLAY [SPACE]" };
    juce::TextButton cueDryBtn  { "DRY / MC [1]" };
    juce::TextButton cueResetBtn{ "RESET" };
    juce::Label cueTimerLbl, cueNextLbl, midiStatusLbl;

    // Chain cards
    std::array<SlotCard, ChainConfig::kVocalSlots>  vocalCards;
    std::array<SlotCard, ChainConfig::kBgmSlots>    bgmCards;
    std::array<SlotCard, ChainConfig::kMasterSlots> masterCards;
    GateControls gateUi;

    // Soundpad tab controls
    std::array<PadCard, SoundpadEngine::kNumPads> padCards;
    juce::Slider padMasterVolSlider;
    juce::Label padMasterVolLbl;
    juce::ToggleButton autoDuckToggle { "AUTO-DUCK BGM" };
    juce::TextButton stopAllPadsBtn { "STOP ALL [ESC]" };
    std::unique_ptr<juce::FileChooser> fileChooser;

    // Transient UI state
    bool stageMode = false;
    bool midiLearnArmed = false;
    juce::String toastText;
    int toastCountdown = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

} // namespace gladvox
