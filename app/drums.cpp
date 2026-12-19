#include "drums.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

constexpr float kRate = float(ENAGA_SAMPLE_RATE);

// Each drum: a tone whose pitch goes from base + sweep to base (a negative sweep rises), with maybe a second,
// inharmonic partial (ratio2 times its pitch: metal, glass), and a burst of noise, each with its own decay.
// Times are seconds to fall to 1/e. square: the tone is a square wave (8-bit), not a sine.
struct Recipe {
    float base_hz, sweep_hz, sweep_s;   // the tone's pitch
    float tone_s, tone_level;           // the tone's decay and level
    float noise_s, noise_level;         // the noise's decay and level
    float noise_hp;                     // the noise's high-pass: 0 (none) to nearly 1 (only the highest)
    float band_hz;                      // a band-pass on the noise (the clap); 0 for none
    float ratio2, level2;               // the second partial; level2 0 for none
    bool square;
    // Optional (0: none): a low-pass on the noise (Hz: rumble, wind, waves); hits repeated `bursts` times,
    // gap_s apart, tone and noise again (a bird's tweets, a cricket, a frog).
    float noise_lp_hz = 0.0f;
    int bursts = 0;
    float gap_s = 0.0f;
    // Optional (0: none): metal in place of the noise, six square waves at the classic analog machine's odd ratios
    // from this pitch (its hats, cymbals), then through the same filters as the noise.
    float metal_hz = 0.0f;
};

// The six squares' ratios (the analog machine's 205, 304, 370, 523, 540 and 800 Hz).
constexpr float kMetal[6] = {1.0f, 1.4827f, 1.8003f, 2.5460f, 2.6303f, 3.8967f};

constexpr Recipe kRecipes[kDrumKits][kSoundCount] = {
    {   // BATTERIE: a real kit, played (skins with their partials, the beater, the snare's wires, cymbals' hiss)
        // base   sweep  sweep_s  tone_s  tone   noise_s noise  hp     band     ratio2 level2 square
        {58.0f, 95.0f, 0.018f, 0.26f, 1.00f, 0.006f, 0.50f, 0.85f, 0.0f, 1.59f, 0.15f, false},     // kick: the skin and the beater's knock
        {195.0f, 45.0f, 0.012f, 0.09f, 0.50f, 0.130f, 0.60f, 0.5f, 0.0f, 1.59f, 0.15f, false},  // snare: the wires ring on
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.060f, 0.95f, 0.0f, 1700.0f, 0.0f, 0.0f, false},       // clap: dry hands
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.026f, 0.75f, 0.88f, 0.0f, 0.0f, 0.0f, false},       // closed hat
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.420f, 0.30f, 0.9f, 7500.0f, 0.0f, 0.0f, false},       // open hat: a cymbal's hiss
        {98.0f, 35.0f, 0.030f, 0.38f, 0.85f, 0.020f, 0.15f, 0.4f, 0.0f, 1.59f, 0.25f, false},      // floor tom
        {165.0f, 45.0f, 0.030f, 0.28f, 0.80f, 0.015f, 0.15f, 0.4f, 0.0f, 1.59f, 0.25f, false},     // high tom
        {560.0f, 140.0f, 0.003f, 0.035f, 0.50f, 0.010f, 0.35f, 0.6f, 0.0f, 2.40f, 0.60f, false},   // a stick on the rim (TOC)
    },
    {   // TECHNO: a drum machine of the dance floor, dry and punchy, driven
        {50.0f, 280.0f, 0.022f, 0.42f, 1.00f, 0.002f, 0.55f, 0.6f, 0.0f, 0.0f, 0.0f, false},       // kick: a click, a thump
        {205.0f, 90.0f, 0.015f, 0.09f, 0.50f, 0.170f, 0.85f, 0.4f, 0.0f, 1.62f, 0.25f, false},     // snare: bright, noisy
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.160f, 1.00f, 0.0f, 1400.0f, 0.0f, 0.0f, false},       // clap: wide
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.022f, 0.55f, 0.93f, 0.0f, 0.0f, 0.0f, false},         // closed hat: tight
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.420f, 0.42f, 0.93f, 0.0f, 0.0f, 0.0f, false},         // open hat: long
        {44.0f, 70.0f, 0.040f, 1.10f, 1.00f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},           // a long sub boom
        {180.0f, 110.0f, 0.030f, 0.20f, 0.80f, 0.006f, 0.15f, 0.3f, 0.0f, 0.0f, 0.0f, false},      // tom
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.900f, 0.40f, 0.8f, 6000.0f, 0.0f, 0.0f, false, 0.0f, 0, 0.0f, 410.0f},   // ride: metal
    },
    {   // BIP: an old video game's, in square waves and crunchy noise
        {60.0f, 240.0f, 0.03f, 0.18f, 0.45f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, true},
        {220.0f, 110.0f, 0.02f, 0.05f, 0.30f, 0.09f, 0.55f, 0.0f, 0.0f, 0.0f, 0.0f, true},
        {0.0f, 0.0f, 0.01f, 0.00f, 0.00f, 0.04f, 0.60f, 0.0f, 0.0f, 0.0f, 0.0f, false, 3000.0f, 2, 0.030f},   // a chip's noise, twice
        {0.0f, 0.0f, 0.01f, 0.00f, 0.00f, 0.02f, 0.45f, 0.95f, 0.0f, 0.0f, 0.0f, false},
        {0.0f, 0.0f, 0.01f, 0.00f, 0.00f, 0.15f, 0.40f, 0.95f, 0.0f, 0.0f, 0.0f, false},
        {131.0f, 60.0f, 0.06f, 0.20f, 0.40f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, true},
        {196.0f, 90.0f, 0.06f, 0.16f, 0.40f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, true},
        {1046.0f, 0.0f, 0.01f, 0.04f, 0.30f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.6f, true},
    },
    {   // ANALOG: the classic analog drum machine (in the 808 way): a long boom, a two-head snare, metal hats
        {49.0f, 90.0f, 0.050f, 0.55f, 1.00f, 0.002f, 0.10f, 0.0f, 0.0f, 0.0f, 0.0f, false},        // kick: a long boom
        {180.0f, 40.0f, 0.020f, 0.08f, 0.50f, 0.160f, 0.55f, 0.7f, 0.0f, 1.83f, 0.35f, false},     // snare: two heads and the wires
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.240f, 0.85f, 0.0f, 1000.0f, 0.0f, 0.0f, false},       // clap: a long tail
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.040f, 0.60f, 0.9f, 7800.0f, 0.0f, 0.0f, false, 0.0f, 0, 0.0f, 205.0f},   // closed hat: six squares
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.380f, 0.50f, 0.9f, 7800.0f, 0.0f, 0.0f, false, 0.0f, 0, 0.0f, 205.0f},   // open hat
        {80.0f, 25.0f, 0.050f, 0.45f, 0.90f, 0.004f, 0.10f, 0.0f, 0.0f, 0.0f, 0.0f, false},        // low tom: round, long
        {540.0f, 0.0f, 0.004f, 0.10f, 0.40f, 0.0f, 0.0f, 0.0f, 0.0f, 1.4815f, 0.9f, true},         // cowbell: two squares
        {455.0f, 0.0f, 0.004f, 0.015f, 0.60f, 0.004f, 0.30f, 0.7f, 0.0f, 3.7f, 0.8f, false},       // rimshot
    },
    {   // PERCUS: hand drums (a skin's partials at 1, 1.59 and 2.14, a quick drop, the slap's noise) and little percussion
        {75.0f, 60.0f, 0.012f, 0.25f, 1.00f, 0.015f, 0.35f, 0.3f, 0.0f, 1.59f, 0.35f, false},      // djembe, low
        {380.0f, 120.0f, 0.006f, 0.04f, 0.45f, 0.060f, 0.75f, 0.5f, 2200.0f, 2.14f, 0.40f, false}, // djembe, slap
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.070f, 0.55f, 0.93f, 0.0f, 0.0f, 0.0f, false, 0.0f, 2, 0.050f},   // shaker
        {2500.0f, 0.0f, 0.005f, 0.030f, 0.70f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},          // claves
        {5200.0f, 0.0f, 0.005f, 0.20f, 0.20f, 0.250f, 0.45f, 0.9f, 7000.0f, 1.37f, 0.8f, false, 0.0f, 2, 0.030f},   // tambourine, shaken
        {210.0f, 50.0f, 0.010f, 0.20f, 0.85f, 0.010f, 0.30f, 0.4f, 0.0f, 1.59f, 0.30f, false},      // conga
        {420.0f, 90.0f, 0.008f, 0.10f, 0.75f, 0.008f, 0.30f, 0.5f, 0.0f, 1.59f, 0.30f, false},      // bongo
        {1800.0f, 0.0f, 0.005f, 1.40f, 0.28f, 0.0f, 0.0f, 0.0f, 0.0f, 2.73f, 0.45f, false},         // triangle
    },
    {   // NATURE: thunder, a drop, birds, a twig, a wave, a frog, a cricket, knocked wood
        {42.0f, 30.0f, 0.100f, 0.70f, 0.70f, 0.900f, 1.40f, 0.0f, 0.0f, 0.0f, 0.0f, false, 260.0f},             // thunder
        {1500.0f, -1000.0f, 0.012f, 0.05f, 0.75f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false},                    // a drop: plop
        {3300.0f, -1600.0f, 0.030f, 0.05f, 0.45f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0.0f, 3, 0.085f},   // a bird
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 0.010f, 1.00f, 0.3f, 0.0f, 0.0f, 0.0f, false, 4000.0f, 3, 0.022f},    // a twig
        {0.0f, 0.0f, 0.010f, 0.00f, 0.00f, 1.100f, 0.80f, 0.0f, 0.0f, 0.0f, 0.0f, false, 900.0f},                // a wave
        {170.0f, -50.0f, 0.020f, 0.05f, 0.40f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f, 0.5f, true, 0.0f, 2, 0.11f},        // a frog
        {4600.0f, 0.0f, 0.005f, 0.012f, 0.35f, 0.0f, 0.0f, 0.0f, 0.0f, 1.02f, 0.8f, false, 0.0f, 4, 0.032f},     // a cricket
        {720.0f, 90.0f, 0.006f, 0.045f, 0.70f, 0.004f, 0.30f, 0.4f, 0.0f, 2.31f, 0.4f, false},                   // wood
    },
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

void DrumVoice::trigger(float velocity, float ratio, float length, float filter, float envelope, float timbre, float color,
                        float variation, float drive) {
    offset_ += last_;                      // (what still rings is carried on, fading, so the wave never jumps)
    playing_kit_ = kit_;
    const Recipe &r = kRecipes[kit_][sound_];
    velocity_ = velocity;
    timbre_ = clamp(timbre, 0.0f, 1.0f);
    color_ = clamp(color, -1.0f, 1.0f);
    drive_ = clamp(drive, 0.0f, 1.0f);
    dark_ = 0.0f;
    if (variation > 0.0f) ratio *= 1.0f + 0.06f * variation * noise();   // each hit a little off: pitch (up to about a semitone)...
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
    lp_hz_ = filter >= 0.999f ? 18000.0f : 150.0f * exp2(7.0f * clamp(filter, 0.0f, 1.0f));
    env_amount_ = clamp(envelope, 0.0f, 1.0f);
    env_ = 1.0f;
    // A recorded sound plays instead, faster for a higher pitch; the length cuts it shorter (5 and up: all of it).
    const uint32_t frames = sample_length_ ? *sample_length_ : 0;
    playing_sample_ = sample_ && frames > 1;
    if (playing_sample_) {
        position_ = 0.0f;
        end_ = float(frames - 1) * clamp(length, 0.0f, 1.0f);
        amp_ = noise_amp_ = 0.0f;
        return;
    }
    phase_ = phase2_ = variation > 0.0f ? 0.5f * variation * (noise() + 1.0f) * 0.5f : 0.0f;   // ...and where the wave starts
    pitch_ = r.sweep_hz * ratio;
    amp_ = r.tone_level * velocity;
    noise_amp_ = r.noise_level * velocity;
    age_ = 0;
    hp_x_ = hp_y_ = 0.0f;
    bp_low_ = bp_band_ = 0.0f;
    nlp1_ = nlp2_ = 0.0f;
}

void DrumVoice::sweep_filter(uint32_t frames) {
    if (env_amount_ <= 0.0f) return;
    const float hz = lp_hz_ * exp2(-6.0f * env_amount_ * (1.0f - env_));   // closing as the hit goes (block by block)
    lp_g_ = 1.0f - exp(-2.0f * pi * (hz < 40.0f ? 40.0f : hz) / kRate);
    env_ *= exp(-float(frames) / (0.12f * length_ * kRate + 1.0f));         // about 120 ms, longer with DUREE
}

void DrumVoice::render_sample(float *out, uint32_t frames) {
    sweep_filter(frames);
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
        last_ = s;
        s += offset_;
        offset_ *= 0.993f;
        out[i] += s;
    }
}

void DrumVoice::render_add(float *out, uint32_t frames) {
    if (frames > ENAGA_BLOCK_FRAMES) {                 // (a block at a time)
        for (uint32_t done = 0; done < frames; done += ENAGA_BLOCK_FRAMES)
            render_add(out + done, frames - done < ENAGA_BLOCK_FRAMES ? frames - done : ENAGA_BLOCK_FRAMES);
        return;
    }
    if (playing_sample_) { render_sample(out, frames); return; }
    if (!active()) return;
    sweep_filter(frames);
    const Recipe &r = kRecipes[playing_kit_][sound_];
    // A higher pitch plays faster, as a sample would: frequencies up, times shorter.
    const float shorter = 1.0f / ratio_, longer = length_ * shorter;
    const float sweep_keep = decay(r.sweep_s * shorter), tone_keep = decay(r.tone_s * longer);
    const float noise_keep = decay(r.noise_s * longer);
    // The noise's color: brighter, a high-pass (or a higher one); darker, a low-pass over it.
    const float hp = color_ > 0.0f ? (r.noise_hp > 0.0f ? r.noise_hp * (1.0f - 0.5f * color_) : 0.85f * color_) : r.noise_hp;
    const float dark_g = color_ < 0.0f ? 0.04f + 0.9f * (1.0f + color_) : 1.0f;   // 1: open
    const float mix = r.square ? 1.0f : timbre_, drive = drive_, gain = 1.0f + 4.0f * drive_, back = 1.0f / (1.0f + 1.5f * drive_);
    const float base_hz = r.base_hz * ratio_;
    const float band_hz = clamp(r.band_hz * ratio_, 0.0f, 12000.0f);
    const float band_f = band_hz > 0.0f ? 2.0f * sin_turns(0.5f * band_hz / kRate) : 0.0f;
    const float band_q = 0.35f;            // damping: lower rings more
    const float inv_rate = 1.0f / kRate;
    const float noise_lp = r.noise_lp_hz > 0.0f ? 1.0f - exp(-2.0f * pi * r.noise_lp_hz * ratio_ / kRate) : 0.0f;
    const uint32_t burst_gap = r.bursts > 1 ? uint32_t(r.gap_s * kRate * shorter) : 0;

    // The next frames (in this block) where a clap's next burst comes, and a tweet's next repeat: worked out once a
    // block (no division per frame).
    const uint32_t clap_gap = sound_ == kClap && r.band_hz > 0.0f ? uint32_t(float(kClapGap) * shorter) : 0;
    const uint32_t clap_until = clap_gap * (kClapBursts - 1), burst_until = burst_gap * uint32_t(r.bursts > 1 ? r.bursts - 1 : 0);
    uint32_t clap_at = clap_gap > 0 ? clap_gap - 1 - age_ % clap_gap : ~0u;
    uint32_t burst_at = burst_gap > 0 ? burst_gap - 1 - age_ % burst_gap : ~0u;
    const bool second = r.level2 > 0.0f, driven = playing_kit_ == 1, low = lp_g_ > 0.0f, metal = r.metal_hz > 0.0f;
    float metal_inc[6], metal_ph[6];
    for (int k = 0; k < 6; k++) metal_inc[k] = r.metal_hz * kMetal[k] * ratio_ * inv_rate, metal_ph[k] = metal_[k];
    const float hz2 = r.ratio2 * inv_rate, level2 = r.level2, lp_g = lp_g_;
    float amp = amp_, noise_amp = noise_amp_, pitch = pitch_, phase = phase_, phase2 = phase2_;
    float dark = dark_, last = last_, offset = offset_;
    float lp1 = lp1_, lp2 = lp2_, hp_y = hp_y_, hp_x = hp_x_, nlp1 = nlp1_, nlp2 = nlp2_, bp_low = bp_low_, bp_band = bp_band_;
    uint32_t age = age_;
    float mixed[ENAGA_BLOCK_FRAMES];
    for (uint32_t i = 0; i < frames; i++) {
        float s = 0.0f;

        // The tone.
        if (amp > 1e-5f) {
            const float hz = base_hz + pitch;
            float tone = mix >= 1.0f ? (phase < 0.5f ? 0.6f : -0.6f) : sin_turns(phase);
            if (mix > 0.0f && mix < 1.0f) tone += ((phase < 0.5f ? 0.6f : -0.6f) - tone) * mix;   // sine towards square
            if (second) {                  // a second partial (the rim's crack, metal's ring), following the first
                phase2 = wrap(phase2 + hz * hz2);
                tone += level2 * (mix >= 1.0f ? (phase2 < 0.5f ? 0.6f : -0.6f) : sin_turns(phase2));
            }
            phase = wrap(phase + (hz < 0.0f ? -hz : hz) * inv_rate);
            pitch *= sweep_keep;
            s += tone * amp;
            amp *= tone_keep;
        }

        // The noise.
        if (noise_amp > 1e-5f) {
            float n;
            if (metal) {                   // six squares, a little each
                n = 0.0f;
                for (int k = 0; k < 6; k++) {
                    metal_ph[k] = wrap(metal_ph[k] + metal_inc[k]);
                    n += metal_ph[k] < 0.5f ? 0.3f : -0.3f;
                }
            } else {
                n = noise();
            }
            if (hp > 0.0f) {               // one-pole high-pass
                hp_y = hp * (hp_y + n - hp_x);
                hp_x = n;
                n = hp_y;
            }
            if (noise_lp > 0.0f) {         // one-pole low-pass, twice: rumble, waves
                nlp1 += noise_lp * (n - nlp1);
                nlp2 += noise_lp * (nlp1 - nlp2);
                n = nlp2 * 2.5f;
            }
            if (band_f > 0.0f) {
                bp_low += band_f * bp_band;
                const float high = n - bp_low - band_q * bp_band;
                bp_band += band_f * high;
                n = bp_band;
            }
            if (dark_g < 1.0f) { dark += dark_g * (n - dark); n = dark; }   // darker noise
            s += n * noise_amp;
            noise_amp *= noise_keep;
        }
        if (i == clap_at) {
            if (age < clap_until) noise_amp = r.noise_level * velocity_;   // the next burst
            clap_at += clap_gap;
        }
        if (i == burst_at) {
            if (age < burst_until) {       // the same again: the next tweet, chirp, rattle
                amp = r.tone_level * velocity_;
                noise_amp = r.noise_level * velocity_;
                pitch = r.sweep_hz * ratio_;
            }
            burst_at += burst_gap;
        }

        if (driven) s = soft_clip(s * 1.7f) * 0.8f;   // TECHNO: driven, for punch
        if (drive > 0.0f) s = soft_clip(s * gain) * back;   // DISTO: its own, level kept
        mixed[i] = s;
        age++;
    }
    if (low) {                                         // the low-pass (two one-poles, 12 dB an octave): Enaga's block function
        enaga_one_pole p1 = {lp1}, p2 = {lp2};
        enaga_one_pole_process(&p1, lp_g, mixed, mixed, int(frames));
        enaga_one_pole_process(&p2, lp_g, mixed, mixed, int(frames));
        lp1 = p1.y, lp2 = p2.y;
    }
    for (uint32_t i = 0; i < frames; i++) {
        last = mixed[i];
        out[i] += mixed[i] + offset;
        offset *= 0.993f;
    }
    dark_ = dark, last_ = last, offset_ = offset < 1e-5f && offset > -1e-5f ? 0.0f : offset;
    amp_ = amp, noise_amp_ = noise_amp, pitch_ = pitch, phase_ = phase, phase2_ = phase2;
    lp1_ = lp1, lp2_ = lp2, hp_y_ = hp_y, hp_x_ = hp_x, nlp1_ = nlp1, nlp2_ = nlp2, bp_low_ = bp_low, bp_band_ = bp_band;
    age_ = age;
    for (int k = 0; k < 6; k++) metal_[k] = metal_ph[k];
}

}  // namespace easydaw
