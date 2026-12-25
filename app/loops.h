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
// The same with the highs kept: 2 made frames from made (x: 7 frames from before, then the new). Then highs above 12 kHz made
// again from the octave under them, added to out (x: 4 frames of out from before, then the n of out).
void easydaw_up2_clean(const float *x, float *y, uint32_t made);
void easydaw_up2_noise(const float *x, float *y, uint32_t made);   // (for the kit and the voices)
void easydaw_new_highs(const float *x, float *out, uint32_t n, float g);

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
void easydaw_expand(float *x, uint32_t n, float *state, float up, float fall, float keep, float s);
float easydaw_compress(float *x, uint32_t n, float env, float up, float fall, float squeeze, float makeup);

// NAPPE's tone (keys.cpp PadVoice): two sines a hair apart (phases pa, pb turning by da, db a frame, 1.4 each), the
// second's octave (0.84) and the first's twelfth (0.35), added to x.
void easydaw_pad_sines(float *x, uint32_t n, float pa, float pb, float da, float db);

// The 8 BITS basses' wave and level (bass.cpp render_add, models 6-8): stages as BassVoice::Stage (0 idle, 1 attack,
// 2 hold, 3 release). x = the wave times the level (before the voice's converter); off = the note before's offset.
typedef struct { float amp, dt, phase, sync_phase, sub_phase, offset; int32_t stage; uint32_t blip; } easydaw_bass8_state;
typedef struct {
    float attack_step, sustain, decay_keep, release_keep, target, glide, duty, form, sync, sub, reson, steps, gain;
    uint32_t blip_len;
    int32_t model;
} easydaw_bass8_set;
void easydaw_bass8(float *x, float *off, uint32_t n, easydaw_bass8_state *state, const easydaw_bass8_set *set);

// Envelope pieces: a rise to 1 (a += step, at most 1) or a fall (a *= mul), the levels written to o. The new a.
float easydaw_rise(float *o, uint32_t n, float a, float step);
float easydaw_fall(float *o, uint32_t n, float a, float mul);
// The 8-bit converter (chip.hpp ChipDac::run): a level of 2..127 steps held 3 samples, in place. state: held; tick.
void easydaw_dac(float *x, uint32_t n, float *held, uint32_t *tick, float steps, float inv);
void easydaw_chip_held(float *x, const float *amp, uint32_t n, float *st, uint32_t *tick, const float *k);   // k: dt d2 width sq odd_g level steps inv pulse
// A resonant body (y = in x + a1 y1 - a2 y2), x = dry x + box y. state: y1 y2.
void easydaw_body(float *x, uint32_t n, float *state, float in, float a1, float a2, float dry, float box);
// The piano's hammer: an LCG's noise low-passed (0.15), fading (0.995 a sample), added. state: lp level; seed.
void easydaw_hammer(float *x, uint32_t n, float *state, uint32_t *seed, float keep);
// The PIANO's board (keys.cpp's Board; its lines are 64 floats apart): the sound that reaches it (state: its three one-pole filters);
// an all-pass (x in place, late: read, then what is kept); four lines made darker and softer; their two sums; all crossed, x added.
void easydaw_board_in(float *out, const float *x, uint32_t n, float *state, float feed, float step);
void easydaw_smear(float *x, float *late, uint32_t n, float a);
void easydaw_board_dark(float *lines, uint32_t n, const float *once, const float *dark, float *state);
void easydaw_board_sums(float *mid, float *side, const float *lines, uint32_t n);
void easydaw_board_cross(float *lines, const float *x, uint32_t n);
// The sum of x squared.
float easydaw_energy(const float *x, uint32_t n);
// The guitar's string (keys.cpp, kind 5): read len (+ frac) behind at through a low-pass c, the bow's saw added,
// written back at at. ring: mask + 1 floats. state: lp bow_phase bow; at. g: the string's gain.
void easydaw_course(float *x, uint32_t n, float *d, float *e, uint32_t mask, uint32_t at, uint32_t len_d, uint32_t len_e, const float *set, float *state);
void easydaw_string(float *x, uint32_t n, float *ring, uint32_t mask, int32_t *at, int32_t len, float frac, float c,
                    float g, float bow_dt, float bow_step, float *state);
// 8 BITS piano (kinds 3, 4): pulse or triangle-square in 16 steps, an odd partial above. state: p p2.
// 8 BITS pad: a quarter pulse and an eighth, 16 steps. state: qa qb.
void easydaw_chip_pad(float *x, uint32_t n, float *state, float da, float db, float dc);
// The 8 BITS voice (chip.hpp ChipVoice), see loops.ti.c: its wave (ph: a b sub noise; ki: da db ds dn width; k: wt wp
// wn mixb xr sub lean 1/lean 1/(1-lean)), then its converter after the low-pass (st: held acc).
void easydaw_chip_wave(float *x, uint32_t n, uint32_t *ph, uint32_t *lfsr, const uint32_t *ki, const float *k);
void easydaw_chip_dac(float *x, uint32_t n, float *st, float levels, float e, float de, float rate, float gain, float steps);
// Rhodes FM: phase + index x modulator into turn (the modulator in turn on entry), x *= tine level; then
// x += sin(2 pi turn). state: phase index tine.
void easydaw_fm_keys(float *x, float *turn, uint32_t n, float *state, float dt, float floor, float ik, float tk);
// The voice's end: a one-pole (c) on x, times amp and level, with a fading offset (0.985), added to out. state: lp
// offset last.
void easydaw_keys_out(float *out, const float *x, const float *amp, uint32_t n, float *state, float c, float level);
// x *= g level.
void easydaw_times(float *x, const float *g, uint32_t n, float level);
// out += x + a fading offset (0.985). state: offset last.
void easydaw_offset_add(float *out, const float *x, uint32_t n, float *state);
// SOUFFLE: an LCG's noise less its lows (0.05), added. state: lp; seed.
void easydaw_breath(float *x, uint32_t n, float *lp, uint32_t *seed, float air);

// out += last = x g level + offset, offset *= fade (a voice's end, the note before fading). state: offset last.
void easydaw_gain_out(float *out, const float *x, const float *g, uint32_t n, float level, float fade, float *state);
// The synth basses' level, glide and filter envelope (bass.cpp render_synth), stages 0 idle 1 attack 2 hold 3 release;
// tuba: its blat's noise into x and its scoop. state: amp dt env scoop blat; stage; seed. True when it ended.
typedef struct {
    float attack_step, sustain, decay_keep, release_keep, target, glide, filter_keep, scoop_keep, blat_keep;
    int32_t tuba;
} easydaw_bass_env_set;
int easydaw_bass_env(float *amp, float *x, uint32_t n, float *state, int32_t *stage, uint32_t *seed,
                     const easydaw_bass_env_set *set);
// CONTREBAS plucked (bass.cpp render_string): the string read whole (+ f) back, darkened (loop) and damped, written at at;
// z: level times it, the finger's soft start (touch).
void easydaw_upright(float *z, uint32_t n, float *ring, uint32_t mask, uint32_t *at, uint32_t whole, float f, float loop, float damp,
                     float level, float touch_rate, float *prev, float *touch);
// x += k sin(2 pi p), p turning by step. The new p.
float easydaw_sine_add(float *x, uint32_t n, float p, float step, float k);
// CONTREBAS' SYNC and LARGEUR ONDE: a saw restarted each turn and a pulse, times |z|, added. state: phase sync_phase.
void easydaw_string_wave(float *z, uint32_t n, float *state, float dt, float sync, float width);

// The blown tubes (keys.cpp WindVoice::blow): bore (2048) and side (512) rings read bi/si (+ fractions) back.
typedef struct {
    float *bore, *side;
    uint32_t at, side_at, seed, bi, si;
    float bf, sf, push, airy, refl, dc_in, dc_out;
} easydaw_tube;
void easydaw_flute(const float *amp, float *x, uint32_t n, easydaw_tube *t);

// The clarinet, the oboe, the sax: a reed that beats at the note's own pace (an oscillator) inside the tube's loop. It lets the
// breath in while it is open, less when the tube pushes back, so the sound always settles on the same swing, in tune.
typedef struct {
    float *bore;
    uint32_t at, seed, bi, mask;    // (mask: the ring's length less one, a power of two)
    float bf;                       // the tube: read bi samples back, between two
    float p, dt;                    // the reed's turn
    float inv, dinv, soft;          // 1 / half its opening (gliding), how much the tube's pressure opens it
    float push, air, hiss;          // the breath, its noise (through the reed), the noise beside it
    float keep, loss;               // the tube: what comes back (negative: closed at the reed, odd harmonics), its low-pass
    float skew;                     // it shuts faster than it opens (0 to 1)
    float edge;                     // the highs a tube throws out better
    float refl, dci, dco, wind, last;   // state: the loss, the loop's DC trap, the noise's low-pass, the sample before
} easydaw_beat;
void easydaw_reed_beat(const float *amp, float *x, uint32_t n, easydaw_beat *t);

// An envelope's stage written to o: a = min(a mul + add, 1). The new a.
float easydaw_env_curve(float *o, uint32_t n, float a, float mul, float add);
// The organ: two rows of pipes, each a sine turned by rotation and a polynomial of its cosine. state: s c of each, their
// levels; k: cos and sin of each turn, the levels' steps, 5 and 7 coefficients (the second has no fifth: 0).
void easydaw_organ(float *x, uint32_t n, float *state, const float *k);
// The choir: two formants (f1, f2) on the saw in x, a little breath. state: l1 b1 l2 b2 breath; seed.
void easydaw_choir(float *x, uint32_t n, float *state, uint32_t *seed, float f1, float f2);
// find_pitch: how far lo is from itself 1, 2... count (a multiple of 4) samples later, over win samples: d[tau - 1].
void easydaw_pitch_diffs(const float *lo, uint32_t win, float *d, uint32_t count);
// The CHOEUR: the voices' saws in x softened into a throat's sound (one low-pass) with a little breath, sung through
// three formants. state: g l1 b1 l2 b2 l3 b3; seed. k: glot, air, f1 f2 f3 (2 sin(pi f / rate)), d1 d2 d3 (damping),
// a1 a2 a3 (each formant's level, its damping included: its peak at that level).
// CHOEUR, the whole track at once (Mouth): its singers made more, two copies of them read later in the ring, each moving in time
// (late and lates: how far back now, a frame's step); then the vowel, four formants, on it and a breath (air, gliding by airs).
void easydaw_ensemble(float *x, uint32_t n, float *ring, uint32_t mask, uint32_t *at, const float *late, const float *lates, float dry, float wet);
// k: four each 2 sin(pi f / rate), 1 - f (d + f), level, then how much of the lows under the first. state: low and band of each.
void easydaw_mouth(float *x, uint32_t n, float *state, uint32_t *seed, float air, float airs, const float *k);
// SHAKU: its waves (256 turns of four side by side, and the first again: soft, loud, hollow, the breath's opening), mixed by mix, each moving by
// steps a frame; the breath over 500 Hz, and the wave shaken by it. state: its two low-passes. Gives the phase back.
float easydaw_shaku(float *x, uint32_t n, const float *wave, float p, float dt, const float *mix, const float *steps, uint32_t *seed, float *state);
void easydaw_sing(float *x, uint32_t n, float *state, uint32_t *seed, const float *k);
// The cello's body: the same with six hills. state: g, then l b of each. k: f1-f6, c1-c6 (1 - f d - f f), a1-a6.
// A bow's rub: noise through two low-passes (c), less a slower one (low), its level g gliding by step, added to x. state: 3.
void easydaw_rub(float *x, uint32_t n, float *state, uint32_t *seed, float c, float low, float g, float step);
void easydaw_cello_body(float *x, uint32_t n, float *state, uint32_t *seed, float glot, float air, const float *k);
// SOUFFLE on the winds: breath less its lows, following the level (amp, at most 1). state: lp; seed.
void easydaw_wind_breath(float *x, const float *amp, uint32_t n, float *lp, uint32_t *seed, float air, float low);
// The winds' end: x less its lows (low), times min(swell amp, top) and a level gliding by dl from lv, added.
void easydaw_partials(float *x, const float *low, uint32_t n, float *dc, const float *w, const float *dw, float to_one, float level, float dlevel);
void easydaw_wind_out(float *out, const float *x, const float *low, const float *amp, uint32_t n, float swell, float top, float lv,
                      float dl);

// The colour stage of TRK 2-4 (mods.cpp ToneMods::process), a loop per effect, amounts gliding by their steps.
// Tilt: darker (a low-pass at cd, mixed in by wet) or brighter (above kb's low-pass: 0.18 at 48 kHz, br). state: ld lb.
void easydaw_tilt(float *x, uint32_t n, float *state, float cd, float dcd, float wet, float dwet, float br, float dbr, float kb);
// VOYELLE: two formants (f1 f2 gliding) at q, blended by v. state: l1 b1 l2 b2.
void easydaw_vowel(float *x, uint32_t n, float *state, float v, float dv, float f1, float df1, float f2, float df2, float q);
// A resonant peak (f1: 0.157 at 48 kHz, about 1.2 kHz; q 0.25) added by add. state: low band.
void easydaw_peak(float *x, uint32_t n, float *state, float add, float dadd, float f1);
// Octave above: rectified (half softened by kl) less its mean (kd), added. state: dc lp.
float easydaw_octave_put(const float *x, uint32_t n, float *ring, uint32_t mask, uint32_t at, float *state, float k);
void easydaw_octave_add(float *x, uint32_t n, const float *ring, uint32_t mask, uint32_t from, uint32_t to, const float *set);
// A harder wave: soft-clipped at g, brought back, blended by h.
void easydaw_hard(float *x, uint32_t n, float h, float dh, float g, float dg, float back, float dback);
// FM: x read back from a ring (size mask + 1) by 2 + depth (1 + sin(2 pi ph)), mixed by mixed. state: depth mixed ph;
// at.
void easydaw_fm_delay(float *x, uint32_t n, float *ring, uint32_t mask, uint32_t *at, float *state, float ddepth,
                      float dmixed, float step);
// A breath of noise following the level. state: amount env lp; seed. k: the level's up and down, the noise's low-pass.
void easydaw_tone_noise(float *x, uint32_t n, float *state, uint32_t *seed, float damount, const float *k);
// Vibrato (base_v + depth_v sin) and chorus (base_c + depth_c sin) from one ring (size mask + 1). state: vib_mix depth_v
// cho depth_c pv pc; at. steps: dvm ddv dcho ddc step_v step_c base_v base_c (300 500 at 48 kHz).
void easydaw_vibrato(float *x, uint32_t n, float *ring, uint32_t mask, uint32_t *at, float *state, const float *steps);
// UNISSON (the voices, at 24 kHz): two copies read back from a ring (size mask + 1) at base and 1.7 base, each
// wavering by depth (slow sines: a little out of tune), added by mix, the sum brought down (1 - mix / 5).
// state: mix base depth p1 p2; at. steps: dmix dbase ddepth.
void easydaw_unison(float *x, uint32_t n, float *ring, uint32_t mask, uint32_t *at, float *state, const float *steps);

// A drum's body of another wave (drums.cpp body_loop): 1 triangle, 2 square (width), 3 sine towards a square (hard);
// a second sine partial ratio2 above at level2 (0: none). state: pitch phase phase2 amp. out = the body.
void easydaw_drum_wave(float *out, uint32_t n, float *state, int32_t wave, float base, float bend, float bend_keep,
                       float body_keep, float ratio2, float level2, float hard, float width);
// A croak's pulse: x *= 1 - depth (0.5 + 0.5 sin(2 pi am)), am turning by inc. The new am.
float easydaw_croak(float *x, uint32_t n, float am, float inc, float depth);
// A rising noise: x *= level at per_attack + tail (at counting up), tail *= keep. state: at tail.
void easydaw_attack(float *x, uint32_t n, float *state, float level, float per_attack, float tail_keep);

// Voices.
void easydaw_robot(float *x, uint32_t n, float *ring, uint32_t mask, uint32_t *at, float *state, float dd, float fb,
                   float gain, float mix, float rs);
float easydaw_fade_out(float *x, uint32_t n, float fade, float fall, float level);
float easydaw_fade_in(float *x, uint32_t n, float f, float rise);
void easydaw_hand_pull(float *at, uint32_t n, float *state, float to, float follow, float most);
void easydaw_hand_read(float *out, const float *d, const float *at, uint32_t n, float lo, float hi, float round, float top, float g,
                       float step);
void easydaw_loop_seam(float *out, const float *d, uint32_t n, float *state, float lo, float hi, float step,
                       float inv_seam, float fall, float level);
float easydaw_end_read(float *out, const float *d, uint32_t n, float pos, float step, float end, float inv_fade,
                       float level);

// Track effects.
void easydaw_eq(float *x, uint32_t n, float *state, float sl, float sh, float lg, float hg);
void easydaw_crush(float *x, uint32_t n, float *state, int32_t *count, int32_t hold, const float *set, float *sums);
float easydaw_fuzz_split(float *x, float *lows, uint32_t n, float *low, float al);
float easydaw_fuzz(float *x, const float *lows, uint32_t n, float *state, const float *set);
void easydaw_band(float *x, const float *tops, const float *lows, uint32_t n, float k);
void easydaw_duck(float *x, const float *duck, uint32_t n, float base, float slope, float dbase, float dslope);
void easydaw_duck_far(float *x, const float *duck, const float *wave, uint32_t n, float slope, float deep, float dslope, float ddeep);
void easydaw_kick_follow(float *duck, const float *lows, uint32_t n, float *state, float back);
void easydaw_glide_line(float *out, uint32_t n, float *state, float to, float dto);
void easydaw_chop(float *x, uint32_t n, float *state, int32_t *rise, int32_t off, float up, float down, float step, float hold);
void easydaw_punch(float *tr, const float *l, const float *r, uint32_t n, float *state, float p, float dp);
void easydaw_ring_mod(float *x, uint32_t n, float *low, float *phase, const float *set);
void easydaw_flange(float *x, float *y, uint32_t n, float *buf, float *buf2, uint32_t *at, float *state, float df,
                    float dt);   // y, buf2 may be 0
void easydaw_lofi_mix(float *x, const float *tape, uint32_t h, float *before, float mix, float step);
void easydaw_halve(float *half, const float *x, uint32_t h);
void easydaw_wah(float *x, uint32_t n, float *state, float g, float g_to, float mix, float mix_to);
void easydaw_round_off(float *x, uint32_t n, float over);
float easydaw_sub(float *mono, const float *one, uint32_t n, float e, float *ph_io, float dt, float gain, float step, float up,
                  float down, float own);
void easydaw_ramp(float *x, uint32_t n, float k, float step);
void easydaw_square_off(float *x, uint32_t n, const float set[5], float *sums);
void easydaw_stem(const short *x, float *l, float *r, uint32_t n, float k, float step, float gl, float gr);
void easydaw_stem_mono(const short *x, float *l, float *r, uint32_t n, float k, float step, float gl, float gr);
// Floats (one in `by`) to 16 bits (one in `over`), k times: rounded, held within them. Returns the loudest.
float easydaw_shorts(const float *x, uint32_t by, short *out, uint32_t over, uint32_t n, float k);
// The same at another speed: from `at` on in 22 bits after x[1] (x[0]: the frame before), `by` a frame, between four frames.
void easydaw_stem_bent(const short *x, float *l, float *r, uint32_t n, uint32_t at, uint32_t by, float k, float step, float gl, float gr);
void easydaw_stem_bent_mono(const short *x, float *l, float *r, uint32_t n, uint32_t at, uint32_t by, float k, float step, float gl, float gr);
float easydaw_tremolo(float *wl, float *wr, uint32_t n, float p, float step, float fx, float l, float r);

// Master.
void easydaw_talk(float *x, uint32_t n, float *state, const float *glide);
void easydaw_radio(float *x, uint32_t n, float *state, float a, float da);
void easydaw_vinyl(float *l, float *r, uint32_t n, float *state, uint32_t *seed, float a, float da, float every);
void easydaw_ring(float *l, float *r, uint32_t n, float *state, float c, float s, float dry, float wet);
void easydaw_ramp2(float *l, float *r, uint32_t n, float k, float step);
void easydaw_drive(float *x, uint32_t n, float d, float dd, float b, float db);
void easydaw_bass_amp(float *x, uint32_t n, float *state, const float *set, float *sums);
// CLAQUE, a bass's attack, folded and without its lows. state: its envelope, the lows.
void easydaw_bass_bite(float *x, uint32_t n, float *state, float folds, float level, float room, float keep);
void easydaw_overdrive(float *x, uint32_t n, float *state, const float *set, float *sums);
void easydaw_saturate_tube(float *x, float *lows, uint32_t n, float *state, const float *set, float *sums);
void easydaw_ring_put(const float *l, const float *r, uint32_t n, int16_t *ring, uint32_t at, uint32_t mask);
void easydaw_ring_bit(float *l, float *r, uint32_t n, const int16_t *ring, uint32_t mask, uint32_t from, int32_t way, float *io,
                      float len, float total, float edge, float wet, float dwet, float keep, float loud, float dloud);
float easydaw_edges(const float *l, const float *r, uint32_t n);
void easydaw_svf(float *x, uint32_t n, float *state, const float *glide, float k);
float easydaw_blur_dark(float *v, const float *in, uint32_t n, float low);
void easydaw_blur_pass(float *line, float *v, uint32_t n);
// Their energy, both together (0: silent): a branch-free look at a send (it was a loop that stopped at the first
// sample, a branch each: 4 % of the unit's time with nothing sent).
float easydaw_energy2(const float *a, const float *b, uint32_t n);
// The song's DELAI (WideEcho): a ping-pong that starts in the middle and widens at each repeat. Its mid and side
// lines (mask + 1 long), at: where it writes, d: the delay in frames (gliding by dstep), st: the darkenings in the
// loop (2), k: feedback, side growth, side seed, tone, wet. Returns where it writes next.
uint32_t easydaw_wide_echo(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t n, float *m,
                           float *s, uint32_t mask, uint32_t at, float d, float dstep, float *st, const float *k);
// To and from the two chips (chips.hpp), whole numbers at 24 kHz. Out, two sides: n pairs of frames summed, x g (g + step a frame on),
// held within +-2.0 of the chips' 1 << 22. In: n samples a side x k, brought to 48 kHz as easydaw_up2_add, added.
void easydaw_chip_give(int32_t *out, const float *l, const float *r, uint32_t n, float g, float step);
void easydaw_chip_take(float *ol, float *orr, const int32_t *in, uint32_t n, float k, float *was);
void easydaw_dub_colour(float *l, float *r, uint32_t n, float pole, float k, float *st);
void easydaw_chip_floats(float *l, float *r, const int32_t *in, uint32_t n, float k);
void easydaw_chip_give_mono(int32_t *out, const float *in, uint32_t n, float g);
void easydaw_chip_take_mono(float *out, const int32_t *in, uint32_t n, float k);
void easydaw_up2_add(float *ol, float *orr, const float *wl, const float *wr, uint32_t h, float *was);
void easydaw_low_cut(float *y, const float *x, uint32_t n, float *state, float g);
uint32_t easydaw_comb(float *x, uint32_t n, float *line, uint32_t mask, uint32_t at, uint32_t whole, float frac,
                      float *state, float step, float bstep);
uint32_t easydaw_comb_move(float *x, uint32_t n, float *line, uint32_t mask, uint32_t at, uint32_t whole, float frac,
                           float *state, float step, float bstep, uint32_t whole2, float frac2);

int easydaw_drum_sample(float *out, const float *d, uint32_t n, float *state, float step, float end, float inv_fade,
                        float fade, float velocity, float g);
// SYNTHESE's settings on a drum pad's own sound.
float easydaw_top(const float *x, uint32_t n);
void easydaw_read_ramp(float *out, const float *d, uint32_t n, float pos, float step, float gain, float dg);
float easydaw_knock_off(float *x, uint32_t n, float k, float click, float keep);
uint32_t easydaw_knock(float *x, uint32_t n, float *state, float click, float level, float keep, uint32_t seed);
void easydaw_choke(float *x, uint32_t n, float *lp, float low, float dlow, float high, float dhigh);
void easydaw_unhiss(float *x, uint32_t n, float *lp, float down);
uint32_t easydaw_hit_breath(float *x, uint32_t n, float *lp, float gain, float dg, uint32_t seed);
void easydaw_brighten(float *x, uint32_t n, float *state, float amount, float level, float push, float *sums);
void easydaw_alike_sums(const float *x, const float *y, uint32_t n, float *sums);
// LOFI's tape (Groove::tape): the line read at a delay going from d by dd a frame, the input written through the curve,
// the hiss (returns its seed). r: null on a mono track.
void easydaw_tape_read(const float *line, uint32_t mask, uint32_t write, float *out, uint32_t n, float d, float dd);
void easydaw_tape_write(float *line, uint32_t mask, uint32_t write, const float *in, uint32_t n, float drive, float makeup);
uint32_t easydaw_tape_hiss(float *l, float *r, uint32_t n, uint32_t seed, float level);
// One-pole low-passes, y += a (x - y), four samples a turn (Enaga's own takes one at a time): x in place, or in to out.
void easydaw_one_pole(float *x, uint32_t n, float *y, float a);
void easydaw_one_pole_to(const float *in, float *out, uint32_t n, float *y, float a);

// What runs at every job, whatever plays: the microphone's sides as one, its rumble cut (z: its memories), the furthest from 0; the
// input's words into frames; left and right into frames, soft clipped.
void easydaw_mono_in(const float *in, float *one, uint32_t n);
void easydaw_rumble(float *x, uint32_t n, float *z);
float easydaw_furthest(const float *x, uint32_t n);
void easydaw_mic_words(const int32_t *x, float *out, uint32_t n, int32_t l, int32_t r, float scale);
void easydaw_sound_out(const float *left, const float *right, float *out, uint32_t n);

#ifdef __cplusplus
}
#endif
