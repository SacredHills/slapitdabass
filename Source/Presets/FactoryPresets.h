#pragma once
#include "../Parameters/ParameterSpec.h"

namespace sidb
{
struct FactoryPreset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;   // overrides on top of parameter defaults
};

/** Output trims were set from offline renders of the test bass signal (level matching only);
    the voicing itself still needs evaluation by ear with real instruments. */
inline const std::vector<FactoryPreset>& factoryPresets()
{
    // model: 0 Tube 1 Solid 2 Metal
    // amp: 0 Grind 1 Growl 2 Fury 3 Nuclear.  cab: 0 4x10, 1 8x10, 2 1x15, 3 2x10, 4 6x10, 5 DI
    static const std::vector<FactoryPreset> p = {
        { "Init", "Init", { { "out_gain", 5.2f }    } },
        { "Modern Djent", "Metal", { { "out_gain", 1.8f }, { "mid_center", 445 }, { "gate_on", 1 }, { "gate_thresh", -52 }, { "gate_release", 70 }, { "xover_low", 180 }, { "xover_high", 1100 },
            { "mid_model", 2 }, { "mid_drive", 0.55f }, { "mid_character", 0.65f }, { "high_model", 1 }, { "high_drive", 0.5f }, { "high_level", -1 },
            { "low_comp_ratio", 6 }, { "low_comp_thresh", -28 }, { "pick_attack", 0.3f }, { "trans_attack", 0.25f },
            { "cab_a_ir", 0 } } },
        { "Tight Death Metal", "Metal", { { "xover_high", 1400 }, { "mid_center", 473 }, { "out_gain", 2.2f }, { "gate_on", 1 }, { "gate_thresh", -48 }, { "gate_release", 60 }, { "xover_low", 160 },
            { "mid_model", 2 }, { "mid_drive", 0.6f }, { "high_model", 1 }, { "high_drive", 0.5f },
            { "low_transient", -0.2f }, { "sub_cut", 35 }, { "cab_a_ir", 4 } } },
        { "Modern Metalcore", "Metal", { { "xover_low", 220 }, { "xover_high", 1400 }, { "mid_center", 555 }, { "out_gain", 2.7f }, { "gate_on", 1 }, { "mid_model", 2 }, { "mid_drive", 0.6f }, { "high_model", 2 }, { "high_drive", 0.4f },
            { "pick_attack", 0.25f }, { "mix_ready", 1 }, { "cab_a_ir", 0 },
            { "cab_b_ir", 3 }, { "cab_blend", 0.35f } } },
        { "Brutal Death Metal", "Metal", { { "xover_low", 220 }, { "xover_high", 1400 }, { "mid_center", 555 }, { "out_gain", 2.3f }, { "gate_on", 1 }, { "gate_thresh", -45 }, { "mid_model", 2 }, { "mid_drive", 0.7f },
            { "high_model", 2 }, { "high_drive", 0.45f }, { "high_level", -4 },
            { "fizz_amount", 0.6f }, { "low_comp_ratio", 8 }, { "cab_a_ir", 1 } } },
        { "Technical Death Metal", "Metal", { { "xover_low", 220 }, { "xover_high", 1400 }, { "mid_center", 555 }, { "out_gain", 1.0f }, { "gate_on", 1 }, { "gate_release", 45 }, { "gate_hold", 20 }, { "mid_model", 1 }, { "mid_drive", 0.5f },
            { "high_model", 0 }, { "high_drive", 0.5f }, { "trans_attack", 0.4f }, { "pick_attack", 0.4f },
            { "cab_a_ir", 3 } } },
        { "Deathcore", "Metal", { { "mid_center", 387 }, { "out_gain", 0.6f }, { "gate_on", 1 }, { "gate_thresh", -46 }, { "xover_low", 150 }, { "xover_high", 1000 }, { "mid_model", 2 },
            { "mid_drive", 0.75f }, { "high_model", 1 }, { "high_drive", 0.5f },
            { "sub_enhance", 0.3f }, { "sat_amount", 0.2f }, { "cab_a_ir", 4 } } },
        { "Industrial Metal", "Metal", { { "xover_low", 220 }, { "xover_high", 1400 }, { "mid_center", 555 }, { "out_gain", 4.1f }, { "gate_on", 1 }, { "mid_model", 1 }, { "mid_drive", 0.65f }, { "high_model", 2 }, { "high_drive", 0.55f },
            { "high_level", -6 }, { "comp_on", 1 }, { "comp_thresh", -20 }, { "comp_ratio", 6 },
            { "cab_a_ir", 3 }, { "cab_highcut", 7500 } } },
        { "Progressive Metal", "Metal", { { "xover_low", 220 }, { "xover_high", 1400 }, { "mid_center", 555 }, { "out_gain", 2.5f }, { "mid_model", 0 }, { "mid_drive", 0.55f }, { "high_model", 2 }, { "high_drive", 0.35f },
            { "width", 1.2f }, { "pick_attack", 0.15f }, { "cab_a_ir", 0 },
            { "cab_b_ir", 2 }, { "cab_blend", 0.25f } } },
    };
    return p;
}

inline void applyPreset (const FactoryPreset& preset, EngineParams& p)
{
    p = EngineParams {};
    for (const auto& [id, v] : preset.values)
        for (const auto& s : parameterSpecs())
            if (s.id == id) { s.ref (p) = v; break; }
}
} // namespace sidb
