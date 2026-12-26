// EasyDAW: the 8 BITS sounds' own converter. A real 8-bit voice: its sample, volume included, is held at a low rate
// (16 kHz, a third of the unit's) and cut to 256 levels, as a small chip's DAC would. Nothing smooths it afterwards:
// the waves are drawn plain (no band limiting), so the steps and the folded highs are the sound.
#pragma once
#include <stdint.h>
#include "loops.h"

namespace easydaw {

struct ChipDac {
    static constexpr uint32_t kHold = 3;           // 48 kHz / 3 = 16 kHz
    float held = 0.0f, steps = 127.0f, inv = 1.0f / 127.0f;
    uint32_t tick = 0;
    // Fewer levels than 8 bits (DISTO OSC): down to a handful, the volume's fade in stairs.
    void set_steps(float s) { steps = s < 2.0f ? 2.0f : s > 127.0f ? 127.0f : s; inv = 1.0f / steps; }
    // 8 bits: -128..127 (round to the nearest level).
    float level(float x) const {
        x = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x;
        const float q = x * steps;
        return float(int(q + (q >= 0.0f ? 0.5f : -0.5f))) * inv;
    }
    // One sample in, the converter's out.
    float step(float x) {
        if (tick == 0) held = level(x);
        tick = tick + 1 < kHold ? tick + 1 : 0;
        return held;
    }
    // A block, in place.
    void run(float *x, uint32_t n) { easydaw_dac(x, n, &held, &tick, steps, inv); }   // (loops.ti.c; kHold 3 there)
};

// Plain waves for the chips (phase in turns, 0..1): a pulse of the given width, a triangle, in 16 steps (4 bits).
inline float chip_step16(float w) { return (float(int(w * 7.5f + 8.0f)) - 7.5f) * (1.0f / 7.5f); }   // (-1..1 in, 16 levels out)
inline float chip_pulse(float p, float width) { return p < width ? 1.0f : -1.0f; }
inline float chip_triangle(float p) { return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; }

// ---- The 8 BITS synthesis (simon 21 Dec): one voice for the three families (8B BASSE, 8B PIANO, 8B NAPPE), the same
// sixteen knobs in the same places; only where they start differs. Worked out at 24 kHz.
//   A ONDE: FORME (triangle, square, then noise), LARGEUR (the pulse thinner), BITS (16 steps down to 2), ECHANT
//   (held at 24 kHz down to 2 kHz: aliasing). B MOUVEMENT: VIBRATO, OCTAVE (the track's), BLIP (a jump of pitch at the
//   attack), ARP CONSOLE (the chord in one voice, 60 Hz). C ENVELOPPE: ATTAQUE, RELACHE, TENUE (the level while held),
//   BALAYAGE (a resonant low-pass sweeping down). D TEXTURE: LOGIQUE (a second oscillator added, then crossed bit by
//   bit), RAPPORT (its pitch), RESONANCE, SUB SALE (a square an octave down, through the same bits).
// The settings as the voices use them, worked out once a block for the track (Groove::chip_settings).
struct ChipSet {
    float wt = 1.0f, wp = 0.0f, wn = 0.0f;     // the wave's weights: triangle, pulse, noise
    uint32_t width = 0x80000000u;               // the pulse's width (of 2^32)
    float lean = 0.5f;                          // the triangle's top (LARGEUR: towards a saw)
    float mixb = 0.0f, xr = 0.0f, sub = 0.0f;   // LOGIQUE: the second oscillator added, then crossed; SUB SALE
    float levels = 255.0f, steps = 15.0f, rate = 1.0f;   // (steps: the volume's, fewer with BITS)
            // BITS: steps - 1 (after the low-pass); ECHANT: samples kept a sample
    float ratio = 1.003f;                       // RAPPORT
    float blip = 0.0f, blip_keep = 0.9f;        // BLIP: octaves at the attack, what is left after a piece
    int arp = 0;                                // ARP CONSOLE: 0 off, 1 octave, 2 major, 3 minor, 4 fifths and octaves
    float attack = 1.0f, sustain = 1.0f, decay_keep = 0.99f, release_keep = 0.9f;   // a piece's (16 samples) steps
    float sweep = 0.0f, sweep_keep = 0.99f, reso = 0.0f;   // BALAYAGE (octaves the low-pass falls), RESONANCE (0-1)
    bool filter = false;                        // the low-pass on (BALAYAGE or RESONANCE)
    float level = 0.3f;
};

class ChipVoice {
public:
    static constexpr float kRate = 24000.0f;
    static constexpr uint32_t kPiece = 16;
    // A note: gate in frames of 48 kHz (-1: until note_off). legato: the note before still held, glide there.
    void start(const ChipSet *set, float hz, float velocity, int32_t gate, bool legato = false, float glide_s = 0.0f);
    void note_off() { if (stage_ != kIdle) stage_ = kRelease; }
    void hurry() { if (stage_ != kIdle) stage_ = kRelease, hurry_ = true; }
    void lift(float k) { velocity_ *= k; }
    // n frames at 24 kHz added to out (the bass), or frames at 48 kHz (each sample twice). bend: times as high.
    void render24(float *out, uint32_t n, float bend = 1.0f);
    void render48(float *out, uint32_t frames, float bend = 1.0f);
    void silence() { stage_ = kIdle, owed_ = false; }   // nothing left of it (Groove::rinse: nobody hears it)
    bool active() const { return stage_ != kIdle || owed_; }
    bool held() const { return stage_ == kAttack || stage_ == kDecay; }
    bool gate() const { return held(); }

private:
    enum Stage { kIdle, kAttack, kDecay, kRelease };
    Stage stage_ = kIdle;
    const ChipSet *set_ = nullptr;
    bool hurry_ = false;
    int32_t gate_ = -1;
    float hz_ = 110.0f, target_hz_ = 110.0f, glide_keep_ = 0.0f, velocity_ = 1.0f, e_ = 0.0f;
    float blip_ = 0.0f, sweep_env_ = 1.0f, s1_ = 0.0f, s2_ = 0.0f;
    uint32_t ph_[4] = {0, 0x40000000u, 0, 0}, lfsr_ = 0x4001u, arp_at_ = 0, arp_i_ = 0;
    float sh_[2] = {0.0f, 1.0f}, owe_ = 0.0f;
    bool owed_ = false;
    bool piece(float *x, uint32_t c, float bend);
};

}  // namespace easydaw
