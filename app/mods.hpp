// The free tracks' synthesis settings that colour the whole sound of a track (TRK 2-4, whichever engine): a tone
// tilt, a chorus, a vibrato, a breath of noise, a resonant peak, a harder wave and an octave above. Each 0 (off, the
// sound as it was) to 1, except the tilt (-1 darker to 1 brighter). One short loop per stage, state in locals.
// Audio context only.
#pragma once

#include <cstdint>
#include "level.hpp"

namespace easydaw {

struct ToneMix {
    float tilt = 0.0f, chorus = 0.0f, vibrato = 0.0f, noise = 0.0f, peak = 0.0f, hard = 0.0f, octave = 0.0f;
    float fm = 0.0f;                                   // BRUIT past half way (pad, winds): the sound's phase shaken fast (FM)
    float fm_hz = 0.0f;                                // ... at the note's own frequency (harmonic, not a ring)
    float swing = 1.0f;                                // the vibrato's depth now, 0 to 1 of its knob (Groove::vibrato_in)
    float turn = 0.004f;                               // OCTAVE +: a time (s) that holds whole waves of the notes sounding (Groove::common_turn)
    float vowel = 0.0f, evolve = 0.0f;                 // (pad) VOYELLE: a voice's two formants, A to O; EVOLUTION: the sound slowly moving
    bool idle() const {
        return tilt == 0.0f && chorus == 0.0f && vibrato == 0.0f && noise == 0.0f && peak == 0.0f && hard == 0.0f && octave == 0.0f && fm == 0.0f
            && vowel == 0.0f && evolve == 0.0f;
    }
};

class ToneMods {
public:
    // The mix as it is now, over n frames (n up to the block): the settings glide there, sample by sample, so a step's
    // change doesn't click; the delays are filled before they are heard.
    void process(float *mono, uint32_t n, const ToneMix &mix, bool half = false);   // (half: at 24 kHz)

private:
    static constexpr uint32_t kDelay = 2048;          // a power of two
    float delay_[kDelay] = {};
    uint32_t at_ = 0;
    // OCTAVE +: the sound kept, where it writes, the place read and the next (frames behind), the fade between them.
    float oct_ring_[kDelay] = {}, oct_low_[2] = {}, oct_energy_ = 0.0f, oct_fade_ = 0.0f, oct_step_ = 0.0f;
    uint32_t oct_at_ = 0, warm_o_ = 0;
    int32_t oct_old_ = 0, oct_new_ = 0;
    void octave_up(float *mono, uint32_t n, float add, float dadd, float turn, float rate);
    ToneMix now_;
    SameLevel same_;                                   // BRILLANT to DURETE: as loud with them as without
    float same_gain_ = 1.0f;
    float low_dark_ = 0.0f, low_bright_ = 0.0f,  env_ = 0.0f, noise_lp_ = 0.0f;
    float band_ = 0.0f, band_low_ = 0.0f;
    float f1_low_ = 0.0f, f1_band_ = 0.0f, f2_low_ = 0.0f, f2_band_ = 0.0f, evo_phase_ = 0.0f;   // VOYELLE, EVOLUTION
    float vib_phase_ = 0.0f, cho_phase_ = 0.0f;
    uint32_t seed_ = 777u;
    static constexpr uint32_t kFm = 512;               // a power of two
    float fm_buf_[kFm] = {};
    uint32_t fm_at_ = 0;
    float fm_phase_ = 0.0f, fm_now_ = 0.0f;
    uint32_t warm_v_ = 0, warm_f_ = 0;               // frames written in the vibrato's and the FM's delay since they started (heard once full)
};

}  // namespace easydaw
