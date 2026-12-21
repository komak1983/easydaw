// The 8 BITS voice (chip.hpp): a piece of 16 samples at a time, the wave by easydaw_chip_wave (loops.ti.c), the low-pass
// by Enaga's.
#include "chip.hpp"
#include "temp.hpp"

#include <enaga/dsp.hpp>

namespace easydaw {

using namespace enaga::dsp;

EASYDAW_STEP_CODE void ChipVoice::start(const ChipSet *set, float hz, float velocity, int32_t gate, bool legato, float glide_s) {
    set_ = set;
    gate_ = gate;
    velocity_ = velocity;
    target_hz_ = hz;
    hurry_ = false;
    if (legato && stage_ != kIdle && stage_ != kRelease && glide_s > 0.0f) {   // the bass held on: it glides there
        glide_keep_ = exp(-float(kPiece) / (glide_s * kRate));
        stage_ = kDecay;
        return;
    }
    glide_keep_ = 0.0f;
    hz_ = hz;
    blip_ = 1.0f, sweep_env_ = 1.0f;
    arp_at_ = 0, arp_i_ = 0;
    if (stage_ == kIdle) ph_[0] = 0, ph_[2] = 0;   // (from silence: the same start each time; sounding: no jump)
    stage_ = kAttack;
}

// One piece (c samples, at most kPiece) of the voice at 24 kHz, its level in: false when it has ended.
bool ChipVoice::piece(float *x, uint32_t c, float bend) {
    if (!active() || set_ == nullptr) return false;
    const ChipSet &s = *set_;
    static const float kArp[5][4] = {{1, 1, 1, 1}, {1, 2, 1, 2}, {1, 1.259921f, 1.498307f, 1.259921f},
                                     {1, 1.189207f, 1.498307f, 1.189207f}, {1, 1.498307f, 2, 2.996614f}};
    const int arp = s.arp < 0 ? 0 : s.arp > 4 ? 4 : s.arp;
    if (gate_ >= 0) {                                  // its length (frames of 48 kHz), then let go
        gate_ -= int32_t(2 * c);
        if (gate_ <= 0) gate_ = -1, note_off();
    }
    float e1 = e_;
    if (stage_ == kAttack) {
        e1 = e_ + s.attack;
        if (e1 >= 1.0f) e1 = 1.0f, stage_ = kDecay;
    } else if (stage_ == kDecay) {
        e1 = s.sustain + (e_ - s.sustain) * s.decay_keep;
    } else if (stage_ == kRelease) {
        e1 = e_ * (hurry_ ? 0.5f : s.release_keep);
        if (e1 < 2e-4f) e1 = 0.0f, stage_ = kIdle;
    }
    if (glide_keep_ > 0.0f) hz_ = target_hz_ + (hz_ - target_hz_) * glide_keep_;
    // The pitch: the note, PITCH, the blip falling (octaves), the console arpeggio (60 Hz, 400 samples a note).
    float hz = hz_ * bend * kArp[arp][arp_i_ & 3];
    if (blip_ > 1e-3f) hz *= exp2(s.blip * blip_), blip_ *= s.blip_keep;
    arp_at_ += c;
    if (arp_at_ >= 400) arp_at_ -= 400, arp_i_ = arp == 1 ? (arp_i_ + 1) & 1 : arp == 4 ? (arp_i_ + 1) & 3 : (arp_i_ + 1) % 3;
    const float turn = 4294967296.0f / kRate, top = 2900.0f;   // (the noise clocked 8 times a turn: under 24 kHz)
    const float f = hz < 20.0f ? 20.0f : hz > top ? top : hz, fb = f * s.ratio < 11000.0f ? f * s.ratio : 11000.0f;
    const uint32_t ki[5] = {uint32_t(f * turn), uint32_t(fb * turn), uint32_t(0.5f * f * turn), uint32_t(8.0f * f * turn), s.width};
    const float k[9] = {s.wt, s.wp, s.wn, s.mixb, s.xr, s.sub, s.lean, 1.0f / s.lean, 1.0f / (1.0f - s.lean)};
    easydaw_chip_wave(x, c, ph_, &lfsr_, ki, k);
    if (s.filter) {                                    // BALAYAGE, RESONANCE: from 64 times the note, down by `sweep` octaves
        const float cut = f * exp2(6.0f - s.sweep * (1.0f - sweep_env_));
        const float g = tan_pi((cut < 0.45f * kRate ? cut : 0.45f * kRate) / kRate), kq = 2.0f - 1.96f * s.reso;
        enaga_svf_coefficients co;
        co.a1 = 1.0f / (1.0f + g * (g + kq)), co.a2 = g * co.a1, co.a3 = g * co.a2, co.k = kq;
        enaga_svf sv = {s1_, s2_};
        enaga_svf_process(&sv, &co, ENAGA_SVF_LOW, x, x, int(c));
        s1_ = sv.s1 - sv.s1 == 0.0f ? sv.s1 : 0.0f, s2_ = sv.s2 - sv.s2 == 0.0f ? sv.s2 : 0.0f;   // (never stuck)
        sweep_env_ *= s.sweep_keep;
    }
    easydaw_chip_dac(x, c, sh_, s.levels, e_, (e1 - e_) * (1.0f / float(c)), s.rate, s.level * velocity_, s.steps);
    e_ = e1;
    if (stage_ == kIdle) s1_ = s2_ = 0.0f, e_ = 0.0f;
    return true;
}

void ChipVoice::render24(float *out, uint32_t n, float bend) {
    float x[kPiece];
    for (uint32_t at = 0; at < n; at += kPiece) {
        const uint32_t c = n - at < kPiece ? n - at : kPiece;
        if (!piece(x, c, bend)) return;
        for (uint32_t i = 0; i < c; i++) out[at + i] += x[i];
    }
}

// At 48 kHz: each sample twice (held: the 8 bits' own stairs); a range ending between the two owes the second.
void ChipVoice::render48(float *out, uint32_t frames, float bend) {
    uint32_t i = 0;
    if (owed_ && frames > 0) out[0] += owe_, i = 1, owed_ = false;
    float x[kPiece];
    while (i < frames) {
        const uint32_t rest = frames - i, want = (rest + 1) / 2, c = want < kPiece ? want : kPiece;
        if (!piece(x, c, bend)) { owe_ = 0.0f; return; }
        for (uint32_t j = 0; j < c; j++) {
            out[i++] += x[j];
            if (i < frames) out[i++] += x[j];
            else owed_ = true, owe_ = x[j];
        }
    }
}

}  // namespace easydaw
