#include "bass.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

constexpr float kRate = float(ENAGA_SAMPLE_RATE);
constexpr float kAttackStep = 1.0f / (0.004f * kRate);   // 4 ms up

// Each bass: its saw's, its sine's (same pitch) and its sub's (an octave down) levels, the filter's resonance
// (0 smooth to 1 squealing) and how far its envelope opens it (times), where the level settles while held,
// and how fast it falls there (s).
struct Model {
    float saw, sine, sub, resonance, sweep, sustain, decay;
};
constexpr Model kModels[6] = {
    {0.55f, 0.0f, 0.65f, 0.45f, 1.0f, 0.75f, 0.12f},    // BASSE
    {0.9f, 0.0f, 0.15f, 0.85f, 2.2f, 0.7f, 0.12f},      // ACIDE
    {0.0f, 0.85f, 0.45f, 0.1f, 0.2f, 0.9f, 0.3f},       // DOUCE
    {0.3f, 0.8f, 0.2f, 0.2f, 0.8f, 0.0f, 0.45f},        // CONTRE
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f},         // CONTREBAS: the string (its own way, below)
    {0.6f, 0.3f, 0.25f, 0.15f, 0.0f, 0.9f, 0.4f},       // TUBA: its filter follows its level (below)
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
    if (model_ == 4) {                             // plucked: the string filled with a soft burst (a finger, not a pick)
        float lp = 0.0f;
        const float soft = 0.12f + 0.25f * velocity;   // harder: brighter
        for (uint32_t i = 0; i < kString; i++) {
            seed_ = seed_ * 1664525u + 1013904223u;
            const float n = float(int32_t(seed_ >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
            lp += soft * (n - lp);
            string_[i] = 0.5f * string_[i] + lp * 1.6f;   // (what still rings fades into the new pluck)
        }
    }
    if (amp_ < 0.05f) phase_ = sub_phase_ = 0.0f;   // from silence: start clean; else keep going, with no click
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
    float len = 1.0f / (dt > 1e-5f ? dt : 1e-5f) - 0.5f;
    while (len > float(kString - 2)) len *= 0.5f;
    float pos = float(string_at_) - len;
    while (pos < 0.0f) pos += float(kString);
    const uint32_t i = uint32_t(pos);
    const float f = pos - float(i), a = string_[i % kString], b = string_[(i + 1) % kString];
    const float y = a + (b - a) * f;
    const float damp = stage_ == kRelease ? 0.985f : 0.9985f;
    string_[string_at_] = damp * 0.5f * (y + string_prev_);
    string_prev_ = y;
    string_at_ = string_at_ + 1 < kString ? string_at_ + 1 : 0;
    // The body: a low, wide resonance (about 100 Hz) under the string.
    constexpr float kBody = 2.0f * 0.0131f;            // 2 sin(pi 100 / 48000)
    body_low_ += kBody * body_band_;
    body_band_ += kBody * (y - body_low_ - 0.7f * body_band_);
    return y + 0.6f * body_band_;
}

void BassVoice::render_add(float *out, uint32_t frames) {
    if (stage_ == kIdle) return;
    const Model &m = kModels[model_];
    const float sustain = m.sustain;
    const float decay_keep = keep(m.decay), release_keep = keep(0.05f), filter_keep = keep(clamp(sweep_s_, 0.02f, 2.0f));
    const float k = 2.0f - 2.0f * clamp(m.resonance + 0.5f * clamp(wah_, 0.0f, 1.0f), 0.0f, 0.98f);
    const float sweep = (m.sweep + 2.5f * wah_) * snap_ * snap_, drive = 1.0f + 8.0f * drive_, makeup = 1.0f / (1.0f + 1.5f * drive_);
    const float glide = 1.0f - keep(clamp(glide_s_, 0.002f, 1.0f));   // 45 ms as made, to get most of the way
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
            if (amp_ < 1e-4f) { amp_ = 0.0f; stage_ = kIdle; }
            break;
        case kIdle: break;
        }

        dt_ += (target_dt_ - dt_) * glide;
        if (model_ == 4) {                             // CONTREBAS: the string rings on its own (the level: a gate)
            const float y = pluck(dt_);
            const float gate = stage_ == kRelease ? amp_ : 1.0f;
            if (stage_ == kHold) amp_ = 1.0f;
            out[i] += y * gate * 0.55f * (0.5f + 0.5f * velocity_);
            continue;
        }
        float dt_now = dt_;
        if (model_ == 5) {                             // TUBA: a slow breath in, a scoop up to the note, a light vibrato
            if (stage_ == kAttack) amp_ -= kAttackStep * 0.88f;   // (about 35 ms up)
            scoop_ *= 0.9993f;
            dt_now *= 1.0f - 0.025f * scoop_;
        }

        // Oscillators: a band-limited saw and a sine an octave down.
        const float saw = 2.0f * phase_ - 1.0f - blep(phase_, dt_);
        const float sine = m.sine > 0.0f ? sin_turns(phase_) : 0.0f;
        const float sub = sin_turns(sub_phase_);
        phase_ = wrap(phase_ + dt_now);
        sub_phase_ = wrap(sub_phase_ + 0.5f * dt_now);
        const float x = m.saw * saw + m.sine * sine + m.sub * sub;

        // Low-pass (a state-variable filter, trapezoidal), its cutoff following the filter envelope.
        float cutoff = cutoff_base_ + (300.0f + 3.0f * cutoff_base_) * sweep * velocity_ * filter_env_ * filter_env_;
        if (model_ == 5) cutoff = dt_now * kRate * (1.5f + 6.0f * amp_ * velocity_) * (0.5f + cutoff_base_ * (1.0f / 400.0f));   // louder: brassier
        filter_env_ *= filter_keep;
        const float g = tan_pi(min_f(cutoff, 18000.0f) / kRate), a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2_, v1 = a1 * ic1_ + a2 * v3, v2 = ic2_ + a2 * ic1_ + a3 * v3;
        ic1_ = 2.0f * v1 - ic1_;
        ic2_ = 2.0f * v2 - ic2_;

        float y = drive_ > 0.0f ? soft_clip(v2 * drive) * makeup : v2;
        if (model_ == 5) y = soft_clip(y * 1.8f) * 0.7f;   // the buzz of the lips
        out[i] += y * amp_ * (0.5f + 0.5f * velocity_);
    }
}

}  // namespace easydaw
