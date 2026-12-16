// The PAD and PIANO tracks' sounds: one voice per row (per note), so chords play. Each note holds for `gate`
// frames (-1: until note_off, a pad held down), then fades. Audio context only.
//   - PadVoice: a soft string pad, two slightly detuned saws through a gentle low-pass, slow to rise and to fall.
//   - PianoVoice: an electric piano in the Rhodes way, FM: a sine bent by a sine at the same pitch (the bark, harder
//     when hit harder, fading fast) and a short bright "tine" at the attack, ringing down over a few seconds.
#pragma once

#include <cstdint>

namespace easydaw {

class PadVoice {
public:
    // filter: 0 dark to 1 bright. length (0.2 short to 2 long) scales how slowly it rises and falls.
    // attack and release: times as long as usual (its SON settings).
    void start(float hz, float velocity, int32_t gate, float filter, float length, float attack = 1.0f,
               float release = 1.0f);
    void note_off();
    // VAGUE: 0 still to 1, a slow, wide vibrato; rate: times as fast.
    void set_wobble(float amount, float rate = 1.0f) { wobble_ = amount; wobble_rate_ = rate; }
    void render_add(float *out, uint32_t frames);
    bool active() const { return stage_ != kIdle; }

private:
    enum Stage { kIdle, kAttack, kHold, kRelease };
    Stage stage_ = kIdle;
    int32_t gate_ = -1;
    float dt_ = 0.0f, phase_a_ = 0.0f, phase_b_ = 0.37f;
    float amp_ = 0.0f, velocity_ = 1.0f, attack_step_ = 0.0f, release_keep_ = 0.0f;
    float cutoff_ = 2000.0f, ic1_ = 0.0f, ic2_ = 0.0f;
    float wobble_ = 0.0f, lfo_ = 0.0f, wobble_rate_ = 1.0f;
};

class PianoVoice {
public:
    // filter: 0 dark to 1 bright. length (0.2 short to 2 long) scales how long it rings; bright: times the bark.
    void start(float hz, float velocity, int32_t gate, float filter, float length, float bright = 1.0f);
    void note_off();
    void render_add(float *out, uint32_t frames);
    bool active() const { return amp_ > 1e-4f || attack_; }

private:
    int32_t gate_ = -1;
    bool attack_ = false, released_ = false;
    float dt_ = 0.0f, phase_ = 0.0f, mod_phase_ = 0.0f, tine_phase_ = 0.0f;
    float amp_ = 0.0f, velocity_ = 1.0f, decay_keep_ = 0.0f;
    float index_ = 0.0f, tine_ = 0.0f;
    float lp_coef_ = 1.0f, lp_ = 0.0f;
};

}  // namespace easydaw
