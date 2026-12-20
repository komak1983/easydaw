// EasyDAW: the 8 BITS sounds' own converter. A real 8-bit voice: its sample, volume included, is held at a low rate
// (16 kHz, a third of the unit's) and cut to 256 levels, as a small chip's DAC would. Nothing smooths it afterwards:
// the waves are drawn plain (no band limiting), so the steps and the folded highs are the sound.
#pragma once
#include <stdint.h>

namespace easydaw {

struct ChipDac {
    static constexpr uint32_t kHold = 3;           // 48 kHz / 3 = 16 kHz
    float held = 0.0f, steps = 127.0f, inv = 1.0f / 127.0f;
    uint32_t tick = 0;
    // Fewer levels than 8 bits (DISTO OSC): down to a handful, the volume's fade in stairs.
    void set_steps(float s) { steps = s < 2.0f ? 2.0f : s > 127.0f ? 127.0f : s; inv = 1.0f / steps; }
    // 8 bits: -128..127 (round to the nearest level).
    float level(float x) const {
        x = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x;
        const float q = x * steps;
        return float(int(q + (q >= 0.0f ? 0.5f : -0.5f))) * inv;
    }
    // One sample in, the converter's out.
    float step(float x) {
        if (tick == 0) held = level(x);
        tick = tick + 1 < kHold ? tick + 1 : 0;
        return held;
    }
    // A block, in place.
    void run(float *x, uint32_t n) {
        float h = held;
        uint32_t t = tick;
        for (uint32_t i = 0; i < n; i++) {
            if (t == 0) h = level(x[i]);
            t = t + 1 < kHold ? t + 1 : 0;
            x[i] = h;
        }
        held = h, tick = t;
    }
};

// Plain waves for the chips (phase in turns, 0..1): a pulse of the given width, a triangle, in 16 steps (4 bits).
inline float chip_step16(float w) { return (float(int(w * 7.5f + 8.0f)) - 7.5f) * (1.0f / 7.5f); }   // (-1..1 in, 16 levels out)
inline float chip_pulse(float p, float width) { return p < width ? 1.0f : -1.0f; }
inline float chip_triangle(float p) { return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; }

}  // namespace easydaw
