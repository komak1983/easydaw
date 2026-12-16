// The drum track's sounds: eight drums synthesized from oscillators and noise, so the app needs no files on the
// card. Each sound has one voice; hitting it again starts it over. Audio context only.
#pragma once

#include <cstdint>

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

// One drum voice. trigger() starts it, render_add() adds it to a mono buffer.
class DrumVoice {
public:
    void set_sound(Sound sound) { sound_ = sound; }
    // ratio: the pitch, 1 as made; 2 an octave up (and twice as short), 0.5 an octave down.
    // length: how long it rings, 1 as made. filter: a low-pass, 1 open to 0 (dull, muffled).
    void trigger(float velocity, float ratio = 1.0f, float length = 1.0f, float filter = 1.0f);
    void choke() { amp_ = 0.0f; noise_amp_ = 0.0f; }   // the open hat, when the closed one plays
    void render_add(float *out, uint32_t frames);
    bool active() const { return amp_ > 1e-4f || noise_amp_ > 1e-4f; }

private:
    float noise();

    Sound sound_ = kKick;
    float velocity_ = 1.0f, ratio_ = 1.0f, length_ = 1.0f;
    float lp_g_ = 0.0f;                    // the low-pass's coefficient; 0 when open
    float lp1_ = 0.0f, lp2_ = 0.0f;        // its state (two one-poles)
    float phase_ = 0.0f, phase2_ = 0.0f;   // oscillators, in turns
    float pitch_ = 0.0f;                   // the pitch sweep above the base frequency, in Hz
    float amp_ = 0.0f, noise_amp_ = 0.0f;  // the tone's and the noise's envelopes
    uint32_t age_ = 0;                     // frames since the hit
    float hp_x_ = 0.0f, hp_y_ = 0.0f;      // a one-pole high-pass for the noise
    float bp_low_ = 0.0f, bp_band_ = 0.0f; // a state-variable band-pass for the clap
    uint32_t seed_ = 0x2545F491u;
};

}  // namespace easydaw
