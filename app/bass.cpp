#include "bass.hpp"
#include "block.hpp"
#include "loops.h"
#include "temp.hpp"

#include "fast.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

// The basses, CONTREBAS too, are worked out at half the rate (24 kHz, simon: optimised to the most, a bass lives in
// the lows), brought to 48 kHz by Groove::mix_bass. rate(): that rate. The constants made at 48 kHz are turned for it.
// A one-pole's coefficient made at 48 kHz, for 24 (the same cutoff): two steps in one.
constexpr float half_pole(float c) { return 1.0f - (1.0f - c) * (1.0f - c); }

// Each bass: its saw's, its sine's (same pitch) and its sub's (an octave down) levels, the filter's resonance
// (0 smooth to 1 squealing) and how far its envelope opens it (times), where the level settles while held,
// and how fast it falls there (s).
struct Model {
    float saw, sine, sub, resonance, sweep, sustain, decay;
};
constexpr Model kModels[7] = {
    {0.55f, 0.0f, 0.65f, 0.15f, 0.4f, 0.8f, 0.15f},     // BASSE: plain, round (simon: neutral, the squelch is ACIDE's)
    {0.9f, 0.0f, 0.15f, 0.7f, 1.5f, 0.7f, 0.12f},       // ACIDE (simon: a little less envelope and resonance)
    {0.0f, 0.85f, 0.45f, 0.1f, 0.2f, 0.9f, 0.3f},       // DOUCE
    {0.3f, 0.8f, 0.2f, 0.2f, 0.8f, 0.0f, 0.45f},        // CONTRE
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f},         // CONTREBAS: the string (its own way, below)
    {0.6f, 0.3f, 0.25f, 0.15f, 0.0f, 0.9f, 0.4f},       // TUBA: its filter follows its level (below)
    {0.0f, 0.0f, 0.0f, 0.5f, 1.6f, 0.8f, 0.25f},        // 8B BASSE: its own 8-bit wave (below), then the filter
};

float min_f(float a, float b) { return a < b ? a : b; }

float keep(float seconds, float rate) { return exp(-1.0f / (seconds * rate)); }

// CONTREBAS: its body's six hills (62 Hz to 4 kHz: 2 sin(pi f / 24000), damping, level), fitted to a real one's bowed notes.
struct UprightBody {
    float k[18];
    constexpr UprightBody() : k{} {
        constexpr float f[6] = {0.016178f, 0.031198f, 0.047965f, 0.092402f, 0.334523f, 1.022717f}, d[6] = {0.2f, 0.2f, 0.2758f, 0.2f, 0.3971f, 0.8f},
                        a[6] = {-0.7031f, 1.3772f, 1.1620f, 0.4805f, -0.8573f, -0.09f};
        for (int i = 0; i < 6; i++) k[i] = f[i], k[6 + i] = 1.0f - f[i] * (d[i] + f[i]), k[12 + i] = a[i];
    }
};
constexpr UprightBody kUprightBody;
// Its level, dB, from C1, two semitones a step (its hills would make one note jump out of the next).
constexpr float kUprightEven[24] = {-8.5f, -9.4f, -9.4f, -8.3f, -9.7f, -12.8f, -12.3f, -10.7f, -11.3f, -13.2f, -15.0f, -17.5f,
                                    -13.4f, -8.6f, -10.8f, -14.0f, -12.2f, -9.1f, -6.4f, -4.4f, -6.6f, -10.4f, -8.6f, -7.0f};
EASYDAW_SMALL_CODE float upright_even(float dt, float rate) {
    const float at = clamp(6.0f * log2(dt * (rate / 32.703f)), 0.0f, 22.99f);
    const int i = int(at);
    return exp(0.1151293f * (kUprightEven[i] + (at - float(i)) * (kUprightEven[i + 1] - kUprightEven[i])));
}
constexpr float kNoise = 1.0f / float(1 << 23);
inline float next_noise(uint32_t &seed) { seed = seed * 1664525u + 1013904223u; return float(int32_t(seed >> 8) - (1 << 23)) * kNoise; }
// 0 to 1 to 0, eased.
inline float eased_hill(float u) { return u * u * (3.0f - 2.0f * u); }

}  // namespace

EASYDAW_STEP_CODE void BassVoice::note_on(float hz, float velocity) {
    if (model_ == 6) {                                 // 8B BASSE: the 8 BITS voice, held on: it glides (40 ms)
        if (chip_set_ != nullptr) chip_v_.start(chip_set_, hz, velocity, -1, chip_v_.gate(), 0.04f);
        return;
    }
    const float dt_was = target_dt_ * exp2(slide_ * eased_hill(slide_left_));
    target_dt_ = hz / rate();
    if (model_ == 4 && stroke_ < kPlucked) {
        const bool linked = bowed_ && amp_ > 0.2f && (gate() || (stage_ == kRelease && since_ < 0.06f));
        velocity_ = velocity;
        start_bow(linked, dt_was);
        return;
    }
    slide_left_ = 0.0f;
    const bool legato = gate() && !(model_ == 4 && bowed_);
    if (legato && model_ != 3 && model_ != 4) return;   // legato: glide to it, the envelopes carry on (not plucked)
    // Plucked (CONTRE, CONTREBAS): plucked again, and with GLISSE turned up past its start the pitch slides there
    // from the note still held (as made and below: straight to it, as before).
    if (!(legato && glide_s_ > 0.05f)) dt_ = target_dt_;
    velocity_ = velocity;
    filter_env_ = bite_ = 1.0f;
    bite_low_ = 0.0f;
    stage_ = kAttack;
    scoop_ = 1.0f;
    blat_ = model_ == 5 ? snap_ : 1.0f;            // TUBA: CLAQUE, its blat (0 none, 1 as made, 2 more)
    blip_ = blip_len_ = model_ >= 6 ? uint32_t(0.03f * snap_ * rate()) : 0;   // 8 BITS: CLAQUE, a chip's "pew" (up to 60 ms)
    { const float steps = dac_.steps; dac_ = ChipDac(); dac_.set_steps(steps); }   // (8 BITS: the converter afresh, its levels kept; the old sound carried by offset_)
    if (model_ == 4) pluck(hz, velocity);
    // A new note (not legato) starts from silence, cleanly; what was sounding is carried on as an offset that fades
    // in about 3 ms, so the wave never jumps (no click).
    offset_ = last_;
    amp_ = 0.0f;
    phase_ = sub_phase_ = 0.0f;
    enaga_oscillator_reset(&osc_, 0.0f), enaga_oscillator_reset(&sub_osc_, 0.0f);
    if (model_ == 6) offset_ = 0.0f, rise_ = 0.0f;   // 8B BASSE: its filter goes on through the new note (no jump), the sweep comes in
    else ic1_ = ic2_ = 0.0f;
}

void BassVoice::set_cutoff(float amount) {
    const float to = 60.0f * exp2(5.0f * clamp(amount, 0.0f, 1.3f));   // 60 Hz to 5.4 kHz
    cutoff_base_ += (stage_ == kIdle ? 1.0f : 0.4f) * (to - cutoff_base_);   // (turned under a note: a glide)
}

void BassVoice::note_off() {
    if (model_ == 6) chip_v_.note_off();
    if (stage_ != kIdle && stage_ != kRelease) stage_ = kRelease, since_ = 0.0f;
}

// CONTREBAS plucked: the string's slope as the bridge feels it, two flat pieces (the finger between them), softened twice.
EASYDAW_STEP_CODE void BassVoice::pluck(float hz, float velocity) {
    float len = 1.0f / (target_dt_ > 1e-5f ? target_dt_ : 1e-5f);
    while (len > float(kString - 32)) len *= 0.5f;
    // FORME: plucked nearer the bridge (nasal).
    const uint32_t n = uint32_t(len), at0 = uint32_t(float(n) * (0.25f - 0.2f * clamp(shape_, 0.0f, 1.0f))), at = at0 > 0 ? at0 : 1;
    const float soft = 1.0f - exp(-1.0471976f * (0.6f + 0.6f * velocity));   // (4 kHz at full force)
    const float up = float(at) / float(n), gain = 1.25f * (0.6f + 0.4f * velocity) * enaga::dsp::sqrt(0.1875f / (up * (1.0f - up))), high = gain * (1.0f - up), low = -gain * up;
    enaga_scale(string_, int(kString), bowed_ ? 0.0f : 0.15f);   // (what still rings fades into the new pluck)
    static_assert((kString & (kString - 1)) == 0, "kString: a power of two (masks, no division)");
    const uint32_t from = string_at_ + kString - n;
    float lp1 = 0.0f, lp2 = 0.0f;
    for (uint32_t i = 0; i < n + 24; i++) {            // (its last edge, softened, goes on into the next turn)
        const float slope = i < at ? high : i < n ? low : 0.0f;
        lp1 += soft * (slope - lp1);
        lp2 += soft * (lp1 - lp2);
        string_[(from + i) & (kString - 1)] += lp2;
    }
    touch_ = 0.0f, string_prev_ = 0.0f;
    damp_ = exp(-1.2f / (1.8f * (hz > 20.0f ? hz : 20.0f)));   // each pass: rings about 2 s, low or high
    hair_ = 1.0f, hair_rate_ = 40.0f;                  // (the finger leaving the string: a short scrape)
    for (float &b : body_) b = 0.0f;
    bowed_ = false;
}

// CONTREBAS bowed: a note after a silence, or (linked) the same stroke going on into the next one.
EASYDAW_STEP_CODE void BassVoice::start_bow(bool linked, float dt_was) {
    const float s = clamp(stroke_ * (1.0f / kFinger), 0.0f, 1.0f), fast = s < 0.5f ? 0.0f : 2.0f * s - 1.0f, slow = 0.25f * attack_ * attack_;
    own_ = next_noise(seed_);
    if (linked) {
        const bool again = dt_was < target_dt_ * 1.01f && dt_was > target_dt_ * 0.99f;
        slide_ = again ? 0.0f : log2(dt_was / target_dt_), slide_left_ = 1.0f;
        slide_step_ = 1.0f / (0.030f * exp2(-2.4f * s) + (glide_s_ > 0.05f ? 2.0f * glide_s_ : 0.0f));   // 30 ms to 6 (GLISSE: longer)
        turn_ = 0.0f, turn_step_ = 1.0f / (0.24f * exp2(-2.4f * s));                                     // 240 ms to 45
        give_ = (again ? 0.75f : 0.6f) - 0.3f * fast, rub_ = 1.3f - 0.7f * fast, shake_ = 0.08f * (1.0f - fast);
        hair_ = again ? 0.5f * (1.0f - fast) : 0.0f, age_ = min_f(age_, 0.25f);
        up_ = 1.0f / ((0.03f + slow) * rate());
    } else {
        offset_ = last_;
        for (float &b : body_) b = 0.0f;
        amp_ = bow_phase_ = sub_phase_ = phase_ = age_ = 0.0f, hair_ = swell_ = turn_ = 1.0f;
        string_was_ = -1.0f, rub_was_ = slide_left_ = 0.0f;
        up_ = 1.0f / ((0.09f * exp2(0.8f - 1.6f * s) + slow) * rate());
    }
    hair_rate_ = 18.0f * exp2(2.0f * s - 1.0f);
    stage_ = kAttack, since_ = 1.0f;
    dt_ = target_dt_;
    bowed_ = true;
}

// DISTO OSC (and the track's GRAS): a bass amp (simon): the bass stays whole, clean, and a tube growls beside it, above its
// lows, through a speaker. Turned, it glides; at 0 nothing is done.
void BassVoice::amp_stage(float *x, uint32_t n, float amount) {
    if (n == 0 || (amount <= 0.0f && tube_[4] < 1e-4f)) {
        tube_[4] = tube_[5] = 0.0f;
        return;
    }
    const float inv = 1.0f / float(n), drive = 1.5f + amount * (6.0f + 22.0f * amount);
    if (tube_[5] == 0.0f) {                            // (coming in)
        tube_[0] = tube_[1] = tube_[2] = tube_in_ = tube_out_ = 0.0f;
        tube_[3] = drive, tube_[5] = 1.0f;
    }
    // The growl's level is a share of the bass's, more as it is turned up; the clean one gives it its room.
    const float share = amount * (1.3f - 0.7f * amount), room = 1.0f / (1.0f + 0.4f * share);
    float gain = tube_out_ > 1e-6f ? room * share * tube_in_ / tube_out_ : 0.0f;
    const float most = 1.8f * share * tube_in_ * inv;   // (driven hard, the tube is a square: its edges, alone, no higher than the bass)
    gain = gain > most ? most : gain;
    const float set[5] = {0.05f, 0.5f, 0.3f * (drive - tube_[3]) * inv, 0.3f * (gain - tube_[4]) * inv, 0.3f * (room * (1.0f - 0.15f * amount) - tube_[5]) * inv};
    float sums[2] = {0.0f, 0.0f};
    easydaw_bass_amp(x, n, tube_, set, sums);          // (loops.ti.c)
    for (int i = 0; i < 3; i++) tube_[3 + i] += set[2 + i] * float(n);
    tube_in_ += 0.05f * (sums[0] - tube_in_), tube_out_ += 0.05f * (sums[1] - tube_out_);
}

// CLAQUE (simon: the attack alone, a little distorted): as a note starts, the bass folded over itself (a sine of it, several turns
// deep, fewer as it dies away), only what that makes above its lows laid over the bass, which gives it a little room and stays
// clean. Turned up it is louder, more broken and longer (6 ms to 21, by e). At 0 nothing is done.
void BassVoice::bite(float *x, uint32_t n) {
    constexpr float kFold[4] = {1.0f, 2.4f, 1.2f, 0.6f}, kLoud[4] = {1.0f, 0.8f, 0.9f, 0.6f};   // (BASSE, ACIDE, DOUCE, CONTRE: as loud as each is)
    const float a = 0.5f * snap_;
    if (a <= 0.0f || bite_ < 0.001f || n == 0 || model_ > 3) return;
    const float folds = kFold[model_] * (0.5f + 7.0f * a), level = kLoud[model_] * a, room = 0.6f * a;
    float state[2] = {bite_, bite_low_};
    easydaw_bass_bite(x, n, state, folds, level, room, keep(0.006f * exp2(1.8f * a), rate()));   // (loops.ti.c)
    bite_ = state[0], bite_low_ = state[1];
}

// The synthesized basses (all but CONTREBAS and the 8 BITS): a block at a time, through Enaga's band-limited
// oscillators, state-variable filter and soft clip (prebuilt for the unit), the envelopes per sample in short loops.
void BassVoice::render_synth(float *out, uint32_t frames) {
    const Model &m = kModels[model_];
    const float sustain = m.sustain;
    const float kAttackStep = 1.0f / ((0.004f + 0.25f * attack_ * attack_) * rate());   // 4 ms up (ATTAQUE: up to 254 ms)
    const float decay_keep = keep(m.decay, rate()), release_keep = keep(0.05f * (1.0f + 30.0f * release_ * release_), rate()), filter_keep = keep(clamp(sweep_s_, 0.02f, 2.0f), rate());
    const float k = 2.0f - 2.0f * clamp(m.resonance + 0.5f * clamp(wah_, 0.0f, 1.0f) + 0.5f * reson_, 0.0f, 0.98f);
    const float sweep = m.sweep + 2.5f * wah_;
    const float sub_gain = 1.0f + 2.0f * sub_, square = shape_;
    const float glide = 1.0f - keep(clamp(glide_s_, 0.002f, 1.0f), rate());   // 45 ms as made, to get most of the way
    float amp[ENAGA_BLOCK_FRAMES], x[ENAGA_BLOCK_FRAMES] = {};
    const uint32_t n = frames > ENAGA_BLOCK_FRAMES ? ENAGA_BLOCK_FRAMES : frames;
    const bool tuba = model_ == 5;
    float dt_now = dt_;
    const float env_start = filter_env_;
    {   // The level, the glide, the filter envelope (loops.ti.c: no branch, TI's cl6x).
        constexpr float scoop_keep = 0.9975f * 0.9975f, blat_keep = 0.9993f * 0.9993f;   // (0.9975 and 0.9993 a frame at 48 kHz)
        float st[5] = {amp_, dt_, filter_env_, scoop_, blat_};
        int32_t stage = stage_;
        const easydaw_bass_env_set set = {kAttackStep, sustain, decay_keep, release_keep, target_dt_, glide, filter_keep,
                                          scoop_keep, blat_keep, tuba};
        const bool ended = easydaw_bass_env(amp, x, n, st, &stage, &seed_, &set) != 0;
        amp_ = st[0], dt_ = st[1], filter_env_ = st[2], scoop_ = st[3], blat_ = st[4];
        stage_ = Stage(stage);
        if (ended) last_ = offset_ = 0.0f;
    }
    dt_now = dt_ * (tuba ? 1.0f - 0.04f * scoop_ : 1.0f);
    const float dt = clamp(dt_now, 0.0f, 0.49f), inv_dt = dt > 1e-6f ? reciprocal(dt) : 0.0f;
    const int count = int(n);
    // The oscillators all start from the block's phase (a saw, a square towards it, a sine, the sub), then it moves on.
    const enaga_oscillator start = osc_;
    // LARGEUR ONDE: the square brought in and thinner, swaying about 0.7 Hz.
    pwm_ = wrap(pwm_ + 0.7f * float(n) / rate());
    const float sq = square + (1.0f - square) * 0.6f * width_;
    const float pw = clamp(0.5f - 0.4f * width_ + 0.06f * width_ * sin_turns(pwm_), 0.06f, 0.5f);
    // SYNC: a second saw, restarted at each turn of the first, laid over it. The knob moves its pitch alone (simon): it is there
    // at one level from the first notches on, and the note's own wave stays under it (it took its place: the note itself was 50 dB down at the end).
    const float there = sync_ * 10.0f < 1.0f ? sync_ * 10.0f : 1.0f;
    const float sdt = clamp(dt * (1.0f + 3.0f * sync_), 0.0f, 0.45f), sinv = sdt > 1e-6f ? reciprocal(sdt) : 0.0f;
    if (m.saw > 0.0f) {
        enaga_oscillator o = start;
        if (sync_ > 0.0f) enaga_oscillator_sync_add(&sync_osc_, &sync_carry_, &start, dt, inv_dt, x, count, ENAGA_WAVE_SAW, sdt, sinv, 0.5f * there * m.saw * (1.0f - sq), 0.5f);
        enaga_oscillator_add(&o, x, count, ENAGA_WAVE_SAW, dt, inv_dt, m.saw * (1.0f - sq) * (1.0f - 0.35f * there), 0.5f);
        if (sq > 0.0f) {
            o = start;
            // (upside down: the saw rises as the pulse starts high, and mixed they cancelled the note itself around a third: -6 dB on
            // ACIDE. The basses with a sine keep it as it was: it holds their note.)
            enaga_oscillator_add(&o, x, count, ENAGA_WAVE_PULSE, dt, inv_dt, m.sine > 0.0f ? m.saw * sq : -m.saw * sq, pw);
        }
    } else if (sync_ > 0.0f) {
        enaga_oscillator_sync_add(&sync_osc_, &sync_carry_, &start, dt, inv_dt, x, count, ENAGA_WAVE_SAW, sdt, sinv, 0.3f * there * m.sine, 0.5f);
    }
    if (m.saw == 0.0f && width_ > 0.0f && m.sine > 0.0f) {   // DOUCE: LARGEUR ONDE brings a thin pulse in
        enaga_oscillator o = start;
        enaga_oscillator_add(&o, x, count, ENAGA_WAVE_PULSE, dt, inv_dt, 0.4f * m.sine * width_, pw);
    }
    if (m.sine > 0.0f) {                               // (FORME: the sine towards a square too)
        enaga_oscillator o = start;
        enaga_oscillator_add(&o, x, count, ENAGA_WAVE_SINE, dt, inv_dt, m.sine * (1.0f - square), 0.5f);
        if (square > 0.0f) {
            o = start;
            enaga_oscillator_add(&o, x, count, ENAGA_WAVE_PULSE, dt, inv_dt, 0.7f * m.sine * square, 0.5f);
        }
    }
    enaga_oscillator_advance(&osc_, count, dt);
    // Very low (two octaves down), the sub would only rumble: it fades out under 30 Hz.
    const float sub_hz = 0.5f * dt_now * rate(), sub_level = m.sub * sub_gain * clamp((sub_hz - 20.0f) * 0.1f, 0.0f, 1.0f);
    if (sub_level > 0.0f) enaga_oscillator_add(&sub_osc_, x, count, ENAGA_WAVE_SINE, 0.5f * dt, 2.0f * inv_dt, sub_level, 0.5f);
    else enaga_oscillator_advance(&sub_osc_, count, 0.5f * dt);
    // The low-pass, its cutoff following the filter envelope: new coefficients every 8 frames (a sixth of a
    // millisecond), so a resonant sweep never steps (a coarser stair clicks at the note's start).
    const float follow = clamp(__builtin_sqrtf(dt_now * rate() * (1.0f / 98.0f)), 0.5f, 2.0f);   // following the note a little
    const float keep8 = filter_keep * filter_keep * filter_keep * filter_keep, keep_8 = keep8 * keep8;
    enaga_svf s = {ic1_, ic2_};
    float env = env_start;
    for (uint32_t at = 0; at < n; at += 8) {
        const uint32_t m = n - at < 8 ? n - at : 8;
        const float env2 = env * env;
        float cutoff = (cutoff_base_ + (300.0f + 3.0f * cutoff_base_) * sweep * velocity_ * env2) * follow;
        if (tuba)                                      // louder: brassier; the blat brighter still
            cutoff = dt_now * rate() * (1.5f + 6.0f * amp[at] * velocity_ + 8.0f * blat_ * velocity_) * (0.5f + cutoff_base_ * (1.0f / 400.0f));
        const float g = tan_pi(min_f(cutoff, 0.45f * rate()) / rate());
        enaga_svf_coefficients c;
        c.a1 = 1.0f / (1.0f + g * (g + k)), c.a2 = g * c.a1, c.a3 = g * c.a2, c.k = k;
        enaga_svf_process(&s, &c, ENAGA_SVF_LOW, x + at, x + at, int(m));
        env *= keep_8;
    }
    ic1_ = s.s1, ic2_ = s.s2;
    amp_stage(x, n, clamp(drive_ + disto_, 0.0f, 1.0f));
    bite(x, n);
    if (tuba) {                                        // the buzz of the lips
        enaga_soft_clip_buffer(x, count, 1.8f);
        enaga_scale(x, count, 0.7f);
    }
    float offset = offset_, last = last_;
    if (offset == 0.0f && n > 0) {                     // (Enaga's block functions: quicker on the unit)
        enaga_mix_product(out, x, amp, count, velocity_);
        last = x[n - 1] * amp[n - 1] * velocity_;
    } else {
        float os[2] = {offset, last};
        easydaw_gain_out(out, x, amp, n, velocity_, 0.993f * 0.993f, os);   // (0.993 a frame at 48 kHz)
        offset = os[0], last = os[1];
        if (offset < 1e-6f && offset > -1e-6f) offset = 0.0f;
    }
    offset_ = offset, last_ = last;
}

// One frame of the string: a delay as long as the note (too low for it: an octave up), each pass a little darker
// and quieter (let go: much quicker, a hand on it).
void BassVoice::render_string(float *out, uint32_t frames) {
    if (frames > ENAGA_BLOCK_FRAMES) {                 // (more than a block: a block at a time)
        render_string(out, ENAGA_BLOCK_FRAMES);
        if (stage_ != kIdle) render_string(out + ENAGA_BLOCK_FRAMES, frames - ENAGA_BLOCK_FRAMES);
        return;
    }
    // In stages, each a short loop with its state in locals (simon: it cost twice the other basses): the level, the
    // string, then what is added only when asked (SUB, the wave, DISTO). The pitch glides by blocks.
    const float release_keep = keep((bowed_ ? 0.07f : 0.05f) * (1.0f + 30.0f * release_ * release_), rate());
    // The level, sample by sample (and where it ends, faded out). Plucked, it only falls once let go.
    const float up = bowed_ ? up_ : 1.0f / ((0.004f + 0.25f * attack_ * attack_) * rate());
    float amp = amp_, gate[ENAGA_BLOCK_FRAMES], z[ENAGA_BLOCK_FRAMES];
    int stage = stage_;
    const bool released = stage == kRelease;
    uint32_t n = 0;
    for (; n < frames; n++) {
        if (released) {
            amp *= release_keep;
            if (amp < 1e-4f) { amp = 0.0f, stage = kIdle; break; }   // (the string itself still rings: not heard)
        } else {
            amp += up;
            if (amp >= 1.0f) amp = 1.0f, stage = kHold;
        }
        gate[n] = released || bowed_ ? amp : 1.0f;
    }
    amp_ = amp, stage_ = Stage(stage);
    const float inv = 1.0f / float(n > 0 ? n : 1), step = float(frames) / rate();
    since_ += released ? step : 0.0f;
    float mid;                                         // the pitch now
    // The six hills: RESONANCE the low ones louder, FORME (bowed nearer the bridge) the high ones.
    float hills[18];
    for (int i = 0; i < 18; i++) hills[i] = kUprightBody.k[i];
    const float wood = 1.0f + 1.5f * reson_, bridge = bowed_ ? 1.0f + 1.5f * shape_ : 1.0f;
    hills[12] *= wood, hills[13] *= wood, hills[14] *= wood, hills[16] *= bridge, hills[17] *= bridge;
    hair_ *= exp(-hair_rate_ * step);
    if (bowed_) {
        age_ += step;
        swell_ *= exp(-1.5f * step);
        slide_left_ = slide_left_ > slide_step_ * step ? slide_left_ - slide_step_ * step : 0.0f;
        swing_ += 5.0f * step, swing_ -= swing_ >= 1.0f ? 1.0f : 0.0f;
        wander_ += 0.04f * (0.7071f * next_noise(seed_) - wander_);
        const float vib = clamp((age_ - 0.3f) * 2.0f, 0.0f, 1.0f) * sin_turns(swing_);
        mid = dt_ * exp2(slide_ * eased_hill(slide_left_)) * (1.0f + 0.001f * own_ + 0.009f * wander_ + 0.0045f * vib);
        float hill = 0.0f;
        if (turn_ < 1.0f) {                            // up in a quarter of the way, back in the rest
            turn_ = min_f(turn_ + step * turn_step_, 1.0f);
            hill = eased_hill(turn_ < 0.25f ? turn_ * 4.0f : (1.0f - turn_) * 1.3333f);
            mid *= 1.0f + shake_ * hill * next_noise(seed_);   // (the string slips under the bow: no clear pitch)
        }
        mid = clamp(mid, 1e-5f, 0.45f);
        enaga_oscillator o;
        enaga_clear(z, int(n));
        enaga_oscillator_reset(&o, bow_phase_);
        enaga_oscillator_add(&o, z, int(n), ENAGA_WAVE_SAW, mid, 1.0f / mid, 1.0f, 0.5f);
        bow_phase_ += float(n) * mid, bow_phase_ -= float(int(bow_phase_));
        // (its level before its body: from note to note what still rings there keeps its own)
        const float even = 0.66f * upright_even(mid, rate()) * (1.0f + 1.2f * wander_ + 0.06f * vib + 0.12f * (1.0f - swell_)), left = even * (1.0f - give_ * hill);
        if (string_was_ < 0.0f) string_was_ = left;
        easydaw_ramp(z, n, string_was_, (left - string_was_) * inv);
        string_was_ = left;
        const float string = clamp(0.4f + 0.7f * velocity_ - 0.3f * hair_, 0.2f, 1.0f), rub = 0.2f * rub_ * hill;
        easydaw_cello_body(z, n, body_, &seed_, string * (2.0f - string), even * kNoise * (0.03f + 0.16f * hair_ + 0.1f * rub_ * hill), hills);
        if (rub > 0.0f || rub_was_ > 0.0f) easydaw_rub(z, n, rub_at_, &seed_, 0.32f, 0.11f, rub_was_, (rub - rub_was_) * inv);   // (500 Hz to 3 kHz)
        rub_was_ = rub;
    } else {
        constexpr float kLoop = 0.62f;                 // the string's darkening each pass
        constexpr uint32_t mask = kString - 1;
        // The pitch: where the glide is at the middle of the block, the string's length for it.
        const float glide = 1.0f - keep(clamp(glide_s_, 0.002f, 1.0f), rate()), stay = enaga::dsp::exp2(float(frames) * enaga::dsp::log2(1.0f - glide));
        mid = target_dt_ + (dt_ - target_dt_) * enaga::dsp::sqrt(stay);
        dt_ = target_dt_ + (dt_ - target_dt_) * stay;
        float len = 1.0f / (mid > 1e-5f ? mid : 1e-5f) - (1.0f - kLoop) / kLoop;   // (less the loop's filter's delay)
        while (len > float(kString - 32)) len *= 0.5f;
        len = len < 2.0f ? 2.0f : len;
        const uint32_t whole = uint32_t(len);
        // The string: read a turn back, each pass darker and quieter (let go: much quicker, a hand on it; RELACHE lifts it).
        const float damp = released ? 0.985f + (damp_ - 0.985f) * release_ : damp_, even = upright_even(mid, rate());
        easydaw_upright(z, n, string_, mask, &string_at_, whole, 1.0f - (len - float(whole)), kLoop, damp, even, 0.25f / (1.0f + 2500.0f * attack_ * attack_), &string_prev_, &touch_);   // (loops.ti.c)
        easydaw_cello_body(z, n, body_, &seed_, 0.95f, 0.6f * kNoise * even * hair_, hills);
    }
    if (sub_ > 0.0f) sub_phase_ = easydaw_sine_add(z, n, sub_phase_, 0.5f * mid, 0.5f * sub_);   // SUB: a sine an octave down (loops.ti.c)
    if (sync_ > 0.0f || width_ > 0.0f) {               // SYNC, LARGEUR ONDE: a synth's wave over the string, fading with it
        float ws[2] = {phase_, sync_phase_};
        easydaw_string_wave(z, n, ws, mid, sync_, width_);   // (loops.ti.c)
        phase_ = ws[0], sync_phase_ = ws[1];
    }
    amp_stage(z, n, clamp(drive_ + disto_, 0.0f, 1.0f));
    // Out, with the gate and the level; the old note's last value fading (no click).
    float os[2] = {offset_, last_};
    easydaw_gain_out(out, z, gate, n, 0.91f * velocity_, 0.993f * 0.993f, os);   // (0.993 a frame at 48 kHz; loops.ti.c)
    if (stage_ == kIdle) os[0] = os[1] = 0.0f;
    offset_ = os[0] < 1e-6f && os[0] > -1e-6f ? 0.0f : os[0], last_ = os[1];
}

void BassVoice::render_add(float *out, uint32_t frames) {
    if (model_ == 6) { chip_v_.render24(out, frames); return; }   // 8B BASSE (chip.cpp)
    if (!active()) return;
    if (model_ == 4) { render_string(out, frames); return; }   // CONTREBAS
    if (model_ < 6) {
        for (uint32_t done = 0; done < frames; done += ENAGA_BLOCK_FRAMES) {
            render_synth(out + done, frames - done);
            if (stage_ == kIdle) break;
        }
        return;
    }
}

}  // namespace easydaw
