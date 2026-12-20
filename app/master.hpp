// The global effects on the whole mix (F7, EFFETS): FILTRE (a DJ filter: low-pass one way, high-pass the other),
// TRITURE (crushed and driven). Audio context.
#pragma once

#include <cstdint>
#include <enaga/abi.h>

#include <enaga/dsp/dynamics.hpp>
#include <enaga/dsp/effects.hpp>

namespace easydaw {

class MasterFx {
public:
    // filter -64 (dark) to 64 (thin), 0 off; crush 0 off to 127.
    void process(float *left, float *right, uint32_t frames, int filter, int crush);

private:
    // FILTRE: a state-variable filter per side
    float ic1_[2] = {}, ic2_[2] = {};
    float a_[3] = {-1.0f, 0.0f, 0.0f}, lp_ = 1.0f, filter_ = 0.0f;   // (filter_: FILTRE gliding to the knob)      // FILTRE's coefficients and mix as the last block ended (-1: none), glided across the next
    // TRITURE
    float held_[2] = {};
    float crush_in_ = 0.0f, crush_out_ = 0.0f, crush_gain_ = 1.0f;   // TRITURE brought back to the level that came in (never louder, simon)
    int hold_count_ = 0;
};

// PEIGNE: a comb filter, the mix fed back through a delay as long as one wave of the song's NOTE (an octave
// below middle C upwards): it rings in the song's key, metallic, like a tuned string over everything. amount 0 off to
// 127 (more feedback, more of it). Audio context.
class Comb {
public:
    void process(float *left, float *right, uint32_t frames, int amount, float hz);

private:
    static constexpr int kLine = 1024;                   // (2^n: wraps with a mask; 47 Hz at the longest)
    float line_[2][kLine] = {};
    int at_ = 0;
    float wet_ = 0.0f;                                   // glides to the knob (no click)
    float bass_ = 0.0f, low_dry_[2] = {}, low_wet_[2] = {};   // past full: the lows let through again (simon)
};

// POMPE: the whole mix ducked on each beat and coming back (a sidechain's pumping, as on the dance floor).
// hit(): a beat now (at that frame of the block). amount 0 off to 127 (down to silence at the beat); length:
// the beat's length in frames (it comes back within it). Audio context.
class Pump {
public:
    void hit(uint32_t frame) { hit_at_ = int32_t(frame); }
    void process(float *left, float *right, uint32_t frames, int amount, float length);

private:
    int32_t hit_at_ = -1;
    float age_ = 1e9f;                                   // frames since the last beat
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
    float sat_in_ = 0.0f, sat_out_ = 0.0f, sat_gain_ = 0.5f;   // SATURATION: the levels in and out, its gain back
    static constexpr float kCutG = 0.0078f;             // one pole at about 60 Hz (48 kHz)
};

// The very end of the mix: a peak limiter, so that nothing clips (many tracks, the effects all the way up).
class Limiter {
public:
    void process(float *left, float *right, uint32_t frames);
    static constexpr float kCeiling = 0.89f;            // about -1 dB
    // It looks 1.3 ms ahead: the sound comes out that late, so the gain has come down smoothly before a loud note
    // arrives (an instant drop clicked on hard hits).
    static constexpr uint32_t kLook = 64;

private:
    static constexpr float kRelease = 1.0f / 12000.0f, kAttack = 1.0f / 16.0f;
    float gain_ = 1.0f, hold_ = 0.0f;
    uint32_t hold_left_ = 0, at_ = 0;
    float delay_l_[kLook] = {}, delay_r_[kLook] = {};
};

// FLOU, the voices' blur: what is sent smeared by long all-passes into a dark, washing tail, as through frosted
// glass. Audio context, but for init().
class Blur {
public:
    bool init();                 // its memory, from the heap: from the app's init()
    // Adds the blur of in (the sends) to out.
    void process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames);

private:
    static constexpr int kStages = 4;
    struct Side {
        float *line[kStages] = {};
        uint32_t size[kStages] = {}, at[kStages] = {};
        float *tail = nullptr;
        uint32_t tail_size = 0, tail_at = 0;
        float low = 0.0f, drift = 0.0f;
    };
    Side side_[2];
    void process(Side &s, const float *in, float *out, uint32_t frames);
};

// REPETE (GLOBAL D1, simon): the mix caught at the start of each round and played again over the rest of it, on the
// tempo: BLANCHE (a half note, once a bar), NOIRE (a quarter, every two beats), CROCHE, DOUBLE, then two glitches
// (a 32nd, a 64th), each round a beat. Its memory in 16 bits (2 s: a half note down to 60 BPM), touched only while
// on. Each repeat fades in and out over 2 ms (no click at the seams); turned off, it glides back to the mix.
class Repeat {
public:
    static constexpr int kChoices = 9;                   // OFF and the eight lengths (down to 1/256: simon, more glitch)
    static int choice(int v) { return v <= 0 ? 0 : 1 + (v - 1) * (kChoices - 1) / 127; }   // (0-127)
    static int middle(int c) { return c <= 0 ? 0 : 1 + ((2 * (c - 1) + 1) * 127) / (2 * (kChoices - 1)); }
    bool init();
    // A round starts at frame (in this block), each repeat len frames long.
    void round(uint32_t frame, uint32_t len) { start_ = int32_t(frame); next_len_ = len; }
    void process(float *left, float *right, uint32_t frames, bool on);

private:
    static constexpr uint32_t kFrames = 2 * ENAGA_SAMPLE_RATE;
    int16_t *l_ = nullptr, *r_ = nullptr;
    int32_t start_ = -1;
    uint32_t pos_ = 0, len_ = 0, next_len_ = 0, k_ = 0;
    bool ready_ = false, caught_ = false;
    float mix_ = 0.0f;
    float dry_ = 0.0f, caught_sum_ = 0.0f, level_ = 1.0f;   // the mix's level (about 0.2 s), the round caught's, the gain that matches them (a beat's loud start played over and over saturated, simon)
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

// DUB: the whole mix through Enaga's stereo delay (its time glides: turning DUB or changing the tempo bends the
// pitch of what repeats, as a cassette does) and Enaga's tape (wow, flutter, saturation, a high cut). Audio context,
// but for init().
class Dub {
public:
    bool init();
    // Adds the delayed mix to left, right (dub 0 to 1; beat in seconds). Silent and free while dub is 0 and its tail is gone.
    void process(float *left, float *right, uint32_t frames, float dub, float beat);

private:
    enaga::dsp::StereoDelay delay_;
    enaga::dsp::Tape tape_;
    uint32_t tail_ = 0;
    float dub_ = 0.0f;                                  // DUB gliding to the knob (a step in the send clicked)
};

}  // namespace easydaw
