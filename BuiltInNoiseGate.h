#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>

namespace gladvox
{
/**
 * Zero-latency built-in Noise Gate DSP (slot 01 GATE).
 * The ONLY internal audio DSP inside GLADVOX v0.2.0.
 * All other processing slots (02–08, BGM, MASTER) host external VST3 plugins.
 */
class BuiltInNoiseGate
{
public:
    void prepare(double sampleRate) noexcept
    {
        currentSampleRate = std::max(8000.0, sampleRate);
        envelope = 0.0f;
        gain = 1.0f;
        holdCounter = 0;
        updateCoefficients();
    }

    void reset() noexcept
    {
        envelope = 0.0f;
        gain = bypassed.load(std::memory_order_relaxed) ? 1.0f : rangeLinear;
        holdCounter = 0;
        currentGainReductionDb.store(0.0f, std::memory_order_relaxed);
        gateOpen.store(true, std::memory_order_relaxed);
    }

    void setThresholdDb(float db) noexcept
    {
        thresholdDb.store(std::clamp(db, -80.0f, 0.0f), std::memory_order_relaxed);
        updateCoefficients();
    }

    void setAttackMs(float ms) noexcept
    {
        attackMs.store(std::clamp(ms, 0.1f, 50.0f), std::memory_order_relaxed);
        updateCoefficients();
    }

    void setHoldMs(float ms) noexcept
    {
        holdMs.store(std::clamp(ms, 0.0f, 1000.0f), std::memory_order_relaxed);
        updateCoefficients();
    }

    void setReleaseMs(float ms) noexcept
    {
        releaseMs.store(std::clamp(ms, 5.0f, 2000.0f), std::memory_order_relaxed);
        updateCoefficients();
    }

    void setRangeDb(float db) noexcept
    {
        rangeDb.store(std::clamp(db, -96.0f, 0.0f), std::memory_order_relaxed);
        updateCoefficients();
    }

    void setBypassed(bool shouldBypass) noexcept
    {
        bypassed.store(shouldBypass, std::memory_order_relaxed);
    }

    float getThresholdDb() const noexcept { return thresholdDb.load(std::memory_order_relaxed); }
    float getAttackMs() const noexcept    { return attackMs.load(std::memory_order_relaxed); }
    float getHoldMs() const noexcept      { return holdMs.load(std::memory_order_relaxed); }
    float getReleaseMs() const noexcept   { return releaseMs.load(std::memory_order_relaxed); }
    float getRangeDb() const noexcept     { return rangeDb.load(std::memory_order_relaxed); }
    bool  isBypassed() const noexcept     { return bypassed.load(std::memory_order_relaxed); }

    float getGainReductionDb() const noexcept { return currentGainReductionDb.load(std::memory_order_relaxed); }
    bool  isOpen() const noexcept             { return gateOpen.load(std::memory_order_relaxed); }

    /** Processes stereo (or mono) planar float buffers in-place with zero latency. */
    void process(float* const* channelData, int numChannels, int numSamples) noexcept
    {
        if (channelData == nullptr || numChannels <= 0 || numSamples <= 0)
            return;

        if (bypassed.load(std::memory_order_relaxed))
        {
            currentGainReductionDb.store(0.0f, std::memory_order_relaxed);
            gateOpen.store(true, std::memory_order_relaxed);
            return;
        }

        const float openThresh = dbToLinear(thresholdDb.load(std::memory_order_relaxed));
        const float closeThresh = openThresh * hysteresisFactor; // ~3 dB hysteresis prevents chatter
        const float floorGain = rangeLinear;

        bool anyOpen = false;
        float minGainSeen = 1.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float peak = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                if (channelData[ch] != nullptr)
                    peak = std::max(peak, std::abs(channelData[ch][i]));
            }

            // Fast envelope follower for peak detection
            if (peak > envelope)
                envelope = peak;
            else
                envelope = envelope * envDecayCoeff + peak * (1.0f - envDecayCoeff);

            bool shouldOpen = false;
            if (isCurrentlyOpen)
            {
                if (envelope >= closeThresh)
                {
                    holdCounter = holdSamples;
                    shouldOpen = true;
                }
                else if (holdCounter > 0)
                {
                    --holdCounter;
                    shouldOpen = true;
                }
                else
                {
                    shouldOpen = false;
                }
            }
            else
            {
                if (envelope >= openThresh)
                {
                    holdCounter = holdSamples;
                    shouldOpen = true;
                }
            }

            isCurrentlyOpen = shouldOpen;
            const float targetGain = shouldOpen ? 1.0f : floorGain;
            const float coeff = (targetGain > gain) ? attackCoeff : releaseCoeff;
            gain = targetGain + coeff * (gain - targetGain);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                if (channelData[ch] != nullptr)
                    channelData[ch][i] *= gain;
            }

            if (shouldOpen)
                anyOpen = true;
            if (gain < minGainSeen)
                minGainSeen = gain;
        }

        const float grDb = (minGainSeen <= 1.0e-5f)
            ? -96.0f
            : 20.0f * std::log10(std::clamp(minGainSeen, 1.0e-5f, 1.0f));

        currentGainReductionDb.store(std::min(0.0f, grDb), std::memory_order_relaxed);
        gateOpen.store(anyOpen, std::memory_order_relaxed);
    }

    static float dbToLinear(float db) noexcept
    {
        return std::pow(10.0f, db * 0.05f);
    }

private:
    void updateCoefficients() noexcept
    {
        const float atkSec = std::max(0.0001f, attackMs.load(std::memory_order_relaxed) * 0.001f);
        const float relSec = std::max(0.005f, releaseMs.load(std::memory_order_relaxed) * 0.001f);

        attackCoeff = std::exp(-1.0f / static_cast<float>(currentSampleRate * atkSec));
        releaseCoeff = std::exp(-1.0f / static_cast<float>(currentSampleRate * relSec));
        envDecayCoeff = std::exp(-1.0f / static_cast<float>(currentSampleRate * 0.010));
        holdSamples = static_cast<int>(currentSampleRate * (holdMs.load(std::memory_order_relaxed) * 0.001f));
        rangeLinear = dbToLinear(rangeDb.load(std::memory_order_relaxed));
    }

    double currentSampleRate = 48000.0;
    float envelope = 0.0f;
    float gain = 1.0f;
    int holdCounter = 0;
    int holdSamples = 3840;
    bool isCurrentlyOpen = false;

    float attackCoeff = 0.99f;
    float releaseCoeff = 0.999f;
    float envDecayCoeff = 0.995f;
    float rangeLinear = 0.01f;
    static constexpr float hysteresisFactor = 0.70794578f; // -3 dB

    std::atomic<float> thresholdDb { -42.0f };
    std::atomic<float> attackMs    { 2.0f };
    std::atomic<float> holdMs      { 80.0f };
    std::atomic<float> releaseMs   { 120.0f };
    std::atomic<float> rangeDb     { -40.0f };
    std::atomic<bool>  bypassed    { false };

    std::atomic<float> currentGainReductionDb { 0.0f };
    std::atomic<bool>  gateOpen { false };
};

} // namespace gladvox
