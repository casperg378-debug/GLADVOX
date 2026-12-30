#include "MainComponent.h"

namespace gladvox
{
namespace colours
{
    const juce::Colour bg       (0xFF0E1217);
    const juce::Colour panel    (0xFF161B23);
    const juce::Colour card     (0xFF1C222D);
    const juce::Colour border   (0xFF2B3544);
    const juce::Colour text     (0xFFE6EDF6);
    const juce::Colour muted    (0xFF8C9BB0);
    const juce::Colour cyan     (0xFF22D3EE);
    const juce::Colour emerald  (0xFF10B981);
    const juce::Colour amber    (0xFFF59E0B);
    const juce::Colour red      (0xFFEF4444);
}

//==============================================================================
SettingsPopupComponent::SettingsPopupComponent(AudioHostEngine& engine)
    : host(engine),
      selector(engine.getDeviceManager(), 0, 2, 0, 2, true, false, true, false)
{
    addAndMakeVisible(selector);
    addAndMakeVisible(scanVst3Button);
    addAndMakeVisible(statusLabel);

    scanVst3Button.setColour(juce::TextButton::buttonColourId, colours::cyan.darker(0.35f));
    scanVst3Button.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    scanVst3Button.onClick = [this] {
        juce::String msg;
        host.getPluginHost().scanDefaultVst3Folders(msg);
        statusLabel.setText(msg, juce::dontSendNotification);
    };

    statusLabel.setColour(juce::Label::textColourId, colours::muted);
    statusLabel.setText("Cached VST3 plugins: " + juce::String(host.getPluginHost().getKnownPlugins().getNumTypes()),
                        juce::dontSendNotification);

    setSize(680, 500);
}

void SettingsPopupComponent::paint(juce::Graphics& g)
{
    g.fillAll(colours::bg);
}

void SettingsPopupComponent::resized()
{
    auto area = getLocalBounds().reduced(16);
    auto bottom = area.removeFromBottom(44);
    scanVst3Button.setBounds(bottom.removeFromLeft(180).reduced(0, 4));
    bottom.removeFromLeft(12);
    statusLabel.setBounds(bottom);
    area.removeFromBottom(10);
    selector.setBounds(area);
}

//==============================================================================
MainComponent::MainComponent()
{
    setSize(1280, 740);
    setWantsKeyboardFocus(true);
    addKeyListener(this);

    setupHeaderAndTabs();
    setupGateControls();
    setupLooperAndCueControls();

    // Vocal chain slot controls
    for (int i = 0; i < ChainConfig::kVocalSlots; ++i)
    {
        auto& byp = vocalBypassButtons[static_cast<std::size_t>(i)];
        byp.setClickingTogglesState(true);
        byp.setToggleState(!engine.getChainConfig().vocalSlots[static_cast<std::size_t>(i)].bypassed,
                           juce::dontSendNotification);
        byp.setColour(juce::TextButton::buttonColourId, colours::card);
        byp.setColour(juce::TextButton::buttonOnColourId, i == 0 ? colours::emerald.darker(0.25f) : colours::cyan.darker(0.3f));
        byp.setButtonText(byp.getToggleState() ? "ON" : "BYP");
        byp.onClick = [this, i] {
            auto& slot = engine.getChainConfig().vocalSlots[static_cast<std::size_t>(i)];
            slot.bypassed = !vocalBypassButtons[static_cast<std::size_t>(i)].getToggleState();
            vocalBypassButtons[static_cast<std::size_t>(i)].setButtonText(slot.bypassed ? "BYP" : "ON");
        };
        addAndMakeVisible(byp);

        auto& menu = vocalMenuButtons[static_cast<std::size_t>(i)];
        menu.setButtonText(i == 0 ? "BUILT-IN / VST3" : "VST3");
        menu.setColour(juce::TextButton::buttonColourId, colours::panel);
        menu.setColour(juce::TextButton::textColourOffId, colours::text);
        menu.onClick = [this, i] { showSlotMenu(SlotBus::Vocal, i, &vocalMenuButtons[static_cast<std::size_t>(i)]); };
        addAndMakeVisible(menu);
    }

    // BGM & Master insert buttons
    for (int i = 0; i < ChainConfig::kBgmSlots; ++i)
    {
        auto& b = bgmSlotButtons[static_cast<std::size_t>(i)];
        b.setColour(juce::TextButton::buttonColourId, colours::card);
        b.onClick = [this, i] { showSlotMenu(SlotBus::Bgm, i, &bgmSlotButtons[static_cast<std::size_t>(i)]); };
        addChildComponent(b);
    }

    for (int i = 0; i < ChainConfig::kMasterSlots; ++i)
    {
        auto& b = masterSlotButtons[static_cast<std::size_t>(i)];
        b.setColour(juce::TextButton::buttonColourId, colours::card);
        b.onClick = [this, i] { showSlotMenu(SlotBus::Master, i, &masterSlotButtons[static_cast<std::size_t>(i)]); };
        addChildComponent(b);
    }

    autoGateStreamToggle.setToggleState(true, juce::dontSendNotification);
    autoGateStreamToggle.setColour(juce::ToggleButton::textColourId, colours::emerald);
    autoGateStreamToggle.onClick = [this] { engine.setAutoGateStream(autoGateStreamToggle.getToggleState()); };
    addChildComponent(autoGateStreamToggle);

    updateSlotButtons();
    switchTab(ActiveTab::VocalChain);

    lastCueTickSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
    startTimerHz(20);
}

MainComponent::~MainComponent()
{
    stopTimer();
    removeKeyListener(this);
}

void MainComponent::setupHeaderAndTabs()
{
    autoFxToggle.setToggleState(true, juce::dontSendNotification);
    autoFxToggle.setColour(juce::ToggleButton::textColourId, colours::emerald);
    autoFxToggle.onClick = [this] { engine.setAutoFxEnabled(autoFxToggle.getToggleState()); };
    addAndMakeVisible(autoFxToggle);

    mcModeButton.setClickingTogglesState(true);
    mcModeButton.setColour(juce::TextButton::buttonColourId, colours::card);
    mcModeButton.setColour(juce::TextButton::buttonOnColourId, colours::red.darker(0.2f));
    mcModeButton.onClick = [this] { engine.setMcMode(mcModeButton.getToggleState()); };
    addAndMakeVisible(mcModeButton);

    guestButton.setClickingTogglesState(true);
    guestButton.setColour(juce::TextButton::buttonColourId, colours::card);
    guestButton.setColour(juce::TextButton::buttonOnColourId, colours::amber.darker(0.25f));
    guestButton.onClick = [this] { engine.setGuestActive(guestButton.getToggleState()); };
    addAndMakeVisible(guestButton);

    recMixButton.setColour(juce::TextButton::buttonColourId, colours::card);
    addAndMakeVisible(recMixButton);

    stageButton.setColour(juce::TextButton::buttonColourId, colours::card);
    stageButton.onClick = [this] { toggleStageFullscreen(); };
    addAndMakeVisible(stageButton);

    settingsButton.setColour(juce::TextButton::buttonColourId, colours::panel);
    settingsButton.setColour(juce::TextButton::textColourOffId, colours::cyan);
    settingsButton.onClick = [this] { showAudioSettingsPopup(); };
    addAndMakeVisible(settingsButton);

    masterKnob.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    masterKnob.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 58, 16);
    masterKnob.setRange(-36.0, 6.0, 0.1);
    masterKnob.setValue(0.0, juce::dontSendNotification);
    masterKnob.setTextValueSuffix(" dB");
    masterKnob.onValueChange = [this] { engine.setMasterGainDb(static_cast<float>(masterKnob.getValue())); };
    addAndMakeVisible(masterKnob);

    // Tabs
    tabVocalButton.onClick  = [this] { switchTab(ActiveTab::VocalChain); };
    tabBgmButton.onClick    = [this] { switchTab(ActiveTab::BackingBgm); };
    tabMasterButton.onClick = [this] { switchTab(ActiveTab::MasterBus); };
    for (auto* t : { &tabVocalButton, &tabBgmButton, &tabMasterButton })
        addAndMakeVisible(*t);

    // Persistent quick-balance sliders
    voxMuteButton.setClickingTogglesState(true);
    voxMuteButton.setColour(juce::TextButton::buttonColourId, colours::card);
    voxMuteButton.setColour(juce::TextButton::buttonOnColourId, colours::red);
    voxMuteButton.onClick = [this] { engine.setVoxMuted(voxMuteButton.getToggleState()); };
    addAndMakeVisible(voxMuteButton);

    bgmMuteButton.setClickingTogglesState(true);
    bgmMuteButton.setColour(juce::TextButton::buttonColourId, colours::card);
    bgmMuteButton.setColour(juce::TextButton::buttonOnColourId, colours::red);
    bgmMuteButton.onClick = [this] { engine.setBgmMuted(bgmMuteButton.getToggleState()); };
    addAndMakeVisible(bgmMuteButton);

    voxQuickSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    voxQuickSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 54, 20);
    voxQuickSlider.setRange(-60.0, 6.0, 0.1);
    voxQuickSlider.setValue(-2.4, juce::dontSendNotification);
    voxQuickSlider.setTextValueSuffix(" dB");
    voxQuickSlider.setColour(juce::Slider::trackColourId, colours::cyan);
    voxQuickSlider.onValueChange = [this] { engine.setVoxGainDb(static_cast<float>(voxQuickSlider.getValue())); };
    addAndMakeVisible(voxQuickSlider);

    bgmQuickSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    bgmQuickSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 54, 20);
    bgmQuickSlider.setRange(-60.0, 6.0, 0.1);
    bgmQuickSlider.setValue(-6.0, juce::dontSendNotification);
    bgmQuickSlider.setTextValueSuffix(" dB");
    bgmQuickSlider.setColour(juce::Slider::trackColourId, colours::amber);
    bgmQuickSlider.onValueChange = [this] { engine.setBgmGainDb(static_cast<float>(bgmQuickSlider.getValue())); };
    addAndMakeVisible(bgmQuickSlider);
}

void MainComponent::setupGateControls()
{
    auto initGateSlider = [this](juce::Slider& s, double minV, double maxV, double val,
                                 const juce::String& suffix, std::function<void(float)> fn)
    {
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 16);
        s.setRange(minV, maxV, 0.5);
        s.setValue(val, juce::dontSendNotification);
        s.setTextValueSuffix(suffix);
        s.setColour(juce::Slider::trackColourId, colours::emerald);
        s.setColour(juce::Slider::textBoxTextColourId, colours::text);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.onValueChange = [fn, &s] { fn(static_cast<float>(s.getValue())); };
        addAndMakeVisible(s);
    };

    initGateSlider(gateThrSlider, -60.0, -10.0, -42.0, "dB", [this](float v) { engine.getNoiseGate().setThresholdDb(v); });
    initGateSlider(gateAtkSlider,   0.5,  20.0,   2.0, "ms", [this](float v) { engine.getNoiseGate().setAttackMs(v); });
    initGateSlider(gateHldSlider,  10.0, 300.0,  80.0, "ms", [this](float v) { engine.getNoiseGate().setHoldMs(v); });
    initGateSlider(gateRelSlider,  20.0, 500.0, 120.0, "ms", [this](float v) { engine.getNoiseGate().setReleaseMs(v); });
    initGateSlider(gateRngSlider, -80.0,  -6.0, -40.0, "dB", [this](float v) { engine.getNoiseGate().setRangeDb(v); });
}

void MainComponent::setupLooperAndCueControls()
{
    const juce::String names[3] = { "F1 - LOW [L]", "F2 - HARM [C]", "F3 - HIGH [R]" };
    for (int i = 0; i < ChoirLooper::kNumLayers; ++i)
    {
        auto& trig = looperTrigButtons[static_cast<std::size_t>(i)];
        trig.setButtonText(names[i]);
        trig.setColour(juce::TextButton::buttonColourId, colours::card);
        trig.onClick = [this, i] { engine.getLooper().triggerLayer(i); };
        addAndMakeVisible(trig);

        auto& ovd = looperOvdButtons[static_cast<std::size_t>(i)];
        ovd.setButtonText("OVD");
        ovd.setColour(juce::TextButton::buttonColourId, colours::panel);
        ovd.onClick = [this, i] { engine.getLooper().toggleOverdub(i); };
        addAndMakeVisible(ovd);

        auto& clr = looperClrButtons[static_cast<std::size_t>(i)];
        clr.setButtonText("CLR");
        clr.setColour(juce::TextButton::buttonColourId, colours::panel);
        clr.onClick = [this, i] { engine.getLooper().clearLayer(i); };
        addAndMakeVisible(clr);
    }

    looperSyncButton.setColour(juce::TextButton::buttonColourId, colours::cyan.darker(0.35f));
    looperSyncButton.onClick = [this] { engine.getLooper().toggleAllSync(); };
    addAndMakeVisible(looperSyncButton);

    autoArmToggle.setToggleState(true, juce::dontSendNotification);
    autoArmToggle.onClick = [this] { engine.getLooper().setAutoArm(autoArmToggle.getToggleState()); };
    addAndMakeVisible(autoArmToggle);

    autoTrimToggle.setToggleState(true, juce::dontSendNotification);
    autoTrimToggle.onClick = [this] { engine.getLooper().setAutoTrim(autoTrimToggle.getToggleState()); };
    addAndMakeVisible(autoTrimToggle);

    cuePlayButton.setColour(juce::TextButton::buttonColourId, colours::emerald.darker(0.25f));
    cuePlayButton.onClick = [this] { engine.getCueManager().togglePlay(); };
    addAndMakeVisible(cuePlayButton);

    cueDryButton.setColour(juce::TextButton::buttonColourId, colours::card);
    cueDryButton.onClick = [this] {
        mcModeButton.setToggleState(!mcModeButton.getToggleState(), juce::sendNotification);
    };
    addAndMakeVisible(cueDryButton);

    cueResetButton.setColour(juce::TextButton::buttonColourId, colours::card);
    cueResetButton.onClick = [this] { engine.getCueManager().reset(); };
    addAndMakeVisible(cueResetButton);
}

void MainComponent::switchTab(ActiveTab tab)
{
    activeTab = tab;

    const bool isVocal  = (tab == ActiveTab::VocalChain);
    const bool isBgm    = (tab == ActiveTab::BackingBgm);
    const bool isMaster = (tab == ActiveTab::MasterBus);

    tabVocalButton.setColour(juce::TextButton::buttonColourId,  isVocal  ? colours::cyan.darker(0.4f)  : colours::panel);
    tabBgmButton.setColour(juce::TextButton::buttonColourId,    isBgm    ? colours::amber.darker(0.4f) : colours::panel);
    tabMasterButton.setColour(juce::TextButton::buttonColourId, isMaster ? colours::cyan.darker(0.4f)  : colours::panel);

    for (auto& b : vocalBypassButtons) b.setVisible(isVocal);
    for (auto& b : vocalMenuButtons)   b.setVisible(isVocal);

    const bool showBuiltInGate = isVocal && engine.getChainConfig().vocalSlots[0].isBuiltIn;
    for (auto* s : { &gateThrSlider, &gateAtkSlider, &gateHldSlider, &gateRelSlider, &gateRngSlider })
        s->setVisible(showBuiltInGate);

    for (auto& b : looperTrigButtons) b.setVisible(isVocal);
    for (auto& b : looperOvdButtons)  b.setVisible(isVocal);
    for (auto& b : looperClrButtons)  b.setVisible(isVocal);
    looperSyncButton.setVisible(isVocal);
    autoArmToggle.setVisible(isVocal);
    autoTrimToggle.setVisible(isVocal);

    cuePlayButton.setVisible(isVocal);
    cueDryButton.setVisible(isVocal);
    cueResetButton.setVisible(isVocal);

    for (auto& b : bgmSlotButtons)    b.setVisible(isBgm);
    for (auto& b : masterSlotButtons) b.setVisible(isMaster);
    autoGateStreamToggle.setVisible(isMaster);

    resized();
    repaint();
}

void MainComponent::updateSlotButtons()
{
    const auto& cfg = engine.getChainConfig();
    for (int i = 0; i < ChainConfig::kVocalSlots; ++i)
    {
        const auto& s = cfg.vocalSlots[static_cast<std::size_t>(i)];
        vocalMenuButtons[static_cast<std::size_t>(i)].setButtonText(
            s.isBuiltIn ? "BUILT-IN GATE" : juce::String(s.pluginName));
    }
    for (int i = 0; i < ChainConfig::kBgmSlots; ++i)
    {
        const auto& s = cfg.bgmSlots[static_cast<std::size_t>(i)];
        bgmSlotButtons[static_cast<std::size_t>(i)].setButtonText(
            juce::String(i + 1).paddedLeft('0', 2) + "  " + s.label + "   [" + s.pluginName + "]");
    }
    for (int i = 0; i < ChainConfig::kMasterSlots; ++i)
    {
        const auto& s = cfg.masterSlots[static_cast<std::size_t>(i)];
        masterSlotButtons[static_cast<std::size_t>(i)].setButtonText(
            juce::String(i + 1).paddedLeft('0', 2) + "  " + s.label + "   [" + s.pluginName + "]");
    }
}

void MainComponent::showAudioSettingsPopup()
{
    auto popup = std::make_unique<SettingsPopupComponent>(engine);
    juce::CallOutBox::launchAsynchronously(std::move(popup),
                                           settingsButton.getScreenBounds(),
                                           nullptr);
}

void MainComponent::showSlotMenu(SlotBus bus, int index, juce::Component* anchor)
{
    juce::PopupMenu m;
    if (bus == SlotBus::Vocal && index == 0)
    {
        m.addItem(1, "Use Built-in Noise Gate (Zero Latency)", true, engine.getChainConfig().vocalSlots[0].isBuiltIn);
        m.addSeparator();
    }

    if (engine.getPluginInstance(bus, index) != nullptr)
    {
        m.addItem(2, "Open VST3 Plugin Editor");
        m.addSeparator();
    }

    const auto types = engine.getPluginHost().getKnownPlugins().getTypes();
    for (int i = 0; i < types.size(); ++i)
        m.addItem(100 + i, types[i].name + " (" + types[i].manufacturerName + ")");

    if (types.isEmpty())
        m.addItem(3, "No VST3 cached — Click to Scan VST3 Folder...");
    else
    {
        m.addSeparator();
        m.addItem(3, "Rescan VST3 Plugins...");
    }

    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(anchor),
                    [this, bus, index, types](int result)
                    {
                        if (result == 1 && bus == SlotBus::Vocal && index == 0)
                        {
                            engine.restoreBuiltInGate();
                            updateSlotButtons();
                            switchTab(activeTab);
                        }
                        else if (result == 2)
                        {
                            openPluginEditor(bus, index);
                        }
                        else if (result == 3)
                        {
                            juce::String msg;
                            engine.getPluginHost().scanDefaultVst3Folders(msg);
                        }
                        else if (result >= 100 && (result - 100) < types.size())
                        {
                            juce::String err;
                            if (engine.loadVst3IntoSlot(bus, index, types[result - 100], err))
                            {
                                updateSlotButtons();
                                switchTab(activeTab);
                            }
                        }
                    });
}

void MainComponent::openPluginEditor(SlotBus bus, int index)
{
    if (auto* p = engine.getPluginInstance(bus, index))
    {
        if (auto* ed = p->createEditorIfNeeded())
            editorWindows.push_back(std::make_unique<PluginEditorWindow>(p->getName(), ed));
    }
}

void MainComponent::toggleStageFullscreen()
{
    stageFullscreen = !stageFullscreen;
    if (auto* win = findParentComponentOfClass<juce::DocumentWindow>())
        win->setFullScreen(stageFullscreen);
}

bool MainComponent::keyPressed(const juce::KeyPress& key, juce::Component*)
{
    if (key == juce::KeyPress::spaceKey)
    {
        engine.getCueManager().togglePlay();
        return true;
    }
    if (key == juce::KeyPress::F1Key) { engine.getLooper().triggerLayer(0); return true; }
    if (key == juce::KeyPress::F2Key) { engine.getLooper().triggerLayer(1); return true; }
    if (key == juce::KeyPress::F3Key) { engine.getLooper().triggerLayer(2); return true; }
    if (key == juce::KeyPress::F4Key) { engine.getLooper().toggleAllSync(); return true; }
    if (key == juce::KeyPress::F10Key)
    {
        guestButton.setToggleState(!guestButton.getToggleState(), juce::sendNotification);
        return true;
    }
    if (key == juce::KeyPress::F11Key) { toggleStageFullscreen(); return true; }
    if (key == juce::KeyPress::F12Key)
    {
        mcModeButton.setToggleState(!mcModeButton.getToggleState(), juce::sendNotification);
        return true;
    }
    if (key.getTextCharacter() == '1')
    {
        mcModeButton.setToggleState(!mcModeButton.getToggleState(), juce::sendNotification);
        return true;
    }
    return false;
}

void MainComponent::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const double dt = std::clamp(now - lastCueTickSec, 0.0, 0.5);
    lastCueTickSec = now;

    auto fired = engine.getCueManager().advance(dt);
    for (const auto& c : fired)
    {
        if (c.action.find("CHOIR") != std::string::npos)
            engine.getLooper().toggleAllSync();
        else if (c.action == "DRY")
            mcModeButton.setToggleState(true, juce::sendNotification);
    }

    settingsButton.setButtonText(engine.getDeviceSummary());
    cuePlayButton.setButtonText(engine.getCueManager().isPlaying() ? "PAUSE [SPACE]" : "PLAY [SPACE]");
    repaint();
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(colours::bg);

    const auto bounds = getLocalBounds();
    auto header = bounds.withHeight(66);
    g.setColour(colours::panel);
    g.fillRect(header);
    g.setColour(colours::border);
    g.drawLine(0.0f, 66.0f, static_cast<float>(getWidth()), 66.0f);

    // Brand
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
    g.drawText("GLADVOX", 20, 12, 130, 26, juce::Justification::centredLeft);
    g.setColour(colours::muted);
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawText("v0.2.0 • Vocal Stage", 20, 38, 160, 18, juce::Justification::centredLeft);

    // Persistent tab bar background
    g.setColour(juce::Colour(0xFF12161D));
    g.fillRect(0, 66, getWidth(), 46);
    g.setColour(colours::border);
    g.drawLine(0.0f, 112.0f, static_cast<float>(getWidth()), 112.0f);

    // VOX / BGM quick-balance labels
    g.setColour(colours::cyan);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText("VOX", getWidth() - 485, 79, 36, 20, juce::Justification::centredLeft);
    g.setColour(colours::amber);
    g.drawText("BGM", getWidth() - 245, 79, 36, 20, juce::Justification::centredLeft);

    if (activeTab == ActiveTab::VocalChain)
    {
        auto chainArea = juce::Rectangle<int>(18, 126, getWidth() - 36, 300);
        g.setColour(colours::panel);
        g.fillRoundedRectangle(chainArea.toFloat(), 10.0f);
        g.setColour(colours::border);
        g.drawRoundedRectangle(chainArea.toFloat(), 10.0f, 1.0f);

        const int slotGap = 10;
        const int slotW = (chainArea.getWidth() - 32 - slotGap * 7) / 8;
        const int slotY = chainArea.getY() + 28;
        const int slotH = 228;

        for (int i = 0; i < ChainConfig::kVocalSlots; ++i)
        {
            const auto& info = engine.getChainConfig().vocalSlots[static_cast<std::size_t>(i)];
            const int x = chainArea.getX() + 16 + i * (slotW + slotGap);
            juce::Rectangle<int> box(x, slotY, slotW, slotH);

            g.setColour(colours::card);
            g.fillRoundedRectangle(box.toFloat(), 8.0f);

            const juce::Colour accent = (i == 0 && info.isBuiltIn) ? colours::emerald
                                      : (info.isParallel ? colours::cyan : colours::border.brighter(0.3f));
            g.setColour(info.bypassed ? colours::border : accent);
            g.drawRoundedRectangle(box.toFloat(), 8.0f, (i == 0 || !info.bypassed) ? 1.5f : 1.0f);

            g.setColour(colours::muted);
            g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
            g.drawText(juce::String(i + 1).paddedLeft('0', 2), x + 10, slotY + 8, 28, 16, juce::Justification::centredLeft);

            if (!info.badge.empty())
            {
                g.setColour(info.isBuiltIn ? colours::emerald : colours::amber);
                g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
                g.drawText(info.badge, x + slotW - 72, slotY + 8, 62, 16, juce::Justification::centredRight);
            }

            g.setColour(colours::text);
            g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
            g.drawText(info.label, x + 10, slotY + 26, slotW - 20, 22, juce::Justification::centredLeft);

            // Built-in gate live GR meter & LED
            if (i == 0 && info.isBuiltIn)
            {
                const bool open = engine.getNoiseGate().isOpen();
                const float grDb = engine.getNoiseGate().getGainReductionDb();
                const float grNorm = juce::jlimit(0.0f, 1.0f, std::abs(grDb) / 40.0f);

                g.setColour(open ? colours::emerald : colours::amber);
                g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
                g.drawText(open ? "GATE OPEN" : "GATE CLOSED", x + 10, slotY + 148, 86, 14, juce::Justification::centredLeft);

                juce::Rectangle<float> bar(static_cast<float>(x + 10), static_cast<float>(slotY + 166),
                                           static_cast<float>(slotW - 20), 6.0f);
                g.setColour(juce::Colour(0xFF0C1016));
                g.fillRoundedRectangle(bar, 3.0f);
                g.setColour(colours::emerald);
                g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * grNorm), 3.0f);
            }
        }

        // Parallel send rail label
        g.setColour(colours::cyan);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText("PARALLEL SEND (DRY INTACT) — 06 HARMONY • 07 DELAY • 08 REVERB",
                   chainArea.getX() + 16, chainArea.getBottom() - 28, chainArea.getWidth() - 32, 18,
                   juce::Justification::centredRight);

        // Bottom left: CHOIR LOOPER
        auto looperBox = juce::Rectangle<int>(18, 442, (getWidth() - 52) / 2, getHeight() - 460);
        g.setColour(colours::panel);
        g.fillRoundedRectangle(looperBox.toFloat(), 10.0f);
        g.setColour(colours::border);
        g.drawRoundedRectangle(looperBox.toFloat(), 10.0f, 1.0f);
        g.setColour(colours::text);
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText("CHOIR LOOPER", looperBox.getX() + 16, looperBox.getY() + 12, 180, 22, juce::Justification::centredLeft);

        // Bottom right: AUTO-CUE OLED
        auto cueBox = juce::Rectangle<int>(looperBox.getRight() + 16, 442, (getWidth() - 52) / 2, getHeight() - 460);
        g.setColour(colours::panel);
        g.fillRoundedRectangle(cueBox.toFloat(), 10.0f);
        g.setColour(colours::border);
        g.drawRoundedRectangle(cueBox.toFloat(), 10.0f, 1.0f);

        g.setColour(colours::text);
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText("AUTO-CUE", cueBox.getX() + 16, cueBox.getY() + 12, 180, 22, juce::Justification::centredLeft);

        auto oled = cueBox.reduced(16, 44).withTrimmedBottom(42);
        g.setColour(juce::Colour(0xFF0A0D12));
        g.fillRoundedRectangle(oled.toFloat(), 8.0f);
        g.setColour(colours::cyan);
        g.setFont(juce::Font(juce::FontOptions(44.0f, juce::Font::bold)));
        g.drawText(engine.getCueManager().getFormattedClock(),
                   oled.getX(), oled.getY() + 16, oled.getWidth(), 56, juce::Justification::centred);
        g.setColour(colours::amber);
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText(engine.getCueManager().getNextCueBanner(),
                   oled.getX() + 12, oled.getBottom() - 40, oled.getWidth() - 24, 26, juce::Justification::centred);
    }
    else if (activeTab == ActiveTab::BackingBgm)
    {
        auto left = juce::Rectangle<int>(18, 126, 460, getHeight() - 196);
        auto right = juce::Rectangle<int>(left.getRight() + 16, 126, getWidth() - left.getRight() - 34, getHeight() - 196);
        g.setColour(colours::panel);
        g.fillRoundedRectangle(left.toFloat(), 10.0f);
        g.fillRoundedRectangle(right.toFloat(), 10.0f);
        g.setColour(colours::border);
        g.drawRoundedRectangle(left.toFloat(), 10.0f, 1.0f);
        g.drawRoundedRectangle(right.toFloat(), 10.0f, 1.0f);

        g.setColour(colours::text);
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText("BGM INSERTS (VST3)", left.getX() + 16, left.getY() + 14, 240, 22, juce::Justification::centredLeft);
        g.drawText("SPECTRUM (BGM vs VOX) & AUTO-FX DUCKING", right.getX() + 16, right.getY() + 14, 380, 22, juce::Justification::centredLeft);

        g.setColour(colours::amber);
        g.setFont(juce::Font(juce::FontOptions(12.0f)));
        g.drawText("TRIGGER: -42 dB  •  HOLD: 0.8s  •  MC DUCK: -12 dB  •  VOCAL POCKET: 1–3 kHz",
                   right.getX() + 16, right.getBottom() - 50, right.getWidth() - 32, 24, juce::Justification::centredLeft);

        // Mini cue ticker
        g.setColour(colours::panel);
        g.fillRect(0, getHeight() - 50, getWidth(), 50);
        g.setColour(colours::amber);
        g.drawText("MINI CUE TICKER  |  " + engine.getCueManager().getFormattedClock() + "  |  "
                   + engine.getCueManager().getNextCueBanner(),
                   18, getHeight() - 38, getWidth() - 36, 24, juce::Justification::centredLeft);
    }
    else
    {
        auto left = juce::Rectangle<int>(18, 126, 460, getHeight() - 196);
        auto right = juce::Rectangle<int>(left.getRight() + 16, 126, getWidth() - left.getRight() - 34, getHeight() - 196);
        g.setColour(colours::panel);
        g.fillRoundedRectangle(left.toFloat(), 10.0f);
        g.fillRoundedRectangle(right.toFloat(), 10.0f);
        g.setColour(colours::border);
        g.drawRoundedRectangle(left.toFloat(), 10.0f, 1.0f);
        g.drawRoundedRectangle(right.toFloat(), 10.0f, 1.0f);

        g.setColour(colours::text);
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText("MASTER INSERTS (VST3)", left.getX() + 16, left.getY() + 14, 240, 22, juce::Justification::centredLeft);
        g.drawText("LOUDNESS, TRUE PEAK & STREAM ROUTING", right.getX() + 16, right.getY() + 14, 380, 22, juce::Justification::centredLeft);

        const float pkDb = juce::Decibels::gainToDecibels(engine.getMasterPeakLinear(), -96.0f);
        g.setColour(colours::cyan);
        g.setFont(juce::Font(juce::FontOptions(28.0f, juce::Font::bold)));
        g.drawText("MASTER PEAK: " + juce::String(pkDb, 1) + " dBFS",
                   right.getX() + 16, right.getY() + 64, 420, 40, juce::Justification::centredLeft);

        g.setColour(colours::muted);
        g.setFont(juce::Font(juce::FontOptions(13.0f)));
        g.drawText("Presets: LIVE STREAM -14  |  WARM VOCAL  |  STAGE PUNCH  |  BALLAD WIDE",
                   right.getX() + 16, right.getY() + 116, right.getWidth() - 32, 24, juce::Justification::centredLeft);
        g.drawText("Routing: MONITOR (Headphones)  •  STREAM OUT (Virtual Cable)  •  GUEST RETURN (Mix-Minus)",
                   right.getX() + 16, right.getY() + 168, right.getWidth() - 32, 24, juce::Justification::centredLeft);

        g.setColour(colours::panel);
        g.fillRect(0, getHeight() - 50, getWidth(), 50);
        g.setColour(colours::amber);
        g.drawText("MINI CUE TICKER  |  " + engine.getCueManager().getFormattedClock() + "  |  "
                   + engine.getCueManager().getNextCueBanner(),
                   18, getHeight() - 38, getWidth() - 36, 24, juce::Justification::centredLeft);
    }
}

void MainComponent::resized()
{
    const int w = getWidth();

    // Header controls
    masterKnob.setBounds(w - 78, 4, 68, 58);
    settingsButton.setBounds(w - 298, 18, 210, 30);
    stageButton.setBounds(w - 406, 18, 98, 30);
    recMixButton.setBounds(w - 492, 18, 78, 30);
    guestButton.setBounds(w - 594, 18, 94, 30);
    mcModeButton.setBounds(w - 716, 18, 114, 30);
    autoFxToggle.setBounds(w - 814, 18, 92, 30);

    // Tab bar
    tabVocalButton.setBounds(18, 74, 152, 30);
    tabBgmButton.setBounds(178, 74, 160, 30);
    tabMasterButton.setBounds(346, 74, 148, 30);

    voxMuteButton.setBounds(w - 518, 76, 28, 26);
    voxQuickSlider.setBounds(w - 450, 74, 168, 30);
    bgmMuteButton.setBounds(w - 278, 76, 28, 26);
    bgmQuickSlider.setBounds(w - 210, 74, 192, 30);

    // Tab 1: Vocal chain
    auto chainArea = juce::Rectangle<int>(18, 126, w - 36, 300);
    const int slotGap = 10;
    const int slotW = (chainArea.getWidth() - 32 - slotGap * 7) / 8;
    const int slotY = chainArea.getY() + 28;
    const int slotH = 228;

    for (int i = 0; i < ChainConfig::kVocalSlots; ++i)
    {
        const int x = chainArea.getX() + 16 + i * (slotW + slotGap);
        vocalBypassButtons[static_cast<std::size_t>(i)].setBounds(x + 10, slotY + slotH - 64, slotW - 20, 22);
        vocalMenuButtons[static_cast<std::size_t>(i)].setBounds(x + 10, slotY + slotH - 36, slotW - 20, 24);

        if (i == 0)
        {
            gateThrSlider.setBounds(x + 8, slotY + 52,  slotW - 16, 18);
            gateAtkSlider.setBounds(x + 8, slotY + 71,  slotW - 16, 18);
            gateHldSlider.setBounds(x + 8, slotY + 90,  slotW - 16, 18);
            gateRelSlider.setBounds(x + 8, slotY + 109, slotW - 16, 18);
            gateRngSlider.setBounds(x + 8, slotY + 128, slotW - 16, 18);
        }
    }

    // Choir looper
    auto looperBox = juce::Rectangle<int>(18, 442, (w - 52) / 2, getHeight() - 460);
    looperSyncButton.setBounds(looperBox.getRight() - 128, looperBox.getY() + 10, 114, 26);
    autoArmToggle.setBounds(looperBox.getRight() - 234, looperBox.getY() + 10, 98, 26);
    autoTrimToggle.setBounds(looperBox.getRight() - 340, looperBox.getY() + 10, 100, 26);

    const int colW = (looperBox.getWidth() - 48) / 3;
    for (int i = 0; i < ChoirLooper::kNumLayers; ++i)
    {
        const int lx = looperBox.getX() + 16 + i * (colW + 8);
        const int ly = looperBox.getY() + 56;
        looperTrigButtons[static_cast<std::size_t>(i)].setBounds(lx, ly + 86, colW, 44);
        looperOvdButtons[static_cast<std::size_t>(i)].setBounds(lx, ly + 48, colW / 2 - 4, 28);
        looperClrButtons[static_cast<std::size_t>(i)].setBounds(lx + colW / 2 + 4, ly + 48, colW / 2 - 4, 28);
    }

    // Auto-cue
    auto cueBox = juce::Rectangle<int>(looperBox.getRight() + 16, 442, (w - 52) / 2, getHeight() - 460);
    const int btnW = (cueBox.getWidth() - 48) / 3;
    cuePlayButton.setBounds(cueBox.getX() + 16, cueBox.getBottom() - 46, btnW, 32);
    cueDryButton.setBounds(cueBox.getX() + 24 + btnW, cueBox.getBottom() - 46, btnW, 32);
    cueResetButton.setBounds(cueBox.getX() + 32 + btnW * 2, cueBox.getBottom() - 46, btnW, 32);

    // Tab 2: BGM inserts
    for (int i = 0; i < ChainConfig::kBgmSlots; ++i)
        bgmSlotButtons[static_cast<std::size_t>(i)].setBounds(34, 174 + i * 54, 428, 44);

    // Tab 3: Master inserts
    for (int i = 0; i < ChainConfig::kMasterSlots; ++i)
        masterSlotButtons[static_cast<std::size_t>(i)].setBounds(34, 174 + i * 54, 428, 44);

    autoGateStreamToggle.setBounds(494 + 16, 336, 320, 28);
}

} // namespace gladvox
