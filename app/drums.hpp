// The drum track's sounds, built as the analog drum machines of the 80s were: a BODY (a sine, or harder, whose pitch
// drops after the hit: the skin), a SOURCE of noise or metal (six squares) through a filter and its own envelope (the
// snare's wires, hats, cymbals, the clap's hands), a CLICK (the beater) and a RESONATOR (a bar's, a bell's modes). Each sound has one voice; hitting it
// again starts it over. Audio context only.
#pragma once

#include <cstdint>
#include "level.hpp"

#include <enaga/dsp.h>

namespace easydaw {

enum Sound : int {
    kKick,        // grosse caisse
    kSnare,       // caisse claire
    kClap,
    kHatClosed,
    kHatOpen,
    kTomLow,
    kTomHigh,
    kRim,         // rimshot
    kSoundCount
};

constexpr int kDrumKits = 7;

// A drum, as an analog machine's circuits: times are seconds to fall to 1/e, levels about 0-1.
struct DrumRecipe {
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

    constexpr DrumRecipe partial(float r, float l) const { DrumRecipe x = *this; x.ratio2 = r; x.level2 = l; return x; }
    constexpr DrumRecipe shape(int w) const { DrumRecipe x = *this; x.wave = w; return x; }
    constexpr DrumRecipe knock(float c) const { DrumRecipe x = *this; x.click = c; return x; }
    constexpr DrumRecipe trill(float hz_, float d) const { DrumRecipe x = *this; x.lfo_hz = hz_; x.lfo_depth = d; return x; }
    constexpr DrumRecipe pulse(float hz_, float d) const { DrumRecipe x = *this; x.am_hz = hz_; x.am_depth = d; return x; }
    constexpr DrumRecipe noise_(float s, float l) const { DrumRecipe x = *this; x.source = 1; x.noise_s = s; x.noise = l; return x; }
    constexpr DrumRecipe metal(float hz_, float w, float s, float l) const {
        DrumRecipe x = *this; x.source = 2; x.src_hz = hz_; x.wash = w; x.noise_s = s; x.noise = l; return x;
    }
    constexpr DrumRecipe squares(float hz_, float r, float s, float l) const {
        DrumRecipe x = *this; x.source = 3; x.src_hz = hz_; x.src_ratio = r; x.noise_s = s; x.noise = l; return x;
    }
    constexpr DrumRecipe filter(int m, float hz_, float q_ = 0.7f) const { DrumRecipe x = *this; x.mode = m; x.f_hz = hz_; x.q = q_; return x; }
    constexpr DrumRecipe high(float hz_) const { DrumRecipe x = *this; x.hp_hz = hz_; return x; }
    constexpr DrumRecipe swell(float s) const { DrumRecipe x = *this; x.attack_s = s; return x; }
    constexpr DrumRecipe clap(int n, float gap, float tail_s_, float tail_) const {
        DrumRecipe x = *this; x.claps = n; x.clap_gap_s = gap; x.tail_s = tail_s_; x.tail = tail_; return x;
    }
    constexpr DrumRecipe ring(float tail_s_, float tail_) const { DrumRecipe x = *this; x.tail_s = tail_s_; x.tail = tail_; return x; }
    constexpr DrumRecipe again(int n, float gap) const { DrumRecipe x = *this; x.bursts = n; x.gap_s = gap; return x; }
    constexpr DrumRecipe modes(float hz_, float r2, float r3, float s, float l) const {
        DrumRecipe x = *this; x.res_hz = hz_; x.res_r2 = r2; x.res_r3 = r3; x.res_s = s; x.res = l; return x;
    }
};

// TENUE on a recorded sound: the stretch that can go round without being heard doing so, looked for once, when the sound
// changes (main context). period 0: a hiss, any length does; to 0: too short to hold.
struct HoldLoop {
    uint32_t from = 0, to = 0, period = 0;
    float fall = 0.0f;                     // how fast the sound dies there: the log of its level a frame (below 0)
};
HoldLoop hold_place(const float *frames, uint32_t count, void (*rest)() = nullptr);   // (rest: now and then, it takes some ms)

// One drum voice. trigger() starts it, render_add() adds it to a mono buffer.
class DrumVoice {
public:
    void set_sound(Sound sound) { sound_ = sound; }
    // Where it keeps the end of a sound that a new hit or a cut stops: kCut floats, its own, given once. Apart from the
    // voice, which every block reads: 16 of them side by side with it cost a point of load in the cache.
    static constexpr int kCut = 128;       // (5 ms at 24 kHz)
    void set_room(float *room) { cut_ = room; }
    // The kit its synthesized sound comes from (0 BATTERIE, 1 TECHNO, 2 BIP, 3 ANALOG, 4 PERCUS, 5 NATURE, 6 ACOUSTIC; kDrumKits of them).
    void set_kit(int kit) { kit_ = kit >= 0 && kit < kDrumKits ? kit : 0; }
    // A recorded sound to play instead of the synthesized one, while *length is above 0 (the main context sets it
    // to 0 before changing the frames, and back after).
    bool plays_sample() const { return playing_sample_; }
    void set_sample(const float *frames, const volatile uint32_t *length) { sample_ = frames; sample_length_ = length; }
    void set_hold(const HoldLoop *loop) { hold_loop_ = loop; }
    // ratio: the pitch (HAUTEUR), 1 as made; 2 an octave up (and twice as short), 0.5 an octave down.
    // length: DUREE, how long it rings, 1 as made. filter: a low-pass, 1 open to 0 (dull, muffled).
    // envelope: ENVELOPPE, 0 none to 1: the low-pass closes as the hit dies (up to 6 octaves down).
    // timbre: TIMBRE SON, 0 as made to 1 brighter (a harder body, more click, the noise's filter higher);
    // noise: DOSE BRUIT, -1 (almost none) .. 0 (as made) .. 1 (three times): the snare's "snappy";
    // variation: 0 every hit alike, 1 each hit's pitch and start a little different; drive: 0 clean to 1 saturated
    // (never louder); click: ATTAQUE CLIC, -1 none .. 0 as made .. 1 three times (the beater); drop: TENSION (see set_tension),
    // -1 slack .. 0 as made .. 1 tight. form: FORME, 0 as made to 1 squared off, as loud (BIP's squares: rounded);
    // hold: TENUE, 0 as made to 1 half a second at its full level before it dies away.
    // from, to: DEBUT and FIN of a recorded sound, parts of it (0 to 1).
    void trigger(float velocity, float ratio = 1.0f, float length = 1.0f, float filter = 1.0f, float envelope = 0.0f,
                 float timbre = 0.0f, float noise = 0.0f, float variation = 0.0f, float drive = 0.0f, float click = 0.0f,
                 float drop = 0.0f, float form = 0.0f, float hold = 0.0f, float from = 0.0f, float to = 1.0f);
    // The same hit, firmer: a pad that touched lightly and then landed (its second press merged into the first).
    void lift(float k) {
        if (k <= 0.0f) return;
        lift_ /= k;                            // (from as loud as it was, firmer within ~3 ms: no click)
        velocity_ *= k, amp_ *= k, noise_amp_ *= k, tail_amp_ *= k, click_ *= k;
        for (int m = 0; m < kModes; m++) res_level_[m] *= k, res_y1_[m] *= k, res_y2_[m] *= k;
    }
    void choke() { let_go(); hush(); }         // the open hat, when the closed one plays
    void render_add(float *out, uint32_t frames);
    void silence() {                           // nothing left of it (Groove::rinse)
        playing_sample_ = false, cut_at_ = kCut;
        res_level_[0] = res_level_[1] = res_level_[2] = amp_ = noise_amp_ = tail_amp_ = click_ = 0.0f;
    }
    // Still heard (the pad's LED): louder than about -50 dB; active() keeps going down to -80 dB, for the sound.
    bool audible() const {
        const float e = 3e-3f;
        return playing_sample_ || res_level_[0] > e || res_level_[1] > e || res_level_[2] > e || amp_ > e || noise_amp_ > e || tail_amp_ > e;
    }
    bool active() const {
        return playing_sample_ || res_level_[0] > 1e-4f || res_level_[1] > 1e-4f || res_level_[2] > 1e-4f || amp_ > 1e-4f || noise_amp_ > 1e-4f || tail_amp_ > 1e-4f || click_ > 1e-4f || cut_at_ < kCut;
    }

private:
    Sound sound_ = kKick;
    int kit_ = 0, playing_kit_ = 0;       // the kit chosen; the one the sound playing comes from
    Sound playing_sound_ = kKick;         // (and which of its sounds: a pad's changed while it rings)
    float velocity_ = 1.0f, ratio_ = 1.0f, length_ = 1.0f;
    float lp_g_ = 0.0f;                    // the low-pass's coefficient; 0 when open
    float lp_hz_ = 0.0f, env_amount_ = 0.0f, env_ = 0.0f;   // ENVELOPPE: the low-pass's own, its amount, how far gone
    void sweep_filter(uint32_t frames);    // ENVELOPPE: the low-pass for this block
    float lp1_ = 0.0f, lp2_ = 0.0f;        // its state (two one-poles)
    SameLevel drive_same_;                             // DISTO SON: the drum's level kept
    float drive_back_ = 1.0f, drive_mem_[2] = {};
    float timbre_ = 0.0f, drive_ = 0.0f, noise_gain_ = 1.0f, click_gain_ = 1.0f;   // the hit's own settings
    // The body.
    float phase_ = 0.0f, phase2_ = 0.0f;   // its two partials, in turns
    float pitch_ = 0.0f;                   // the pitch drop above the base frequency, in Hz
    float amp_ = 0.0f, click_ = 0.0f;      // its envelope; the click's
    float lfo_ = 0.0f, am_ = 0.0f;         // the pitch's wobble (a bird's trill) and the croak's pulse, in turns
    // The source: noise or metal, its two filters, its envelope (with an attack: a shaker's swing).
    enaga_oscillator metal_[6] = {};       // the metal's squares
    enaga_svf svf_ = {}, svf_hp_ = {};
    enaga_svf_coefficients src_c_ = {}, hp_c_ = {};
    float noise_amp_ = 0.0f, tail_amp_ = 0.0f;   // its envelope; its tail's (the clap's room, the cowbell's ring)
    // TENSION (simon, 25 Dec): the skin, slack to tight, the attack kept. On a kick, a tom, a sound that is a note: the body's
    // note alone, two octaves each way, joined to the attack in 45 ms, quick at first; the rest of the sound stays on it. On the
    // others (a snare, hats, cymbals, hands) no pitch moves while they sound: tight, drier, choked towards a rim shot, or higher
    // and shorter; slack, longer, lower. A recorded sound: one or the other, by what it is made of.
    float slide_to_ = 0.0f, slide_ = 0.0f, slide_now_ = 1.0f;   // the note: where it goes and where it is, in octaves; the same as a ratio
    float slide_left_ = 0.0f, slide_by_ = 0.0f;   // the join: what is left of it (1 to 0), how much a frame takes
    int32_t slide_wait_ = 0;               // the attack: frames before it moves
    void set_slide(float tension);
    float slid(uint32_t n);                // the pitch for the next n frames
    bool sliding() const { return slide_left_ > 0.0f; }
    void bend_modes(float by);             // the resonator's modes follow
    float tension_ = 0.0f;                 // the others': the sound made again so (tight_), from its attack's end for what dies away
    DrumRecipe tight_;
    float dark_ = 0.0f, dark_lp_ = 0.0f;   // (tight wires with no low-pass of their own: narrower)
    void set_tension(const DrumRecipe &made);
    bool low_sound(const float *x, uint32_t count) const;   // a recorded sound that is a note in the lows: a kick, a tom
    float choke_[4] = {};                  // a recorded sound's: its two splits, how loud the lows and the highs are now
    void choke_sample(float *x, uint32_t n);
    float grit_ = 0.0f, grit_lp_ = 0.0f;   // DOSE BRUIT on a drum with no noise of its own: some, under the body's level
    uint32_t attack_from_ = 0;             // where the source's attack starts (a shaker's second shake)
    int claps_left_ = 0;                   // the clap's bursts still to come
    uint32_t seed_ = 0x2545F491u, click_seed_ = 0x9E3779B9u;
    float click_last_ = 0.0f;
    // What a new hit or a cut leaves of the old sound: the sound itself, worked out a little further and faded (5 ms).
    // (Its last value alone, faded to 0, was a thump under 150 Hz: nothing on a kick, a click on a cymbal.)
    float *cut_ = nullptr;                 // (set_room's)
    int cut_at_ = kCut;                    // where it is played; kCut: nothing left
    float lift_ = 1.0f;                    // lift(): the level it comes from, of the new one
    float form_ = 0.0f, form_top_ = 0.0f;  // FORME; how high it cut, the block before
    SameLevel form_same_;
    float form_was_ = 1.0f, form_back_ = 1.0f;   // its gain, where it was and where it goes
    uint32_t hold_to_ = 0;                 // TENUE: until this age nothing dies away
    void square_off(float *x, uint32_t n, float top);
    void end_hold();
    void let_go();
    void add_cut(float *out, uint32_t frames);
    void ramp_lift(float *x, uint32_t frames);
    void hush();                           // all of it silent (but cut_)
    uint32_t age_ = 0;                     // frames since the hit
    // The resonator's modes (two-pole, as the piano's partials): coefficients, state, level now, its fall (log).
    static constexpr int kModes = 3;
    float res_a_[kModes] = {}, res_b_[kModes] = {}, res_y1_[kModes] = {}, res_y2_[kModes] = {};
    float res_level_[kModes] = {}, res_ln_[kModes] = {};
    float res_turns_[kModes] = {};                     // its pitch as struck, in turns a frame (bend_modes)
    float res_block_[kModes] = {};                     // a whole block's fade (worked out once a hit, not once a block)
    // The fades of a sample's time, kept while what they come from stays (an exp and a division each: five of
    // them a block and a drum otherwise).
    struct Keeps {
        const void *recipe = nullptr;
        float ratio = 0.0f, length = 0.0f, shorter = 1.0f;
        float bend = 0.0f, body = 0.0f, click = 0.0f, hands = 0.0f, noise = 0.0f, tail = 0.0f;
    } keeps_;
    void set_keeps(const DrumRecipe &r);
    float random();                        // -1..1
    const float *sample_ = nullptr;        // a recorded sound, when there is one
    const volatile uint32_t *sample_length_ = nullptr;
    bool playing_sample_ = false;
    float position_ = 0.0f, end_ = 0.0f;   // in the sample's frames
    void render_sample(float *out, uint32_t frames);
    // SYNTHESE on a recorded sound (simon, 25 Dec: every knob has its equivalent there, under the same name). Each at 0: the
    // sound bit for bit as recorded (render_sample's short way).
    bool shaped_ = false;                  // one of them is not at 0
    float noise_ = 0.0f, click_set_ = 0.0f;   // DOSE BRUIT, ATTAQUE CLIC
    float level_ = 0.0f;                   // the sound's own level (its peaks), as it goes
    float knock_ = 0.0f;                   // the attack: 1 at the hit, gone in some ms
    float split_[4] = {};                  // the low side of TIMBRE's, DOSE BRUIT's (two poles) and ATTAQUE CLIC's splits
    SameLevel bright_same_;
    float bright_back_ = 1.0f, bright_low_ = 0.0f, bright_top_ = 0.0f;
    const HoldLoop *hold_loop_ = nullptr;  // TENUE: where it can go round (hold_place), its main context's
    HoldLoop loop_;                        // (as it was at the hit)
    uint32_t round_ = 0;                   // the round under way, in the sound's frames
    bool holding_ = false;
    void read_held(float *x, uint32_t frames, float step, float end);
    void next_round();
    void shape_sample(float *x, uint32_t n);
    void overdrive(float *x, uint32_t n);
};

}  // namespace easydaw
