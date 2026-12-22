// The inner loops of PITCH SHIFT and TIME STRETCH (reshape.cpp), for TI's cl6x as loops.ti.c: no branch, call or divide inside.
// A loop within a loop goes to a function of its own: cl6x reloads the processor's loop buffer from the outer one (SPMASKR), and
// an interrupt between the two whose own code has a loop would leave another loop there.
#include <stdint.h>

#include "reshape_loops.h"

#ifdef __TI_COMPILER_VERSION__
#pragma FUNC_CANNOT_INLINE(dot)
#pragma FUNC_CANNOT_INLINE(between)
#endif
static float dot(const float *restrict a, const float *restrict p, int m) {
    int i;
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
#ifdef __TI_COMPILER_VERSION__
#pragma MUST_ITERATE(4, , )
#endif
    for (i = 0; i < m; i += 4) {
        s0 += a[i] * p[i];
        s1 += a[i + 1] * p[i + 1];
        s2 += a[i + 2] * p[i + 2];
        s3 += a[i + 3] * p[i + 3];
    }
    return s0 + s1 + s2 + s3;
}
// The sound at a place between two of the table's.
static float between(const float *restrict p, const float *restrict h, float mix) {
    int k;
    float s = 0.0f, d = 0.0f;
#ifdef __TI_COMPILER_VERSION__
#pragma MUST_ITERATE(EASYDAW_TAPS, EASYDAW_TAPS, )
#endif
    for (k = 0; k < EASYDAW_TAPS; k++) {
        s += p[k] * h[k];
        d += p[k] * h[k + EASYDAW_TAPS];
    }
    return s + (d - s) * mix;
}

// How well b, b + 1, ... b + lags - 1 (each n points) go on from a: the products summed, and each one's own power.
void easydaw_match(const float *restrict a, const float *restrict b, uint32_t n, float *restrict sum, uint32_t lags) {
    uint32_t l;
    const int m = (int)(n / 4u) * 4;
    for (l = 0; l < lags; l++) sum[l] = dot(a, b + l, m);
}

// Every fourth of them, the four before averaged (the search's coarse look, 12 kHz).
void easydaw_quarter(const float *restrict in, float *restrict out, uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++) out[i] = 0.25f * (in[4 * i] + in[4 * i + 1] + in[4 * i + 2] + in[4 * i + 3]);
}

void easydaw_windowed(const float *restrict a, const float *restrict w, float *restrict out, uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++) out[i] = a[i] * w[i];
}

void easydaw_add_times(float *restrict out, const float *restrict a, const float *restrict w, float level, uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++) out[i] += a[i] * w[i] * level;
}

// A spectrum's powers, bins 0 to n - 1 (real, imaginary, ...).
void easydaw_powers(const float *restrict x, float *restrict out, uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++) out[i] = x[2 * i] * x[2 * i] + x[2 * i + 1] * x[2 * i + 1];
}

// Each bin turned by its own turn.
void easydaw_turned(const float *restrict x, const float *restrict turn, float *restrict out, uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++) {
        const float a = x[2 * i], b = x[2 * i + 1], c = turn[2 * i], s = turn[2 * i + 1];
        out[2 * i] = a * c - b * s;
        out[2 * i + 1] = a * s + b * c;
    }
}

// n points read from x at `at`, `step` apart, through a table of kTaps-point filters (kPhases of them and one more), between two.
void easydaw_resampled(const float *restrict x, const float *restrict table, float *restrict out, uint32_t n, float at, float step) {
    uint32_t i;
    for (i = 0; i < n; i++) {
        const float t = at + step * (float)i;
        const int whole = (int)t;
        const float f = (t - (float)whole) * (float)EASYDAW_PHASES;
        const int phase = (int)f;
        out[i] = between(x + whole, table + phase * EASYDAW_TAPS, f - (float)phase);
    }
}
