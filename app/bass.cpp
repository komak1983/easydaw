#include "bass.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

constexpr float kRate = float(ENAGA_SAMPLE_RATE);

// Each bass: its saw's, its sine's (same pitch) and its sub's (an octave down) levels, the filter's resonance
// (0 smooth to 1 squealing) and how far its envelope opens it (times), where the level settles while held,
// and how fast it falls there (s).
struct Model {
    float saw, sine, sub, resonance, sweep, sustain, decay;
};
constexpr Model kModels[9] = {
    {0.55f, 0.0f, 0.65f, 0.45f, 1.0f, 0.75f, 0.12f},    // BASSE
    {0.9f, 0.0f, 0.15f, 0.85f, 2.2f, 0.7f, 0.12f},      // ACIDE
    {0.0f, 0.85f, 0.45f, 0.1f, 0.2f, 0.9f, 0.3f},       // DOUCE
    {0.3f, 0.8f, 0.2f, 0.2f, 0.8f, 0.0f, 0.45f},        // CONTRE
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f},         // CONTREBAS: the string (its own way, below)
    {0.6f, 0.3f, 0.25f, 0.15f, 0.0f, 0.9f, 0.4f},       // TUBA: its filter follows its level (below)
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.8f, 0.25f},        // 8 BITS: CARRE, ONDE, ESCALIER (the old consoles' own way, below)
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.1f},
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.9f, 0.2f},
};

float min_f(float a, float b) { return a < b ? a : b; }

float keep(float seconds) { return exp(-1.0f / (seconds * kRate)); }

// The band-limiting correction for a saw's jump at phase 0 (polyBLEP).
float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

}  // namespace

void BassVoice::note_on(float hz, float velocity) {
    target_dt_ = hz / kRate;
    if (gate() && model_ != 3 && model_ != 4) return;   // legato: glide to it, the envelopes carry on (not plucked)
    dt_ = target_dt_;
    velocity_ = velocity;
    filter_env_ = 1.0f;
    stage_ = kAttack;
    scoop_ = 1.0f;
    blat_ = model_ == 5 ? snap_ : 1.0f;            // TUBA: CLAQUE, its blat (0 none, 1 as made, 2 more)
    blip_ = blip_len_ = model_ >= 6 ? uint32_t(0.03f * snap_ * kRate) : 0;   // 8 BITS: CLAQUE, a chip's "pew" (up to 60 ms)
    { const float steps = dac_.steps; dac_ = ChipDac(); dac_.set_steps(steps); }   // (8 BITS: the converter afresh, its levels kept; the old sound carried by offset_)
    if (model_ == 4) {                             // plucked by a finger: the string pulled aside (a round shape, a
        float len = 1.0f / (target_dt_ > 1e-5f ? target_dt_ : 1e-5f);   // breath of noise), softened twice
        while (len > float(kString - 4)) len *= 0.5f;
        // FORME: plucked nearer the bridge (nasal); CLAQUE: a harder finger (brighter).
        const uint32_t n = uint32_t(len), at0 = uint32_t(float(n) * (0.25f - 0.2f * clamp(shape_, 0.0f, 1.0f))), at = at0 > 0 ? at0 : 1;
        const float soft = clamp(0.15f + 0.2f * snap_, 0.1f, 0.6f);
        float lp1 = 0.0f, lp2 = 0.0f;
        for (uint32_t k = 0; k < kString; k++) string_[k] *= 0.15f;   // (what still rings fades into the new pluck)
        static_assert((kString & (kString - 1)) == 0, "kString: a power of two (masks, no division)");
        for (uint32_t k = 0, i = 0; k < 2 * n; k++, i = i + 1 < n ? i + 1 : 0) {     // twice round, so the softening wraps
            float shape = i < at ? float(i) / float(at) : float(n - i) / float(n - at);
            seed_ = seed_ * 1664525u + 1013904223u;
            shape += 0.04f * float(int32_t(seed_ >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
            lp1 += soft * (shape - lp1);
            lp2 += soft * (lp1 - lp2);
            if (k >= n) string_[(string_at_ + kString - n + i) & (kString - 1)] += (lp2 - 0.5f) * (0.6f + 0.4f * velocity);
        }
        touch_ = 0.0f;
        damp_ = exp(-1.2f / (1.8f * (hz > 20.0f ? hz : 20.0f)));   // each pass: rings about 2 s, low or high
    }
    // A new note (not legato) starts from silence, cleanly; what was sounding is carried on as an offset that fades
    // in about 3 ms, so the wave never jumps (no click).
    offset_ = last_;
    amp_ = 0.0f;
    phase_ = sub_phase_ = 0.0f;
    enaga_oscillator_reset(&osc_, 0.0f), enaga_oscillator_reset(&sub_osc_, 0.0f);
    ic1_ = ic2_ = 0.0f;
    tone1_ = tone2_ = 0.0f;
}

void BassVoice::set_cutoff(float amount) {
    cutoff_base_ = 60.0f * exp2(5.0f * clamp(amount, 0.0f, 1.0f));   // 60 Hz to 1.9 kHz
}

void BassVoice::note_off() {
    if (stage_ != kIdle) stage_ = kRelease;
}

// One frame of the string: a delay as long as the note (too low for it: an octave up), each pass a little darker
// and quieter (let go: much quicker, a hand on it).
float BassVoice::pluck(float dt) {
    float len = 1.0f / (dt > 1e-5f ? dt : 1e-5f) - 1.5f;   // (less the loop's filter's delay)
    while (len > float(kString - 4)) len *= 0.5f;
    float pos = float(string_at_) - len;
    while (pos < 0.0f) pos += float(kString);
    const uint32_t i = uint32_t(pos);
    const float f = pos - float(i), a = string_[i & (kString - 1)], b = string_[(i + 1) & (kString - 1)];
    const float y = a + (b - a) * f;
    const float damp = stage_ == kRelease ? 0.985f : damp_;
    string_prev_ += 0.4f * (y - string_prev_);         // each pass darker: a gut string, a thumb (not a pick)
    string_[string_at_] = damp * string_prev_;
    string_at_ = string_at_ + 1 < kString ? string_at_ + 1 : 0;
    // The body: a low, wide resonance (about 100 Hz) under the string.
    constexpr float kBody = 2.0f * 0.0131f;            // 2 sin(pi 100 / 48000)
    body_low_ += kBody * body_band_;
    body_band_ += kBody * (y - body_low_ - 0.7f * body_band_);
    // Then darker still, as much for every note (about its 6th harmonic), so it sounds the same up and down.
    const float c = clamp(6.0f * dt * 6.2832f, 0.01f, 0.5f);
    tone1_ += c * (y + (0.6f + 3.0f * reson_) * body_band_ - tone1_);   // RESONANCE: more of the body
    tone2_ += c * (tone1_ - tone2_);
    return tone2_;
}

// The synthesized basses (all but CONTREBAS and the 8 BITS): a block at a time, through Enaga's band-limited
// oscillators, state-variable filter and soft clip (prebuilt for the unit), the envelopes per sample in short loops.
void BassVoice::render_synth(float *out, uint32_t frames) {
    const Model &m = kModels[model_];
    const float sustain = m.sustain;
    const float kAttackStep = 1.0f / ((0.004f + 0.25f * attack_ * attack_) * kRate);   // 4 ms up (ATTAQUE: up to 254 ms)
    const float decay_keep = keep(m.decay), release_keep = keep(0.05f * (1.0f + 30.0f * release_ * release_)), filter_keep = keep(clamp(sweep_s_, 0.02f, 2.0f));
    const float k = 2.0f - 2.0f * clamp(m.resonance + 0.5f * clamp(wah_, 0.0f, 1.0f) + 0.5f * reson_, 0.0f, 0.98f);
    const float sweep = (m.sweep + 2.5f * wah_) * snap_ * snap_;
    const float drive_all = drive_ + disto_ > 1.0f ? 1.0f : drive_ + disto_, drive = 1.0f + 8.0f * drive_all, makeup = 1.0f / (1.0f + 1.5f * drive_all);
    const float sub_gain = 1.0f + 2.0f * sub_, square = shape_;
    const float glide = 1.0f - keep(clamp(glide_s_, 0.002f, 1.0f));   // 45 ms as made, to get most of the way
    float amp[ENAGA_BLOCK_FRAMES], x[ENAGA_BLOCK_FRAMES] = {};
    const uint32_t n = frames > ENAGA_BLOCK_FRAMES ? ENAGA_BLOCK_FRAMES : frames;
    const bool tuba = model_ == 5;
    float dt_now = dt_;
    const float env_start = filter_env_;
    for (uint32_t i = 0; i < n; i++) {                 // the level, the glide, the filter envelope
        switch (stage_) {
        case kAttack:
            amp_ += kAttackStep;
            if (amp_ >= 1.0f) { amp_ = 1.0f; stage_ = kHold; }
            break;
        case kHold: amp_ = sustain + (amp_ - sustain) * decay_keep; break;
        case kRelease:
            amp_ *= release_keep;
            if (amp_ < 1e-4f) { amp_ = 0.0f; stage_ = kIdle; last_ = offset_ = 0.0f; }
            break;
        case kIdle: break;
        }
        dt_ += (target_dt_ - dt_) * glide;
        if (tuba) {                                    // a quick blat (bright, a breath, a pitch kick), then round
            if (stage_ == kAttack) amp_ -= kAttackStep * 0.5f;   // (about 8 ms up)
            scoop_ *= 0.9975f;                          // the kick: from a little under, in about 10 ms
            blat_ *= 0.9993f;                           // about 30 ms
            seed_ = seed_ * 1664525u + 1013904223u;
            x[i] = 0.35f * blat_ * float(int32_t(seed_ >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
        }
        filter_env_ *= filter_keep;
        amp[i] = amp_;
    }
    dt_now = dt_ * (tuba ? 1.0f - 0.04f * scoop_ : 1.0f);
    const float dt = clamp(dt_now, 0.0f, 0.49f), inv_dt = dt > 1e-6f ? reciprocal(dt) : 0.0f;
    const int count = int(n);
    // The oscillators all start from the block's phase (a saw, a square towards it, a sine, the sub), then it moves on.
    const enaga_oscillator start = osc_;
    // LARGEUR ONDE: the square brought in and thinner, swaying about 0.7 Hz.
    pwm_ = wrap(pwm_ + 0.7f * float(n) / kRate);
    const float sq = square + (1.0f - square) * 0.6f * width_;
    const float pw = clamp(0.5f - 0.4f * width_ + 0.06f * width_ * sin_turns(pwm_), 0.06f, 0.5f);
    // SYNC: the saw (DOUCE: a sine laid over) from a second oscillator restarted at each turn of the first.
    const float sdt = clamp(dt * (1.0f + 3.0f * sync_), 0.0f, 0.45f), sinv = sdt > 1e-6f ? reciprocal(sdt) : 0.0f;
    if (m.saw > 0.0f) {
        enaga_oscillator o = start;
        if (sync_ > 0.0f) enaga_oscillator_sync_add(&sync_osc_, &sync_carry_, &start, dt, inv_dt, x, count, ENAGA_WAVE_SAW, sdt, sinv, m.saw * (1.0f - sq), 0.5f);
        else enaga_oscillator_add(&o, x, count, ENAGA_WAVE_SAW, dt, inv_dt, m.saw * (1.0f - sq), 0.5f);
        if (sq > 0.0f) {
            o = start;
            enaga_oscillator_add(&o, x, count, ENAGA_WAVE_PULSE, dt, inv_dt, m.saw * sq, pw);
        }
    } else if (sync_ > 0.0f) {
        enaga_oscillator_sync_add(&sync_osc_, &sync_carry_, &start, dt, inv_dt, x, count, ENAGA_WAVE_SAW, sdt, sinv, 0.5f * m.sine * sync_, 0.5f);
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
    const float sub_hz = 0.5f * dt_now * kRate, sub_level = m.sub * sub_gain * clamp((sub_hz - 20.0f) * 0.1f, 0.0f, 1.0f);
    if (sub_level > 0.0f) enaga_oscillator_add(&sub_osc_, x, count, ENAGA_WAVE_SINE, 0.5f * dt, 2.0f * inv_dt, sub_level, 0.5f);
    else enaga_oscillator_advance(&sub_osc_, count, 0.5f * dt);
    // The low-pass, its cutoff following the filter envelope: new coefficients every 8 frames (a sixth of a
    // millisecond), so a resonant sweep never steps (a coarser stair clicks at the note's start).
    const float follow = clamp(__builtin_sqrtf(dt_now * kRate * (1.0f / 98.0f)), 0.5f, 2.0f);   // following the note a little
    const float keep8 = filter_keep * filter_keep * filter_keep * filter_keep, keep_8 = keep8 * keep8;
    enaga_svf s = {ic1_, ic2_};
    float env = env_start;
    for (uint32_t at = 0; at < n; at += 8) {
        const uint32_t m = n - at < 8 ? n - at : 8;
        float cutoff = (cutoff_base_ + (300.0f + 3.0f * cutoff_base_) * sweep * velocity_ * env * env) * follow;
        if (tuba)                                      // louder: brassier; the blat brighter still
            cutoff = dt_now * kRate * (1.5f + 6.0f * amp[at] * velocity_ + 8.0f * blat_ * velocity_) * (0.5f + cutoff_base_ * (1.0f / 400.0f));
        const float g = tan_pi(min_f(cutoff, 18000.0f) / kRate);
        enaga_svf_coefficients c;
        c.a1 = 1.0f / (1.0f + g * (g + k)), c.a2 = g * c.a1, c.a3 = g * c.a2, c.k = k;
        enaga_svf_process(&s, &c, ENAGA_SVF_LOW, x + at, x + at, int(m));
        env *= keep_8;
    }
    ic1_ = s.s1, ic2_ = s.s2;
    if (drive_all > 0.0f) {
        enaga_soft_clip_buffer(x, count, drive);
        enaga_scale(x, count, makeup);
    }
    if (tuba) {                                        // the buzz of the lips
        enaga_soft_clip_buffer(x, count, 1.8f);
        enaga_scale(x, count, 0.7f);
    }
    float offset = offset_, last = last_;
    for (uint32_t i = 0; i < n; i++) {
        last = x[i] * amp[i] * velocity_ + offset;
        offset *= 0.993f;
        out[i] += last;
    }
    offset_ = offset, last_ = last;
}

void BassVoice::render_add(float *out, uint32_t frames) {
    if (stage_ == kIdle) return;
    if (model_ != 4 && model_ < 6) {
        for (uint32_t done = 0; done < frames; done += ENAGA_BLOCK_FRAMES) {
            render_synth(out + done, frames - done);
            if (stage_ == kIdle) break;
        }
        return;
    }
    const Model &m = kModels[model_];
    const float sustain = m.sustain;
    const float kAttackStep = 1.0f / ((0.004f + 0.25f * attack_ * attack_) * kRate);   // 4 ms up (ATTAQUE: up to 254 ms)
    const float decay_keep = keep(m.decay), release_keep = keep(0.05f * (1.0f + 30.0f * release_ * release_)), filter_keep = keep(clamp(sweep_s_, 0.02f, 2.0f));
    const float k = 2.0f - 2.0f * clamp(m.resonance + 0.5f * clamp(wah_, 0.0f, 1.0f) + 0.5f * reson_, 0.0f, 0.98f);
    const float sweep = (m.sweep + 2.5f * wah_) * snap_ * snap_;
    const float drive_all = drive_ + disto_ > 1.0f ? 1.0f : drive_ + disto_, drive = 1.0f + 8.0f * drive_all, makeup = 1.0f / (1.0f + 1.5f * drive_all);
    const float sub_gain = 1.0f + 2.0f * sub_, square = shape_;
    const float glide = 1.0f - keep(clamp(glide_s_, 0.002f, 1.0f));   // 45 ms as made, to get most of the way
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
    const float touch_rate = 0.004f / (1.0f + 40.0f * attack_ * attack_);
    for (uint32_t i = 0; i < frames; i++) {
        // Level.
        switch (stage_) {
        case kAttack:
            amp_ += kAttackStep;
            if (amp_ >= 1.0f) { amp_ = 1.0f; stage_ = kHold; }
            break;
        case kHold: amp_ = sustain + (amp_ - sustain) * decay_keep; break;
        case kRelease:
            amp_ *= release_keep;
            if (amp_ < 1e-4f) { amp_ = 0.0f; stage_ = kIdle; last_ = offset_ = 0.0f; }
            break;
        case kIdle: break;
        }

        dt_ += (target_dt_ - dt_) * glide;
        if (model_ == 4) {                             // CONTREBAS: the string rings on its own (the level: a gate)
            const float y = pluck(dt_);
            const float gate = stage_ == kRelease ? amp_ : 1.0f;
            if (stage_ == kHold) amp_ = 1.0f;
            touch_ += (1.0f - touch_) * touch_rate;    // a soft start (the finger's flesh), about 5 ms (ATTAQUE: slower)
            float z = y;
            if (sub_ > 0.0f) {                         // SUB: a sine an octave down, following the string
                z += 0.5f * sub_ * sin_turns(sub_phase_);
                sub_phase_ = wrap(sub_phase_ + 0.5f * dt_);
            }
            if (sync_ > 0.0f || width_ > 0.0f) {       // SYNC, LARGEUR ONDE: a synth's wave over the string, fading with it
                phase_ += dt_;
                sync_phase_ = phase_ >= 1.0f ? 0.0f : wrap(sync_phase_ + dt_ * (1.0f + 3.0f * sync_));
                phase_ -= phase_ >= 1.0f ? 1.0f : 0.0f;
                const float sw = sync_ * (2.0f * sync_phase_ - 1.0f) + width_ * (phase_ < 0.5f - 0.4f * width_ ? 0.5f : -0.5f);
                z += 0.25f * sw * (y < 0.0f ? -y : y) * 4.0f;
            }
            if (disto_ > 0.0f) z = soft_clip(z * (1.0f + 8.0f * disto_)) * (1.0f / (1.0f + 1.5f * disto_));
            const float sample = z * gate * touch_ * 1.1f * velocity_ + offset_;   // (1.5 clipped: peaks to 1.3)
            offset_ *= 0.993f;
            last_ = sample;
            out[i] += sample;
            continue;
        }
        if (model_ >= 6) {                             // 8 BITS: no filter, no smoothing: 16 levels, as a handheld's chip
            float wave;
            const float duty = clamp(0.125f + 0.375f * square - 0.1f * width_, 0.06f, 0.5f);           // (LARGEUR ONDE: thinner)
            if (model_ == 6) wave = phase_ < duty ? 0.8f : -0.8f;                                        // CARRE: FORME 12 % to 50 %
            else if (model_ == 7) wave = 0.9f * (phase_ < 0.5f ? 4.0f * phase_ - 1.0f : 3.0f - 4.0f * phase_);   // ONDE: a triangle
            else wave = 0.8f * (2.0f * phase_ - 1.0f);                                                  // ESCALIER: a saw
            if (model_ != 6) wave += ((phase_ < duty ? 0.8f : -0.8f) - wave) * (square > width_ ? square : width_);   // FORME, LARGEUR ONDE
            if (sync_ > 0.0f) wave += 0.6f * sync_ * (0.8f * (2.0f * sync_phase_ - 1.0f) - wave);       // SYNC: a saw restarted each turn
            if (sub_ > 0.0f) wave += 0.5f * sub_ * (sub_phase_ < 0.5f ? 0.8f : -0.8f);                 // SUB: a square an octave down
            if (reson_ > 0.0f) wave += 0.5f * reson_ * (wrap(2.0f * phase_) < 0.25f ? 0.8f : -0.8f);   // RESONANCE: a thin ring an octave up
            wave = clamp(wave, -1.0f, 1.0f);
            const float steps = 7.5f * (1.0f - 0.85f * disto_);                                       // DISTO OSC: fewer bits (down to 2)
            wave = float(int(wave * steps + steps + 0.5f)) * (1.0f / steps) - 1.0f;                     // 4 bits
            const float sweep = blip_ > 0 ? float(blip_) / float(blip_len_) : 0.0f;                        // CLAQUE: from 2 octaves up,
            const float step_dt = dt_ * (1.0f + 3.0f * sweep * sweep);                                   // sliding down to the note
            if (blip_ > 0) blip_--;
            phase_ += step_dt;
            sync_phase_ = phase_ >= 1.0f ? 0.0f : wrap(sync_phase_ + step_dt * (1.0f + 3.0f * sync_));
            phase_ -= phase_ >= 1.0f ? 1.0f : 0.0f;
            sub_phase_ = wrap(sub_phase_ + 0.5f * step_dt);
            const float sample = dac_.step(wave * amp_ * velocity_ * 0.5f) + offset_;   // (its own 8-bit converter)
            offset_ *= 0.993f;
            last_ = sample;
            out[i] += sample;
            continue;
        }
        float dt_now = dt_;
        float puff = 0.0f;
        if (model_ == 5) {                             // TUBA: a quick blat (bright, a breath, a pitch kick), then round
            if (stage_ == kAttack) amp_ -= kAttackStep * 0.5f;   // (about 8 ms up)
            scoop_ *= 0.9975f;                          // the kick: from a little under, in about 10 ms
            dt_now *= 1.0f - 0.04f * scoop_;
            blat_ *= 0.9993f;                           // about 30 ms
            seed_ = seed_ * 1664525u + 1013904223u;
            puff = 0.35f * blat_ * float(int32_t(seed_ >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
        }

        // Oscillators: a band-limited saw and a sine an octave down.
        float saw = 2.0f * phase_ - 1.0f - blep(phase_, dt_);
        if (square > 0.0f) {                           // FORME: the saw less the same half a turn on = a square
            float p2 = phase_ + 0.5f;
            p2 -= p2 >= 1.0f ? 1.0f : 0.0f;
            saw += square * ((saw - (2.0f * p2 - 1.0f - blep(p2, dt_))) - saw);
        }
        const float sine = m.sine > 0.0f ? sin_turns(phase_) : 0.0f;
        const float sub = sin_turns(sub_phase_);
        phase_ = wrap(phase_ + dt_now);
        sub_phase_ = wrap(sub_phase_ + 0.5f * dt_now);
        // Very low (two octaves down), the sub would only rumble: it fades out under 30 Hz.
        const float sub_hz = 0.5f * dt_now * kRate, sub_level = m.sub * sub_gain * clamp((sub_hz - 20.0f) * 0.1f, 0.0f, 1.0f);
        const float x = m.saw * saw + m.sine * sine + sub_level * sub + puff;

        // Low-pass (a state-variable filter, trapezoidal), its cutoff following the filter envelope (worked out
        // every 8 frames: a sixth of a millisecond).
        if ((i & 7u) == 0) {
            float cutoff = cutoff_base_ + (300.0f + 3.0f * cutoff_base_) * sweep * velocity_ * filter_env_ * filter_env_;
            cutoff *= clamp(__builtin_sqrtf(dt_now * kRate * (1.0f / 98.0f)), 0.5f, 2.0f);   // following the note a little
            if (model_ == 5)                           // louder: brassier; the blat brighter still
                cutoff = dt_now * kRate * (1.5f + 6.0f * amp_ * velocity_ + 8.0f * blat_ * velocity_) * (0.5f + cutoff_base_ * (1.0f / 400.0f));
            const float g = tan_pi(min_f(cutoff, 18000.0f) / kRate);
            a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        }
        filter_env_ *= filter_keep;
        const float v3 = x - ic2_, v1 = a1 * ic1_ + a2 * v3, v2 = ic2_ + a2 * ic1_ + a3 * v3;
        ic1_ = 2.0f * v1 - ic1_;
        ic2_ = 2.0f * v2 - ic2_;

        float y = drive_all > 0.0f ? soft_clip(v2 * drive) * makeup : v2;
        if (model_ == 5) y = soft_clip(y * 1.8f) * 0.7f;   // the buzz of the lips
        const float sample = y * amp_ * velocity_ + offset_;
        offset_ *= 0.993f;
        last_ = sample;
        out[i] += sample;
    }
}

}  // namespace easydaw
