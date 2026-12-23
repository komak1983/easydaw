// SWING, two ways on one knob (simon, 23 Dec), -25 to 25, 0 straight:
//   right, tight    every other 16th late (at 25, three quarters of the way through its pair): hip-hop, house;
//   left, wide      the off beat late, the 3rd 16th of the beat, those around it stretched with it: blues, shuffle. Heard on
//                   a beat of 8ths too, where the tight one has nothing to move.
#pragma once

#include <stdint.h>

#include <enaga/clock.hpp>

namespace easydaw {

constexpr float kSwingMost = 25.0f;
// How late step j of a bar of 16 falls, in steps.
inline float swing_late(int j, float swing) {
    const float amount = swing < 0.0f ? -swing : swing;
    return j & 1 ? 0.02f * amount : (j & 2) && swing < 0.0f ? 0.04f * amount : 0.0f;
}
// Its force: the late ones softer (up to a fifth), as a drummer plays them.
inline float swing_soft(int j, float swing) {
    const float amount = swing < 0.0f ? -swing : swing;
    return (j & 1) || ((j & 2) && swing < 0.0f) ? 1.0f - (0.2f / kSwingMost) * amount : 1.0f;
}

// The clock's ticks into 16ths, swung (as Enaga's StepClock, which knows the tight one alone).
class SwingClock {
public:
    static constexpr uint32_t kStep = enaga::clock::sixteenth_ticks, kBeat = 4 * kStep;
    explicit SwingClock(float swing = 0.0f) { set(swing); }
    void set(float swing) { for (int k = 1; k < 4; k++) place(k, swing, 0); }
    // Step k of the beat (1 to 3) alone, a tick early or late (off).
    void place(int k, float swing, int off) {
        at_[k] = uint32_t(int((float(k) + swing_late(k, swing)) * float(kStep) + 0.5f) + off);
    }
    // Does a 16th start on this tick? Its count since the start.
    bool starts(uint32_t tick, uint32_t *count) const {
        const uint32_t in = tick % kBeat;
        for (uint32_t k = 0; k < 4; k++)
            if (in == at_[k]) { *count = tick / kBeat * 4 + k; return true; }
        return false;
    }
    // The one playing at a tick.
    uint32_t step_at(uint32_t tick) const {
        const uint32_t in = tick % kBeat;
        uint32_t k = 3;
        while (k > 0 && in < at_[k]) k--;
        return tick / kBeat * 4 + k;
    }
    uint32_t offset(int k) const { return at_[k]; }

private:
    uint32_t at_[4] = {};
};

}  // namespace easydaw
