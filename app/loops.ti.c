// Inner loops for TI's cl6x (loops.h). Rules for cl6x to pipeline a loop: no branch inside (a ? b : c), no call,
// no divide (enaga_reciprocal), restrict pointers, members copied into locals by the caller.
// `build_app.py --loops` (CI's build does it) says whether each loop was pipelined and at what interval.
#include "loops.h"
#include <enaga/dsp/math.h>

// 1 / x to about 1.5e-5 for a saturation: the chip's own guess and one Newton step (shorter than enaga_reciprocal,
// whose three steps were most of the filter's feedback path: ii 78 -> 42).
#ifdef __TI_COMPILER_VERSION__
#include <c6x.h>
static inline float rough_reciprocal(float x) {
    const float r = _rcpsp(x);
    return r * (2.0f - x * r);
}
#else
static inline float rough_reciprocal(float x) { return enaga_reciprocal(x); }
#endif

// The feedback written with the shortest path from one sample's state to the next: hp = in a - a s2 - (k + g) a s1,
// s1 + 2 g hp (= g hp + bp), s2 + 2 g bp (= g bp + lp); the products of gliding values are off that path.

void easydaw_filter_mono(float *restrict x, uint32_t n, float *restrict state, const float *restrict glide, float drive,
                         float sat) {
    float gi = glide[0], ai = glide[1], ki = glide[2], bi = glide[3], li = glide[4], pi = glide[5], hi = glide[6], oi = glide[7];
    const float dg = glide[8], da = glide[9], dk = glide[10], db = glide[11], dl = glide[12], dp = glide[13], dh = glide[14],
                don = glide[15];
    float s1 = state[0], s2 = state[1];
    for (uint32_t i = 0; i < n; i++) {
        gi += dg, ai += da, ki += dk, bi += db, li += dl, pi += dp, hi += dh, oi += don;
        const float dry = x[i];
        const float in = enaga_soft_clip(dry * drive) * ai, c1 = (ki + gi) * ai, g2 = gi + gi;
        const float hp = (in - ai * s2) - c1 * s1;
        const float bp = gi * hp + s1;
        s1 = g2 * hp + s1;
        s1 = s1 * rough_reciprocal(1.0f + sat * enaga_abs(s1));   // the band state saturating only when it rings loud
        const float lp = gi * bp + s2;
        s2 = g2 * bp + s2;
        x[i] = dry + oi * ((li * lp + pi * bp + hi * hp) * bi - dry);
    }
    state[0] = s1, state[1] = s2;
}

void easydaw_filter_stereo(float *restrict x, float *restrict y, uint32_t n, float *restrict state,
                           const float *restrict glide, float drive, float sat) {
    float gi = glide[0], ai = glide[1], ki = glide[2], bi = glide[3], li = glide[4], pi = glide[5], hi = glide[6], oi = glide[7];
    const float dg = glide[8], da = glide[9], dk = glide[10], db = glide[11], dl = glide[12], dp = glide[13], dh = glide[14],
                don = glide[15];
    float s1 = state[0], s2 = state[1], r1 = state[2], r2 = state[3];
    for (uint32_t i = 0; i < n; i++) {
        gi += dg, ai += da, ki += dk, bi += db, li += dl, pi += dp, hi += dh, oi += don;
        const float dry = x[i], dry_r = y[i];
        const float c1 = (ki + gi) * ai, g2 = gi + gi;
        const float in = enaga_soft_clip(dry * drive) * ai, in_r = enaga_soft_clip(dry_r * drive) * ai;
        const float hp = (in - ai * s2) - c1 * s1, hp_r = (in_r - ai * r2) - c1 * r1;
        const float bp = gi * hp + s1, bp_r = gi * hp_r + r1;
        s1 = g2 * hp + s1, r1 = g2 * hp_r + r1;
        s1 = s1 * rough_reciprocal(1.0f + sat * enaga_abs(s1));
        r1 = r1 * rough_reciprocal(1.0f + sat * enaga_abs(r1));
        const float lp = gi * bp + s2, lp_r = gi * bp_r + r2;
        s2 = g2 * bp + s2, r2 = g2 * bp_r + r2;
        x[i] = dry + oi * ((li * lp + pi * bp + hi * hp) * bi - dry);
        y[i] = dry_r + oi * ((li * lp_r + pi * bp_r + hi * hp_r) * bi - dry_r);
    }
    state[0] = s1, state[1] = s2, state[2] = r1, state[3] = r2;
}

void easydaw_filter2_mono(float *restrict x, uint32_t n, float *restrict state, float g, float a2, float k2,
                          const float *restrict glide) {
    float st = glide[0], l2 = glide[1], b2 = glide[2], h2 = glide[3];
    const float dst = glide[4], dl2 = glide[5], db2 = glide[6], dh2 = glide[7], c = (k2 + g) * a2, g2 = g + g;
    float s3 = state[0], s4 = state[1];
    for (uint32_t i = 0; i < n; i++) {
        st += dst, l2 += dl2, b2 += db2, h2 += dh2;
        const float in = x[i];
        const float hp = (in * a2 - a2 * s4) - c * s3;
        const float bp = g * hp + s3, lp = g * bp + s4;
        s3 = g2 * hp + s3;
        s4 = g2 * bp + s4;
        x[i] = in + st * (l2 * lp + b2 * bp + h2 * hp - in);
    }
    state[0] = s3, state[1] = s4;
}

void easydaw_filter2_stereo(float *restrict x, float *restrict y, uint32_t n, float *restrict state, float g, float a2,
                            float k2, const float *restrict glide) {
    float st = glide[0], l2 = glide[1], b2 = glide[2], h2 = glide[3];
    const float dst = glide[4], dl2 = glide[5], db2 = glide[6], dh2 = glide[7], c = (k2 + g) * a2, g2 = g + g;
    float s3 = state[0], s4 = state[1], r3 = state[2], r4 = state[3];
    for (uint32_t i = 0; i < n; i++) {
        st += dst, l2 += dl2, b2 += db2, h2 += dh2;
        const float in = x[i], in_r = y[i];
        const float hp = (in * a2 - a2 * s4) - c * s3, hp_r = (in_r * a2 - a2 * r4) - c * r3;
        const float bp = g * hp + s3, lp = g * bp + s4, bp_r = g * hp_r + r3, lp_r = g * bp_r + r4;
        s3 = g2 * hp + s3, r3 = g2 * hp_r + r3;
        s4 = g2 * bp + s4, r4 = g2 * bp_r + r4;
        x[i] = in + st * (l2 * lp + b2 * bp + h2 * hp - in);
        y[i] = in_r + st * (l2 * lp_r + b2 * bp_r + h2 * hp_r - in_r);
    }
    state[0] = s3, state[1] = s4, state[2] = r3, state[3] = r4;
}

int easydaw_clean(uint32_t *restrict w, uint32_t n) {
    uint32_t bad = 0;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t u = w[i], a = u & 0x7fffffffu;
        const uint32_t over = 0u - (uint32_t)(a > 0x41000000u);      // beyond +-8 (infinities, NaN too)
        const uint32_t lost = 0u - (uint32_t)(a >= 0x7f800000u);     // NaN, infinities: silence
        bad |= over;
        w[i] = ((u & ~over) | (((u & 0x80000000u) | 0x41000000u) & over)) & ~lost;
    }
    return bad != 0;
}

float easydaw_up2_pairs(const float *restrict in, float *restrict out, uint32_t pairs, float last) {
    for (uint32_t k = 0; k < pairs; k++) {
        const float x = in[k];
        out[2 * k] = 0.5f * (last + x), out[2 * k + 1] = x;
        last = x;
    }
    return last;
}

float easydaw_peak2(const float *restrict left, const float *restrict right, uint32_t n) {
    float peak = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        const float al = enaga_abs(left[i]), ar = enaga_abs(right[i]), p = al > ar ? al : ar;
        peak = p > peak ? p : peak;
    }
    return peak;
}

void easydaw_late2(float *restrict left, float *restrict right, uint32_t n, float *restrict ring_l, float *restrict ring_r,
                   uint32_t at, uint32_t mask) {
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t k = (at + i) & mask;
        const float dl = ring_l[k], dr = ring_r[k];
        ring_l[k] = left[i], ring_r[k] = right[i];
        left[i] = dl, right[i] = dr;
    }
}

// The loudest of the next mask + 1 frames held that long, and the gain it needs (worked out each frame: no branch),
// glided to: quickly down, slowly up. Never past the ceiling.
void easydaw_limit(float *restrict left, float *restrict right, uint32_t n, float *restrict ring_l, float *restrict ring_r,
                   uint32_t at, uint32_t mask, float *restrict state, uint32_t *restrict hold_left_io, float ceiling,
                   float attack, float release) {
    float hold = state[0], gain = state[1];
    uint32_t hold_left = *hold_left_io;
    const uint32_t look = mask + 1;
    for (uint32_t i = 0; i < n; i++) {
        const float l = left[i], r = right[i];
        const float al = enaga_abs(l), ar = enaga_abs(r), peak = al > ar ? al : ar;
        const int up = peak >= hold, down = !up && hold_left > 0;
        hold_left = up ? look : hold_left - (uint32_t)down;
        hold = up || (down && hold_left == 0) ? peak : hold;
        const float want = hold > ceiling ? ceiling * enaga_reciprocal(hold) : 1.0f;
        gain += (want - gain) * (want < gain ? attack : release);
        const uint32_t k = (at + i) & mask;
        const float dl = ring_l[k], dr = ring_r[k];
        ring_l[k] = l, ring_r[k] = r;
        const float ol = dl * gain, or_ = dr * gain;
        left[i] = ol > ceiling ? ceiling : ol < -ceiling ? -ceiling : ol;   // (a safety: never past it)
        right[i] = or_ > ceiling ? ceiling : or_ < -ceiling ? -ceiling : or_;
    }
    state[0] = hold, state[1] = gain, *hold_left_io = hold_left;
}

void easydaw_resonators8(float *restrict x, uint32_t n, const float *restrict a, const float *restrict b, float *restrict y1,
                         float *restrict y2) {
    float a1 = y1[0], a2 = y2[0], b1 = y1[1], b2 = y2[1], c1 = y1[2], c2 = y2[2], d1 = y1[3], d2 = y2[3];
    float e1 = y1[4], e2 = y2[4], f1 = y1[5], f2 = y2[5], g1 = y1[6], g2 = y2[6], h1 = y1[7], h2 = y2[7];
    const float aa = a[0], ab = b[0], ba = a[1], bb = b[1], ca = a[2], cb = b[2], da = a[3], db = b[3];
    const float ea = a[4], eb = b[4], fa = a[5], fb = b[5], ga = a[6], gb = b[6], ha = a[7], hb = b[7];
    for (uint32_t i = 0; i < n; i++) {
        x[i] += ((a2 + b2) + (c2 + d2)) + ((e2 + f2) + (g2 + h2));
        const float an = aa * a1 - ab * a2, bn = ba * b1 - bb * b2, cn = ca * c1 - cb * c2, dn = da * d1 - db * d2;
        const float en = ea * e1 - eb * e2, fn = fa * f1 - fb * f2, gn = ga * g1 - gb * g2, hn = ha * h1 - hb * h2;
        a2 = a1, a1 = an, b2 = b1, b1 = bn, c2 = c1, c1 = cn, d2 = d1, d1 = dn;
        e2 = e1, e1 = en, f2 = f1, f1 = fn, g2 = g1, g1 = gn, h2 = h1, h1 = hn;
    }
    y1[0] = a1, y2[0] = a2, y1[1] = b1, y2[1] = b2, y1[2] = c1, y2[2] = c2, y1[3] = d1, y2[3] = d2;
    y1[4] = e1, y2[4] = e2, y1[5] = f1, y2[5] = f2, y1[6] = g1, y2[6] = g2, y1[7] = h1, y2[7] = h2;
}

void easydaw_resonators4(float *restrict x, uint32_t n, const float *restrict a, const float *restrict b, float *restrict y1,
                         float *restrict y2) {
    float a1 = y1[0], a2 = y2[0], b1 = y1[1], b2 = y2[1], c1 = y1[2], c2 = y2[2], d1 = y1[3], d2 = y2[3];
    const float aa = a[0], ab = b[0], ba = a[1], bb = b[1], ca = a[2], cb = b[2], da = a[3], db = b[3];
    for (uint32_t i = 0; i < n; i++) {
        x[i] += (a2 + b2) + (c2 + d2);
        const float an = aa * a1 - ab * a2, bn = ba * b1 - bb * b2, cn = ca * c1 - cb * c2, dn = da * d1 - db * d2;
        a2 = a1, a1 = an, b2 = b1, b1 = bn, c2 = c1, c1 = cn, d2 = d1, d1 = dn;
    }
    y1[0] = a1, y2[0] = a2, y1[1] = b1, y2[1] = b2, y1[2] = c1, y2[2] = c2, y1[3] = d1, y2[3] = d2;
}

// sin(2 pi p) for p in [0, 1), no branch (fast.hpp's sin01_flat).
static inline float sin01(float p) {
    const float v = p - 0.5f;
    const float f = enaga_abs(v + 0.25f) - enaga_abs(v - 0.25f) - v;
    const float t2 = f * f, t4 = t2 * t2;
    return f * ((-6.28318531f + t2 * 41.3417022f) + t4 * ((-81.6052493f + t2 * 76.7058597f) + t4 * -42.0586939f));
}

void easydaw_drum_sine(float *restrict out, uint32_t n, float *restrict state, float base, float bend, float bend_keep,
                       float body_keep) {
    float pitch = state[0], phase = state[1], amp = state[3];
    for (uint32_t i = 0; i < n; i++) {
        const float hz = base + pitch * bend, inc = enaga_abs(hz);
        out[i] = sin01(phase) * amp;
        phase += inc;
        phase = phase >= 1.0f ? phase - 1.0f : phase;
        pitch *= bend_keep;
        amp *= body_keep;
    }
    state[0] = pitch, state[1] = phase, state[3] = amp;
}

void easydaw_drum_sine_two(float *restrict out, uint32_t n, float *restrict state, float base, float bend, float bend_keep,
                           float body_keep, float ratio2, float level2) {
    float pitch = state[0], phase = state[1], phase2 = state[2], amp = state[3];
    for (uint32_t i = 0; i < n; i++) {
        const float hz = base + pitch * bend, inc = enaga_abs(hz);
        out[i] = (sin01(phase) + level2 * sin01(phase2)) * amp;
        phase2 += inc * ratio2;
        phase2 = phase2 >= 1.0f ? phase2 - 1.0f : phase2;
        phase += inc;
        phase = phase >= 1.0f ? phase - 1.0f : phase;
        pitch *= bend_keep;
        amp *= body_keep;
    }
    state[0] = pitch, state[1] = phase, state[2] = phase2, state[3] = amp;
}

float easydaw_drum_click(float *restrict body, uint32_t n, float *restrict last, uint32_t *restrict seed, float click,
                         float keep) {
    float cl = *last;
    uint32_t cs = *seed;
    for (uint32_t i = 0; i < n; i++) {
        cs ^= cs << 13, cs ^= cs >> 17, cs ^= cs << 5;
        const float white = (float)(int32_t)cs * (1.0f / 2147483648.0f);
        body[i] += (white - cl) * click;               // differentiated noise, bright and short
        cl = white;
        click *= keep;
    }
    *last = cl, *seed = cs;
    return click;
}

void easydaw_modes3(float *restrict body, uint32_t n, const float *restrict a, const float *restrict b, float *restrict y1,
                    float *restrict y2) {
    float p1 = y1[0], p2 = y2[0], q1 = y1[1], q2 = y2[1], s1 = y1[2], s2 = y2[2];
    const float pa = a[0], pb = b[0], qa = a[1], qb = b[1], sa = a[2], sb = b[2];
    for (uint32_t i = 0; i < n; i++) {
        const float y = pa * p1 - pb * p2, z = qa * q1 - qb * q2, w = sa * s1 - sb * s2;
        p2 = p1, p1 = y, q2 = q1, q1 = z, s2 = s1, s1 = w;
        body[i] += (y + z) + w;
    }
    y1[0] = p1, y2[0] = p2, y1[1] = q1, y2[1] = q2, y1[2] = s1, y2[2] = s2;
}

void easydaw_decay2(float *restrict x, uint32_t n, float *restrict state, float keep, float tail_keep) {
    float amp = state[0], tail = state[1];
    for (uint32_t i = 0; i < n; i++) {
        x[i] *= amp + tail;
        amp *= keep;
        tail *= tail_keep;
    }
    state[0] = amp, state[1] = tail;
}

void easydaw_envelope(float *restrict x, uint32_t n, float *restrict state, float mul, float add, float step) {
    float amp = state[0], lv = state[1];
    for (uint32_t i = 0; i < n; i++) {
        amp = amp * mul + add;
        amp = amp < 1.0f ? amp : 1.0f;
        lv += step;
        x[i] *= amp * lv;
    }
    state[0] = amp, state[1] = lv;
}

float easydaw_compress(float *restrict x, uint32_t n, float env, float up, float fall, float squeeze, float makeup) {
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i], a = enaga_abs(v);
        env += (a > env ? up : fall) * (a - env);
        x[i] = v * makeup * enaga_reciprocal(1.0f + squeeze * env);
    }
    return env;
}

static inline float fold(float p) { return p >= 1.0f ? p - 1.0f : p; }

void easydaw_pad_sines(float *restrict x, uint32_t n, float pa, float pb, float da, float db) {
    for (uint32_t i = 0; i < n; i++) {
        const float p2 = fold(pb + pb), p3 = fold(fold(3.0f * pa));
        x[i] += (1.4f * sin01(pa) + 1.4f * sin01(pb)) + (0.84f * sin01(p2) + 0.35f * sin01(p3));
        pa = fold(pa + da), pb = fold(pb + db);
    }
}
