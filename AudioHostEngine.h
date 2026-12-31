#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <memory>

#include "BinaryData.h"
#include "BuiltInNoiseGate.h"
#include "ChainModel.h"
#include "ChoirLooper.h"
#include "CueManager.h"
#include "MidiLearnMap.h"
#include "PluginHostManager.h"
#include "SoundpadEngine.h"

namespace gladvox
{
/**
 * GLADVOX v0.2.1 Core Audio & MIDI Host Engine.
 * - Built-in Noise Gate ONLY in Vocal Slot 01 (optional VST3 override).
 * - All other slots (Vocal 02-08, BGM 6, Master 6) are 100% external VST3.
 * - Soundpad 8-slot WAV/MP3/FLAC engine with optional AUTO-DUCK BGM.
 * - MIDI Learn + M-Vave SMC-Mixer default CC mapping.
 * - Real 48 kHz / 24-bit WAV REC MIX via ThreadedWriter.
 * - Startup futuristic voice audio playback from BinaryData.
 */
class AudioHostEngine : public juce::AudioIODeviceCallback,
                        public juce::MidiInputCallback
{
public:
    AudioHostEngine()
    {
        audioFormatManager.registerBasicFormats();

        auto err = deviceManager.initialiseWithDefaultDevices(2, 2);
        if (err.isNotEmpty())
            lastStatusMessage = "Audio init warning: " + err;

        deviceManager.addAudioCallback(this);
        enableAllMidiInputs();
        prepareStartupAudio();
        cues.loadDefaultDemoCues();
    }

    ~AudioHostEngine() override
    {
        stopRecording();
        closeAllEditorWindows();
        deviceManager.removeAudioCallback(this);
        disableAllMidiInputs();
        startupTransport.setSource(nullptr);
        startupReaderSource.reset();
        pluginHost.stopScan();
    }

    juce::AudioDeviceManager& getDeviceManager() noexcept { return deviceManager; }
    PluginHostManager& getPluginHost() noexcept           { return pluginHost; }
    BuiltInNoiseGate& getBuiltInGate() noexcept           { return builtInGate; }
    ChoirLooper& getLooper() noexcept                     { return looper; }
    CueManager& getCues() noexcept                        { return cues; }
    ChainConfig& getChain() noexcept                      { return chain; }
    SoundpadEngine& getSoundpad() noexcept                { return soundpad; }
    MidiLearnMap& getMidiMap() noexcept                   { return midiMap; }

    // Bus gains (dB)
    void setVoxGainDb(float db) noexcept    { voxGainLin.store(dbToLin(db), std::memory_order_relaxed); voxGainDbVal.store(db, std::memory_order_relaxed); }
    void setBgmGainDb(float db) noexcept    { bgmGainLin.store(dbToLin(db), std::memory_order_relaxed); bgmGainDbVal.store(db, std::memory_order_relaxed); }
    void setPadGainDb(float db) noexcept    { soundpad.setMasterGainDb(db); padGainDbVal.store(db, std::memory_order_relaxed); }
    void setGuestGainDb(float db) noexcept  { guestGainLin.store(dbToLin(db), std::memory_order_relaxed); guestGainDbVal.store(db, std::memory_order_relaxed); }
    void setMasterGainDb(float db) noexcept { masterGainLin.store(dbToLin(db), std::memory_order_relaxed); masterGainDbVal.store(db, std::memory_order_relaxed); }

    float getVoxGainDb() const noexcept    { return voxGainDbVal.load(std::memory_order_relaxed); }
    float getBgmGainDb() const noexcept    { return bgmGainDbVal.load(std::memory_order_relaxed); }
    float getPadGainDb() const noexcept    { return padGainDbVal.load(std::memory_order_relaxed); }
    float getGuestGainDb() const noexcept  { return guestGainDbVal.load(std::memory_order_relaxed); }
    float getMasterGainDb() const noexcept { return masterGainDbVal.load(std::memory_order_relaxed); }

    void setVoxMuted(bool m) noexcept       { voxMuted.store(m, std::memory_order_relaxed); }
    void setBgmMuted(bool m) noexcept       { bgmMuted.store(m, std::memory_order_relaxed); }
    void setGuestEnabled(bool e) noexcept   { guestEnabled.store(e, std::memory_order_relaxed); }
    void setAutoDuckBgm(bool e) noexcept    { autoDuckBgm.store(e, std::memory_order_relaxed); }
    void setMcMode(bool on) noexcept        { mcMode.store(on, std::memory_order_relaxed); }

    bool isVoxMuted() const noexcept        { return voxMuted.load(std::memory_order_relaxed); }
    bool isBgmMuted() const noexcept        { return bgmMuted.load(std::memory_order_relaxed); }
    bool isGuestEnabled() const noexcept    { return guestEnabled.load(std::memory_order_relaxed); }
    bool isAutoDuckBgm() const noexcept     { return autoDuckBgm.load(std::memory_order_relaxed); }
    bool isMcMode() const noexcept          { return mcMode.load(std::memory_order_relaxed); }

    // Peak meters (0..1+)
    float getVoxPeak() const noexcept       { return voxPeak.load(std::memory_order_relaxed); }
    float getBgmPeak() const noexcept       { return bgmPeak.load(std::memory_order_relaxed); }
    float getPadPeak() const noexcept       { return soundpad.getPeakLinear(); }
    float getMasterPeak() const noexcept    { return masterPeak.load(std::memory_order_relaxed); }

    double getCurrentSampleRate() const noexcept { return currentSampleRate; }
    int getCurrentBufferSize() const noexcept    { return currentBufferSize; }

    void playStartupAudio()
    {
        if (startupReaderSource != nullptr)
        {
            startupTransport.setPosition(0.0);
            startupTransport.start();
        }
    }

    std::function<void(MidiTarget target, int ccValue)> onMidiTargetEvent;
    std::function<void(int learnedCc, MidiTarget target)> onMidiLearned;

    // Recording (48kHz / 24-bit WAV into Music/GLADVOX_Recordings/)
    bool isRecording() const noexcept { return recordingActive.load(std::memory_order_relaxed); }
    juce::File getLastRecordingFile() const { return lastRecordingFile; }

    bool startRecording()
    {
        if (isRecording())
            return true;

        auto recDir = juce::File::getSpecialLocation(juce::File::userMusicDirectory)
                          .getChildFile("GLADVOX_Recordings");
        recDir.createDirectory();

        auto stamp = juce::Time::getCurrentTime().formatted("%Y%m%d_%H%M%S");
        auto file = recDir.getChildFile("GLADVOX_Mix_" + stamp + ".wav");
        file.deleteFile();

        std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
        if (stream == nullptr)
            return false;

        juce::WavAudioFormat wavFormat;
        auto* rawWriter = wavFormat.createWriterFor(stream.get(), currentSampleRate, 2, 24, {}, 0);
        if (rawWriter == nullptr)
            return false;

        stream.release();
        writerThread.startThread();
        auto threaded = std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(rawWriter, writerThread, 65536);

        const juce::ScopedLock sl(recLock);
        threadedWriter = std::move(threaded);
        lastRecordingFile = file;
        recordingActive.store(true, std::memory_order_relaxed);
        return true;
    }

    void stopRecording()
    {
        if (!isRecording())
            return;

        recordingActive.store(false, std::memory_order_relaxed);
        {
            const juce::ScopedLock sl(recLock);
            threadedWriter.reset();
        }
        writerThread.stopThread(2000);
    }

    // Slot plugin management
    bool loadPluginIntoSlot(SlotBus bus, int index, const juce::PluginDescription& desc, juce::String& errorOut)
    {
        auto inst = pluginHost.createInstance(desc, currentSampleRate, currentBufferSize, errorOut);
        if (inst == nullptr)
            return false;

        const juce::ScopedLock sl(pluginLock);
        auto* slot = getPluginSlotPtr(bus, index);
        auto* info = getInfoPtr(bus, index);
        if (slot == nullptr || info == nullptr)
            return false;

        closeEditorWindow(bus, index);
        *slot = std::move(inst);
        info->pluginName = desc.name.toStdString();
        info->pluginId = desc.createIdentifierString().toStdString();
        info->isBuiltIn = false;
        info->bypassed = false;
        return true;
    }

    void clearSlotToBuiltInGate()
    {
        const juce::ScopedLock sl(pluginLock);
        closeEditorWindow(SlotBus::Vocal, 0);
        vocalPlugins[0].reset();
        chain.vocalSlots[0].isBuiltIn = true;
        chain.vocalSlots[0].pluginName = "BUILT-IN GATE";
        chain.vocalSlots[0].pluginId.clear();
        chain.vocalSlots[0].bypassed = false;
    }

    void clearSlot(SlotBus bus, int index)
    {
        const juce::ScopedLock sl(pluginLock);
        closeEditorWindow(bus, index);
        auto* slot = getPluginSlotPtr(bus, index);
        auto* info = getInfoPtr(bus, index);
        if (slot == nullptr || info == nullptr)
            return;

        slot->reset();
        info->pluginName = "VST3";
        info->pluginId.clear();
    }

    bool hasPluginLoaded(SlotBus bus, int index) const noexcept
    {
        const auto* slot = getPluginSlotPtrConst(bus, index);
        return slot != nullptr && *slot != nullptr;
    }

    void openPluginEditor(SlotBus bus, int index)
    {
        const juce::ScopedLock sl(pluginLock);
        auto* slot = getPluginSlotPtr(bus, index);
        auto* info = getInfoPtr(bus, index);
        auto* winPtr = getEditorSlotPtr(bus, index);
        if (slot == nullptr || *slot == nullptr || info == nullptr || winPtr == nullptr)
            return;

        if (*winPtr != nullptr)
        {
            (*winPtr)->setVisible(true);
            (*winPtr)->toFront(true);
            return;
        }

        auto* plugin = slot->get();
        juce::AudioProcessorEditor* editor = plugin->hasEditor() ? plugin->createEditorIfNeeded() : nullptr;
        if (editor == nullptr)
            editor = new juce::GenericAudioProcessorEditor(*plugin);

        const juce::String title = juce::String(info->label) + " - " + juce::String(info->pluginName);
        *winPtr = std::make_unique<PluginEditorWindow>(title, editor);
    }

    void closeEditorWindow(SlotBus bus, int index)
    {
        if (auto* winPtr = getEditorSlotPtr(bus, index))
            winPtr->reset();
    }

    void closeAllEditorWindows()
    {
        for (auto& w : vocalEditors)  w.reset();
        for (auto& w : bgmEditors)    w.reset();
        for (auto& w : masterEditors) w.reset();
    }

    juce::String getAudioStatusText() const
    {
        auto* dev = deviceManager.getCurrentAudioDevice();
        if (dev == nullptr)
            return "No Audio Device";
        const double srKhz = dev->getCurrentSampleRate() * 0.001;
        const int bs = dev->getCurrentBufferSizeSamples();
        const double ms = dev->getCurrentSampleRate() > 0.0 ? (bs * 1000.0 / dev->getCurrentSampleRate()) : 0.0;
        return dev->getTypeName() + " | " + juce::String(srKhz, 1) + " kHz / "
             + juce::String(bs) + " smp (" + juce::String(ms, 1) + " ms)";
    }

    void enableAllMidiInputs()
    {
        for (const auto& info : juce::MidiInput::getAvailableDevices())
        {
            if (!deviceManager.isMidiInputDeviceEnabled(info.identifier))
                deviceManager.setMidiInputDeviceEnabled(info.identifier, true);
            deviceManager.addMidiInputDeviceCallback(info.identifier, this);
        }
    }

    void disableAllMidiInputs()
    {
        for (const auto& info : juce::MidiInput::getAvailableDevices())
            deviceManager.removeMidiInputDeviceCallback(info.identifier, this);
    }

    // AudioIODeviceCallback
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override
    {
        currentSampleRate = device != nullptr ? device->getCurrentSampleRate() : 48000.0;
        currentBufferSize = device != nullptr ? device->getCurrentBufferSizeSamples() : 480;

        builtInGate.prepare(currentSampleRate);
        looper.prepare(currentSampleRate);
        startupTransport.prepareToPlay(currentBufferSize, currentSampleRate);

        voxBuffer.setSize(2, currentBufferSize);
        parBuffer.setSize(2, currentBufferSize);
        bgmBuffer.setSize(2, currentBufferSize);
        mixBuffer.setSize(2, currentBufferSize);
        monoScratch.setSize(1, currentBufferSize);

        const juce::ScopedLock sl(pluginLock);
        for (auto& p : vocalPlugins)  if (p) p->prepareToPlay(currentSampleRate, currentBufferSize);
        for (auto& p : bgmPlugins)    if (p) p->prepareToPlay(currentSampleRate, currentBufferSize);
        for (auto& p : masterPlugins) if (p) p->prepareToPlay(currentSampleRate, currentBufferSize);
    }

    void audioDeviceStopped() override
    {
        startupTransport.releaseResources();
    }

    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                          int numInputChannels,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext&) override
    {
        for (int ch = 0; ch < numOutputChannels; ++ch)
            if (outputChannelData[ch] != nullptr)
                juce::FloatVectorOperations::clear(outputChannelData[ch], numSamples);

        if (numSamples <= 0 || numOutputChannels <= 0)
            return;

        if (voxBuffer.getNumSamples() < numSamples)
        {
            voxBuffer.setSize(2, numSamples, false, false, true);
            parBuffer.setSize(2, numSamples, false, false, true);
            bgmBuffer.setSize(2, numSamples, false, false, true);
            mixBuffer.setSize(2, numSamples, false, false, true);
            monoScratch.setSize(1, numSamples, false, false, true);
        }

        voxBuffer.clear();
        parBuffer.clear();
        bgmBuffer.clear();
        mixBuffer.clear();
        monoScratch.clear();

        if (numInputChannels > 0 && inputChannelData[0] != nullptr)
        {
            voxBuffer.copyFrom(0, 0, inputChannelData[0], numSamples);
            if (numInputChannels > 1 && inputChannelData[1] != nullptr)
                voxBuffer.copyFrom(1, 0, inputChannelData[1], numSamples);
            else
                voxBuffer.copyFrom(1, 0, inputChannelData[0], numSamples);
        }

        juce::MidiBuffer emptyMidi;
        const bool locked = pluginLock.tryEnter();

        // 01 GATE (Built-in default OR optional VST3 override)
        if (chain.vocalSlots[0].isBuiltIn || !locked || vocalPlugins[0] == nullptr)
        {
            builtInGate.setBypassed(chain.vocalSlots[0].bypassed);
            builtInGate.process(voxBuffer.getArrayOfWritePointers(), 2, numSamples);
        }
        else if (!chain.vocalSlots[0].bypassed)
        {
            vocalPlugins[0]->processBlock(voxBuffer, emptyMidi);
        }

        // 02 TUNE, 03 EQ, 04 COMP, 05 PHONE (Series slots 1..4)
        for (int i = 1; i <= 4; ++i)
        {
            const auto idx = static_cast<std::size_t>(i);
            if (locked && vocalPlugins[idx] != nullptr && !chain.vocalSlots[idx].bypassed)
                vocalPlugins[idx]->processBlock(voxBuffer, emptyMidi);
        }

        monoScratch.copyFrom(0, 0, voxBuffer.getReadPointer(0), numSamples);

        // Parallel sends: 06 HARMONY, 07 DELAY, 08 REVERB (slots 5..7)
        for (int i = 5; i <= 7; ++i)
        {
            const auto idx = static_cast<std::size_t>(i);
            if (locked && vocalPlugins[idx] != nullptr && !chain.vocalSlots[idx].bypassed)
            {
                parBuffer.copyFrom(0, 0, voxBuffer.getReadPointer(0), numSamples);
                parBuffer.copyFrom(1, 0, voxBuffer.getReadPointer(1), numSamples);
                vocalPlugins[idx]->processBlock(parBuffer, emptyMidi);
                const float mix = chain.vocalSlots[idx].mix;
                voxBuffer.addFrom(0, 0, parBuffer, 0, 0, numSamples, mix);
                voxBuffer.addFrom(1, 0, parBuffer, 1, 0, numSamples, mix);
            }
        }

        looper.process(monoScratch.getReadPointer(0), voxBuffer.getWritePointer(0), voxBuffer.getWritePointer(1), numSamples);

        const float vg = voxMuted.load(std::memory_order_relaxed) ? 0.0f : voxGainLin.load(std::memory_order_relaxed);
        voxBuffer.applyGain(vg);
        voxPeak.store(voxBuffer.getMagnitude(0, numSamples), std::memory_order_relaxed);

        // BGM insert chain
        if (locked)
        {
            for (int i = 0; i < ChainConfig::kBgmSlots; ++i)
            {
                const auto idx = static_cast<std::size_t>(i);
                if (bgmPlugins[idx] != nullptr && !chain.bgmSlots[idx].bypassed)
                    bgmPlugins[idx]->processBlock(bgmBuffer, emptyMidi);
            }
        }

        // Soundpad mix
        soundpad.processAdd(mixBuffer.getWritePointer(0), mixBuffer.getWritePointer(1), numSamples);

        const float padDuck = (autoDuckBgm.load(std::memory_order_relaxed) && soundpad.anyPlaying()) ? 0.35f : 1.0f;
        const float bg = bgmMuted.load(std::memory_order_relaxed) ? 0.0f : (bgmGainLin.load(std::memory_order_relaxed) * padDuck);
        bgmBuffer.applyGain(bg);
        bgmPeak.store(bgmBuffer.getMagnitude(0, numSamples), std::memory_order_relaxed);

        mixBuffer.addFrom(0, 0, voxBuffer, 0, 0, numSamples);
        mixBuffer.addFrom(1, 0, voxBuffer, 1, 0, numSamples);
        mixBuffer.addFrom(0, 0, bgmBuffer, 0, 0, numSamples);
        mixBuffer.addFrom(1, 0, bgmBuffer, 1, 0, numSamples);

        if (guestEnabled.load(std::memory_order_relaxed) && numInputChannels >= 2 && inputChannelData[1] != nullptr)
        {
            const float gg = guestGainLin.load(std::memory_order_relaxed);
            mixBuffer.addFrom(0, 0, inputChannelData[1], numSamples, gg);
            mixBuffer.addFrom(1, 0, inputChannelData[1], numSamples, gg);
        }

        // Master VST3 insert chain
        if (locked)
        {
            for (int i = 0; i < ChainConfig::kMasterSlots; ++i)
            {
                const auto idx = static_cast<std::size_t>(i);
                if (masterPlugins[idx] != nullptr && !chain.masterSlots[idx].bypassed)
                    masterPlugins[idx]->processBlock(mixBuffer, emptyMidi);
            }
            pluginLock.exit();
        }

        mixBuffer.applyGain(masterGainLin.load(std::memory_order_relaxed));

        if (startupTransport.isPlaying())
        {
            juce::AudioBuffer<float> sBuf(2, numSamples);
            sBuf.clear();
            juce::AudioSourceChannelInfo info(&sBuf, 0, numSamples);
            startupTransport.getNextAudioBlock(info);
            mixBuffer.addFrom(0, 0, sBuf, 0, 0, numSamples, 0.85f);
            mixBuffer.addFrom(1, 0, sBuf, 1, 0, numSamples, 0.85f);
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* ptr = mixBuffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
                ptr[i] = std::tanh(ptr[i]);
        }
        masterPeak.store(mixBuffer.getMagnitude(0, numSamples), std::memory_order_relaxed);

        for (int ch = 0; ch < numOutputChannels; ++ch)
            juce::FloatVectorOperations::copy(outputChannelData[ch], mixBuffer.getReadPointer(ch % 2), numSamples);

        if (recordingActive.load(std::memory_order_relaxed))
        {
            const juce::ScopedTryLock tl(recLock);
            if (tl.isLocked() && threadedWriter != nullptr)
                threadedWriter->write(mixBuffer.getArrayOfReadPointers(), numSamples);
        }
    }

    // MidiInputCallback (M-Vave SMC-Mixer & footswitches)
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& msg) override
    {
        if (!msg.isController())
            return;

        const int cc = msg.getControllerNumber();
        const int val = msg.getControllerValue();

        if (midiMap.isLearning())
        {
            auto learnedTarget = midiMap.getLearningTarget();
            if (midiMap.handleLearnCC(cc))
            {
                juce::MessageManager::callAsync([this, cc, learnedTarget] {
                    if (onMidiLearned)
                        onMidiLearned(cc, learnedTarget);
                });
            }
            return;
        }

        const auto target = midiMap.lookupCC(cc);
        if (target == MidiTarget::None)
            return;

        juce::MessageManager::callAsync([this, target, val] {
            applyMidiTarget(target, val);
            if (onMidiTargetEvent)
                onMidiTargetEvent(target, val);
        });
    }

private:
    static float dbToLin(float db) noexcept
    {
        return db <= -60.0f ? 0.0f : std::pow(10.0f, db * 0.05f);
    }

    void prepareStartupAudio()
    {
        auto memStream = std::make_unique<juce::MemoryInputStream>(
            BinaryData::gladvox_opening_futuristic_wav,
            static_cast<std::size_t>(BinaryData::gladvox_opening_futuristic_wavSize),
            false);

        std::unique_ptr<juce::AudioFormatReader> reader(audioFormatManager.createReaderFor(std::move(memStream)));
        if (reader != nullptr)
        {
            const double sr = reader->sampleRate;
            startupReaderSource = std::make_unique<juce::AudioFormatReaderSource>(reader.release(), true);
            startupTransport.setSource(startupReaderSource.get(), 0, nullptr, sr);
        }
    }

    void applyMidiTarget(MidiTarget target, int val)
    {
        const float norm = static_cast<float>(val) / 127.0f;
        const float db = juce::jmap(norm, 0.0f, 1.0f, -48.0f, 6.0f);
        switch (target)
        {
            case MidiTarget::VoxGain:      setVoxGainDb(db); break;
            case MidiTarget::BgmGain:      setBgmGainDb(db); break;
            case MidiTarget::PadGain:      setPadGainDb(db); break;
            case MidiTarget::MasterGain:   setMasterGainDb(db); break;
            case MidiTarget::VoxMute:      if (val >= 64) setVoxMuted(!isVoxMuted()); break;
            case MidiTarget::BgmMute:      if (val >= 64) setBgmMuted(!isBgmMuted()); break;
            case MidiTarget::McMode:       if (val >= 64) setMcMode(!isMcMode()); break;
            case MidiTarget::GuestToggle:  if (val >= 64) setGuestEnabled(!isGuestEnabled()); break;
            case MidiTarget::LooperF1:     if (val >= 64) looper.triggerLayer(0); break;
            case MidiTarget::LooperF2:     if (val >= 64) looper.triggerLayer(1); break;
            case MidiTarget::LooperF3:     if (val >= 64) looper.triggerLayer(2); break;
            case MidiTarget::LooperSyncF4: if (val >= 64) looper.toggleAllSync(); break;
            case MidiTarget::PadStopAll:   if (val >= 64) soundpad.stopAll(); break;
            case MidiTarget::Soundpad1:    if (val >= 64) soundpad.triggerPad(0); break;
            case MidiTarget::Soundpad2:    if (val >= 64) soundpad.triggerPad(1); break;
            case MidiTarget::Soundpad3:    if (val >= 64) soundpad.triggerPad(2); break;
            case MidiTarget::Soundpad4:    if (val >= 64) soundpad.triggerPad(3); break;
            case MidiTarget::Soundpad5:    if (val >= 64) soundpad.triggerPad(4); break;
            case MidiTarget::Soundpad6:    if (val >= 64) soundpad.triggerPad(5); break;
            case MidiTarget::Soundpad7:    if (val >= 64) soundpad.triggerPad(6); break;
            case MidiTarget::Soundpad8:    if (val >= 64) soundpad.triggerPad(7); break;
            default: break;
        }
    }

    std::unique_ptr<juce::AudioPluginInstance>* getPluginSlotPtr(SlotBus bus, int index) noexcept
    {
        if (bus == SlotBus::Vocal  && index >= 0 && index < ChainConfig::kVocalSlots)  return &vocalPlugins[static_cast<std::size_t>(index)];
        if (bus == SlotBus::Bgm    && index >= 0 && index < ChainConfig::kBgmSlots)    return &bgmPlugins[static_cast<std::size_t>(index)];
        if (bus == SlotBus::Master && index >= 0 && index < ChainConfig::kMasterSlots) return &masterPlugins[static_cast<std::size_t>(index)];
        return nullptr;
    }

    const std::unique_ptr<juce::AudioPluginInstance>* getPluginSlotPtrConst(SlotBus bus, int index) const noexcept
    {
        if (bus == SlotBus::Vocal  && index >= 0 && index < ChainConfig::kVocalSlots)  return &vocalPlugins[static_cast<std::size_t>(index)];
        if (bus == SlotBus::Bgm    && index >= 0 && index < ChainConfig::kBgmSlots)    return &bgmPlugins[static_cast<std::size_t>(index)];
        if (bus == SlotBus::Master && index >= 0 && index < ChainConfig::kMasterSlots) return &masterPlugins[static_cast<std::size_t>(index)];
        return nullptr;
    }

    ChainSlotInfo* getInfoPtr(SlotBus bus, int index) noexcept
    {
        if (bus == SlotBus::Vocal  && index >= 0 && index < ChainConfig::kVocalSlots)  return &chain.vocalSlots[static_cast<std::size_t>(index)];
        if (bus == SlotBus::Bgm    && index >= 0 && index < ChainConfig::kBgmSlots)    return &chain.bgmSlots[static_cast<std::size_t>(index)];
        if (bus == SlotBus::Master && index >= 0 && index < ChainConfig::kMasterSlots) return &chain.masterSlots[static_cast<std::size_t>(index)];
        return nullptr;
    }

    std::unique_ptr<PluginEditorWindow>* getEditorSlotPtr(SlotBus bus, int index) noexcept
    {
        if (bus == SlotBus::Vocal  && index >= 0 && index < ChainConfig::kVocalSlots)  return &vocalEditors[static_cast<std::size_t>(index)];
        if (bus == SlotBus::Bgm    && index >= 0 && index < ChainConfig::kBgmSlots)    return &bgmEditors[static_cast<std::size_t>(index)];
        if (bus == SlotBus::Master && index >= 0 && index < ChainConfig::kMasterSlots) return &masterEditors[static_cast<std::size_t>(index)];
        return nullptr;
    }

    juce::AudioDeviceManager deviceManager;
    juce::AudioFormatManager audioFormatManager;
    PluginHostManager pluginHost;
    BuiltInNoiseGate builtInGate;
    ChoirLooper looper;
    CueManager cues;
    ChainConfig chain;
    SoundpadEngine soundpad;
    MidiLearnMap midiMap;

    juce::CriticalSection pluginLock;
    std::array<std::unique_ptr<juce::AudioPluginInstance>, ChainConfig::kVocalSlots>  vocalPlugins {};
    std::array<std::unique_ptr<juce::AudioPluginInstance>, ChainConfig::kBgmSlots>    bgmPlugins {};
    std::array<std::unique_ptr<juce::AudioPluginInstance>, ChainConfig::kMasterSlots> masterPlugins {};

    std::array<std::unique_ptr<PluginEditorWindow>, ChainConfig::kVocalSlots>  vocalEditors {};
    std::array<std::unique_ptr<PluginEditorWindow>, ChainConfig::kBgmSlots>    bgmEditors {};
    std::array<std::unique_ptr<PluginEditorWindow>, ChainConfig::kMasterSlots> masterEditors {};

    juce::AudioBuffer<float> voxBuffer, parBuffer, bgmBuffer, mixBuffer, monoScratch;

    std::atomic<float> voxGainLin    { 1.0f };
    std::atomic<float> bgmGainLin    { 0.5f };
    std::atomic<float> guestGainLin  { 0.7f };
    std::atomic<float> masterGainLin { 1.0f };
    std::atomic<float> voxGainDbVal    { 0.0f };
    std::atomic<float> bgmGainDbVal    { -6.0f };
    std::atomic<float> padGainDbVal    { 0.0f };
    std::atomic<float> guestGainDbVal  { -3.0f };
    std::atomic<float> masterGainDbVal { 0.0f };

    std::atomic<bool> voxMuted     { false };
    std::atomic<bool> bgmMuted     { false };
    std::atomic<bool> guestEnabled { false };
    std::atomic<bool> autoDuckBgm  { true };
    std::atomic<bool> mcMode       { false };

    std::atomic<float> voxPeak    { 0.0f };
    std::atomic<float> bgmPeak    { 0.0f };
    std::atomic<float> masterPeak { 0.0f };

    std::unique_ptr<juce::AudioFormatReaderSource> startupReaderSource;
    juce::AudioTransportSource startupTransport;

    juce::TimeSliceThread writerThread { "GLADVOX_WavWriter" };
    juce::CriticalSection recLock;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> threadedWriter;
    std::atomic<bool> recordingActive { false };
    juce::File lastRecordingFile;

    double currentSampleRate = 48000.0;
    int currentBufferSize = 480;
    juce::String lastStatusMessage;
};

} // namespace gladvox
