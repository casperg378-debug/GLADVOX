#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>

namespace gladvox
{
/**
 * 8-slot live Soundpad engine (Q/W/E/R/A/S/D/F) with ONE-SHOT / LOOP playback,
 * WAV/MP3/AIFF/FLAC file loading via JUCE AudioFormatManager, and STOP ALL [ESC].
 */
class SoundpadEngine
{
public:
    static constexpr int kNumPads = 8;

    struct Pad
    {
        juce::String label;
        juce::String keyHint;
        juce::String fileName;
        bool loopMode = false;
        bool isPlaying = false;
        float volume = 0.9f;
        juce::AudioBuffer<float> buffer;
        double sampleRate = 48000.0;
        int cursor = 0;
    };

    SoundpadEngine()
    {
        formatManager.registerBasicFormats();
        const char* labels[kNumPads] = { "APPLAUSE", "LAUGH", "AIRHORN", "INTRO",
                                         "DRUM ROLL", "CHEERS", "WHOOSH", "OUTRO" };
        const char* keys[kNumPads]   = { "Q", "W", "E", "R", "A", "S", "D", "F" };
        const bool loops[kNumPads]   = { false, false, false, true, false, false, false, true };

        for (int i = 0; i < kNumPads; ++i)
        {
            pads[static_cast<std::size_t>(i)].label = labels[i];
            pads[static_cast<std::size_t>(i)].keyHint = keys[i];
            pads[static_cast<std::size_t>(i)].loopMode = loops[i];
        }
    }

    Pad& getPad(int idx) noexcept { return pads[static_cast<std::size_t>(juce::jlimit(0, kNumPads - 1, idx))]; }
    const Pad& getPad(int idx) const noexcept { return pads[static_cast<std::size_t>(juce::jlimit(0, kNumPads - 1, idx))]; }

    void setMasterGainDb(float db) noexcept
    {
        masterGainLinear.store(db <= -60.0f ? 0.0f : std::pow(10.0f, db * 0.05f), std::memory_order_relaxed);
    }

    float getPeakLinear() const noexcept { return peakLinear.load(std::memory_order_relaxed); }

    bool loadFile(int idx, const juce::File& file)
    {
        std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
        if (reader == nullptr)
            return false;

        juce::AudioBuffer<float> loaded(static_cast<int>(juce::jmin<juce::uint32>(2, reader->numChannels)),
                                        static_cast<int>(reader->lengthInSamples));
        if (!reader->read(&loaded, 0, loaded.getNumSamples(), 0, true, loaded.getNumChannels() > 1))
            return false;

        const juce::ScopedLock sl(lock);
        auto& pad = getPad(idx);
        pad.buffer = std::move(loaded);
        pad.sampleRate = reader->sampleRate;
        pad.fileName = file.getFileName();
        pad.label = file.getFileNameWithoutExtension().toUpperCase().substring(0, 12);
        pad.cursor = 0;
        pad.isPlaying = false;
        return true;
    }

    void triggerPad(int idx) noexcept
    {
        const juce::ScopedLock sl(lock);
        auto& pad = getPad(idx);
        if (pad.buffer.getNumSamples() <= 0)
            return;

        if (pad.loopMode && pad.isPlaying)
        {
            pad.isPlaying = false;
        }
        else
        {
            pad.cursor = 0;
            pad.isPlaying = true;
        }
    }

    void toggleLoopMode(int idx) noexcept
    {
        const juce::ScopedLock sl(lock);
        auto& pad = getPad(idx);
        pad.loopMode = !pad.loopMode;
    }

    void stopAll() noexcept
    {
        const juce::ScopedLock sl(lock);
        for (auto& pad : pads)
        {
            pad.isPlaying = false;
            pad.cursor = 0;
        }
    }

    bool anyPlaying() const noexcept
    {
        for (const auto& pad : pads)
            if (pad.isPlaying)
                return true;
        return false;
    }

    void processAdd(float* outL, float* outR, int numSamples) noexcept
    {
        if (outL == nullptr || outR == nullptr || numSamples <= 0)
            return;

        const juce::ScopedTryLock tl(lock);
        if (!tl.isLocked())
            return;

        const float masterG = masterGainLinear.load(std::memory_order_relaxed);
        float pk = 0.0f;

        for (auto& pad : pads)
        {
            if (!pad.isPlaying || pad.buffer.getNumSamples() <= 0)
                continue;

            const int total = pad.buffer.getNumSamples();
            const int chs = pad.buffer.getNumChannels();
            const float* srcL = pad.buffer.getReadPointer(0);
            const float* srcR = chs > 1 ? pad.buffer.getReadPointer(1) : srcL;
            const float g = pad.volume * masterG;

            for (int i = 0; i < numSamples; ++i)
            {
                if (pad.cursor >= total)
                {
                    if (pad.loopMode)
                        pad.cursor = 0;
                    else
                    {
                        pad.isPlaying = false;
                        break;
                    }
                }
                const float l = srcL[pad.cursor] * g;
                const float r = srcR[pad.cursor] * g;
                outL[i] += l;
                outR[i] += r;
                pk = std::max(pk, std::max(std::abs(l), std::abs(r)));
                ++pad.cursor;
            }
        }

        peakLinear.store(pk, std::memory_order_relaxed);
    }

private:
    juce::AudioFormatManager formatManager;
    juce::CriticalSection lock;
    std::array<Pad, kNumPads> pads {};
    std::atomic<float> masterGainLinear { 1.0f };
    std::atomic<float> peakLinear { 0.0f };
};

} // namespace gladvox
