#pragma once
// A note made firmer while it plays (a pad's second press merged into its hit): its level glides there in ~3 ms
// instead of jumping (a jump clicked, simon). For voices with no offset of their own (NAPPE, winds, samples): while
// it glides, the voice renders into a block of its own, ramped, then added. Otherwise straight through.
#include <cstdint>
#include <enaga/dsp.hpp>
#include "loops.h"

namespace easydaw {

__attribute__((noinline)) inline void copy_sound(float *to, const float *from, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) to[i] = from[i];
}

// (Both out of line: a few calls while a knob moves, not a copy in each place that would fill the fast memory.)
// An effect coming in or going out while it sounds: over one block, x (with it) from or back to dry (without it;
// used up). At once, the difference between the two was a step in the sound, so a click.
__attribute__((noinline)) inline void cross_in(float *x, float *dry, uint32_t n, bool in) {
    const float step = 1.0f / float(n ? n : 1);
    easydaw_ramp(x, n, in ? 0.0f : 1.0f, in ? step : -step);
    easydaw_ramp(dry, n, in ? 1.0f : 0.0f, in ? -step : step);
    enaga_mix(x, dry, int(n), 1.0f);
}

struct Lift {
    static constexpr int kFrames = 144;   // 3 ms
    float from = 1.0f;                    // the gain the glide starts at (the old level over the new)
    int left = 0;                         // frames still gliding
    void start(float k) { from = 1.0f / k, left = kFrames; }
    template <class Body> void render(float *out, uint32_t frames, Body body) {
        if (left <= 0) { body(out, frames); return; }
        while (frames > 0) {
            float own[128] = {};
            const uint32_t n = frames > 128 ? 128 : frames;
            body(own, n);
            float g = 1.0f - (1.0f - from) * float(left) / float(kFrames);
            const float step = (1.0f - from) / float(kFrames);
            for (uint32_t i = 0; i < n; i++) { out[i] += own[i] * g; g = left > 0 ? g + step : 1.0f; left--; }
            out += n, frames -= n;
            if (left <= 0) { left = 0; if (frames) body(out, frames); return; }
        }
    }
};

}  // namespace easydaw
