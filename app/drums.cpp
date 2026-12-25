#include "drums.hpp"
#include "block.hpp"
#include "loops.h"
#include "temp.hpp"

#include "fast.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

// The drums are worked out at half the rate (24 kHz, simon: optimised to the most, the highs above 12 kHz no loss under
// the dirty effects), then brought to 48 kHz by the kit (Groove::mix): every time and pitch below goes by kRate.
constexpr float kRate = 0.5f * float(ENAGA_SAMPLE_RATE);
constexpr float kTopHz = 0.45f * kRate;                 // (a filter's highest: under half the rate)
constexpr uint32_t kBlock = ENAGA_BLOCK_FRAMES;  // the most it computes at once (render_add), whatever a job lasts

// A drum, as an analog machine's circuits: times are seconds to fall to 1/e, levels about 0-1.
struct Recipe {
    // BODY: a sine (or triangle, square) from hz + bend down to hz (a negative bend rises: a drop), with a second
    // partial at ratio2 x its pitch (a skin's 1.59, a second head), a click at the hit, a pitch wobble (lfo, a trill)
    // and a pulsing level (am, a croak).
    float hz = 0.0f, bend = 0.0f, bend_s = 0.01f, body_s = 0.0f, body = 0.0f;
    int wave = 0;                          // 0 sine, 1 triangle, 2 square
    float ratio2 = 0.0f, level2 = 0.0f, click = 0.0f;
    float lfo_hz = 0.0f, lfo_depth = 0.0f, am_hz = 0.0f, am_depth = 0.0f;
    // SOURCE: white noise, metal (six squares at the analog hats' odd ratios from src_hz, with some noise: wash) or
    // two squares (a cowbell: src_hz and src_hz x ratio), through a filter (LOW, BAND or HIGH at f_hz, Q) and maybe
    // a high-pass, then its envelope: an attack, a decay, a tail (the clap's room, a cowbell's ring) after `claps`
    // quick bursts.
    int source = 0;                        // 0 none, 1 noise, 2 metal, 3 two squares
    float src_hz = 0.0f, src_ratio = 1.0f, wash = 0.0f;
    int mode = ENAGA_SVF_LOW;
    float f_hz = 0.0f, q = 0.7f, hp_hz = 0.0f;
    float attack_s = 0.0f, noise_s = 0.0f, noise = 0.0f;
    int claps = 0;
    float clap_gap_s = 0.0f, tail_s = 0.0f, tail = 0.0f;
    // The whole hit again, `bursts` times gap_s apart (a bird's tweets, a cricket, a shaker's two shakes).
    int bursts = 0;
    float gap_s = 0.0f;
    // RESONATOR: up to three modes (a bar, a skin, a bell: res_hz, x r2, x r3) struck at the hit and left to ring
    // (res_s to fall, higher modes sooner). Two multiplies a frame each, stopped once quiet.
    float res_hz = 0.0f, res_r2 = 0.0f, res_r3 = 0.0f, res_s = 0.0f, res = 0.0f;

    constexpr Recipe partial(float r, float l) const { Recipe x = *this; x.ratio2 = r; x.level2 = l; return x; }
    constexpr Recipe shape(int w) const { Recipe x = *this; x.wave = w; return x; }
    constexpr Recipe knock(float c) const { Recipe x = *this; x.click = c; return x; }
    constexpr Recipe trill(float hz_, float d) const { Recipe x = *this; x.lfo_hz = hz_; x.lfo_depth = d; return x; }
    constexpr Recipe pulse(float hz_, float d) const { Recipe x = *this; x.am_hz = hz_; x.am_depth = d; return x; }
    constexpr Recipe noise_(float s, float l) const { Recipe x = *this; x.source = 1; x.noise_s = s; x.noise = l; return x; }
    constexpr Recipe metal(float hz_, float w, float s, float l) const {
        Recipe x = *this; x.source = 2; x.src_hz = hz_; x.wash = w; x.noise_s = s; x.noise = l; return x;
    }
    constexpr Recipe squares(float hz_, float r, float s, float l) const {
        Recipe x = *this; x.source = 3; x.src_hz = hz_; x.src_ratio = r; x.noise_s = s; x.noise = l; return x;
    }
    constexpr Recipe filter(int m, float hz_, float q_ = 0.7f) const { Recipe x = *this; x.mode = m; x.f_hz = hz_; x.q = q_; return x; }
    constexpr Recipe high(float hz_) const { Recipe x = *this; x.hp_hz = hz_; return x; }
    constexpr Recipe swell(float s) const { Recipe x = *this; x.attack_s = s; return x; }
    constexpr Recipe clap(int n, float gap, float tail_s_, float tail_) const {
        Recipe x = *this; x.claps = n; x.clap_gap_s = gap; x.tail_s = tail_s_; x.tail = tail_; return x;
    }
    constexpr Recipe ring(float tail_s_, float tail_) const { Recipe x = *this; x.tail_s = tail_s_; x.tail = tail_; return x; }
    constexpr Recipe again(int n, float gap) const { Recipe x = *this; x.bursts = n; x.gap_s = gap; return x; }
    constexpr Recipe modes(float hz_, float r2, float r3, float s, float l) const {
        Recipe x = *this; x.res_hz = hz_; x.res_r2 = r2; x.res_r3 = r3; x.res_s = s; x.res = l; return x;
    }
};

// A body: base pitch, the drop above it (Hz) and how fast it falls, decay, level.
constexpr Recipe body(float hz, float bend, float bend_s, float decay_s, float level) {
    Recipe r;
    r.hz = hz, r.bend = bend, r.bend_s = bend_s, r.body_s = decay_s, r.body = level;
    return r;
}
constexpr Recipe none() { return Recipe(); }

// The six squares' ratios (the analog machine's 205, 304, 370, 523, 540 and 800 Hz).
constexpr float kMetal[6] = {1.0f, 1.4827f, 1.8003f, 2.5460f, 2.6303f, 3.8967f};
constexpr int L = ENAGA_SVF_LOW, B = ENAGA_SVF_BAND, H = ENAGA_SVF_HIGH;

const Recipe kRecipes[kDrumKits][kSoundCount] = {
    {   // BATTERIE: a real kit, played (skins with their partials, the beater, the snare's wires, cymbals' hiss)
        body(57, 230, 0.007f, 0.13f, 1.0f).partial(1.59f, 0.12f).knock(0.35f).noise_(0.006f, 0.25f).filter(L, 3000),  // BOUM
        body(322, 260, 0.004f, 0.023f, 0.42f).partial(1.6f, 0.65f).knock(0.25f).noise_(0.018f, 2.2f)
            .filter(B, 1400, 0.35f).high(200).ring(0.052f, 0.65f)
            .modes(777, 1.49f, 2.14f, 0.026f, 0.10f),                                                                    // TCHAK: skin and wires together
        body(1700, 0, 0.01f, 0.012f, 0.3f).knock(0.4f).noise_(0.025f, 0.9f).filter(B, 2600, 2.5f).high(1200),            // DOIGTS: a finger snap
        none().noise_(0.026f, 0.9f).filter(H, 6000),                                                                      // TSS
        none().noise_(0.3f, 0.45f).filter(B, 8000, 0.6f).high(5000),                                                     // TCHHH
        body(98, 35, 0.03f, 0.24f, 0.85f).partial(1.59f, 0.2f).knock(0.15f).noise_(0.02f, 0.12f).filter(L, 2000)
            .modes(156, 1.35f, 1.67f, 0.12f, 0.22f),                                                                     // DOUM: the skin's modes
        body(165, 45, 0.03f, 0.18f, 0.8f).partial(1.59f, 0.2f).knock(0.15f).noise_(0.015f, 0.12f).filter(L, 3000)
            .modes(262, 1.35f, 1.67f, 0.1f, 0.2f),                                                                       // TOM: the skin's modes
        body(366, 80, 0.003f, 0.012f, 0.35f).partial(2.4f, 0.5f).knock(0.4f).noise_(0.013f, 0.7f).filter(L, 7000, 0.5f).high(400).modes(1090, 1.77f, 3.2f, 0.012f, 0.5f),  // TOC
    },
    {   // TECHNO: the dance floor's machine, dry and punchy, driven
        body(50, 280, 0.022f, 0.42f, 1.0f).knock(0.6f).noise_(0.002f, 0.4f).filter(L, 6000),                             // BOUM
        body(205, 90, 0.015f, 0.09f, 0.5f).partial(1.62f, 0.25f).noise_(0.17f, 0.75f).filter(H, 1200),                   // TCHAK
        none().noise_(0.008f, 1.0f).filter(B, 1400, 1.2f).clap(4, 0.010f, 0.08f, 0.7f),                                 // CLAP: shorter
        none().noise_(0.022f, 0.55f).filter(H, 8500, 0.8f),                                                               // TSS
        none().noise_(0.22f, 0.42f).filter(H, 8000, 0.8f),                                                                // TCHHH: shorter
        body(44, 70, 0.04f, 1.1f, 1.0f),                                                                                  // SUB
        body(118, 70, 0.03f, 0.2f, 0.8f).noise_(0.006f, 0.15f).filter(L, 3000),                                          // TOM: lower
        none().metal(410, 0.2f, 0.42f, 0.45f).filter(B, 6000, 0.8f).high(4000),                                          // RIDE: shorter
    },
    {   // BIP: an old video game's, in square waves and crunchy noise
        body(60, 240, 0.03f, 0.18f, 0.45f).shape(2),
        body(220, 110, 0.02f, 0.05f, 0.3f).shape(2).noise_(0.09f, 0.55f),
        none().noise_(0.04f, 0.6f).filter(L, 3000).again(2, 0.03f),
        none().noise_(0.02f, 0.45f).filter(H, 9000),
        none().noise_(0.15f, 0.4f).filter(H, 9000),
        body(131, 60, 0.06f, 0.2f, 0.4f).shape(2),
        body(196, 90, 0.06f, 0.16f, 0.4f).shape(2),
        body(1046, 0, 0.01f, 0.04f, 0.3f).shape(2).partial(2.0f, 0.6f),
    },
    {   // ANALOG: the classic analog machine's (the 808 way)
        body(49, 90, 0.05f, 0.55f, 1.0f).noise_(0.002f, 0.1f),                                                            // BOUM 808
        body(180, 40, 0.02f, 0.08f, 0.6f).partial(1.83f, 0.4f).noise_(0.14f, 0.5f).filter(L, 6000).high(1500),            // CAISSE: darker wires
        none().noise_(0.006f, 1.0f).filter(B, 1200, 1.8f).high(600).clap(4, 0.011f, 0.11f, 0.55f),                       // CLAP: hands, a short room
        none().metal(205, 0.6f, 0.035f, 0.5f).filter(H, 8000, 0.6f),                                                     // TSS: less ring
        none().metal(205, 0.7f, 0.3f, 0.45f).filter(H, 7500, 0.6f),                                                      // TCHHH
        body(80, 25, 0.05f, 0.45f, 0.9f).noise_(0.004f, 0.1f),                                                           // TOM
        none().squares(540, 1.4815f, 0.012f, 0.7f).filter(B, 900, 0.9f).ring(0.13f, 0.3f),                              // CLOCHE: a quick drop, then it rings
        body(455, 0, 0.004f, 0.015f, 0.6f).partial(3.7f, 0.8f).noise_(0.004f, 0.3f).filter(H, 2000),                     // RIM
    },
    {   // PERCUS: hand drums (a skin's partials, a quick drop, the slap) and little percussion
        body(72, 60, 0.012f, 0.115f, 1.0f).partial(1.59f, 0.35f).noise_(0.015f, 0.35f).filter(L, 2500),  // DJEMBE: low
        body(290, 90, 0.006f, 0.09f, 0.7f).partial(1.59f, 0.4f).knock(0.3f).noise_(0.03f, 0.5f).filter(B, 2500, 1.2f),  // DJEM MAIN: slapped by hand
        none().noise_(0.017f, 0.72f).filter(H, 4200, 0.6f).swell(0.022f).again(2, 0.11f),  // SHAKER: shaken, not hit
        body(2300, 200, 0.002f, 0.006f, 0.25f).knock(0.25f).noise_(0.004f, 0.2f).filter(B, 3500, 0.7f).modes(2300, 2.76f, 0.0f, 0.013f, 0.9f),  // CLAVES: a wooden bar
        body(300, 60, 0.01f, 0.03f, 0.35f).knock(0.3f).metal(2900, 0.15f, 0.15f, 0.55f).filter(B, 7500, 1.5f).high(4000),  // TAMBOURI: jingles
        body(150, 40, 0.01f, 0.22f, 0.85f).partial(1.59f, 0.3f).noise_(0.01f, 0.3f).filter(B, 1500, 1.0f)
            .modes(240, 1.35f, 1.67f, 0.1f, 0.2f),                                                                       // CONGA: lower
        body(300, 70, 0.008f, 0.12f, 0.75f).partial(1.59f, 0.3f).noise_(0.008f, 0.3f).filter(B, 2500, 1.0f)
            .modes(480, 1.35f, 1.67f, 0.07f, 0.2f),                                                                      // BONGO: lower
        body(2600, 200, 0.002f, 0.004f, 0.1f).knock(0.08f).modes(1250, 2.76f, 5.4f, 1.4f, 0.3f),                        // TRIANGLE: a steel bar, ringing
    },
    {   // NATURE
        body(42, 30, 0.1f, 0.5f, 0.6f).noise_(0.5f, 1.6f).filter(L, 260).swell(0.03f),                                    // TONNERRE: shorter
        body(2200, -1600, 0.02f, 0.06f, 0.75f),                                                                           // GOUTTE: a bubble's rising bloop
        body(2600, 2400, 0.025f, 0.06f, 0.45f).trill(28, 0.06f).again(3, 0.1f),                                         // OISEAU: falling tweets, trilled
        none().noise_(0.01f, 1.0f).filter(L, 4000).high(600).again(3, 0.022f),                                           // CRAC
        none().noise_(0.45f, 1.8f).filter(L, 700).swell(0.12f),                                                          // VAGUE: shorter, it rolls in
        body(520, 60, 0.004f, 0.01f, 0.15f).knock(0.06f).noise_(0.004f, 0.1f).filter(B, 3000)
            .modes(520, 2.71f, 5.15f, 2.2f, 0.35f),                                                                      // BOL: a singing bowl struck
        body(4600, 0, 0.005f, 0.012f, 0.35f).partial(1.02f, 0.8f).again(4, 0.032f),                                     // GRILLON
        body(720, 90, 0.006f, 0.02f, 0.2f).knock(0.3f).noise_(0.004f, 0.2f).filter(H, 1500)
            .modes(720, 2.4f, 4.4f, 0.06f, 0.8f),                                                                        // BOIS: a wood block
    },
    {   // ACOUSTIC: a close, dry kit
        body(68, 210, 0.007f, 0.075f, 1.0f).partial(1.5f, 0.35f).knock(0.4f).noise_(0.007f, 0.45f).filter(B, 3200, 0.6f)
            .modes(168, 1.5f, 2.3f, 0.03f, 0.12f),                                                                       // BOUM: the beater, then the skin
        body(285, 271, 0.0035f, 0.026f, 0.55f).partial(1.55f, 0.6f).knock(0.7f).noise_(0.05f, 1.15f).filter(B, 3800, 0.35f).high(700)
            .ring(0.13f, 0.16f).modes(627, 1.37f, 1.86f, 0.035f, 0.35f),                                                     // TCHAK: a tight skin, the wires, the room
        body(520, 90, 0.002f, 0.010f, 0.35f).partial(1.9f, 0.6f).knock(0.5f).noise_(0.006f, 0.5f).filter(B, 4200, 0.7f).high(500)
            .ring(0.06f, 0.03f).modes(1780, 1.52f, 2.31f, 0.017f, 0.5f),                                                 // BAGUETTE: across the rim
        none().metal(505, 0.9f, 0.030f, 0.95f).filter(B, 7600, 0.5f).high(2800).ring(0.09f, 0.08f),                      // TSS
        none().metal(505, 0.9f, 0.20f, 0.7f).filter(B, 7200, 0.5f).high(2600).ring(0.42f, 0.12f),                        // TCHHH
        body(92, 70, 0.016f, 0.20f, 0.85f).partial(1.5f, 0.3f).knock(0.35f).noise_(0.012f, 0.35f).filter(B, 2600, 0.6f)
            .modes(147, 1.42f, 1.93f, 0.12f, 0.24f),                                                                     // DOUM
        body(158, 90, 0.013f, 0.15f, 0.8f).partial(1.5f, 0.3f).knock(0.4f).noise_(0.010f, 0.4f).filter(B, 3400, 0.6f)
            .modes(252, 1.42f, 1.93f, 0.09f, 0.24f),                                                                     // TOM
        none().metal(587, 0.22f, 0.045f, 0.52f).filter(B, 6400, 0.45f).high(2600).ring(0.80f, 0.45f)
            .modes(3370, 1.43f, 2.07f, 0.16f, 0.095f),                                                                   // RIDE: the stick's ping over the wash
    },
};

// Whether a sound is mostly its body's wave (a kick, a tom, a snare's skin): FORME shapes that wave, at no cost to speak of.
constexpr bool waved(const Recipe &r) { return r.body > r.res && 2.0f * r.body >= r.noise; }

// Each sound's level, so that any of a family (kicks, snares, hats...) is about as loud as the others on the same pad, and
// none stands out of its kit (simon, 23 Dec: the TRIANGLE, 8 dB over the cymbals). From their loudness measured, single
// and repeated; within 2.5 dB left alone. After everything that shapes the sound: its timbre stays.
constexpr float kTrim[kDrumKits][kSoundCount] = {
    {1.00f, 1.28f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
    {1.00f, 0.53f, 1.00f, 1.00f, 0.63f, 1.00f, 1.00f, 1.00f},
    {2.24f, 1.00f, 1.41f, 2.24f, 1.00f, 1.68f, 1.78f, 1.26f},
    {1.00f, 1.00f, 1.00f, 2.11f, 1.00f, 1.00f, 1.00f, 1.00f},
    {1.00f, 1.00f, 0.71f, 0.75f, 0.40f, 1.00f, 1.00f, 0.56f},
    {1.00f, 1.00f, 1.00f, 1.68f, 1.00f, 1.00f, 1.26f, 1.00f},
    {1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f, 1.00f},
};

// How loud a resonator's mode k starts, for a hit's level.
float mode_level(float level, int k, float timbre) { return k == 0 ? level : level * (0.45f + 0.55f * timbre) / float(k); }
// How much an envelope keeps each frame to fall to 1/e in `seconds`.
float decay(float seconds) { return seconds > 0.0f ? exp(-1.0f / (seconds * kRate)) : 0.0f; }

}  // namespace

float DrumVoice::random() {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return float(int32_t(seed_)) * (1.0f / 2147483648.0f);
}

void DrumVoice::hush() {
    amp_ = noise_amp_ = tail_amp_ = click_ = 0.0f;
    res_level_[0] = res_level_[1] = res_level_[2] = 0.0f;
    claps_left_ = 0;
    playing_sample_ = false;
}

// Before a new hit or a cut: the next 5 ms of what sounds (with what an earlier cut left), faded out, kept in cut_.
EASYDAW_STEP_CODE void DrumVoice::let_go() {
    if (!cut_ || !active()) return;
    float left[kCut];
    enaga_clear(left, kCut);
    render_add(left, kCut);
    for (int i = 0; i < kCut; i++) {
        const float u = float(kCut - i) * (1.0f / float(kCut + 1));
        cut_[i] = left[i] * (u * u * (3.0f - 2.0f * u));
    }
    cut_at_ = 0;
}

void DrumVoice::add_cut(float *out, uint32_t frames) {
    const int left = kCut - cut_at_, n = int(frames) < left ? int(frames) : left;
    const float *const from = cut_ + cut_at_;
    enaga_add(out, from, n);
    cut_at_ += n;
}

void DrumVoice::ramp_lift(float *x, uint32_t frames) {
    const float step = (1.0f - lift_) * (1.0f / float(kBlock));
    easydaw_ramp(x, frames, lift_, step);
    lift_ = frames >= kBlock ? 1.0f : lift_ + step * float(frames);
}

EASYDAW_STEP_CODE void DrumVoice::trigger(float velocity, float ratio, float length, float filter, float envelope, float timbre, float noise,
                        float variation, float drive, float click, float drop, float form, float hold, float from, float to) {
    const Recipe &r = kRecipes[kit_][sound_];
    timbre = clamp(timbre, 0.0f, 1.0f);
    noise = clamp(noise, -1.0f, 1.0f);
    const float noise_gain = noise < 0.0f ? 1.0f + 0.9f * noise : 1.0f + 2.0f * noise;   // DOSE BRUIT: 0.1 .. 1 .. 3
    const bool recorded = sample_ && sample_length_ && *sample_length_ > 1;
    // DOSE BRUIT up: more noise against the body, not a louder hit (up to 9.5 dB on a hat, all noise): 3 dB at most.
    if (noise_gain > 1.0f && r.source > 0 && !recorded) {
        const float skin = r.body * r.body + r.res * r.res, wires = r.noise * r.noise;
        const float same = 1.41f * sqrt((skin + wires) / (skin + noise_gain * noise_gain * wires));
        if (same < 1.0f) velocity *= same;
    }
    if (variation > 0.0f) ratio *= 1.0f + 0.06f * variation * random();   // each hit a little off: pitch (up to about a semitone)...
    // A bar or a bell struck again rings on, its waves where they are, as loud as this hit asks: a new ring over the
    // old one's fading end doubled for 5 ms, a tick at every hit (simon heard it on the TRIANGLE).
    float on1[kModes] = {}, on2[kModes] = {};
    const bool rings_on = !recorded && !playing_sample_ && audible() && playing_kit_ == kit_ && playing_sound_ == sound_ && ratio_ == ratio;
    for (int k = 0; k < kModes && rings_on; k++) {
        if (res_level_[k] < 1e-3f) continue;
        const float to = mode_level(r.res * velocity, k, timbre) / res_level_[k];
        on1[k] = res_y1_[k] * to, on2[k] = res_y2_[k] * to;
        res_y1_[k] -= on1[k], res_y2_[k] -= on2[k];   // (what let_go fades: only what this ring had more, or less)
    }
    if (audible()) let_go();               // (what still sounds goes on, fading, under the new hit)
    else cut_at_ = kCut;
    lift_ = 1.0f;
    playing_kit_ = kit_, playing_sound_ = sound_;
    velocity_ = velocity;
    timbre_ = timbre;
    drive_ = clamp(drive, 0.0f, 1.0f);
    form_ = clamp(form, 0.0f, 1.0f), form_top_ = 0.0f;
    noise_gain_ = noise_gain;
    ratio_ = ratio;
    length_ = length;
    // The low-pass: open at 1; down to about 150 Hz at 0. Two one-poles, 12 dB an octave.
    if (filter >= 0.999f) {
        lp_g_ = 0.0f;
    } else {
        const float hz = 150.0f * exp2(7.0f * clamp(filter, 0.0f, 1.0f));
        lp_g_ = 1.0f - exp(-2.0f * pi * hz / kRate);
    }
    lp1_ = lp2_ = drive_mem_[0] = drive_mem_[1] = 0.0f;
    lp_hz_ = filter >= 0.999f ? 18000.0f : 150.0f * exp2(7.0f * clamp(filter, 0.0f, 1.0f));
    env_amount_ = clamp(envelope, 0.0f, 1.0f);
    env_ = 1.0f;
    // A recorded sound plays instead, faster for a higher pitch; the length cuts it shorter (5 and up: all of it).
    const uint32_t frames = sample_length_ ? *sample_length_ : 0;
    playing_sample_ = sample_ && frames > 1;
    if (playing_sample_) {
        if (from > to) { const float c = from; from = to, to = c; }
        from = clamp(from, 0.0f, 1.0f), to = clamp(to, 0.0f, 1.0f);
        position_ = float(frames - 1) * from;
        end_ = position_ + float(frames - 1) * (to - from) * clamp(length, 0.0f, 1.0f);
        if (from > 0.0f) lift_ = 0.0f;                 // (begun inside the sound: from silence, within a block)
        hush();
        playing_sample_ = true;
        shaped_ = timbre_ > 0.0f || noise != 0.0f || click != 0.0f || drop != 0.0f || drive_ > 0.0f || form_ > 0.0f || hold > 0.0f;
        if (!shaped_) return;
        noise_ = noise, click_set_ = clamp(click, -1.0f, 1.0f), drop_ = clamp(drop, -1.0f, 1.0f);
        knock_ = 1.0f, level_ = 0.0f, bright_back_ = 1.0f, bright_same_ = SameLevel();
        for (float &s : split_) s = 0.0f;
        age_ = 0;
        hold = clamp(hold, 0.0f, 1.0f);
        if (hold > 0.0f && hold_loop_) loop_ = *hold_loop_;
        else loop_ = HoldLoop();
        holding_ = loop_.to > loop_.from && float(loop_.to) < end_ && float(loop_.from) >= position_;
        // (its half second counts from where the sound can be held)
        hold_to_ = holding_ ? uint32_t(0.5f * hold * hold * kRate + (float(loop_.from) - position_) / (2.0f * ratio_)) : 0;
        if (holding_) next_round();
        return;
    }
    // Analog: the body's oscillator starts at the top of its wave's rise (phase 0, sin 0: no jump).
    phase_ = phase2_ = variation > 0.0f ? 0.25f * variation * (random() + 1.0f) * 0.5f : 0.0f;   // ...and where the wave starts
    lfo_ = am_ = 0.0f;
    click = clamp(click, -1.0f, 1.0f), drop = clamp(drop, -1.0f, 1.0f);
    click_gain_ = click < 0.0f ? 1.0f + click : 1.0f + 2.0f * click;   // ATTAQUE CLIC
    drop_gain_ = drop < 0.0f ? 1.0f + drop : 1.0f + 3.0f * drop;       // CHUTE HAUTEUR
    pitch_ = r.bend * ratio * drop_gain_;
    // CHUTE HAUTEUR where the body has no drop of its own: it gets one (half its pitch at most, up or down), and a
    // sound made of noise or metal has its source and filter fall (or rise) instead. Every drum answers the knob.
    if (r.bend == 0.0f && r.body > 0.0f) pitch_ = 0.5f * r.hz * ratio * drop;
    src_drop_ = (r.bend == 0.0f || r.body <= 0.0f) && r.source > 0 ? drop : 0.0f;
    // DOSE BRUIT where there is no noise: turned up it adds a breath under the body; down, it softens the click.
    const bool tone_only = r.source == 0 || r.noise < 0.25f;   // (or hardly any)
    grit_ = tone_only && noise > 0.0f ? noise : 0.0f;
    grit_lp_ = 0.0f;
    amp_ = r.body * velocity;
    // The beater: as made, more with TIMBRE, and ATTAQUE CLIC (a sound without one gets one when turned up).
    click_ = (r.click + (click > 0.0f ? 0.3f * click : 0.0f)) * (1.0f + 1.5f * timbre_) * click_gain_ * velocity;
    if (tone_only && noise < 0.0f) click_ *= noise_gain_;
    // The source: its filters (TIMBRE opens them up to an octave higher), its envelope.
    const float bright = exp2(timbre_);
    if (r.f_hz > 0.0f) src_c_ = SvfCoefficients::from_q(clamp(r.f_hz * ratio * bright, 20.0f, kTopHz), r.q, kRate);
    if (r.hp_hz > 0.0f) hp_c_ = SvfCoefficients::from_q(clamp(r.hp_hz * ratio, 20.0f, kTopHz), 0.7f, kRate);
    svf_ = enaga_svf{0.0f, 0.0f};
    svf_hp_ = enaga_svf{0.0f, 0.0f};
    for (int k = 0; k < 6; k++) enaga_oscillator_reset(&metal_[k], 0.0f);
    const float level = r.noise * noise_gain_ * velocity;
    noise_amp_ = r.attack_s > 0.0f ? 2e-4f : level;   // (with an attack: a trace, so the voice counts as playing)
    claps_left_ = r.claps > 1 ? r.claps - 1 : 0;
    tail_amp_ = r.tail > 0.0f && claps_left_ == 0 ? r.tail * noise_gain_ * velocity : 0.0f;
    attack_from_ = 0;
    age_ = 0;
    // TENUE: from where the sound is whole (a shaker swung, the clap's last hands).
    hold = clamp(hold, 0.0f, 1.0f);
    hold_to_ = hold <= 0.0f ? 0 : uint32_t((0.5f * hold * hold + (r.attack_s + (r.claps > 1 ? r.clap_gap_s * float(r.claps - 1) : 0.0f)) / ratio) * kRate);
    // The resonator's modes: each starts on its sine (no jump); TIMBRE brings the upper ones up.
    for (int k = 0; k < kModes; k++) {
        const float m = k == 0 ? 1.0f : k == 1 ? r.res_r2 : r.res_r3;
        const float turns = r.res_hz * m * ratio / kRate;
        const float time = r.res_s * length / (ratio * (1.0f + (1.6f - 1.5f * timbre_) * float(k)));   // TIMBRE: wood (upper modes damped) to metal (they ring)
        res_level_[k] = 0.0f, res_y1_[k] = res_y2_[k] = 0.0f;
        if (r.res <= 0.0f || m <= 0.0f || turns >= 0.45f || time <= 0.0f) continue;
        const float rr = decay(time), level = mode_level(r.res * velocity, k, timbre_);
        res_a_[k] = 2.0f * rr * sin_turns(turns + 0.25f);
        res_b_[k] = rr * rr;
        res_y1_[k] = level * sin_turns(turns);
        if (on1[k] != 0.0f || on2[k] != 0.0f) res_y1_[k] = on1[k], res_y2_[k] = on2[k];
        res_level_[k] = level;
        res_ln_[k] = -1.0f / (time * kRate);
        res_block_[k] = exp(float(kBlock) * res_ln_[k]);
        if (hold_to_ > 0) res_a_[k] = 2.0f * sin_turns(turns + 0.25f), res_b_[k] = 1.0f;   // (it rings without dying, till end_hold)
    }
}

// TENUE is over: the resonator's modes begin to fall.
void DrumVoice::end_hold() {
    hold_to_ = 0;
    for (int k = 0; k < kModes; k++) {
        if (res_level_[k] < 1e-4f) continue;
        const float rr = exp(res_ln_[k]);
        res_a_[k] *= rr, res_b_[k] = rr * rr;
    }
}

// FORME on a sound that is no wave of ours to shape (a hat's hiss, a bar's ring): the hit cut flat at a part of its own level,
// so it turns grainy; as loud as it was.
void DrumVoice::square_off(float *x, uint32_t n, float top) {
    const float was = form_top_ > 0.0f ? form_top_ : top;
    // All in one loop (the processor is nearly full): the gain that keeps it no louder is the block before's. The hit's first
    // block, its loudest: its own, a loop more.
    const bool first = form_top_ <= 0.0f;
    if (first) form_was_ = form_back_ = 1.0f;
    const float set[5] = {was, (top - was) / float(n), form_, form_was_, (form_back_ - form_was_) / float(n)};
    float sums[2];
    easydaw_square_off(x, n, set, sums);               // (loops.ti.c)
    form_top_ = top, form_was_ = form_back_;
    form_back_ = form_same_.follow(sums[0], sums[1], 2 * n);
    if (first) form_was_ = form_back_, easydaw_ramp(x, n, form_back_, 0.0f);
}

// DISTO SON, no louder than without (a soft hat came out 6 dB up).
void DrumVoice::overdrive(float *x, uint32_t n) {
    const float before = easydaw_energy(x, n);
    // The tracks' DISTO (Groove::shape): an overdrive, the lows under 180 Hz clean.
    const float push = 1.0f + drive_ * (5.0f + 24.0f * drive_);
    const float set[7] = {push, drive_ < 0.125f ? 8.0f * drive_ : 1.0f, 0.03f, 0.95f - 0.25f * drive_, 0.0460f, (1.0f + 0.5f * push) / push, 0.0f};
    float sums[2] = {0.0f, 0.0f};
    easydaw_overdrive(x, n, drive_mem_, set, sums);   // (loops.ti.c)
    const float same = (1.0f - 0.2f * drive_) * drive_same_.follow(before, easydaw_energy(x, n), 2 * n);   // (flatter: a little less)
    easydaw_ramp(x, n, drive_back_, (same - drive_back_) / float(n));
    drive_back_ = same;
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
    const float fade = 960.0f * ratio_;   // 20 ms of output before the end (in the sound's frames)
    const float step = ratio_ * (float(ENAGA_SAMPLE_RATE) / kRate);   // (the sound at 48 kHz, played at kRate)
    if (position_ >= end) { playing_sample_ = false; return; }
    float x[ENAGA_BLOCK_FRAMES];
    const bool lifted = lift_ != 1.0f, apart = lifted || shaped_;
    if (apart) enaga_clear(x, int(frames));
    if (holding_) {
        read_held(x, frames, step, end);
    } else {
        // CHUTE HAUTEUR: up to two octaves off at the hit, back in about 40 ms (as the source's, below), a few frames at a time.
        const uint32_t run = shaped_ && drop_ != 0.0f ? 16 : frames;
        for (uint32_t i = 0; i < frames && playing_sample_; i += run) {
            const uint32_t n = frames - i < run ? frames - i : run;
            float st[3] = {position_, lp1_, lp2_};     // (loops.ti.c; it stops at the end)
            playing_sample_ = easydaw_drum_sample((apart ? x : out) + i, sample_, n, st, step * fallen(n), end, 1.0f / (fade > 1e-6f ? fade : 1e-6f), fade,
                                                  velocity_, shaped_ ? 0.0f : lp_g_) != 0;
            position_ = st[0];
            if (!shaped_) lp1_ = st[1], lp2_ = st[2];
        }
    }
    if (shaped_) shape_sample(x, frames);
    if (lifted) ramp_lift(x, frames);
    if (apart) enaga_add(out, x, int(frames));
}

// CHUTE HAUTEUR on a recorded sound: how much faster it is read now.
float DrumVoice::fallen(uint32_t n) {
    if (!shaped_ || drop_ == 0.0f) return 1.0f;
    const bool up = drop_ > 0.0f;                      // (from above, shorter: it goes through the sound faster, which must still be there after)
    const float now = exp2((up ? 1.5f : 2.0f) * drop_);
    drop_ *= exp(-float(n) / ((up ? 0.028f : 0.04f) * kRate));
    if (drop_ < 0.002f && drop_ > -0.002f) drop_ = 0.0f;
    return now;
}

// TENUE: how far back the next round goes: a whole number of the sound's own waves (its note goes on), another number each
// time (its hiss doesn't buzz); a hiss, any length.
void DrumVoice::next_round() {
    const HoldLoop &h = loop_;
    const uint32_t most = h.to - h.from;
    const float u = 0.5f + 0.5f * random();
    if (h.period == 0) { round_ = most / 2 + uint32_t(u * float(most / 2)); return; }
    const uint32_t waves = most / h.period, least = waves > 1 ? (waves + 1) / 2 : 1;
    round_ = h.period * (least + uint32_t(u * float(waves - least) + 0.5f));
}

// TENUE: the sound up to where it can be held, then round and round there, its fall made up for, each round over the one before's
// end; the time over, it goes on from where it is and dies away.
void DrumVoice::read_held(float *x, uint32_t frames, float step, float end) {
    const HoldLoop h = loop_;
    const float *const d = sample_;
    const float to = float(h.to), from = float(h.from), fade = 960.0f * ratio_;
    const auto flat = [&](float at) { return at > from ? exp(-h.fall * (at - from)) : 1.0f; };
    uint32_t n = 0;
    for (uint32_t i = 0; i < frames; i += n) {
        if (position_ >= end) { playing_sample_ = false; return; }
        if (position_ >= to) position_ -= float(round_), next_round();
        // (half a round laid over the other half; less where the sound has not that much before it)
        const float round = float(round_), room = to - round - 1.0f, over = 0.5f * round < room ? 0.5f * round : room, joint = to - over;
        n = frames - i < 16 ? frames - i : 16;
        const float by = step * fallen(n);
        if (position_ < joint && age_ + i >= hold_to_) {   // its time over (not in the middle of a joint): the rest as recorded, at the level it is at
            holding_ = false;
            velocity_ *= flat(position_);
            float st[3] = {position_, 0.0f, 0.0f};
            playing_sample_ = easydaw_drum_sample(x + i, d, frames - i, st, by, end, 1.0f / fade, fade, velocity_, 0.0f) != 0;
            position_ = st[0];
            return;
        }
        // Up to the joint, or to its end: the gains go straight from one end of the piece to the other.
        const bool in = position_ >= joint;
        const uint32_t most = 1 + uint32_t(((in ? to : joint) - position_) / by);
        if (n > most) n = most;
        const float last = position_ + by * float(n), one = 1.0f / float(n);
        const auto gain = [&](float at) { const float left = end - at; return velocity_ * (left >= fade ? 1.0f : left > 0.0f ? left / fade : 0.0f); };
        float a = gain(position_) * flat(position_), b = gain(last) * flat(last);
        if (in) {
            float u = (position_ - joint) / over, v = (last - joint) / over;
            v = v > 1.0f ? 1.0f : v;
            const bool hiss = h.period == 0;
            const float p = gain(position_) * flat(position_ - round) * (hiss ? enaga::dsp::sqrt(u) : u), q = gain(last) * flat(last - round) * (hiss ? enaga::dsp::sqrt(v) : v);
            easydaw_read_ramp(x + i, d, n, position_ - round, by, p, (q - p) * one);
            a *= hiss ? enaga::dsp::sqrt(1.0f - u) : 1.0f - u, b *= hiss ? enaga::dsp::sqrt(1.0f - v) : 1.0f - v;
        }
        easydaw_read_ramp(x + i, d, n, position_, by, a, (b - a) * one);
        position_ = last;
    }
}

// The settings of SYNTHESE on a recorded sound, in the order a kit's own go through them (the loops: loops.ti.c).
void DrumVoice::shape_sample(float *x, uint32_t n) {
    // The sound's level, its peaks followed down: what the noise, the click and FORME go by.
    const float top = easydaw_top(x, n), was = level_, fell = was * exp(-float(n) / (0.012f * kRate));
    level_ = top > fell ? top : fell;
    const float from = age_ == 0 ? level_ : was, slope = (level_ - from) / float(n);
    // ATTAQUE CLIC: to the left the hit's first 10 ms or so fade in; to the right its highs jump out, and a beater's tick.
    if (click_set_ < 0.0f && knock_ > 1e-4f) {
        knock_ = easydaw_knock_off(x, n, knock_, click_set_, decay(0.008f));
    } else if (click_set_ > 0.0f && knock_ > 1e-4f) {
        float st[3] = {split_[2], knock_, click_last_};
        seed_ = easydaw_knock(x, n, st, click_set_, level_, decay(0.004f), seed_);
        split_[2] = st[0], knock_ = st[1], click_last_ = st[2];
    }
    // DOSE BRUIT: to the right a breath as long as the sound and under it; to the left its own hiss goes (what is over 1.5 kHz).
    if (noise_ < 0.0f) easydaw_unhiss(x, n, split_, 0.9f * noise_);
    else if (noise_ > 0.0f) seed_ = easydaw_hit_breath(x, n, split_, 0.55f * noise_ * from, 0.55f * noise_ * slope, seed_);
    // TIMBRE SON: its highs up, and harmonics of its own for one that has none; as loud.
    if (timbre_ > 0.0f) {
        float st[3] = {split_[3], bright_low_, bright_top_}, sums[2];
        easydaw_brighten(x, n, st, timbre_, level_, 5.0f / (level_ > 1e-4f ? level_ : 1e-4f), sums);
        split_[3] = st[0], bright_low_ = st[1], bright_top_ = st[2];
        const float same = bright_same_.follow(sums[0], sums[1], 2 * n);
        if (age_ == 0) bright_back_ = same;
        easydaw_ramp(x, n, bright_back_, (same - bright_back_) / float(n));
        bright_back_ = same;
    }
    age_ += n;
    if (form_ > 0.0f) square_off(x, n, 0.6f * level_);
    if (drive_ > 0.0f) overdrive(x, n);
    if (lp_g_ > 0.0f) {
        enaga_one_pole p1 = {lp1_}, p2 = {lp2_};
        easydaw_one_pole(x, n, &p1.y, lp_g_);
        easydaw_one_pole(x, n, &p2.y, lp_g_);
        lp1_ = p1.y, lp2_ = p2.y;
    }
}

// Where a recorded sound can be held (TENUE): after its peak, where its wave repeats best while it is still strong.
HoldLoop hold_place(const float *x, uint32_t count, void (*rest)()) {
    HoldLoop h;
    constexpr uint32_t kSpan = 480;                    // (10 ms)
    if (count < 5 * kSpan) return h;
    const auto level = [&](uint32_t at, uint32_t span) {
        float e = 0.0f;
        for (uint32_t i = at; i < at + span && i < count; i += 2) e += x[i] * x[i];
        return enaga::dsp::sqrt(e * (2.0f / float(span)));
    };
    float most = 0.0f;
    uint32_t peak = 0;
    for (uint32_t at = 0; at + kSpan < count; at += kSpan / 2) { const float l = level(at, kSpan); if (l > most) most = l, peak = at; }
    if (most < 1e-4f) return h;
    // Its wave there against the same a little later: 1, the same shape (its level apart).
    const auto alike = [&](uint32_t at, uint32_t lag, uint32_t by) {
        const uint32_t span = lag > 720 ? lag : 720;
        float s = 0.0f, a = 1e-9f, b = 1e-9f;
        if (at + lag + span >= count) return 0.0f;
        for (uint32_t i = at; i < at + span; i += by) s += x[i] * x[i + lag], a += x[i] * x[i], b += x[i + lag] * x[i + lag];
        return s / enaga::dsp::sqrt(a * b);
    };
    // Its period first on one frame in 8 (their means): 10 times less to read. (static: 5 KB, the main context's only)
    constexpr uint32_t kFew = 8, kFar = 7200, kSlow = 1500;
    static float few[(kFar + 2 * kSlow) / kFew + 8];
    const uint32_t first = peak + kSpan / 2;
    uint32_t there = 0;
    for (uint32_t i = first; there < sizeof few / sizeof few[0] && i + kFew <= count; i += kFew, there++) {
        float s = 0.0f;
        for (uint32_t k = 0; k < kFew; k++) s += x[i + k];
        few[there] = s;
    }
    float best = 0.0f, most_apt = 0.0f;                // (the most alike, a louder place preferred)
    uint32_t place = 0, period = 0;
    for (uint32_t at = first; at + 3 * kSpan < count && at < peak + kFar; at += kSpan / 2) {
        if (rest) rest();
        const float loud = level(at, 2 * kSpan) / most;
        if (loud < 0.2f) break;  // (14 dB under its peak: no further)
        const float *const f = few + (at - first) / kFew;
        const uint32_t left = there - (at - first) / kFew;
        float r = 0.0f;
        uint32_t lag = 0;
        bool dipped = false;                           // (32 to 800 Hz)
        for (uint32_t l = 7; l < kSlow / kFew; l++) {
            const uint32_t span = l > 90 ? l : 90;
            if (l + span > left) break;
            float e[3];
            easydaw_alike_sums(f, f + l, span, e);
            const float v = e[0] / enaga::dsp::sqrt(e[1] * e[2] + 1e-12f);
            dipped = dipped || v < 0.3f;
            if (dipped && v > r + 0.03f) r = v, lag = l * kFew;
        }
        if (lag == 0) continue;
        uint32_t fine = lag;
        r = 0.0f;
        for (uint32_t l = lag - 6; l <= lag + 6; l++) { const float v = alike(at, l, 2); if (v > r) r = v, fine = l; }
        const float apt = r + 0.15f * loud;
        if (r > 0.75f && apt > most_apt + 0.01f) most_apt = apt, best = r, place = at, period = fine;
    }
    if (best > 0.75f) {
        const uint32_t waves = 1 + 1440 / period;      // (30 ms and more, a whole number of waves, as long as they stay alike)
        h.period = period, h.from = place, h.to = place + period;
        for (uint32_t w = 2; w <= waves && h.to + period + kSpan < count && alike(place, w * period, 2) > 0.7f; w++) h.to += period;
        if (h.to + kSpan >= count) return HoldLoop();
    } else {
        h.from = peak + kSpan / 2, h.to = h.from + 2880;   // (a hiss: 60 ms)
        if (h.to + kSpan >= count) h.to = count - kSpan - 1;
        if (h.to < h.from + kSpan) return HoldLoop();
    }
    const uint32_t span = h.period > kSpan ? h.period : h.period ? h.period * (1 + kSpan / h.period) : kSpan;   // (whole waves: a level, not where in the wave)
    const float f = enaga::dsp::log(level(h.to, span) / level(h.from, span)) / float(h.to - h.from);
    h.fall = f < 0.0f ? f : 0.0f;                      // (never a rise)
    // A round goes back up to its whole length and is read half a round before: never before the sound's start.
    return h;
}

// The body's loop: its state and the block's values. Per frame the pitch is base + pitch x bend turns.
struct BodyState {
    float pitch, phase, phase2, amp;
    float base, bend, hard, ratio2, level2, bend_keep, body_keep;
    bool triangle;
    float width;                           // a square's (TIMBRE: thinner, brighter)
};
enum BodyWave : int { kBodySine, kBodyHard, kBodySquare, kBodyTriangle, kBodyAny };
// One loop per wave and with or without the second partial: no branch inside, the phases wrapped by a compare.
// kBodyAny: any wave, and a pitch that could pass the rate (the wrap by floor).
template <int kWave, bool kSecond>
static void body_loop(float *out, int n, BodyState &s) {
    float pitch = s.pitch, phase = s.phase, phase2 = s.phase2, amp = s.amp;
    const float base = s.base, bend = s.bend, hard = s.hard, ratio2 = s.ratio2, level2 = s.level2;
    const float bend_keep = s.bend_keep, body_keep = s.body_keep, width = s.width;
    for (int i = 0; i < n; i++) {
        const float hz = base + pitch * bend, inc = hz < 0.0f ? -hz : hz;
        float tone;
        if (kWave == kBodyTriangle || (kWave == kBodyAny && s.triangle)) {
            tone = 4.0f * (phase < 0.5f ? phase : 1.0f - phase) - 1.0f;
        } else if (kWave == kBodySquare) {
            tone = ((phase < width ? 1.0f : 0.0f) - width) * 1.4f;   // (no DC, whatever the width; 0.7 at a half)
        } else if (kWave == kBodySine) {
            tone = sin01(phase);
        } else {
            const float sine = sin01(phase), sq = phase < 0.5f ? 0.7f : -0.7f;
            tone = sine + (sq - sine) * hard;
        }
        if (kSecond) {
            tone += level2 * sin01(phase2);
            phase2 += inc * ratio2;
            if (kWave == kBodyAny) phase2 = wrap(phase2);
            else phase2 = phase2 >= 1.0f ? phase2 - 1.0f : phase2;
        }
        phase += inc;
        if (kWave == kBodyAny) phase = wrap(phase);
        else phase = phase >= 1.0f ? phase - 1.0f : phase;
        pitch *= bend_keep;
        out[i] = tone * amp;
        amp *= body_keep;
    }
    s.pitch = pitch, s.phase = phase, s.phase2 = phase2, s.amp = amp;
}

// The sine bodies (TIMBRE at 0) in two stages: what each sample takes from the one before (pitch, phases, level:
// short sums), then the sines, four side by side, which wait on nothing. One loop with its sines inside took about
// 130 cycles a sample on the unit with the second partial; n: a block at most.
template <bool kSecond>
static void body_sines(float *out, int n, BodyState &s) {
    float state[4] = {s.pitch, s.phase, s.phase2, s.amp};   // (loops.ti.c: one loop, TI's cl6x overlaps the sines)
    if (kSecond) easydaw_drum_sine_two(out, uint32_t(n), state, s.base, s.bend, s.bend_keep, s.body_keep, s.ratio2, s.level2);
    else easydaw_drum_sine(out, uint32_t(n), state, s.base, s.bend, s.bend_keep, s.body_keep);
    s.pitch = state[0], s.phase = state[1], s.phase2 = state[2], s.amp = state[3];
}

// The fades of the drum as it plays now (see keeps_): out of line, run once a hit at most.
EASYDAW_STEP_CODE __attribute__((noinline)) void DrumVoice::set_keeps() {
    const Recipe &r = kRecipes[playing_kit_][playing_sound_];
    const float shorter = 1.0f / ratio_, longer = length_ * shorter;
    keeps_.recipe = &r, keeps_.ratio = ratio_, keeps_.length = length_;
    keeps_.shorter = shorter;
    keeps_.bend = decay(r.bend_s * shorter), keeps_.body = decay(r.body_s * longer);
    keeps_.click = decay(0.0012f);                     // the beater: about a millisecond
    keeps_.hands = decay(r.noise_s * shorter), keeps_.noise = decay(r.noise_s * longer);
    keeps_.tail = decay(r.tail_s * longer);
}

void DrumVoice::render_add(float *out, uint32_t frames) {
    if (frames > ENAGA_BLOCK_FRAMES) {                 // (a block at a time)
        for (uint32_t done = 0; done < frames; done += ENAGA_BLOCK_FRAMES)
            render_add(out + done, frames - done < ENAGA_BLOCK_FRAMES ? frames - done : ENAGA_BLOCK_FRAMES);
        return;
    }
    if (cut_at_ < kCut) add_cut(out, frames);
    if (playing_sample_) { render_sample(out, frames); return; }
    if (!active()) return;
    sweep_filter(frames);
    const Recipe &r = kRecipes[playing_kit_][playing_sound_];
    const int n = int(frames);
    // A higher pitch plays faster, as a sample would: frequencies up, times shorter. DUREE: longer.
    if (keeps_.recipe != &r || keeps_.ratio != ratio_ || keeps_.length != length_) set_keeps();
    if (hold_to_ > 0 && age_ >= hold_to_) end_hold();
    const bool held = hold_to_ > 0;                    // TENUE
    const float shorter = keeps_.shorter;
    const float inv_rate = 1.0f / kRate;
    float body[ENAGA_BLOCK_FRAMES], src[ENAGA_BLOCK_FRAMES];

    // The body: a loop for each kind of wave, with no branch inside and members in locals (see CLAUDE.md), then
    // the click's own (short: it is gone after a few ms; its noise runs on, so each hit's stays what it was).
    float amp = amp_, click = click_;
    if (amp > 1e-5f || click > 1e-5f) {
        const float bend_keep = keeps_.bend, body_keep = held ? 1.0f : keeps_.body, click_keep = keeps_.click;
        const float wobble = r.lfo_depth > 0.0f ? 1.0f + r.lfo_depth * sin_turns(lfo_) : 1.0f;   // (a block at a time)
        lfo_ = wrap(lfo_ + r.lfo_hz * float(n) * inv_rate);
        // TIMBRE: towards square; FORME: all the way there, the wave itself (simon: a setting of the synthesis), on a square: rounded.
        const float timbred = timbre_ * 0.7f, hard = r.wave == 2 ? 1.0f - form_ : waved(r) && form_ > timbred ? form_ : timbred;
        BodyState b = {pitch_, phase_, phase2_, amp, r.hz * ratio_ * wobble * inv_rate, wobble * inv_rate, hard,
                       r.ratio2, r.level2, bend_keep, body_keep, r.wave == 1, 0.5f - 0.4f * timbre_};
        const bool second = r.level2 > 0.0f;
        const float bent = (pitch_ < 0.0f ? -pitch_ : pitch_) * b.bend, top = b.base + bent;   // the fastest it turns, a frame
        if (hard == 0.0f && r.wave != 1 && b.base > 1e-6f && bent < 0.001f * b.base
            && b.base * (second && r.ratio2 > 1.0f ? r.ratio2 : 1.0f) < 0.45f) {
            // A sine whose fall is over (under a tenth of a percent left, about 2 cents: from here on it stays put):
            // Enaga's oscillator for the waves, then the decay, two short loops instead of the sine computed here.
            enaga_clear(body, n);
            enaga_oscillator o;
            enaga_oscillator_reset(&o, b.phase);
            enaga_oscillator_add(&o, body, n, ENAGA_WAVE_SINE, b.base, 1.0f / b.base, 1.0f, 0.5f);
            b.phase = enaga_oscillator_phase(&o);
            if (second) {
                enaga_oscillator_reset(&o, b.phase2);
                enaga_oscillator_add(&o, body, n, ENAGA_WAVE_SINE, b.base * r.ratio2, 1.0f / (b.base * r.ratio2), r.level2, 0.5f);
                b.phase2 = enaga_oscillator_phase(&o);
            }
            float a = b.amp;
            for (int i = 0; i < n; i++) {
                body[i] *= a;
                a *= body_keep;
            }
            b.amp = a;
            b.pitch = 0.0f;
        } else if (!(b.base >= 0.0f && top < 1.0f && (!second || top * r.ratio2 < 1.0f)))   // (past the rate: never, but right)
            second ? body_loop<kBodyAny, true>(body, n, b) : body_loop<kBodyAny, false>(body, n, b);
        else if (r.wave != 1 && hard == 0.0f) second ? body_sines<true>(body, n, b) : body_sines<false>(body, n, b);
        else {                                         // triangle, square, a sine towards a square (loops.ti.c)
            float st[4] = {b.pitch, b.phase, b.phase2, b.amp};
            easydaw_drum_wave(body, uint32_t(n), st, r.wave == 1 ? 1 : hard == 1.0f ? 2 : 3, b.base, b.bend, b.bend_keep,
                              b.body_keep, b.ratio2, second ? b.level2 : 0.0f, b.hard, b.width);
            b.pitch = st[0], b.phase = st[1], b.phase2 = st[2], b.amp = st[3];
        }
        pitch_ = b.pitch, phase_ = b.phase, phase2_ = b.phase2, amp = b.amp;
        float cl = click_last_;
        uint32_t cs = click_seed_;
        if (click > 1e-7f) {
            click = easydaw_drum_click(body, uint32_t(n), &cl, &cs, click, click_keep);   // differentiated noise, bright and short
        } else {
            for (int i = 0; i < n; i++) cs ^= cs << 13, cs ^= cs >> 17, cs ^= cs << 5;
            cl = float(int32_t(cs)) * (1.0f / 2147483648.0f);
        }
        click_last_ = cl, click_seed_ = cs;
    } else {
        enaga_clear(body, n);
    }
    // DOSE BRUIT on a drum with no noise of its own: a breath (softened, about 5 kHz) under the body's level.
    if (grit_ > 0.0f && amp_ + res_level_[0] > 1e-4f) {
        enaga_clear(src, n);
        enaga_noise_add(&seed_, src, n, 0.3f * grit_ * (amp_ + res_level_[0]));
        enaga_one_pole p = {grit_lp_};
        easydaw_one_pole(src, uint32_t(n), &p.y, 0.48f);
        grit_lp_ = p.y;
        enaga_add(body, src, n);
    }

    // The source: noise or metal into src, its filters (Enaga's block functions), its envelope.
    float noise_amp = noise_amp_, tail_amp = tail_amp_;
    const bool sounding = r.source > 0 && (noise_amp > 1e-5f || tail_amp > 1e-5f);
    if (sounding) {
        // CHUTE HAUTEUR on the source (see trigger): up to two octaves off at the hit, back in about 40 ms.
        float fall = 1.0f;
        if (src_drop_ != 0.0f) {
            fall = exp2(2.0f * src_drop_);
            src_drop_ *= exp(-float(n) / (0.04f * kRate));
            if (src_drop_ < 0.004f && src_drop_ > -0.004f) src_drop_ = 0.0f, fall = 1.0f;
            if (r.f_hz > 0.0f) src_c_ = SvfCoefficients::from_q(clamp(r.f_hz * ratio_ * exp2(timbre_) * fall, 20.0f, kTopHz), r.q, kRate);
        }
        enaga_clear(src, n);
        if (r.source == 1) {
            enaga_noise_add(&seed_, src, n, 1.0f);
        } else if (r.source == 2) {                    // six squares, a little each, and maybe some noise over them
            for (int k = 0; k < 6; k++) {
                const float dt = clamp(r.src_hz * kMetal[k] * ratio_ * fall * inv_rate, 0.0f, 0.45f);
                enaga_oscillator_add(&metal_[k], src, n, ENAGA_WAVE_SQUARE, dt, dt > 0.0f ? 1.0f / dt : 0.0f, 0.3f, 0.5f);
            }
            if (r.wash > 0.0f) enaga_noise_add(&seed_, src, n, r.wash);
        } else {                                       // two squares (band-limited)
            for (int k = 0; k < 2; k++) {
                const float dt = clamp(r.src_hz * (k ? r.src_ratio : 1.0f) * ratio_ * fall * inv_rate, 0.0f, 0.45f);
                enaga_oscillator_add(&metal_[k], src, n, ENAGA_WAVE_PULSE, dt, dt > 0.0f ? 1.0f / dt : 0.0f, 0.5f, 0.5f);
            }
        }
        if (r.f_hz > 0.0f) enaga_svf_process(&svf_, &src_c_, r.mode, src, src, n);
        if (r.hp_hz > 0.0f) enaga_svf_process(&svf_hp_, &hp_c_, ENAGA_SVF_HIGH, src, src, n);
        // The envelope: a straight attack (a shaker swung), a decay, the clap's bursts and then its tail. In runs,
        // each a plain loop: up to where the attack starts or ends, or the next burst of hands.
        const float level = r.noise * noise_gain_ * velocity_;
        // TENUE holds the tone; the noise only where it is the sound itself (a hat, a clap): a snare's wires held were a
        // burst of hiss over the skin (simon, 23 Dec: "j'ai que du bruit").
        const bool hiss = held && r.noise > 2.0f * (r.body + r.res);
        const float keep = r.claps > 1 && claps_left_ > 0 ? keeps_.hands : hiss ? 1.0f : keeps_.noise;
        const float tail_keep = hiss ? 1.0f : keeps_.tail;
        const uint32_t attack = r.attack_s > 0.0f ? uint32_t(r.attack_s * kRate * shorter) + 1 : 0;
        const uint32_t clap_gap = r.claps > 1 ? uint32_t(r.clap_gap_s * kRate * shorter) + 1 : 0;
        const float per_attack = attack ? 1.0f / float(attack) : 0.0f;
        uint32_t age = age_;
        const uint32_t from = attack_from_;
        for (uint32_t i = 0; i < uint32_t(n);) {
            uint32_t run = uint32_t(n) - i;
            const bool rising = age - from < attack;
            if (rising && attack - (age - from) < run) run = attack - (age - from);
            if (!rising && attack && from > age && from - age < run) run = from - age;
            const bool hands = clap_gap && claps_left_ > 0;
            if (hands && clap_gap - age % clap_gap < run) run = clap_gap - age % clap_gap;
            float *const x = src + i;
            if (rising) {
                float st[2] = {float(age - from), tail_amp};
                easydaw_attack(x, run, st, level, per_attack, tail_keep);   // (loops.ti.c)
                tail_amp = st[1];
                noise_amp = level;
            } else {
                float st[2] = {noise_amp, tail_amp};
                easydaw_decay2(x, run, st, keep, tail_keep);
                noise_amp = st[0], tail_amp = st[1];
            }
            i += run, age += run;
            if (hands && age % clap_gap == 0) {        // the next burst of hands
                noise_amp = level;
                if (--claps_left_ == 0) tail_amp = r.tail * noise_gain_ * velocity_;
            }
        }
        enaga_add(body, src, n);
    } else {
        noise_amp = 0.0f, tail_amp = 0.0f;
    }
    noise_amp_ = noise_amp, tail_amp_ = tail_amp;

    // The resonator: each mode still heard, y(n+1) = a y(n) - b y(n-1).
    // All three in one loop (each waits only on its own last value, so the processor works on them at once); one
    // no longer heard rings at 0.
    static_assert(kModes == 3, "the loop below has three");
    if (res_level_[0] >= 1e-4f || res_level_[1] >= 1e-4f || res_level_[2] >= 1e-4f) {
        float ra[kModes], rb[kModes], y1[kModes], y2[kModes];
        bool on[kModes];
        for (int k = 0; k < kModes; k++) {
            on[k] = res_level_[k] >= 1e-4f;
            if (on[k] && !held) res_level_[k] *= n == int(kBlock) ? res_block_[k] : exp(float(n) * res_ln_[k]);
            ra[k] = on[k] ? res_a_[k] : 0.0f, rb[k] = on[k] ? res_b_[k] : 0.0f;
            y1[k] = on[k] ? res_y1_[k] : 0.0f, y2[k] = on[k] ? res_y2_[k] : 0.0f;
        }
        easydaw_modes3(body, uint32_t(n), ra, rb, y1, y2);   // (loops.ti.c)
        for (int k = 0; k < kModes; k++)
            if (on[k]) res_y1_[k] = y1[k], res_y2_[k] = y2[k];
    }

    // The pulse of a croak (per frame: it's quick).
    if (r.am_depth > 0.0f) {
        const float inc = r.am_hz * shorter * inv_rate, depth = r.am_depth;
        am_ = easydaw_croak(body, uint32_t(n), am_, inc, depth);   // (loops.ti.c)
    }

    // The whole hit again: the next tweet, chirp, shake.
    if (r.bursts > 1) {
        const uint32_t gap = uint32_t(r.gap_s * kRate * shorter) + 1;
        const uint32_t next = (age_ / gap + 1) * gap;
        if (next < age_ + frames && next < gap * uint32_t(r.bursts)) {
            amp_ = r.body * velocity_;
            pitch_ = r.bend * ratio_ * drop_gain_;
            if (r.attack_s > 0.0f) attack_from_ = next, noise_amp_ = 2e-4f;
            else noise_amp_ = r.noise * noise_gain_ * velocity_;
        } else {
            amp_ = amp;
        }
    } else {
        amp_ = amp;
    }
    click_ = click;
    age_ += frames;

    if (lift_ != 1.0f) ramp_lift(body, frames);
    if (form_ > 0.0f && !waved(r) && n > 0) {
        const auto higher = [](float a, float b) { return a > b ? a : b; };
        square_off(body, frames, 0.6f * higher(higher(amp_, noise_amp_), higher(tail_amp_, res_level_[0])));
    }
    // Driven (TECHNO), DISTO (never louder), the low-pass (FILTRE, ENVELOPPE).
    if (playing_kit_ == 1) { enaga_soft_clip_buffer(body, n, 1.7f); enaga_scale(body, n, 0.8f); }
    if (drive_ > 0.0f && n > 0) overdrive(body, uint32_t(n));
    if (lp_g_ > 0.0f) {
        enaga_one_pole p1 = {lp1_}, p2 = {lp2_};
        easydaw_one_pole(body, uint32_t(n), &p1.y, lp_g_);
        easydaw_one_pole(body, uint32_t(n), &p2.y, lp_g_);
        lp1_ = p1.y, lp2_ = p2.y;
    }
    const float trim = kTrim[playing_kit_][playing_sound_];
    if (trim != 1.0f) enaga_scale(body, n, trim);
    enaga_add(out, body, n);
}

}  // namespace easydaw
