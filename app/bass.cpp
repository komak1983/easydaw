#include "bass.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

constexpr float kRate = float(ENAGA_SAMPLE_RATE);
constexpr float kAttackStep = 1.0f / (0.004f * kRate);   // 4 ms up
constexpr float kSustain = 0.75f;                        // where the level settles while held
constexpr float kCutoffLow = 140.0f, kCutoffRange = 2200.0f;
constexpr float kResonance = 0.45f;                      // 0 smooth to 1 squealing

float keep(float seconds) { return exp(-1.0f / (seconds * kRate)); }

// The band-limiting correction for a saw's jump at phase 0 (polyBLEP).
float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

}  // namespace

void BassVoice::note_on(float hz, float velocity) {
    dt_ = hz / kRate;
    velocity_ = velocity;
    filter_env_ = 1.0f;
    stage_ = kAttack;
    if (amp_ < 0.05f) phase_ = sub_phase_ = 0.0f;   // from silence: start clean; else keep going, with no click
}

void BassVoice::note_off() {
    if (stage_ != kIdle) stage_ = kRelease;
}

void BassVoice::render_add(float *out, uint32_t frames) {
    if (stage_ == kIdle) return;
    const float decay_keep = keep(0.12f), release_keep = keep(0.05f), filter_keep = keep(0.16f);
    const float k = 2.0f - 2.0f * kResonance;
    for (uint32_t i = 0; i < frames; i++) {
        // Level.
        switch (stage_) {
        case kAttack:
            amp_ += kAttackStep;
            if (amp_ >= 1.0f) { amp_ = 1.0f; stage_ = kHold; }
            break;
        case kHold: amp_ = kSustain + (amp_ - kSustain) * decay_keep; break;
        case kRelease:
            amp_ *= release_keep;
            if (amp_ < 1e-4f) { amp_ = 0.0f; stage_ = kIdle; }
            break;
        case kIdle: break;
        }

        // Oscillators: a band-limited saw and a sine an octave down.
        float saw = 2.0f * phase_ - 1.0f - blep(phase_, dt_);
        const float sub = sin_turns(sub_phase_);
        phase_ = wrap(phase_ + dt_);
        sub_phase_ = wrap(sub_phase_ + 0.5f * dt_);
        const float x = 0.55f * saw + 0.65f * sub;

        // Low-pass (a state-variable filter, trapezoidal), its cutoff following the filter envelope.
        const float cutoff = kCutoffLow + kCutoffRange * velocity_ * filter_env_ * filter_env_;
        filter_env_ *= filter_keep;
        const float g = tan_pi(cutoff / kRate), a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2_, v1 = a1 * ic1_ + a2 * v3, v2 = ic2_ + a2 * ic1_ + a3 * v3;
        ic1_ = 2.0f * v1 - ic1_;
        ic2_ = 2.0f * v2 - ic2_;

        out[i] += v2 * amp_ * (0.5f + 0.5f * velocity_);
    }
}

}  // namespace easydaw
