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

}  // namespace

namespace {
// CONTREBAS bowed: its body's six hills (62 Hz to 4 kHz: 2 sin(pi f / 24000), damping, level), as easydaw_cello_body takes them.
struct UprightBody {
    float k[18];
    constexpr UprightBody() : k{} {
        constexpr float f[6] = {0.016178f, 0.031198f, 0.047965f, 0.092402f, 0.334523f, 1.022717f}, d[6] = {0.2f, 0.2f, 0.2758f, 0.2f, 0.3971f, 0.8f},
                        a[6] = {-0.7031f, 1.3772f, 1.1620f, 0.4805f, -0.8573f, -0.09f};
        for (int i = 0; i < 6; i++) k[i] = f[i], k[6 + i] = 1.0f - f[i] * (d[i] + f[i]), k[12 + i] = a[i];
    }
};
constexpr UprightBody kUprightBody;
// Its level, dB, from C1, two semitones a step.
constexpr float kUprightEven[24] = {-8.5f, -9.4f, -9.4f, -8.3f, -9.7f, -12.8f, -12.3f, -10.7f, -11.3f, -13.2f, -15.0f, -17.5f,
                                    -13.4f, -8.6f, -10.8f, -14.0f, -12.2f, -9.1f, -6.4f, -4.4f, -6.6f, -10.4f, -8.6f, -7.0f};
constexpr float kNoise = 1.0f / float(1 << 23);
inline float next_noise(uint32_t &seed) { seed = seed * 1664525u + 1013904223u; return float(int32_t(seed >> 8) - (1 << 23)) * kNoise; }
}  // namespace

EASYDAW_STEP_CODE void BassVoice::note_on(float hz, float velocity) {
    if (model_ == 6) {                                 // 8B BASSE: the 8 BITS voice, held on: it glides (40 ms)
        if (chip_set_ != nullptr) chip_v_.start(chip_set_, hz, velocity, -1, chip_v_.gate(), 0.04f);
        return;
    }
    const float dt_was = target_dt_ * exp2(slide_ * slide_left_ * slide_left_ * (3.0f - 2.0f * slide_left_));
    target_dt_ = hz / rate();
    if (model_ == 4 && demo_bow == 1) {
        const bool linked = (stage_ == kAttack || stage_ == kHold || since_ < 0.06f) && stage_ != kIdle && amp_ > 0.2f;
        velocity_ = velocity;
        start_bow(linked, linked && dt_was < target_dt_ * 1.01f && dt_was > target_dt_ * 0.99f, dt_was);
        return;
    }
    const bool legato = gate();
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
    if (model_ == 4) {                             // plucked by a finger: the string pulled aside (a round shape, a
        float len = 1.0f / (target_dt_ > 1e-5f ? target_dt_ : 1e-5f);   // breath of noise), softened twice
        while (len > float(kString - 4)) len *= 0.5f;
        // FORME: plucked nearer the bridge (nasal); CLAQUE: a harder finger (brighter).
        const uint32_t n = uint32_t(len), at0 = uint32_t(float(n) * (0.25f - 0.2f * clamp(shape_, 0.0f, 1.0f))), at = at0 > 0 ? at0 : 1;
        const float soft = half_pole(clamp(0.15f + 0.2f * snap_, 0.1f, 0.6f));   // (made at 48 kHz)
        float lp1 = 0.0f, lp2 = 0.0f;
        enaga_scale(string_, int(kString), 0.15f);     // (what still rings fades into the new pluck)
        static_assert((kString & (kString - 1)) == 0, "kString: a power of two (masks, no division)");
        // One pass (the shape starts and ends at 0: nothing to wrap), slopes by multiplication: it took twice round with a
        // division a sample, up to 3,200 turns at the note's start (a CPU spike on every note, simon).
        const float bowed = snap_ > 1.2f ? (snap_ > 2.0f ? 1.0f : (snap_ - 1.2f) * 1.25f) : 0.0f;   // (bowed: a softer start)
        const float up = 1.0f / float(at), down = 1.0f / float(n - at), gain = (0.6f + 0.4f * velocity) * (1.0f - 0.8f * bowed);
        const uint32_t from = string_at_ + kString - n;
        if (demo_bow == 2) {                           // the string's slope, as the bridge feels it: its body does the rest
            const float p = float(at) * down * float(n - at) / float(n), g = 1.0f - exp(-6.2831853f * demo_b[3] * (0.6f + 0.6f * velocity) / rate());
            for (uint32_t i = 0; i < n + 24; i++) {
                const float shape = i < at ? 1.0f - p : i < n ? -p : 0.0f;
                lp1 += g * (shape - lp1), lp2 += g * (lp1 - lp2);
                string_[(from + i) & (kString - 1)] += lp2 * gain;
            }
            hair_ = 1.0f;
        }
        uint32_t seed = seed_;
        for (uint32_t i = 0; i < n && demo_bow != 2; i++) {
            float shape = i < at ? float(i) * up : float(n - i) * down;
            seed = seed * 1664525u + 1013904223u;
            shape += 0.04f * float(int32_t(seed >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
            lp1 += soft * (shape - lp1);
            lp2 += soft * (lp1 - lp2);
            string_[(from + i) & (kString - 1)] += (lp2 - 0.5f) * gain;
        }
        seed_ = seed;
        touch_ = 0.0f;
        bow_phase_ = 0.0f;
        damp_ = exp(-1.2f / (1.8f * (hz > 20.0f ? hz : 20.0f)));   // each pass: rings about 2 s, low or high
    }
    // A new note (not legato) starts from silence, cleanly; what was sounding is carried on as an offset that fades
    // in about 3 ms, so the wave never jumps (no click).
    offset_ = last_;
    amp_ = 0.0f;
    phase_ = sub_phase_ = 0.0f;
    enaga_oscillator_reset(&osc_, 0.0f), enaga_oscillator_reset(&sub_osc_, 0.0f);
    if (model_ == 6) offset_ = 0.0f, rise_ = 0.0f;   // 8B BASSE: its filter goes on through the new note (no jump), the sweep comes in
    else ic1_ = ic2_ = 0.0f;
    tone1_ = tone2_ = 0.0f;
}

void BassVoice::set_cutoff(float amount) {
    const float to = 60.0f * exp2(5.0f * clamp(amount, 0.0f, 1.3f));   // 60 Hz to 5.4 kHz
    cutoff_base_ += (stage_ == kIdle ? 1.0f : 0.4f) * (to - cutoff_base_);   // (turned under a note: a glide)
}

void BassVoice::note_off() {
    if (model_ == 6) chip_v_.note_off();
    if (stage_ != kIdle) stage_ = kRelease, since_ = 0.0f;
}

// demo_b[0]: 0 the slowest bow to 1 the finger.
void BassVoice::start_bow(bool linked, bool again, float dt_was) {
    const float s = clamp(demo_b[0], 0.0f, 1.0f), fast = s < 0.5f ? 0.0f : 2.0f * s - 1.0f;
    for (float &o : own_) o = next_noise(seed_);
    if (!linked) {
        offset_ = last_;
        for (float &b : body_) b = 0.0f;
        amp_ = 0.0f, bow_phase_ = 0.0f, hair_ = 1.0f, age_ = 0.0f, swell_ = 1.0f, turn_ = 1.0f, string_was_ = -1.0f, rub_was_ = 0.0f, slide_left_ = 0.0f;
        up_ = 1.0f / (0.09f * exp2(1.6f * (0.5f - s)) * rate());
    } else {
        slide_ = again ? 0.0f : log2(dt_was / target_dt_), slide_left_ = 1.0f;
        slide_step_ = 1.0f / (0.030f * exp2(-2.4f * s));                    // 30 ms to 6
        turn_ = 0.0f, turn_step_ = 1.0f / (0.24f * exp2(-2.4f * s));        // 240 ms to 45
        give_ = (again ? 0.75f : 0.6f) - 0.3f * fast, rub_ = 1.3f - 0.7f * fast, shake_ = 0.08f * (1.0f - fast);
        hair_ = again ? 0.5f * (1.0f - fast) : 0.0f, age_ = min_f(age_, 0.25f);
        up_ = 1.0f / (0.03f * rate());
    }
    stage_ = kAttack, since_ = 1.0f;
    dt_ = target_dt_;
}

void BassVoice::render_bowed(float *out, uint32_t frames) {
    if (frames > ENAGA_BLOCK_FRAMES) {
        render_bowed(out, ENAGA_BLOCK_FRAMES);
        if (stage_ != kIdle) render_bowed(out + ENAGA_BLOCK_FRAMES, frames - ENAGA_BLOCK_FRAMES);
        return;
    }
    float gate[ENAGA_BLOCK_FRAMES], x[ENAGA_BLOCK_FRAMES], amp = amp_;
    const float let = keep(0.07f * (1.0f + 30.0f * release_ * release_), rate()), step = float(frames) / rate(), inv = 1.0f / float(frames ? frames : 1);
    uint32_t n = 0;
    for (; n < frames; n++) {
        if (stage_ == kRelease) { amp *= let; if (amp < 1e-4f) { amp = 0.0f, stage_ = kIdle; break; } }
        else amp += up_, amp = amp > 1.0f ? 1.0f : amp;
        gate[n] = amp * amp * (3.0f - 2.0f * amp);
    }
    amp_ = amp;
    age_ += step, since_ += stage_ == kRelease ? step : 0.0f;
    hair_ *= exp(-18.0f * exp2(2.0f * (demo_b[0] - 0.5f)) * step), swell_ *= exp(-1.5f * step);
    slide_left_ = slide_left_ > slide_step_ * step ? slide_left_ - slide_step_ * step : 0.0f;
    swing_at_ += 5.0f * step, swing_at_ -= swing_at_ >= 1.0f ? 1.0f : 0.0f;
    wander_ += 0.04f * (0.7071f * next_noise(seed_) - wander_);
    const float vib = clamp((age_ - 0.3f) * 2.0f, 0.0f, 1.0f) * sin_turns(swing_at_);
    float dt = dt_ * exp2(slide_ * slide_left_ * slide_left_ * (3.0f - 2.0f * slide_left_)) * (1.0f + 0.001f * own_[0] + 0.009f * wander_ + 0.0045f * vib), hill = 0.0f;
    if (turn_ < 1.0f) {
        turn_ = min_f(turn_ + step * turn_step_, 1.0f);
        const float u = turn_ < 0.25f ? turn_ * 4.0f : (1.0f - turn_) * 1.3333f;
        hill = u * u * (3.0f - 2.0f * u);
        dt *= 1.0f + shake_ * hill * next_noise(seed_);
    }
    dt = clamp(dt, 1e-5f, 0.45f);
    enaga_oscillator o;
    enaga_clear(x, int(n));
    enaga_oscillator_reset(&o, bow_phase_);
    enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SAW, dt, 1.0f / dt, 1.0f, 0.5f);
    bow_phase_ += float(n) * dt, bow_phase_ -= float(int(bow_phase_));
    const float at = clamp(6.0f * log2(dt * (rate() / 32.703f)), 0.0f, 22.99f);
    const int i = int(at);
    const float even = exp(0.1151293f * (kUprightEven[i] + (at - float(i)) * (kUprightEven[i + 1] - kUprightEven[i]))) * (1.0f + 1.2f * wander_ + 0.06f * vib + 0.12f * (1.0f - swell_));
    const float left = even * (1.0f - give_ * hill);
    if (string_was_ < 0.0f) string_was_ = left;
    easydaw_ramp(x, n, string_was_, (left - string_was_) * inv);
    string_was_ = left;
    const float string = clamp(0.4f + 0.7f * velocity_ - 0.3f * hair_, 0.2f, 1.0f), rub = rub_ * hill;
    easydaw_cello_body(x, n, body_, &seed_, string * (2.0f - string), even * kNoise * (0.03f + 0.16f * hair_ + demo_b[1] * rub), kUprightBody.k);
    if (rub > 0.0f || rub_was_ > 0.0f) {               // the rub itself, between 500 Hz and 3 kHz
        float g = rub_was_, r0 = rub_at_[0], r1 = rub_at_[1], r2 = rub_at_[2];
        const float d = (rub - rub_was_) * inv * demo_b[2];
        g *= demo_b[2];
        for (uint32_t k = 0; k < n; k++) {
            const float w = next_noise(seed_);
            r0 += 0.32f * (w - r0), r1 += 0.32f * (r0 - r1), r2 += 0.11f * (r1 - r2);
            x[k] += g * (r1 - r2);
            g += d;
        }
        rub_at_[0] = r0, rub_at_[1] = r1, rub_at_[2] = r2, rub_was_ = rub;
    }
    amp_stage(x, n, clamp(drive_ + disto_, 0.0f, 1.0f));
    float os[2] = {offset_, last_};
    easydaw_gain_out(out, x, gate, n, demo_b[3] * velocity_, 0.986f, os);
    offset_ = os[0] < 1e-6f && os[0] > -1e-6f ? 0.0f : os[0], last_ = os[1];
    if (stage_ == kIdle) last_ = offset_ = 0.0f;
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
    const float kAttackStep = 1.0f / ((0.004f + 0.25f * attack_ * attack_) * rate());   // 4 ms up (ATTAQUE: up to 254 ms)
    const float release_keep = keep(0.05f * (1.0f + 30.0f * release_ * release_), rate());
    const float glide = 1.0f - keep(clamp(glide_s_, 0.002f, 1.0f), rate());   // 45 ms as made, to get most of the way
    const float touch_rate = half_pole(0.004f / (1.0f + 40.0f * attack_ * attack_));   // (made at 48 kHz)
    constexpr float kBody = 0.026178f;                 // 2 sin(pi 100 / 24000): a low, wide resonance under the string
    constexpr float kLoop = half_pole(0.4f);           // the loop's darkening each pass (0.4 at 48 kHz)
    constexpr uint32_t mask = kString - 1;
    static_assert((kString & mask) == 0, "kString: a power of two");
    float *const string = string_;
    const float target = target_dt_, more_body = 0.6f + 3.0f * reson_;
    const float sub_amount = sub_, sync = sync_, width = width_, level = 0.91f * velocity_;   // (1.1 at 48 kHz: a little louder at 24, levelled)
    // The level, sample by sample (and where it ends, faded out).
    float amp = amp_, gate[ENAGA_BLOCK_FRAMES];
    int stage = stage_;
    const bool released = stage == kRelease;
    uint32_t n = 0;
    for (; n < frames; n++) {
        if (stage == kAttack) {
            amp += kAttackStep;
            if (amp >= 1.0f) amp = 1.0f, stage = kHold;
        } else if (stage == kRelease) {
            amp *= release_keep;
            if (amp < 1e-4f) { amp = 0.0f, stage = kIdle; break; }   // (the string itself still rings: not heard)
        }
        gate[n] = stage == kRelease ? amp : 1.0f;
    }
    // The pitch: where the glide is at the middle of the block, the string's length and tone for it.
    float dt = dt_;
    const float stay = enaga::dsp::exp2(float(frames) * enaga::dsp::log2(1.0f - glide));
    const float mid = target + (dt - target) * enaga::dsp::sqrt(stay);
    dt = target + (dt - target) * stay;
    float len = 1.0f / (mid > 1e-5f ? mid : 1e-5f) - (1.0f - kLoop) / kLoop;   // (less the loop's filter's delay)
    while (len > float(kString - 4)) len *= 0.5f;
    len = len < 2.0f ? 2.0f : len;
    const uint32_t whole = uint32_t(len);
    const float f = 1.0f - (len - float(whole));       // between whole + 1 and whole frames back
    const float c = half_pole(clamp(6.0f * (0.5f * mid) * 6.2832f, 0.01f, 0.5f));   // (as at 48 kHz: mid there is half)
    const float damp = released ? 0.985f + (damp_ - 0.985f) * release_ : damp_;   // (let go: a hand on it; RELACHE lifts the hand)
    // CLAQUE past 0.6 of its way (simon: from pizzicato to the bow, as the GUITARE's MARTEAU): while held a bow keeps
    // pushing a sawtooth (a bowed string's own shape) into the string, coming in over about a tenth of a second.
    const float bow_to = released || stage == kIdle ? 0.0f : snap_ > 1.2f ? (snap_ > 2.0f ? 1.0f : (snap_ - 1.2f) * 1.25f) : 0.0f;
    const float bow_from = bow_now_, bow_step = (bow_to - bow_from) * eased(0.05f, 2 * frames) / float(frames > 0 ? frames : 1);
    bow_now_ = bow_from + (bow_to - bow_from) * eased(0.05f, 2 * frames);
    if (bow_now_ < 1e-4f && bow_to == 0.0f) bow_now_ = 0.0f;
    // The string: read a turn back, each pass darker (a gut string, a thumb) and quieter (let go: much quicker); a low
    // body under it; then darker still, as much for every note (about its 6th harmonic); the finger's soft start.
    float prev = string_prev_, body_low = body_low_, body_band = body_band_, tone1 = tone1_, tone2 = tone2_, touch = touch_;
    uint32_t at = string_at_;
    float z[ENAGA_BLOCK_FRAMES], push[ENAGA_BLOCK_FRAMES];
    if (bow_from > 0.0f || bow_to > 0.0f) {           // (the bow's saw first, its own short loop)
        float bs[2] = {bow_from, bow_phase_};
        easydaw_bow(push, n, bs, mid, bow_step, kBowPush);   // (loops.ti.c)
        bow_phase_ = bs[1];
    } else {
        for (uint32_t i = 0; i < n; i++) push[i] = 0.0f;
    }
    if (demo_bow == 2) {
        const float loop = demo_b[4];
        float len2 = 1.0f / (mid > 1e-5f ? mid : 1e-5f) - (1.0f - loop) / loop;
        while (len2 > float(kString - 4)) len2 *= 0.5f;
        const uint32_t w2 = uint32_t(len2);
        float us[6] = {prev, 0.0f, 0.0f, tone1, tone2, touch};
        easydaw_upright(z, push, n, string, mask, &at, w2, 1.0f - (len2 - float(w2)), loop, released ? demo_b[7] + (damp_ - demo_b[7]) * release_ : damp_, 0.0f, 1.0f, 0.0f, 0.25f, us);
        string_prev_ = us[0], tone1_ = us[3], tone2_ = us[4], touch_ = us[5];
        const float a6 = clamp(6.0f * log2(mid * (rate() / 32.703f)), 0.0f, 22.99f);
        const int i6 = int(a6);
        const float even = exp(0.1151293f * (kUprightEven[i6] + (a6 - float(i6)) * (kUprightEven[i6 + 1] - kUprightEven[i6])));
        for (uint32_t i = 0; i < n; i++) z[i] *= even;
        easydaw_cello_body(z, n, body_, &seed_, 0.95f, kNoise * (even * demo_b[5] * hair_), kUprightBody.k);
        hair_ *= exp(-float(n) / (demo_b[6] * rate()));
    } else {
    float us[6] = {prev, body_low, body_band, tone1, tone2, touch};
    easydaw_upright(z, push, n, string, mask, &at, whole, f, kLoop, damp, kBody, c, more_body, touch_rate, us);   // (loops.ti.c)
    string_prev_ = us[0], body_low_ = us[1], body_band_ = us[2], tone1_ = us[3], tone2_ = us[4], touch_ = us[5];
    }
    string_at_ = at;
    if (sub_amount > 0.0f) {                           // SUB: a sine an octave down, following the string
        sub_phase_ = easydaw_sine_add(z, n, sub_phase_, 0.5f * mid, 0.5f * sub_amount);   // (loops.ti.c)
    }
    if (sync > 0.0f || width > 0.0f) {                 // SYNC, LARGEUR ONDE: a synth's wave over the string, fading with it
        float ws[2] = {phase_, sync_phase_};
        easydaw_string_wave(z, n, ws, mid, sync, width);   // (loops.ti.c)
        phase_ = ws[0], sync_phase_ = ws[1];
    }
    amp_stage(z, n, clamp(drive_ + disto_, 0.0f, 1.0f));
    // Out, with the gate and the level; the old note's last value fading (no click).
    float offset = offset_, last = last_;
    float os[2] = {offset, last};
    easydaw_gain_out(out, z, gate, n, level, 0.993f * 0.993f, os);   // (0.993 a frame at 48 kHz; loops.ti.c)
    offset = os[0], last = os[1];
    if (stage == kIdle) last = offset = 0.0f;
    amp_ = amp, dt_ = dt, stage_ = Stage(stage);
    offset_ = offset < 1e-6f && offset > -1e-6f ? 0.0f : offset, last_ = last;
}

void BassVoice::render_add(float *out, uint32_t frames) {
    if (model_ == 6) { chip_v_.render24(out, frames); return; }   // 8B BASSE (chip.cpp)
    if (!active()) return;
    if (model_ == 4 && demo_bow == 1) { render_bowed(out, frames); return; }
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
