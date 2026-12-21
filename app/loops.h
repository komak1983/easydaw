// Inner loops in C for TI's cl6x (loops.ti.c): software-pipelined on the unit when cl6x builds them (CI does),
// built by GCC otherwise (host tests, a build without cl6x): the same code, the same sound.
// Plain C functions on plain floats: C++ objects don't mix between the two compilers.
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// PISTE's analog FILTRE (a state-variable filter, its band state saturating), every value gliding across the block.
// glide: g a k back wl wb wh on at the last block's end, then their steps a sample (8 + 8). state: s1 s2 (and the
// right's r1 r2 for the stereo one). x (and y) filtered in place.
void easydaw_filter_mono(float *x, uint32_t n, float *state, const float *glide, float drive, float sat);
void easydaw_filter_stereo(float *x, float *y, uint32_t n, float *state, const float *glide, float drive, float sat);

// Its 24 dB second stage (no peak): g a2 k2 fixed; glide: share wl wb wh, then their steps (4 + 4).
// state: s3 s4 (and r3 r4).
void easydaw_filter2_mono(float *x, uint32_t n, float *state, float g, float a2, float k2, const float *glide);
void easydaw_filter2_stereo(float *x, float *y, uint32_t n, float *state, float g, float a2, float k2, const float *glide);

// The mix's safety: each value past +-8 brought to +-8, NaN and infinities to 0 (on the floats' bits). True when one was.
int easydaw_clean(uint32_t *bits, uint32_t n);

// 24 kHz frames to 48 kHz: each frame after the half way from the one before (groove.cpp's up2 for the rest).
// out[0..2 pairs): from last and in[0..pairs); the new last.
float easydaw_up2_pairs(const float *in, float *out, uint32_t pairs, float last);

// The master's Limiter (master.cpp): the loudest of left/right; the sound kLook (a power of two, mask + 1) frames late
// through the ring; the full limiter. state: hold gain; hold_left counts down.
float easydaw_peak2(const float *left, const float *right, uint32_t n);
void easydaw_late2(float *left, float *right, uint32_t n, float *ring_l, float *ring_r, uint32_t at, uint32_t mask);
void easydaw_limit(float *left, float *right, uint32_t n, float *ring_l, float *ring_r, uint32_t at, uint32_t mask,
                   float *state, uint32_t *hold_left, float ceiling, float attack, float release);

// Two-pole resonators y(n+1) = a y(n) - b y(n-1), all in one loop, their sum added to x (each sample the value
// before the newest: y2). a b y1 y2: one per resonator (8 or 4; a silent one rings at 0).
void easydaw_resonators8(float *x, uint32_t n, const float *a, const float *b, float *y1, float *y2);
void easydaw_resonators4(float *x, uint32_t n, const float *a, const float *b, float *y1, float *y2);

// A drum's sine body (drums.cpp body_sines): the pitch falling to base (inc = |base + pitch bend|, pitch *= bend_keep),
// its level falling (amp *= body_keep), a second partial ratio2 above at level2 (_two). state: pitch phase phase2 amp.
// out = the body (not added).
void easydaw_drum_sine(float *out, uint32_t n, float *state, float base, float bend, float bend_keep, float body_keep);
void easydaw_drum_sine_two(float *out, uint32_t n, float *state, float base, float bend, float bend_keep, float body_keep,
                           float ratio2, float level2);
// Its click: differentiated white noise (xorshift32), fading. state: last; seed. The new click level.
float easydaw_drum_click(float *body, uint32_t n, float *last, uint32_t *seed, float click, float keep);
// Its three modes y(n+1) = a y(n) - b y(n-1), the newest added to body each sample.
void easydaw_modes3(float *body, uint32_t n, const float *a, const float *b, float *y1, float *y2);
// The noise's decay (x *= amp + tail, amp *= keep, tail *= tail_keep).
// state: amp tail.
void easydaw_decay2(float *x, uint32_t n, float *state, float keep, float tail_keep);

// An envelope stage on x: amp = min(amp mul + add, 1), times a level gliding by step. state: amp level.
void easydaw_envelope(float *x, uint32_t n, float *state, float mul, float add, float step);

// COMPRESSE (groove.cpp shape): a follower (quick up, slower down), x *= makeup / (1 + squeeze env). The new env.
float easydaw_compress(float *x, uint32_t n, float env, float up, float fall, float squeeze, float makeup);

// NAPPE's tone (keys.cpp PadVoice): two sines a hair apart (phases pa, pb turning by da, db a frame, 1.4 each), the
// second's octave (0.84) and the first's twelfth (0.35), added to x.
void easydaw_pad_sines(float *x, uint32_t n, float pa, float pb, float da, float db);

#ifdef __cplusplus
}
#endif
