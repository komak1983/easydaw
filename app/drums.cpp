#include "drums.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

constexpr float kRate = float(ENAGA_SAMPLE_RATE);

// Each drum: a tone (a sine, or for the rimshot two sines) whose pitch falls from base + sweep to base, and
// a burst of noise, each with its own decay. Times are seconds to fall to 1/e.
struct Recipe {
    float base_hz, sweep_hz, sweep_s;   // the tone's pitch
    float tone_s, tone_level;           // the tone's decay and level
    float noise_s, noise_level;         // the noise's decay and level
    float noise_hp;                     // the noise's high-pass: 0 (none) to nearly 1 (only the highest)
    float band_hz;                      // a band-pass on the noise (the clap); 0 for none
};

constexpr Recipe kRecipes[kSoundCount] = {
    // base   sweep  sweep_s  tone_s  tone   noise_s noise  hp     band
    {48.0f, 160.0f, 0.035f, 0.32f, 1.00f, 0.004f, 0.25f, 0.0f, 0.0f},        // kick
    {185.0f, 60.0f, 0.020f, 0.07f, 0.45f, 0.120f, 0.60f, 0.5f, 0.0f},        // snare
    {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.110f, 0.90f, 0.0f, 1150.0f},        // clap
    {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.030f, 0.40f, 0.85f, 0.0f},         // closed hat
    {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.280f, 0.32f, 0.85f, 0.0f},         // open hat
    {95.0f, 60.0f, 0.050f, 0.28f, 0.80f, 0.010f, 0.10f, 0.0f, 0.0f},        // low tom
    {150.0f, 80.0f, 0.050f, 0.22f, 0.75f, 0.010f, 0.10f, 0.0f, 0.0f},       // high tom
    {480.0f, 120.0f, 0.004f, 0.022f, 0.80f, 0.006f, 0.45f, 0.7f, 0.0f},    // rimshot
};

// How much an envelope keeps each frame to fall to 1/e in `seconds`.
float decay(float seconds) { return seconds > 0.0f ? exp(-1.0f / (seconds * kRate)) : 0.0f; }

constexpr uint32_t kClapGap = 480;      // the clap's three quick bursts, 10 ms apart
constexpr int kClapBursts = 3;

}  // namespace

float DrumVoice::noise() {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return float(int32_t(seed_)) * (1.0f / 2147483648.0f);
}

void DrumVoice::trigger(float velocity, float ratio, float length, float filter) {
    const Recipe &r = kRecipes[sound_];
    velocity_ = velocity;
    ratio_ = ratio;
    length_ = length;
    // The low-pass: open at 1; down to about 150 Hz at 0. Two one-poles, 12 dB an octave.
    if (filter >= 0.999f) {
        lp_g_ = 0.0f;
    } else {
        const float hz = 150.0f * exp2(7.0f * clamp(filter, 0.0f, 1.0f));
        lp_g_ = 1.0f - exp(-2.0f * pi * hz / kRate);
    }
    lp1_ = lp2_ = 0.0f;
    // A recorded sound plays instead, faster for a higher pitch; the length cuts it shorter (5 and up: all of it).
    const uint32_t frames = sample_length_ ? *sample_length_ : 0;
    playing_sample_ = sample_ && frames > 1;
    if (playing_sample_) {
        position_ = 0.0f;
        end_ = float(frames - 1) * clamp(length, 0.0f, 1.0f);
        amp_ = noise_amp_ = 0.0f;
        return;
    }
    phase_ = phase2_ = 0.0f;
    pitch_ = r.sweep_hz * ratio;
    amp_ = r.tone_level * velocity;
    noise_amp_ = r.noise_level * velocity;
    age_ = 0;
    hp_x_ = hp_y_ = 0.0f;
    bp_low_ = bp_band_ = 0.0f;
}

void DrumVoice::render_sample(float *out, uint32_t frames) {
    const uint32_t length = *sample_length_;
    const float end = end_ < float(length) - 1.0f ? end_ : float(length) - 1.0f;   // shorter if it was changed
    const float fade = 960.0f * ratio_;   // 20 ms of output before the end
    for (uint32_t i = 0; i < frames; i++) {
        if (position_ >= end) { playing_sample_ = false; return; }
        const uint32_t at = uint32_t(position_);
        const float t = position_ - float(at);
        float s = sample_[at] + (sample_[at + 1] - sample_[at]) * t;
        if (end - position_ < fade) s *= (end - position_) / fade;
        position_ += ratio_;
        s *= velocity_;
        if (lp_g_ > 0.0f) {
            lp1_ += lp_g_ * (s - lp1_);
            lp2_ += lp_g_ * (lp1_ - lp2_);
            s = lp2_;
        }
        out[i] += s;
    }
}

void DrumVoice::render_add(float *out, uint32_t frames) {
    if (playing_sample_) { render_sample(out, frames); return; }
    if (!active()) return;
    const Recipe &r = kRecipes[sound_];
    // A higher pitch plays faster, as a sample would: frequencies up, times shorter.
    const float shorter = 1.0f / ratio_, longer = length_ * shorter;
    const float sweep_keep = decay(r.sweep_s * shorter), tone_keep = decay(r.tone_s * longer);
    const float noise_keep = decay(r.noise_s * longer);
    const float hp = r.noise_hp;
    const float base_hz = r.base_hz * ratio_;
    const float band_hz = clamp(r.band_hz * ratio_, 0.0f, 12000.0f);
    const float band_f = band_hz > 0.0f ? 2.0f * sin_turns(0.5f * band_hz / kRate) : 0.0f;
    const float band_q = 0.35f;            // damping: lower rings more
    const float inv_rate = 1.0f / kRate;

    for (uint32_t i = 0; i < frames; i++) {
        float s = 0.0f;

        // The tone.
        if (amp_ > 1e-5f) {
            float tone;
            if (sound_ == kRim) {          // the rim's two ringing modes, a low knock and a high crack
                phase2_ = wrap(phase2_ + 1670.0f * ratio_ * inv_rate);
                tone = 0.55f * sin_turns(phase_) + 0.6f * sin_turns(phase2_);
            } else {
                tone = sin_turns(phase_);
            }
            phase_ = wrap(phase_ + (base_hz + pitch_) * inv_rate);
            pitch_ *= sweep_keep;
            s += tone * amp_;
            amp_ *= tone_keep;
        }

        // The noise.
        if (noise_amp_ > 1e-5f) {
            float n = noise();
            if (hp > 0.0f) {               // one-pole high-pass
                hp_y_ = hp * (hp_y_ + n - hp_x_);
                hp_x_ = n;
                n = hp_y_;
            }
            if (band_f > 0.0f) {
                bp_low_ += band_f * bp_band_;
                const float high = n - bp_low_ - band_q * bp_band_;
                bp_band_ += band_f * high;
                n = bp_band_;
            }
            s += n * noise_amp_;
            noise_amp_ *= noise_keep;
        }
        if (sound_ == kClap && age_ < uint32_t(float(kClapGap) * shorter) * (kClapBursts - 1) && (age_ + 1) % uint32_t(float(kClapGap) * shorter) == 0)
            noise_amp_ = r.noise_level * velocity_;   // the next burst

        if (lp_g_ > 0.0f) {
            lp1_ += lp_g_ * (s - lp1_);
            lp2_ += lp_g_ * (lp1_ - lp2_);
            s = lp2_;
        }
        out[i] += s;
        age_++;
    }
}

}  // namespace easydaw
