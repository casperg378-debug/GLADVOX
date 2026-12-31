#include "MainComponent.h"

namespace gladvox
{
namespace
{
    juce::String formatDb(float db)
    {
        if (db <= -59.5f) return "-inf";
        return (db > 0.0f ? "+" : "") + juce::String(db, 1) + " dB";
    }

    const char* looperStateText(LooperState s)
    {
        switch (s)
        {
            case LooperState::Empty:    return "EMPTY";
            case LooperState::Armed:    return "ARMED";
            case LooperState::Recording:return "REC";
            case LooperState::Playing:  return "PLAY";
            case LooperState::Overdubbing:  return "OVD";
            case LooperState::Stopped:    return "MUTED";
        }
        return "";
    }
}

MainComponent::MainComponent()
{
    setLookAndFeel(&laf);
    setWantsKeyboardFocus(true);

    // Top header controls
    autoFxToggle.setToggleState(true, juce::dontSendNotification);
    addAndMakeVisible(autoFxToggle);

    midiLearnBtn.setClickingTogglesState(true);
    midiLearnBtn.setColour(juce::TextButton::buttonColourId, theme::card);
    midiLearnBtn.setColour(juce::TextButton::buttonOnColourId, theme::amber.withAlpha(0.28f));
    midiLearnBtn.onClick = [this] {
        midiLearnArmed = midiLearnBtn.getToggleState();
        if (midiLearnArmed)
        {
            engine.getMidiMap().beginLearn(MidiTarget::VoxGain);
            midiStatusLbl.setText("MIDI LEARN: Move SMC-Mixer fader/button...", juce::dontSendNotification);
            midiStatusLbl.setColour(juce::Label::textColourId, theme::amber);
        }
        else
        {
            engine.getMidiMap().cancelLearn();
            midiStatusLbl.setText("MIDI READY (SMC-Mixer default CCs)", juce::dontSendNotification);
            midiStatusLbl.setColour(juce::Label::textColourId, theme::muted);
        }
    };
    addAndMakeVisible(midiLearnBtn);

    mcModeBtn.setClickingTogglesState(true);
    mcModeBtn.setColour(juce::TextButton::buttonColourId, theme::card);
    mcModeBtn.setColour(juce::TextButton::buttonOnColourId, theme::amber.withAlpha(0.30f));
    mcModeBtn.onClick = [this] {
        engine.setMcMode(mcModeBtn.getToggleState());
        toastText = engine.isMcMode() ? "MC MODE ON - Dry Vocal Active" : "MC MODE OFF - Vocal Chain Active";
        toastCountdown = 45;
    };
    addAndMakeVisible(mcModeBtn);

    guestBtn.setClickingTogglesState(true);
    guestBtn.setColour(juce::TextButton::buttonColourId, theme::card);
    guestBtn.setColour(juce::TextButton::buttonOnColourId, theme::cyan.withAlpha(0.26f));
    guestBtn.onClick = [this] {
        engine.setGuestEnabled(guestBtn.getToggleState());
        toastText = engine.isGuestEnabled() ? "GUEST IN 2 ON" : "GUEST IN 2 OFF";
        toastCountdown = 40;
    };
    addAndMakeVisible(guestBtn);

    recMixBtn.setClickingTogglesState(true);
    recMixBtn.setColour(juce::TextButton::buttonColourId, theme::card);
    recMixBtn.setColour(juce::TextButton::buttonOnColourId, theme::red.withAlpha(0.36f));
    recMixBtn.onClick = [this] {
        if (recMixBtn.getToggleState())
        {
            if (engine.startRecording())
            {
                recMixBtn.setButtonText("STOP REC");
                toastText = "REC: " + engine.getLastRecordingFile().getFileName();
                toastCountdown = 70;
            }
            else
            {
                recMixBtn.setToggleState(false, juce::dontSendNotification);
                toastText = "REC FAILED - Check Music folder";
                toastCountdown = 70;
            }
        }
        else
        {
            engine.stopRecording();
            recMixBtn.setButtonText("REC MIX");
            toastText = "SAVED: " + engine.getLastRecordingFile().getFileName();
            toastCountdown = 80;
        }
    };
    addAndMakeVisible(recMixBtn);

    audioBtn.setColour(juce::TextButton::buttonColourId, theme::card);
    audioBtn.onClick = [this] { showAudioSettingsPopover(); };
    addAndMakeVisible(audioBtn);

    stageBtn.setClickingTogglesState(true);
    stageBtn.setColour(juce::TextButton::buttonColourId, theme::card);
    stageBtn.setColour(juce::TextButton::buttonOnColourId, theme::cyan.withAlpha(0.28f));
    stageBtn.onClick = [this] {
        stageMode = stageBtn.getToggleState();
        if (auto* win = findParentComponentOfClass<juce::DocumentWindow>())
            win->setFullScreen(stageMode);
    };
    addAndMakeVisible(stageBtn);

    // 5 navigation tabs
    const char* tabNames[5] = { "LIVE DECK", "VOCAL CHAIN", "BGM", "MASTER", "SOUNDPAD" };
    for (int i = 0; i < 5; ++i)
    {
        auto& b = tabBtns[static_cast<std::size_t>(i)];
        b.setButtonText(tabNames[i]);
        b.setClickingTogglesState(true);
        b.setColour(juce::TextButton::buttonColourId, theme::surface);
        b.setColour(juce::TextButton::buttonOnColourId, theme::cyan.withAlpha(0.22f));
        b.onClick = [this, i] { switchTab(static_cast<Tab>(i)); };
        addAndMakeVisible(b);
    }

    // Live Deck sliders
    auto setupDeckSlider = [this](juce::Slider& s, double initial, juce::Colour col, std::function<void(float)> fn) {
        s.setSliderStyle(juce::Slider::LinearVertical);
        s.setRange(-60.0, 6.0, 0.5);
        s.setValue(initial, juce::dontSendNotification);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 58, 18);
        s.setColour(juce::Slider::trackColourId, col);
        s.setColour(juce::Slider::textBoxTextColourId, theme::text);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.textFromValueFunction = [](double v) { return formatDb(static_cast<float>(v)); };
        s.onValueChange = [fn = std::move(fn), &s] { fn(static_cast<float>(s.getValue())); };
        addAndMakeVisible(s);
    };

    setupDeckSlider(deckVoxSlider,    0.0,  theme::cyan,    [this](float d) { engine.setVoxGainDb(d); });
    setupDeckSlider(deckBgmSlider,   -6.0,  theme::amber,   [this](float d) { engine.setBgmGainDb(d); });
    setupDeckSlider(deckPadSlider,    0.0,  theme::emerald, [this](float d) { engine.setPadGainDb(d); });
    setupDeckSlider(deckMasterSlider, 0.0,  theme::text,    [this](float d) { engine.setMasterGainDb(d); });

    deckVoxMute.setClickingTogglesState(true);
    deckVoxMute.setColour(juce::TextButton::buttonColourId, theme::card);
    deckVoxMute.setColour(juce::TextButton::buttonOnColourId, theme::red.withAlpha(0.42f));
    deckVoxMute.onClick = [this] { engine.setVoxMuted(deckVoxMute.getToggleState()); };
    addAndMakeVisible(deckVoxMute);

    deckBgmMute.setClickingTogglesState(true);
    deckBgmMute.setColour(juce::TextButton::buttonColourId, theme::card);
    deckBgmMute.setColour(juce::TextButton::buttonOnColourId, theme::red.withAlpha(0.42f));
    deckBgmMute.onClick = [this] { engine.setBgmMuted(deckBgmMute.getToggleState()); };
    addAndMakeVisible(deckBgmMute);

    // Choir Looper controls
    autoTrimToggle.setToggleState(true, juce::dontSendNotification);
    autoTrimToggle.onClick = [this] { engine.getLooper().setAutoTrim(autoTrimToggle.getToggleState()); };
    addAndMakeVisible(autoTrimToggle);

    autoArmToggle.setToggleState(true, juce::dontSendNotification);
    autoArmToggle.onClick = [this] { engine.getLooper().setAutoArm(autoArmToggle.getToggleState()); };
    addAndMakeVisible(autoArmToggle);

    allSyncBtn.setColour(juce::TextButton::buttonColourId, theme::cyan.withAlpha(0.24f));
    allSyncBtn.setColour(juce::TextButton::textColourOffId, theme::cyan);
    allSyncBtn.onClick = [this] { engine.getLooper().toggleAllSync(); };
    addAndMakeVisible(allSyncBtn);

    const char* looperLabels[3] = { "F1 - LOW [L]", "F2 - HARM [C]", "F3 - HIGH [R]" };
    for (int i = 0; i < ChoirLooper::kNumLayers; ++i)
    {
        auto& st = looperStrips[static_cast<std::size_t>(i)];
        st.ovdBtn.setButtonText("OVD");
        st.ovdBtn.setColour(juce::TextButton::buttonColourId, theme::card);
        st.ovdBtn.onClick = [this, i] { engine.getLooper().toggleOverdub(i); };
        addAndMakeVisible(st.ovdBtn);

        st.clrBtn.setButtonText("CLR");
        st.clrBtn.setColour(juce::TextButton::buttonColourId, theme::card);
        st.clrBtn.onClick = [this, i] { engine.getLooper().clearLayer(i); };
        addAndMakeVisible(st.clrBtn);

        st.triggerBtn.setButtonText(looperLabels[i]);
        st.triggerBtn.setColour(juce::TextButton::buttonColourId, theme::surface);
        st.triggerBtn.onClick = [this, i] { engine.getLooper().triggerLayer(i); };
        addAndMakeVisible(st.triggerBtn);
    }

    for (int i = 0; i < 4; ++i)
    {
        auto& qb = quickPadBtns[static_cast<std::size_t>(i)];
        const auto& pad = engine.getSoundpad().getPad(i);
        qb.setButtonText(pad.keyHint + "  " + pad.label);
        qb.setColour(juce::TextButton::buttonColourId, theme::card);
        qb.onClick = [this, i] { engine.getSoundpad().triggerPad(i); };
        addAndMakeVisible(qb);
    }

    // Cue controls
    cueTimerLbl.setText("00:00.0", juce::dontSendNotification);
    cueTimerLbl.setFont(juce::Font(juce::FontOptions(42.0f, juce::Font::bold)));
    cueTimerLbl.setColour(juce::Label::textColourId, theme::cyan);
    cueTimerLbl.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(cueTimerLbl);

    cueNextLbl.setText(engine.getCues().getNextCueBanner(), juce::dontSendNotification);
    cueNextLbl.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    cueNextLbl.setColour(juce::Label::textColourId, theme::amber);
    cueNextLbl.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(cueNextLbl);

    cuePlayBtn.setColour(juce::TextButton::buttonColourId, theme::emerald.withAlpha(0.24f));
    cuePlayBtn.setColour(juce::TextButton::textColourOffId, theme::emerald);
    cuePlayBtn.onClick = [this] { engine.getCues().togglePlay(); };
    addAndMakeVisible(cuePlayBtn);

    cueDryBtn.setColour(juce::TextButton::buttonColourId, theme::card);
    cueDryBtn.onClick = [this] {
        mcModeBtn.setToggleState(!mcModeBtn.getToggleState(), juce::sendNotification);
    };
    addAndMakeVisible(cueDryBtn);

    cueResetBtn.setColour(juce::TextButton::buttonColourId, theme::card);
    cueResetBtn.onClick = [this] { engine.getCues().reset(); };
    addAndMakeVisible(cueResetBtn);

    midiStatusLbl.setText("MIDI READY (SMC-Mixer default CCs)", juce::dontSendNotification);
    midiStatusLbl.setFont(juce::Font(juce::FontOptions(11.5f)));
    midiStatusLbl.setColour(juce::Label::textColourId, theme::muted);
    addAndMakeVisible(midiStatusLbl);

    // Vocal / BGM / Master slot cards
    for (int i = 0; i < ChainConfig::kVocalSlots; ++i)
        setupSlotCard(vocalCards[static_cast<std::size_t>(i)], SlotBus::Vocal, i, engine.getChain().vocalSlots[static_cast<std::size_t>(i)]);
    for (int i = 0; i < ChainConfig::kBgmSlots; ++i)
        setupSlotCard(bgmCards[static_cast<std::size_t>(i)], SlotBus::Bgm, i, engine.getChain().bgmSlots[static_cast<std::size_t>(i)]);
    for (int i = 0; i < ChainConfig::kMasterSlots; ++i)
        setupSlotCard(masterCards[static_cast<std::size_t>(i)], SlotBus::Master, i, engine.getChain().masterSlots[static_cast<std::size_t>(i)]);

    // Built-in 01 GATE controls (widened 62px text boxes -> zero truncation!)
    auto setupGateKnob = [this](juce::Slider& s, juce::Label& lbl, const char* name,
                                double minV, double maxV, double defV, const char* suffix,
                                std::function<void(float)> fn) {
        lbl.setText(name, juce::dontSendNotification);
        lbl.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        lbl.setColour(juce::Label::textColourId, theme::muted);
        addAndMakeVisible(lbl);

        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setRange(minV, maxV, 0.5);
        s.setValue(defV, juce::dontSendNotification);
        s.setTextValueSuffix(suffix);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 62, 18);
        s.setColour(juce::Slider::trackColourId, theme::emerald);
        s.setColour(juce::Slider::textBoxTextColourId, theme::text);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.onValueChange = [fn = std::move(fn), &s] { fn(static_cast<float>(s.getValue())); };
        addAndMakeVisible(s);
    };

    setupGateKnob(gateUi.thr, gateUi.thrLbl, "THR", -80.0, 0.0,   -42.0, " dB", [this](float v) { engine.getBuiltInGate().setThresholdDb(v); });
    setupGateKnob(gateUi.atk, gateUi.atkLbl, "ATK",   0.1, 30.0,    2.0, " ms", [this](float v) { engine.getBuiltInGate().setAttackMs(v); });
    setupGateKnob(gateUi.hld, gateUi.hldLbl, "HLD",   0.0, 500.0,  80.0, " ms", [this](float v) { engine.getBuiltInGate().setHoldMs(v); });
    setupGateKnob(gateUi.rel, gateUi.relLbl, "REL",  10.0, 600.0, 120.0, " ms", [this](float v) { engine.getBuiltInGate().setReleaseMs(v); });
    setupGateKnob(gateUi.rng, gateUi.rngLbl, "RNG", -80.0, 0.0,   -40.0, " dB", [this](float v) { engine.getBuiltInGate().setRangeDb(v); });

    gateUi.stateLbl.setText("GATE CLOSED", juce::dontSendNotification);
    gateUi.stateLbl.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    gateUi.stateLbl.setColour(juce::Label::textColourId, theme::amber);
    addAndMakeVisible(gateUi.stateLbl);

    // Soundpad tab (8 pads Q/W/E/R/A/S/D/F)
    for (int i = 0; i < SoundpadEngine::kNumPads; ++i)
    {
        auto& pc = padCards[static_cast<std::size_t>(i)];
        const auto& pad = engine.getSoundpad().getPad(i);

        pc.triggerBtn.setButtonText(pad.keyHint + "  -  " + pad.label);
        pc.triggerBtn.setColour(juce::TextButton::buttonColourId, theme::card);
        pc.triggerBtn.onClick = [this, i] { engine.getSoundpad().triggerPad(i); };
        addAndMakeVisible(pc.triggerBtn);

        pc.loadBtn.setButtonText("LOAD .WAV");
        pc.loadBtn.setColour(juce::TextButton::buttonColourId, theme::surface);
        pc.loadBtn.onClick = [this, i] {
            fileChooser = std::make_unique<juce::FileChooser>(
                "Select Soundpad Audio File",
                juce::File::getSpecialLocation(juce::File::userMusicDirectory),
                "*.wav;*.mp3;*.aiff;*.flac");
            fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this, i](const juce::FileChooser& fc) {
                    auto f = fc.getResult();
                    if (f.existsAsFile() && engine.getSoundpad().loadFile(i, f))
                    {
                        const auto& p = engine.getSoundpad().getPad(i);
                        padCards[static_cast<std::size_t>(i)].triggerBtn.setButtonText(p.keyHint + "  -  " + p.label);
                        padCards[static_cast<std::size_t>(i)].fileLbl.setText(p.fileName, juce::dontSendNotification);
                        if (i < 4)
                            quickPadBtns[static_cast<std::size_t>(i)].setButtonText(p.keyHint + "  " + p.label);
                    }
                });
        };
        addAndMakeVisible(pc.loadBtn);

        pc.loopBtn.setButtonText(pad.loopMode ? "LOOP" : "ONE-SHOT");
        pc.loopBtn.setClickingTogglesState(true);
        pc.loopBtn.setToggleState(pad.loopMode, juce::dontSendNotification);
        pc.loopBtn.setColour(juce::TextButton::buttonColourId, theme::surface);
        pc.loopBtn.setColour(juce::TextButton::buttonOnColourId, theme::cyan.withAlpha(0.28f));
        pc.loopBtn.onClick = [this, i] {
            engine.getSoundpad().toggleLoopMode(i);
            const bool lp = engine.getSoundpad().getPad(i).loopMode;
            padCards[static_cast<std::size_t>(i)].loopBtn.setButtonText(lp ? "LOOP" : "ONE-SHOT");
        };
        addAndMakeVisible(pc.loopBtn);

        pc.fileLbl.setText("No file loaded", juce::dontSendNotification);
        pc.fileLbl.setFont(juce::Font(juce::FontOptions(11.0f)));
        pc.fileLbl.setColour(juce::Label::textColourId, theme::muted);
        pc.fileLbl.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(pc.fileLbl);
    }

    padMasterVolLbl.setText("PAD VOL", juce::dontSendNotification);
    padMasterVolLbl.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    padMasterVolLbl.setColour(juce::Label::textColourId, theme::muted);
    addAndMakeVisible(padMasterVolLbl);

    padMasterVolSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    padMasterVolSlider.setRange(-48.0, 6.0, 0.5);
    padMasterVolSlider.setValue(0.0, juce::dontSendNotification);
    padMasterVolSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 22);
    padMasterVolSlider.setColour(juce::Slider::trackColourId, theme::emerald);
    padMasterVolSlider.textFromValueFunction = [](double v) { return formatDb(static_cast<float>(v)); };
    padMasterVolSlider.onValueChange = [this] {
        engine.setPadGainDb(static_cast<float>(padMasterVolSlider.getValue()));
        deckPadSlider.setValue(padMasterVolSlider.getValue(), juce::dontSendNotification);
    };
    addAndMakeVisible(padMasterVolSlider);

    autoDuckToggle.setToggleState(true, juce::dontSendNotification);
    autoDuckToggle.onClick = [this] { engine.setAutoDuckBgm(autoDuckToggle.getToggleState()); };
    addAndMakeVisible(autoDuckToggle);

    stopAllPadsBtn.setColour(juce::TextButton::buttonColourId, theme::red.withAlpha(0.28f));
    stopAllPadsBtn.setColour(juce::TextButton::textColourOffId, theme::text);
    stopAllPadsBtn.onClick = [this] { engine.getSoundpad().stopAll(); };
    addAndMakeVisible(stopAllPadsBtn);

    // Wire MIDI feedback to UI
    engine.onMidiLearned = [this](int cc, MidiTarget) {
        midiLearnBtn.setToggleState(false, juce::dontSendNotification);
        midiLearnArmed = false;
        midiStatusLbl.setText("LEARNED CC #" + juce::String(cc) + " -> Saved!", juce::dontSendNotification);
        midiStatusLbl.setColour(juce::Label::textColourId, theme::emerald);
    };

    engine.onMidiTargetEvent = [this](MidiTarget t, int) {
        if (t == MidiTarget::VoxGain)    deckVoxSlider.setValue(engine.getVoxGainDb(), juce::dontSendNotification);
        if (t == MidiTarget::BgmGain)    deckBgmSlider.setValue(engine.getBgmGainDb(), juce::dontSendNotification);
        if (t == MidiTarget::PadGain)    deckPadSlider.setValue(engine.getPadGainDb(), juce::dontSendNotification);
        if (t == MidiTarget::MasterGain) deckMasterSlider.setValue(engine.getMasterGainDb(), juce::dontSendNotification);
        if (t == MidiTarget::VoxMute)    deckVoxMute.setToggleState(engine.isVoxMuted(), juce::dontSendNotification);
        if (t == MidiTarget::BgmMute)    deckBgmMute.setToggleState(engine.isBgmMuted(), juce::dontSendNotification);
        if (t == MidiTarget::McMode)     mcModeBtn.setToggleState(engine.isMcMode(), juce::dontSendNotification);
        if (t == MidiTarget::GuestToggle)guestBtn.setToggleState(engine.isGuestEnabled(), juce::dontSendNotification);
    };

    switchTab(Tab::LiveDeck);
    setSize(1280, 720);
    startTimerHz(25);
}

MainComponent::~MainComponent()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void MainComponent::setupSlotCard(SlotCard& card, SlotBus bus, int index, const ChainSlotInfo& info)
{
    card.bus = bus;
    card.index = index;

    card.titleLbl.setText(juce::String(index + 1).paddedLeft('0', 2) + "  " + juce::String(info.label), juce::dontSendNotification);
    card.titleLbl.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    card.titleLbl.setColour(juce::Label::textColourId, theme::text);
    addAndMakeVisible(card.titleLbl);

    card.badgeLbl.setText(info.badge, juce::dontSendNotification);
    card.badgeLbl.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    card.badgeLbl.setColour(juce::Label::textColourId, info.isBuiltIn ? theme::emerald : theme::amber);
    card.badgeLbl.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(card.badgeLbl);

    card.bypassBtn.setButtonText(info.bypassed ? "BYP" : "ON");
    card.bypassBtn.setClickingTogglesState(true);
    card.bypassBtn.setToggleState(!info.bypassed, juce::dontSendNotification);
    card.bypassBtn.setColour(juce::TextButton::buttonColourId, theme::card);
    card.bypassBtn.setColour(juce::TextButton::buttonOnColourId, info.isBuiltIn ? theme::emerald.withAlpha(0.32f) : theme::cyan.withAlpha(0.28f));
    card.bypassBtn.onClick = [this, &card, bus, index] {
        bool on = card.bypassBtn.getToggleState();
        card.bypassBtn.setButtonText(on ? "ON" : "BYP");
        if (bus == SlotBus::Vocal)  engine.getChain().vocalSlots[static_cast<std::size_t>(index)].bypassed = !on;
        if (bus == SlotBus::Bgm)    engine.getChain().bgmSlots[static_cast<std::size_t>(index)].bypassed = !on;
        if (bus == SlotBus::Master) engine.getChain().masterSlots[static_cast<std::size_t>(index)].bypassed = !on;
    };
    addAndMakeVisible(card.bypassBtn);

    // Single click opens loaded VST3 editor directly (or launches browser if empty)
    card.openBtn.setButtonText(info.pluginName);
    card.openBtn.setColour(juce::TextButton::buttonColourId, theme::surface);
    card.openBtn.onClick = [this, &card, bus, index] {
        if (engine.hasPluginLoaded(bus, index))
            engine.openPluginEditor(bus, index);
        else
            openVstBrowser(bus, index, card.openBtn);
    };
    addAndMakeVisible(card.openBtn);

    // Dedicated "..." button always opens the searchable VST3 Browser Popup
    card.browseBtn.setButtonText("...");
    card.browseBtn.setTooltip("Browse / replace VST3 plugin");
    card.browseBtn.setColour(juce::TextButton::buttonColourId, theme::card);
    card.browseBtn.onClick = [this, &card, bus, index] {
        openVstBrowser(bus, index, card.browseBtn);
    };
    addAndMakeVisible(card.browseBtn);

    // Parallel mix slider (visible on Vocal 06..08)
    card.mixSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    card.mixSlider.setRange(0.0, 1.0, 0.01);
    card.mixSlider.setValue(info.mix, juce::dontSendNotification);
    card.mixSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    card.mixSlider.setColour(juce::Slider::trackColourId, theme::cyan);
    card.mixSlider.onValueChange = [this, &card, bus, index] {
        if (bus == SlotBus::Vocal)
            engine.getChain().vocalSlots[static_cast<std::size_t>(index)].mix = static_cast<float>(card.mixSlider.getValue());
    };
    addAndMakeVisible(card.mixSlider);
}

void MainComponent::updateSlotCardUi(SlotCard& card, const ChainSlotInfo& info)
{
    card.openBtn.setButtonText(info.pluginName);
    card.badgeLbl.setText(info.isBuiltIn ? "BUILT-IN" : info.badge, juce::dontSendNotification);
    card.badgeLbl.setColour(juce::Label::textColourId, info.isBuiltIn ? theme::emerald : theme::amber);
}

void MainComponent::openVstBrowser(SlotBus bus, int index, juce::Component& targetBtn)
{
    juce::String slotTitle;
    if (bus == SlotBus::Vocal)
        slotTitle = "VOCAL " + juce::String(index + 1).paddedLeft('0', 2) + " " + juce::String(engine.getChain().vocalSlots[static_cast<std::size_t>(index)].label);
    else if (bus == SlotBus::Bgm)
        slotTitle = "BGM " + juce::String(index + 1).paddedLeft('0', 2);
    else
        slotTitle = "MASTER " + juce::String(index + 1).paddedLeft('0', 2);

    const bool allowBuiltIn = (bus == SlotBus::Vocal && index == 0);

    auto popup = std::make_unique<VstBrowserPopup>(
        engine.getPluginHost(),
        slotTitle,
        allowBuiltIn,
        [this, bus, index](const juce::PluginDescription& desc) {
            juce::String err;
            if (engine.loadPluginIntoSlot(bus, index, desc, err))
            {
                if (bus == SlotBus::Vocal)  updateSlotCardUi(vocalCards[static_cast<std::size_t>(index)],  engine.getChain().vocalSlots[static_cast<std::size_t>(index)]);
                if (bus == SlotBus::Bgm)    updateSlotCardUi(bgmCards[static_cast<std::size_t>(index)],    engine.getChain().bgmSlots[static_cast<std::size_t>(index)]);
                if (bus == SlotBus::Master) updateSlotCardUi(masterCards[static_cast<std::size_t>(index)], engine.getChain().masterSlots[static_cast<std::size_t>(index)]);
                toastText = "LOADED: " + desc.name + " (click slot to open UI)";
                toastCountdown = 70;
                refreshVisibility();
            }
            else
            {
                toastText = "LOAD ERROR: " + err;
                toastCountdown = 80;
            }
        },
        [this] {
            engine.clearSlotToBuiltInGate();
            updateSlotCardUi(vocalCards[0], engine.getChain().vocalSlots[0]);
            toastText = "01 GATE -> BUILT-IN ZERO-LATENCY GATE";
            toastCountdown = 60;
            refreshVisibility();
        });

    juce::CallOutBox::launchAsynchronously(std::move(popup), targetBtn.getScreenBounds(), nullptr);
}

void MainComponent::showAudioSettingsPopover()
{
    auto panel = std::make_unique<juce::Component>();
    panel->setSize(520, 400);

    auto selector = std::make_unique<juce::AudioDeviceSelectorComponent>(
        engine.getDeviceManager(), 0, 2, 0, 2, true, false, true, false);
    selector->setBounds(10, 10, 500, 330);
    auto* selPtr = selector.get();
    panel->addAndMakeVisible(selPtr);

    auto statusLbl = std::make_unique<juce::Label>();
    statusLbl->setText(juce::String(engine.getPluginHost().getKnownPlugins().getNumTypes()) + " VST3 plugins cached",
                       juce::dontSendNotification);
    statusLbl->setColour(juce::Label::textColourId, theme::muted);
    statusLbl->setBounds(16, 354, 260, 28);
    auto* lblPtr = statusLbl.get();
    panel->addAndMakeVisible(lblPtr);

    auto scanBtn = std::make_unique<juce::TextButton>("RESCAN VST3 (SAFE)");
    scanBtn->setColour(juce::TextButton::buttonColourId, theme::cyan.withAlpha(0.26f));
    scanBtn->setBounds(330, 352, 174, 32);
    auto* btnPtr = scanBtn.get();
    scanBtn->onClick = [this, safeLbl = juce::Component::SafePointer<juce::Label>(lblPtr),
                        safeBtn = juce::Component::SafePointer<juce::TextButton>(btnPtr)] {
        if (safeBtn != nullptr) safeBtn->setEnabled(false);
        engine.getPluginHost().startSafeScanAsync([safeLbl, safeBtn](const juce::String& msg, bool done) {
            if (safeLbl != nullptr) safeLbl->setText(msg, juce::dontSendNotification);
            if (done && safeBtn != nullptr) safeBtn->setEnabled(true);
        });
    };
    panel->addAndMakeVisible(btnPtr);

    // Ownership wrapper so children live inside the CallOutBox component tree
    struct Holder : public juce::Component
    {
        std::unique_ptr<juce::Component> root;
        std::unique_ptr<juce::AudioDeviceSelectorComponent> sel;
        std::unique_ptr<juce::Label> lbl;
        std::unique_ptr<juce::TextButton> btn;
        Holder(std::unique_ptr<juce::Component> r,
               std::unique_ptr<juce::AudioDeviceSelectorComponent> s,
               std::unique_ptr<juce::Label> l,
               std::unique_ptr<juce::TextButton> b)
            : root(std::move(r)), sel(std::move(s)), lbl(std::move(l)), btn(std::move(b))
        {
            setSize(520, 400);
            addAndMakeVisible(*sel);
            addAndMakeVisible(*lbl);
            addAndMakeVisible(*btn);
        }
    };

    auto holder = std::make_unique<Holder>(std::move(panel), std::move(selector), std::move(statusLbl), std::move(scanBtn));
    juce::CallOutBox::launchAsynchronously(std::move(holder), audioBtn.getScreenBounds(), nullptr);
}

void MainComponent::switchTab(Tab tab)
{
    currentTab = tab;
    for (int i = 0; i < 5; ++i)
        tabBtns[static_cast<std::size_t>(i)].setToggleState(i == static_cast<int>(tab), juce::dontSendNotification);
    refreshVisibility();
    resized();
    repaint();
}

void MainComponent::refreshVisibility()
{
    const bool isDeck   = (currentTab == Tab::LiveDeck);
    const bool isVocal  = (currentTab == Tab::VocalChain);
    const bool isBgm    = (currentTab == Tab::Bgm);
    const bool isMaster = (currentTab == Tab::Master);
    const bool isPad    = (currentTab == Tab::Soundpad);

    deckVoxSlider.setVisible(isDeck);
    deckBgmSlider.setVisible(isDeck);
    deckPadSlider.setVisible(isDeck);
    deckMasterSlider.setVisible(isDeck);
    deckVoxMute.setVisible(isDeck);
    deckBgmMute.setVisible(isDeck);
    autoTrimToggle.setVisible(isDeck);
    autoArmToggle.setVisible(isDeck);
    allSyncBtn.setVisible(isDeck);
    for (auto& ls : looperStrips)
    {
        ls.ovdBtn.setVisible(isDeck);
        ls.clrBtn.setVisible(isDeck);
        ls.triggerBtn.setVisible(isDeck);
    }
    for (auto& qb : quickPadBtns)
        qb.setVisible(isDeck);
    cueTimerLbl.setVisible(isDeck);
    cueNextLbl.setVisible(isDeck);
    cuePlayBtn.setVisible(isDeck);
    cueDryBtn.setVisible(isDeck);
    cueResetBtn.setVisible(isDeck);
    midiStatusLbl.setVisible(isDeck);

    auto setCardsVisible = [](auto& arr, bool vis) {
        for (auto& c : arr)
        {
            c.titleLbl.setVisible(vis);
            c.badgeLbl.setVisible(vis);
            c.bypassBtn.setVisible(vis);
            c.openBtn.setVisible(vis);
            c.browseBtn.setVisible(vis);
            c.mixSlider.setVisible(vis && c.bus == SlotBus::Vocal && c.index >= 5);
        }
    };
    setCardsVisible(vocalCards, isVocal);
    setCardsVisible(bgmCards, isBgm);
    setCardsVisible(masterCards, isMaster);

    const bool showBuiltInGate = isVocal && engine.getChain().vocalSlots[0].isBuiltIn;
    gateUi.thr.setVisible(showBuiltInGate);    gateUi.thrLbl.setVisible(showBuiltInGate);
    gateUi.atk.setVisible(showBuiltInGate);    gateUi.atkLbl.setVisible(showBuiltInGate);
    gateUi.hld.setVisible(showBuiltInGate);    gateUi.hldLbl.setVisible(showBuiltInGate);
    gateUi.rel.setVisible(showBuiltInGate);    gateUi.relLbl.setVisible(showBuiltInGate);
    gateUi.rng.setVisible(showBuiltInGate);    gateUi.rngLbl.setVisible(showBuiltInGate);
    gateUi.stateLbl.setVisible(showBuiltInGate);

    for (auto& pc : padCards)
    {
        pc.triggerBtn.setVisible(isPad);
        pc.loadBtn.setVisible(isPad);
        pc.loopBtn.setVisible(isPad);
        pc.fileLbl.setVisible(isPad);
    }
    padMasterVolSlider.setVisible(isPad);
    padMasterVolLbl.setVisible(isPad);
    autoDuckToggle.setVisible(isPad);
    stopAllPadsBtn.setVisible(isPad);
}

void MainComponent::timerCallback()
{
    const auto fired = engine.getCues().advance(1.0 / 25.0);
    if (autoFxToggle.getToggleState())
    {
        for (const auto& c : fired)
        {
            toastText = "CUE: " + juce::String(c.action);
            toastCountdown = 55;
        }
    }

    cueTimerLbl.setText(engine.getCues().getFormattedClock(), juce::dontSendNotification);
    cueNextLbl.setText(engine.getCues().getNextCueBanner(), juce::dontSendNotification);

    const bool gateOpen = engine.getBuiltInGate().isOpen();
    gateUi.stateLbl.setText(gateOpen ? "GATE OPEN" : "GATE CLOSED", juce::dontSendNotification);
    gateUi.stateLbl.setColour(juce::Label::textColourId, gateOpen ? theme::emerald : theme::amber);

    // Highlight active Soundpad buttons
    for (int i = 0; i < SoundpadEngine::kNumPads; ++i)
    {
        const bool playing = engine.getSoundpad().getPad(i).isPlaying;
        padCards[static_cast<std::size_t>(i)].triggerBtn.setColour(
            juce::TextButton::buttonColourId, playing ? theme::emerald.withAlpha(0.32f) : theme::card);
        if (i < 4)
            quickPadBtns[static_cast<std::size_t>(i)].setColour(
                juce::TextButton::buttonColourId, playing ? theme::emerald.withAlpha(0.32f) : theme::card);
    }

    // Highlight looper layer state
    for (int i = 0; i < ChoirLooper::kNumLayers; ++i)
    {
        const auto st = engine.getLooper().getLayer(i).state;
        const char* base = i == 0 ? "F1 - LOW [L]" : (i == 1 ? "F2 - HARM [C]" : "F3 - HIGH [R]");
        looperStrips[static_cast<std::size_t>(i)].triggerBtn.setButtonText(
            juce::String(base) + (st == LooperState::Empty ? "" : ("  [" + juce::String(looperStateText(st)) + "]")));
    }

    if (toastCountdown > 0)
        --toastCountdown;

    repaint();
}

bool MainComponent::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)  { engine.getCues().togglePlay(); return true; }
    if (key == juce::KeyPress::escapeKey) { engine.getSoundpad().stopAll(); return true; }
    if (key == juce::KeyPress::F1Key)     { engine.getLooper().triggerLayer(0); return true; }
    if (key == juce::KeyPress::F2Key)     { engine.getLooper().triggerLayer(1); return true; }
    if (key == juce::KeyPress::F3Key)     { engine.getLooper().triggerLayer(2); return true; }
    if (key == juce::KeyPress::F4Key)     { engine.getLooper().toggleAllSync(); return true; }
    if (key == juce::KeyPress::F10Key)    { guestBtn.triggerClick(); return true; }
    if (key == juce::KeyPress::F11Key)    { stageBtn.triggerClick(); return true; }
    if (key == juce::KeyPress::F12Key)    { mcModeBtn.triggerClick(); return true; }

    const juce::juce_wchar ch = juce::CharacterFunctions::toUpperCase(key.getTextCharacter());
    const juce::juce_wchar padKeys[8] = { 'Q', 'W', 'E', 'R', 'A', 'S', 'D', 'F' };
    for (int i = 0; i < 8; ++i)
    {
        if (ch == padKeys[i])
        {
            engine.getSoundpad().triggerPad(i);
            return true;
        }
    }
    return false;
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(theme::bg);

    // Top bar background
    g.setColour(theme::surface);
    g.fillRect(0, 0, getWidth(), 56);
    g.setColour(theme::border);
    g.drawLine(0.0f, 56.0f, static_cast<float>(getWidth()), 56.0f);

    // Brand mark
    g.setColour(theme::text);
    g.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::bold)));
    g.drawText("GLADVOX", 20, 10, 120, 24, juce::Justification::centredLeft);

    g.setColour(theme::cyan);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("v0.2.1  |  " + engine.getAudioStatusText(), 20, 32, 340, 16, juce::Justification::centredLeft);

    // Toast notification pill
    if (toastCountdown > 0 && toastText.isNotEmpty())
    {
        auto toastArea = juce::Rectangle<float>(static_cast<float>(getWidth() / 2 - 190), 64.0f, 380.0f, 26.0f);
        g.setColour(theme::card);
        g.fillRoundedRectangle(toastArea, 6.0f);
        g.setColour(theme::cyan.withAlpha(0.75f));
        g.drawRoundedRectangle(toastArea, 6.0f, 1.0f);
        g.setColour(theme::text);
        g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        g.drawText(toastText, toastArea.toNearestInt(), juce::Justification::centred, true);
    }

    auto body = getLocalBounds().withTrimmedTop(104).reduced(16, 12);

    if (currentTab == Tab::LiveDeck)
    {
        paintLiveDeck(g, body);
    }
    else if (currentTab == Tab::VocalChain)
    {
        paintChainHeader(g, body, "VOCAL CHAIN [8]", "01 GATE BUILT-IN (zero-latency) | 02-05 SERIES VST3 | 06-08 PARALLEL SEND VST3");
        for (int i = 0; i < ChainConfig::kVocalSlots; ++i)
        {
            const auto& card = vocalCards[static_cast<std::size_t>(i)];
            auto r = juce::Rectangle<int>(card.titleLbl.getX() - 10, card.titleLbl.getY() - 8,
                                          card.bypassBtn.getWidth() + 20,
                                          (card.openBtn.getBottom() + (i >= 5 ? 30 : 12)) - (card.titleLbl.getY() - 8)).toFloat();
            g.setColour(theme::surface);
            g.fillRoundedRectangle(r, 10.0f);
            g.setColour(i == 0 && engine.getChain().vocalSlots[0].isBuiltIn ? theme::emerald.withAlpha(0.65f) : theme::borderHi);
            g.drawRoundedRectangle(r, 10.0f, 1.0f);
        }
    }
    else if (currentTab == Tab::Bgm)
    {
        paintChainHeader(g, body, "BGM / BACKING [6]", "External VST3 insert chain for backing tracks & streams");
        for (const auto& card : bgmCards)
        {
            auto r = juce::Rectangle<int>(card.titleLbl.getX() - 10, card.titleLbl.getY() - 8,
                                          card.bypassBtn.getWidth() + 20,
                                          (card.openBtn.getBottom() + 14) - (card.titleLbl.getY() - 8)).toFloat();
            g.setColour(theme::surface);
            g.fillRoundedRectangle(r, 10.0f);
            g.setColour(theme::borderHi);
            g.drawRoundedRectangle(r, 10.0f, 1.0f);
        }
    }
    else if (currentTab == Tab::Master)
    {
        paintChainHeader(g, body, "MASTER BUS [6]", "External VST3 mastering chain (glue comp, EQ, limiter)");
        for (const auto& card : masterCards)
        {
            auto r = juce::Rectangle<int>(card.titleLbl.getX() - 10, card.titleLbl.getY() - 8,
                                          card.bypassBtn.getWidth() + 20,
                                          (card.openBtn.getBottom() + 14) - (card.titleLbl.getY() - 8)).toFloat();
            g.setColour(theme::surface);
            g.fillRoundedRectangle(r, 10.0f);
            g.setColour(theme::borderHi);
            g.drawRoundedRectangle(r, 10.0f, 1.0f);
        }
    }
    else if (currentTab == Tab::Soundpad)
    {
        paintChainHeader(g, body, "SOUNDPAD [8]", "Press Q/W/E/R/A/S/D/F to trigger, ESC to stop all");
        for (const auto& pc : padCards)
        {
            auto r = juce::Rectangle<int>(pc.triggerBtn.getX() - 8, pc.triggerBtn.getY() - 8,
                                          pc.triggerBtn.getWidth() + 16,
                                          pc.loopBtn.getBottom() - pc.triggerBtn.getY() + 16).toFloat();
            g.setColour(theme::surface);
            g.fillRoundedRectangle(r, 10.0f);
            g.setColour(theme::borderHi);
            g.drawRoundedRectangle(r, 10.0f, 1.0f);
        }
    }
}

void MainComponent::paintChainHeader(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, const juce::String& sub)
{
    g.setColour(theme::text);
    g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
    g.drawText(title, area.getX(), area.getY(), 260, 22, juce::Justification::centredLeft);

    g.setColour(theme::muted);
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawText(sub, area.getX() + 180, area.getY(), area.getWidth() - 180, 22, juce::Justification::centredRight);
}

void MainComponent::paintMeter(juce::Graphics& g, juce::Rectangle<float> bounds, float peak, const juce::String& label, const juce::String& dbText)
{
    g.setColour(theme::card);
    g.fillRoundedRectangle(bounds, 4.0f);

    const float norm = juce::jlimit(0.0f, 1.0f, peak);
    const float fillH = bounds.getHeight() * norm;
    auto bar = bounds.withTop(bounds.getBottom() - fillH);
    g.setColour(norm > 0.92f ? theme::red : (norm > 0.72f ? theme::amber : theme::emerald));
    g.fillRoundedRectangle(bar, 4.0f);

    g.setColour(theme::muted);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText(label, static_cast<int>(bounds.getX() - 18), static_cast<int>(bounds.getY() - 22), 54, 18, juce::Justification::centred);

    g.setColour(theme::text);
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    g.drawText(dbText, static_cast<int>(bounds.getX() - 18), static_cast<int>(bounds.getBottom() + 4), 54, 14, juce::Justification::centred);
}

void MainComponent::paintLiveDeck(juce::Graphics& g, juce::Rectangle<int> area)
{
    const int gap = 14;
    const int leftW = 330;
    const int rightW = 340;
    const int centerW = area.getWidth() - leftW - rightW - gap * 2;

    auto leftCard   = juce::Rectangle<float>(static_cast<float>(area.getX()), static_cast<float>(area.getY()), static_cast<float>(leftW), static_cast<float>(area.getHeight()));
    auto centerCard = juce::Rectangle<float>(leftCard.getRight() + gap, leftCard.getY(), static_cast<float>(centerW), leftCard.getHeight());
    auto rightCard  = juce::Rectangle<float>(centerCard.getRight() + gap, leftCard.getY(), static_cast<float>(rightW), leftCard.getHeight());

    for (auto* c : { &leftCard, &centerCard, &rightCard })
    {
        g.setColour(theme::surface);
        g.fillRoundedRectangle(*c, 12.0f);
        g.setColour(theme::borderHi);
        g.drawRoundedRectangle(*c, 12.0f, 1.0f);
    }

    g.setColour(theme::muted);
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.drawText("MIXER & METERS",   leftCard.toNearestInt().reduced(16, 12).withHeight(20), juce::Justification::centredLeft);
    g.drawText("CHOIR LOOPER & QUICK PADS", centerCard.toNearestInt().reduced(16, 12).withHeight(20), juce::Justification::centredLeft);
    g.drawText("SONG CUE TIMELINE", rightCard.toNearestInt().reduced(16, 12).withHeight(20), juce::Justification::centredLeft);

    // Live vertical peak meters beside each bus fader
    const int meterTop = area.getY() + 68;
    const int meterH = area.getHeight() - 165;
    paintMeter(g, juce::Rectangle<float>(static_cast<float>(area.getX() + 56),  static_cast<float>(meterTop), 10.0f, static_cast<float>(meterH)), engine.getVoxPeak(),    "VOX",  formatDb(engine.getVoxGainDb()));
    paintMeter(g, juce::Rectangle<float>(static_cast<float>(area.getX() + 132), static_cast<float>(meterTop), 10.0f, static_cast<float>(meterH)), engine.getBgmPeak(),    "BGM",  formatDb(engine.getBgmGainDb()));
    paintMeter(g, juce::Rectangle<float>(static_cast<float>(area.getX() + 208), static_cast<float>(meterTop), 10.0f, static_cast<float>(meterH)), engine.getPadPeak(),    "PAD",  formatDb(engine.getPadGainDb()));
    paintMeter(g, juce::Rectangle<float>(static_cast<float>(area.getX() + 284), static_cast<float>(meterTop), 10.0f, static_cast<float>(meterH)), engine.getMasterPeak(), "MAIN", formatDb(engine.getMasterGainDb()));

    // 01 GATE quick LED badge
    const bool open = engine.getBuiltInGate().isOpen();
    g.setColour(open ? theme::emerald : theme::amber);
    g.fillEllipse(leftCard.getX() + 18.0f, leftCard.getBottom() - 26.0f, 8.0f, 8.0f);
    g.setColour(theme::text);
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.drawText(open ? "01 GATE OPEN" : "01 GATE CLOSED", static_cast<int>(leftCard.getX() + 32), static_cast<int>(leftCard.getBottom() - 32), 180, 20, juce::Justification::centredLeft);
}

void MainComponent::resized()
{
    // Top bar actions (right aligned)
    int rx = getWidth() - 16;
    stageBtn.setBounds(rx - 96, 13, 96, 30);      rx -= 104;
    audioBtn.setBounds(rx - 74, 13, 74, 30);      rx -= 82;
    recMixBtn.setBounds(rx - 88, 13, 88, 30);     rx -= 96;
    guestBtn.setBounds(rx - 100, 13, 100, 30);    rx -= 108;
    mcModeBtn.setBounds(rx - 114, 13, 114, 30);   rx -= 122;
    midiLearnBtn.setBounds(rx - 100, 13, 100, 30);rx -= 108;
    autoFxToggle.setBounds(rx - 94, 13, 94, 30);

    // 5 Tab buttons
    int tx = 16;
    const int tabWidths[5] = { 122, 134, 96, 104, 122 };
    for (int i = 0; i < 5; ++i)
    {
        tabBtns[static_cast<std::size_t>(i)].setBounds(tx, 64, tabWidths[i], 32);
        tx += tabWidths[i] + 8;
    }

    auto body = getLocalBounds().withTrimmedTop(104).reduced(16, 12);

    if (currentTab == Tab::LiveDeck)
    {
        const int gap = 14;
        const int leftW = 330;
        const int rightW = 340;
        const int centerW = body.getWidth() - leftW - rightW - gap * 2;
        const int sliderY = body.getY() + 62;
        const int sliderH = body.getHeight() - 148;

        deckVoxSlider.setBounds(body.getX() + 14,  sliderY, 40, sliderH);
        deckBgmSlider.setBounds(body.getX() + 90,  sliderY, 40, sliderH);
        deckPadSlider.setBounds(body.getX() + 166, sliderY, 40, sliderH);
        deckMasterSlider.setBounds(body.getX() + 242, sliderY, 40, sliderH);

        deckVoxMute.setBounds(body.getX() + 18, body.getBottom() - 62, 34, 24);
        deckBgmMute.setBounds(body.getX() + 94, body.getBottom() - 62, 34, 24);

        const int cx = body.getX() + leftW + gap + 16;
        const int cw = centerW - 32;
        autoTrimToggle.setBounds(cx, body.getY() + 44, 108, 24);
        autoArmToggle.setBounds(cx + 114, body.getY() + 44, 104, 24);
        allSyncBtn.setBounds(cx + cw - 122, body.getY() + 42, 122, 28); // Generous padding!

        const int lGap = 10;
        const int colW = (cw - lGap * 2) / 3;
        for (int i = 0; i < 3; ++i)
        {
            auto& ls = looperStrips[static_cast<std::size_t>(i)];
            const int lx = cx + i * (colW + lGap);
            ls.ovdBtn.setBounds(lx, body.getY() + 86, (colW - 6) / 2, 28);
            ls.clrBtn.setBounds(lx + (colW + 6) / 2, body.getY() + 86, (colW - 6) / 2, 28);
            ls.triggerBtn.setBounds(lx, body.getY() + 124, colW, 56);
        }

        const int pGap = 10;
        const int pqW = (cw - pGap) / 2;
        for (int i = 0; i < 4; ++i)
        {
            const int col = i % 2;
            const int row = i / 2;
            quickPadBtns[static_cast<std::size_t>(i)].setBounds(
                cx + col * (pqW + pGap), body.getBottom() - 128 + row * 56, pqW, 46);
        }

        const int rX = body.getX() + leftW + gap + centerW + gap + 18;
        const int rW = rightW - 36;
        cueTimerLbl.setBounds(rX, body.getY() + 56, rW, 52);
        cueNextLbl.setBounds(rX, body.getY() + 116, rW, 28);
        cuePlayBtn.setBounds(rX, body.getY() + 160, rW, 42);
        cueDryBtn.setBounds(rX, body.getY() + 212, (rW - 8) / 2, 36);
        cueResetBtn.setBounds(rX + (rW + 8) / 2, body.getY() + 212, (rW - 8) / 2, 36);
        midiStatusLbl.setBounds(rX, body.getBottom() - 36, rW, 24);
    }
    else if (currentTab == Tab::VocalChain)
    {
        const int cols = 4;
        const int gap = 12;
        const int cw = (body.getWidth() - gap * (cols - 1)) / cols;
        const int rowH = (body.getHeight() - 48) / 2;

        for (int i = 0; i < ChainConfig::kVocalSlots; ++i)
        {
            auto& card = vocalCards[static_cast<std::size_t>(i)];
            const int col = i % cols;
            const int row = i / cols;
            const int x = body.getX() + col * (cw + gap) + 10;
            const int y = body.getY() + 34 + row * (rowH + 10) + 8;
            const int iw = cw - 20;

            card.titleLbl.setBounds(x, y, iw - 68, 22);
            card.badgeLbl.setBounds(x + iw - 68, y, 68, 22);

            if (i == 0 && engine.getChain().vocalSlots[0].isBuiltIn)
            {
                const int gy = y + 26;
                const int step = 24;
                gateUi.thrLbl.setBounds(x, gy, 32, 20);          gateUi.thr.setBounds(x + 32, gy, iw - 32, 20);
                gateUi.atkLbl.setBounds(x, gy + step, 32, 20);   gateUi.atk.setBounds(x + 32, gy + step, iw - 32, 20);
                gateUi.hldLbl.setBounds(x, gy + step * 2, 32, 20); gateUi.hld.setBounds(x + 32, gy + step * 2, iw - 32, 20);
                gateUi.relLbl.setBounds(x, gy + step * 3, 32, 20); gateUi.rel.setBounds(x + 32, gy + step * 3, iw - 32, 20);
                gateUi.rngLbl.setBounds(x, gy + step * 4, 32, 20); gateUi.rng.setBounds(x + 32, gy + step * 4, iw - 32, 20);
                gateUi.stateLbl.setBounds(x, gy + step * 5 + 2, iw, 16);
            }

            const int by = y + rowH - 86;
            card.bypassBtn.setBounds(x, by, iw, 28);
            card.openBtn.setBounds(x, by + 34, iw - 38, 30);
            card.browseBtn.setBounds(x + iw - 34, by + 34, 34, 30);
            if (i >= 5)
                card.mixSlider.setBounds(x, by + 68, iw, 18);
        }
    }
    else if (currentTab == Tab::Bgm || currentTab == Tab::Master)
    {
        auto& arr = (currentTab == Tab::Bgm) ? bgmCards : masterCards;
        const int cols = 3;
        const int gap = 14;
        const int cw = (body.getWidth() - gap * (cols - 1)) / cols;
        const int rowH = 148;

        for (int i = 0; i < 6; ++i)
        {
            auto& card = arr[static_cast<std::size_t>(i)];
            const int col = i % cols;
            const int row = i / cols;
            const int x = body.getX() + col * (cw + gap) + 10;
            const int y = body.getY() + 40 + row * (rowH + 14) + 8;
            const int iw = cw - 20;

            card.titleLbl.setBounds(x, y, iw - 68, 22);
            card.badgeLbl.setBounds(x + iw - 68, y, 68, 22);
            card.bypassBtn.setBounds(x, y + 40, iw, 30);
            card.openBtn.setBounds(x, y + 78, iw - 38, 32);
            card.browseBtn.setBounds(x + iw - 34, y + 78, 34, 32);
        }
    }
    else if (currentTab == Tab::Soundpad)
    {
        const int cols = 4;
        const int gap = 14;
        const int cw = (body.getWidth() - gap * (cols - 1)) / cols;
        const int rowH = 180;

        for (int i = 0; i < SoundpadEngine::kNumPads; ++i)
        {
            auto& pc = padCards[static_cast<std::size_t>(i)];
            const int col = i % cols;
            const int row = i / cols;
            const int x = body.getX() + col * (cw + gap) + 8;
            const int y = body.getY() + 40 + row * (rowH + 18) + 8;
            const int iw = cw - 16;

            pc.triggerBtn.setBounds(x, y, iw, 82);
            pc.fileLbl.setBounds(x, y + 88, iw, 20);
            pc.loadBtn.setBounds(x, y + 114, (iw - 8) / 2, 30);
            pc.loopBtn.setBounds(x + (iw + 8) / 2, y + 114, (iw - 8) / 2, 30);
        }

        const int fy = body.getBottom() - 40;
        padMasterVolLbl.setBounds(body.getX(), fy, 64, 28);
        padMasterVolSlider.setBounds(body.getX() + 68, fy, 260, 28);
        autoDuckToggle.setBounds(body.getX() + 356, fy, 150, 28);
        stopAllPadsBtn.setBounds(body.getRight() - 160, fy, 160, 32);
    }
}

} // namespace gladvox
