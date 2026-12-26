// The global effects on the whole mix (F7, EFFETS): FILTRE (a DJ filter: low-pass one way, high-pass the other),
// TRITURE (bits of the song again, backwards, slowed). Audio context.
#pragma once

#include <cstdint>
#include <enaga/abi.h>

#include <enaga/dsp/dynamics.hpp>
#include <enaga/dsp/effects.hpp>

#include "block.hpp"

namespace easydaw {

// Enaga's tape for less (LOFI, DUB): in_r null: one side. The outputs apart from the inputs, the tape's delay longer than n.
void play_tape(enaga_tape &t, const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t n);

class MasterFx {
public:
    // filter -64 (dark) to 64 (thin), 0 off.
    void process(float *left, float *right, uint32_t frames, float filter);

private:
    // FILTRE: a state-variable filter per side
    float ic1_[2] = {}, ic2_[2] = {};
    float a_[3] = {-1.0f, 0.0f, 0.0f}, lp_ = 1.0f, filter_ = 0.0f;   // (filter_: FILTRE gliding to the knob)      // FILTRE's coefficients and mix as the last block ended (-1: none), glided across the next
};

// TRITURE: a grinder in time (simon: something strong and creative): bits of the song caught and played again, backwards or
// slowed, on its sixteenths. amount 0 off, to 127 in the song's place, to -127 added to it: small details, its highs alone, in the
// song's gaps (simon). beat, beat_step: the song's place at the block's start and a frame's worth;
// ring: 2 * kRing values. Audio context.
class Grinder {
public:
    static constexpr uint32_t kRing = 65536;             // (2^n: 1.4 s, both sides)
    void process(float *left, float *right, uint32_t frames, int amount, float beat, float beat_step, int16_t *ring);

private:
    enum { kAgain, kBack, kSlow, kHalf };
    void choose(int step, float c, float sixteenth);
    uint32_t at_ = 0, filled_ = 0, seed_ = 20251u, from_ = 0;
    int last_ = -1, way_ = 1;                            // the sixteenth last seen
    bool added_ = false;                                 // (this event: added, not in the song's place)
    float len_ = 0.0f, total_ = 0.0f, io_[6] = {}, wet_ = 0.0f;   // the bit's length, the event's (0: none)
    float loud_ = 1.0f, room_ = 0.0f, edge_ = 0.0f, usual_ = 0.0f;   // added: how loud, the room the song leaves it, its attacks now and as usual
};

// PEIGNE: a comb filter, the mix fed back through a delay as long as one wave of the song's NOTE (from the
// octave below middle C, an octave down to an octave up: NOTE PEIGNE): it rings in the song's key, metallic, like a tuned string over everything. amount 0 off to
// 127 (more feedback, more of it). Audio context.
class Comb {
public:
    void process(float *left, float *right, uint32_t frames, int amount, float hz);

private:
    static constexpr int kLine = 1024;                   // (2^n: wraps with a mask; 47 Hz at the longest)
    float line_[2][kLine] = {};
    int at_ = 0;
    float wet_ = 0.0f;                                   // glides to the knob (no click)
    float period_ = 0.0f;                                // the NOTE's wave length (another: crossfaded)
    float bass_ = 0.0f, low_dry_[2][2] = {}, low_wet_[2][2] = {}, high_[2] = {};   // the lows (under ~350 Hz) always the mix's own (simon)
};

// The mastering (F7, EFFETS, the 4 below): GRAVE and AIGU (shelves, -12 to 12 dB), COMPRESSEUR (0 off to 32: the
// loud parts brought down to the soft ones, then all louder) and LIMITEUR (0 to 32: up to 12 dB pushed into the
// limiter after, so louder still, never clipping). Audio context.
// The song's colours, before the mastering (each 0: off, nothing done): VOYELLE (two resonant band-passes at a
// vowel's formants, A E I O U as it turns), RADIO (the mix through a small speaker), VINYLE (a quiet hiss and
// crackles), ROBOT (a ring modulator, 30 to 600 Hz). None makes the mix louder.
class Color {
public:
    void process(float *left, float *right, uint32_t frames, int vowel, int radio, int vinyl, int ring, int ring_tone = 0);

private:
    float f1_[2][2] = {}, f2_[2][2] = {};               // VOYELLE: each side's two filters (low, band)
    float rlow_[2] = {}, rhigh_[2] = {};                 // RADIO
    float vowel_mix_ = 0.0f, g1_ = 0.0f, g2_ = 0.0f, radio_ = 0.0f, vinyl_ = 0.0f;   // (the amounts the last block ended on: glided across the next)
    float vlow_[2] = {};                                 // VINYLE: the noise made warm
    uint32_t seed_ = 12345u;
    float crackle_ = 0.0f;
    float re_ = 1.0f, im_ = 0.0f;                        // ROBOT's oscillator
};

class Mastering {
public:
    void process(float *left, float *right, uint32_t frames, int low, int high, int comp, int limit);

private:
    float low_[2] = {}, high_[2] = {};                  // the shelves' one-pole filters
    float gl_ = 0.0f, gh_ = 0.0f, drive_ = 1.0f, back_ = 1.0f, makeup_ = 1.0f;   // (GRAVE, AIGU, the tube drive: as the last block ended, glided across the next)
    enaga::dsp::Compressor comp_;                       // COMPRESSEUR: Enaga's (cl6x), set block by block
    float comp_now_ = 0.0f;                             // the amount it is set to now, gliding to the knob (no step in the gain)
    float cut_[2] = {};                                 // the low cut's lows, taken away
    static constexpr float kCutG = 0.0078f;             // one pole at about 60 Hz (48 kHz)
    float sat_in_ = 0.0f, sat_out_ = 0.0f, sat_gain_ = -1.0f;   // SATURATION: the levels in and out, its gain back (-1: off)
    void sat_before(const float *left, const float *right, float *lows, uint32_t m);
    float sat_set_[6] = {}, sat_state_[2][2] = {};      // (its curve as the last block ended; the lows' and the highs' one-poles, a side)
    float limit_now_ = 0.0f;                            // SATURATION gliding to the knob (an automation's step clicked)
    float sat_old_[2][kRenderFrames] = {};              // (sat_before's: read only while the knob moves, off the stack the other effects reuse)
};

// The song's DELAI (the sends' echo): a ping-pong that starts in the middle and widens at each repeat, a little
// left, a little right, further each time (simon: not always left first, the mix kept balanced). Audio context, but
// for init().
class WideEcho {
public:
    static constexpr float kLasts = 0.81f;             // what a repeat keeps, of what lasts longest: the sides (0.45 x 1.8), not the middle
    bool init();
    bool ready() const { return mid_ && side_; }
    void rinse();                                      // what it holds, gone (Groove::rinse)
    void release() { delete[] mid_, delete[] side_, mid_ = side_ = nullptr; }   // (the export's own: bounce.hpp)
    void set(float seconds) { want_ = seconds * (0.5f * float(ENAGA_SAMPLE_RATE)); }
    // Adds the echoes of in to out (other buffers; frames even, up to a block). At 24 kHz (as HalfReverb: half the
    // work, and nothing a darkening echo misses).
    void process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames);

private:
    static constexpr uint32_t kLine = 65536;            // (2.73 s at 24 kHz, a half note at 60: 2^n, wraps with a mask)
    float *mid_ = nullptr, *side_ = nullptr;
    uint32_t at_ = 0;
    float now_ = -1.0f, want_ = 12000.0f, st_[2] = {}, was_l_ = 0.0f, was_r_ = 0.0f;
};

// The master's input: a steep safety low cut (24 dB an octave, 20 Hz: the basses' subs kept), always there (simon: no parametric EQ on the
// master; this only keeps the deepest rumble from swelling the mix). Two Butterworth halves, Enaga's cascade.
class SafetyCut {
public:
    void process(float *left, float *right, uint32_t frames);

private:
    enaga_biquad_coefficients c1_ = {}, c2_ = {};
    enaga_biquad l1_ = {}, l2_ = {}, r1_ = {}, r2_ = {};
    bool set_ = false;
};

// The very end of the mix: a peak limiter, so that nothing clips (many tracks, the effects all the way up).
class Limiter {
public:
    void process(float *left, float *right, uint32_t frames);
    static constexpr float kCeiling = 0.89f;            // about -1 dB
    // It looks 1.3 ms ahead: the sound comes out that late, so the gain has come down smoothly before a loud note
    // arrives (an instant drop clicked on hard hits).
    static constexpr uint32_t kLook = 64;
    uint32_t overs() const { return overs_; }       // blocks that would have clipped (VALUE's red flash)
    // The loudest left and right since the last look (the menus' vu-meter), measured while watched.
    void take_peaks(float *l, float *r) { *l = peak_l_, *r = peak_r_; peak_l_ = 0.0f; peak_r_ = 0.0f; }
    void watch(bool on) { watch_ = on; }

private:
    volatile float peak_l_ = 0.0f, peak_r_ = 0.0f;
    volatile bool watch_ = false;
    static constexpr float kRelease = 1.0f / 12000.0f, kAttack = 1.0f / 16.0f;
    float gain_ = 1.0f, hold_ = 0.0f;
    volatile uint32_t overs_ = 0;
    uint32_t hold_left_ = 0, at_ = 0;
    float delay_l_[kLook] = {}, delay_r_[kLook] = {};
};

// FLOU, a voice track's blur: its sound smeared by long all-passes into a dark, washing tail, as through frosted
// glass. Mono, at 24 kHz (the voices' rate), right after the voice: the track's effects then shape the cloud too
// (simon: FLOU is part of the voice, not a send). Audio context, but for init().
class Blur {
public:
    bool init();                 // its memory, from the heap: from the app's init()
    void rinse();                // what it holds, gone (Groove::rinse)
    // Adds the blur of in to out (at most a block at 24 kHz).
    void process(const float *in, float *out, uint32_t frames) { process(side_, in, out, frames); }

private:
    static constexpr int kStages = 4;
    struct Side {
        float *line[kStages] = {};
        uint32_t size[kStages] = {}, at[kStages] = {};
        float *tail = nullptr;
        uint32_t tail_size = 0, tail_at = 0;
        float low = 0.0f, drift = 0.0f;
    };
    Side side_;
    void process(Side &s, const float *in, float *out, uint32_t frames);
};

// A reverb at half the rate (24 kHz): Enaga's, fed every other sample's pair averaged, its output drawn back up
// between its samples. Half the work and half the memory going round (the cache: on a step it was the reverbs' lines
// that had to come back, docs/DEVELOPERS.md), and above 12 kHz nothing a reverb tail misses (its damping is lower).
class HalfReverb {
public:
    void init() { reverb_.init(0.5f * float(ENAGA_SAMPLE_RATE)); }
    void set(float decay_s, float damping) { reverb_.set(decay_s, damping); }
    // Adds wet x the reverb of in_l + in_r to out_l, out_r (frames even, up to a block).
    void process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames, float wet);

private:
    enaga::dsp::Reverb reverb_;
    float was_l_ = 0.0f, was_r_ = 0.0f;
};

// DUB (simon: one knob, played like an instrument): the knob is the repeat's time, 0 off, then free from a
// 32nd to a half (127) and on to a bar (159; simon, 26 Dec), the beat's times on the way (a 16th, an 8th, a dotted 8th, a quarter, a dotted quarter, a half:
// named on the screen when passed, never held there). Each turn, by hand or recorded, wakes it: the whole mix
// sent in at half, the repeats almost endless while it is played; left alone, the sending stops within a beat and the
// repeats die away over a bar and a half. A new time glides the tape there (the pitch bends: a scratch). Through Enaga's
// stereo delay and tape (wow, flutter, saturation, a high cut). Added kLevel lower than it was, its highs a little crushed
// (simon, 24 Dec: 4.5 dB less, a touch of colour instead; the mix itself is never lowered). Audio context, but for init().
class Dub {
public:
    static constexpr float kLevel = 0.5957f;            // -4.5 dB
    static constexpr float kSparkle = 1500.0f;          // Hz: the colour is over it
    // The beat's times on the knob (0: off): where each sits, its 16ths and its name. Between, the time glides evenly.
    // Up to 127 nothing ever moves: songs hold these values in many places, and each one turned to wakes it.
    static constexpr int kMarks = 8, kAllMarks = 10, kMost = 159;   // (kMarks: up to a half, TPS DELAI's too)
    static constexpr int kMarkAt[kAllMarks] = {0, 1, 24, 48, 72, 88, 108, 127, 143, kMost};
    static constexpr float kMarkSteps[kAllMarks] = {0.5f, 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 16.0f};
    static float steps_of(int v, int marks = kAllMarks) {
        if (v <= 1) return 0.5f;
        int i = 2;
        while (i < marks - 1 && v > kMarkAt[i]) i++;
        const float f = float(v - kMarkAt[i - 1]) / float(kMarkAt[i] - kMarkAt[i - 1]);
        return kMarkSteps[i - 1] + (kMarkSteps[i] - kMarkSteps[i - 1]) * f;
    }
    // The song's way out (chain.hpp): a quarter, right on the beat (simon, 26 Dec); every other throw is kAgain over, the same time
    // turned to again.
    static constexpr int kQuarter = 88, kAgain = 256;
    static constexpr int knob_of(int c) { return c >= kAgain ? c - kAgain : c; }
    static constexpr int heard(int c) { return c < 0 ? 0 : knob_of(c) > kMost ? kMost : c; }
    // A song keeps a byte: past 127, under 0 (128 is -1; -128 is no movement).
    static constexpr int byte_of(int v) { return v > 127 ? 127 - v : v; }
    static constexpr int from_byte(int b) { return b < 0 && b != -128 ? 127 - b : b; }
    // What goes in and how much comes back, t seconds after the last turn (b: a beat). Up to a half: all of it for a beat, then
    // less over a beat; the repeats nearly endless for that beat, then shorter and shorter over a bar and a half until none
    // (simon). Past it, longer little by little: on a bar, a whole bar goes in, and it dies away over three.
    struct Course { float send, feedback; bool rings; };
    static Course course(float steps, float t, float b) {
        const float more = steps > 8.0f ? (steps - 8.0f) * 0.125f : 0.0f, held = 3.0f * more * b, u = t > held ? t - held : 0.0f, dies = 6.0f * b * (1.0f + more);
        return {u < b ? 0.5f : u < 2.0f * b ? 0.5f * (2.0f - u / b) : 0.0f, u < b ? 0.95f : u < b + dies ? 0.95f * (1.0f - (u - b) / dies) : 0.0f,
                more > 0.0f ? u < b + dies : u < 7.0f * b};
    }
    static float seconds_of(float steps, float beat) {  // (5.3 s: a bar at 46 BPM; a half stays under 2.05 s, as it was)
        const float s = 0.25f * steps * beat, most = steps > 8.0f ? 5.3f : 2.05f;
        return s < 0.02f ? 0.02f : s > most ? most : s;
    }
    // Its memory holds at least 2.9 s of silence when it wakes (the tail before), and behind that what it played long ago: a repeat longer
    // than that is reached as the time goes by, `up` frames since it woke, so nothing old ever comes back.
    static float reach_of(float steps, float beat, uint32_t up) {
        const float s = seconds_of(steps, beat), most = 2.9f + float(up) * (1.0f / float(ENAGA_SAMPLE_RATE));
        return s < most ? s : most;
    }
    static uint32_t tail_of(float steps, float beat) {  // frames, once nothing comes back any more: the last repeats, through the tape
        const float s = seconds_of(steps, beat) + 0.9f;
        return uint32_t((s > 3.0f ? s : 3.0f) * float(ENAGA_SAMPLE_RATE));
    }
    bool init();
    void rinse();                                       // what it holds, gone (Groove::rinse)
    // Adds the delayed mix to left, right (choice 0-kMost, the knob; beat: a quarter, in seconds). Free while asleep.
    void process(float *left, float *right, uint32_t frames, int choice, float beat);
    bool asleep() const { return !awake_ && tail_ == 0; }
    float long_repeat() const { return asleep() || steps_ <= 8.0f ? 0.0f : seconds_of(steps_, beat_); }   // (over a half: its seconds)

private:
    enaga::dsp::StereoDelay delay_;
    enaga::dsp::Tape tape_;
    uint32_t tail_ = 0, since_ = 0, up_ = 0;            // frames since the knob last moved; since it woke
    int choice_ = -1;                                   // (-1: not seen yet: a song opened doesn't wake it)
    float steps_ = 3.0f, beat_ = 0.5f;
    bool awake_ = false, wet_ = false;                  // (wet_: something in its memory)
    float dub_ = 0.0f;                                  // the send gliding (a step in it clicked)
    float held_[2] = {};                                // the colour's lows
    float low_[2][2] = {};                              // the send's lows (two one-poles a side): cut, so no repeat swells the bass
};

}  // namespace easydaw
