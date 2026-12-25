#include "keys.hpp"
#include "loops.h"
#include "temp.hpp"

#include "fast.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

constexpr float kRate = float(ENAGA_SAMPLE_RATE);

float keep(float seconds) { return exp(-1.0f / (seconds * kRate)); }
float max_of(float a, float b) { return a > b ? a : b; }
float min_of(float a, float b) { return a < b ? a : b; }
// 2 cos(w), w in turns, by its half angle's sine: right for the low notes too (sin_turns(w + 0.25)'s tiny error, near the
// top of the sine, made a resonator 18 cents flat at C3, 85 at C2).
float two_cos(float turns) { const float s = sin_turns(0.5f * turns); return 2.0f - 4.0f * s * s; }

// BRILLANT and DURETE (0.1 to 8, more together) for a model that takes `top` at most: as it is up to three
// quarters of the way to top (in octaves), then closer and closer to it, there at 8: the whole course is heard (cut at top, its last sixth did nothing).
EASYDAW_STEP_CODE float up_to(float bright, float top) {
    const float x = log2(max_of(bright, 0.1f)), most = log2(top), knee = 0.75f * most, over = x - knee;
    if (over <= 0.0f) return max_of(bright, 0.1f);
    return exp2(knee + over / (1.0f + over * (1.0f / (most - knee) - 1.0f / (3.0f - knee))));
}

}  // namespace

// ---- pad ----

// The attack ahead, the held sound behind (simon: every pad and wind stayed at one level): the note's level starts 3 dB
// over and settles 2.5 dB under in a fifth of a second, on the way out (the breath itself is left alone: the tubes keep their tone).
// A slow ATTAQUE swells: less and less of it, none past a second.
EASYDAW_STEP_CODE void Punch::start(float attack_s, float more) {
    const float k = clamp(1.25f - 1.25f * attack_s, 0.0f, 1.0f);
    top_ = (1.0f + 0.4f * k) * more, held_ = (1.0f - 0.25f * k) * (more > 1.0f ? 1.15f : 1.0f);
    rise_ = uint32_t(attack_s * float(ENAGA_SAMPLE_RATE));
}

static inline float part_of(float x) { return x * (1.0f - x * (0.5f - x * (1.0f / 6.0f))); }   // 1 - exp(-x), x small

// n frames on (at 48 kHz): up while the attack lasts (7 ms), then down (a fifth of a second), whatever the blocks' size.
float Punch::run(uint32_t n) {
    if (now_ < 0.0f) now_ = top_;                      // (from silence: there at once)
    const uint32_t up = n < rise_ ? n : rise_;
    if (up > 0) now_ += (top_ - now_) * part_of(float(up) * 0.00312f), rise_ -= up;
    if (n > up) now_ += (held_ - now_) * part_of(float(n - up) * 0.000114f);
    return now_;
}

EASYDAW_STEP_CODE void PadVoice::start(float hz, float velocity, int32_t gate, float filter, float length, float attack,
                     float release, bool chip) {
    chip_ = chip;
    dt_ = hz / kRate;
    velocity_ = velocity;
    gate_ = gate;
    length = clamp(length, 0.2f, 2.0f);
    attack_step_ = 1.0f / (max_of(0.15f * length * clamp(attack, 0.02f, 27.0f), 0.004f) * kRate);   // (4 ms at least: no click when played again)
    release_keep_ = keep(max_of(0.5f * length * clamp(release, 0.1f, 16.0f), 0.008f));
    cutoff_ = 200.0f * exp2(6.0f * clamp(filter, 0.0f, 1.0f));   // 200 Hz to 12.8 kHz
    breath_ = breath_next_;
    punch_.start(1.0f / (attack_step_ * kRate));
    if (stage_ == kIdle) phase_a_ = 0.0f, phase_b_ = 0.37f;
    stage_ = kAttack;
}

void PadVoice::note_off() {
    if (chip_) chip_v_.note_off();
    if (stage_ != kIdle) stage_ = kRelease;
}

void PadVoice::hurry() {
    if (chip_) chip_v_.hurry();
    if (stage_ != kIdle) stage_ = kRelease, release_keep_ = keep(0.003f);
}

void WindVoice::hurry() {
    if (stage_ != kIdle) stage_ = kRelease, release_keep_ = keep(half() ? 0.0015f : 0.003f);
}

constexpr float kSwell = 0.35f, kDarker = 1.0f;       // VAGUE: how much the level swings, the brightness (octaves down)
constexpr float kVibrato = 0.0216f;                   // VIBRATO, at the end of its knob (37 cents)
inline float eased_in(float t) { t = clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }

__attribute__((noinline)) void Partials::run(float *x, uint32_t n, float dt) {
    if (want == 0.0f && now == 0.0f) return;
    if (now == 0.0f) { for (float &v : at) v = 0.0f; gain = 1.0f; }
    const float level_was = sqrt(2.0f * at[2] + 1e-10f);
    const float was = now;
    now += (want - now) * 0.1f;
    if (now - want < 0.002f && now - want > -0.002f) now = want;
    // The lowest harmonic alone (two low-passes half an octave over it), its level, then its harmonics from it.
    const auto share = [](float p, float *w) { w[0] = 1.5f * p, w[1] = 1.2f * p * p, w[2] = 0.7f * p * p, w[3] = 0.55f * p * p * p; };
    float w[4], to[4], low[ENAGA_BLOCK_FRAMES];
    share(was, w), share(now, to);
    const float inv = 1.0f / float(n), k = min_of(9.42f * dt, 0.5f), slow = min_of(0.25f * dt * float(n), 0.3f), before = easydaw_energy(x, n) * inv;
    for (int i = 0; i < 4; i++) to[i] = (to[i] - w[i]) * inv;
    easydaw_one_pole_to(x, low, n, &at[0], k);
    easydaw_one_pole(low, n, &at[1], k);
    at[2] += slow * (easydaw_energy(low, n) * inv - at[2]);
    const float level = sqrt(2.0f * at[2] + 1e-10f);
    easydaw_partials(x, low, n, &at[3], w, to, 1.0f / level_was, level_was, (level - level_was) * inv);   // (loops.ti.c)
    // As loud as without: the note's lowest harmonic steps back as the others come up.
    at[4] += slow * (before - at[4]), at[5] += slow * (easydaw_energy(x, n) * inv - at[5]);
    const float to_gain = now == 0.0f ? 1.0f : at[5] > 1e-12f ? min_of(sqrt(at[4] / at[5]), 1.5f) : gain;
    easydaw_ramp(x, n, gain, (to_gain - gain) * inv);
    gain = to_gain;
}

// A block at a time through Enaga's oscillators and filter: two sines a little apart, the octave above and a soft
// twelfth (the strings are the saws), a low-pass, then the envelope.
void PadVoice::render_body(float *out, uint32_t frames) {
    if (stage_ == kIdle) return;
    // VAGUE: the level and the brightness swell and sink together, 3 to 6 Hz (simon: the pitch is VIBRATO's alone).
    lfo_ = wrap(lfo_ + float(frames) * (3.0f + 3.0f * wobble_) * wobble_rate_ / kRate);
    const float swing = wobble_ * sin_turns(lfo_);
    const float g = tan_pi(clamp(wobble_ > 0.0f ? cutoff_ * exp2(-kDarker * (wobble_ - swing)) : cutoff_, 20.0f, 18000.0f) / kRate), k = 2.0f - 2.0f * 0.2f;
    enaga_svf_coefficients coef;
    coef.a1 = 1.0f / (1.0f + g * (g + k)), coef.a2 = g * coef.a1, coef.a3 = g * coef.a2, coef.k = k;
    const float bend = pitch_;                         // PITCH
    const float da = clamp(dt_ * 1.004f * bend, 0.0f, 0.16f), db = clamp(dt_ * 0.996f * bend, 0.0f, 0.16f);   // about 7 cents apart
    const float dc = clamp(dt_ * bend, 0.0f, 0.16f);   // (8B NAPPE: its third, in the middle)
    // The level glides across the block to this one: played again harder or softer while it sounds (played fast),
    // or VAGUE's swing, it jumped at the block's start, a click each time (simon: NAPPE played fast).
    const float level = 0.16f * velocity_ * (1.0f + kSwell * swing) * punch_.run(frames);
    float lv = level_ >= 0.0f ? level_ : level;
    const float dl = (level - lv) / float(frames);
    enaga_svf filter = {ic1_, ic2_};
    float amp = amp_;
    uint32_t done = 0;
    while (done < frames && stage_ != kIdle) {
        uint32_t n = frames - done;
        if (n > ENAGA_BLOCK_FRAMES) n = ENAGA_BLOCK_FRAMES;
        bool closing = false;
        if (gate_ > 0) {                       // its time held ends in this block: up to there, then let go
            if (uint32_t(gate_) <= n) n = uint32_t(gate_), closing = true;
            gate_ -= int32_t(n);
        }
        float x[ENAGA_BLOCK_FRAMES] = {};
        const float pa = wrap(phase_a_ + float(done) * da), pb = wrap(phase_b_ + float(done) * db);
        if (chip_) {                           // 8B NAPPE: three generators a little apart (a quarter pulse, an eighth one, a
            // triangle between them), plain (no band limiting), in 16 steps; the low-pass after softens it (simon)
            const float pc = wrap(phase_c_ + float(done) * dc);
            float q[3] = {pa, pb, pc};
            easydaw_chip_pad(x, n, q, da, db, dc);   // (loops.ti.c)
        } else {
        easydaw_pad_sines(x, n, pa, pb, da, db);   // (loops.ti.c: the four sines in one loop)
        }
        if (breath_ > 0.0f) {                  // SOUFFLE: air (noise less its lows), shaped by the filter below
            const float air = 0.45f * breath_ * (1.0f / float(1 << 23));
            easydaw_breath(x, n, &air_lp_, &air_seed_, air);   // (loops.ti.c)
        }
        enaga_svf_process(&filter, &coef, ENAGA_SVF_LOW, x, x, int(n));
        partials_.run(x, n, dt_ * bend);
        // The envelope, the same all through this part: rising (to 1), held, or falling.
        const float mul = stage_ == kRelease ? release_keep_ : 1.0f, add = stage_ == kAttack ? attack_step_ : 0.0f;
        float *const o_out = out + done;
        float env[2] = {amp, lv};
        easydaw_envelope(x, n, env, mul, add, dl);     // (loops.ti.c)
        amp = env[0], lv = env[1];
        if (chip_) dac_.run(x, n);             // 8 BITS: the voice through its own 8-bit converter (volume included)
        enaga_add(o_out, x, int(n));
        done += n;
        if (stage_ == kAttack && amp >= 1.0f) stage_ = kHold;
        if (closing && stage_ != kRelease) stage_ = kRelease;
        if (stage_ == kRelease && amp < 1e-4f) amp = 0.0f, stage_ = kIdle;
    }
    ic1_ = filter.s1, ic2_ = filter.s2, amp_ = amp;
    level_ = stage_ == kIdle ? -1.0f : lv;
    if (stage_ == kIdle) punch_.stop();
    phase_a_ = wrap(phase_a_ + float(done) * da);
    phase_b_ = wrap(phase_b_ + float(done) * db);
    phase_c_ = wrap(phase_c_ + float(done) * dc);
}

// ---- piano ----

// METAL (simon: start from a metal, ringing bar, reach the bell and odd sounds with the knobs): seven modes whose
// places, levels and rings slide along INHARMONIE through four real shapes: a tuned metal BAR (a vibraphone's 1 : 4 : 10),
// a TUBE (a tubular bell: a free bar's modes 2 to 6 around its strike note), a BELL (hum, prime, tierce, nominal...), then a
// PLATE no foundry tunes. DURETE and MARTEAU: the mallet, felt to steel (which modes it can wake, by their own frequency).
// Its modes' powers add up to the same whatever the shape and the mallet: the knobs change the tone, not the level.
EASYDAW_STEP_CODE void PianoVoice::metal(float hz, float velocity, float length, float bright) {
    constexpr int kModes = kResonators - 1;
    res_level_[kModes] = 0.0f;                         // (the PIANO's case: none here)
    static constexpr float kPlace[4][kModes] = {{1.0f, 1.0016f, 2.0f, 4.0f, 4.012f, 10.0f, 0.5f},
                                                     {1.0f, 1.21f, 2.0f, 2.99f, 4.17f, 5.54f, 0.617f},
                                                     {1.0f, 1.19f, 2.0f, 2.005f, 3.0f, 4.1f, 0.5f},
                                                     {1.0f, 1.34f, 1.87f, 2.81f, 3.93f, 5.37f, 0.41f}};
    static constexpr float kLoud[4][kModes] = {{1.0f, 0.45f, 0.05f, 0.75f, 0.3f, 0.9f, 0.0f},
                                                    {0.7f, 0.1f, 1.0f, 0.85f, 0.8f, 0.7f, 0.12f},
                                                    {0.8f, 0.55f, 0.75f, 0.45f, 0.6f, 0.6f, 0.5f},
                                                    {0.8f, 0.7f, 0.75f, 0.8f, 0.8f, 0.8f, 0.5f}};
    static constexpr float kRing[4][kModes] = {{1.0f, 0.9f, 0.6f, 0.45f, 0.45f, 0.2f, 1.0f},
                                                    {1.3f, 0.9f, 1.0f, 0.75f, 0.5f, 0.3f, 1.2f},
                                                    {0.8f, 0.9f, 0.5f, 0.5f, 0.3f, 0.2f, 1.6f},
                                                    {1.0f, 0.9f, 0.9f, 0.8f, 0.7f, 0.6f, 1.2f}};
    const float at = 3.0f * clamp(inharmonic_, 0.0f, 1.0f);
    const int s = at < 1.0f ? 0 : at < 2.0f ? 1 : 2;
    const float f = at - float(s);
    const float ring = clamp(length, 0.05f, 16.0f) * 1.5f * clamp(330.0f / hz, 0.35f, 1.6f);
    const float open = 1.0f / (1000.0f * (0.4f + velocity) * bright * sqrt(bright));   // 1 / the mallet's corner (Hz): DURETE (MARTEAU: the knock alone, below)
    decay_keep_ = keep(30.0f);                         // (the modes fade on their own)
    release_keep_ = keep(clamp(0.7f * length, 0.05f, 4.0f));   // let go, metal rings on (RELACHE, DECLIN: longer)
    float level[kModes], power = 0.0f;
    for (int n = 0; n < kModes; n++) {
        const float ratio = kPlace[s][n] + (kPlace[s + 1][n] - kPlace[s][n]) * f, turns = dt_ * ratio, high = hz * ratio * open;
        level[n] = turns < 0.45f ? (kLoud[s][n] + (kLoud[s + 1][n] - kLoud[s][n]) * f) / (1.0f + high * high) : 0.0f;
        power += level[n] * level[n];
        const float r = turns < 0.45f ? keep(ring * (kRing[s][n] + (kRing[s + 1][n] - kRing[s][n]) * f) / (1.0f + 3.0f * damp_ * ratio + (ratio > 1.0f ? 0.35f * body_ * (ratio - 1.0f) : 0.0f))) : 0.0f;   // AMORTI; CORPS: wood, its upper modes short
        res_turns_[n] = turns, res_r_[n] = r;
        res_a_[n] = r * two_cos(turns);
        res_b_[n] = r * r;
        float fall = r;
        for (int q = 0; q < 6; q++) fall *= fall;
        res_block_[n] = fall;
    }
    const float even = power > 1e-9f ? 1.0f / sqrt(power) : 0.0f;
    for (int n = 0; n < kModes; n++) {
        const float l = level[n] * even;
        res_y2_[n] = 0.0f;
        res_y1_[n] = l * res_r_[n] * sin_turns(res_turns_[n]);
        res_level_[n] = l;
    }
    hammer_ = 0.05f * velocity * (bright + 130.0f * hard_ * hard_ + 15.0f * hard_);   // the mallet's own knock (MARTEAU: simon, it did as DURETE)
    hammer_lp_ = 0.0f;
}

// CYMBALUM: a mallet strikes a course of strings (two here, a hair apart: they beat, then ring on), at 24 kHz. Each is a loop as
// long as its note, tuned by an all-pass (no highs lost to the tuning) and darkened a little each turn; the mallet's blow goes
// in at both ends of the string, one the other's reflection: the place struck takes out the partials that have a node there.
//   DURETE: the mallet, from cotton to bare wood (a blow of 2 ms down to 0.1); MARTEAU: where it falls, a quarter of the
//   string as made (round), to its very end by the bridge (thin, nasal); INHARMONIE: the course out of tune, up to half a semitone;
//   AMORTI: felt on the strings; BRILLANT: the steel's own highs, and a little of the mallet.
EASYDAW_STEP_CODE void PianoVoice::course(float hz, float velocity, float length, float bright) {
    constexpr float kHalf = 0.5f * kRate;
    constexpr int kEach = kString / 2;
    decay_keep_ = keep(30.0f);                         // (the strings fade on their own)
    release_keep_ = keep(clamp(1.6f * length, 0.05f, 5.0f));   // let go: it rings on a little (RELACHE)
    constexpr float kUnit = 1.0f / 2147483648.0f;
    seed_ = seed_ * 1664525u + 1013904223u;
    const float touch = float(int32_t(seed_)) * kUnit;   // never twice the same: a little nearer, a little harder
    const float dark = clamp(0.03f / (bright * sqrt(bright)) + 0.2f * damp_, 0.004f, 0.46f);   // the loop's one zero: its share
    const float ring = clamp(length, 0.05f, 16.0f) * 14.0f * clamp(sqrt(262.0f / hz), 0.5f, 1.6f) / (1.0f + 9.0f * damp_ * damp_ + 5.0f * damp_);
    const float apart = 0.0011f + 0.028f * inharmonic_ * inharmonic_;
    const float period = kHalf / hz, blow_s = 0.00055f * exp2(-2.6f * mallet_ - 0.8f * log2(bright)) * (1.5f - 0.7f * velocity) * (1.0f + 0.1f * touch);
    float wide = blow_s * kHalf;
    wide = clamp(wide, 2.0f, 0.55f * period < 2.0f ? 2.0f : 0.55f * period);
    const int w = int(wide) + 1;
    const float place = clamp(0.23f - 0.2f * hard_ + 0.01f * touch * (1.0f - 0.7f * hard_), 0.02f, 0.5f);
    float power = 1e-9f;
    for (int q = 0; q < 2; q++) {
        const float turn = clamp(period * (q ? 1.0f + apart : 1.0f - apart), 6.0f, float(kEach - 4)) - dark;
        int whole = int(turn - 0.3f);
        const float f = turn - float(whole);           // 0.3 to 1.3: where an all-pass is well behaved
        course_len_[q] = whole, course_ap_[q] = (1.0f - f) / (1.0f + f);
        course_gain_[q] = exp(-6.9f * period / ((q ? ring : 0.6f * ring) * kHalf));   // (one rings longer: a quick fall, then a long one)
        course_x_[q] = course_y_[q] = course_d_[q] = 0.0f;
        float *const d = string_ + q * kEach;
        for (int j = 0; j < whole; j++) d[j] = 0.0f;
        const int from = int(place * float(whole));
        for (int j = 0; j < w && j < whole; j++) {
            const float up = 0.5f - 0.5f * cos_turns((float(j) + 0.5f) / wide > 1.0f ? 1.0f : (float(j) + 0.5f) / wide);
            d[j] += up;
            const int to = j + from < whole ? j + from : j + from - whole;
            d[to] -= up;
        }
        for (int j = 0; j < whole; j++) power += d[j] * d[j];
    }
    course_at_ = 0, course_still_ = 0;
    const float even = 0.5f * (1.0f + 0.3f * mallet_ + 0.1f * hard_) / sqrt(power / (2.0f * period));   // as loud whatever the mallet and the place
    enaga_scale(string_, course_len_[0], even), enaga_scale(string_ + kEach, course_len_[1], even);
    course_dark_ = dark;
    lp_coef_ = 1.0f;                                   // (its highs are the string's)
    hammer_ = 0.03f * velocity * (1.0f + 6.0f * mallet_ * mallet_), hammer_lp_ = 0.0f;
}

namespace {
// The PIANO's strings, measured on a real grand, note by note (C1 to C7, an octave a row): each partial's level at the hit (dB) and
// how fast it dies (dB a second).
constexpr float kGrandLevel[7][13] = {
    {-25.0f, -6.0f, -6.0f, -13.0f, -12.0f, -11.0f, -11.0f, -20.0f, -21.0f, -15.0f, -16.0f, -17.0f, -17.0f},
    {-13.0f, -6.0f, -10.0f, -14.0f, -14.0f, -14.0f, -16.0f, -27.0f, -20.0f, -16.0f, -17.0f, -21.0f, -20.0f},
    {-7.0f, -8.0f, -9.0f, -13.0f, -17.0f, -19.0f, -18.0f, -26.0f, -20.0f, -20.0f, -22.0f, -21.0f, -27.0f},
    {-4.0f, -8.0f, -12.0f, -15.0f, -18.0f, -21.0f, -20.0f, -28.0f, -24.0f, -28.0f, -31.0f, -28.0f, -32.0f},
    {-2.0f, -11.0f, -14.0f, -20.0f, -25.0f, -26.0f, -29.0f, -35.0f, -42.0f, -42.0f, -46.0f, -46.0f, -43.0f},
    {-0.0f, -17.0f, -25.0f, -30.0f, -39.0f, -41.0f, -45.0f, -45.0f, -50.0f, -62.0f, -75.0f, -75.0f, -75.0f},
    {-0.0f, -24.0f, -39.0f, -45.0f, -60.0f, -75.0f, -75.0f, -75.0f, -75.0f, -75.0f, -75.0f, -75.0f, -75.0f}};
constexpr float kGrandFall[7][13] = {
    {2.9f, 4.0f, 3.7f, 2.1f, 3.3f, 2.8f, 6.8f, 3.8f, 7.8f, 4.7f, 2.6f, 5.2f, 4.5f},
    {2.6f, 3.4f, 3.2f, 3.6f, 4.5f, 4.0f, 5.0f, 4.1f, 4.6f, 5.9f, 3.7f, 4.0f, 4.3f},
    {4.1f, 4.1f, 4.6f, 5.9f, 6.6f, 5.1f, 5.1f, 6.5f, 6.7f, 7.4f, 6.1f, 6.9f, 6.6f},
    {4.9f, 5.8f, 6.4f, 7.5f, 8.0f, 7.0f, 8.0f, 11.9f, 12.4f, 12.4f, 11.3f, 14.8f, 16.1f},
    {6.1f, 8.9f, 11.8f, 14.2f, 16.5f, 20.3f, 21.4f, 27.7f, 27.7f, 32.5f, 47.5f, 53.9f, 50.6f},
    {11.0f, 17.4f, 31.4f, 46.0f, 54.1f, 64.9f, 87.9f, 62.9f, 112.3f, 60.7f, 103.8f, 112.6f, 121.3f},
    {23.0f, 54.2f, 116.3f, 212.7f, 250.0f, 250.0f, 250.0f, 250.0f, 250.0f, 250.0f, 250.0f, 250.0f, 250.0f}};
// The whole's level along the keys (dB), and in all.
constexpr float kGrandLoud = 0.84f;
constexpr float kGrandEven[7] = {5.1f, 5.3f, 4.6f, 3.7f, 2.3f, 1.5f, 2.0f};
}  // namespace

EASYDAW_STEP_CODE void PianoVoice::start(float hz, float velocity, int32_t gate, float filter, float length, float bright, int model) {
    // Each: the modulator's ratio, the tine's, how long it rings (times), the bark (times), how fast they fade.
    // kind 1: an acoustic piano (partials, two strings, the hammer); 8: a cymbalum (two strings struck).
    struct Model { float ratio, tine_ratio, length, bark, index_s, floor, tine, tine_s; int kind; };
    static constexpr Model kModels[8] = {
        {1.0f, 14.0f, 1.0f, 1.0f, 0.35f, 0.25f, 0.0f, 0.025f, 1},     // an acoustic piano
        {1.0f, 14.0f, 1.2f, 1.0f, 0.9f, 0.035f, 0.14f, 0.014f, 0},    // the Rhodes: nearly a sine, its bark only when hit hard (a real 1976 one)
        {1.0f, 1.0f, 1.0f, 1.0f, 0.1f, 0.0f, 0.0f, 0.01f, 8},         // a cymbalum: a course of strings struck by a mallet (course())
        {1.0f, 1.0f, 1.8f, 1.0f, 0.35f, 0.25f, 0.0f, 0.025f, 6},      // METAL: struck metal (metal()), long
        {1.0f, 1.0f, 0.5f, 0.5f, 0.05f, 0.0f, 0.0f, 0.05f, 6},        // a marimba: a wooden bar's modes, short
        {1.0f, 1.0f, 0.9f, 0.15f, 0.2f, 0.0f, 0.0f, 0.12f, 6},        // a kalimba: a steel tine's modes
        {1.0f, 1.0f, 1.0f, 1.0f, 0.1f, 0.0f, 0.0f, 0.01f, 5},         // a guitar: a plucked string in a wooden body
        {1.0f, 1.0f, 0.45f, 1.0f, 0.1f, 0.0f, 0.0f, 0.01f, 3},        // 8B PIANO: a pulse, short, through a resonant sweep
    };
    if (model == 7 && chip_set_ != nullptr) {          // 8B PIANO: the 8 BITS voice (chip.hpp)
        if (kind_ != 7) amp_ = 0.0f, attack_ = false, offset_ = last_ = 0.0f, half_ = half_owed_ = false, half_last_ = 0.0f;
        kind_ = 7, released_ = false;
        chip_v_.start(chip_set_, hz, velocity, gate);
        return;
    }
    if (kind_ == 7) chip_v_.hurry();
    const Model &m = kModels[model >= 0 && model < 8 ? model : 0];
    static constexpr float kGains[8] = {1.0f, 1.15f, 1.0f, 0.75f, 0.7f, 0.6f, 1.8f, 1.0f};   // (simon; GUITARE: up to the PIANO's peak, its ringing was far under)
    kind_ = m.kind;
    gain_ = kGains[model >= 0 && model < 8 ? model : 0];
    ratio_ = m.ratio * (1.0f + 0.35f * inharmonic_);   // (BRUIT's FM: deeper, on the note's own ratio: harmonic)
    attack_step_ = 1.0f / ((0.002f + 0.2f * onset_ * onset_) * kRate);
    tine_ratio_ = m.tine_ratio;
    length = clamp(length, 0.07f, 9.0f) * m.length;   // (DECLIN reaches every model: the clamp before the model's own)
    index_s_ = m.index_s * (1.0f - 0.7f * damp_);     // AMORTI: the bark and the tine gone sooner
    index_floor_ = m.floor + 2.5f * fm_;              // BRUIT's FM: it stays, not only in the hit
    tine_s_ = m.tine_s * (1.0f - 0.7f * damp_);
    index_keep_ = keep(index_s_);
    tine_keep_ = keep(tine_s_);
    // Let go: RELACHE and DECLIN say how long it still rings, a hand on the strings (20 ms) to nobody touching them (5 s).
    // (It was 0.12 s wherever they stood: a short note stopped dead whatever the setting, simon.)
    static constexpr float kLetGo[8] = {0.12f, 0.12f, 0.0f, 0.0f, 0.12f, 0.2f, 0.3f, 0.12f};
    const float loose = length / m.length * (1.0f / 0.4f);   // (1 as made)
    release_keep_ = keep(clamp(kLetGo[model >= 0 && model < 8 ? model : 0] * loose * loose, 0.02f, 5.0f));
    dt_ = hz / kRate;
    velocity_ = velocity;
    gate_ = gate;
    released_ = false;
    attack_ = true;
    offset_ = amp_ > 1e-4f ? last_ : 0.0f;   // still sounding: from where it was, not from a jump
    dac_ = ChipDac();                        // (8 BITS: the converter afresh, the old sound carried by offset_)
    amp_ = 0.0f;
    lp_ = 0.0f;
    // Low notes ring longer, as on the real thing.
    decay_keep_ = keep(clamp(length, 0.05f, 16.0f) * 2.2f * clamp(220.0f / hz, 0.4f, 2.0f));
    index_ = (m.kind == 0 ? 0.05f + 0.42f * velocity * velocity * velocity : 0.4f + 1.6f * velocity * velocity) * up_to(bright, 4.0f) * m.bark * (1.0f + 2.0f * hard_) + 6.0f * fm_;   // the bark (MARTEAU: harder)
    tine_ = m.tine * velocity * velocity * (1.0f + 2.0f * hard_);
    lp_coef_ = 1.0f - exp(-6.2831853f * 300.0f * exp2(6.0f * clamp(filter, 0.0f, 1.0f)) / kRate);
    // BRILLANT under its middle, on the models that have few highs to lose (RHODES, METAL, MARIMBA, KALIMBA, GUITARE; simon: it did
    // nothing there): the tine softer, and the low-pass comes down, to the note itself at the end; as loud.
    if (bright < 1.0f && (m.kind == 0 || m.kind == 5 || m.kind == 6)) {
        const float x = min_of(-0.3333f * log2(max_of(bright, 0.125f)), 1.0f);
        tine_ *= 1.0f - 0.8f * x;
        lp_coef_ = min_of(lp_coef_, 1.0f - exp(-6.2831853f * hz * exp2(5.0f - 5.0f * x) / kRate));
        gain_ *= 1.0f + 0.35f * x * x;
    }
    phase_ = mod_phase_ = tine_phase_ = 0.0f;
    blip_ = kind_ == 4 ? uint32_t(0.035f * kRate) : 0;
    chip_bright_ = clamp(bright, 0.1f, 4.0f) * (1.0f + hard_);
    chip_env_ = 1.0f, chip_s1_ = chip_s2_ = 0.0f;     // 8B PIANO: the sweep from the top (the old note carried by offset_)
    chip_cut_ = clamp(2.0f * hz, 60.0f, 8000.0f);     // (where it settles: twice the note, so the pitch stays)
    // CORPS: a wooden body under the sound (the guitar's own box made bigger; the others a soundboard, around 180 Hz).
    body_mix_ = body_;
    if (kind_ != 5 && body_ > 0.0f) {
        const float r = exp(-3.14159f * 90.0f / kRate), w = 180.0f / kRate;
        body_a1_ = 2.0f * r * cos_turns(w), body_a2_ = r * r;
        body_in_ = 1.0f - r;
    }
    bow_ = kind_ == 5 && hard_ > 0.6f ? (hard_ - 0.6f) * 2.5f : 0.0f;   // GUITARE: the bow, past 0.6
    if (kind_ == 5) gain_ *= clamp(0.65f + 0.35f * hz * (1.0f / 262.0f), 0.7f, 1.6f);   // (the high strings as loud as the low ones)
    if (kind_ == 1) {                                  // the partials, their strings a hair apart, and the wood
        // Its partials as a real grand's at that place of the keyboard (kGrand...), through a felt hammer: soft, it lets little
        // over 1 kHz pass; harder, it opens (simon's piano records: dark, 40 dB down at 3 kHz). Each partial falls quickly at
        // first, then rings on its three strings, less than a cent apart: a slow beat. res_: the first four partials' long ring,
        // two strings each. high_: the quick fall of the first eight; the ring of 5 to 8, then 9 to 12; 13 to 16 (the low
        // notes), then the case struck through the keys (four short thumps).
        const float at = clamp(log2(hz * (1.0f / 32.703f)), 0.0f, 5.999f);   // (octaves from C1)
        const int row = int(at);
        const float part = at - float(row);
        const auto along = [&](const float *low, const float *high) { return *low + part * (*high - *low); };
        const float ring = clamp(length, 0.05f, 16.0f) * (8.686f / 0.4f);
        const float hit = clamp(velocity * clamp(bright, 0.1f, 1.0f) + 0.5f * hard_, 0.0f, 2.0f);
        const float more = bright > 1.0f ? log2(bright) : 0.0f;
        // (BRILLANT past the middle, MARTEAU: dB an octave, more on the high notes, nearly pure as made)
        const float tilt = (1.0f + 0.5f * max_of(at - 3.5f, 0.0f)) * (9.0f * more / (more + 1.5f) + 8.0f * hard_);
        const float felt = 1.0f / ((570.0f + 0.43f * hz) * exp2(3.0f * (velocity - 0.6f)) / hz);          // (1 over the partial where the felt closes)
        const float set = 1.0f / ((570.0f + 0.43f * hz) * exp2(3.0f * (hit - 0.6f) + 0.8f * more) / hz);   // (with the settings)
        const auto passes = [](float u) { return 1.0f / (1.0f + u * u * u); };
        const float stiff = max_of(0.0001f, 0.00035f * exp2(1.64f * (at - 3.0f))) + 0.006f * inharmonic_ + 0.04f * fm_;   // (the short strings the stiffest)
        decay_keep_ = keep(30.0f);                         // (the partials fade on their own)
        attack_step_ = 1.0f / ((0.0035f + 0.007f * clamp(1.0f - velocity, 0.0f, 1.0f) + 0.2f * onset_ * onset_) * kRate);   // (soft: the felt stays longer)
        if (hz > 1300.0f) release_keep_ = keep(clamp(0.8f * loose * loose, 0.02f, 5.0f));   // (no dampers up there)
        const auto dice = [&]() { seed_ = seed_ * 1664525u + 1013904223u; return float(int32_t(seed_)) * (1.0f / 2147483648.0f); };   // (-1 to 1: no two hits the same)
        constexpr int kTop = 16;
        float loud[kTop], heard = 0.0f, own = 0.0f;
        for (int p = 0; p < kTop; p++) {
            const float k = float(p + 1), l2 = log2(k);
            const int q = p < 13 ? p : 12;
            const float plain = exp(0.1151293f * (along(&kGrandLevel[row][q], &kGrandLevel[row + 1][q]) - (p < 13 ? 0.0f : 6.0f * (l2 - 3.7004f))));
            const float w = min_of(0.3f + k * hz * (1.0f / 700.0f), 1.3f);   // (how much the ear counts it)
            const float one = plain * sqrt(passes(k * set)) * (tilt > 0.0f ? exp(0.1151293f * tilt * l2) : 1.0f), hand = plain * plain * passes(k * felt);
            own += w * hand, heard += w * one * one;
            loud[p] = one * (1.0f + 0.12f * dice());
        }
        // (the settings change its colour, not its loudness)
        const float even = kGrandLoud * exp(0.1151293f * along(&kGrandEven[row], &kGrandEven[row + 1])) * sqrt(sqrt(velocity)) * exp2((heard > own ? 0.42f : 0.5f) * log2(own / heard)) / sqrt(passes(felt));   // (the felt never softens the note itself)
        for (float &g : high_left_) g = 0.0f;
        for (int n = 0; n < kResonators + kHighs; n++) {
            static constexpr float kWood[4][3] = {{92.0f, 0.045f, 0.050f}, {143.0f, 0.035f, 0.039f}, {228.0f, 0.025f, 0.028f}, {371.0f, 0.016f, 0.019f}};   // Hz, s, level
            const int h = n - kResonators, wood = h - 20;
            const bool quick = h >= 0 && h < 8, pair = h < 0;
            const int p = pair ? n / 2 : quick ? h : h - 4;    // its partial
            float turns, level, lasts;
            if (wood >= 0) {
                turns = kWood[wood][0] / kRate, lasts = kWood[wood][1];
                level = kGrandLoud * kWood[wood][2] * velocity * sqrt(sqrt(velocity)) * (1.0f + hard_) * (1.0f - 0.8f * body_);   // (CORPS rings its own box)
            } else {
                const int q = p < 13 ? p : 12;
                const float k = float(p + 1), up = k * hz * (1.0f / 2500.0f);
                const float fall = max_of(along(&kGrandFall[row][q], &kGrandFall[row + 1][q]), 2.5f) * (1.0f + 0.25f * up * sqrt(sqrt(up))) * (1.0f + 3.0f * damp_ * float(p));   // AMORTI
                const float cents = (0.35f + 0.125f * (1.0f + dice())) * (at < 2.0f ? 1.4f : 1.0f);
                const float apart = quick ? 0.0f : pair && (n & 1) ? -0.8f * cents : cents;
                turns = dt_ * k * sqrt(1.0f + stiff * k * k) * (1.0f + 0.00057762f * apart);
                level = even * loud[p] * (quick ? 0.62f : pair ? (n & 1 ? 0.12f : 0.31f) : p < 8 ? 0.38f : 0.85f);
                lasts = ring / (quick ? 4.0f * fall + 14.0f * min_of(0.25f * at, 1.0f) : p < 8 ? 0.8f * fall : 1.8f * fall + 4.0f);
            }
            const float r = turns < 0.45f ? keep(lasts) : 0.0f;    // above Nyquist: none
            float fall = r;                                        // r to the 64th: a block's fall
            for (int s = 0; s < 6; s++) fall *= fall;
            const float a = r * two_cos(turns), y = level * r * sin_turns(turns);   // 2 r cos w; y(-1) = 0, y(0) = level r sin w
            level = r > 0.0f ? level : 0.0f;
            if (pair) {
                res_a_[n] = a, res_b_[n] = r * r, res_y1_[n] = y, res_y2_[n] = 0.0f;
                res_turns_[n] = turns, res_r_[n] = r, res_level_[n] = level, res_block_[n] = fall;
            } else {
                high_a_[h] = a, high_b_[h] = r * r, high_y1_[h] = y, high_y2_[h] = 0.0f;
                high_turns_[h] = turns, high_r_[h] = r;
                const int g = h / 8;                       // (its group of eight: how loud, how long)
                if (level > high_left_[g]) high_left_[g] = level;
                if (h % 8 == 0 || fall > high_block_[g]) high_block_[g] = fall;
            }
        }
        hammer_ = 0.16f * kGrandLoud * velocity * sqrt(sqrt(velocity)) * (1.0f + 3.0f * hard_);
        hammer_lp_ = 0.0f;
    }
    if (kind_ == 6 && model == 3) metal(hz, velocity, length, up_to(bright, 4.0f));   // METAL
    if (kind_ == 6 && model != 3) {                    // struck modes (MARIMBA's bar, KALIMBA's tine): the piano's resonators
        // Both measured on real ones. The MARIMBA: a bar of rosewood tuned 1, 4, 10, its upper modes gone at once and only there
        // when hit hard, over a tube that takes a moment to answer under the low notes, and dry up high. The KALIMBA: a steel
        // tine (1, 6.46, 17.6), pure and long, each tine with its own ping (some hardly any), on a wooden box (a thump).
        // INHARMONIE: the upper modes ring, a little further apart; BRUIT's FM: further still (a clang).
        const bool bar = model == 4;
        const float b = up_to(bright, 3.0f), hit = clamp(velocity * (0.6f + 0.4f * b) + 0.4f * hard_, 0.0f, 1.4f);
        const float own = min_of(velocity, 1.4f), more = clamp(40.0f * (hit - own), -16.0f, 12.0f);   // (the hand's force, then the settings' dB)
        const float up = log2(hz * (1.0f / 523.25f)), rings = length / (0.4f * m.length);
        const float tube = bar ? clamp(-0.4f * up, 0.0f, 0.5f) : 0.0f;                       // (how much of the low note comes late)
        static constexpr int8_t kPing[12] = {-7, -14, -24, -18, -11, -24, -16, -25, -14, -20, -15, -13};
        const float ping = float(kPing[int(12.0f * up + 1200.5f) % 12]) + 20.0f * (hit - 0.7f);
        const float place[kResonators] = {1.0f, bar ? 4.02f : 6.46f, bar ? 10.05f : 17.6f, bar ? 1.0f : 6.8f, bar ? 0.0f : 2.57f, 0.0f, 0.0f, bar ? 0.0f : 95.0f / hz};
        const float loud[kResonators] = {0.0f, bar ? min_of(-50.0f + 50.0f * own - 5.0f * up, -3.0f) + more : ping, bar ? min_of(-38.0f + 28.0f * own, -6.0f) + more : -38.0f + 20.0f * hit,
                                         0.0f, bar ? 0.0f : ping - 14.0f, 0.0f, 0.0f, -14.0f};   // dB
        const float falls[kResonators] = {bar ? 27.0f * max_of(exp2(up), 0.3f) : 11.0f * exp2(0.3f * up), bar ? 200.0f * exp2(1.35f * up) : 130.0f,
                                          bar ? 250.0f * exp2(0.5f * up) : 450.0f, 250.0f, 150.0f, 1.0f, 1.0f, 600.0f};   // dB a second
        float level[kResonators], power = 0.0f;
        for (int n = 0; n < kResonators; n++) {
            level[n] = place[n] > 0.0f ? exp(0.1151293f * loud[n]) : 0.0f;
            if (n == 3) level[n] = bar ? -tube : exp(0.1151293f * (ping - 14.0f));
            if (n == 4 && !bar) level[n] = 0.03f;
            if (n == 1 || n == 2) power += level[n] * level[n];
        }
        const float same = 1.0f / sqrt(1.0f + power);                                        // (a hard mallet: brighter, not louder)
        decay_keep_ = keep(30.0f);
        for (int n = 0; n < kResonators; n++) {
            const bool over = n == 1 || n == 2 || (!bar && (n == 3 || n == 4));
            const float turns = dt_ * place[n] * (over ? 1.0f + (0.04f * inharmonic_ + 0.25f * fm_) * float(n) : 1.0f);
            const float lasts = 8.686f / falls[n] * rings * (over ? (1.0f + 6.0f * inharmonic_) / (1.0f + 3.0f * damp_ * float(n)) : 1.0f);
            const float r = level[n] != 0.0f && turns < 0.45f ? keep(lasts) : 0.0f;
            res_a_[n] = r * two_cos(turns);
            res_turns_[n] = turns, res_r_[n] = r;
            res_b_[n] = r * r;
            res_y2_[n] = 0.0f;
            res_y1_[n] = same * level[n] * r * sin_turns(turns);
            res_level_[n] = r > 0.0f ? same * (level[n] < 0.0f ? -level[n] : level[n]) : 0.0f;
            float fall = r;
            for (int q = 0; q < 6; q++) fall *= fall;
            res_block_[n] = fall;
        }
        hammer_ = 0.12f * velocity * b * 0.6f * (1.0f + 3.0f * hard_);   // (a hard mallet's knock heard on each)
        hammer_lp_ = 0.0f;
    }
    if (kind_ == 8) course(hz, velocity, length, up_to(bright, 8.0f));   // CYMBALUM
    if (kind_ == 5) {                                  // the string: plucked (filtered noise), then it rings on its own
        decay_keep_ = keep(30.0f);
        const float b = up_to(bright, 2.95f);   // (its tone's ceiling)
        // Its tone each turn (BRILLANT, DURETE): darker loses the highs sooner. The one pole delays (1-c)/c of a sample.
        // The loop darkens it once a turn, so a high note, which turns more often, died at once: less a turn above C4.
        // (AMORTI: darker each turn. RELACHE, DECLIN: a string that rings on keeps its highs too.)
        const float long_on = clamp(0.25f * log2(max_of(length * 2.5f, 1.0f)), 0.0f, 0.8f);
        const float dull = clamp((0.32f + 0.22f * b) * (1.0f - 0.5f * damp_), 0.15f, 0.97f), base = dull + (0.97f - dull) * long_on;
        // What a turn takes from the highs, measured on a real one: every partial falls 10 to 40 dB a second, on any note, so
        // the loss a turn goes with the square of the note (it left the notes over C3 muffled at once).
        const float dark = clamp((247.0f / hz) * (247.0f / hz), 0.05f, 6.0f) * 0.09f * (1.0f - base) / (base * base);
        const float c = (sqrt(1.0f + 4.0f * dark) - 1.0f) / (2.0f * dark);   // ((1 - c) / c^2 = dark)
        const float period = clamp(kRate / hz, 8.0f, float(kString - 4)) - (1.0f - c) / c;
        string_len_ = int(period);
        string_frac_ = period - float(string_len_);
        string_tone_ = c;
        // How long it rings (DECLIN, RELACHE): low strings longer; to a thousandth in that time.
        const float ring = clamp(length, 0.05f, 16.0f) * 14.0f * clamp(sqrt(220.0f / hz), 0.85f, 1.5f);
        string_gain_ = exp(-6.9f * period / (ring * kRate));
        // The pluck: noise, softer when played soft; INHARMONIE plucks nearer the bridge (twangier: the pick's
        // place takes out the harmonics that have a node there). BRUIT's FM half: the amp driven (overdrive).
        // MARTEAU: the finger (as made), to a pick at 0.6 (brighter, nearer the bridge).
        const float pick_h = hard_ < 0.6f ? hard_ * (1.0f / 0.6f) : 1.0f;
        // Never twice the same (simon): the finger falls a little brighter or duller, a little nearer or further, each hit.
        constexpr float kUnit = 1.0f / 2147483648.0f;
        uint32_t live = seed_ * 1664525u + 1013904223u;
        const float touch = float(int32_t(live)) * kUnit;
        live = live * 1664525u + 1013904223u;
        const float place = 1.0f + 0.12f * float(int32_t(live)) * kUnit;
        const float soft = clamp((0.012f + 0.18f * velocity * velocity * b + 0.7f * pick_h) * (1.0f + 0.15f * touch), 0.03f, 1.0f);
        const float even = clamp(0.62f * exp2(0.3f * log2(hz * (1.0f / 130.0f))), 0.6f, 0.92f);   // (the box holds the low strings up: as loud all along)
        const int pick = int(float(string_len_) * (0.24f - 0.17f * inharmonic_ - 0.04f * pick_h) * place) + 1;
        bow_now_ = 0.0f;
        // GUITARE: the string pulled aside at that place, then let go: the same shape at each hit, with a little noise for
        // the finger (it was plain noise: its lowest partial came out at random, the same note up to 13 dB softer from one
        // hit to the next).
        constexpr float kPluck = 1.4f;
        uint32_t seed = live;
        const float share = float(pick) / float(string_len_);
        const float high = kPluck * (1.0f - share), low = -kPluck * share;
        const float rough = 0.16f * kPluck * kUnit;
        float lp = 0.0f, mean = 0.0f;
        for (int j = 0; j < string_len_; j++) {
            seed = seed * 1664525u + 1013904223u;
            live = live * 1664525u + 1013904223u;
            lp += soft * ((j < pick ? high : low) + rough * float(int32_t(seed)) - lp);
            // (the nail's own edge over the finger's round shape: the highs a real string has, falling on every note alike)
            const float edge = (j < pick ? high : low) + 0.35f * kUnit * float(int32_t(live));
            string_[(string_at_ + j) & (kString - 1)] = even * (lp + 0.45f * (edge - lp));
        }
        // Its mean taken away (a pluck that pushes the string to one side, kept forever by the loop: a silent offset the
        // box made into a boom under 100 Hz; the guitar seemed drowned by the bass, simon).
        for (int j = 0; j < string_len_; j++) mean += string_[(string_at_ + j) & (kString - 1)];
        mean /= float(string_len_ > 0 ? string_len_ : 1);
        for (int j = 0; j < string_len_; j++) string_[(string_at_ + j) & (kString - 1)] -= mean;
        string_[(string_at_ - 1) & (kString - 1)] = 0.0f;
        string_at_ = (string_at_ + string_len_) & (kString - 1);
        seed_ = live;
        string_lp_ = 0.0f;
        // The body: a wooden box ringing around 145 Hz (two poles).
        const float r = exp(-3.14159f * 95.0f / kRate), w = 145.0f / kRate;
        body_a1_ = 2.0f * r * cos_turns(w), body_a2_ = r * r;
        body_in_ = 1.0f - r;
        drive_ = fm_;
    }
    // RHODES (FM) and CYMBALUM worked out at 24 kHz, as the basses (half the work; they hold little above
    // 12 kHz), brought to 48 by render_add: their steps and fades made for one frame in two.
    const bool half = kind_ == 0 || kind_ == 8;
    if (half != half_) half_last_ = 0.0f, half_owed_ = false;
    half_ = half;
    if (half) {
        attack_step_ *= 2.0f, dt_ *= 2.0f;
        index_keep_ *= index_keep_, tine_keep_ *= tine_keep_, release_keep_ *= release_keep_, decay_keep_ *= decay_keep_;
        lp_coef_ = 1.0f - (1.0f - lp_coef_) * (1.0f - lp_coef_);
        if (gate_ > 0) gate_ = (gate_ + 1) / 2;
        if (tine_ratio_ * dt_ >= 0.45f) tine_ = 0.0f;  // (the tine past 12 kHz on the highest notes: left out, not folded back)
    }
}

void PianoVoice::note_off() {
    released_ = true;
    if (kind_ == 7) chip_v_.note_off();
}

void PianoVoice::hurry() {
    released_ = true;
    if (kind_ == 7) chip_v_.hurry();
    release_keep_ = keep(0.003f);
    if (half_) release_keep_ *= release_keep_;
}

// PIANO: its three other groups of eight resonators, each until its loudest is gone.
EASYDAW_SMALL_CODE void PianoVoice::highs(float *x, uint32_t frames) {
    for (int g = 0; g < kHighs / 8; g++) {
        if (high_left_[g] < 1e-4f) continue;
        high_left_[g] *= high_block_[g];
        const int at = 8 * g;
        float bent[8];
        const float *a = high_a_ + at;
        if (pitch_ != 1.0f) {                          // PITCH, as the others
            for (int k = 0; k < 8; k++) {
                const float w = high_turns_[at + k] * pitch_;
                bent[k] = high_r_[at + k] * two_cos(w < 0.45f ? w : 0.45f);
            }
            a = bent;
        }
        easydaw_resonators8(x, frames, a, high_b_ + at, high_y1_ + at, high_y2_ + at);   // (loops.ti.c)
    }
}

// The FM kinds at 24 kHz: their frames worked out in h, each then followed by the half way to the next (groove.cpp's
// up2); a range ending between the two owes its last frame to the next one.
void PianoVoice::render_add(float *out, uint32_t frames) {
    if (kind_ == 7) { chip_v_.render48(out, frames, pitch_); return; }
    if (!half_) { render_core(out, frames); return; }
    if (!active() && half_last_ == 0.0f && !half_owed_) return;
    for (; frames > ENAGA_BLOCK_FRAMES; frames -= ENAGA_BLOCK_FRAMES, out += ENAGA_BLOCK_FRAMES)
        render_add(out, ENAGA_BLOCK_FRAMES);
    if (frames == 0) return;
    uint32_t i = 0;
    float last = half_last_;
    if (half_owed_) out[0] += last, i = 1, half_owed_ = false;
    const uint32_t rest = frames - i, m = (rest + 1) / 2, pairs = rest / 2;
    float h[ENAGA_BLOCK_FRAMES / 2 + 1] = {}, w[ENAGA_BLOCK_FRAMES];
    if (m > 0) render_core(h, m);
    if (pairs > 0) {
        last = easydaw_up2_pairs(h, w, pairs, last);   // (loops.ti.c)
        enaga_add(out + i, w, int(2 * pairs));
    }
    if (rest & 1u) out[frames - 1] += 0.5f * (last + h[pairs]), last = h[pairs], half_owed_ = true;
    half_last_ = last - last == 0.0f ? last : 0.0f;
}

// Written for the unit's processor, in stages of short loops with the state in locals: the level, the sound
// (the partials, or the FM: its modulator and tine turned by rotation, one sine a sample), then the tone.
void PianoVoice::render_core(float *out, uint32_t frames) {
    for (; frames > ENAGA_BLOCK_FRAMES; frames -= ENAGA_BLOCK_FRAMES, out += ENAGA_BLOCK_FRAMES)
        render_core(out, ENAGA_BLOCK_FRAMES);           // (more than a block: a block at a time)
    if (!active()) return;
    float amp[ENAGA_BLOCK_FRAMES], x[ENAGA_BLOCK_FRAMES];
    // The level: 2 ms up, then fading (faster once let go).
    float a = amp_;
    bool attack = attack_, released = released_;
    for (uint32_t done = 0; done < frames;) {
        uint32_t n = frames - done;
        bool closing = false;
        if (gate_ > 0) {                               // its time held ends in this block: let go from there
            if (uint32_t(gate_) <= n) n = uint32_t(gate_) - 1, closing = true;
            gate_ = closing ? 0 : gate_ - int32_t(n);
        }
        float *const o = amp + done;
        if (attack) {
            a = easydaw_rise(o, n, a, attack_step_);   // (loops.ti.c)
            attack = a < 1.0f;
        } else {
            a = easydaw_fall(o, n, a, released ? release_keep_ : decay_keep_);
        }
        done += n;
        if (closing) released = true;
    }
    amp_ = a, attack_ = attack, released_ = released;
    if (kind_ == 1 || kind_ == 6) {                    // two strings a hair apart (or a bar's modes), and the hammer's knock
        enaga_clear(x, int(frames));
        // y(n+1) = a y(n) - b y(n-1), only those still heard, all in one loop (the processor works on them at once:
        // each waits only on its own last value; the missing ones ring at 0).
        static_assert(kResonators <= 8, "one pass of eight");
        float ra[8], rb[8], y1[8], y2[8];
        int count = 0;
        for (int k = 0; k < kResonators; k++) {
            if (res_level_[k] < 1e-4f) { ra[k] = rb[k] = y1[k] = y2[k] = 0.0f; continue; }
            res_level_[k] *= res_block_[k];
            ra[k] = res_a_[k], rb[k] = res_b_[k], y1[k] = res_y1_[k], y2[k] = res_y2_[k];
            if (pitch_ != 1.0f) {                      // PITCH: this block's tuning (its ring kept; past 0.45 held there)
                const float w = res_turns_[k] * pitch_;
                ra[k] = res_r_[k] * two_cos(w < 0.45f ? w : 0.45f);
            }
            count++;
        }
        for (int k = kResonators; k < 8; k++) ra[k] = rb[k] = y1[k] = y2[k] = 0.0f;
        // In loops.ti.c (TI's cl6x pipelines the eight side by side). What is heard each sample is the value before
        // the newest: 0.02 ms later, the same sound.
        if (count > 4) {
            easydaw_resonators8(x, frames, ra, rb, y1, y2);
        } else if (count > 0) {                        // (four or fewer: those packed into one loop of four)
            int live[4], m = 0;
            for (int k = 0; k < kResonators && m < 4; k++) if (res_level_[k] >= 1e-4f || ra[k] != 0.0f) live[m++] = k;
            for (int q = m; q < 4; q++) live[q] = 7;   // (a zero one)
            float pa[4], pb[4], p1[4], p2[4];
            for (int q = 0; q < 4; q++) pa[q] = ra[live[q]], pb[q] = rb[live[q]], p1[q] = y1[live[q]], p2[q] = y2[live[q]];
            easydaw_resonators4(x, frames, pa, pb, p1, p2);
            for (int q = 0; q < m; q++) y1[live[q]] = p1[q], y2[live[q]] = p2[q];
        }
        for (int k = 0; k < kResonators; k++)
            if (res_level_[k] >= 1e-4f) res_y1_[k] = y1[k], res_y2_[k] = y2[k];
        // Every partial rung out and the knock gone: the note is over, even held (a struck note doesn't sustain: no
        // silent voice left working, and its pad's light goes out with the sound).
        if (count == 0 && hammer_ <= 1e-5f && !attack_ && (kind_ == 6 || (high_left_[1] < 1e-4f && high_left_[2] < 1e-4f))) amp_ = 0.0f;
        if (kind_ == 1) highs(x, frames);
        if (hammer_ > 1e-5f) {                         // (the knock gone, after a twentieth of a second: no more noise)
            float hs[2] = {hammer_lp_, hammer_};
            easydaw_hammer(x, frames, hs, &seed_, kind_ == 1 ? 0.99826f : 0.995f);
            hammer_lp_ = hs[0], hammer_ = hs[1];
        }
        enaga_scale(x, int(frames), 1.1f);
    } else if (kind_ == 5) {                           // the guitar: the string turns, then its body
        float *const d = string_;
        constexpr int mask = kString - 1;
        int at = string_at_;
        // (PITCH: the string shorter or longer as bent)
        const float whole = pitch_ == 1.0f ? 0.0f : (float(string_len_) + string_frac_) / pitch_;
        const int len = pitch_ == 1.0f ? string_len_ : whole > float(kString - 2) ? kString - 2 : int(whole);
        const float f = pitch_ == 1.0f ? string_frac_ : whole - float(len), c = string_tone_;
        float lp = string_lp_;
        // MARTEAU past 0.6: a bow. While held it keeps pushing a sawtooth (a bowed string's own shape) into the string,
        // coming in over about a tenth of a second; the string loses little meanwhile (as loud as plucked, never louder).
        const float bow_to = released_ ? 0.0f : bow_;
        const float bow_from = bow_now_, bow_step = (bow_to - bow_from) * 0.2f / float(frames);
        bow_now_ = bow_from + (bow_to - bow_from) * 0.2f;
        const float g = bow_from > 0.0f || bow_to > 0.0f ? string_gain_ + (0.995f - string_gain_) * (bow_to > 0.0f && string_gain_ < 0.995f ? 1.0f : 0.0f) : string_gain_;
        float ss[3] = {lp, bow_phase_, bow_from};
        int32_t at32 = at;
        easydaw_string(x, frames, d, uint32_t(mask), &at32, len, f, c, g, dt_, bow_step, ss);   // (loops.ti.c)
        string_at_ = at32, string_lp_ = ss[0], bow_phase_ = ss[1];
        const float heard = easydaw_energy(x, frames);   // rung out: the voice stops (no work for a silent string)
        if (heard < 1e-9f * float(frames) && !attack_ && bow_now_ < 1e-3f) amp_ = 0.0f;
        float y1 = body_y1_, y2 = body_y2_;
        const float ba1 = body_a1_, ba2 = body_a2_, bin = body_in_, bow = bow_;
        // The box answers around 145 Hz, turned over so it adds to the string above that (CORPS: up to twice as much).
        // It was 17 times the string at C4 and twice at F5: the low notes boomed, 20 dB over the high ones, their harmonics lost.
        const float level = 0.55f / ((1.0f + 1.05f * body_mix_) * (1.0f + 0.3f * bow));
        const float dry = 1.4f * level, box = -0.2f * (1.0f + 1.0f * body_mix_) * level;
        float bs[2] = {y1, y2};
        easydaw_body(x, frames, bs, bin, ba1, ba2, dry, box);
        body_y1_ = bs[0], body_y2_ = bs[1];
        if (drive_ > 0.0f) {                           // BRUIT's second half: the amp, driven
            const float in = 1.0f + 10.0f * drive_, outg = 1.0f / (1.0f + 1.5f * drive_);
            enaga_soft_clip_buffer(x, int(frames), in);
            enaga_scale(x, int(frames), outg);
        }
    } else if (kind_ == 8) {                           // CYMBALUM: the course of strings, and the mallet's knock
        constexpr int kEach = kString / 2;
        const float set[5] = {course_dark_, course_gain_[0], course_ap_[0], course_gain_[1], course_ap_[1]};
        float st[6] = {course_x_[0], course_y_[0], course_d_[0], course_x_[1], course_y_[1], course_d_[1]};
        easydaw_course(x, frames, string_, string_ + kEach, uint32_t(kEach - 1), uint32_t(course_at_), uint32_t(course_len_[0]), uint32_t(course_len_[1]), set, st);   // (loops.ti.c)
        course_x_[0] = st[0], course_y_[0] = st[1], course_d_[0] = st[2], course_x_[1] = st[3], course_y_[1] = st[4], course_d_[1] = st[5];
        course_at_ = (course_at_ + int(frames)) & (kEach - 1);
        const float heard = easydaw_energy(x, frames);
        course_still_ = heard < 1e-9f * float(frames) ? course_still_ + int(frames) : 0;
        if (course_still_ > kEach) amp_ = 0.0f;        // (silent for a whole turn: rung out)
        if (hammer_ > 1e-5f) {
            float hs[2] = {hammer_lp_, hammer_};
            easydaw_hammer(x, frames, hs, &seed_, 0.995f);
            hammer_lp_ = hs[0], hammer_ = hs[1];
        }
    } else if (kind_ >= 3) {                           // 8 BITS: plain waves in 16 steps (kinds 3, 4; 5 and 6 above)
        const float dt = blip_ > 0 ? 2.0f * dt_ : dt_;
        blip_ = blip_ > frames ? blip_ - frames : 0;
        // Plain waves (no band limiting), in 16 steps. BRILLANT, DURETE: the pulse thinner (8B PIANO), the triangle
        // towards a square (8B CLOCHE). INHARMONIE (and BRUIT's FM): a second chip voice, an odd partial above.
        const float b = chip_bright_, width = clamp(0.25f / sqrt(b), 0.06f, 0.5f), sq = clamp((b - 1.0f) * 0.3f, 0.0f, 0.7f);
        const float odd = inharmonic_ + fm_, odd_g = 0.4f * (odd > 1.0f ? 1.0f : odd);
        const float d2 = clamp(dt * (2.0f + 0.8f * inharmonic_ + 0.41f * fm_), 0.0f, 0.45f);
        // The wave, its volume and the voice's own 8-bit converter in one loop (loops.ti.c): worked out only on the
        // samples the converter keeps (one in 3), the same sound for a third of the work (simon: a plain oscillator).
        const float k[9] = {dt, d2, width, sq, odd_g, 0.3f * velocity_, dac_.steps, dac_.inv, kind_ == 3 ? 1.0f : 0.0f};
        float cs[3] = {phase_, phase2_chip_, dac_.held};
        easydaw_chip_held(x, amp, frames, cs, &dac_.tick, k);
        phase_ = cs[0], dac_.held = cs[2];
        if (odd > 0.0f) phase2_chip_ = cs[1];
        if (kind_ == 3) {   // 8B PIANO: the resonant low-pass each note sweeps down, from 40 times the note (MARTEAU: higher and
                            // a sharper peak; AMORTI: a faster fall), new coefficients every 16 frames.
            const float peak = clamp(0.62f + 0.33f * hard_, 0.0f, 0.95f), k = 2.0f - 2.0f * peak;
            const float fall = exp(-16.0f / ((0.12f - 0.08f * damp_) * kRate)), depth = 20.0f + 40.0f * hard_;
            enaga_svf sv = {chip_s1_, chip_s2_};
            float env = chip_env_;
            for (uint32_t at = 0; at < frames; at += 16) {
                const uint32_t c = frames - at < 16 ? frames - at : 16;
                const float hz = chip_cut_ * (1.0f + depth * env * env);
                const float g = tan_pi((hz < 0.45f * kRate ? hz : 0.45f * kRate) / kRate);
                enaga_svf_coefficients co;
                co.a1 = 1.0f / (1.0f + g * (g + k)), co.a2 = g * co.a1, co.a3 = g * co.a2, co.k = k;
                enaga_svf_process(&sv, &co, ENAGA_SVF_LOW, x + at, x + at, int(c));
                env *= fall;
            }
            chip_env_ = env;
            chip_s1_ = sv.s1 - sv.s1 == 0.0f ? sv.s1 : 0.0f, chip_s2_ = sv.s2 - sv.s2 == 0.0f ? sv.s2 : 0.0f;   // (never stuck)
        }
    } else {
        const float dt = dt_, md = ratio_ * dt, td = tine_ratio_ * dt;
        float p = phase_, index = 0.16f * index_, tine = tine_;
        const float floor = 0.16f * index_floor_, ik = index_keep_, tk = tine_keep_;
        // In stages: the modulator's and the tine's sines by Enaga's oscillator; then what each sample takes from the
        // one before (phase, levels: short sums); then the carrier's sines, four side by side, which wait on nothing
        // (all in one loop with its own sines: 76 cycles a sample on the unit).
        float turn[ENAGA_BLOCK_FRAMES];
        if (md > 0.0f && md < 0.49f && td > 0.0f && td < 0.49f) {
            enaga_oscillator mo, to;
            enaga_oscillator_reset(&mo, mod_phase_);
            enaga_oscillator_reset(&to, tine_phase_);
            enaga_clear(turn, int(frames));
            enaga_clear(x, int(frames));
            enaga_oscillator_add(&mo, turn, int(frames), ENAGA_WAVE_SINE, md, 1.0f / md, 1.0f, 0.5f);
            if (tine > 1e-4f) enaga_oscillator_add(&to, x, int(frames), ENAGA_WAVE_SINE, td, 1.0f / td, 1.0f, 0.5f);
            else tine = 0.0f;                          // (the tine heard only at the start: its sine left out after)
            float fs[3] = {p, index, tine};
            easydaw_fm_keys(x, turn, frames, fs, dt, floor, ik, tk);   // (loops.ti.c: and the carrier's sines)
            p = fs[0], index = fs[1], tine = fs[2];
        } else {                                       // (a partial past half the sample rate: as it was)
            const float mr = cos_turns(md), mq = sin_turns(md), tr = cos_turns(td), tq = sin_turns(td);
            float ms = sin_turns(mod_phase_), mc = cos_turns(mod_phase_), ts = sin_turns(tine_phase_), tc = cos_turns(tine_phase_);
            for (uint32_t i = 0; i < frames; i++) {
                turn[i] = p + index * ms;
                x[i] = tine * ts;
                p += dt;
                p -= p >= 1.0f ? 1.0f : 0.0f;
                index = floor + (index - floor) * ik;
                tine *= tk;
                const float nm = mc * mr - ms * mq, nt = tc * tr - ts * tq;
                ms = ms * mr + mc * mq, ts = ts * tr + tc * tq;
                mc = nm, tc = nt;
            }
            for (uint32_t i = 0; i < frames; i++) x[i] += sin_flat(turn[i]);
        }
        phase_ = p, index_ = index * (1.0f / 0.16f), tine_ = tine;
        mod_phase_ = wrap(mod_phase_ + float(frames) * md);
        tine_phase_ = wrap(tine_phase_ + float(frames) * td);
    }
    if (body_mix_ > 0.0f && kind_ == 1) {              // CORPS: a soundboard ringing under it (the guitar has its own box; the
                                                       // others' rung once for the track: Groove::mix_keys)
        float bs[2] = {body_y1_, body_y2_};
        const float before = easydaw_energy(x, frames);
        easydaw_body(x, frames, bs, body_in_, body_a1_, body_a2_, 1.0f, 8.0f * body_mix_);   // (loops.ti.c)
        // (as loud with it as without; forgotten in 50 ms here: the hammer rings the board once, and the whole note stayed
        // 12 dB down for it; a new note starts at its own gain, its first millisecond was 11 dB up)
        const float room = board_.follow(before, easydaw_energy(x, frames), frames, 0.027f), from = attack_ && offset_ == 0.0f ? room : room_;
        easydaw_ramp(x, frames, from, (room - from) / float(frames > 0 ? frames : 1));
        room_ = room;
        const float y1 = bs[0], y2 = bs[1];
        body_y1_ = y1 - y1 == 0.0f ? y1 : 0.0f, body_y2_ = y2 - y2 == 0.0f ? y2 : 0.0f;
    }
    const bool chip = kind_ == 3 || kind_ == 4;
    const float c = chip ? 1.0f : lp_coef_, level = 0.3f * velocity_ * gain_;   // (8 BITS: no low-pass)
    float lp = lp_, offset = offset_, last = last_;
    if (chip) {                                  // 8 BITS: the volume, then the voice's own 8-bit converter
        float os[2] = {offset, last};
        easydaw_offset_add(out, x, frames, os);
        offset = os[0], last = os[1];
        lp_ = 0.0f, offset_ = offset, last_ = last;
        // Under half the converter's smallest level it only gives 0: over (it rang 40 % longer for nothing).
        if (amp_ * level < 0.5f * dac_.inv && !attack_ && offset_ < 1e-4f && offset_ > -1e-4f
            && last_ < 1e-4f && last_ > -1e-4f) amp_ = 0.0f, last_ = 0.0f;   // (and the 8B PIANO's resonant filter rung out)
        return;
    }
    if (offset == 0.0f && frames > 0) {                // (as below, by Enaga's block functions: quicker on the unit)
        enaga_one_pole p = {lp};
        easydaw_one_pole(x, frames, &p.y, c);
        enaga_mix_product(out, x, amp, int(frames), level);
        lp = p.y, last = x[frames - 1] * amp[frames - 1] * level;
    } else {
        float ks[3] = {lp, offset, last};
        easydaw_keys_out(out, x, amp, frames, ks, c, level);   // the note before, gone in about 3 ms (loops.ti.c)
        lp = ks[0], offset = ks[1], last = ks[2];
        if (offset < 1e-6f && offset > -1e-6f) offset = 0.0f;
    }
    lp_ = lp, offset_ = offset, last_ = last;
    if (amp_ < 1e-4f && !attack_ && offset_ < 1e-4f && offset_ > -1e-4f) amp_ = 0.0f, last_ = 0.0f;
}


// ---- winds ----

namespace {
// Each instrument: attack (s), vibrato depth (of the pitch) and rate (Hz), breath noise, the filter's base
// (times the note's frequency), its drive.
struct WindShape {
    float attack, vibrato, rate, breath, cutoff, drive;
};
constexpr WindShape kWinds[kModelCount] = {
    {0.04f, 0.005f, 5.0f, 0.10f, 3.0f, 0.0f},      // flute: nearly a sine, breathy
    {0.035f, 0.0f, 5.0f, 0.05f, 11.0f, 0.0f},      // clarinet: odd harmonics, woody, no vibrato
    {0.03f, 0.0035f, 4.7f, 0.02f, 12.0f, 0.0f},    // oboe: a beating reed in its tube, nasal and bright
    {0.025f, 0.006f, 4.6f, 0.05f, 16.0f, 0.3f},    // saxophone: brassy, a slow vibrato, a growl when blown hard
    {0.012f, 0.0004f, 5.0f, 0.0f, 40.0f, 0.0f},    // organ: a church's pipes (play)
    {0.08f, 0.007f, 5.5f, 0.0f, 14.0f, 0.1f},      // strings: a cello, one bowed saw through its body (simon: not a pad)
    {0.4f, 0.0f, 5.0f, 0.0f, 9.0f, 0.0f},          // choir: three singers apart (each its own vibrato)
    {0.07f, 0.0f, 5.4f, 0.0f, 14.0f, 0.0f},        // cello: bowed, through its body (its vibrato: bow())
    {0.11f, 0.0f, 2.0f, 0.0f, 16.0f, 0.0f},        // shaku: half breath, a slow vibrato (whisper)
};
// The reeds (WindVoice::beat), each fitted to a real one: its colour along the keys, its attack, its vibrato.
struct Reed {
    float scoop, settle;                // how far under the note a tongued one starts (in part of it), how long it takes (s)
    float vibrato;                      // the breath's, over the pitch's
    float shut, harder;                 // 1 / half the part of the turn it is open, and more of it with force
    float soft, skew, edge;             // easydaw_beat's
    float air, hiss, tongue;            // the breath's noise through the reed, beside it, times as much when tongued
    float keep, loss, level, growl;
    float late, swells;                 // the vibrato comes after (s); the breath grows into a held note (0 no, 1 yes)
    float hills[11];                    // its body for easydaw_sing: glottis, breath, three hills' f, damping, level
    float even[8];                      // dB, from C1, an octave a step: as loud all along the keys
};
constexpr Reed kReeds[3] = {
    {0.008f, 0.035f, 0.03f, 9.0f, -2.0f, 0.8f, 1.0f, 0.0f, 0.15556f, 0.014142f, 6.0f, -0.97f, 0.21252f, 0.77f, 0.0f, 0.25f, 1.0f,   // clarinet
     {0.9014f, 0.0f, 0.080384f, 0.47653f, 0.42594f, 0.536f, 1.059f, 0.1f, 0.536f * 0.1216f, 1.059f * 0.81f, 0.1f * 0.398f},
     {26.0f, 26.0f, 25.0f, 19.0f, 19.4f, 15.8f, 11.9f, 16.9f}},
    {0.012f, 0.035f, 0.13f, 4.01f, 3.0f, 0.268f, -1.0f, 0.1995f, 0.035355f, 0.0021213f, 5.0f, 0.468f, 0.66938f, 2.4f, 0.0f, 0.25f, 0.0f,   // oboe
     {0.64f, 0.0f, 0.23957f, 0.39799f, 0.76691f, 0.2f, 0.478f, 0.1f, 0.2f * 0.009f, 0.478f * 1.288f, 0.1f * 0.696f},
     {26.0f, 18.6f, 11.0f, 4.1f, -1.8f, -5.4f, -4.5f, 4.4f}},
    {0.045f, 0.05f, 0.12f, 2.84f, 4.0f, 0.208f, 0.968f, 1.482f, 0.084852f, 0.014142f, 5.0f, 0.706f, 0.86604f, 0.97f, 0.14f, 0.4f, 1.0f,   // sax
     {0.09769f, 0.0f, 0.053995f, 0.47262f, 0.78478f, 0.2f, 0.4755f, 0.48f, 0.2f * 0.05f, 0.4755f * 0.0524f, 0.48f * 1.489f},
     {26.0f, 26.0f, 23.5f, 19.8f, 13.3f, 9.1f, 4.4f, 3.9f}},
};
// The cello's level, dB, from C1, two semitones a step (its body's hills would make one note jump out of the next).
constexpr float kCelloEven[44] = {-0.2f, -0.5f, -2.1f, -1.7f, -2.8f, -4.6f, -2.4f, -4.1f, -7.4f, -6.7f, -3.7f, -3.3f, -5.5f, -9.1f, -13.3f,
                                  -12.0f, -6.5f, -2.3f, -3.7f, -9.5f, -7.7f, -10.1f, -4.2f, -2.2f, -0.6f, -0.1f, -1.9f, -4.1f, -6.2f, -7.5f,
                                  -2.1f, 1.3f, -1.6f, -4.9f, -3.0f, -1.1f, -2.4f, -0.8f, 1.8f, 4.0f, 5.8f, 7.4f, 9.0f, 10.6f};
// Its body's six hills (170 Hz to 2 kHz: 2 sin(pi f / 24000), damping, level), as easydaw_cello_body takes them.
struct CelloBody {
    float k[18];
    constexpr CelloBody() : k{} {
        constexpr float f[6] = {0.044497f, 0.073488f, 0.102027f, 0.242034f, 0.385500f, 0.517633f}, d[6] = {0.19416f, 0.13971f, 0.08463f, 0.19258f, 0.26397f, 0.27795f},
                        a[6] = {1.02f, 0.32803f, -0.26363f, -0.45018f, -0.44706f, -0.26124f};
        for (int i = 0; i < 6; i++) k[i] = f[i], k[6 + i] = 1.0f - f[i] * (d[i] + f[i]), k[12 + i] = a[i];
    }
};
constexpr CelloBody kCelloBody;
// A level table read at octaves from C1 times per (the notes between two steps in between), as a gain.
EASYDAW_SMALL_CODE float even_level(const float *db, int count, float dt, float per) {
    const float at = clamp(per * log2(dt * (kRate / 32.703f)), 0.0f, float(count - 1) - 0.001f);
    const int o = int(at);
    return exp(0.1151293f * (db[o] + (at - float(o)) * (db[o + 1] - db[o])));
}
}  // namespace

EASYDAW_STEP_CODE void WindVoice::start(int model, float hz, float velocity, int32_t gate, float filter, float bright, float release,
                      float attack) {
    const bool linked = link_ != kNew && stage_ != kIdle && model == instrument_;
    const float hz_was = dt_ * rate_ * exp2(slide_ * slide_left_ * slide_left_ * (3.0f - 2.0f * slide_left_)), age_was = age_, swell_was = curve_[2];
    const int was = instrument_;
    instrument_ = model >= 0 && model < kModelCount ? model : kFlute;
    // (another instrument's note still ringing here: each keeps something else in sing_, the shaku its breath's noise in whole
    // numbers, millions; the clarinet's bell took it for its own: a burst of 90 dB)
    if (was != instrument_) for (float &b : sing_) b = 0.0f;
    const WindShape &w = kWinds[instrument_];
    rate_ = instrument_ == kFlute || instrument_ == kStrings ? kRate : 0.5f * kRate;
    dt_ = hz / rate_;
    velocity_ = velocity;
    gate_ = gate > 1 && half() ? (gate + 1) / 2 : gate;
    attack_step_ = 1.0f / (max_of(w.attack * clamp(attack, 0.05f, 16.0f) * (instrument_ == kCello ? exp2(0.8f - 1.6f * stroke_) : 1.0f), 0.004f) * rate_);
    const float tail = instrument_ == kStrings || instrument_ == kCello ? 0.18f : instrument_ == kChoir ? 0.3f : instrument_ == kShaku ? 0.28f : instrument_ == kOrgan ? 0.05f
                     : instrument_ == kOboe || instrument_ == kSax ? 0.03f : 0.09f;   // (simon: sax, oboe let go sooner)
    punch_.start(1.0f / (attack_step_ * rate_), instrument_ == kSax ? 1.6f : 1.0f);   // (its tube fills slowly: more ahead)
    const float loose = release > 1.0f ? release * sqrt(release) : sqrt(release);   // (RELACHE past the middle: far, on every one; under: never cut dead)
    // (slurred: no push, it takes over from the note before; the clarinet, the bow never push)
    if ((beats() && tied_) || instrument_ == kClarinet || instrument_ == kCello || instrument_ == kShaku) punch_.ease();
    if (instrument_ == kOboe && tied_) attack_step_ *= 0.6f;
    release_keep_ = exp(-1.0f / (max_of(tail * clamp(loose, 0.1f, 16.0f), 0.008f) * rate_));
    cutoff_ = clamp((instrument_ == kChoir || instrument_ == kShaku ? 1000.0f : hz) * w.cutoff * exp2(4.0f * (clamp(filter, 0.0f, 1.0f) - 0.7f)) * clamp(bright, 0.1f, 4.0f), 200.0f,
                    16000.0f);                           // (the choir, the shaku: whatever the note, their colour is made)
    tone_ = 1.0f - exp(-6.2831853f * cutoff_ / rate_);
    if (stage_ == kIdle) {
        phase_ = 0.0f;
        lp1_ = lp2_ = hp_ = 0.0f;
        if (instrument_ == kCello) for (float &b : body_) b = 0.0f;
        else for (float &b : sing_) b = 0.0f;
        if (bore_) {                                   // the tube empty
            // (at every note after a silence: by TI's loop)
            if (beats()) ring_ = 128, at_ = 0, enaga_clear(bore_, 128);
            else enaga_clear(bore_, int(kBore)), enaga_clear(side_, int(kSide));
            reflect_lp_ = dc_in_ = dc_out_ = 0.0f;
            dci_ = dco_ = wind_ = inv_ = last_ = 0.0f;
        }
    }
    breath_ = breath_next_;
    age_ = 0.0f;
    if (bore_ && amp_ < 0.05f && instrument_ == kFlute) {
        // The tube starts already in its note's own swing, a sine and a half. Grown out of the breath's noise, it settled one
        // time in two on another of its swings (thinner, 6 dB softer).
        tune(dt_);
        const uint32_t len = uint32_t(bore_len_);
        constexpr float kStart = 0.8f;
        const float turn = 1.5f / bore_len_;
        for (uint32_t i = 0; i <= len; i++) bore_[(at_ - 1 - i) & (kBore - 1)] += kStart * sin_turns(turn * float(i));
    }
    if (beats() || instrument_ == kCello) {
        for (float &o : own_) {
            seed_ = seed_ * 1664525u + 1013904223u;
            o = float(int32_t(seed_ >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
        }
        // The curves of its playing (the tongue or the bite, the lips settling, the breath growing), moved a block at a time.
        const bool bowed = instrument_ == kCello;
        const Reed &reed = kReeds[bowed ? 0 : instrument_ - kClarinet];
        const float speeds[3] = {bowed ? 25.0f * exp2(2.0f * stroke_ - 1.0f) : 50.0f, bowed ? 0.0f : 1.0f / reed.settle, bowed ? 2.0f : 1.6f};
        for (int i = 0; i < 3; i++) curve_[i] = 1.0f, curve_keep_[i] = exp(-speeds[i] * (float(ENAGA_BLOCK_FRAMES) / kRate));
        filter_late_ = bowed ? 0.0f : (1.0f - reed.loss) / reed.loss;
    }
    if (instrument_ == kChoir)                         // (each singer's vibrato its own)
        for (int k = 0; k < 3; k++) {
            seed_ = seed_ * 1664525u + 1013904223u;
            lfo_[k] = float(seed_ >> 8) * (1.0f / float(1 << 24));
            seed_ = seed_ * 1664525u + 1013904223u;
            pace_[k] = 4.8f + float(seed_ >> 8) * (1.0f / float(1 << 24));
        }
    if (instrument_ == kShaku) {                         // (it comes from under the note, less in a chord or on a short one)
        since_ = 0.0f;
        const float held = gate_ > 0 ? min_of(float(gate_) * (1.0f / 0.35f) / rate_, 1.0f) : 1.0f;
        under_ = tied_ ? 0.03f : 0.183f * held, over_ = tied_ ? 0.0f : 0.029f * held;
        if (!linked) for (float &m : mix_) m = -1.0f;
    }
    even_dt_ = 0.0f;
    stage_ = kAttack;
    slide_left_ = 0.0f;
    if (!linked) dip_at_ = dip_was_ = 1.0f, turn_ = 1.0f, string_was_ = -1.0f, rub_was_ = 0.0f;
    if (linked) {
        const bool again = link_ == kAgain;
        punch_.ease();
        attack_step_ = 1.0f / (0.02f * rate_);         // (the breath is there already)
        if (!again) {
            slide_ = log2(hz_was / hz), slide_left_ = 1.0f;
            slide_step_ = 1.0f / (instrument_ == kSax ? 0.026f : 0.02f);
            age_ = age_was, curve_[2] = swell_was;     // (the same breath: its vibrato, its swell go on)
        }
        curve_[0] = again ? 0.35f : 0.0f, curve_[1] = again ? 0.25f : 0.0f;
        dip_ = again ? 0.7f : 0.25f, dip_at_ = 0.0f;
        dip_step_ = 1.0f / (again ? 0.06f : 0.045f);
        if (instrument_ == kShaku) {                     // (a breath over the way)
            slide_step_ = 1.0f / 0.055f, dip_ = again ? 0.6f : 0.3f;
            age_ = min_of(age_, 0.2f);
            under_ = 0.0f, over_ = again ? 0.0f : hz > hz_was ? 0.029f : -0.017f;
        }
        if (instrument_ == kCello) {                   // (a bare slide sounded wrong, simon: the rub covers it, or it is over at once)
            const float fast = max_of(2.0f * stroke_ - 1.0f, 0.0f);
            slide_step_ = 1.0f / (0.030f * exp2(-2.4f * stroke_));                    // 30 ms to 6
            dip_ = again ? 0.4f : 0.0f, dip_at_ = again ? 0.0f : 1.0f;
            curve_[0] = again ? 0.3f * (1.0f - fast) : 0.0f;
            age_ = min_of(age_, 0.2f);                 // (the vibrato stops, and comes back on the note)
            turn_ = 0.0f, turn_step_ = 1.0f / (0.20f * exp2(-2.6f * stroke_));        // 200 ms to 33
            turn_give_ = 0.6f - 0.3f * fast, turn_rub_ = 1.2f - 0.7f * fast, turn_shake_ = 0.08f * (1.0f - fast);
        }
    }
    link_ = kNew;
}

static void shaku_waves();
bool WindVoice::init() {
    shaku_waves();
    bore_ = new float[kBore];
    side_ = new float[kSide];
    if (!bore_ || !side_) return false;
    for (uint32_t i = 0; i < kBore; i++) bore_[i] = 0.0f;
    for (uint32_t i = 0; i < kSide; i++) side_[i] = 0.0f;
    return true;
}

// The flute's tube for the note (vibrato included): too low a note for it plays an octave up.
void WindVoice::tune(float dt) {
    const float period = 1.0f / (dt > 1e-5f ? dt : 1e-5f);
    // Overblown: the bore a period and a half; the jet a third.
    float bore = 1.5f * (period > 400.0f ? 0.5f * period : period);   // (a flute goes no lower than 120 Hz: an octave up)
    // (its filter's and its jet's own delays: it played 40 cents sharp at C3, 12 at F4; measured, and made up for)
    if (bore < 257.0f) bore -= 0.9f - 0.0035f * bore;   // (and flat above C5)
    bore *= 1.0f + bore * (2.67e-5f + 2.8e-8f * bore);
    while (bore > float(kBore - 2) || 0.32f * bore > float(kSide - 2)) bore *= 0.5f;
    const float side = 0.32f * bore;
    bore_len_ = bore < 2.0f ? 2.0f : bore;
    side_len_ = side < 2.0f ? 2.0f : side;
}

// The level, sample by sample, in parts the same all through: rising (to 1), held (settling to 0.85), falling.
// The frames it sounds for (fewer once it has died away).
uint32_t WindVoice::envelope(float *amp, uint32_t frames) {
    const float settle = half() ? 0.0002f : 0.0001f;
    float a = amp_;
    uint32_t done = 0;
    while (done < frames && stage_ != kIdle) {
        uint32_t n = frames - done;
        bool closing = false;
        if (gate_ > 0) {                               // its time held ends in this block: falling from there
            if (uint32_t(gate_) <= n) n = uint32_t(gate_) - 1, closing = true;
            gate_ = closing ? 0 : gate_ - int32_t(n);
        }
        const float mul = stage_ == kRelease ? release_keep_ : stage_ == kHold ? 1.0f - settle : 1.0f;
        const float add = stage_ == kAttack ? attack_step_ : stage_ == kHold ? 0.85f * settle : 0.0f;
        a = easydaw_env_curve(amp + done, n, a, mul, add);   // (loops.ti.c)
        done += n;
        if (stage_ == kAttack && a >= 1.0f) stage_ = kHold;
        if (closing) stage_ = kRelease;
        if (stage_ == kRelease && a < 1e-4f) a = 0.0f, stage_ = kIdle;
    }
    amp_ = a;
    return done;
}

// The tubes' limits on the float's bits (GCC turned float selects into a branch per sample): within_one(v) is v held
// within -1..1, below_one(v) is v held under 1 (v not negative, as a level).
union FloatBits { float f; uint32_t u; };
inline float within_one(float v) {
    FloatBits b{v};
    uint32_t over = 0u - uint32_t((b.u & 0x7fffffffu) > 0x3f800000u);
    __asm__("" : "+r"(over));                          // (else GCC sees a choice and makes it a branch again)
    b.u = (b.u & ~over) | (((b.u & 0x80000000u) | 0x3f800000u) & over);
    return b.f;
}
inline float below_one(float v) { return within_one(v); }

// The flute's blown tube (after Cook's STK Flute): the breath, with its noise, goes through a jet that answers the pressure
// coming back, so the noise is shaped by the note and melts in. The delay lines are read between two frames, the same
// distance all the block (the vibrato moves once a block).
void WindVoice::blow(const float *amp, float *x, uint32_t n, float dt) {
    tune(dt);
    float *const bore = bore_, *const side = side_;
    const uint32_t bi = uint32_t(bore_len_), si = uint32_t(side_len_);
    const float bf = 1.0f - (bore_len_ - float(bi)), sf = 1.0f - (side_len_ - float(si));
    const float push = 1.1f + 0.2f * velocity_, airy = 0.15f * (1.0f + 1.2f * breath_) * (1.0f / float(1 << 23));   // (its jet needs about 1 to sound)
    static_assert(kBore == 2048 && kSide == 512, "loops.ti.c's tubes");
    easydaw_tube t = {bore, side, at_, side_at_, seed_, bi, si, bf, sf, push, airy, reflect_lp_, dc_in_, dc_out_};
    // (loops.ti.c, TI's cl6x: one sample after the other, the reads of the rings overlapped by its pipelining)
    easydaw_flute(amp, x, n, &t);
    seed_ = t.seed, at_ = t.at, side_at_ = t.side_at;
    reflect_lp_ = t.refl, dc_in_ = t.dc_in, dc_out_ = t.dc_out;
}

// n frames on (nearly always a whole block; a part of one: that part of its fall).
inline void WindVoice::age_curves(uint32_t n) {
    const float part = float(n) * (2.0f / float(ENAGA_BLOCK_FRAMES));   // (frames at 24 kHz: twice the time)
    for (int i = 0; i < 3; i++) curve_[i] *= 1.0f - part * (1.0f - curve_keep_[i]);
}

// (1 / n, a whole block's known)
static inline float per(uint32_t n) { return n == ENAGA_BLOCK_FRAMES ? 1.0f / float(ENAGA_BLOCK_FRAMES) : 1.0f / float(n); }

// even_level, read again only when the pitch has really moved (a semitone's third): the vibrato doesn't need it.
float WindVoice::evened(const float *db, int count, float dt, float per) {
    if (dt > even_dt_ * 1.02f || dt < even_dt_ * 0.98f) even_dt_ = dt, even_ = even_level(db, count, dt, per);
    return even_;
}

// The clarinet, the oboe, the sax: the reed beats at the note's own pace inside the tube, so it is always in tune and settles on
// one swing. The breath does the playing: the lips settle on a tongued note, the vibrato comes late and moves the force more
// than the pitch, a held note swells a little.
void WindVoice::beat(const float *amp, float *x, uint32_t n, float dt) {
    age_curves(n);
    const Reed &r = kReeds[instrument_ - kClarinet];
    const bool closed = instrument_ == kClarinet;       // (closed at the reed: half the tube)
    if (closed) dt *= 2.0f;                             // (an octave up, where a clarinet sings: simon, it sat too low)
    const float vib = clamp((age_ - r.late) * 2.0f, 0.0f, 1.0f) * swing_;
    seed_ = seed_ * 1664525u + 1013904223u;
    wander_ += 0.04f * (float(int32_t(seed_ >> 8) - (1 << 23)) * (0.7071f / float(1 << 23)) - wander_);
    const float hit = tied_ ? 0.15f : 1.0f, own = 1.0f + 0.5f * own_[2];
    const float tongue = 1.0f + r.tongue * hit * curve_[0] * own, set = hit * curve_[1];
    dt = clamp(dt * (1.0f + 0.0013f * own_[3] + (closed ? 0.002f : 0.006f) * wander_ - r.scoop * set * own), 1e-5f, 0.4f);
    float force = 1.0f + 0.06f * own_[0] + r.vibrato * vib + 0.6f * wander_;
    if (r.swells > 0.0f) force += 0.18f * (1.0f + 0.7f * own_[0]) * (1.0f - curve_[2]) - 0.12f;
    if (r.growl > 0.0f && velocity_ > 0.75f) {
        growl_ = wrap(growl_ + float(n) * (1.0f / rate_) * (31.0f + 60.0f * wander_));
        force += r.growl * clamp((velocity_ - 0.75f) * 4.0f, 0.0f, 1.0f) * sin_turns(growl_);
    }
    // The reed opens for a part of the turn, never under a few samples; a harder breath shuts it sooner: brighter.
    const float turn = 1.0f / dt;
    float inv = (r.shut + r.harder * (velocity_ - 0.7f)) * (1.0f + 0.07f * own_[1] + 0.8f * (force - 1.0f)) * (1.0f - 0.35f * set);
    inv = clamp(inv, 2.0f, max_of(2.0f, 0.4f * turn));
    const float from = inv_ > 0.0f ? inv_ : inv;
    float len = (closed ? 0.5f : 1.0f) * turn - filter_late_;   // (less its filter's delay)
    while (len > float(kBore - 2)) len *= 0.5f;
    if (len < 2.0f) len = 2.0f;
    const uint32_t bi = uint32_t(len);
    // The ring no longer than the note needs, so the cache holds it; longer, what it held is repeated: read back the same.
    while (ring_ < bi + 2) {
        for (uint32_t i = 0; i < ring_; i++) bore_[ring_ + i] = bore_[i];
        ring_ *= 2;
    }
    easydaw_beat t = {bore_, at_, seed_, bi, ring_ - 1, 1.0f - (len - float(bi)), phase_, dt, from, (inv - from) * per(n), r.soft,
                      force, (r.air + 0.5657f * breath_) * tongue, r.hiss * tongue + 0.08485f * breath_, r.keep, r.loss, r.skew,
                      r.edge * (0.4f + 0.8f * velocity_), reflect_lp_, dci_, dco_, wind_, last_};
    easydaw_reed_beat(amp, x, n, &t);
    at_ = t.at, seed_ = t.seed, phase_ = t.p, inv_ = inv;
    reflect_lp_ = t.refl, dci_ = t.dci, dco_ = t.dco, wind_ = t.wind, last_ = t.last;
    float hills[11];
    for (int i = 0; i < 11; i++) hills[i] = r.hills[i];
    const float even = r.level * evened(r.even, 8, 0.5f * dt, 1.0f);
    hills[8] *= even, hills[9] *= even, hills[10] *= even;
    easydaw_sing(x, n, sing_, &seed_, hills);
}

// The cello: a bowed string, Enaga's band-limited saw, through the six hills of its body (fitted to a real one); the hair bites
// at the start of a stroke, the vibrato comes once the note is held.
void WindVoice::bow(float *x, uint32_t n, float dt) {
    age_curves(n);
    seed_ = seed_ * 1664525u + 1013904223u;
    wander_ += 0.04f * (float(int32_t(seed_ >> 8) - (1 << 23)) * (0.7071f / float(1 << 23)) - wander_);
    const float bite = tied_ ? 0.0f : curve_[0], vib = clamp((age_ - 0.2f) * 2.5f, 0.0f, 1.0f) * swing_;
    dt = clamp(dt * (1.0f + 0.001f * own_[3] + 0.010f * wander_ + 0.0065f * vib), 1e-6f, 0.45f);
    float hill = 0.0f;
    if (turn_ < 1.0f) {                                // up in a quarter of the way, back in the rest
        turn_ = min_of(turn_ + float(n) / rate_ * turn_step_, 1.0f);
        const float u = turn_ < 0.25f ? turn_ * 4.0f : (1.0f - turn_) * 1.3333f;
        hill = u * u * (3.0f - 2.0f * u);
        seed_ = seed_ * 1664525u + 1013904223u;        // (the string slips under the bow: no clear pitch)
        dt *= 1.0f + turn_shake_ * hill * float(int32_t(seed_ >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
    }
    enaga_oscillator o;
    enaga_clear(x, int(n));
    enaga_oscillator_reset(&o, phase_);
    enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SAW, dt, 1.0f / dt, 1.0f, 0.5f);
    phase_ = wrap(phase_ + float(n) * dt);
    const float even = evened(kCelloEven, 44, 0.5f * dt, 6.0f) * (1.0f + 1.2f * wander_ + 0.07f * vib + 0.15f * (1.0f - curve_[2]));
    const float left = even * (1.0f - turn_give_ * hill);   // (before its body: from note to note what still rings there keeps its level)
    if (string_was_ < 0.0f) string_was_ = left;
    easydaw_ramp(x, n, string_was_, (left - string_was_) * per(n));
    string_was_ = left;
    const float hair = (0.0212f + 0.2475f * bite) * (1.0f / float(1 << 23)), string = clamp(0.45f + 0.7f * velocity_ - 0.3f * bite, 0.2f, 1.0f);
    float hills[18];
    for (int i = 0; i < 18; i++) hills[i] = kCelloBody.k[i];
    easydaw_cello_body(x, n, body_, &seed_, string * (2.0f - string), even * (hair + 0.35f * turn_rub_ * hill * (1.0f / float(1 << 23))), hills);
    const float rub = 0.3f * turn_rub_ * hill;
    if (rub > 0.0f || rub_was_ > 0.0f) easydaw_rub(x, n, rub_at_, &seed_, 0.42f, 0.17f, rub_was_, (rub - rub_was_) * per(n));   // (800 Hz to 5 kHz)
    rub_was_ = rub;
}

// The others, made of oscillators: the organ (two rows of pipes, turned by rotation: no sine per sample), the strings (two
// saws a little apart), the choir (a saw sung through "ah"), a wind without its tube (a saw).
void WindVoice::play(float *x, uint32_t n, float dt) {
    float p = phase_;
    switch (instrument_) {
    case kOrgan: {                                     // a church organ's principals: two rows of pipes, the second an octave
        // up and a hair sharp, so the two never lock together. Each row a sine turned by rotation and a polynomial of its
        // cosine for its harmonics, fitted to a real one; what would lie over 6 kHz fades, as its small pipes do.
        const float d2 = 2.0007f * dt;
        const auto kept = [&](float h) { const float u = h * dt * 4.0f, u2 = u * u; return 1.0f / (1.0f + u2 * u2); };
        const float bright = 0.6f + 0.4f * velocity_;
        const float a1 = 0.52f, a2 = 0.17f * kept(2.0f), a3 = 0.18f * kept(3.0f), a4 = 0.04f * kept(4.0f), a5 = 0.04f * kept(5.0f);
        const float b1 = 0.36f * kept(2.0f), b2 = bright * 0.26f * kept(4.0f), b3 = bright * 0.13f * kept(6.0f), b4 = bright * 0.15f * kept(8.0f),
                    b6 = bright * 0.055f * kept(12.0f), b8 = bright * 0.04f * kept(16.0f);
        // The pipes speak: the small ones at once, the long ones in a few turns of their note.
        const float step = float(n) / rate_, slow = clamp(4.0f / (dt * rate_), 0.012f, 0.05f);
        const float ga = sing_[0], gb = sing_[1], inv = per(n);
        const float k[18] = {cos_turns(dt), sin_turns(dt), cos_turns(d2), sin_turns(d2),
                             (1.0f - ga) * min_of(step / slow, 1.0f) * inv, (1.0f - gb) * min_of(step / 0.008f, 1.0f) * inv,
                             a1 - a3 + a5, 2.0f * a2 - 4.0f * a4, 4.0f * a3 - 12.0f * a5, 8.0f * a4, 16.0f * a5,
                             b1 - b3, 2.0f * b2 - 4.0f * b4 + 6.0f * b6 - 8.0f * b8, 4.0f * b3, 8.0f * b4 - 32.0f * b6 + 80.0f * b8, 0.0f,
                             32.0f * b6 - 192.0f * b8, 128.0f * b8};
        float sc[6] = {sin_turns(p), cos_turns(p), sin_turns(phase2_), cos_turns(phase2_), ga, gb};
        easydaw_organ(x, n, sc, k);                    // (loops.ti.c)
        sing_[0] = sc[4], sing_[1] = sc[5];
        p = wrap(p + float(n) * dt);
        phase2_ = wrap(phase2_ + float(n) * d2);
        break;
    }
    case kStrings: {                                   // a cello (simon: CORDES sounded a pad): one saw, Enaga's band-limited
        // one, through the body's two hills (wood near 500 Hz, the bridge near 2.4 kHz) with the bow's rosin
        constexpr float f1 = 0.0654f, f2 = 0.3129f;    // 2 sin(pi f / 48000)
        const float d1 = clamp(dt, 1e-6f, 0.45f);
        enaga_oscillator o;
        enaga_clear(x, int(n));
        enaga_oscillator_reset(&o, p);
        enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SAW, d1, 1.0f / d1, 1.6f, 0.5f);
        p = wrap(p + float(n) * d1);
        float cs[5] = {f1_low_, f1_band_, f2_low_, f2_band_, breath_lp_};
        easydaw_choir(x, n, cs, &seed_, f1, f2);       // (loops.ti.c: the choir's two formants)
        f1_low_ = cs[0], f1_band_ = cs[1], f2_low_ = cs[2], f2_band_ = cs[3], breath_lp_ = cs[4];
        break;
    }
    case kChoir: {                                     // three singers a little apart (simon: a choir, not one voice), as they
        // are: the vowel is made once, for the whole track (Mouth). Each its own vibrato, 16 cents, once the note is there.
        const float step = float(n) / rate_;
        const float wide = 0.00928f * clamp((age_ - 0.3f) * 1.6667f, 0.0f, 1.0f)
                         + (vib_more_ > 0.0f ? 0.5f * kVibrato * vib_more_ * eased_in((age_ - 0.2f - 1.5f * vib_late_) * (1.0f / 0.45f)) : 0.0f);   // (VIBRATO)
        constexpr float kApart[3] = {0.9948f, 1.0f, 1.00463f};
        enaga_oscillator o;
        enaga_clear(x, int(n));
        float *const turns[3] = {&p, &phase2_, &phase3_};
        for (int k = 0; k < 3; k++) {
            lfo_[k] = wrap(lfo_[k] + step * pace_[k]);
            const float d = clamp(dt * kApart[k] * (1.0f + wide * sin_turns(lfo_[k])), 1e-6f, 0.45f);
            enaga_oscillator_reset(&o, *turns[k]);
            enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SAW, d, 1.0f / d, 1.0f, 0.5f);
            *turns[k] = wrap(*turns[k] + float(n) * d);
        }
        break;
    }
    default: {
        const float d1 = clamp(dt, 1e-6f, 0.45f);
        enaga_oscillator o;
        enaga_clear(x, int(n));
        enaga_oscillator_reset(&o, p);
        enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SAW, d1, 1.0f / d1, 0.7f, 0.5f);
        p = wrap(p + float(n) * d1);
        break;
    }
    }
    phase_ = p;
}

// A block: the level, the sound, then the tone (two low-passes; a little drive; the
// lows trimmed), each a short loop of its own.
void WindVoice::render_body(float *out, uint32_t frames) {
    for (; frames > ENAGA_BLOCK_FRAMES; frames -= ENAGA_BLOCK_FRAMES, out += ENAGA_BLOCK_FRAMES)
        render_add(out, ENAGA_BLOCK_FRAMES);           // (more than a block: a block at a time)
    if (stage_ == kIdle) return;
    float amp[ENAGA_BLOCK_FRAMES], x[ENAGA_BLOCK_FRAMES];
    const uint32_t n = envelope(amp, frames);
    if (n == 0) return;
    const WindShape &w = kWinds[instrument_];
    // Vibrato, coming in after a quarter second (moved once a block).
    const float depth = w.vibrato * clamp((age_ - 0.25f) * 2.0f, 0.0f, 1.0f);
    float swing = 0.0f;                                // VAGUE: as the pad's (3 to 6 Hz, level and brightness)
    if (wobble_ > 0.0f) {
        wobble_lfo_ = wrap(wobble_lfo_ + float(n) * (3.0f + 3.0f * wobble_) * wobble_rate_ / rate_);
        swing = wobble_ * sin_turns(wobble_lfo_);
    }
    const float step = float(n) * (half() ? 2.0f / kRate : 1.0f / kRate);
    const float more = vib_more_ > 0.0f ? vib_more_ * eased_in((age_ - 0.2f - 1.5f * vib_late_) * (1.0f / 0.45f)) : 0.0f;   // VIBRATO: wider, on the same swing
    float dt = dt_ * (1.0f + (depth + kVibrato * more) * swing_) * pitch_;   // (and PITCH)
    if (slide_left_ > 0.0f) {
        slide_left_ = max_of(slide_left_ - step * slide_step_, 0.0f);
        dt *= exp2(slide_ * slide_left_ * slide_left_ * (3.0f - 2.0f * slide_left_));
    }
    if (dip_at_ < 1.0f || dip_was_ < 1.0f) {           // down in a third of the way, back up in the rest
        dip_at_ = min_of(dip_at_ + step * dip_step_, 1.0f);
        const float u = dip_at_ < 0.33f ? dip_at_ * 3.0f : (1.0f - dip_at_) * 1.4925f, to = 1.0f - dip_ * u * u * (3.0f - 2.0f * u);
        easydaw_ramp(amp, n, dip_was_, (to - dip_was_) * per(n));
        dip_was_ = to;
    }
    age_ += step;
    vibrato_ = wrap(vibrato_ + step * w.rate);
    swing_ = instrument_ == kChoir ? 0.0f : sin_turns(vibrato_);   // (the choir's voices each have their own)
    const bool blown = bore_ && instrument_ <= kSax;
    if (beats()) {
        beat(amp, x, n, dt);
    } else if (blown) {
        // Full breath from the first moment, the level made after (below): with the breath coming in slowly (ATTAQUE) the
        // start above died away and the note went back to one swing or another.
        float full[ENAGA_BLOCK_FRAMES];
        for (uint32_t i = 0; i < n; i++) full[i] = 64.0f * amp[i];   // (held to 1 in the tube's loop)
        blow(full, x, n, dt);
        phase_ = wrap(phase_ + float(n) * dt);
    } else if (instrument_ == kShaku) {
        whisper(amp, x, n, dt);
    } else {
        if (instrument_ == kCello) bow(x, n, dt);
        else play(x, n, dt);
        const float speak = instrument_ == kOrgan ? 0.2f * max_of(1.0f - 12.0f * age_, 0.0f) : 0.0f;   // (the wind in a pipe's mouth, before it sings)
        if (breath_ + speak > 0.0f) {                  // SOUFFLE: a breath following the level, shaped by the filter below
            const float air = (half() ? 0.177f : 0.25f) * (breath_ + speak) * (1.0f / float(1 << 23));
            easydaw_wind_breath(x, amp, n, &air_lp_, &seed_, air, half() ? 0.0975f : 0.05f);   // (loops.ti.c)
        }
    }
    // (a blown tube makes its own swell: the envelope only fades its very end)
    // (the level glides across the block: played again at another force while it sounds, it jumped: a click)
    const float own = instrument_ == kChoir ? 1.6f : instrument_ == kStrings || instrument_ == kCello ? 1.4f : instrument_ == kClarinet ? 0.76f : instrument_ == kOboe ? 0.88f : 1.0f;   // (CHOEUR, CORDES as loud as the others; the choir 2.2 before its soft hills: it clipped in chords)
    const float punch = punch_.run(half() ? 2 * n : n);
    const float driven = w.drive > 0.0f ? 1.0f / (1.0f + 0.6f * w.drive) : 1.0f;
    const float level = 0.2f * driven * own * velocity_ * (1.0f + kSwell * swing) * punch, swell = beats() ? 2.5f : blown ? 1.2f : 1.0f, top = blown ? 1.0f : 2.0f;
    float lv = level_ >= 0.0f ? level_ : level;
    const float dl = (level - lv) * per(n);
    // Short passes, each four samples a turn (loops.ti.c): the tone's two low-passes, the lows to trim, then the end.
    float low[ENAGA_BLOCK_FRAMES];
    const float tone = wobble_ > 0.0f ? tone_ + (min_of(6.2831853f * 5.0f * dt, tone_) - tone_) * 0.5f * (wobble_ - swing) : tone_;   // (VAGUE: down to five times the note: lower, the filter's own delay moved the pitch)
    easydaw_one_pole(x, n, &lp1_, tone);
    easydaw_one_pole(x, n, &lp2_, tone);
    partials_.run(x, n, dt);
    if (w.drive > 0.0f) enaga_soft_clip_buffer(x, int(n), 1.0f + 2.0f * w.drive);
    easydaw_one_pole_to(x, low, n, &hp_, half() ? 0.008f : 0.004f);
    easydaw_wind_out(out, x, low, amp, n, swell, top, lv, dl);
    lv += dl * float(n);
    level_ = stage_ == kIdle ? -1.0f : lv;
    if (stage_ == kIdle) punch_.stop();
}

// ---- the shaku ----

// Its waves, a turn of 256 (and the first again), side by side: soft, loud, hollow, then how open the breath is along the turn.
// Fitted to a real one (its first twelve harmonics, dB).
static float shaku_wave[257][4];
static void shaku_waves() {
    if (shaku_wave[0][3] != 0.0f) return;
    static constexpr int8_t kSoft[12] = {0, -15, -28, -33, -36, -46, -50, -56, -62, -66, -70, -74}, kLoud[12] = {-3, 0, -14, -20, -21, -20, -25, -31, -33, -36, -38, -39},
                            kHollow[12] = {-3, -2, -6, -22, -10, -24, -17, -32, -30, -33, -31, -40};
    static constexpr float kFrom[12] = {0.0f, 0.21f, 0.4f, 0.13f, 0.62f, 0.35f, 0.8f, 0.05f, 0.5f, 0.27f, 0.9f, 0.7f};
    for (int i = 0; i <= 256; i++) {
        const float t = float(i & 255) * (1.0f / 256.0f);
        float *const w = shaku_wave[i];
        for (int k = 0; k < 12; k++) {
            const float s = sin_turns(wrap(float(k + 1) * t + kFrom[k]));
            w[0] += s * exp(0.1151293f * float(kSoft[k])), w[1] += s * exp(0.1151293f * float(kLoud[k])), w[2] += s * exp(0.1151293f * float(kHollow[k]));
        }
        w[3] = 0.65f + 0.35f * sin_turns(wrap(t + 0.1f));
    }
}

void WindVoice::whisper(const float *amp, float *x, uint32_t n, float dt) {
    const float step = float(n) * (2.0f / kRate);
    since_ += step;
    // The breath is never still: the pitch (cents), slow and quick, the level, the colour.
    static constexpr float kPace[5] = {31.4f, 7.5f, 44.0f, 18.8f, 9.4f}, kSize[5] = {3.0f, 4.0f, 0.045f, 0.10f, 0.28f};
    float w[5];
    for (int i = 0; i < 5; i++) {
        const float k = min_of(kPace[i] * step, 0.5f);
        seed_ = seed_ * 1664525u + 1013904223u;
        walks_[i] += k * (float(int32_t(seed_ >> 8) - (1 << 23)) * (1.0f / float(1 << 23)) - walks_[i]);
        w[i] = walks_[i] * kSize[i] * 1.732f * sqrt((2.0f - k) / k);
    }
    // Its vibrato comes late and slow, wider and quicker as the note lasts.
    const float late = clamp((age_ - 0.9f) * 0.625f, 0.0f, 1.0f), deep = late * late * (3.0f - 2.0f * late);
    flutter_ = wrap(flutter_ + step * (2.0f + 0.25f * min_of(age_, 3.0f)));
    const float more = vib_more_ > 0.0f ? vib_more_ * eased_in((age_ - 0.2f - 1.5f * vib_late_) * (1.0f / 0.45f)) : 0.0f;   // VIBRATO
    float cents = (17.0f * deep + 22.0f * more) * sin_turns(flutter_) + w[0] + w[1], oct = cents * (1.0f / 1200.0f);
    const float a = since_ * (1.0f / 0.085f), peak = (since_ - 0.11f) * (1.0f / 0.035f);
    if (a < 1.0f) oct -= under_ * (1.0f - a * a * (3.0f - 2.0f * a));
    if (since_ < 0.25f) oct += over_ * exp(-peak * peak);
    dt = clamp(dt * exp2(oct), 1e-5f, 0.2f);
    // Softer, purer; its breath falls faster than its note, and covers the start and the way from a note to the next.
    const float force = clamp(amp[n - 1] * velocity_ * 1.15f, 0.001f, 1.2f), level = 1.0f + 0.13f * deep * sin_turns(wrap(flutter_ + 0.9f)) + w[2];
    const float db = 8.686f * log(force), bright = clamp(1.0f + (db + 1.0f) * (1.0f / 9.0f) + w[3], 0.0f, 1.0f), hollow = clamp(0.35f + w[4], 0.0f, 1.0f) * bright;
    const float q = (since_ - 0.03f) * (1.0f / 0.03f), gust = under_ > 0.0f ? 1.6f * exp(-since_ * 20.0f) : since_ < 0.15f ? 0.7f * exp(-q * q) : 0.0f;
    const float air = (exp(0.7f * log(force)) * (1.0f + 1.5f * gust) + 0.25f * gust / max_of(amp[n - 1], 0.15f)) * (1.0f + 3.0f * breath_);
    const float to[5] = {(1.0f - bright) * level, (bright - hollow) * level, hollow * level, 0.21f * air * (1.0f / float(1 << 23)), 0.0f};
    float steps[4];
    const float inv = per(n);
    if (mix_[0] < 0.0f) for (int i = 0; i < 4; i++) mix_[i] = to[i];
    for (int i = 0; i < 4; i++) steps[i] = (to[i] - mix_[i]) * inv;
    phase_ = easydaw_shaku(x, n, &shaku_wave[0][0], phase_, dt, mix_, steps, &seed_, sing_);
    for (int i = 0; i < 4; i++) mix_[i] = to[i];
}

// ---- the choir's mouth ----


EASYDAW_SMALL_CODE void Mouth::render(float *x, uint32_t frames, float vowel, float loud) {
    // The formants (Hz) of A E I O U, 0, 5, 12 and 18 dB down, 150 to 420 Hz wide each side (simon's script), and what makes
    // each vowel as loud as A.
    struct Vowel { float f[4], level; };
    static constexpr Vowel kVowels[5] = {{{730.0f, 1190.0f, 2550.0f, 3400.0f}, 0.224f}, {{430.0f, 2050.0f, 2600.0f, 3500.0f}, 0.215f},
                                         {{270.0f, 2290.0f, 3010.0f, 3600.0f}, 0.198f}, {{450.0f, 820.0f, 2500.0f, 3300.0f}, 0.215f},
                                         {{310.0f, 750.0f, 2300.0f, 3200.0f}, 0.195f}};
    constexpr float kDown[4] = {1.0f, 0.562f, 0.251f, 0.126f}, kWide[4] = {150.0f, 185.0f, 285.0f, 420.0f}, kHalf = 0.5f * kRate;
    if (vowel < 0.0f) vowel = vowel_ < 0.0f ? 0.0f : vowel_;
    if (vowel_ < 0.0f) vowel_ = vowel;
    for (uint32_t done = 0; done < frames;) {          // (32 at a time: the formants glide by steps)
        const uint32_t n = frames - done < 32 ? frames - done : 32;
        const float inv = per(n), step = float(n) / kHalf;
        vowel_ += (1.0f - exp(-step * 30.0f)) * (vowel - vowel_);
        const float at = vowel_ * 3.999f;
        const int i = int(at);
        const float t = at - float(i), level = kVowels[i].level + t * (kVowels[i + 1].level - kVowels[i].level);
        float k[13];
        k[12] = level * 0.45f;
        for (int j = 0; j < 4; j++) {
            const float hz = kVowels[i].f[j] + t * (kVowels[i + 1].f[j] - kVowels[i].f[j]), f = 2.0f * sin_turns(0.5f * hz / kHalf), d = 2.0f * kWide[j] / hz;
            k[j] = f, k[4 + j] = 1.0f - f * (d + f), k[8 + j] = level * d * kDown[j] * (j == 0 ? 1.0f : -1.0f);
        }
        // Two more choirs, 8 and 13 ms late, each drawn along 9 cents either way.
        constexpr float kPace[2] = {0.61f, 0.83f}, kLate[2] = {192.0f, 312.0f}, kSway[2] = {32.0f, 24.0f};
        float late[2], lates[2];
        for (int j = 0; j < 2; j++) {
            late[j] = kLate[j] + kSway[j] * sin_turns(late_[j]);
            late_[j] = wrap(late_[j] + step * kPace[j]);
            lates[j] = (kLate[j] + kSway[j] * sin_turns(late_[j]) - late[j]) * inv;
        }
        easydaw_ensemble(x + done, n, ring_, kRing - 1, &at_, late, lates, 0.85f, 0.35f);
        const float air = 0.03f * loud * (1.0f / float(1 << 23));
        easydaw_mouth(x + done, n, state_, &seed_, air_, (air - air_) * inv, k);
        air_ = air;
        done += n;
    }
    bool ok = true;
    float left = 0.0f;
    for (float v : state_) ok = ok && v - v == 0.0f, left += v < 0.0f ? -v : v;
    if (!ok) for (float &v : state_) v = 0.0f;
    rings_ = loud > 0.0f || left > 1e-5f;
}

// The PIANO's wooden board. Eight delays (12 to 41 ms) fed back through one another (a Hadamard matrix: nothing lost, all
// mixed), each darker and softer a turn: 0.9 s in the lows, 0.4 at 4 kHz, as the boards measured. Before them, the sound between
// 90 Hz and 3 kHz, smeared by three all-passes. Two sums of the eight, at right angles: one for the middle, one for the sides.
void Board::render(float *mono, float *side, uint32_t n, float feed) {
    static constexpr uint32_t kDelay[8] = {557, 727, 919, 1103, 1301, 1499, 1733, 1949}, kSmear[3] = {113, 211, 337};
    static constexpr float kOnce[8] = {0.9191f, 0.8957f, 0.8700f, 0.8461f, 0.8211f, 0.7969f, 0.7691f, 0.7443f};   // (kept a turn, the lows)
    static constexpr float kDark[8] = {0.4564f, 0.5087f, 0.5551f, 0.5911f, 0.6236f, 0.6513f, 0.6795f, 0.7021f};   // (its one pole)
    static constexpr float kSmeared[3] = {0.6f, 0.6f, 0.55f};
    float sum = 0.0f;
    for (uint32_t done = 0; done < n;) {
        const uint32_t some = n - done < kChunk ? n - done : kChunk;
        float *const m = mono + done, *const s = side + done;
        float x[kChunk], late[kChunk], lines[8 * kChunk];
        easydaw_board_in(x, m, some, tone_, feed_, (feed - feed_) / float(some));
        feed_ = feed;
        for (int q = 0; q < 3; q++) {
            read(smear_[q], kSmears, at_ - kSmear[q], late, some);
            easydaw_smear(x, late, some, kSmeared[q]);
            write(smear_[q], kSmears, late, some);
        }
        for (int q = 0; q < 8; q++) read(ring_[q], kRing, at_ - kDelay[q], lines + q * kChunk, some);
        easydaw_board_dark(lines, some, kOnce, kDark, dark_), easydaw_board_dark(lines + 4 * kChunk, some, kOnce + 4, kDark + 4, dark_ + 4);
        easydaw_board_sums(m, s, lines, some);
        sum += easydaw_energy(s, some);
        easydaw_board_cross(lines, x, some);
        for (int q = 0; q < 8; q++) write(ring_[q], kRing, lines + q * kChunk, some);
        at_ += some, done += some;
    }
    if (!(sum - sum == 0.0f)) { clear(); enaga_clear(side, int(n)); return; }   // (broken: from silence, never kept)
    quiet_ = sum > 1e-9f * float(n) ? 0 : quiet_ + n;
    rings_ = quiet_ < 2 * kRing;                       // (all its delays gone round without a sound: over)
}

void Board::read(const float *ring, uint32_t size, uint32_t from, float *out, uint32_t n) {
    from &= size - 1;
    const uint32_t first = n < size - from ? n : size - from;
    __builtin_memcpy(out, ring + from, first * sizeof(float));
    if (first < n) __builtin_memcpy(out + first, ring, (n - first) * sizeof(float));
}

void Board::write(float *ring, uint32_t size, const float *x, uint32_t n) const {
    const uint32_t to = at_ & (size - 1), first = n < size - to ? n : size - to;
    __builtin_memcpy(ring + to, x, first * sizeof(float));
    if (first < n) __builtin_memcpy(ring, x + first, (n - first) * sizeof(float));
}

void Board::clear() {
    __builtin_memset(ring_, 0, sizeof ring_), __builtin_memset(smear_, 0, sizeof smear_);
    for (float &x : dark_) x = 0.0f;
    for (float &x : tone_) x = 0.0f;
    rings_ = false, quiet_ = 0, feed_ = 0.0f;
}

}  // namespace easydaw
