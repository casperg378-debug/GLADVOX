#pragma once

#include <array>
#include <string>

namespace gladvox
{
enum class SlotBus
{
    Vocal,
    Bgm,
    Master
};

struct ChainSlotInfo
{
    int index = 0;            // 0-based index within bus
    SlotBus bus = SlotBus::Vocal;
    std::string label;        // Editable label (double-click / right-click Rename)
    std::string badge;        // e.g. "CUE 2", "CUE 3", "BUILT-IN"
    bool isParallel = false;  // true for 06 HARMONY, 07 DELAY, 08 REVERB (and switchable on 05 PHONE)
    bool isBuiltIn = false;   // true ONLY for slot 01 GATE (default)
    bool bypassed = false;
    float mix = 1.0f;         // 0..1 wet send level for parallel slots
    std::string pluginName;   // Loaded VST3 name or "BUILT-IN GATE"
    std::string pluginId;     // JUCE PluginDescription identifier
};

/**
 * GLADVOX v0.2.0 default chain layout:
 * - Vocal: 01 GATE [BUILT-IN / opt VST3], 02 TUNE, 03 EQ, 04 COMP, 05 PHONE [CUE 2],
 *          06 HARMONY [PAR • CUE 3], 07 DELAY [PAR], 08 REVERB [PAR]
 * - BGM:   6 VST3 insert slots
 * - Master:6 VST3 insert slots
 */
struct ChainConfig
{
    static constexpr int kVocalSlots  = 8;
    static constexpr int kBgmSlots    = 6;
    static constexpr int kMasterSlots = 6;

    std::array<ChainSlotInfo, kVocalSlots>  vocalSlots {};
    std::array<ChainSlotInfo, kBgmSlots>    bgmSlots {};
    std::array<ChainSlotInfo, kMasterSlots> masterSlots {};

    ChainConfig()
    {
        vocalSlots = {{
            { 0, SlotBus::Vocal, "GATE",    "BUILT-IN", false, true,  false, 1.0f, "BUILT-IN GATE", "" },
            { 1, SlotBus::Vocal, "TUNE",    "",         false, false, false, 1.0f, "VST3", "" },
            { 2, SlotBus::Vocal, "EQ",      "",         false, false, false, 1.0f, "VST3", "" },
            { 3, SlotBus::Vocal, "COMP",    "",         false, false, false, 1.0f, "VST3", "" },
            { 4, SlotBus::Vocal, "PHONE",   "CUE 2",    false, false, true,  1.0f, "VST3", "" },
            { 5, SlotBus::Vocal, "HARMONY", "CUE 3",    true,  false, true,  0.65f,"VST3", "" },
            { 6, SlotBus::Vocal, "DELAY",   "",         true,  false, false, 0.35f,"VST3", "" },
            { 7, SlotBus::Vocal, "REVERB",  "",         true,  false, false, 0.40f,"VST3", "" }
        }};

        for (int i = 0; i < kBgmSlots; ++i)
            bgmSlots[i] = { i, SlotBus::Bgm, i == 0 ? "BGM EQ" : (i == 1 ? "VOCAL CARVE" : "EMPTY"), "", false, false, i > 1, 1.0f, "VST3", "" };

        for (int i = 0; i < kMasterSlots; ++i)
            masterSlots[i] = { i, SlotBus::Master, i == 0 ? "GLUE COMP" : (i == 1 ? "MASTER EQ" : (i == 2 ? "LIMITER" : "EMPTY")), "", false, false, i > 2, 1.0f, "VST3", "" };
    }
};

} // namespace gladvox
