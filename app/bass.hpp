// The bass track's sound: one subtractive voice. A sawtooth and a sine an octave below, through a resonant
// low-pass whose cutoff jumps up at each note and falls back (the "wow" of a synth bass). Audio context only.
#pragma once

#include <cstdint>

namespace easydaw {

class BassVoice {
public:
    // Starts a note. If the one before is still held (legato), it glides there instead, without starting over.
    void note_on(float hz, float velocity);
    void note_off();                          // lets it fade out
    void set_cutoff(float amount);            // the filter, 0 (dark, round) to 1 (bright)
    void set_drive(float amount) { drive_ = amount; }       // GRAS: 0 clean to 1 saturated
    void set_wah(float amount) { wah_ = amount; }           // WAH: 0 to 1, more resonance and sweep
    // Its sound settings: the glide's time (s), how long the filter's sweep lasts (s), how far it opens at each
    // note (CLAQUE: 0 not at all, 1 as made, 2 four times as far).
    void set_shape(float glide, float sweep, float snap) { glide_s_ = glide; sweep_s_ = sweep; snap_ = snap; }
    // Which bass (0 BASSE, 1 ACIDE: a squealing saw, 2 DOUCE: round sines, 3 CONTRE: plucked, fading).
    void set_model(int model) { model_ = model >= 0 && model < 4 ? model : 0; }
    void render_add(float *out, uint32_t frames);
    bool active() const { return stage_ != kIdle; }
    bool gate() const { return stage_ == kAttack || stage_ == kHold; }

private:
    enum Stage { kIdle, kAttack, kHold, kRelease };
    Stage stage_ = kIdle;
    float dt_ = 0.0f, target_dt_ = 0.0f;      // the saw's frequency, in cycles per frame, and where it glides to
    float phase_ = 0.0f, sub_phase_ = 0.0f;   // in turns
    float amp_ = 0.0f, velocity_ = 1.0f;
    float filter_env_ = 0.0f;                 // 1 at a note's start, falls to 0
    float ic1_ = 0.0f, ic2_ = 0.0f;           // the low-pass's state
    float cutoff_base_ = 140.0f;              // Hz, with the envelope's sweep above it
    float drive_ = 0.0f, wah_ = 0.0f;
    float glide_s_ = 0.045f, sweep_s_ = 0.16f, snap_ = 1.0f;
    int model_ = 0;
};

}  // namespace easydaw
