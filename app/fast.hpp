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
// The same without a branch (the fold by absolute values), for loops that work several out side by side: on the unit
// a branch ends what the processor can overlap.
inline float sin_flat(float t) {
    const float v = t - float(int(t + 1000.5f) - 1000);
    const float f = __builtin_fabsf(v + 0.25f) - __builtin_fabsf(v - 0.25f) - v;
    const float t2 = f * f, t4 = t2 * t2;
    return f * ((6.28318531f + t2 * -41.3417022f) + t4 * ((81.6052493f + t2 * -76.7058597f) + t4 * 42.0586939f));
}
// sin(2 pi p) for a phase p in [0, 1), without a branch (as sin_flat: the sine half a turn on, the other way up).
inline float sin01_flat(float p) {
    const float v = p - 0.5f;
    const float f = __builtin_fabsf(v + 0.25f) - __builtin_fabsf(v - 0.25f) - v;
    const float t2 = f * f, t4 = t2 * t2;
    return f * ((-6.28318531f + t2 * 41.3417022f) + t4 * ((-81.6052493f + t2 * 76.7058597f) + t4 * -42.0586939f));
}

}  // namespace easydaw
