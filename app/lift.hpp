#pragma once
// A note made firmer while it plays (a pad's second press merged into its hit): its level glides there in ~3 ms
// instead of jumping (a jump clicked, simon). For voices with no offset of their own (NAPPE, winds, samples): while
// it glides, the voice renders into a block of its own, ramped, then added. Otherwise straight through.
#include <cstdint>

namespace easydaw {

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
