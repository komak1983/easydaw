#include "drums.hpp"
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
constexpr uint32_t kBlock = ENAGA_BLOCK_FRAMES / 2;     // a block's frames at that rate
constexpr float kOffsetKeep = 0.993f * 0.993f;          // (what was 0.993 a frame at 48 kHz)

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
        body(58, 95, 0.018f, 0.26f, 1.0f).partial(1.59f, 0.12f).knock(0.35f).noise_(0.006f, 0.25f).filter(L, 3000),      // BOUM
        body(185, 40, 0.012f, 0.075f, 0.55f).partial(1.6f, 0.3f).knock(0.2f)
            .noise_(0.11f, 0.6f).filter(B, 4200, 0.8f).high(900),                                                         // TCHAK: skin and wires together
        body(1700, 0, 0.01f, 0.012f, 0.3f).knock(0.4f).noise_(0.025f, 0.9f).filter(B, 2600, 2.5f).high(1200),            // DOIGTS: a finger snap
        none().noise_(0.026f, 0.9f).filter(H, 6000),                                                                      // TSS
        none().noise_(0.3f, 0.45f).filter(B, 8000, 0.6f).high(5000),                                                     // TCHHH
        body(98, 35, 0.03f, 0.24f, 0.85f).partial(1.59f, 0.2f).knock(0.15f).noise_(0.02f, 0.12f).filter(L, 2000)
            .modes(156, 1.35f, 1.67f, 0.12f, 0.22f),                                                                     // DOUM: the skin's modes
        body(165, 45, 0.03f, 0.18f, 0.8f).partial(1.59f, 0.2f).knock(0.15f).noise_(0.015f, 0.12f).filter(L, 3000)
            .modes(262, 1.35f, 1.67f, 0.1f, 0.2f),                                                                       // TOM: the skin's modes
        body(560, 140, 0.003f, 0.035f, 0.5f).partial(2.4f, 0.6f).noise_(0.01f, 0.35f).filter(B, 3000, 1.0f),            // TOC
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
        body(75, 60, 0.012f, 0.25f, 1.0f).partial(1.59f, 0.35f).noise_(0.015f, 0.35f).filter(L, 2500),                    // DJEMBE: low
        body(290, 90, 0.006f, 0.09f, 0.7f).partial(1.59f, 0.4f).knock(0.3f).noise_(0.03f, 0.5f).filter(B, 2500, 1.2f),  // DJEM MAIN: slapped by hand
        none().noise_(0.05f, 0.55f).filter(H, 6000).swell(0.025f).again(2, 0.11f),                                       // SHAKER: shaken, not hit
        body(2500, 300, 0.002f, 0.006f, 0.15f).knock(0.25f).modes(2500, 2.76f, 5.4f, 0.07f, 0.75f),                     // CLAVES: a wooden bar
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
};

// How much an envelope keeps each frame to fall to 1/e in `seconds`.
float decay(float seconds) { return seconds > 0.0f ? exp(-1.0f / (seconds * kRate)) : 0.0f; }

}  // namespace

float DrumVoice::random() {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return float(int32_t(seed_)) * (1.0f / 2147483648.0f);
}

EASYDAW_STEP_CODE void DrumVoice::trigger(float velocity, float ratio, float length, float filter, float envelope, float timbre, float noise,
                        float variation, float drive, float click, float drop) {
    offset_ += last_;                      // (what still rings is carried on, fading, so the wave never jumps)
    last_ = 0.0f;
    playing_kit_ = kit_;
    const Recipe &r = kRecipes[kit_][sound_];
    velocity_ = velocity;
    timbre_ = clamp(timbre, 0.0f, 1.0f);
    drive_ = clamp(drive, 0.0f, 1.0f);
    noise = clamp(noise, -1.0f, 1.0f);
    noise_gain_ = noise < 0.0f ? 1.0f + 0.9f * noise : 1.0f + 2.0f * noise;   // DOSE BRUIT: 0.1 .. 1 .. 3
    if (variation > 0.0f) ratio *= 1.0f + 0.06f * variation * random();   // each hit a little off: pitch (up to about a semitone)...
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
        amp_ = noise_amp_ = tail_amp_ = click_ = 0.0f;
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
    // The resonator's modes: each starts on its sine (no jump); TIMBRE brings the upper ones up.
    for (int k = 0; k < kModes; k++) {
        const float m = k == 0 ? 1.0f : k == 1 ? r.res_r2 : r.res_r3;
        const float turns = r.res_hz * m * ratio / kRate;
        const float time = r.res_s * length / (ratio * (1.0f + (1.6f - 1.5f * timbre_) * float(k)));   // TIMBRE: wood (upper modes damped) to metal (they ring)
        res_level_[k] = 0.0f, res_y1_[k] = res_y2_[k] = 0.0f;
        if (r.res <= 0.0f || m <= 0.0f || turns >= 0.45f || time <= 0.0f) continue;
        const float rr = decay(time), level = r.res * velocity * (k == 0 ? 1.0f : (0.45f + 0.55f * timbre_) / float(k));
        res_a_[k] = 2.0f * rr * sin_turns(turns + 0.25f);
        res_b_[k] = rr * rr;
        res_y1_[k] = level * sin_turns(turns);
        res_level_[k] = level;
        res_ln_[k] = -1.0f / (time * kRate);
        res_block_[k] = exp(float(kBlock) * res_ln_[k]);
    }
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
    for (uint32_t i = 0; i < frames; i++) {
        if (position_ >= end) { playing_sample_ = false; return; }
        const uint32_t at = uint32_t(position_);
        const float t = position_ - float(at);
        float s = sample_[at] + (sample_[at + 1] - sample_[at]) * t;
        if (end - position_ < fade) s *= (end - position_) / fade;
        position_ += step;
        s *= velocity_;
        if (lp_g_ > 0.0f) {
            lp1_ += lp_g_ * (s - lp1_);
            lp2_ += lp_g_ * (lp1_ - lp2_);
            s = lp2_;
        }
        last_ = s;
        s += offset_;
        offset_ *= kOffsetKeep;
        out[i] += s;
    }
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
    float turn[ENAGA_BLOCK_FRAMES], turn2[ENAGA_BLOCK_FRAMES], level[ENAGA_BLOCK_FRAMES];
    float pitch = s.pitch, phase = s.phase, phase2 = s.phase2, amp = s.amp;
    const float base = s.base, bend = s.bend, ratio2 = s.ratio2, level2 = s.level2;
    const float bend_keep = s.bend_keep, body_keep = s.body_keep;
    for (int i = 0; i < n; i++) {
        const float hz = base + pitch * bend, inc = hz < 0.0f ? -hz : hz;
        turn[i] = phase;
        level[i] = amp;
        if (kSecond) {
            turn2[i] = phase2;
            phase2 += inc * ratio2;
            phase2 = phase2 >= 1.0f ? phase2 - 1.0f : phase2;
        }
        phase += inc;
        phase = phase >= 1.0f ? phase - 1.0f : phase;
        pitch *= bend_keep;
        amp *= body_keep;
    }
    s.pitch = pitch, s.phase = phase, s.phase2 = phase2, s.amp = amp;
    int i = 0;
    for (; i + 3 < n; i += 4) {
        float a = sin01_flat(turn[i]), b = sin01_flat(turn[i + 1]), c = sin01_flat(turn[i + 2]), d = sin01_flat(turn[i + 3]);
        if (kSecond) {
            a += level2 * sin01_flat(turn2[i]), b += level2 * sin01_flat(turn2[i + 1]);
            c += level2 * sin01_flat(turn2[i + 2]), d += level2 * sin01_flat(turn2[i + 3]);
        }
        out[i] = a * level[i], out[i + 1] = b * level[i + 1], out[i + 2] = c * level[i + 2], out[i + 3] = d * level[i + 3];
    }
    for (; i < n; i++) out[i] = (sin01_flat(turn[i]) + (kSecond ? level2 * sin01_flat(turn2[i]) : 0.0f)) * level[i];
}

// The fades of the drum as it plays now (see keeps_): out of line, run once a hit at most.
EASYDAW_STEP_CODE __attribute__((noinline)) void DrumVoice::set_keeps() {
    const Recipe &r = kRecipes[playing_kit_][sound_];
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
    if (playing_sample_) { render_sample(out, frames); return; }
    if (!active()) return;
    sweep_filter(frames);
    const Recipe &r = kRecipes[playing_kit_][sound_];
    const int n = int(frames);
    // A higher pitch plays faster, as a sample would: frequencies up, times shorter. DUREE: longer.
    if (keeps_.recipe != &r || keeps_.ratio != ratio_ || keeps_.length != length_) set_keeps();
    const float shorter = keeps_.shorter;
    const float inv_rate = 1.0f / kRate;
    float body[ENAGA_BLOCK_FRAMES], src[ENAGA_BLOCK_FRAMES];

    // The body: a loop for each kind of wave, with no branch inside and members in locals (see CLAUDE.md), then
    // the click's own (short: it is gone after a few ms; its noise runs on, so each hit's stays what it was).
    float amp = amp_, click = click_;
    if (amp > 1e-5f || click > 1e-5f) {
        const float bend_keep = keeps_.bend, body_keep = keeps_.body, click_keep = keeps_.click;
        const float wobble = r.lfo_depth > 0.0f ? 1.0f + r.lfo_depth * sin_turns(lfo_) : 1.0f;   // (a block at a time)
        lfo_ = wrap(lfo_ + r.lfo_hz * float(n) * inv_rate);
        const float hard = r.wave == 2 ? 1.0f : timbre_ * 0.7f;   // TIMBRE: towards square
        BodyState b = {pitch_, phase_, phase2_, amp, r.hz * ratio_ * wobble * inv_rate, wobble * inv_rate, hard,
                       r.ratio2, r.level2, bend_keep, body_keep, r.wave == 1, 0.5f - 0.4f * timbre_};
        const bool second = r.level2 > 0.0f;
        const float bent = (pitch_ < 0.0f ? -pitch_ : pitch_) * b.bend, top = b.base + bent;   // the fastest it turns, a frame
        if (hard == 0.0f && r.wave != 1 && r.wave != 2 && b.base > 1e-6f && bent < 0.001f * b.base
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
        else if (r.wave == 1) second ? body_loop<kBodyTriangle, true>(body, n, b) : body_loop<kBodyTriangle, false>(body, n, b);
        else if (hard == 0.0f) second ? body_sines<true>(body, n, b) : body_sines<false>(body, n, b);
        else if (hard == 1.0f) second ? body_loop<kBodySquare, true>(body, n, b) : body_loop<kBodySquare, false>(body, n, b);
        else second ? body_loop<kBodyHard, true>(body, n, b) : body_loop<kBodyHard, false>(body, n, b);
        pitch_ = b.pitch, phase_ = b.phase, phase2_ = b.phase2, amp = b.amp;
        float cl = click_last_;
        uint32_t cs = click_seed_;
        if (click > 1e-7f) {
            for (int i = 0; i < n; i++) {
                cs ^= cs << 13, cs ^= cs >> 17, cs ^= cs << 5;
                const float white = float(int32_t(cs)) * (1.0f / 2147483648.0f);
                body[i] += (white - cl) * click;       // differentiated noise, bright and short
                cl = white;
                click *= click_keep;
            }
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
        enaga_one_pole_process(&p, 0.48f, src, src, n);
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
        const float keep = r.claps > 1 && claps_left_ > 0 ? keeps_.hands : keeps_.noise;
        const float tail_keep = keeps_.tail;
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
                float at = float(age - from);
                for (uint32_t j = 0; j < run; j++) {
                    x[j] *= level * at * per_attack + tail_amp;
                    at += 1.0f;
                    tail_amp *= tail_keep;
                }
                noise_amp = level;
            } else {
                for (uint32_t j = 0; j < run; j++) {
                    x[j] *= noise_amp + tail_amp;
                    noise_amp *= keep;
                    tail_amp *= tail_keep;
                }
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
            if (on[k]) res_level_[k] *= n == int(kBlock) ? res_block_[k] : exp(float(n) * res_ln_[k]);
            ra[k] = on[k] ? res_a_[k] : 0.0f, rb[k] = on[k] ? res_b_[k] : 0.0f;
            y1[k] = on[k] ? res_y1_[k] : 0.0f, y2[k] = on[k] ? res_y2_[k] : 0.0f;
        }
        float p1 = y1[0], p2 = y2[0], q1 = y1[1], q2 = y2[1], s1 = y1[2], s2 = y2[2];
        const float pa = ra[0], pb = rb[0], qa = ra[1], qb = rb[1], sa = ra[2], sb = rb[2];
        for (int i = 0; i < n; i++) {
            const float y = pa * p1 - pb * p2, z = qa * q1 - qb * q2, w = sa * s1 - sb * s2;
            p2 = p1, p1 = y, q2 = q1, q1 = z, s2 = s1, s1 = w;
            body[i] += (y + z) + w;
        }
        y1[0] = p1, y2[0] = p2, y1[1] = q1, y2[1] = q2, y1[2] = s1, y2[2] = s2;
        for (int k = 0; k < kModes; k++)
            if (on[k]) res_y1_[k] = y1[k], res_y2_[k] = y2[k];
    }

    // The pulse of a croak (per frame: it's quick).
    if (r.am_depth > 0.0f) {
        const float inc = r.am_hz * shorter * inv_rate, depth = r.am_depth;
        float am = am_;
        for (int i = 0; i < n; i++) {
            body[i] *= 1.0f - depth * (0.5f + 0.5f * sin01(am));
            am += inc;
            am = am >= 1.0f ? am - 1.0f : am;
        }
        am_ = am;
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

    // Driven (TECHNO), DISTO (never louder), the low-pass (FILTRE, ENVELOPPE), and the fade of what was cut.
    if (playing_kit_ == 1) { enaga_soft_clip_buffer(body, n, 1.7f); enaga_scale(body, n, 0.8f); }
    if (drive_ > 0.0f) { enaga_soft_clip_buffer(body, n, 1.0f + 4.0f * drive_); enaga_scale(body, n, 1.0f / (1.0f + 1.5f * drive_)); }
    if (lp_g_ > 0.0f) {
        enaga_one_pole p1 = {lp1_}, p2 = {lp2_};
        enaga_one_pole_process(&p1, lp_g_, body, body, n);
        enaga_one_pole_process(&p2, lp_g_, body, body, n);
        lp1_ = p1.y, lp2_ = p2.y;
    }
    float offset = offset_;
    if (offset == 0.0f) {
        enaga_add(out, body, n);
    } else {
        for (int i = 0; i < n; i++) {
            out[i] += body[i] + offset;
            offset *= kOffsetKeep;
        }
    }
    last_ = body[n - 1];
    offset_ = offset < 1e-5f && offset > -1e-5f ? 0.0f : offset;
}

}  // namespace easydaw
