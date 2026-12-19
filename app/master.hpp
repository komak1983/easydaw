// The global effects on the whole mix (F7, EFFETS): FILTRE (a DJ filter: low-pass one way, high-pass the other),
// TRITURE (crushed and driven), BEGAIE (a stutter: a short piece repeated). Audio context, but for init().
#pragma once

#include <cstdint>

#include <enaga/dsp/dynamics.hpp>

namespace easydaw {

class MasterFx {
public:
    bool init();                 // the stutter's memory, from the heap: from the app's init()
    // filter -16 (dark) to 16 (thin), 0 off; crush and stutter 0 off to 32. sixteenth: a 16th note, in frames.
    void process(float *left, float *right, uint32_t frames, int filter, int crush, int stutter, float sixteenth);

private:
    static constexpr uint32_t kMemory = 2u * 48000u;   // 2 s kept, for the stutter
    float *memory_l_ = nullptr, *memory_r_ = nullptr;
    uint32_t write_ = 0;
    // BEGAIE
    static uint32_t piece(float sixteenth, int size);   // a piece's length, in frames
    int stutter_was_ = 0, loop_size_ = 0, swap_size_ = 0;
    uint32_t loop_start_ = 0, loop_length_ = 0, loop_at_ = 0, swap_left_ = 0;
    float wet_ = 0.0f;                                  // 0 the mix as it is, 1 the piece repeated
    // FILTRE: a state-variable filter per side
    float ic1_[2] = {}, ic2_[2] = {};
    // TRITURE
    float held_[2] = {};
    int hold_count_ = 0;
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
    float process(Side &s, float x);
};

// DUB: the whole mix through a tape-like delay. Its time glides (turning DUB or changing the tempo bends the pitch of
// what repeats, as a cassette speeding up or slowing down), it wobbles a little, and each pass is darker and driven.
// Audio context, but for init().
class Dub {
public:
    bool init();
    // Adds the delayed mix to left, right (dub 0 to 1; beat in seconds). Silent and free while dub is 0 and its tail is gone.
    void process(float *left, float *right, uint32_t frames, float dub, float beat);

private:
    static constexpr uint32_t kSize = 72000;   // 1.5 s
    float *line_[2] = {};
    uint32_t at_ = 0, tail_ = 0;
    float time_ = 0.0f, lfo_ = 0.0f, low_[2] = {};
};

}  // namespace easydaw
