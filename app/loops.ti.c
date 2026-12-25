// Inner loops for TI's cl6x (loops.h). Rules for cl6x to pipeline a loop: no branch inside (a ? b : c), no call,
// no divide (enaga_reciprocal), restrict pointers, members copied into locals by the caller.
// `build_app.py --loops` (CI's build does it) says whether each loop was pipelined and at what interval.
#include "loops.h"
#include <enaga/dsp/math.h>
#include <enaga/abi.h>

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
        hold = up || hold_left == 0 ? peak : hold;   // (its time over: the sample now, whatever it is, never kept past it: the gain stayed down for good)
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

// COMPRESSE's left: under the level of the loud parts, the further down the softer. state = {env, top, gain}.
void easydaw_expand(float *restrict x, uint32_t n, float *restrict state, float up, float fall, float keep, float s) {
    float env = state[0], top = state[1], gain = state[2];
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i], a = enaga_abs(v), held = top * keep;
        env += (a > env ? up : fall) * (a - env);
        top = env > held ? env : held;
        const float full = 1.3f * env, e = full < top ? full : top;   // (what is nearly as loud: left alone)
        gain += up * 4.0f * (e * enaga_reciprocal(e + s * (top - e) + 1e-6f) - gain);   // (rounded: no corner where env turns)
        x[i] = v * gain;
    }
    state[0] = env, state[1] = top, state[2] = gain;
}

static inline float fold(float p) { return p >= 1.0f ? p - 1.0f : p; }

void easydaw_pad_sines(float *restrict x, uint32_t n, float pa, float pb, float da, float db) {
    for (uint32_t i = 0; i < n; i++) {
        const float p2 = fold(pb + pb), p3 = fold(fold(3.0f * pa));
        x[i] += (1.4f * sin01(pa) + 1.4f * sin01(pb)) + (0.84f * sin01(p2) + 0.35f * sin01(p3));
        pa = fold(pa + da), pb = fold(pb + db);
    }
}

void easydaw_bass8(float *restrict x, float *restrict off, uint32_t n, easydaw_bass8_state *restrict state,
                   const easydaw_bass8_set *restrict set) {
    float amp = state->amp, dt = state->dt, phase = state->phase, sync_phase = state->sync_phase;
    float sub_phase = state->sub_phase, offset = state->offset;
    int32_t stage = state->stage;
    uint32_t blip = state->blip;
    const float attack_step = set->attack_step, sustain = set->sustain, decay_keep = set->decay_keep;
    const float release_keep = set->release_keep, target = set->target, glide = set->glide, duty = set->duty;
    const float sync = set->sync, sub = set->sub, reson = set->reson, steps = set->steps, gain = set->gain;
    const float inv_steps = 1.0f / steps, inv_blip = set->blip_len ? 1.0f / (float)set->blip_len : 0.0f;
    const int32_t model = set->model;
    const float form = model == 6 ? 0.0f : set->form, sync_rate = 1.0f + 3.0f * sync;
    for (uint32_t i = 0; i < n; i++) {
        // Level: the stage's step, all three worked out, one kept (no branch).
        const float up = amp + attack_step, held = sustain + (amp - sustain) * decay_keep, down = amp * release_keep;
        const int topped = stage == 1 && up >= 1.0f, ended = stage == 3 && down < 1e-4f;
        const float up1 = up < 1.0f ? up : 1.0f, down0 = ended ? 0.0f : down;
        float next = stage == 1 ? up1 : amp;
        next = stage == 2 ? held : next;
        amp = stage == 3 ? down0 : next;
        stage = topped ? 2 : stage;
        stage = ended ? 0 : stage;
        offset = ended ? 0.0f : offset;
        dt += (target - dt) * glide;
        const float square = phase < duty ? 0.8f : -0.8f;
        const float tri = 0.9f * (phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase), saw = 0.8f * (2.0f * phase - 1.0f);
        float wave = model == 7 ? tri : saw;
        wave = model == 6 ? square : wave;                              // CARRE, ONDE, ESCALIER
        wave += (square - wave) * form;                                // FORME, LARGEUR ONDE
        wave += 0.6f * sync * (0.8f * (2.0f * sync_phase - 1.0f) - wave);   // SYNC
        wave += 0.5f * sub * (sub_phase < 0.5f ? 0.8f : -0.8f);              // SUB
        const float twice = phase + phase - (phase >= 0.5f ? 1.0f : 0.0f);
        wave += 0.5f * reson * (twice < 0.25f ? 0.8f : -0.8f);               // RESONANCE
        wave = wave < -1.0f ? -1.0f : wave > 1.0f ? 1.0f : wave;
        wave = (float)(int32_t)(wave * steps + steps + 0.5f) * inv_steps - 1.0f;   // 4 bits
        const float sweep = (float)blip * inv_blip;                   // CLAQUE: from 2 octaves up, sliding down
        const float step_dt = dt * (1.0f + 3.0f * sweep * sweep);
        blip -= blip > 0 ? 1u : 0u;
        phase += step_dt;
        const int turned = phase >= 1.0f;
        const float sp = sync_phase + step_dt * sync_rate;
        const float spw = sp - (float)(int32_t)sp;                     // (>= 0: the integer part off)
        sync_phase = turned ? 0.0f : spw;
        phase -= turned ? 1.0f : 0.0f;
        const float bp = sub_phase + 0.5f * step_dt;
        sub_phase = bp - (float)(int32_t)bp;
        x[i] = wave * amp * gain;
        off[i] = offset;
        offset *= 0.993f * 0.993f;
    }
    state->amp = amp, state->dt = dt, state->phase = phase, state->sync_phase = sync_phase;
    state->sub_phase = sub_phase, state->offset = offset, state->stage = stage, state->blip = blip;
}

float easydaw_rise(float *restrict o, uint32_t n, float a, float step) {
    for (uint32_t i = 0; i < n; i++) {
        a += step;
        a = a < 1.0f ? a : 1.0f;
        o[i] = a;
    }
    return a;
}

float easydaw_fall(float *restrict o, uint32_t n, float a, float mul) {
    for (uint32_t i = 0; i < n; i++) {
        a *= mul;
        o[i] = a;
    }
    return a;
}

void easydaw_dac(float *restrict x, uint32_t n, float *restrict held, uint32_t *restrict tick, float steps, float inv) {
    float h = *held;
    uint32_t t = *tick;
    for (uint32_t i = 0; i < n; i++) {
        float v = x[i];
        v = v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
        const float q = v * steps;
        const float level = (float)(int32_t)(q + (q >= 0.0f ? 0.5f : -0.5f)) * inv;
        h = t == 0 ? level : h;
        t = t + 1 < 3 ? t + 1 : 0;
        x[i] = h;
    }
    *held = h, *tick = t;
}

void easydaw_body(float *restrict x, uint32_t n, float *restrict state, float in, float a1, float a2, float dry, float box) {
    float y1 = state[0], y2 = state[1];
    for (uint32_t i = 0; i < n; i++) {
        const float y = in * x[i] + a1 * y1 - a2 * y2;
        y2 = y1, y1 = y;
        x[i] = dry * x[i] + box * y;
    }
    state[0] = y1, state[1] = y2;
}

void easydaw_hammer(float *restrict x, uint32_t n, float *restrict state, uint32_t *restrict seed_io, float keep) {
    float hl = state[0], h = state[1];
    uint32_t seed = *seed_io;
    for (uint32_t i = 0; i < n; i++) {
        seed = seed * 1664525u + 1013904223u;
        hl += 0.15f * ((float)(int32_t)seed * (1.0f / 2147483648.0f) - hl);
        x[i] += hl * h;
        h *= keep;
    }
    state[0] = hl, state[1] = h, *seed_io = seed;
}

float easydaw_energy(const float *restrict x, uint32_t n) {
    float e = 0.0f;
    for (uint32_t i = 0; i < n; i++) e += x[i] * x[i];
    return e;
}

void easydaw_string(float *restrict x, uint32_t n, float *restrict d, uint32_t mask, int32_t *restrict at_io, int32_t len,
                    float f, float c, float g, float bow_dt, float bow_step, float *restrict state) {
    float lp = state[0], bp = state[1], bw = state[2];
    int32_t at = *at_io;
    const int32_t m = (int32_t)mask;
    for (uint32_t i = 0; i < n; i++) {
        const float a0 = d[(at - len) & m], a1 = d[(at - len - 1) & m];
        lp += c * (a0 + f * (a1 - a0) - lp);
        bp += bow_dt;
        bp -= (float)(int32_t)bp;
        bw += bow_step;
        const float y = lp * g + 0.003f * bw * (2.0f * bp - 1.0f);
        d[at] = y;
        x[i] = y;
        at = (at + 1) & m;
    }
    state[0] = lp, state[1] = bp, state[2] = bw, *at_io = at;
}

// CYMBALUM: the two strings of a course (their rings d and e, the tail len frames ahead of the head), added: read, tuned by
// an all-pass (the fraction of a frame), a little darker and quieter, back in. set: its share dark, then for each its gain and
// its all-pass; state: for each the all-pass's last in and out, the last heard.
void easydaw_course(float *restrict x, uint32_t n, float *restrict d, float *restrict e, uint32_t mask, uint32_t at, uint32_t len_d,
                    uint32_t len_e, const float *restrict set, float *restrict state) {
    const float b = set[0], gd = set[1], ad = set[2], ge = set[3], ae = set[4];
    float x1 = state[0], y1 = state[1], d1 = state[2], x2 = state[3], y2 = state[4], d2 = state[5];
    for (uint32_t i = 0; i < n; i++) {
        const float in = d[at], jn = e[at];
        const float y = ad * (in - y1) + x1, z = ae * (jn - y2) + x2;
        x1 = in, y1 = y, x2 = jn, y2 = z;
        d[(at + len_d) & mask] = gd * (y + b * (d1 - y));
        e[(at + len_e) & mask] = ge * (z + b * (d2 - z));
        d1 = y, d2 = z;
        x[i] = y + z;
        at = (at + 1) & mask;
    }
    state[0] = x1, state[1] = y1, state[2] = d1, state[3] = x2, state[4] = y2, state[5] = d2;
}

static inline float step16(float w) { return ((float)(int32_t)(w * 7.5f + 8.0f) - 7.5f) * (1.0f / 7.5f); }
static inline float pulse(float p, float width) { return p < width ? 1.0f : -1.0f; }

// 8B PIANO / 8B CLOCHE, the voice and its converter in one: the converter holds a sample every 3 (16 kHz), so the wave
// is only worked out on those (the same sound for a third of the work). st: phase, second phase, the sample held;
// tick: where in its 3 (0: a new one due). The volume (amp x level) before the 8-bit levels, as easydaw_times did.
static inline float chip_at(float p, float p2, int32_t is_pulse, float width, float sq, float odd_g) {
    const float tri = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
    const float w = is_pulse ? 0.9f * pulse(p, width) : 0.9f * ((1.0f - sq) * tri + sq * pulse(p, 0.5f));
    return step16(w + odd_g * pulse(p2, 0.5f));
}
static inline float dac_level(float v, float steps, float inv) {
    v = v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
    const float q = v * steps;
    return (float)(int32_t)(q + (q >= 0.0f ? 0.5f : -0.5f)) * inv;
}
void easydaw_chip_held(float *restrict x, const float *restrict amp, uint32_t n, float *restrict st, uint32_t *restrict tick,
                       const float *restrict k) {
    const float dt = k[0], d2 = k[1], width = k[2], sq = k[3], odd_g = k[4], level = k[5], steps = k[6], inv = k[7];
    const int32_t is_pulse = k[8] != 0.0f;
    float p = st[0], p2 = st[1], h = st[2];
    uint32_t t = *tick, i = 0;
    for (; t != 0 && i < n; i++) {                   // the held one, to its end
        x[i] = h;
        p += dt, p -= p >= 1.0f ? 1.0f : 0.0f;
        p2 += d2, p2 -= p2 >= 1.0f ? 1.0f : 0.0f;
        t = t + 1 < 3 ? t + 1 : 0;
    }
    const float dt3 = 3.0f * dt, d23 = 3.0f * d2;
    for (; i + 3 <= n; i += 3) {                     // a new one every 3
        h = dac_level(chip_at(p, p2, is_pulse, width, sq, odd_g) * amp[i] * level, steps, inv);
        x[i] = h, x[i + 1] = h, x[i + 2] = h;
        p += dt3, p -= (float)(int32_t)p;
        p2 += d23, p2 -= (float)(int32_t)p2;
    }
    if (i < n) {                                     // the block ends inside one
        h = dac_level(chip_at(p, p2, is_pulse, width, sq, odd_g) * amp[i] * level, steps, inv);
        for (; i < n; i++, t++) {
            x[i] = h;
            p += dt, p -= p >= 1.0f ? 1.0f : 0.0f;
            p2 += d2, p2 -= p2 >= 1.0f ? 1.0f : 0.0f;
        }
    }
    st[0] = p, st[1] = p2, st[2] = h, *tick = t;
}

void easydaw_chip_pad(float *restrict x, uint32_t n, float *restrict state, float da, float db, float dc) {
    float qa = state[0], qb = state[1], qc = state[2];
    for (uint32_t i = 0; i < n; i++) {
        const float tri = qc < 0.5f ? 4.0f * qc - 1.0f : 3.0f - 4.0f * qc;
        x[i] = step16(0.4f * pulse(qa, 0.25f) + 0.3f * pulse(qb, 0.125f) + 0.3f * tri);
        qa += da, qa -= qa >= 1.0f ? 1.0f : 0.0f;
        qb += db, qb -= qb >= 1.0f ? 1.0f : 0.0f;
        qc += dc, qc -= qc >= 1.0f ? 1.0f : 0.0f;
    }
    state[0] = qa, state[1] = qb, state[2] = qc;
}

// sin(2 pi t) for any t, no branch (fast.hpp's sin_flat).
static inline float sin_any(float t) {
    const float v = t - (float)((int32_t)(t + 1000.5f) - 1000);
    const float f = enaga_abs(v + 0.25f) - enaga_abs(v - 0.25f) - v;
    const float t2 = f * f, t4 = t2 * t2;
    return f * ((6.28318531f + t2 * -41.3417022f) + t4 * ((81.6052493f + t2 * -76.7058597f) + t4 * 42.0586939f));
}

void easydaw_fm_keys(float *restrict x, float *restrict turn, uint32_t n, float *restrict state, float dt, float floor,
                     float ik, float tk) {
    float p = state[0], index = state[1], tine = state[2];
    for (uint32_t i = 0; i < n; i++) {
        turn[i] = p + index * turn[i];
        x[i] *= tine;
        p += dt;
        p -= p >= 1.0f ? 1.0f : 0.0f;
        index = floor + (index - floor) * ik;
        tine *= tk;
    }
    for (uint32_t i = 0; i < n; i++) x[i] += sin_any(turn[i]);
    state[0] = p, state[1] = index, state[2] = tine;
}

void easydaw_keys_out(float *restrict out, const float *restrict x, const float *restrict amp, uint32_t n,
                      float *restrict state, float c, float level) {
    float lp = state[0], offset = state[1], last = state[2];
    for (uint32_t i = 0; i < n; i++) {
        lp += c * (x[i] - lp);
        offset *= 0.985f;                              // the note before, gone in about 3 ms
        last = lp * amp[i] * level + offset;
        out[i] += last;
    }
    state[0] = lp, state[1] = offset, state[2] = last;
}

void easydaw_offset_add(float *restrict out, const float *restrict x, uint32_t n, float *restrict state) {
    float offset = state[0], last = state[1];
    for (uint32_t i = 0; i < n; i++) {
        offset *= 0.985f;
        last = x[i] + offset;
        out[i] += last;
    }
    state[0] = offset, state[1] = last;
}

void easydaw_breath(float *restrict x, uint32_t n, float *restrict lp_io, uint32_t *restrict seed_io, float air) {
    uint32_t seed = *seed_io;
    float lp = *lp_io;
    for (uint32_t i = 0; i < n; i++) {
        seed = seed * 1664525u + 1013904223u;
        const float w = air * (float)((int32_t)(seed >> 8) - (1 << 23));
        lp += 0.05f * (w - lp);
        x[i] += w - lp;
    }
    *seed_io = seed, *lp_io = lp;
}

void easydaw_times(float *restrict x, const float *restrict g, uint32_t n, float level) {
    for (uint32_t i = 0; i < n; i++) x[i] *= g[i] * level;
}

void easydaw_gain_out(float *restrict out, const float *restrict x, const float *restrict g, uint32_t n, float level, float fade,
                      float *restrict state) {
    float offset = state[0], last = state[1];
    for (uint32_t i = 0; i < n; i++) {
        last = x[i] * g[i] * level + offset;
        offset *= fade;
        out[i] += last;
    }
    state[0] = offset, state[1] = last;
}

int easydaw_bass_env(float *restrict amp_out, float *restrict x, uint32_t n, float *restrict state, int32_t *restrict stage_io,
                     uint32_t *restrict seed_io, const easydaw_bass_env_set *restrict set) {
    float amp = state[0], dt = state[1], env = state[2], scoop = state[3], blat = state[4];
    int32_t stage = *stage_io, ended = 0;
    uint32_t seed = *seed_io;
    const float step = set->attack_step, sustain = set->sustain, decay_keep = set->decay_keep, release_keep = set->release_keep;
    const float target = set->target, glide = set->glide, filter_keep = set->filter_keep;
    const int32_t tuba = set->tuba;
    const float scoop_keep = tuba ? set->scoop_keep : 1.0f, blat_keep = tuba ? set->blat_keep : 1.0f;
    const float tuba_step = tuba ? step * 0.5f : 0.0f, noise = tuba ? 0.35f * (1.0f / (float)(1 << 23)) : 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        const float up = amp + step, held = sustain + (amp - sustain) * decay_keep, down = amp * release_keep;
        const int topped = stage == 1 && up >= 1.0f, gone = stage == 3 && down < 1e-4f;
        float next = stage == 1 ? (topped ? 1.0f : up) : amp;
        next = stage == 2 ? held : next;
        next = stage == 3 ? (gone ? 0.0f : down) : next;
        stage = topped ? 2 : stage;
        stage = gone ? 0 : stage;
        const int rising = stage == 1;                 // (still rising after this sample's step)
        ended |= gone;
        dt += (target - dt) * glide;
        amp = next - (rising ? tuba_step : 0.0f);      // (the tuba: about 8 ms up)
        scoop *= scoop_keep;
        blat *= blat_keep;
        seed = seed * 1664525u + 1013904223u;
        x[i] = noise * blat * (float)((int32_t)(seed >> 8) - (1 << 23));
        env *= filter_keep;
        amp_out[i] = amp;
    }
    state[0] = amp, state[1] = dt, state[2] = env, state[3] = scoop, state[4] = blat;
    *stage_io = stage;
    if (tuba) *seed_io = seed;
    return ended;
}

void easydaw_upright(float *restrict z, uint32_t n, float *restrict string, uint32_t mask, uint32_t *restrict at_io, uint32_t whole, float f,
                     float loop, float damp, float level, float touch_rate, float *restrict prev_io, float *restrict touch_io) {
    float prev = *prev_io, touch = *touch_io;
    uint32_t at = *at_io;
    for (uint32_t i = 0; i < n; i++) {
        const float a = string[(at - whole - 1) & mask], b = string[(at - whole) & mask];
        const float y = a + (b - a) * f;
        prev += loop * (y - prev);
        string[at] = damp * prev;
        at = (at + 1) & mask;
        touch += (1.0f - touch) * touch_rate;
        z[i] = level * y * touch;
    }
    *prev_io = prev, *touch_io = touch;
    *at_io = at;
}

float easydaw_sine_add(float *restrict x, uint32_t n, float p, float step, float k) {
    for (uint32_t i = 0; i < n; i++) {
        x[i] += k * sin01(p);
        p += step;
        p -= p >= 1.0f ? 1.0f : 0.0f;
    }
    return p;
}

void easydaw_string_wave(float *restrict z, uint32_t n, float *restrict state, float dt, float sync, float width) {
    float phase = state[0], sync_phase = state[1];
    // (SYNC: its pitch goes with the knob, its level hardly: there from the first notches on)
    const float rate = dt * (1.0f + 3.0f * sync), edge = 0.5f - 0.4f * width, there = sync * 10.0f < 1.0f ? 0.5f * sync * 10.0f : 0.5f;
    for (uint32_t i = 0; i < n; i++) {
        phase += dt;
        const float sp = sync_phase + rate;
        sync_phase = phase >= 1.0f ? 0.0f : sp - (float)(int32_t)sp;
        phase -= phase >= 1.0f ? 1.0f : 0.0f;
        const float sw = there * (2.0f * sync_phase - 1.0f) + width * (phase < edge ? 0.5f : -0.5f);
        z[i] += sw * enaga_abs(z[i]);
    }
    state[0] = phase, state[1] = sync_phase;
}

static inline float within1(float v) { return v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v; }

#define TUBE_IN                                                                                                         \
    float *restrict const bore = t->bore, *restrict const side = t->side;                                               \
    uint32_t at = t->at, sat = t->side_at, seed = t->seed;                                                              \
    const uint32_t bi = t->bi, si = t->si, bm = 2047u, sm = 511u;                                                       \
    const float bf = t->bf, sf = t->sf, push = t->push, airy = t->airy;                                                 \
    float refl = t->refl, dci = t->dc_in, dco = t->dc_out;
// The same rings read through other names, said not to overlap the writes: true as long as what is read was written
// more samples back than cl6x overlaps iterations (the callers check bi and si: FAR_ENOUGH).
#define TUBE_READS const float *restrict const rbore = bore, *restrict const rside = side;
#define FAR_ENOUGH 12u
#define TUBE_OUT t->at = at, t->side_at = sat, t->seed = seed, t->refl = refl, t->dc_in = dci, t->dc_out = dco;

static void flute_far(const float *restrict amp, float *restrict x, uint32_t n, easydaw_tube *restrict t) {
    TUBE_IN
    TUBE_READS
    for (uint32_t i = 0; i < n; i++) {
        seed = seed * 1664525u + 1013904223u;
        const float env = within1(amp[i] * (1.0f / 0.85f));
        const float breath = env * push * (1.0f + airy * (float)((int32_t)(seed >> 8) - (1 << 23)));
        const float b0 = rbore[(at - bi - 1) & bm], b1 = rbore[(at - bi) & bm], back = b0 + (b1 - b0) * bf;
        refl = -0.3f * back + 0.7f * refl;             // the open end: inverted, the highs lost
        dco = refl - dci + 0.995f * dco;               // no DC round the loop
        dci = refl;
        side[sat] = breath - 0.5f * dco;               // into the jet...
        sat = (sat + 1) & sm;
        const float j0 = rside[(sat - si - 1) & sm], j1 = rside[(sat - si) & sm];
        const float jet = j0 + (j1 - j0) * sf;         // ...which reaches the edge later
        bore[at] = within1(jet * (jet * jet - 1.0f)) + 0.5f * dco;   // and is split there
        at = (at + 1) & bm;
        x[i] = 0.6f * back;
    }
    TUBE_OUT
}

static void flute_near(const float *restrict amp, float *restrict x, uint32_t n, easydaw_tube *restrict t) {
    TUBE_IN
    for (uint32_t i = 0; i < n; i++) {
        seed = seed * 1664525u + 1013904223u;
        const float env = within1(amp[i] * (1.0f / 0.85f));
        const float breath = env * push * (1.0f + airy * (float)((int32_t)(seed >> 8) - (1 << 23)));
        const float b0 = bore[(at - bi - 1) & bm], b1 = bore[(at - bi) & bm], back = b0 + (b1 - b0) * bf;
        refl = -0.3f * back + 0.7f * refl;             // the open end: inverted, the highs lost
        dco = refl - dci + 0.995f * dco;               // no DC round the loop
        dci = refl;
        side[sat] = breath - 0.5f * dco;               // into the jet...
        sat = (sat + 1) & sm;
        const float j0 = side[(sat - si - 1) & sm], j1 = side[(sat - si) & sm];
        const float jet = j0 + (j1 - j0) * sf;         // ...which reaches the edge later
        bore[at] = within1(jet * (jet * jet - 1.0f)) + 0.5f * dco;   // and is split there
        at = (at + 1) & bm;
        x[i] = 0.6f * back;
    }
    TUBE_OUT
}

void easydaw_flute(const float *restrict amp, float *restrict x, uint32_t n, easydaw_tube *restrict t) {
    if (t->bi >= FAR_ENOUGH && t->si >= FAR_ENOUGH) flute_far(amp, x, n, t);
    else flute_near(amp, x, n, t);
}

// The reed's turn: open for a part of it (a hill of 1 - q^2), it lets the breath into the tube, less when the tube pushes
// back; what comes back never grows by itself (load), so every note settles at once on the same swing. At 24 kHz.
#define kNoise (1.0f / (float)(1 << 23))   // (the noise kept at its 24 bits' size in the loop)
#define BEAT_LOOP(READ)                                                                                                 \
    for (uint32_t i = 0; i < n; i++) {                                                                                  \
        seed = seed * 1664525u + 1013904223u;                                                                           \
        wind += 0.5775f * ((float)((int32_t)(seed >> 8) - (1 << 23)) - wind);                                           \
        const float b0 = READ[(at - bi - 1) & mask], b1 = READ[(at - bi) & mask], back = b0 + (b1 - b0) * bf;         \
        refl += loss * (back - refl);                                                                                   \
        dco = refl - dci + 0.990025f * dco;                                                                             \
        dci = refl;                                                                                                     \
        const float q = (p - 0.5f) * inv, h0 = 1.0f - q * q + soft * dco, h1 = h0 > 0.0f ? h0 : 0.0f;                   \
        const float open = (h1 < 1.2f ? h1 : 1.2f) * (1.0f + skew * q), e = amp[i];                                     \
        const float w = keep * dco + open * (e * (push + air * wind) - load * dco);                                     \
        bore[at] = w;                                                                                                   \
        at = (at + 1) & mask ;                                                                                          \
        x[i] = w + edge * (w - last) + hiss * e * wind;                                                                 \
        last = w;                                                                                                       \
        inv += dinv;                                                                                                    \
        p += dt;                                                                                                        \
        p -= p >= 1.0f ? 1.0f : 0.0f;                                                                                   \
    }

#define BEAT_IN                                                                                                         \
    float *restrict const bore = t->bore;                                                                               \
    const uint32_t bi = t->bi, mask = t->mask;                                                                                          \
    const float bf = t->bf, dt = t->dt, dinv = t->dinv, soft = t->soft, push = t->push, air = t->air * kNoise, hiss = t->hiss * kNoise,   \
                keep = t->keep, load = 0.3f * keep, loss = t->loss, skew = t->skew, edge = t->edge;                     \
    uint32_t at = t->at, seed = t->seed;                                                                                \
    float p = t->p, inv = t->inv, refl = t->refl, dci = t->dci, dco = t->dco, wind = t->wind * (float)(1 << 23), last = t->last;

#define BEAT_OUT                                                                                                        \
    t->at = at, t->seed = seed, t->p = p, t->inv = inv, t->refl = refl, t->dci = dci, t->dco = dco, t->wind = wind * kNoise,     \
    t->last = last;

static void beat_far(const float *restrict amp, float *restrict x, uint32_t n, easydaw_beat *restrict t) {
    BEAT_IN
    const float *restrict const rbore = bore;
    BEAT_LOOP(rbore)
    BEAT_OUT
}

static void beat_near(const float *restrict amp, float *restrict x, uint32_t n, easydaw_beat *restrict t) {
    BEAT_IN
    BEAT_LOOP(bore)
    BEAT_OUT
}

void easydaw_reed_beat(const float *restrict amp, float *restrict x, uint32_t n, easydaw_beat *restrict t) {
    if (t->bi >= 8u) beat_far(amp, x, n, t);           // (cl6x overlaps 6 turns of this one: `tools/build.py --loops`)
    else beat_near(amp, x, n, t);
}

// (four samples a turn, each from the first one's level: the line or the curve never comes back down from 1, so holding what
// is written is the same as holding each before the next)
float easydaw_env_curve(float *restrict o, uint32_t n, float a, float mul, float add) {
    const float m2 = mul * mul, m3 = m2 * mul, m4 = m2 * m2;
    const float s2 = add * (1.0f + mul), s3 = add * (1.0f + mul + m2), s4 = add * (1.0f + mul + m2 + m3);
    const uint32_t fours = n >> 2;
    uint32_t i;
    for (i = 0; i < fours; i++) {
        const float a1 = a * mul + add, a2 = a * m2 + s2, a3 = a * m3 + s3;
        a = a * m4 + s4;
        o[4 * i] = a1 < 1.0f ? a1 : 1.0f;
        o[4 * i + 1] = a2 < 1.0f ? a2 : 1.0f;
        o[4 * i + 2] = a3 < 1.0f ? a3 : 1.0f;
        o[4 * i + 3] = a < 1.0f ? a : 1.0f;
    }
    for (i = fours << 2; i < n; i++) {
        a = a * mul + add;
        o[i] = a < 1.0f ? a : 1.0f;
    }
    return a < 1.0f ? a : 1.0f;
}

void easydaw_organ(float *restrict x, uint32_t n, float *restrict state, const float *restrict k) {
    float s = state[0], c = state[1], t = state[2], d = state[3], ga = state[4], gb = state[5];
    const float ra = k[0], qa = k[1], rb = k[2], qb = k[3], da = k[4], db = k[5];
    const float a0 = k[6], a1 = k[7], a2 = k[8], a3 = k[9], a4 = k[10];
    const float b0 = k[11], b1 = k[12], b2 = k[13], b3 = k[14], b4 = k[15], b5 = k[16], b7 = k[17];
    for (uint32_t i = 0; i < n; i++) {
        const float d2 = d * d;
        const float low = s * ga * (a0 + c * (a1 + c * (a2 + c * (a3 + c * a4))));
        const float high = t * gb * ((b0 + d2 * (b2 + d2 * b4)) + d * (b1 + d2 * (b3 + d2 * (b5 + d2 * b7))));
        x[i] = low + high;
        const float nc = c * ra - s * qa, nd = d * rb - t * qb;
        s = s * ra + c * qa, t = t * rb + d * qb;
        c = nc, d = nd;
        ga += da, gb += db;
    }
    state[4] = ga, state[5] = gb;
}

void easydaw_choir(float *restrict x, uint32_t n, float *restrict state, uint32_t *restrict seed_io, float f1, float f2) {
    float l1 = state[0], b1 = state[1], l2 = state[2], b2 = state[3], br = state[4];
    uint32_t seed = *seed_io;
    for (uint32_t i = 0; i < n; i++) {
        const float saw = x[i];
        l1 += f1 * b1;
        b1 += f1 * (saw - l1 - 0.25f * b1);
        l2 += f2 * b2;
        b2 += f2 * (saw - l2 - 0.3f * b2);
        seed = seed * 1664525u + 1013904223u;
        br += 0.2f * ((float)((int32_t)(seed >> 8) - (1 << 23)) * (1.0f / (float)(1 << 23)) - br);
        x[i] = 0.35f * (b1 + 0.6f * b2) + 0.15f * saw + 0.03f * br;
    }
    state[0] = l1, state[1] = b1, state[2] = l2, state[3] = b2, state[4] = br, *seed_io = seed;
}

/* (main context, once a recording: 40,000 differences each 20 ms of sound; one at a time by GCC a 16 s loop held the
 * main context past the second Enaga allows. Four sums side by side: each in the same order, the same result.) */
void easydaw_pitch_diffs(const float *restrict lo, uint32_t win, float *restrict d, uint32_t count) {
    for (uint32_t t = 0; t < count; t += 4) {
        const float *restrict at = lo + t + 1;
        float d0 = 0.0f, d1 = 0.0f, d2 = 0.0f, d3 = 0.0f;
        for (uint32_t j = 0; j < win; j++) {
            const float x = lo[j], e0 = x - at[j], e1 = x - at[j + 1], e2 = x - at[j + 2], e3 = x - at[j + 3];
            d0 += e0 * e0;
            d1 += e1 * e1;
            d2 += e2 * e2;
            d3 += e3 * e3;
        }
        d[t] = d0, d[t + 1] = d1, d[t + 2] = d2, d[t + 3] = d3;
    }
}

// (each hill from its two values before, not from the one just made: the wait from a sample to the next halved; c = 1 - f d - f f)
float easydaw_shaku(float *restrict x, uint32_t n, const float *restrict wave, float p, float dt, const float *restrict mix,
                  const float *restrict steps, uint32_t *restrict seed_io, float *restrict state) {
    float a = mix[0], b = mix[1], c = mix[2], d = mix[3], low = state[0], shake = state[1];
    const float da = steps[0], db = steps[1], dc = steps[2], dd = steps[3];
    uint32_t seed = *seed_io;
    for (uint32_t i = 0; i < n; i++) {
        seed = seed * 1664525u + 1013904223u;
        const float air = (float)((int32_t)(seed >> 8) - (1 << 23));
        low += 0.123f * (air - low);
        shake += 0.016f * (air - shake);
        const float at = p * 256.0f, part = at - (float)(int32_t)at;
        const float *restrict const w = wave + 4 * (int32_t)at;
        const float w0 = a * w[0] + b * w[1] + c * w[2], w1 = a * w[4] + b * w[5] + c * w[6];
        x[i] = (w0 + part * (w1 - w0)) * (1.0f + shake * (0.8f / (float)(1 << 23))) + d * w[3] * (air - low);
        a += da, b += db, c += dc, d += dd;
        p += dt;
        p -= (float)(int32_t)p;
    }
    state[0] = low, state[1] = shake;
    *seed_io = seed;
    return p;
}

void easydaw_ensemble(float *restrict x, uint32_t n, float *restrict ring, uint32_t mask, uint32_t *restrict at_io, const float *restrict late,
                      const float *restrict lates, float dry, float wet) {
    uint32_t at = *at_io;
    float d1 = late[0], d2 = late[1];
    const float s1 = lates[0], s2 = lates[1];
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t w1 = (uint32_t)(int32_t)d1, w2 = (uint32_t)(int32_t)d2;
        const float f1 = d1 - (float)(int32_t)w1, f2 = d2 - (float)(int32_t)w2;
        const float a1 = ring[(at - w1) & mask], b1 = ring[(at - w1 - 1) & mask], a2 = ring[(at - w2) & mask], b2 = ring[(at - w2 - 1) & mask];
        ring[at] = x[i];
        x[i] = dry * x[i] + wet * ((a1 + f1 * (b1 - a1)) + (a2 + f2 * (b2 - a2)));
        at = (at + 1) & mask;
        d1 += s1, d2 += s2;
    }
    *at_io = at;
}

void easydaw_mouth(float *restrict x, uint32_t n, float *restrict state, uint32_t *restrict seed_io, float air, float airs, const float *restrict k) {
    float l1 = state[0], b1 = state[1], l2 = state[2], b2 = state[3], l3 = state[4], b3 = state[5], l4 = state[6], b4 = state[7];
    const float f1 = k[0], f2 = k[1], f3 = k[2], f4 = k[3], c1 = k[4], c2 = k[5], c3 = k[6], c4 = k[7], a1 = k[8], a2 = k[9], a3 = k[10], a4 = k[11], chest = k[12];
    uint32_t seed = *seed_io;
    for (uint32_t i = 0; i < n; i++) {
        seed = seed * 1664525u + 1013904223u;
        const float src = x[i] + air * (float)((int32_t)(seed >> 8) - (1 << 23));
        air += airs;
        const float n1 = c1 * b1 + f1 * (src - l1), n2 = c2 * b2 + f2 * (src - l2), n3 = c3 * b3 + f3 * (src - l3), n4 = c4 * b4 + f4 * (src - l4);
        l1 += f1 * b1, l2 += f2 * b2, l3 += f3 * b3, l4 += f4 * b4;
        b1 = n1, b2 = n2, b3 = n3, b4 = n4;
        x[i] = (a1 * n1 + a2 * n2) + (a3 * n3 + a4 * n4) + chest * l1;
    }
    state[0] = l1, state[1] = b1, state[2] = l2, state[3] = b2, state[4] = l3, state[5] = b3, state[6] = l4, state[7] = b4;
    *seed_io = seed;
}

void easydaw_sing(float *restrict x, uint32_t n, float *restrict state, uint32_t *restrict seed_io, const float *restrict k) {
    float g = state[0], l1 = state[1], b1 = state[2], l2 = state[3], b2 = state[4], l3 = state[5], b3 = state[6];
    const float glot = k[0], air = k[1], f1 = k[2], f2 = k[3], f3 = k[4];
    const float c1 = 1.0f - f1 * (k[5] + f1), c2 = 1.0f - f2 * (k[6] + f2), c3 = 1.0f - f3 * (k[7] + f3);
    const float a1 = k[8], a2 = k[9], a3 = k[10];
    uint32_t seed = *seed_io;
    for (uint32_t i = 0; i < n; i++) {
        g += glot * (x[i] - g);
        seed = seed * 1664525u + 1013904223u;
        const float src = g + air * (float)((int32_t)(seed >> 8) - (1 << 23));
        const float n1 = c1 * b1 + f1 * (src - l1), n2 = c2 * b2 + f2 * (src - l2), n3 = c3 * b3 + f3 * (src - l3);
        l1 += f1 * b1, l2 += f2 * b2, l3 += f3 * b3;
        b1 = n1, b2 = n2, b3 = n3;
        x[i] = a1 * n1 + a2 * n2 + a3 * n3;
    }
    state[0] = g, state[1] = l1, state[2] = b1, state[3] = l2, state[4] = b2, state[5] = l3, state[6] = b3;
    *seed_io = seed;
}

void easydaw_cello_body(float *restrict x, uint32_t n, float *restrict state, uint32_t *restrict seed_io, float glot, float air,
                        const float *restrict k) {
    float g = state[0], l1 = state[1], b1 = state[2], l2 = state[3], b2 = state[4], l3 = state[5], b3 = state[6];
    float l4 = state[7], b4 = state[8], l5 = state[9], b5 = state[10], l6 = state[11], b6 = state[12];
    const float f1 = k[0], f2 = k[1], f3 = k[2], f4 = k[3], f5 = k[4], f6 = k[5];
    const float c1 = k[6], c2 = k[7], c3 = k[8], c4 = k[9], c5 = k[10], c6 = k[11];
    const float a1 = k[12], a2 = k[13], a3 = k[14], a4 = k[15], a5 = k[16], a6 = k[17];
    uint32_t seed = *seed_io;
    for (uint32_t i = 0; i < n; i++) {
        g += glot * (x[i] - g);
        seed = seed * 1664525u + 1013904223u;
        const float src = g + air * (float)((int32_t)(seed >> 8) - (1 << 23));
        const float n1 = c1 * b1 + f1 * (src - l1), n2 = c2 * b2 + f2 * (src - l2), n3 = c3 * b3 + f3 * (src - l3);
        const float n4 = c4 * b4 + f4 * (src - l4), n5 = c5 * b5 + f5 * (src - l5), n6 = c6 * b6 + f6 * (src - l6);
        l1 += f1 * b1, l2 += f2 * b2, l3 += f3 * b3, l4 += f4 * b4, l5 += f5 * b5, l6 += f6 * b6;
        b1 = n1, b2 = n2, b3 = n3, b4 = n4, b5 = n5, b6 = n6;
        x[i] = (a1 * n1 + a2 * n2) + (a3 * n3 + a4 * n4) + (a5 * n5 + a6 * n6);
    }
    state[0] = g, state[1] = l1, state[2] = b1, state[3] = l2, state[4] = b2, state[5] = l3, state[6] = b3;
    state[7] = l4, state[8] = b4, state[9] = l5, state[10] = b5, state[11] = l6, state[12] = b6;
    *seed_io = seed;
}

void easydaw_rub(float *restrict x, uint32_t n, float *restrict state, uint32_t *restrict seed_io, float c, float low, float g, float step) {
    float a = state[0], b = state[1], l = state[2];
    uint32_t seed = *seed_io;
    for (uint32_t i = 0; i < n; i++) {
        seed = seed * 1664525u + 1013904223u;
        a += c * ((1.0f / 8388608.0f) * (float)((int32_t)(seed >> 8) - (1 << 23)) - a);
        b += c * (a - b);
        l += low * (b - l);
        x[i] += g * (b - l);
        g += step;
    }
    state[0] = a, state[1] = b, state[2] = l, *seed_io = seed;
}

void easydaw_wind_breath(float *restrict x, const float *restrict amp, uint32_t n, float *restrict lp_io,
                         uint32_t *restrict seed_io, float air, float low) {
    uint32_t seed = *seed_io;
    float lp = *lp_io;
    for (uint32_t i = 0; i < n; i++) {
        seed = seed * 1664525u + 1013904223u;
        const float wn = air * (float)((int32_t)(seed >> 8) - (1 << 23));
        lp += low * (wn - lp);
        x[i] += (wn - lp) * (amp[i] < 1.0f ? amp[i] : 1.0f);
    }
    *seed_io = seed, *lp_io = lp;
}

// PARTIELS (Partials::run): the harmonics 2 to 5 of low, a sine brought to 1, added to x (Chebyshev's polynomials).
void easydaw_partials(float *restrict x, const float *restrict low, uint32_t n, float *restrict dc_io, const float *restrict w,
                      const float *restrict dw, float to_one, float level, float dlevel) {
    const float w1 = w[0], w2 = w[1], w3 = w[2], w4 = w[3], d1 = dw[0], d2 = dw[1], d3 = dw[2], d4 = dw[3];
    float dc = *dc_io;
    for (uint32_t i = 0; i < n; i++) {
        const float t = (float)(int32_t)i, r = low[i] * to_one, u = r > 1.0f ? 1.0f : r, s = u < -1.0f ? -1.0f : u;
        const float s2 = 2.0f * s, h2 = s2 * s - 1.0f, h3 = s2 * h2 - s, h4 = s2 * h3 - h2, h5 = s2 * h4 - h3;
        const float y = (level + dlevel * t) * ((w1 + d1 * t) * h2 + (w2 + d2 * t) * h3 + (w3 + d3 * t) * h4 + (w4 + d4 * t) * h5);
        dc += 0.004f * (y - dc);
        x[i] += y - dc;
    }
    *dc_io = dc;
}

void easydaw_wind_out(float *restrict out, const float *restrict x, const float *restrict low, const float *restrict amp,
                      uint32_t n, float swell, float top, float lv, float dl) {
    for (uint32_t i = 0; i < n; i++) {
        const float a = swell * amp[i], gain = a < top ? a : top;
        lv += dl;
        out[i] += (x[i] - low[i]) * (gain * lv);
    }
}

void easydaw_tilt(float *restrict x, uint32_t n, float *restrict state, float cd, float dcd, float wet, float dwet, float br,
                  float dbr, float kb) {
    float ld = state[0], lb = state[1];
    for (uint32_t i = 0; i < n; i++) {
        cd += dcd, wet += dwet, br += dbr;
        const float v = x[i];
        ld += cd * (v - ld);
        lb += kb * (v - lb);
        x[i] = v + wet * (ld - v) + br * (v - lb);
    }
    state[0] = ld, state[1] = lb;
}

void easydaw_vowel(float *restrict x, uint32_t n, float *restrict state, float v, float dv, float f1, float df1, float f2,
                   float df2, float q) {
    float l1 = state[0], b1 = state[1], l2 = state[2], b2 = state[3];
    for (uint32_t i = 0; i < n; i++) {
        v += dv, f1 += df1, f2 += df2;
        const float s = x[i];
        l1 += f1 * b1;
        b1 += f1 * (s - l1 - q * b1);
        l2 += f2 * b2;
        b2 += f2 * (s - l2 - q * b2);
        const float formants = 2.2f * q * b1 + 1.5f * q * b2;
        x[i] = s + v * (formants - 0.6f * s);
    }
    state[0] = l1, state[1] = b1, state[2] = l2, state[3] = b2;
}

void easydaw_peak(float *restrict x, uint32_t n, float *restrict state, float add, float dadd, float f1) {
    const float q = 0.25f;
    float low = state[0], band = state[1];
    for (uint32_t i = 0; i < n; i++) {
        add += dadd;
        const float v = x[i];
        low += f1 * band;
        const float high = v - low - q * band;
        band += f1 * high;
        x[i] = v + add * band;
    }
    state[0] = low, state[1] = band;
}

// OCTAVE +: what is under about 4 kHz (two one-poles: nothing to fold back) kept in a ring, and read twice as fast, from one place
// fading to the next, each a frame closer at every frame; added. Its energy given back.
// The grain (simon: the octave brings harmonics too): the octave alone bent, from its own level, its square kept signed; what
// that adds is its third harmonic and up, the note under it untouched. state = {low 1, low 2}; set = {how much, its step, the
// fade, its step, one over the octave's level, the grain (times that level)}.
float easydaw_octave_put(const float *restrict x, uint32_t n, float *restrict ring, uint32_t mask, uint32_t at, float *restrict state, float k) {
    float a = state[0], b = state[1], e = 0.0f;
    const float s = 1.0f - k;
    for (uint32_t i = 0; i < n; i++) {
        a = s * a + k * x[i];
        b = s * b + k * a;
        ring[(at + i) & mask] = b;
        e += b * b;
    }
    state[0] = a, state[1] = b;
    return e;
}
void easydaw_octave_add(float *restrict x, uint32_t n, const float *restrict ring, uint32_t mask, uint32_t from, uint32_t to,
                        const float *restrict set) {
    float add = set[0], fade = set[2];
    const float dadd = set[1], dfade = set[3], inv = set[4], grain = set[5];
    for (uint32_t i = 0; i < n; i++) {
        const float a = ring[(from + 2 * i) & mask], b = ring[(to + 2 * i) & mask];
        const float o = a + fade * (b - a);
        float w = o * inv;
        w = w < 1.7f ? w : 1.7f;
        w = w > -1.7f ? w : -1.7f;
        x[i] += add * (o + grain * w * (enaga_abs(w) - 1.2f));
        add += dadd, fade += dfade;
    }
}

void easydaw_hard(float *restrict x, uint32_t n, float h, float dh, float g, float dg, float back, float dback) {
    for (uint32_t i = 0; i < n; i++) {
        h += dh, g += dg, back += dback;
        const float v = x[i], y = enaga_soft_clip(v * g) * back;
        x[i] = v + h * (y - v);
    }
}

void easydaw_fm_delay(float *restrict x, uint32_t n, float *ring, uint32_t mask, uint32_t *restrict at_io, float *restrict state,
                      float ddepth, float dmixed, float step) {
    float depth = state[0], mixed = state[1], ph = state[2];
    uint32_t at = *at_io;
    const float size = (float)(mask + 1);
    for (uint32_t i = 0; i < n; i++) {
        depth += ddepth, mixed += dmixed;
        const float v = x[i];
        ring[at] = v;
        const float r = (float)at + size - (2.0f + depth * (1.0f + enaga_sin_turns(ph)));
        const uint32_t k = (uint32_t)(int32_t)r;
        const float f = r - (float)(int32_t)r, a = ring[k & mask], b = ring[(k + 1) & mask];
        x[i] = v + mixed * (a + (b - a) * f - v);
        ph += step;
        ph -= ph >= 1.0f ? 1.0f : 0.0f;
        at = (at + 1) & mask;
    }
    state[0] = depth, state[1] = mixed, state[2] = ph, *at_io = at;
}

void easydaw_tone_noise(float *restrict x, uint32_t n, float *restrict state, uint32_t *restrict seed_io, float damount, const float *restrict k) {
    const float ku = k[0], kd = k[1], kl = k[2];
    float amount = state[0], env = state[1], lp = state[2];
    uint32_t seed = *seed_io;
    for (uint32_t i = 0; i < n; i++) {
        amount += damount;
        const float v = x[i], a = enaga_abs(v);
        env += (a > env ? ku : kd) * (a - env);
        seed = seed * 1664525u + 1013904223u;
        lp += kl * ((float)(int32_t)seed * (1.0f / 2147483648.0f) - lp);
        x[i] = v + amount * env * lp;
    }
    state[0] = amount, state[1] = env, state[2] = lp, *seed_io = seed;
}

// (The reads are 270 samples back at least: the ring read through another name, said not to overlap the writes.)
void easydaw_vibrato(float *restrict x, uint32_t n, float *ring, uint32_t mask, uint32_t *restrict at_io, float *restrict state,
                     const float *restrict steps) {
    float *restrict const w = ring;
    const float *restrict const r = ring;
    float vib_mix = state[0], depth_v = state[1], cho = state[2], depth_c = state[3], pv = state[4], pc = state[5];
    const float dvm = steps[0], ddv = steps[1], dcho = steps[2], ddc = steps[3], step_v = steps[4], step_c = steps[5];
    const float base_v = steps[6], base_c = steps[7];
    const float size = (float)(mask + 1);
    uint32_t at = *at_io;
    for (uint32_t i = 0; i < n; i++) {
        vib_mix += dvm, depth_v += ddv, cho += dcho, depth_c += ddc;
        const float v = x[i];
        w[at] = v;
        const float dv = base_v + depth_v * enaga_sin_turns(pv), dc = base_c + depth_c * enaga_sin_turns(pc);
        pv += step_v, pc += step_c;
        pv -= pv >= 1.0f ? 1.0f : 0.0f, pc -= pc >= 1.0f ? 1.0f : 0.0f;
        const float rv = (float)at - dv + size, rc = (float)at - dc + size;
        const int32_t jv = (int32_t)rv, jc = (int32_t)rc;
        const uint32_t iv = (uint32_t)jv & mask, ic = (uint32_t)jc & mask;
        const float fv = rv - (float)jv, fc = rc - (float)jc;
        const float tv = r[iv] + (r[(iv + 1) & mask] - r[iv]) * fv;
        const float tc = r[ic] + (r[(ic + 1) & mask] - r[ic]) * fc;
        const float y = v + vib_mix * (tv - v);
        x[i] = y + 0.5f * cho * (tc - y);
        at = (at + 1) & mask;
    }
    state[0] = vib_mix, state[1] = depth_v, state[2] = cho, state[3] = depth_c, state[4] = pv, state[5] = pc;
    *at_io = at;
}

void easydaw_unison(float *restrict x, uint32_t n, float *ring, uint32_t mask, uint32_t *restrict at_io, float *restrict state,
                    const float *restrict steps) {
    float *restrict const w = ring;
    const float *restrict const r = ring;
    float mix = state[0], base = state[1], depth = state[2], p1 = state[3], p2 = state[4];
    const float dmix = steps[0], dbase = steps[1], ddepth = steps[2];
    const float size = (float)(mask + 1);
    uint32_t at = *at_io;
    for (uint32_t i = 0; i < n; i++) {
        mix += dmix, base += dbase, depth += ddepth;
        const float v = x[i];
        w[at] = v;
        const float d1 = base + depth * (1.0f + enaga_sin_turns(p1)), d2 = 1.7f * base + depth * (1.0f + enaga_sin_turns(p2));
        p1 += 1.55e-5f, p2 += 2.2e-5f;                 // (0.37 and 0.53 Hz at 24 kHz)
        p1 -= p1 >= 1.0f ? 1.0f : 0.0f, p2 -= p2 >= 1.0f ? 1.0f : 0.0f;
        const float r1 = (float)at - d1 + size, r2 = (float)at - d2 + size;
        const int32_t j1 = (int32_t)r1, j2 = (int32_t)r2;
        const uint32_t i1 = (uint32_t)j1 & mask, i2 = (uint32_t)j2 & mask;
        const float f1 = r1 - (float)j1, f2 = r2 - (float)j2;
        const float t1 = r[i1] + (r[(i1 + 1) & mask] - r[i1]) * f1;
        const float t2 = r[i2] + (r[(i2 + 1) & mask] - r[i2]) * f2;
        x[i] = (v + 0.5f * mix * (t1 + t2)) * (1.0f - 0.2f * mix);
        at = (at + 1) & mask;
    }
    state[0] = mix, state[1] = base, state[2] = depth, state[3] = p1, state[4] = p2;
    *at_io = at;
}

void easydaw_drum_wave(float *restrict out, uint32_t n, float *restrict state, int32_t wave, float base, float bend,
                       float bend_keep, float body_keep, float ratio2, float level2, float hard, float width) {
    float pitch = state[0], phase = state[1], phase2 = state[2], amp = state[3];
    for (uint32_t i = 0; i < n; i++) {
        const float inc = enaga_abs(base + pitch * bend);
        const float tri = 4.0f * (phase < 0.5f ? phase : 1.0f - phase) - 1.0f;
        const float square = ((phase < width ? 1.0f : 0.0f) - width) * 1.4f;   // (no DC, whatever the width)
        const float sine = sin01(phase), hardened = sine + ((phase < 0.5f ? 0.7f : -0.7f) - sine) * hard;
        float tone = wave == 1 ? tri : hardened;
        tone = wave == 2 ? square : tone;
        tone += level2 * sin01(phase2);
        phase2 += inc * ratio2;
        phase2 = phase2 >= 1.0f ? phase2 - 1.0f : phase2;
        phase += inc;
        phase = phase >= 1.0f ? phase - 1.0f : phase;
        pitch *= bend_keep;
        out[i] = tone * amp;
        amp *= body_keep;
    }
    state[0] = pitch, state[1] = phase, state[2] = phase2, state[3] = amp;
}

float easydaw_croak(float *restrict x, uint32_t n, float am, float inc, float depth) {
    for (uint32_t i = 0; i < n; i++) {
        x[i] *= 1.0f - depth * (0.5f + 0.5f * sin01(am));
        am += inc;
        am = am >= 1.0f ? am - 1.0f : am;
    }
    return am;
}

void easydaw_attack(float *restrict x, uint32_t n, float *restrict state, float level, float per_attack, float tail_keep) {
    float at = state[0], tail = state[1];
    for (uint32_t i = 0; i < n; i++) {
        x[i] *= level * at * per_attack + tail;
        at += 1.0f;
        tail *= tail_keep;
    }
    state[0] = at, state[1] = tail;
}

// ---- Voices (SPLIT, KEY, LOOPER) ----

// ROBOT: a comb read at least 16 frames back (more than the iterations in flight: the read goes through its own
// restrict alias), a ringing sine under it. state = {length, ring phase}; the length glides by dd a sample.
void easydaw_robot(float *restrict x, uint32_t n, float *ring, uint32_t mask, uint32_t *restrict at_io,
                   float *restrict state, float dd, float fb, float gain, float mix, float rs) {
    float *restrict const w = ring;
    const float *restrict const r = ring;
    const float size = (float)(mask + 1);
    uint32_t at = *at_io;
    float d = state[0], ph = state[1];
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i];
        const float rr = (float)at + size - d;
        const uint32_t k = (uint32_t)(int32_t)rr;
        const float f = rr - (float)k, a = r[k & mask], b = r[(k + 1) & mask];
        const float y = v + fb * (a + (b - a) * f);
        w[at] = y;
        at = (at + 1) & mask;
        d += dd;
        const float wet = (0.6f * v + gain * y) * (0.75f + 0.25f * sin01(ph));
        ph += rs;
        ph -= ph >= 1.0f ? 1.0f : 0.0f;
        x[i] = v + (wet - v) * mix;
    }
    state[0] = d, state[1] = ph;
    *at_io = at;
}

// A release: the fade falls by fall a sample (never below 0), times level. Returns the fade.
float easydaw_fade_out(float *restrict x, uint32_t n, float fade, float fall, float level) {
    for (uint32_t i = 0; i < n; i++) {
        fade -= fall;
        fade = fade > 0.0f ? fade : 0.0f;
        x[i] *= fade * level;
    }
    return fade;
}

// An attack: up by rise a sample, held at 1. Returns where it got (may pass 1).
float easydaw_fade_in(float *restrict x, uint32_t n, float f, float rise) {
    for (uint32_t i = 0; i < n; i++) {
        x[i] *= f < 1.0f ? f : 1.0f;
        f += rise;
    }
    return f;
}

// LOOPER near where it goes round: read with a dip at both ends. state = {position, fade}.
// SCRATCH: where the hand takes the place read (state: place, speed), drawn softly to `to`, its speed held within most...
void easydaw_hand_pull(float *restrict at, uint32_t n, float *restrict state, float to, float follow, float most) {
    const float pull = follow * follow, drag = 1.0f - 2.0f * follow;
    float pos = state[0], speed = state[1];
    for (uint32_t i = 0; i < n; i++) {
        speed = speed * drag + pull * (to - pos);
        speed = speed > most ? most : speed;
        speed = speed < -most ? -most : speed;
        pos += speed;
        at[i] = pos;
    }
    state[0] = pos, state[1] = speed;
}
// ... and the sound read there: round lo..hi once at most (`round`, its length: 0 for a sound that plays once), within 0..top,
// its level in a straight line from g by step, down to nothing over the 240 frames (10 ms) before either end.
void easydaw_hand_read(float *restrict out, const float *restrict d, const float *restrict at, uint32_t n, float lo, float hi,
                       float round, float top, float g, float step) {
    for (uint32_t i = 0; i < n; i++) {
        float p = at[i];
        p -= p >= hi ? round : 0.0f;
        p += p < lo ? round : 0.0f;
        const float e1 = p - lo, e2 = hi - p;
        float edge = (e1 < e2 ? e1 : e2) * (1.0f / 240.0f);
        edge = edge > 1.0f ? 1.0f : edge;
        edge = edge < 0.0f ? 0.0f : edge;
        p = p < 0.0f ? 0.0f : p;
        p = p > top ? top : p;
        const uint32_t k = (uint32_t)(int32_t)p;
        const float t = p - (float)k, a = d[k];
        out[i] = (a + (d[k + 1] - a) * t) * edge * (g + step * (float)(int32_t)i);
    }
}
void easydaw_loop_seam(float *restrict out, const float *restrict d, uint32_t n, float *restrict state, float lo,
                       float hi, float step, float inv_seam, float fall, float level) {
    const float span = hi - lo;
    float pos = state[0], fade = state[1];
    for (uint32_t i = 0; i < n; i++) {
        pos -= pos >= hi ? span : 0.0f;
        pos += pos < lo ? span : 0.0f;
        const uint32_t k = (uint32_t)(int32_t)pos;
        const float t = pos - (float)k, a = d[k], s = a + (d[k + 1] - a) * t;
        const float e1 = pos - lo, e2 = hi - pos, edge = e1 < e2 ? e1 : e2, dip = edge * inv_seam;
        pos += step;
        fade -= fall;
        fade = fade > 0.0f ? fade : 0.0f;
        out[i] = s * (dip < 1.0f ? dip : 1.0f) * fade * level;
    }
    state[0] = pos, state[1] = fade;
}

// A read near a sound's end, fading out over its last frames (past the end: silent).
float easydaw_end_read(float *restrict out, const float *restrict d, uint32_t n, float pos, float step, float end,
                       float inv_fade, float level) {
    for (uint32_t i = 0; i < n; i++) {
        const float at0 = pos < end - 1.0f ? pos : end - 1.0f, gone = end - pos;
        const float at = at0 > 0.0f ? at0 : 0.0f;   // (clamped first, as the C++ read: the same frame)
        const uint32_t k = (uint32_t)(int32_t)at;
        const float t = at - (float)k, a = d[k], left = (gone > 0.0f ? gone : 0.0f) * inv_fade;
        out[i] = (a + (d[k + 1] - a) * t) * (left < 1.0f ? left : 1.0f) * level;
        pos += step;
    }
    return pos;
}


// ---- Track effects (groove.cpp) ----

// GRAVE / AIGU: two one-poles, their gains gliding. state = {gain low, gain high, low, high}.
void easydaw_eq(float *restrict x, uint32_t n, float *restrict state, float sl, float sh, float lg, float hg) {
    float gl = state[0], gh = state[1], low = state[2], high = state[3];
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i];
        gl += sl, gh += sh;
        low += lg * (v - low);
        high += hg * (v - high);
        x[i] = v + gl * low + gh * (v - high);
    }
    state[0] = gl, state[1] = gh, state[2] = low, state[3] = high;
}

// ECRASE: the lows apart (a one-pole, al), clean; the rest darker (ap: less of what fewer samples fold back), then a new value on
// fewer steps every `hold` samples (4096 a sample, fractions too), held between; the lows and some of the clean sound added.
// state = {low, dark, held}; set = {al, ap, steps, 1 / steps, clean, crushed, its step a sample}; sums: the energy of the rest, as it
// came and as held.
void easydaw_crush(float *restrict x, uint32_t n, float *restrict state, int32_t *restrict count_io, int32_t hold,
                   const float *restrict set, float *restrict sums) {
    const float al = set[0], bl = 1.0f - al, ap = set[1], bp = 1.0f - ap, steps = set[2], inv = set[3], clean = set[4], more = set[6];
    float low = state[0], dark = state[1], held = state[2], wet = set[5], in = 0.0f, out = 0.0f;
    int32_t count = *count_io;
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i];
        low = al * v + bl * low;
        const float h = v - low;
        dark = ap * h + bp * dark;
        const int32_t next = count + 4096, fresh = next >= hold;
        count = fresh ? next - hold : next;
        const float q = (float)((int32_t)(dark * steps + 32768.5f) - 32768) * inv;   // (to the nearest step: a soft sound is never cut to nothing)
        held = fresh ? q : held;
        x[i] = low + clean * h + wet * held;
        wet += more;
        in += h * h, out += held * held;
    }
    state[0] = low, state[1] = dark, state[2] = held;
    sums[0] = in, sums[1] = out;
    *count_io = count;
}

// CRUNCH, a guitar's fuzz, in two loops. First the lows apart in `lows`, clean (a one-pole and what it leaves: added back, the
// sound again, in phase); returns the energy of the rest, which the drive is set by.
float easydaw_fuzz_split(float *restrict x, float *restrict lows, uint32_t n, float *restrict low_io, float al) {
    const float bl = 1.0f - al;
    float low = *low_io, e = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        low = al * x[i] + bl * low;
        const float v = x[i] - low;
        e += v * v;
        lows[i] = low, x[i] = v;
    }
    *low_io = low;
    return e;
}
// Then the rest: its top rounded, a gate that lets it die (under `floor`), pushed hard on a lopsided curve, its middle put back
// (the last one-pole), a dark speaker behind; then the lows and some of the clean sound, all gliding across the block.
// state = {the four one-poles}; set = {their coefficients (3), drive, lean, the curve at rest, floor, 1 / floor, level, its step,
// clean, its step}. Returns the energy of the fuzz before `level`.
float easydaw_fuzz(float *restrict x, const float *restrict lows, uint32_t n, float *restrict state, const float *restrict set) {
    const float ap = set[0], ao = set[1], ad = set[2], g = set[3], lean = set[4], rest = set[5], floor = set[6], per = set[7];
    const float bp = 1.0f - ap, bo = 1.0f - ao, bd = 1.0f - ad, dlevel = set[9], dclean = set[11];
    float pre = state[0], dc = state[1], lp = state[2], lp2 = state[3], level = set[8], clean = set[10], e = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i];
        pre = ap * v + bp * pre;
        const float a = enaga_abs(pre), k = a > floor ? 1.0f : a * per;
        const float u = pre * k * g + lean;
        const float w = u * rough_reciprocal(1.0f + enaga_abs(u)) - rest;
        dc = ad * w + bd * dc;
        lp = ao * (w - dc) + bo * lp;
        lp2 = ao * lp + bo * lp2;
        e += lp2 * lp2;
        level += dlevel, clean += dclean;
        x[i] = lows[i] + clean * v + level * lp2;
    }
    state[0] = pre, state[1] = dc, state[2] = lp, state[3] = lp2;
    return e;
}

// RADIO's band: (tops - lows) * k.
void easydaw_band(float *restrict x, const float *restrict tops, const float *restrict lows, uint32_t n, float k) {
    for (uint32_t i = 0; i < n; i++) x[i] = (tops[i] - lows[i]) * k;
}

// POMPE: lower under the kick (base 1, slope under 0), or open under it only (base down to 0, slope up to 1), both gliding.
void easydaw_duck(float *restrict x, const float *restrict duck, uint32_t n, float base, float slope, float dbase, float dslope) {
    for (uint32_t i = 0; i < n; i++) {
        const float k = (float)(int32_t)i;
        const float b = base + k * dbase, d = duck[i];
        x[i] *= b + d * ((slope + k * dslope) + (1.0f - b) * (1.0f - d));   // (opening: wide at once, 2 d - d d)
    }
}

// POMPE to the right: by as much as the kick (duck, slope), and past half way by a deep wave of its own (wave, deep).
void easydaw_duck_far(float *restrict x, const float *restrict duck, const float *restrict wave, uint32_t n, float slope, float deep,
                      float dslope, float ddeep) {
    for (uint32_t i = 0; i < n; i++) {
        const float k = (float)(int32_t)i;
        x[i] *= 1.0f - duck[i] * (slope + k * dslope) - wave[i] * (deep + k * ddeep);
    }
}

// A value that goes in a line (to, dto), its corners rounded (1 ms: no click); state = {it}.
void easydaw_glide_line(float *restrict out, uint32_t n, float *restrict state, float to, float dto) {
    float at = state[0];
    for (uint32_t i = 0; i < n; i++) {
        at += 0.02f * (to + (float)(int32_t)i * dto - at);
        out[i] = at;
    }
    state[0] = at;
}

// The kick followed (its lows): duck[] 0..1. state = {lp, env}.
void easydaw_kick_follow(float *restrict duck, const float *restrict lows, uint32_t n, float *restrict state, float back) {
    float lp = state[0], env = state[1];
    for (uint32_t i = 0; i < n; i++) {
        lp += 0.0156f * (lows[i] - lp);
        const float a = enaga_abs(lp);
        env += (a > env ? 0.0042f : back) * (a - env);
        const float d = env * (1.0f / 0.5f);   // (a kick at its usual level: all the way down; was 0.8, barely heard)
        duck[i] = d < 1.0f ? d : 1.0f;
    }
    state[0] = lp, state[1] = env;
}

// HACHE: up by up a sample at each length's start (held at 1, rising again only when off), kept full until hold
// (a share of the length), else down by down.
// state = {gain, phase}; rise kept by the caller.
void easydaw_chop(float *restrict x, uint32_t n, float *restrict state, int32_t *restrict rise_io, int32_t off, float up,
                  float down, float step, float hold) {
    float g = state[0], ph = state[1];
    int32_t rise = *rise_io;
    for (uint32_t i = 0; i < n; i++) {
        const float u = g + up;
        const int32_t full = u >= 1.0f;
        const float gu = full ? 1.0f : u;
        g = rise ? gu : g * (ph < hold ? 1.0f : down);   // (held full until hold of the length)
        rise = rise & (full ? off : 1);
        x[i] *= g;
        ph += step;
        const int32_t wrap = ph >= 1.0f;
        ph -= wrap ? 1.0f : 0.0f;
        rise |= wrap;
    }
    state[0] = g, state[1] = ph;
    *rise_io = rise;
}

// PUNCH: two followers of the kit's level; tr[] the gain (never above 1). state = {fast, hold, slow, gain}; p glides by dp.
// The quick one holds its peak 12 ms before letting go (a kick's slow wave never makes it ripple: no grain), the slow one
// follows the quick one; the gain then glides down (about 1 ms), so it never moves at the wave's own pace.
void easydaw_punch(float *restrict tr, const float *restrict l, const float *restrict r, uint32_t n, float *restrict state,
                   float p, float dp) {
    float fast = state[0], hold = state[1], slow = state[2], g = state[3];
    for (uint32_t i = 0; i < n; i++) {
        const float a = enaga_abs(l[i]) + enaga_abs(r[i]);
        const int32_t above = a > fast;
        const int32_t held = hold > 0.0f;
        fast = above ? a : held ? fast : fast * 0.9985f;
        hold = above ? 576.0f : hold - 1.0f;
        slow += (fast > slow ? 0.0004f : 0.00015f) * (fast - slow);
        tr[i] = (fast - slow) * enaga_reciprocal(fast + 1e-5f);
    }
    state[0] = fast, state[1] = hold, state[2] = slow;
    for (uint32_t i = 0; i < n; i++) {
        p += dp;
        const float v = tr[i], t = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
        const float up = p > 0.0f ? p : 0.0f, down = p < 0.0f ? -p : 0.0f;
        tr[i] = enaga_reciprocal(1.0f + 6.0f * (up * (1.0f - t) + down * t));
    }
    // PUNCH up: the gain back up at once (a hit kept whole), down in about 1 ms. Down (softer attacks): down at once
    // (a hit's first millisecond let through, then cut, sounded twice: simon), back up in about 5 ms.
    const float rise = p < 0.0f ? 0.004f : 0.25f, fall = p < 0.0f ? 1.0f : 0.03f;
    for (uint32_t i = 0; i < n; i++) {
        const float to = tr[i];
        g += (to > g ? rise : fall) * (to - g);
        tr[i] = g;
    }
    state[3] = g;
}

// FLANGER: fed back (feed under 0: upside down) through a 512-frame memory read t frames back. state = {feed, time}; t glides by dt, feed by df.
// Read far enough back (more than the iterations in flight) through its own restrict alias; else the plain loop.
#define FLANGE_FAR(TWO)                                                                                            \
    for (uint32_t k = 0; k < n; k++) {                                                                             \
        const float back = (float)at - t + 512.0f;                                                                 \
        const uint32_t whole = (uint32_t)(int32_t)back;                                                                    \
        const float frac = back - (float)whole;                                                                    \
        const uint32_t w0 = whole & 511u, w1 = (whole + 1u) & 511u;                                                \
        const float a = r1[w0], b = r1[w1];                                                                        \
        const float yy = x[k] + fb * (a + frac * (b - a));                                                         \
        at = (at + 1u) & 511u;                                                                                     \
        w1p[at] = yy;                                                                                              \
        const float out = 1.0f - 0.45f * enaga_abs(fb);                                                            \
        x[k] = yy * out;                                                                                           \
        if (TWO) {                                                                                                 \
            const float a2 = r2[w0], b2 = r2[w1];                                                                  \
            const float y2 = y[k] + fb * (a2 + frac * (b2 - a2));                                                  \
            w2p[at] = y2;                                                                                          \
            y[k] = y2 * out;                                                                                       \
        }                                                                                                          \
        fb += df, t += dt;                                                                                         \
    }
static void flange_far1(float *restrict x, uint32_t n, float *restrict w1p, const float *restrict r1, uint32_t *at_io,
                        float *fb_io, float *t_io, float df, float dt) {
    uint32_t at = *at_io;
    float fb = *fb_io, t = *t_io;
    float *y = 0, *w2p = 0;
    const float *r2 = 0;
    (void)y, (void)w2p, (void)r2;
    FLANGE_FAR(0)
    *at_io = at, *fb_io = fb, *t_io = t;
}
static void flange_far2(float *restrict x, float *restrict y, uint32_t n, float *restrict w1p, const float *restrict r1,
                        float *restrict w2p, const float *restrict r2, uint32_t *at_io, float *fb_io, float *t_io,
                        float df, float dt) {
    uint32_t at = *at_io;
    float fb = *fb_io, t = *t_io;
    FLANGE_FAR(1)
    *at_io = at, *fb_io = fb, *t_io = t;
}
static void flange_near(float *restrict x, float *restrict y, uint32_t n, float *b1, float *b2, uint32_t *at_io,
                        float *fb_io, float *t_io, float df, float dt) {
    uint32_t at = *at_io;
    float fb = *fb_io, t = *t_io;
    float *const w1p = b1, *const w2p = b2;
    const float *const r1 = b1, *const r2 = b2;
    if (y) {
        FLANGE_FAR(1)
    } else {
        FLANGE_FAR(0)
    }
    *at_io = at, *fb_io = fb, *t_io = t;
}
// A drum's ANNEAU: over its lows, itself and itself times a sine, each gliding to its new level.
void easydaw_ring_mod(float *restrict x, uint32_t n, float *restrict low_io, float *restrict phase_io, const float *restrict set) {
    const float ddry = set[1], dwet = set[3], inc = set[4], a = set[5], keep = 1.0f - set[5];
    float dry = set[0], wet = set[2], low = *low_io, phase = *phase_io;
#pragma MUST_ITERATE(1)
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i];
        low = low * keep + v * a;
        const float high = v - low;
        x[i] = low + high * (dry + wet * sin01(phase));
        phase += inc;
        phase = phase >= 1.0f ? phase - 1.0f : phase;
        dry += ddry, wet += dwet;
    }
    *low_io = low, *phase_io = phase;
}

void easydaw_flange(float *x, float *y, uint32_t n, float *buf, float *buf2, uint32_t *at, float *state, float df,
                    float dt) {
    float fb = state[0], t = state[1];
    const float t_end = t + dt * (float)n, least = t < t_end ? t : t_end;
    if (least >= (float)FAR_ENOUGH + 2.0f) {
        if (y) flange_far2(x, y, n, buf, buf, buf2, buf2, at, &fb, &t, df, dt);
        else flange_far1(x, n, buf, buf, at, &fb, &t, df, dt);
    } else {
        flange_near(x, y, n, buf, buf2, at, &fb, &t, df, dt);
    }
    state[0] = fb, state[1] = t;
}

// LOFI: the tape (at half rate) brought back to full rate (a frame, then half way to the next) and mixed in as it
// glides. *before: the last tape frame.
void easydaw_lofi_mix(float *restrict x, const float *restrict tape, uint32_t h, float *restrict before_io, float mix,
                      float step) {
    float before = *before_io;
    for (uint32_t i = 0; i < h; i++) {
        const float t = tape[i], w0 = 0.5f * (before + t);
        const float m0 = mix + step, m1 = mix + 2.0f * step;
        mix = m1;
        x[2 * i] += m0 * (w0 - x[2 * i]);
        x[2 * i + 1] += m1 * (t - x[2 * i + 1]);
        before = t;
    }
    *before_io = before;
}

// Pairs averaged: half rate.
void easydaw_halve(float *restrict half, const float *restrict x, uint32_t h) {
    for (uint32_t i = 0; i < h; i++) half[i] = 0.5f * (x[2 * i] + x[2 * i + 1]);
}

// WAH: a singing low-pass + its band (k: its damping; the low-pass keeps the body, the band its voice), mixed in. state =
// {w1, w2}. The cutoff (g) and the mix glide across the block: by steps, a filter that sings clicks. a = 1 / (1 + g (g + k))
// follows g by one Newton step a sample, so the two always go together (each glided straight, the filter could run away).
void easydaw_wah(float *restrict x, uint32_t n, float *restrict state, float g, float g_to, float mix, float mix_to) {
    const float k = 0.2f, peak = 2.5f * k, one = enaga_reciprocal((float)(n ? n : 1)), dg = (g_to - g) * one, dm = (mix_to - mix) * one;
    float w1 = state[0], w2 = state[1], a = enaga_reciprocal(1.0f + g * (g + k));
    for (uint32_t i = 0; i < n; i++) {
        g += dg, mix += dm;
        a = a * (2.0f - a * (1.0f + g * (g + k)));
        const float v = x[i], g2 = 2.0f * g;
        const float hp = (v * a - a * w2) - ((k + g) * a) * w1;
        const float bp = g * hp + w1, lp = g * bp + w2;
        w1 += g2 * hp;                         // (= g hp + bp, w2 = g bp + lp: the shortest path)
        w2 += g2 * bp;
        x[i] = v + mix * (0.6f * lp + peak * bp - v);
    }
    state[0] = w1, state[1] = w2;
}

// RESO past 100: rounded off at 0.7.
void easydaw_round_off(float *restrict x, uint32_t n, float over) {
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i];
        x[i] = v + over * (0.7f * enaga_soft_clip(v * (1.0f / 0.7f)) - v);
    }
}

// SUB: the note's level followed, then a sine an octave down under it. Returns the follower.
float easydaw_sub(float *restrict mono, const float *restrict one, uint32_t n, float e, float *restrict ph_io, float dt,
                  float gain, float step, float up, float down, float own) {
    float m0 = 0.0f, m1 = 0.0f;                        // the block's peak (two sides: no chain of one), then the level
    for (uint32_t i = 0; i + 1 < n; i += 2) {          // gliding to it across the block (was followed sample by sample:
        const float a = enaga_abs(one[i]), b = enaga_abs(one[i + 1]);   // a chain the unit can't overlap, a note at a time)
        m0 = a > m0 ? a : m0, m1 = b > m1 ? b : m1;
    }
    const float peak = m0 > m1 ? m0 : m1;
    const float to = e + (peak - e) * (peak > e ? up : down), de = (to - e) / (float)(n ? n : 1);
    float ph = *ph_io, level = e;
    for (uint32_t i = 0; i < n; i++) {
        ph += dt;
        ph -= (float)(int32_t)ph;
        gain += step;
        level += de;
        mono[i] += own * one[i] + gain * level * sin01(ph);
    }
    *ph_io = ph;
    return to;
}

// A gain gliding across the block.
void easydaw_ramp(float *restrict x, uint32_t n, float k, float step) {
    for (uint32_t i = 0; i < n; i++) {
        k += step;
        x[i] *= k;
    }
}

// A drum's FORME: x towards itself 5 times as loud cut flat at top (gliding), as far as form says, then the gain (gliding).
// set: top, its step, form, the gain, its step; sums: the energy before and after the cut, the gain not in it.
void easydaw_square_off(float *restrict x, uint32_t n, const float *restrict set, float *restrict sums) {
    float top = set[0], g = set[3], in = 0.0f, out = 0.0f;
    const float step = set[1], form = set[2], dg = set[4];
    for (uint32_t i = 0; i < n; i++) {
        const float dry = x[i];
        float wet = 5.0f * dry;
        top += step;
        g += dg;
        wet = wet > top ? top : wet;
        wet = wet < -top ? -top : wet;
        const float cut = dry + (wet - dry) * form;
        in += dry * dry;
        out += cut * cut;
        x[i] = g * cut;
    }
    sums[0] = in, sums[1] = out;
}

// A track of a bounced song (Groove::mix_stems): 16-bit pairs into both sides, the gain gliding.
void easydaw_stem(const short *restrict x, float *restrict l, float *restrict r, uint32_t n, float k, float step, float gl,
                  float gr) {
    for (uint32_t i = 0; i < n; i++) {
        k += step;
        l[i] += (float)x[2 * i] * k * gl;
        r[i] += (float)x[2 * i + 1] * k * gr;
    }
}
void easydaw_stem_mono(const short *restrict x, float *restrict l, float *restrict r, uint32_t n, float k, float step, float gl,
                       float gr) {
    for (uint32_t i = 0; i < n; i++) {
        k += step;
        l[i] += (float)x[i] * k * gl;
        r[i] += (float)x[i] * k * gr;
    }
}

// A cubic through four frames (Catmull-Rom), f from b to c.
static inline float between(float a, float b, float c, float d, float f) {
    const float half = 0.5f * (c - a), e = a - 2.5f * b + 2.0f * c - 0.5f * d, g = 1.5f * (b - c) + 0.5f * (d - a);
    return b + f * (half + f * (e + f * g));
}
void easydaw_stem_bent(const short *restrict x, float *restrict l, float *restrict r, uint32_t n, uint32_t at, uint32_t by, float k,
                       float step, float gl, float gr) {
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t p = at + i * by, j = 2 * (p >> 22);
        const float f = (float)(int)(p & 0x3FFFFFu) * (1.0f / 4194304.0f);
        k += step;
        l[i] += between((float)x[j], (float)x[j + 2], (float)x[j + 4], (float)x[j + 6], f) * k * gl;
        r[i] += between((float)x[j + 1], (float)x[j + 3], (float)x[j + 5], (float)x[j + 7], f) * k * gr;
    }
}
void easydaw_stem_bent_mono(const short *restrict x, float *restrict l, float *restrict r, uint32_t n, uint32_t at, uint32_t by, float k,
                            float step, float gl, float gr) {
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t p = at + i * by, j = p >> 22;
        const float f = (float)(int)(p & 0x3FFFFFu) * (1.0f / 4194304.0f);
        const float y = between((float)x[j], (float)x[j + 1], (float)x[j + 2], (float)x[j + 3], f);
        k += step;
        l[i] += y * k * gl;
        r[i] += y * k * gr;
    }
}

float easydaw_shorts(const float *restrict x, uint32_t by, short *restrict out, uint32_t over, uint32_t n, float k) {
    float loud = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        float y = x[i * by] * k, a;
        y = y > 32767.0f ? 32767.0f : y;
        y = y < -32767.0f ? -32767.0f : y;
        a = y < 0.0f ? -y : y;
        loud = a > loud ? a : loud;
        out[i * over] = (short)((int)(y + 32768.5f) - 32768);
    }
    return loud;
}

// TREMOLO: the two sides' gains. Returns the phase.
float easydaw_tremolo(float *restrict wl, float *restrict wr, uint32_t n, float p, float step, float fx, float l,
                      float r) {
    const float base = 1.0f - 0.5f * fx, half = 0.5f * fx;
    for (uint32_t i = 0; i < n; i++) {
        const float w = enaga_sin_turns(p) * half;
        wl[i] = l * (base + w);
        wr[i] = r * (base - w);
        p += step;
        p -= p >= 1.0f ? 1.0f : 0.0f;
    }
    return p;
}

// ---- Master (master.cpp) ----

// VOYELLE: two resonant formant filters, gliding. state = {l1, b1, l2, b2}; glide = {a1, a2, w, d1, d2, dw}.
void easydaw_talk(float *restrict x, uint32_t n, float *restrict state, const float *restrict glide) {
    const float damp = 0.18f;
    float l1 = state[0], b1 = state[1], l2 = state[2], b2 = state[3];
    float a1 = glide[0], a2 = glide[1], w = glide[2];
    const float d1 = glide[3], d2 = glide[4], dw = glide[5];
    for (uint32_t i = 0; i < n; i++) {
        a1 += d1, a2 += d2, w += dw;
        const float in = x[i];
        l1 += a1 * b1;
        const float h1 = in - l1 - damp * b1;
        b1 += a1 * h1;
        l2 += a2 * b2;
        const float h2 = in - l2 - damp * b2;
        b2 += a2 * h2;
        x[i] = in + w * ((b1 + 0.7f * b2) * (damp * 1.2f) - in);
    }
    state[0] = l1, state[1] = b1, state[2] = l2, state[3] = b2;
}

// RADIO (master): 400 Hz to 2.5 kHz. state = {low, high}; a glides by da.
void easydaw_radio(float *restrict x, uint32_t n, float *restrict state, float a, float da) {
    float lo = state[0], hi = state[1];
    for (uint32_t i = 0; i < n; i++) {
        a += da;
        const float gh = 0.28f - 0.12f * a, in = x[i];
        hi += gh * (in - hi);
        lo += 0.051f * (hi - lo);
        x[i] = in + a * ((hi - lo) * 1.6f - in);
    }
    state[0] = lo, state[1] = hi;
}

// VINYLE: a quiet hiss and rare crackles, the same on both sides. state = {low, pop}.
void easydaw_vinyl(float *restrict l, float *restrict r, uint32_t n, float *restrict state, uint32_t *restrict seed_io,
                   float a, float da, float every) {
    uint32_t seed = *seed_io;
    float lo0 = state[0], pop = state[1];
    for (uint32_t i = 0; i < n; i++) {
        a += da;
        seed = seed * 1664525u + 1013904223u;
        const float v = (float)(int32_t)seed * (1.0f / 2147483648.0f);
        lo0 += 0.25f * (v - lo0);
        const float chance = (float)(int32_t)(seed >> 8) * (1.0f / 16777216.0f);
        const float hit = 0.12f * a * (v < 0.0f ? -1.0f : 1.0f);
        pop = chance < every ? hit : pop * 0.6f;
        const float add = lo0 * 0.006f * a + pop, keep = 1.0f - 0.1f * a;
        l[i] = l[i] * keep + add;
        r[i] = r[i] * keep + add;
    }
    state[0] = lo0, state[1] = pop;
    *seed_io = seed;
}

// ROBOT (master): the mix times a sine (turned by a rotation). state = {re, im}.
void easydaw_ring(float *restrict l, float *restrict r, uint32_t n, float *restrict state, float c, float s, float dry,
                  float wet) {
    float re = state[0], im = state[1];
    for (uint32_t i = 0; i < n; i++) {
        const float r2 = re * c - im * s;
        im = re * s + im * c;
        re = r2;
        const float g = dry + wet * re;
        l[i] *= g;
        r[i] *= g;
    }
    state[0] = re, state[1] = im;
}

// A gain gliding across the block, both sides.
void easydaw_ramp2(float *restrict l, float *restrict r, uint32_t n, float k, float step) {
    for (uint32_t i = 0; i < n; i++) {
        k += step;
        l[i] *= k;
        r[i] *= k;
    }
}

// Driven into a soft clip and brought back, both gliding.
void easydaw_drive(float *restrict x, uint32_t n, float d, float dd, float b, float db) {
    for (uint32_t i = 0; i < n; i++) {
        d += dd, b += db;
        x[i] = enaga_soft_clip(x[i] * d) * b;
    }
}

// DISTO, an overdrive: the lows apart (a one-pole and what it leaves), the rest rounded, both sides the same, then its top a
// little (a one-pole), at a gain gliding across the block, and the lows back under it, clean. state = {low, high}; set = {drive,
// knee, clean, how open the highs are, the lows' one-pole, gain, its step}; sums: added to, the level of the rest in and out.
void easydaw_overdrive(float *restrict x, uint32_t n, float *restrict state, const float *restrict set, float *restrict sums) {
    const float drive = set[0], knee = set[1], clean = set[2], open = set[3], shut = 1.0f - set[3], al = set[4], bl = 1.0f - set[4], dg = set[6];
    float low = state[0], lp = state[1], g = set[5], in = 0.0f, out = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        low = al * x[i] + bl * low;
        const float v = x[i] - low, u = v * drive;
        const float w = u * rough_reciprocal(1.0f + knee * enaga_abs(u)) + clean * u;
        lp = open * w + shut * lp;
        in += enaga_abs(v);
        out += enaga_abs(lp);
        g += dg;
        x[i] = low + g * lp;
    }
    state[0] = low, state[1] = lp;
    sums[0] += in, sums[1] += out;
}

// DISTO OSC, a bass amp: the bass itself, clean, and beside it a tube that rounds its lower side sooner (even harmonics: the
// growl), without its lows (they stay the clean one's), through a speaker (two one-poles). state = {the tube's lows, speaker 1, 2,
// drive, gain, clean}, the last three gliding by set's steps; set = {the lows' one-pole, the speaker's, steps of drive, gain,
// clean}; sums: added to, the level in and the tube's.
void easydaw_bass_amp(float *restrict x, uint32_t n, float *restrict state, const float *restrict set, float *restrict sums) {
    const float al = set[0], bl = 1.0f - set[0], as = set[1], bs = 1.0f - set[1], dd = set[2], dg = set[3], dc = set[4];
    float low = state[0], s1 = state[1], s2 = state[2], drive = state[3], gain = state[4], clean = state[5], in = 0.0f, out = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i], u = v * drive, k = u > 0.0f ? 0.8f : 2.0f;
        const float w = u * rough_reciprocal(1.0f + k * enaga_abs(u));
        low = al * w + bl * low;
        s1 = as * (w - low) + bs * s1;
        s2 = as * s1 + bs * s2;
        in += enaga_abs(v);
        out += enaga_abs(s2);
        drive += dd, gain += dg, clean += dc;
        x[i] = clean * v + gain * s2;
    }
    state[0] = low, state[1] = s1, state[2] = s2;
    sums[0] += in, sums[1] += out;
}

// CLAQUE, a bass's attack: the bass folded over itself (a sine of it, `folds` turns deep, fewer as it dies away), without its
// lows (400 Hz), added by level while the bass makes it a little room. state = {its envelope, falling by keep a frame, the lows}.
void easydaw_bass_bite(float *restrict x, uint32_t n, float *restrict state, float folds, float level, float room, float keep) {
    float env = state[0], low = state[1];
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i], hard = sin_any(folds * v * (0.3f + 0.7f * env));
        low = 0.1f * hard + 0.9f * low;
        x[i] = v + env * (level * (hard - low) - room * v);
        env *= keep;
    }
    state[0] = env, state[1] = low;
}

// The master's SATURATION, a tube stage: the lows apart in `lows`, clean (a one-pole and what it leaves: added back they make
// the sound again, in phase); the rest driven, each side rounding on its own without a corner (the lower one sooner: even
// harmonics), some of it past the curve, then its highs a little rounder. state = {low, high}; set = {drive, the knee up, down,
// clean, how open the highs are, the lows' one-pole}; sums as above, of what is driven.
void easydaw_saturate_tube(float *restrict x, float *restrict lows, uint32_t n, float *restrict state, const float *restrict set,
                           float *restrict sums) {
    const float drive = set[0], up = set[1], down = set[2], clean = set[3], open = set[4], shut = 1.0f - set[4], al = set[5], bl = 1.0f - set[5];
    float low = state[0], lp = state[1], in = 0.0f, out = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        low = al * x[i] + bl * low;
        const float v = x[i] - low, u = v * drive, k = u > 0.0f ? up : down;
        const float w = u * rough_reciprocal(1.0f + k * enaga_abs(u)) + clean * u;
        lp = open * w + shut * lp;
        in += enaga_abs(v);
        out += enaga_abs(lp);
        lows[i] = low, x[i] = lp;
    }
    state[0] = low, state[1] = lp;
    sums[0] += in, sums[1] += out;
}

// TRITURE, the grinder. The mix kept, both sides in 16 bits (up to 4 times full scale), round and round.
void easydaw_ring_put(const float *restrict l, const float *restrict r, uint32_t n, int16_t *restrict ring, uint32_t at, uint32_t mask) {
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t p = (at + i) & mask;
        float a = l[i] * 8191.0f, b = r[i] * 8191.0f;
        a = a > 32767.0f ? 32767.0f : a, b = b > 32767.0f ? 32767.0f : b;
        a = a < -32767.0f ? -32767.0f : a, b = b < -32767.0f ? -32767.0f : b;
        ring[2 * p] = (int16_t)(int32_t)a, ring[2 * p + 1] = (int16_t)(int32_t)b;
    }
}
// How much the mix moves at its attacks (each frame less the one before, squared: the bass hardly counts).
float easydaw_edges(const float *restrict l, const float *restrict r, uint32_t n) {
    float s = 0.0f;
    for (uint32_t i = 1; i < n; i++) {
        const float a = l[i] - l[i - 1], b = r[i] - r[i - 1];
        s += a * a + b * b;
    }
    return s;
}
// A bit of it in the mix's place: `from` its first frame, way 1 or -1 (backwards), round every `len` frames with a little fade
// at each end (edge: 1 / its frames), as at the event's own ends. io = {place in the bit, its step, the step's, place in the
// event, what its highs leave out, left and right}; total: the event's frames; wet, dwet: all of it, gliding. keep: 1 in the mix's place, 0 added
// to it (its highs alone, `loud`).
void easydaw_ring_bit(float *restrict l, float *restrict r, uint32_t n, const int16_t *restrict ring, uint32_t mask, uint32_t from,
                      int32_t way, float *restrict io, float len, float total, float edge, float wet, float dwet, float keep, float loud,
                      float dloud) {
    float q = io[0], inc = io[1], p = io[3];
    const float dinc = io[2], thin = 1.0f - keep;
    float hl = io[4], hr = io[5];
    for (uint32_t i = 0; i < n; i++) {
        const int32_t k = (int32_t)q;
        const float f = q - (float)k;
        const uint32_t a = (from + (uint32_t)(way * k)) & mask, b = (a + (uint32_t)way) & mask;
        const float up = (q + 1.0f) * edge, down = (len - q) * edge, in = p * edge, out = (total - p) * edge;
        float w = up < down ? up : down, e = in < out ? in : out;
        w = w > 1.0f ? 1.0f : w, e = e > 1.0f ? 1.0f : e;
        w *= loud * (1.0f / 8191.0f), e = e < 0.0f ? 0.0f : e * wet;
        const float la = (float)ring[2 * a], lb = (float)ring[2 * b], ra = (float)ring[2 * a + 1], rb = (float)ring[2 * b + 1];
        const float x = l[i], y = r[i];
        const float vl = (la + f * (lb - la)) * w, vr = (ra + f * (rb - ra)) * w;
        hl += 0.17f * (vl - hl), hr += 0.17f * (vr - hr);   // (added: its highs alone, from about 1.4 kHz)
        l[i] = x + e * (vl - thin * hl - keep * x);
        r[i] = y + e * (vr - thin * hr - keep * y);
        loud += dloud, wet += dwet, q += inc, inc += dinc, p += 1.0f;
        q = q >= len ? q - len : q;
    }
    io[0] = q, io[1] = inc, io[3] = p, io[4] = hl, io[5] = hr;
}

// FILTRE (master): a state-variable filter, low-pass or high-pass by lp, its coefficients gliding.
// state = {c1, c2}; glide = {a1, a2, a3, lp, d1, d2, d3, dl}.
void easydaw_svf(float *restrict x, uint32_t n, float *restrict state, const float *restrict glide, float k) {
    float c1 = state[0], c2 = state[1];
    float a1 = glide[0], a2 = glide[1], a3 = glide[2], lp = glide[3];
    const float d1 = glide[4], d2 = glide[5], d3 = glide[6], dl = glide[7];
    for (uint32_t i = 0; i < n; i++) {
        a1 += d1, a2 += d2, a3 += d3, lp += dl;
        const float v0 = x[i], v3 = v0 - c2;
        const float v1 = a1 * c1 + a2 * v3;
        const float v2 = c2 + a2 * c1 + a3 * v3;
        c1 = 2.0f * v1 - c1;
        c2 = 2.0f * v2 - c2;
        x[i] = lp * v2 + (1.0f - lp) * (v0 - k * v1 - v2);
    }
    state[0] = c1, state[1] = c2;
}

// FLOU: the darkening (v from the tail, in added), then an all-pass over a line longer than the block (each sample
// read and written once: no two iterations meet).
float easydaw_blur_dark(float *restrict v, const float *restrict in, uint32_t n, float low) {
    for (uint32_t i = 0; i < n; i++) {
        low += 0.22f * (v[i] - low);
        v[i] = in[i] + 0.6f * low;
    }
    return low;
}
void easydaw_blur_pass(float *line, float *restrict v, uint32_t n) {
    float *restrict const w = line;
    const float *restrict const r = line;
    for (uint32_t i = 0; i < n; i++) {
        const float d = r[i], y = v[i] + 0.62f * d;
        w[i] = y;
        v[i] = d - 0.62f * y;
    }
}

// To and from the two chips (loops.h).
#define CHIP_HOLD(x) ((x) > 8388608.0f ? 8388608.0f : (x) < -8388608.0f ? -8388608.0f : (x))
void easydaw_chip_give(int32_t *restrict out, const float *restrict l, const float *restrict r, uint32_t n, float g, float step) {
    for (uint32_t i = 0; i < n; i++) {
        const float a = g + step * (float)(int32_t)(2 * i + 1), b = a + step;
        const float x = a * l[2 * i] + b * l[2 * i + 1], y = a * r[2 * i] + b * r[2 * i + 1];
        out[2 * i] = (int32_t)CHIP_HOLD(x);
        out[2 * i + 1] = (int32_t)CHIP_HOLD(y);
    }
}
void easydaw_chip_take(float *restrict ol, float *restrict orr, const int32_t *restrict in, uint32_t n, float k, float *restrict was) {
    float pl = was[0], pr = was[1];
    for (uint32_t i = 0; i < n; i++) {
        const float a = (float)in[2 * i] * k, b = (float)in[2 * i + 1] * k;
        ol[2 * i] += 0.5f * (pl + a);
        orr[2 * i] += 0.5f * (pr + b);
        ol[2 * i + 1] += a;
        orr[2 * i + 1] += b;
        pl = a, pr = b;
    }
    was[0] = pl, was[1] = pr;
}
// DUB heard: what comes out of its tape, over 1.5 kHz (one_pole) through a soft curve that brings it up and rounds it (small, 1.35
// times; full at a quarter), its lows as they are; all of it times k. st = {left, right}, the lows held.
#define DUB_HOT(v) ((v) > 1.5f ? 1.5f : (v) < -1.5f ? -1.5f : (v))
void easydaw_dub_colour(float *restrict l, float *restrict r, uint32_t n, float pole, float k, float *restrict st) {
    float pl = st[0], pr = st[1];
    for (uint32_t i = 0; i < n; i++) {
        pl += (l[i] - pl) * pole, pr += (r[i] - pr) * pole;
        const float a = (l[i] - pl) * 6.0f, b = (r[i] - pr) * 6.0f, u = DUB_HOT(a), v = DUB_HOT(b);
        l[i] = (pl + 0.225f * (u - 0.148148f * u * u * u)) * k;
        r[i] = (pr + 0.225f * (v - 0.148148f * v * v * v)) * k;
    }
    st[0] = pl, st[1] = pr;
}
void easydaw_chip_floats(float *restrict l, float *restrict r, const int32_t *restrict in, uint32_t n, float k) {
    for (uint32_t i = 0; i < n; i++) l[i] = (float)in[2 * i] * k, r[i] = (float)in[2 * i + 1] * k;
}
void easydaw_chip_give_mono(int32_t *restrict out, const float *restrict in, uint32_t n, float g) {
    for (uint32_t i = 0; i < n; i++) {
        const float x = in[i] * g;
        out[i] = (int32_t)CHIP_HOLD(x);
    }
}
void easydaw_chip_take_mono(float *restrict out, const int32_t *restrict in, uint32_t n, float k) {
    for (uint32_t i = 0; i < n; i++) out[i] += (float)in[i] * k;
}

// Half rate back to full rate (a frame, then half way from the one before), added. was = {left, right}.
void easydaw_up2_add(float *restrict ol, float *restrict orr, const float *restrict wl, const float *restrict wr,
                     uint32_t h, float *restrict was) {
    float pl = was[0], pr = was[1];
    for (uint32_t i = 0; i < h; i++) {
        const float a = wl[i], b = wr[i];
        ol[2 * i] += 0.5f * (pl + a);
        orr[2 * i] += 0.5f * (pr + b);
        ol[2 * i + 1] += a;
        orr[2 * i + 1] += b;
        pl = a, pr = b;
    }
    was[0] = pl, was[1] = pr;
}

// DUB's send: two one-poles taken off (12 dB an octave under about 180 Hz). state = {a, b}.
void easydaw_low_cut(float *restrict y, const float *restrict x, uint32_t n, float *restrict state, float g) {
    float a = state[0], b = state[1];
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i];
        a += g * (v - a);
        const float h = v - a;
        b += g * (h - b);
        y[i] = h - b;
    }
    state[0] = a, state[1] = b;
}

// PEIGNE: a comb read whole (+1) frames back (16 at least: more than the iterations in flight, so the reads go through
// their own name), its lows swapped for the mix's and the mix's highs given back (over ~1.5 kHz: lost between the comb's teeth), the
// level held as it turns up. state = {w, b, low dry, low wet, the same again, the mix under its highs}.
#define COMB_LOOP(BACK)                                                                                            \
    const float *restrict const rd = line;                                                                         \
    float w = state[0], b = state[1], ld = state[2], lw = state[3], ld2 = state[4], lw2 = state[5], hd = state[6]; \
    const float g0 = state[7], g1 = state[8], k0 = state[9], k1 = state[10];                                       \
    for (uint32_t i = 0; i < n; i++) {                                                                             \
        BACK                                                                                                       \
        const float g = g0 + g1 * w;                                                                               \
        const float dry = x[i], y = dry + g * back;                                                                \
        line[at] = enaga_soft_clip(y);                                                                             \
        const float out = dry + w * (y * (k0 - k1 * w) * (1.6f + (1.6f + 2.4f * w * w) * w * w) - dry);            \
        hd += 0.178f * (dry - hd);                                                                                 \
        ld += 0.0448f * (dry - ld);                                                                                \
        lw += 0.0448f * (out - lw);                                                                                \
        ld2 += 0.0448f * (ld - ld2);                                                                               \
        lw2 += 0.0448f * (lw - lw2);                                                                               \
        x[i] = out + b * (ld2 - lw2) + 0.7f * w * (dry - hd);                                                      \
        at = (at + 1u) & mask;                                                                                     \
        w += step;                                                                                                 \
        b += bstep;                                                                                                \
    }                                                                                                              \
    state[0] = w, state[1] = b, state[2] = ld, state[3] = lw, state[4] = ld2, state[5] = lw2, state[6] = hd;       \
    return at;
uint32_t easydaw_comb(float *restrict x, uint32_t n, float *restrict line, uint32_t mask, uint32_t at, uint32_t whole,
                      float frac, float *restrict state, float step, float bstep) {
    COMB_LOOP(const float a0 = rd[(at - whole) & mask]; const float a1 = rd[(at - whole - 1) & mask];
              const float back = a0 + frac * (a1 - a0);)
}
// Its note changed: from one length to the other, crossfaded over the n frames (a length that slid jumped: a click on an octave).
uint32_t easydaw_comb_move(float *restrict x, uint32_t n, float *restrict line, uint32_t mask, uint32_t at, uint32_t whole,
                           float frac, float *restrict state, float step, float bstep, uint32_t whole2, float frac2) {
    const float df = 1.0f / (float)n;
    float f = 0.0f;
    COMB_LOOP(const float a0 = rd[(at - whole) & mask]; const float a1 = rd[(at - whole - 1) & mask];
              const float b0 = rd[(at - whole2) & mask]; const float b1 = rd[(at - whole2 - 1) & mask];
              const float was = a0 + frac * (a1 - a0); f += df;
              const float back = was + f * (b0 + frac2 * (b1 - b0) - was);)
}

float easydaw_energy2(const float *restrict a, const float *restrict b, uint32_t n) {
    float s = 0.0f;
    for (uint32_t i = 0; i < n; i++) s += a[i] * a[i] + b[i] * b[i];
    return s;
}

// The song's DELAI: mid and side lines read d frames back (linear between two frames), each darkened, written back
// with the feedback; the side crossed each repeat (ping-pong) and grown from the mid: centred first, then a little
// left, a little right, further each time (simon).
uint32_t easydaw_wide_echo(const float *restrict in_l, const float *restrict in_r, float *restrict out_l,
                           float *restrict out_r, uint32_t n, float *m, float *s, uint32_t mask, uint32_t at, float d,
                           float dstep, float *restrict st, const float *restrict k) {
    const float fb = k[0], grow = k[1], seed = k[2], tone = k[3], wet = k[4], len = (float)(mask + 1u);
    float lm = st[0], ls = st[1];
    for (uint32_t i = 0; i < n; i++) {
        const float rp = (float)at + len - d;
        const uint32_t ip = (uint32_t)rp;
        const float fr = rp - (float)ip;
        const float m0 = m[ip & mask], m1 = m[(ip + 1u) & mask], s0 = s[ip & mask], s1 = s[(ip + 1u) & mask];
        const float mr = m0 + fr * (m1 - m0), sr = s0 + fr * (s1 - s0);
        lm += tone * (mr - lm);
        ls += tone * (sr - ls);
        m[at] = 0.5f * (in_l[i] + in_r[i]) + fb * lm;
        s[at] = fb * (seed * lm - grow * ls);
        out_l[i] += wet * (mr + sr);
        out_r[i] += wet * (mr - sr);
        at = (at + 1u) & mask;
        d += dstep;
    }
    st[0] = lm, st[1] = ls;
    return at;
}

// A drum pad's own sound (SON1-8), added: read, faded over its last frames, its filter. Stops (adds
// nothing, moves nothing) at the end. state = {position, lp1, lp2}. Returns 1 while it plays.
int easydaw_drum_sample(float *restrict out, const float *restrict d, uint32_t n, float *restrict state, float step,
                        float end, float inv_fade, float fade, float velocity, float g) {
    float pos = state[0], lp1 = state[1], lp2 = state[2];
    const float use_lp = g > 0.0f ? 1.0f : 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        const float on = pos < end ? 1.0f : 0.0f;
        const uint32_t at = (uint32_t)(int32_t)pos;
        const float t = pos - (float)at, a = d[at];
        const float left = end - pos, f = left < fade ? left * inv_fade : 1.0f;
        const float s = (a + (d[at + 1] - a) * t) * f * velocity;
        const float n1 = lp1 + g * (s - lp1), n2 = lp2 + g * (n1 - lp2);
        lp1 += on * (n1 - lp1);
        lp2 += on * (n2 - lp2);
        const float y = s + use_lp * (lp2 - s);
        out[i] += on * y;
        pos += on * step;
    }
    state[0] = pos, state[1] = lp1, state[2] = lp2;
    return pos < end;
}

// SYNTHESE's settings on a drum pad's own sound (DrumVoice::shape_sample). Its peak in a block; TENUE's reading, the gain going
// straight from one end to the other, added.
float easydaw_top(const float *restrict x, uint32_t n) {
    float top = 0.0f;
    for (uint32_t i = 0; i < n; i++) { const float a = enaga_abs(x[i]); top = a > top ? a : top; }
    return top;
}
void easydaw_read_ramp(float *restrict out, const float *restrict d, uint32_t n, float pos, float step, float gain, float dg) {
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t at = (uint32_t)(int32_t)pos;
        const float a = d[at];
        out[i] += (a + (d[at + 1] - a) * (pos - (float)at)) * gain;
        pos += step;
        gain += dg;
    }
}
// ATTAQUE CLIC to the left: the hit fades in. k: what is left of it (returned), falling by keep.
float easydaw_knock_off(float *restrict x, uint32_t n, float k, float click, float keep) {
    for (uint32_t i = 0; i < n; i++) {
        x[i] += x[i] * click * k;
        k *= keep;
    }
    return k;
}
// To the right: its highs out, and a tick. state = {low, what is left of it, the last noise}. Returns the noise's seed.
uint32_t easydaw_knock(float *restrict x, uint32_t n, float *restrict state, float click, float level, float keep, uint32_t seed) {
    float low = state[0], k = state[1], last = state[2];
    const float tick = 0.35f * level;
    for (uint32_t i = 0; i < n; i++) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        const float r = (float)(int32_t)seed * (1.0f / 2147483648.0f), v = x[i];
        low += 0.2f * (v - low);
        x[i] = v + click * k * (1.3f * (v - low) + tick * k * k * (r - last));
        last = r;
        k *= keep;
    }
    state[0] = low, state[1] = k, state[2] = last;
    return seed;
}
// DOSE BRUIT to the left: what is over 1.5 kHz goes, as far as down says (below 0). lp: two one-poles.
void easydaw_unhiss(float *restrict x, uint32_t n, float *restrict lp, float down) {
    float a = lp[0], b = lp[1];
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i];
        a = 0.325f * v + 0.675f * a;
        b = 0.325f * a + 0.675f * b;
        x[i] = v + down * (v - b);
    }
    lp[0] = a, lp[1] = b;
}
// TENSION on a recorded sound: what is under 700 Hz at one gain, over 4 kHz at another, the mids as they are. Both glide.
void easydaw_choke(float *restrict x, uint32_t n, float *restrict lp, float low, float dlow, float high, float dhigh) {
    float a = lp[0], b = lp[1];
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i];
        a += 0.168f * (v - a);
        b += 0.649f * (v - b);
        x[i] = b + (low - 1.0f) * a + high * (v - b);
        low += dlow, high += dhigh;
    }
    lp[0] = a, lp[1] = b;
}
// To the right: a breath, its gain gliding. Returns the noise's seed.
uint32_t easydaw_hit_breath(float *restrict x, uint32_t n, float *restrict lp, float gain, float dg, uint32_t seed) {
    float a = lp[0];
    for (uint32_t i = 0; i < n; i++) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        const float r = (float)(int32_t)seed * (1.0f / 2147483648.0f);
        a = 0.25f * r + 0.75f * a;
        x[i] += gain * (r - a);
        gain += dg;
    }
    lp[0] = a;
    return seed;
}
// TIMBRE SON: its highs, and those of itself bent. state = {low, the bent one's low, the very top's}; sums: the energy in, out.
void easydaw_brighten(float *restrict x, uint32_t n, float *restrict state, float amount, float level, float push, float *restrict sums) {
    float low = state[0], low2 = state[1], top = state[2], in = 0.0f, out = 0.0f;
    const float a = 2.0f * amount, b = 1.4f * amount, c = 3.0f * amount;
    for (uint32_t i = 0; i < n; i++) {
        const float v = x[i], u = push * v, bent = level * u * rough_reciprocal(1.0f + enaga_abs(u));
        low = 0.27f * v + 0.73f * low;
        low2 = 0.2f * bent + 0.8f * low2;
        top = 0.8f * v + 0.2f * top;
        const float y = v + a * (v - low) + b * (bent - low2) + c * (v - top);
        in += v * v;
        out += y * y;
        x[i] = y;
    }
    state[0] = low, state[1] = low2, state[2] = top;
    sums[0] = in, sums[1] = out;
}
// How alike two pieces of a sound are (hold_place): 1 the same shape, whatever their levels.
void easydaw_alike_sums(const float *restrict x, const float *restrict y, uint32_t n, float *restrict sums) {
    float s = 0.0f, a = 0.0f, b = 0.0f;
    for (uint32_t i = 0; i < n; i++) s += x[i] * y[i], a += x[i] * x[i], b += y[i] * y[i];
    sums[0] = s, sums[1] = a, sums[2] = b;
}

// The 8 BITS voice (chip.hpp ChipVoice, all three families), its wave: phases in 32 bits (a, the second oscillator b,
// the sub an octave down, the noise's clock), the noise a 15-bit shift register clocked 8 times a turn (pitched, as
// the old consoles'). Triangle (LARGEUR leans it to a saw), pulse, noise by weights, in 16 steps; the second oscillator
// added, then crossed bit by bit (XOR of their 4-bit values); the dirty sub (a square an octave down).
// ki: da db ds dn width. k: wt wp wn mixb xr sub lean (0-1, 0.5 even) 1/lean 1/(1-lean).
void easydaw_chip_wave(float *restrict x, uint32_t n, uint32_t *restrict ph, uint32_t *restrict lfsr,
                       const uint32_t *restrict ki, const float *restrict k) {
    uint32_t pa = ph[0], pb = ph[1], ps = ph[2], pn = ph[3], l = *lfsr;
    const uint32_t da = ki[0], db = ki[1], ds = ki[2], dn = ki[3], w = ki[4];
    const float wt = k[0] * (2.0f / 15.0f), wp = k[1], wn = k[2], mixb = k[3], xr = k[4], sub = k[5];
    const float lean = k[6], up = k[7], down = k[8], norm = 1.0f / (1.0f + k[5]);
    for (uint32_t i = 0; i < n; i++) {
        pa += da, pb += db, ps += ds;
        const uint32_t pn2 = pn + dn, carry = pn2 < pn ? 1u : 0u;
        pn = pn2;
        const uint32_t bit = (l ^ (l >> 1)) & 1u, l2 = (l >> 1) | (bit << 14);
        l = carry ? l2 : l;
        const float p = (float)pa * 2.32830644e-10f;
        const float tri = p < lean ? p * up : (1.0f - p) * down;
        const float t = (float)(int32_t)(tri * 15.99f);
        const float a = (wt * t - k[0]) + wp * (pa < w ? 1.0f : -1.0f) + wn * ((l & 1u) ? 1.0f : -1.0f);
        const uint32_t b4 = pb >> 28;
        const float b = (float)b4 * (2.0f / 15.0f) - 1.0f;
        const float m = a + mixb * (b - a);
        const int32_t m4i = (int32_t)(m * 7.5f + 8.0f);
        const uint32_t m4 = (uint32_t)(m4i < 0 ? 0 : m4i > 15 ? 15 : m4i);
        const float xw = (float)(m4 ^ b4) * (2.0f / 15.0f) - 1.0f;
        x[i] = (m + xr * (xw - m) + sub * ((ps >> 31) ? -1.0f : 1.0f)) * norm;
    }
    ph[0] = pa, ph[1] = pb, ph[2] = ps, ph[3] = pn, *lfsr = l;
}

// Its converter, after its low-pass: cut to `levels` steps (BITS), times the volume in `steps` steps whose last fades
// smoothly (no cut at the end), held at `rate` of the samples (ECHANT: aliasing), times gain. st: held acc.
void easydaw_chip_dac(float *restrict x, uint32_t n, float *restrict st, float levels, float e, float de, float rate,
                      float gain, float steps) {
    const float il = 2.0f / levels, is = 1.0f / steps;
    float held = st[0], acc = st[1];
    for (uint32_t i = 0; i < n; i++) {
        const float v0 = x[i], v = v0 > 1.0f ? 1.0f : v0 < -1.0f ? -1.0f : v0;
        const float q = (float)(int32_t)((v * 0.5f + 0.5f) * levels + 0.5f) * il - 1.0f;
        e += de;
        const float es = e * steps, vq = (float)(int32_t)(es + 0.999f) * is, sm = es < 1.0f ? es : 1.0f;
        acc += rate;
        const int take = acc >= 1.0f;
        acc -= take ? 1.0f : 0.0f;
        held = take ? q * vq * sm : held;
        x[i] = held * gain;
    }
    st[0] = held, st[1] = acc;
}

// A one-pole low-pass, y += a (x - y), four samples a turn: each needs the one before (8 cycles a sample at least), but
// four on, y is b^4 y + b^3 a x0 + b^2 a x1 + b a x2 + a x3 (b = 1 - a), so the four come out in the time of one. The
// same samples to the last bit or two. x in place; the second reads in and writes out (two buffers).
#define ONE_POLE(IN, OUT)                                                                                              \
    const float b = 1.0f - a, b2 = b * b, b3 = b2 * b, b4 = b2 * b2;                                                   \
    const uint32_t fours = n >> 2;                                                                                     \
    float y = *y_io;                                                                                                   \
    uint32_t i;                                                                                                        \
    for (i = 0; i < fours; i++) {                                                                                      \
        const float e0 = a * IN[4 * i], e1 = a * IN[4 * i + 1] + b * e0, e2 = a * IN[4 * i + 2] + b * e1,              \
                    e3 = a * IN[4 * i + 3] + b * e2;                                                                   \
        OUT[4 * i] = b * y + e0;                                                                                       \
        OUT[4 * i + 1] = b2 * y + e1;                                                                                  \
        OUT[4 * i + 2] = b3 * y + e2;                                                                                  \
        OUT[4 * i + 3] = y = b4 * y + e3;                                                                              \
    }                                                                                                                  \
    for (i = 4 * fours; i < n; i++) OUT[i] = y += a * (IN[i] - y);                                                     \
    *y_io = y;
void easydaw_one_pole(float *restrict x, uint32_t n, float *restrict y_io, float a) { ONE_POLE(x, x) }
void easydaw_one_pole_to(const float *restrict in, float *restrict out, uint32_t n, float *restrict y_io, float a) { ONE_POLE(in, out) }

// LOFI's tape, one side (Groove::tape): the line read at a delay that wanders (d, moving by dd a frame), then the input
// written through the curve, tanh here as a quotient of polynomials (within 0.0002 up to 2.5; held at 3.6). All read
// before any is written: the delay is longer than n.
void easydaw_tape_read(const float *restrict line, uint32_t mask, uint32_t write, float *restrict out, uint32_t n, float d,
                       float dd) {
    for (uint32_t i = 0; i < n; i++) {
        const float at_f = d + dd * (float)(int32_t)i;
        const int32_t whole = (int32_t)at_f;
        const float frac = at_f - (float)whole;
        const uint32_t at = write + i - (uint32_t)whole;
        const float a = line[at & mask];
        out[i] = a + (line[(at - 1) & mask] - a) * frac;
    }
}
void easydaw_tape_write(float *restrict line, uint32_t mask, uint32_t write, const float *restrict in, uint32_t n, float drive,
                        float makeup) {
    for (uint32_t i = 0; i < n; i++) {
        float x = drive * in[i];
        x = x > 3.6f ? 3.6f : x < -3.6f ? -3.6f : x;
        const float x2 = x * x;
        line[(write + 1 + i) & mask] = makeup * x * (945.0f + x2 * (105.0f + x2)) * rough_reciprocal(945.0f + x2 * (420.0f + 15.0f * x2));
    }
}
// The hiss, one draw a frame, its halves for the two sides (r: null on a mono track).
uint32_t easydaw_tape_hiss(float *restrict l, float *restrict r, uint32_t n, uint32_t x, float level) {
    const float k = level * (1.0f / 2147483648.0f);
    if (r) {
        for (uint32_t i = 0; i < n; i++) {
            x ^= x << 13, x ^= x >> 17, x ^= x << 5;
            l[i] += k * (float)(int32_t)x, r[i] += k * (float)(int32_t)(x << 16 | x >> 16);
        }
    } else {
        for (uint32_t i = 0; i < n; i++) {
            x ^= x << 13, x ^= x >> 17, x ^= x << 5;
            l[i] += k * (float)(int32_t)x;
        }
    }
    return x;
}

// ---- What runs at every job, whatever plays: the microphone in, the sound out ----

// The microphone's two sides as one.
void easydaw_mono_in(const float *restrict in, float *restrict one, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) one[i] = 0.5f * (in[2 * i] + in[2 * i + 1]);
}
// The hand's rumble cut (Recorder::cut_rumble: a high-pass at 70 Hz). z: its two memories.
void easydaw_rumble(float *restrict x, uint32_t n, float *restrict z) {
    const float b = 0.993541f, a1 = -1.987041f, a2 = 0.987124f;
    float z1 = z[0], z2 = z[1];
    for (uint32_t i = 0; i < n; i++) {
        const float v = b * x[i], y = v + z1;
        z1 = z2 - 2.0f * v - a1 * y;
        z2 = v - a2 * y;
        x[i] = y;
    }
    z[0] = z1, z[1] = z2;
}
// The furthest from 0.
float easydaw_furthest(const float *restrict x, uint32_t n) {
    float most = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        const float m = enaga_abs(x[i]);
        most = m > most ? m : most;
    }
    return most;
}
// The input's words, as the DMA left them, into frames; l, r: which word of each two is which side.
void easydaw_mic_words(const int32_t *restrict x, float *restrict out, uint32_t n, int32_t l, int32_t r, float scale) {
    for (uint32_t i = 0; i < n; i++) {
        out[2 * i] = (float)x[2 * i + l] * scale;
        out[2 * i + 1] = (float)x[2 * i + r] * scale;
    }
}
// Left and right into frames, never past 1 (Enaga's soft clip).
void easydaw_sound_out(const float *restrict left, const float *restrict right, float *restrict out, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        out[2 * i] = enaga_soft_clip(left[i]);
        out[2 * i + 1] = enaga_soft_clip(right[i]);
    }
}

// ---- 24 kHz to 48 (Groove::raise) ----

// A half-band filter (flat to 9 kHz, 6 dB down at 12), where easydaw_up2_pairs is 2.5 dB down at 8: x holds 7 frames from
// before, then the new; two frames out for one.
void easydaw_up2_clean(const float *restrict x, float *restrict y, uint32_t made) {
    for (uint32_t k = 0; k < made; k++) {
        const float *restrict const c = x + k;
        y[2 * k] = c[3];
        y[2 * k + 1] = 0.622390f * (c[3] + c[4]) + (-0.168798f) * (c[2] + c[5]) + 0.063941f * (c[1] + c[6]) + (-0.018676f) * (c[0] + c[7]);
    }
}
// Highs made again from the highest octave kept: its rectified sound (an octave up, as loud as it is), less its lows.
// x holds 4 frames from before, then the n new; added to out.
void easydaw_new_highs(const float *restrict x, float *restrict out, uint32_t n, float g) {
    float h0 = x[0] - 2.0f * x[1] + x[2], h1 = x[1] - 2.0f * x[2] + x[3];
    float r0 = h0 < 0.0f ? -h0 : h0, r1 = h1 < 0.0f ? -h1 : h1;
    for (uint32_t i = 0; i < n; i++) {
        const float h = x[i + 2] - 2.0f * x[i + 3] + x[i + 4], r = h < 0.0f ? -h : h;
        out[i] += g * (r0 - 2.0f * r1 + r);
        r0 = r1, r1 = r;
    }
}
// For noises: a filter that lets through, on purpose, what lies above 12 kHz of the image (the highs mirrored: noise again,
// with the sound's own envelope). 8 frames a phase. Flat to 11 kHz, 6 dB down at 14; nothing left of a low note's image at 24.
void easydaw_up2_noise(const float *restrict x, float *restrict y, uint32_t made) {
    for (uint32_t k = 0; k < made; k++) {
        const float *restrict const c = x + k;
        y[2 * k] = (0.023317f) * c[7] + (-0.051454f) * c[6] + (0.023027f) * c[5] + (0.156493f) * c[4] + (1.006950f) * c[3] + (-0.231771f) * c[2] + (0.097088f) * c[1] + (-0.023651f) * c[0];
        y[2 * k + 1] = (-0.023651f) * c[7] + (0.097088f) * c[6] + (-0.231771f) * c[5] + (1.006950f) * c[4] + (0.156493f) * c[3] + (0.023027f) * c[2] + (-0.051454f) * c[1] + (0.023317f) * c[0];
    }
}

void easydaw_board_in(float *restrict out, const float *restrict x, uint32_t n, float *restrict state, float feed, float step) {
    float low = state[0], h1 = state[1], h2 = state[2];
    for (uint32_t i = 0; i < n; i++) {
        low += 0.3422f * (x[i] * feed - low);          // (3200 Hz)
        const float a = low - h1;
        h1 += 0.01171f * a;                            // (90 Hz, twice)
        const float b = a - h2;
        h2 += 0.01171f * b;
        out[i] = b;
        feed += step;
    }
    state[0] = low, state[1] = h1, state[2] = h2;
}

void easydaw_smear(float *restrict x, float *restrict late, uint32_t n, float a) {
    for (uint32_t i = 0; i < n; i++) {
        const float in = x[i], y = late[i] - a * in;
        x[i] = y, late[i] = in + a * y;
    }
}

void easydaw_board_dark(float *restrict lines, uint32_t n, const float *restrict once, const float *restrict dark, float *restrict state) {
    float *restrict l0 = lines, *restrict l1 = lines + 64, *restrict l2 = lines + 128, *restrict l3 = lines + 192;
    float a = state[0], b = state[1], c = state[2], d = state[3];
    const float ka = dark[0], kb = dark[1], kc = dark[2], kd = dark[3];
    const float ga = once[0] * (1.0f - ka), gb = once[1] * (1.0f - kb), gc = once[2] * (1.0f - kc), gd = once[3] * (1.0f - kd);
    for (uint32_t i = 0; i < n; i++) {
        a = ka * a + ga * l0[i], b = kb * b + gb * l1[i], c = kc * c + gc * l2[i], d = kd * d + gd * l3[i];
        l0[i] = a, l1[i] = b, l2[i] = c, l3[i] = d;
    }
    state[0] = a, state[1] = b, state[2] = c, state[3] = d;
}

void easydaw_board_sums(float *restrict mid, float *restrict side, const float *restrict lines, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        const float a = lines[i] - lines[i + 128], b = lines[i + 64] + lines[i + 192], c = lines[i + 256] - lines[i + 384], d = lines[i + 448] - lines[i + 320];
        mid[i] += 0.172f * ((a + b) + (c + d));
        side[i] = 0.248f * ((a - b) + (c - d));
    }
}

void easydaw_board_cross(float *restrict lines, const float *restrict x, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        const float a = lines[i], b = lines[i + 64], c = lines[i + 128], d = lines[i + 192];
        const float e = lines[i + 256], f = lines[i + 320], g = lines[i + 384], h = lines[i + 448], in = x[i];
        const float a1 = a + b, b1 = a - b, c1 = c + d, d1 = c - d, e1 = e + f, f1 = e - f, g1 = g + h, h1 = g - h;
        const float a2 = a1 + c1, c2 = a1 - c1, b2 = b1 + d1, d2 = b1 - d1, e2 = e1 + g1, g2 = e1 - g1, f2 = f1 + h1, h2 = f1 - h1;
        lines[i] = 0.35355339f * (a2 + e2) + in, lines[i + 64] = 0.35355339f * (b2 + f2) - in;
        lines[i + 128] = 0.35355339f * (c2 + g2) + in, lines[i + 192] = 0.35355339f * (d2 + h2) + in;
        lines[i + 256] = 0.35355339f * (a2 - e2) - in, lines[i + 320] = 0.35355339f * (b2 - f2) + in;
        lines[i + 384] = 0.35355339f * (c2 - g2) - in, lines[i + 448] = 0.35355339f * (d2 - h2) - in;
    }
}
