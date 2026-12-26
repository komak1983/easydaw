// The bass track's sound: one subtractive voice. A sawtooth and a sine an octave below, through a resonant
// low-pass whose cutoff jumps up at each note and falls back (the "wow" of a synth bass). Audio context only.
#pragma once

#include <cstdint>
#include "chip.hpp"
#include <enaga/abi.h>

#include <enaga/dsp.hpp>

namespace easydaw {

class BassVoice {
public:
    // Starts a note. If the one before is still held (legato), it glides there instead, without starting over.
    void note_on(float hz, float velocity);
    void note_off();
    void lift(float k) { if (model_ == 6) chip_v_.lift(k); else offset_ += (last_ - offset_) * (1.0f - k), velocity_ *= k; }   // (the step fades in ~3 ms: no click)    // the same note, firmer (a pad's second press merged into it)                          // lets it fade out
    void set_cutoff(float amount);            // the filter, 0 (dark, round) to 1 (bright)
    void set_drive(float amount) { drive_ = amount; }       // GRAS: 0 clean to 1 saturated
    void set_wah(float amount) { wah_ = amount; }           // WAH: 0 to 1, more resonance and sweep
    // Its sound settings: the glide's time (s), how long the filter's own sweep lasts (s), CLAQUE (0 to 2: the
    // synthesized basses' bite, 1 as made on CONTREBAS, TUBA and the 8 BITS).
    void set_shape(float glide, float sweep, float snap) { glide_s_ = glide; sweep_s_ = sweep; snap_ = snap; }
    // Which bass (0 BASSE, 1 ACIDE: a squealing saw, 2 DOUCE: round sines, 3 CONTRE: a plucked synth, 4 CONTREBAS:
    // a real plucked string, 5 TUBA: a big brass, round and buzzing).
    // Its synthesis settings, each 0 (as it was) to 1: SUB (the sine an octave down, louder), ATTAQUE and RELACHE (slower),
    // FORME (the saw towards a square), DISTO (driven), RESONANCE (the filter squeals more).
    void set_synth(float sub, float attack, float release, float shape, float drive, float resonance) {
        sub_ = sub, attack_ = attack, release_ = release, shape_ = shape, disto_ = drive, reson_ = resonance;
        dac_.set_steps(127.0f * (1.0f - drive) * (1.0f - drive));   // 8 BITS: DISTO OSC, the converter's levels too
    }
    // SYNC (0 off to 1): a second oscillator restarted by the first, tuned up to 3 times higher (it grinds and sings);
    // LARGEUR ONDE (0 to 1): the square thinner, swaying slowly (PWM), and brought in over the saw.
    void set_wave(float sync, float width) { sync_ = sync, width_ = width; }
    // ARCHET (0 to 1), CONTREBAS, for the notes to come: a slow bow, its long rub hiding the way between two notes, a quicker
    // one, the finger alone on the bowed string (kFinger), then plucked (from kPlucked on, as made).
    void set_stroke(float s) { stroke_ = s; }
    static constexpr float kFinger = 0.75f, kPlucked = 0.82f;
    void set_model(int model) {
        if (model_ == 6 && model != 6) chip_v_.hurry();
        model_ = model >= 0 && model < 9 ? model : 0;
    }
    // Worked out at 24 kHz (simon: optimised to the most), its frames half the mix's (Groove::mix_bass).
    static constexpr float rate() { return 0.5f * float(ENAGA_SAMPLE_RATE); }
    void render_add(float *out, uint32_t frames);
    // PITCH (MIDI A D): the note bent, times as high (1: as played); its glide target too, so legato still glides.
    void render_bent(float *out, uint32_t frames, float ratio) {
        if (ratio == 1.0f || model_ == 6) { if (model_ == 6) chip_v_.render24(out, frames, ratio); else render_add(out, frames); return; }
        const float target = target_dt_;
        dt_ *= ratio, target_dt_ *= ratio;
        render_add(out, frames);
        dt_ /= ratio, target_dt_ = target;
    }
    void silence() { stage_ = kIdle, chip_v_.silence(); }
    bool active() const { return model_ == 6 ? chip_v_.active() : stage_ != kIdle; }
    bool gate() const { return model_ == 6 ? chip_v_.gate() : stage_ == kAttack || stage_ == kHold; }
    void set_chip(const ChipSet *set) { chip_set_ = set; }   // 8B BASSE: its track's 8 BITS settings (Groove::chip_settings)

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
    float bite_ = 0.0f, bite_low_ = 0.0f;     // CLAQUE's bite: its envelope, its high-pass
    void bite(float *x, uint32_t n);
    uint32_t blip_ = 0, blip_len_ = 1;        // 8 BITS: CLAQUE's sweep, frames left / its length
    float sub_ = 0.0f, attack_ = 0.0f, release_ = 0.0f, shape_ = 0.0f, disto_ = 0.0f, reson_ = 0.0f;
    int model_ = 0;
    // CONTREBAS: a string (a delay line as long as the note, plucked with soft noise, losing its highs), and the
    // wooden body ringing low under it.
    static constexpr uint32_t kString = 2048;   // (down to 23 Hz; lower: an octave up)
    float string_[kString] = {};
    uint32_t string_at_ = 0;
    float string_prev_ = 0.0f, damp_ = 0.999f, last_ = 0.0f, offset_ = 0.0f, touch_ = 0.0f, blat_ = 0.0f;
    uint32_t seed_ = 12345u;
    // TUBA: each note starts a little flat and rises (the lips settling).
    float scoop_ = 0.0f, rise_ = 1.0f;          // rise_: 8B BASSE, its sweep coming in (no jump of the resonant filter)
    ChipDac dac_;                             // 8 BITS: its own 8-bit converter
    ChipVoice chip_v_;                        // 8B BASSE: the 8 BITS voice (chip.hpp)
    const ChipSet *chip_set_ = nullptr;
    void render_string(float *out, uint32_t frames);   // CONTREBAS
    // Both ways, a string through the instrument's body (six hills, easydaw_cello_body). Bowed: a saw, one stroke from note to
    // note (since_: seconds since the last was let go), the bow's or the finger's rub over the way (turn_), as WindVoice::bow.
    void pluck(float hz, float velocity);
    void start_bow(bool linked, float dt_was);
    void bow(float *x, float *gate, uint32_t n);
    bool bowed_ = false;
    float stroke_ = 1.0f, since_ = 1.0f, body_[13] = {}, own_ = 0.0f, wander_ = 0.0f, age_ = 0.0f, swell_ = 0.0f, swing_ = 0.0f, hair_ = 0.0f, hair_rate_ = 0.0f;
    float slide_ = 0.0f, slide_left_ = 0.0f, slide_step_ = 0.0f, up_ = 0.0f, bow_phase_ = 0.0f;
    float turn_ = 1.0f, turn_step_ = 0.0f, give_ = 0.0f, rub_ = 0.0f, shake_ = 0.0f, string_was_ = -1.0f, rub_was_ = 0.0f, rub_at_[3] = {};
    float tube_[6] = {}, tube_in_ = 0.0f, tube_out_ = 0.0f;   // DISTO OSC: the amp's state (loops.ti.c), its level in and out
    void amp_stage(float *x, uint32_t n, float amount);
    void render_synth(float *out, uint32_t frames);   // the synthesized basses, a block at a time through Enaga's oscillators and filter
    enaga_oscillator osc_{}, sub_osc_{}, sync_osc_{};
    float sync_ = 0.0f, width_ = 0.0f, sync_carry_ = 0.0f, pwm_ = 0.0f, sync_phase_ = 0.0f;
};

}  // namespace easydaw
