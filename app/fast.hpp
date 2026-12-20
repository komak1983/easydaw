// EasyDAW: sines for the per-sample loops, lighter on the unit than enaga::dsp::sin_turns (GCC's code there waits on
// each result in turn): no floor when the phase is known, and the polynomial in two halves so the multipliers
// overlap. The same curve (error under 4e-6), a few bits of rounding apart.
#pragma once

namespace easydaw {

// sin(2 pi t) for t in [-0.5, 0.5].
inline float sin_half(float t) {
    t = t > 0.25f ? 0.5f - t : t < -0.25f ? -0.5f - t : t;
    const float t2 = t * t, t4 = t2 * t2;
    return t * ((6.28318531f + t2 * -41.3417022f) + t4 * ((81.6052493f + t2 * -76.7058597f) + t4 * 42.0586939f));
}
// sin(2 pi p) for p in [0, 1): a phase.
inline float sin01(float p) { return sin_half(p >= 0.5f ? p - 1.0f : p); }
// sin(2 pi t) for any t above -1000 turns (a phase with its modulation).
inline float sin_near(float t) { return sin_half(t - float(int(t + 1000.5f) - 1000)); }

}  // namespace easydaw
