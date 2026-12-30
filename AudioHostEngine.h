#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>

#include "BuiltInNoiseGate.h"
#include "ChainModel.h"
#include "ChoirLooper.h"
#include "CueManager.h"
#include "PluginHostManager.h"

namespace gladvox
{
/**
 * Real-time audio host engine for GLADVOX v0.2.0.
 * - Uses JUCE AudioDeviceManager (WASAPI / DirectSound / Steinberg ASIO).
 * - Slot 01 GATE runs BuiltInNoiseGate by default (zero latency), optional VST3 override.
 * - Slots 02–08, BGM 1–6, and MASTER 1–6 host external VST3 plugins only.
 */
class AudioHostEngine : public juce::AudioIODeviceCallback,
                        public juce::MidiInputCallback
{
public:
    AudioHostEngine()
    {
        auto err = deviceManager.initialiseWithDefaultDevices(2, 2);
        juce::ignoreUnused(err);
        deviceManager.addAudioCallback(this);
        enableAllMidiInputs();
    }

    ~AudioHostEngine() override
    {
        deviceManager.removeAudioCallback(this);
        disableAllMidiInputs();
    }

    juce::AudioDeviceManager& getDeviceManager() noexcept { return deviceManager; }
    PluginHostManager& getPluginHost() noexcept { return pluginHost; }
    BuiltInNoiseGate& getNoiseGate() noexcept { return noiseGate; }
    ChoirLooper& getLooper() noexcept { return looper; }
    CueManager& getCueManager() noexcept { return cueManager; }
    ChainConfig& getChainConfig() noexcept { return chainConfig; }

    // --- Quick-balance persistent sliders ---
    void setVoxGainDb(float db) noexcept { voxGainLinear.store(dbToGain(db), std::memory_order_relaxed); voxGainDb.store(db, std::memory_order_relaxed); }
    void setBgmGainDb(float db) noexcept { bgmGainLinear.store(dbToGain(db), std::memory_order_relaxed); bgmGainDb.store(db, std::memory_order_relaxed); }
    void setMasterGainDb(float db) noexcept { masterGainLinear.store(dbToGain(db), std::memory_order_relaxed); masterGainDb.store(db, std::memory_order_relaxed); }
    void setVoxMuted(bool m) noexcept { voxMuted.store(m, std::memory_order_relaxed); }
    void setBgmMuted(bool m) noexcept { bgmMuted.store(m, std::memory_order_relaxed); }
    void setMasterMuted(bool m) noexcept { masterMuted.store(m, std::memory_order_relaxed); }

    float getVoxGainDb() const noexcept { return voxGainDb.load(std::memory_order_relaxed); }
    float getBgmGainDb() const noexcept { return bgmGainDb.load(std::memory_order_relaxed); }
    float getMasterGainDb() const noexcept { return masterGainDb.load(std::memory_order_relaxed); }
    bool  isVoxMuted() const noexcept { return voxMuted.load(std::memory_order_relaxed); }
    bool  isBgmMuted() const noexcept { return bgmMuted.load(std::memory_order_relaxed); }
    bool  isMasterMuted() const noexcept { return masterMuted.load(std::memory_order_relaxed); }

    // --- Stage Modes ---
    void setMcMode(bool on) noexcept { mcMode.store(on, std::memory_order_relaxed); }
    void setGuestActive(bool on) noexcept { guestActive.store(on, std::memory_order_relaxed); }
    void setAutoFxEnabled(bool on) noexcept { autoFxEnabled.store(on, std::memory_order_relaxed); }
    void setAutoGateStream(bool on) noexcept { autoGateStream.store(on, std::memory_order_relaxed); }

    bool isMcMode() const noexcept { return mcMode.load(std::memory_order_relaxed); }
    bool isGuestActive() const noexcept { return guestActive.load(std::memory_order_relaxed); }
    bool isAutoFxEnabled() const noexcept { return autoFxEnabled.load(std::memory_order_relaxed); }
    bool isAutoGateStream() const noexcept { return autoGateStream.load(std::memory_order_relaxed); }

    // --- Metering ---
    float getMicPeakLinear() const noexcept { return micPeak.load(std::memory_order_relaxed); }
    float getMasterPeakLinear() const noexcept { return masterPeak.load(std::memory_order_relaxed); }
    float getCpuPercent() const noexcept { return static_cast<float>(deviceManager.getCpuUsage() * 100.0); }

    juce::String getDeviceSummary() const
    {
        auto* dev = deviceManager.getCurrentAudioDevice();
        if (dev == nullptr)
            return "NO AUDIO DEVICE";
        return dev->getTypeName() + " • " + juce::String(dev->getCurrentSampleRate() / 1000.0, 1)
             + "kHz / " + juce::String(dev->getCurrentBufferSizeSamples()) + " smp";
    }

    // --- Slot VST3 loading ---
    bool loadVst3IntoSlot(SlotBus bus, int index, const juce::PluginDescription& desc, juce::String& errorOut)
    {
        auto instance = pluginHost.createInstance(desc, currentSampleRate, currentBlockSize, errorOut);
        if (instance == nullptr)
            return false;

        const juce::ScopedLock sl(processLock);
        if (bus == SlotBus::Vocal && index >= 0 && index < ChainConfig::kVocalSlots)
        {
            vocalPlugins[static_cast<std::size_t>(index)] = std::move(instance);
            chainConfig.vocalSlots[static_cast<std::size_t>(index)].isBuiltIn = false;
            chainConfig.vocalSlots[static_cast<std::size_t>(index)].pluginName = desc.name.toStdString();
            chainConfig.vocalSlots[static_cast<std::size_t>(index)].pluginId = desc.createIdentifierString().toStdString();
            chainConfig.vocalSlots[static_cast<std::size_t>(index)].bypassed = false;
            return true;
        }
        if (bus == SlotBus::Bgm && index >= 0 && index < ChainConfig::kBgmSlots)
        {
            bgmPlugins[static_cast<std::size_t>(index)] = std::move(instance);
            chainConfig.bgmSlots[static_cast<std::size_t>(index)].pluginName = desc.name.toStdString();
            chainConfig.bgmSlots[static_cast<std::size_t>(index)].pluginId = desc.createIdentifierString().toStdString();
            chainConfig.bgmSlots[static_cast<std::size_t>(index)].bypassed = false;
            return true;
        }
        if (bus == SlotBus::Master && index >= 0 && index < ChainConfig::kMasterSlots)
        {
            masterPlugins[static_cast<std::size_t>(index)] = std::move(instance);
            chainConfig.masterSlots[static_cast<std::size_t>(index)].pluginName = desc.name.toStdString();
            chainConfig.masterSlots[static_cast<std::size_t>(index)].pluginId = desc.createIdentifierString().toStdString();
            chainConfig.masterSlots[static_cast<std::size_t>(index)].bypassed = false;
            return true;
        }
        return false;
    }

    void restoreBuiltInGate()
    {
        const juce::ScopedLock sl(processLock);
        vocalPlugins[0].reset();
        chainConfig.vocalSlots[0].isBuiltIn = true;
        chainConfig.vocalSlots[0].label = "GATE";
        chainConfig.vocalSlots[0].badge = "BUILT-IN";
        chainConfig.vocalSlots[0].pluginName = "BUILT-IN GATE";
        chainConfig.vocalSlots[0].bypassed = false;
        noiseGate.setBypassed(false);
    }

    juce::AudioPluginInstance* getPluginInstance(SlotBus bus, int index) noexcept
    {
        if (bus == SlotBus::Vocal && index >= 0 && index < ChainConfig::kVocalSlots)
            return vocalPlugins[static_cast<std::size_t>(index)].get();
        if (bus == SlotBus::Bgm && index >= 0 && index < ChainConfig::kBgmSlots)
            return bgmPlugins[static_cast<std::size_t>(index)].get();
        if (bus == SlotBus::Master && index >= 0 && index < ChainConfig::kMasterSlots)
            return masterPlugins[static_cast<std::size_t>(index)].get();
        return nullptr;
    }

    // --- AudioIODeviceCallback ---
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override
    {
        currentSampleRate = device != nullptr ? device->getCurrentSampleRate() : 48000.0;
        currentBlockSize = device != nullptr ? device->getCurrentBufferSizeSamples() : 256;

        noiseGate.prepare(currentSampleRate);
        looper.prepare(currentSampleRate);
        dryScratch.setSize(2, currentBlockSize);
        sendScratch.setSize(2, currentBlockSize);
        midiBuffer.ensureSize(2048);

        for (auto& p : vocalPlugins)  if (p) p->prepareToPlay(currentSampleRate, currentBlockSize);
        for (auto& p : bgmPlugins)    if (p) p->prepareToPlay(currentSampleRate, currentBlockSize);
        for (auto& p : masterPlugins) if (p) p->prepareToPlay(currentSampleRate, currentBlockSize);
    }

    void audioDeviceStopped() override
    {
        noiseGate.reset();
    }

    void audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
                                          int numInputChannels,
                                          float* const* outputChannelData,
                                          int numOutputChannels,
                                          int numSamples,
                                          const juce::AudioIODeviceCallbackContext&) override
    {
        const juce::ScopedTryLock tl(processLock);

        for (int ch = 0; ch < numOutputChannels; ++ch)
            if (outputChannelData[ch] != nullptr)
                juce::FloatVectorOperations::clear(outputChannelData[ch], numSamples);

        if (!tl.isLocked() || numOutputChannels <= 0 || numSamples <= 0)
            return;

        if (dryScratch.getNumSamples() < numSamples)
        {
            dryScratch.setSize(2, numSamples, false, false, true);
            sendScratch.setSize(2, numSamples, false, false, true);
        }

        // Copy vocal mic input (mono duplicated to stereo scratch for plugin compatibility)
        dryScratch.clear();
        if (numInputChannels > 0 && inputChannelData[0] != nullptr)
        {
            dryScratch.copyFrom(0, 0, inputChannelData[0], numSamples);
            if (numInputChannels > 1 && inputChannelData[1] != nullptr)
                dryScratch.copyFrom(1, 0, inputChannelData[1], numSamples);
            else
                dryScratch.copyFrom(1, 0, inputChannelData[0], numSamples);
        }

        // Raw input meter
        float inPk = 0.0f;
        for (int i = 0; i < numSamples; ++i)
            inPk = std::max(inPk, std::abs(dryScratch.getSample(0, i)));
        micPeak.store(inPk, std::memory_order_relaxed);

        // Slot 01 GATE: built-in Noise Gate by default, or external VST3 if swapped
        if (chainConfig.vocalSlots[0].isBuiltIn)
        {
            noiseGate.setBypassed(chainConfig.vocalSlots[0].bypassed);
            noiseGate.process(dryScratch.getArrayOfWritePointers(), 2, numSamples);
        }
        else if (!chainConfig.vocalSlots[0].bypassed && vocalPlugins[0] != nullptr)
        {
            midiBuffer.clear();
            vocalPlugins[0]->processBlock(dryScratch, midiBuffer);
        }

        // Serial Vocal Inserts (slots 02..05)
        for (int i = 1; i < 5; ++i)
        {
            const auto& info = chainConfig.vocalSlots[static_cast<std::size_t>(i)];
            if (info.bypassed || (mcMode.load(std::memory_order_relaxed) && i == 4))
                continue;
            if (auto* p = vocalPlugins[static_cast<std::size_t>(i)].get())
            {
                midiBuffer.clear();
                p->processBlock(dryScratch, midiBuffer);
            }
        }

        // Parallel Vocal Sends (slots 06..08, dry stays intact)
        if (!mcMode.load(std::memory_order_relaxed))
        {
            for (int i = 5; i < ChainConfig::kVocalSlots; ++i)
            {
                const auto& info = chainConfig.vocalSlots[static_cast<std::size_t>(i)];
                if (info.bypassed)
                    continue;
                if (auto* p = vocalPlugins[static_cast<std::size_t>(i)].get())
                {
                    sendScratch.makeCopyOf(dryScratch, true);
                    midiBuffer.clear();
                    p->processBlock(sendScratch, midiBuffer);
                    const float sendMix = info.mix;
                    dryScratch.addFrom(0, 0, sendScratch, 0, 0, numSamples, sendMix);
                    dryScratch.addFrom(1, 0, sendScratch, 1, 0, numSamples, sendMix);
                }
            }
        }

        // 3-Layer Choir Looper post-vocal chain
        looper.process(dryScratch.getReadPointer(0),
                       dryScratch.getWritePointer(0),
                       dryScratch.getWritePointer(1),
                       numSamples);

        // Apply quick-balance VOX fader & mute
        const float voxG = voxMuted.load(std::memory_order_relaxed) ? 0.0f : voxGainLinear.load(std::memory_order_relaxed);
        dryScratch.applyGain(voxG);

        // Master Bus VST3 Inserts (slots 01..06)
        for (int i = 0; i < ChainConfig::kMasterSlots; ++i)
        {
            if (chainConfig.masterSlots[static_cast<std::size_t>(i)].bypassed)
                continue;
            if (auto* p = masterPlugins[static_cast<std::size_t>(i)].get())
            {
                midiBuffer.clear();
                p->processBlock(dryScratch, midiBuffer);
            }
        }

        // Apply master knob & mute
        const float mstG = masterMuted.load(std::memory_order_relaxed) ? 0.0f : masterGainLinear.load(std::memory_order_relaxed);
        dryScratch.applyGain(mstG);

        float outPk = 0.0f;
        const int chToCopy = std::min(2, numOutputChannels);
        for (int ch = 0; ch < chToCopy; ++ch)
        {
            juce::FloatVectorOperations::copy(outputChannelData[ch], dryScratch.getReadPointer(ch), numSamples);
            for (int i = 0; i < numSamples; ++i)
                outPk = std::max(outPk, std::abs(outputChannelData[ch][i]));
        }
        masterPeak.store(outPk, std::memory_order_relaxed);
    }

    // --- MidiInputCallback (ready for MIDI LEARN footswitches) ---
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& msg) override
    {
        if (msg.isNoteOn() || (msg.isController() && msg.getControllerValue() > 63))
        {
            const int num = msg.isNoteOn() ? msg.getNoteNumber() : msg.getControllerNumber();
            if (num == 60 || num == 20) looper.toggleAllSync();
            else if (num == 61 || num == 21) setMcMode(!isMcMode());
        }
    }

private:
    static float dbToGain(float db) noexcept
    {
        return (db <= -60.0f) ? 0.0f : std::pow(10.0f, db * 0.05f);
    }

    void enableAllMidiInputs()
    {
        for (const auto& info : juce::MidiInput::getAvailableDevices())
            deviceManager.setMidiInputDeviceEnabled(info.identifier, true);
        deviceManager.addMidiInputDeviceCallback({}, this);
    }

    void disableAllMidiInputs()
    {
        deviceManager.removeMidiInputDeviceCallback({}, this);
    }

    juce::AudioDeviceManager deviceManager;
    PluginHostManager pluginHost;
    BuiltInNoiseGate noiseGate;
    ChoirLooper looper;
    CueManager cueManager;
    ChainConfig chainConfig;

    std::array<std::unique_ptr<juce::AudioPluginInstance>, ChainConfig::kVocalSlots>  vocalPlugins;
    std::array<std::unique_ptr<juce::AudioPluginInstance>, ChainConfig::kBgmSlots>    bgmPlugins;
    std::array<std::unique_ptr<juce::AudioPluginInstance>, ChainConfig::kMasterSlots> masterPlugins;

    juce::CriticalSection processLock;
    juce::AudioBuffer<float> dryScratch;
    juce::AudioBuffer<float> sendScratch;
    juce::MidiBuffer midiBuffer;

    double currentSampleRate = 48000.0;
    int currentBlockSize = 256;

    std::atomic<float> voxGainDb     { -2.4f };
    std::atomic<float> bgmGainDb     { -6.0f };
    std::atomic<float> masterGainDb  {  0.0f };
    std::atomic<float> voxGainLinear { 0.7586f };
    std::atomic<float> bgmGainLinear { 0.5012f };
    std::atomic<float> masterGainLinear { 1.0f };

    std::atomic<bool> voxMuted       { false };
    std::atomic<bool> bgmMuted       { false };
    std::atomic<bool> masterMuted    { false };
    std::atomic<bool> mcMode         { false };
    std::atomic<bool> guestActive    { false };
    std::atomic<bool> autoFxEnabled  { true };
    std::atomic<bool> autoGateStream { true };

    std::atomic<float> micPeak    { 0.0f };
    std::atomic<float> masterPeak { 0.0f };
};

} // namespace gladvox
