#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace gladvox
{
enum class LooperState
{
    Empty,
    Armed,
    Recording,
    Playing,
    Overdubbing,
    Stopped
};

/**
 * 3-Layer Choir Looper (F1 • LOW [L], F2 • HARM [C], F3 • HIGH [R]).
 * Supports ALL SYNC [F4], AUTO-ARM (-45 dB), and AUTO-TRIM SILENCE (fade-in/out).
 */
class ChoirLooper
{
public:
    static constexpr int kNumLayers = 3;
    static constexpr std::size_t kMaxSeconds = 30;

    struct Layer
    {
        std::string label;
        float pan = 0.0f;         // -1.0 Left, 0.0 Center, +1.0 Right
        float gain = 0.85f;
        bool muted = false;
        LooperState state = LooperState::Empty;
        std::vector<float> audio;
        std::size_t playCursor = 0;
    };

    ChoirLooper()
    {
        layers[0].label = "F1 • LOW [L]";
        layers[0].pan = -0.75f;
        layers[1].label = "F2 • HARM [C]";
        layers[1].pan = 0.0f;
        layers[2].label = "F3 • HIGH [R]";
        layers[2].pan = 0.75f;
    }

    void prepare(double sampleRate) noexcept
    {
        sr = std::max(8000.0, sampleRate);
        const std::size_t cap = static_cast<std::size_t>(sr) * kMaxSeconds;
        for (auto& layer : layers)
            layer.audio.reserve(cap);
    }

    void setAutoArm(bool enabled, float thresholdDb = -45.0f) noexcept
    {
        autoArmEnabled = enabled;
        autoArmThresholdLinear = std::pow(10.0f, thresholdDb * 0.05f);
    }

    void setAutoTrim(bool enabled) noexcept
    {
        autoTrimEnabled = enabled;
    }

    bool isAutoArmEnabled() const noexcept  { return autoArmEnabled; }
    bool isAutoTrimEnabled() const noexcept { return autoTrimEnabled; }

    Layer& getLayer(int index) noexcept { return layers[std::clamp(index, 0, kNumLayers - 1)]; }
    const Layer& getLayer(int index) const noexcept { return layers[std::clamp(index, 0, kNumLayers - 1)]; }

    void triggerLayer(int index) noexcept
    {
        auto& layer = getLayer(index);
        switch (layer.state)
        {
            case LooperState::Empty:
                layer.audio.clear();
                layer.playCursor = 0;
                layer.state = autoArmEnabled ? LooperState::Armed : LooperState::Recording;
                break;
            case LooperState::Armed:
            case LooperState::Recording:
                finishRecording(layer);
                break;
            case LooperState::Playing:
                layer.state = LooperState::Stopped;
                break;
            case LooperState::Overdubbing:
                layer.state = LooperState::Playing;
                break;
            case LooperState::Stopped:
                layer.playCursor = 0;
                layer.state = layer.audio.empty() ? LooperState::Empty : LooperState::Playing;
                break;
        }
    }

    void toggleOverdub(int index) noexcept
    {
        auto& layer = getLayer(index);
        if (layer.audio.empty())
            return;
        layer.state = (layer.state == LooperState::Overdubbing) ? LooperState::Playing : LooperState::Overdubbing;
    }

    void clearLayer(int index) noexcept
    {
        auto& layer = getLayer(index);
        layer.audio.clear();
        layer.playCursor = 0;
        layer.state = LooperState::Empty;
    }

    /** Sample-accurate ALL SYNC [F4]: play/stop all populated layers together. */
    void toggleAllSync() noexcept
    {
        bool anyPlaying = false;
        bool anyPopulated = false;
        for (const auto& l : layers)
        {
            if (!l.audio.empty())
            {
                anyPopulated = true;
                if (l.state == LooperState::Playing || l.state == LooperState::Overdubbing)
                    anyPlaying = true;
            }
        }
        if (!anyPopulated)
            return;

        for (auto& l : layers)
        {
            if (l.audio.empty())
                continue;
            l.playCursor = 0;
            l.state = anyPlaying ? LooperState::Stopped : LooperState::Playing;
        }
    }

    /** Processes mono vocal input and adds stereo looper output into outL / outR. */
    void process(const float* monoMicIn, float* outL, float* outR, int numSamples) noexcept
    {
        if (monoMicIn == nullptr || outL == nullptr || outR == nullptr || numSamples <= 0)
            return;

        const std::size_t maxLen = static_cast<std::size_t>(sr) * kMaxSeconds;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inSample = monoMicIn[i];

            for (auto& l : layers)
            {
                if (l.state == LooperState::Armed)
                {
                    if (std::abs(inSample) >= autoArmThresholdLinear)
                        l.state = LooperState::Recording;
                }

                if (l.state == LooperState::Recording)
                {
                    if (l.audio.size() < maxLen)
                        l.audio.push_back(inSample);
                    else
                        finishRecording(l);
                }
                else if (l.state == LooperState::Playing || l.state == LooperState::Overdubbing)
                {
                    if (!l.audio.empty())
                    {
                        const float s = l.audio[l.playCursor];
                        if (l.state == LooperState::Overdubbing)
                            l.audio[l.playCursor] = std::clamp(s + inSample * 0.7f, -1.0f, 1.0f);

                        if (!l.muted)
                        {
                            const float panAngle = (l.pan + 1.0f) * 0.25f * 3.14159265359f;
                            outL[i] += s * l.gain * std::cos(panAngle);
                            outR[i] += s * l.gain * std::sin(panAngle);
                        }

                        if (++l.playCursor >= l.audio.size())
                            l.playCursor = 0;
                    }
                }
            }
        }
    }

private:
    void finishRecording(Layer& layer) noexcept
    {
        if (layer.audio.empty())
        {
            layer.state = LooperState::Empty;
            return;
        }

        if (autoTrimEnabled)
            trimSilence(layer.audio);

        layer.playCursor = 0;
        layer.state = layer.audio.empty() ? LooperState::Empty : LooperState::Playing;
    }

    void trimSilence(std::vector<float>& buf) noexcept
    {
        const float thresh = std::pow(10.0f, -48.0f * 0.05f);
        const std::size_t preRoll = static_cast<std::size_t>(sr * 0.008); // 8 ms pre-roll

        std::size_t start = 0;
        while (start < buf.size() && std::abs(buf[start]) < thresh)
            ++start;
        if (start >= buf.size())
        {
            buf.clear();
            return;
        }
        start = (start > preRoll) ? (start - preRoll) : 0;

        std::size_t end = buf.size();
        while (end > start && std::abs(buf[end - 1]) < thresh)
            --end;
        end = std::min(buf.size(), end + preRoll);

        if (start > 0 || end < buf.size())
            buf = std::vector<float>(buf.begin() + static_cast<std::ptrdiff_t>(start),
                                     buf.begin() + static_cast<std::ptrdiff_t>(end));

        // 6 ms linear fade-in / fade-out to avoid loop clicks
        const std::size_t fadeLen = std::min(buf.size() / 4, static_cast<std::size_t>(sr * 0.006));
        for (std::size_t i = 0; i < fadeLen; ++i)
        {
            const float g = static_cast<float>(i) / static_cast<float>(std::max<std::size_t>(1, fadeLen));
            buf[i] *= g;
            buf[buf.size() - 1 - i] *= g;
        }
    }

    double sr = 48000.0;
    bool autoArmEnabled = true;
    bool autoTrimEnabled = true;
    float autoArmThresholdLinear = 0.0056234f; // -45 dB
    std::array<Layer, kNumLayers> layers {};
};

} // namespace gladvox
