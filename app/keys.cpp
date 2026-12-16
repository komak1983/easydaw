#include "keys.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

constexpr float kRate = float(ENAGA_SAMPLE_RATE);

float keep(float seconds) { return exp(-1.0f / (seconds * kRate)); }

float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

}  // namespace

// ---- pad ----

void PadVoice::start(float hz, float velocity, int32_t gate, float filter, float length, float attack,
                     float release) {
    dt_ = hz / kRate;
    velocity_ = velocity;
    gate_ = gate;
    length = clamp(length, 0.2f, 2.0f);
    attack_step_ = 1.0f / (0.25f * length * clamp(attack, 0.02f, 16.0f) * kRate);
    release_keep_ = keep(0.5f * length * clamp(release, 0.1f, 16.0f));
    cutoff_ = 200.0f * exp2(6.0f * clamp(filter, 0.0f, 1.0f));   // 200 Hz to 12.8 kHz
    if (stage_ == kIdle) phase_a_ = 0.0f, phase_b_ = 0.37f;
    stage_ = kAttack;
}

void PadVoice::note_off() {
    if (stage_ != kIdle) stage_ = kRelease;
}

void PadVoice::render_add(float *out, uint32_t frames) {
    if (stage_ == kIdle) return;
    const float g = tan_pi(clamp(cutoff_, 20.0f, 18000.0f) / kRate), k = 2.0f - 2.0f * 0.2f;
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    // VAGUE: both saws' pitch swing (up to a third of a semitone, 3 to 6 Hz), and the level a little with it.
    lfo_ = wrap(lfo_ + float(frames) * (3.0f + 3.0f * wobble_) * wobble_rate_ / kRate);
    const float swing = wobble_ * sin_turns(lfo_), bend = 1.0f + 0.02f * swing;
    const float da = dt_ * 1.004f * bend, db = dt_ * 0.996f * bend;   // about 7 cents apart
    const float level = 0.16f * (0.4f + 0.6f * velocity_) * (1.0f + 0.25f * swing);
    for (uint32_t i = 0; i < frames; i++) {
        if (gate_ > 0 && --gate_ == 0 && stage_ != kRelease) stage_ = kRelease;
        switch (stage_) {
        case kAttack:
            amp_ += attack_step_;
            if (amp_ >= 1.0f) { amp_ = 1.0f; stage_ = kHold; }
            break;
        case kHold: break;
        case kRelease:
            amp_ *= release_keep_;
            if (amp_ < 1e-4f) { amp_ = 0.0f; stage_ = kIdle; }
            break;
        case kIdle: break;
        }
        const float x = (2.0f * phase_a_ - 1.0f - blep(phase_a_, da)) + (2.0f * phase_b_ - 1.0f - blep(phase_b_, db));
        phase_a_ = wrap(phase_a_ + da);
        phase_b_ = wrap(phase_b_ + db);
        const float v3 = x - ic2_, v1 = a1 * ic1_ + a2 * v3, v2 = ic2_ + a2 * ic1_ + a3 * v3;
        ic1_ = 2.0f * v1 - ic1_;
        ic2_ = 2.0f * v2 - ic2_;
        out[i] += v2 * amp_ * level;
        if (stage_ == kIdle) return;
    }
}

// ---- piano ----

void PianoVoice::start(float hz, float velocity, int32_t gate, float filter, float length, float bright) {
    dt_ = hz / kRate;
    velocity_ = velocity;
    gate_ = gate;
    released_ = false;
    attack_ = true;
    // Low notes ring longer, as on the real thing.
    decay_keep_ = keep(clamp(length, 0.2f, 2.0f) * 2.2f * clamp(220.0f / hz, 0.4f, 2.0f));
    index_ = (0.4f + 1.6f * velocity * velocity) * clamp(bright, 0.1f, 4.0f);   // the bark
    tine_ = 0.35f * velocity;
    lp_coef_ = 1.0f - exp(-6.2831853f * 300.0f * exp2(6.0f * clamp(filter, 0.0f, 1.0f)) / kRate);
    phase_ = mod_phase_ = tine_phase_ = 0.0f;
}

void PianoVoice::note_off() {
    released_ = true;
}

void PianoVoice::render_add(float *out, uint32_t frames) {
    if (!active()) return;
    const float index_keep = keep(0.35f), tine_keep = keep(0.025f), release_keep = keep(0.12f);
    const float level = 0.3f * (0.35f + 0.65f * velocity_);
    for (uint32_t i = 0; i < frames; i++) {
        if (gate_ > 0 && --gate_ == 0) released_ = true;
        if (attack_) {                                    // 2 ms up
            amp_ += 1.0f / (0.002f * kRate);
            if (amp_ >= 1.0f) { amp_ = 1.0f; attack_ = false; }
        } else {
            amp_ *= released_ ? release_keep : decay_keep_;
        }
        const float mod = sin_turns(mod_phase_);
        const float tine = sin_turns(tine_phase_);
        const float x = sin_turns(wrap(phase_ + 0.16f * index_ * mod)) + tine_ * tine;
        phase_ = wrap(phase_ + dt_);
        mod_phase_ = wrap(mod_phase_ + dt_);
        tine_phase_ = wrap(tine_phase_ + 14.0f * dt_);
        index_ = 0.25f + (index_ - 0.25f) * index_keep;
        tine_ *= tine_keep;
        lp_ += lp_coef_ * (x - lp_);
        out[i] += lp_ * amp_ * level;
        if (amp_ < 1e-4f && !attack_) { amp_ = 0.0f; return; }
    }
}

}  // namespace easydaw
