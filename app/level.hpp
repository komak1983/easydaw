// The settings of a sound change the sound, not its level (simon): what keeps them there.
#pragma once

#include <cstdint>
#include <enaga/dsp.hpp>

namespace easydaw {

// CORPS, the colour of a track (ToneMods): the gain that leaves a sound as loud after a stage as before it, from its energy a block, each side: quick up,
// slow down (0.4 s), so a tail rings out as it would. Never louder.
struct SameLevel {
    float in = 0.0f, out = 0.0f;
    float follow(float before, float after, uint32_t frames, float slow = 0.0035f) {   // (frames at 48 kHz: the same pace in any block)
        const float down = slow * float(frames) * (1.0f / 64.0f);
        in += (before - in) * (before > in ? 0.5f : down), out += (after - out) * (after > out ? 0.5f : down);
        if (!(out > in) || out < 1e-12f) { if (!(out - out == 0.0f) || !(in - in == 0.0f)) in = out = 0.0f; return 1.0f; }
        return enaga::dsp::sqrt(in / out);
    }
};

}  // namespace easydaw
