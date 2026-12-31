#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <map>

namespace gladvox
{
enum class MidiTarget
{
    None,
    VoxGain,
    BgmGain,
    PadGain,
    MasterGain,
    VoxMute,
    BgmMute,
    McMode,
    GuestToggle,
    LooperF1,
    LooperF2,
    LooperF3,
    LooperSyncF4,
    CuePlay,
    PadStopAll,
    Soundpad1,
    Soundpad2,
    Soundpad3,
    Soundpad4,
    Soundpad5,
    Soundpad6,
    Soundpad7,
    Soundpad8
};

/**
 * Persistent MIDI CC Learn map for M-Vave SMC-Mixer (User/CC# Mode) and USB MIDI footswitches.
 * Saved to %APPDATA%/GLADVOX/midi_map.xml.
 */
class MidiLearnMap
{
public:
    MidiLearnMap()
    {
        loadDefaultMap();
        loadFromDisk();
    }

    void loadDefaultMap()
    {
        ccToTarget.clear();
        // Matches recommended M-Vave SMC-Mixer User Mode layout
        ccToTarget[10] = MidiTarget::VoxGain;
        ccToTarget[11] = MidiTarget::BgmGain;
        ccToTarget[12] = MidiTarget::PadGain;
        ccToTarget[37] = MidiTarget::MasterGain;
        ccToTarget[40] = MidiTarget::VoxMute;
        ccToTarget[41] = MidiTarget::BgmMute;
        ccToTarget[20] = MidiTarget::LooperSyncF4;
        ccToTarget[21] = MidiTarget::McMode;
        ccToTarget[22] = MidiTarget::LooperF1;
        ccToTarget[23] = MidiTarget::LooperF2;
        ccToTarget[24] = MidiTarget::LooperF3;
        ccToTarget[25] = MidiTarget::CuePlay;
        ccToTarget[26] = MidiTarget::GuestToggle;
    }

    void beginLearn(MidiTarget target) noexcept
    {
        learningTarget = target;
    }

    void cancelLearn() noexcept
    {
        learningTarget = MidiTarget::None;
    }

    bool isLearning() const noexcept
    {
        return learningTarget != MidiTarget::None;
    }

    MidiTarget getLearningTarget() const noexcept
    {
        return learningTarget;
    }

    /** Returns true if CC was consumed by learn mode. */
    bool handleLearnCC(int ccNumber)
    {
        if (learningTarget == MidiTarget::None)
            return false;
        const juce::ScopedLock sl(lock);
        ccToTarget[ccNumber] = learningTarget;
        learningTarget = MidiTarget::None;
        saveToDisk();
        return true;
    }

    MidiTarget lookupCC(int ccNumber) const
    {
        const juce::ScopedLock sl(lock);
        auto it = ccToTarget.find(ccNumber);
        return it != ccToTarget.end() ? it->second : MidiTarget::None;
    }

    static juce::File getMapFile()
    {
        auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                       .getChildFile("GLADVOX");
        dir.createDirectory();
        return dir.getChildFile("midi_map.xml");
    }

    void saveToDisk() const
    {
        juce::XmlElement root("GladvoxMidiMap");
        for (const auto& kv : ccToTarget)
        {
            auto* item = root.createNewChildElement("Binding");
            item->setAttribute("cc", kv.first);
            item->setAttribute("target", static_cast<int>(kv.second));
        }
        root.writeTo(getMapFile());
    }

    void loadFromDisk()
    {
        auto f = getMapFile();
        if (!f.existsAsFile())
            return;
        if (auto xml = juce::XmlDocument::parse(f))
        {
            const juce::ScopedLock sl(lock);
            ccToTarget.clear();
            for (auto* child : xml->getChildIterator())
            {
                if (child->hasTagName("Binding"))
                {
                    int cc = child->getIntAttribute("cc", -1);
                    int t  = child->getIntAttribute("target", 0);
                    if (cc >= 0 && cc <= 127)
                        ccToTarget[cc] = static_cast<MidiTarget>(t);
                }
            }
        }
    }

private:
    mutable juce::CriticalSection lock;
    std::map<int, MidiTarget> ccToTarget;
    MidiTarget learningTarget = MidiTarget::None;
};

} // namespace gladvox
