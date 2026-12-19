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

constexpr int kDrumKits = 6;

// One drum voice. trigger() starts it, render_add() adds it to a mono buffer.
class DrumVoice {
public:
    void set_sound(Sound sound) { sound_ = sound; }
    // The kit its synthesized sound comes from (0 BATTERIE, 1 TECHNO, 2 BIP, 3 ANALOG, 4 PERCUS, 5 NATURE; kDrumKits of them).
    void set_kit(int kit) { kit_ = kit >= 0 && kit < kDrumKits ? kit : 0; }
    // A recorded sound to play instead of the synthesized one, while *length is above 0 (the main context sets it
    // to 0 before changing the frames, and back after).
    void set_sample(const float *frames, const volatile uint32_t *length) { sample_ = frames; sample_length_ = length; }
    // ratio: the pitch, 1 as made; 2 an octave up (and twice as short), 0.5 an octave down.
    // length: how long it rings, 1 as made. filter: a low-pass, 1 open to 0 (dull, muffled).
    // envelope: ENVELOPPE, 0 none to 1: the low-pass closes as the hit dies (up to 6 octaves down).
    // timbre: 0 as the sound is made, 1 a square wave in place of the sine (more rub); color: the noise darker (-1) or
    // brighter (1); variation: 0 every hit alike, 1 each hit's start phase and pitch a little different; drive: 0 clean
    // to 1 saturated (never louder).
    void trigger(float velocity, float ratio = 1.0f, float length = 1.0f, float filter = 1.0f, float envelope = 0.0f,
                 float timbre = 0.0f, float color = 0.0f, float variation = 0.0f, float drive = 0.0f);
    void choke() { offset_ = last_; amp_ = 0.0f; noise_amp_ = 0.0f; playing_sample_ = false; }   // the open hat, when the closed one plays
    void render_add(float *out, uint32_t frames);
    bool active() const { return playing_sample_ || amp_ > 1e-4f || noise_amp_ > 1e-4f || offset_ > 1e-4f || offset_ < -1e-4f; }

private:
    float noise();

    Sound sound_ = kKick;
    int kit_ = 0, playing_kit_ = 0;       // the kit chosen; the one the sound playing comes from
    float velocity_ = 1.0f, ratio_ = 1.0f, length_ = 1.0f;
    float lp_g_ = 0.0f;                    // the low-pass's coefficient; 0 when open
    float lp_hz_ = 0.0f, env_amount_ = 0.0f, env_ = 0.0f;   // ENVELOPPE: the low-pass's own, its amount, how far gone
    void sweep_filter(uint32_t frames);    // ENVELOPPE: the low-pass for this block
    float lp1_ = 0.0f, lp2_ = 0.0f;        // its state (two one-poles)
    float timbre_ = 0.0f, color_ = 0.0f, drive_ = 0.0f, dark_ = 0.0f;   // the sound's own settings; the dark noise's low-pass state
    float phase_ = 0.0f, phase2_ = 0.0f;   // oscillators, in turns
    float metal_[6] = {};                  // the metal's six squares (hats, cymbals), in turns
    float pitch_ = 0.0f;                   // the pitch sweep above the base frequency, in Hz
    float last_ = 0.0f, offset_ = 0.0f;    // the last output, and what a cut or a new hit leaves of it (fades in ~3 ms: no click)
    float amp_ = 0.0f, noise_amp_ = 0.0f;  // the tone's and the noise's envelopes
    uint32_t age_ = 0;                     // frames since the hit
    float hp_x_ = 0.0f, hp_y_ = 0.0f;      // a one-pole high-pass for the noise
    float bp_low_ = 0.0f, bp_band_ = 0.0f; // a state-variable band-pass for the clap
    float nlp1_ = 0.0f, nlp2_ = 0.0f;      // the noise's low-pass
    uint32_t seed_ = 0x2545F491u;
    const float *sample_ = nullptr;        // a recorded sound, when there is one
    const volatile uint32_t *sample_length_ = nullptr;
    bool playing_sample_ = false;
    float position_ = 0.0f, end_ = 0.0f;   // in the sample's frames
    void render_sample(float *out, uint32_t frames);
};

}  // namespace easydaw
