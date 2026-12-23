#include <new>
#include "mods.hpp"
#include "loops.h"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {
using namespace enaga::dsp;
float glide(float now, float to) { return now + (to - now) * 0.25f; }
// A one-pole's coefficient at 48 kHz, for 24 kHz (two of its steps in one): 1 - (1 - k)^2.
inline float twice(float k) { return k * (2.0f - k); }
}  // namespace

// Read twice as fast, a place in the ring runs into what is being written: before it does, the reading fades to another
// place, further back by a whole number of the notes' waves (turn), so the two agree and nothing beats.
void ToneMods::octave_up(float *mono, uint32_t n, float add, float dadd, float turn, float rate) {
    constexpr uint32_t mask = kDelay - 1;
    const float most = rate < 40000.0f ? 1.4f : 0.5f;   // (the basses: a low octave takes more to be heard)
    const float k = 1.0f - exp(-6.2831853f * 4500.0f / rate);
    const float heard = easydaw_octave_put(mono, n, oct_ring_, mask, oct_at_, oct_low_, k) / float(n > 0 ? n : 1);   // (loops.ti.c, as the next)
    // The grain comes in with the knob, following the sound's level (up at once, down in a twentieth of a second).
    oct_energy_ += (heard - oct_energy_) * (heard > oct_energy_ ? 0.3f : 0.03f);
    const float level = sqrt(oct_energy_ + 1e-9f), grain = most * (add + dadd * float(n));
    for (uint32_t done = 0; done < n;) {
        if (oct_old_ <= 0) {                           // (the last place run out: the next one is the place read, fading to a new one)
            int32_t hop = int32_t(turn * rate + 0.5f);
            hop = hop < 64 ? 64 : hop > int32_t(kDelay) / 2 - 64 ? int32_t(kDelay) / 2 - 64 : hop;
            oct_old_ = oct_new_ > 0 ? oct_new_ : hop;
            oct_new_ = oct_old_ + hop;
            oct_fade_ = 0.0f, oct_step_ = 1.0f / float(oct_old_);
        }
        const uint32_t c = n - done < uint32_t(oct_old_) ? n - done : uint32_t(oct_old_), at = oct_at_ + done;
        const float set[6] = {add + dadd * float(done), dadd, oct_fade_, oct_step_, 1.0f / level, grain * level};
        easydaw_octave_add(mono + done, c, oct_ring_, mask, at - uint32_t(oct_old_), at - uint32_t(oct_new_), set);
        oct_old_ -= int32_t(c), oct_new_ -= int32_t(c), oct_fade_ += oct_step_ * float(c), done += c;
    }
    oct_at_ = (oct_at_ + n) & mask;
}

void ToneMods::process(float *mono, uint32_t n, const ToneMix &mix, bool half) {
    if (mix.idle() && now_.idle() && fm_now_ == 0.0f && same_gain_ == 1.0f) { warm_v_ = warm_f_ = 0; return; }
    if (n == 0) return;
    // half: at 24 kHz (the basses: the colour then the track's first effects before they are brought to 48 kHz), every
    // time and frequency the same as at 48.
    const float kRate = float(ENAGA_SAMPLE_RATE) * (half ? 0.5f : 1.0f), per = half ? 2.0f : 1.0f;
    const ToneMix was = now_;
    const float fm_was = fm_now_, inv = 1.0f / float(n);
    // The delays (vibrato and chorus, FM) are heard only once they hold the sound (a stale or empty delay faded in
    // clicked): until then their stage runs, writing, at nothing.
    ToneMix to = mix;
    const bool delay_on = mix.vibrato > 0.0f || mix.chorus > 0.0f || was.vibrato != 0.0f || was.chorus != 0.0f;
    if (!delay_on) warm_v_ = 0;
    if (warm_v_ < 400) to.vibrato = to.chorus = 0.0f;
    const bool oct_on = mix.octave > 0.0f || was.octave > 0.0f;
    if (!oct_on) warm_o_ = 0, oct_new_ = oct_old_ = 0;
    if (warm_o_ < 2000) to.octave = 0.0f;
    const bool fm_on = mix.fm > 0.0f || fm_was != 0.0f;
    if (!fm_on) warm_f_ = 0;
    const float fm_to = warm_f_ < 300 ? 0.0f : mix.fm;
    // EVOLUTION: a slow swing (about 7 s round) of the brightness and the vowel, while it sounds.
    if (mix.evolve > 0.0f) {
        evo_phase_ += float(n) * (0.14f / kRate);
        evo_phase_ -= evo_phase_ >= 1.0f ? 1.0f : 0.0f;
        const float s = sin_turns(evo_phase_);
        to.tilt = clamp(to.tilt + 0.7f * mix.evolve * s, -1.0f, 1.0f);
        to.vowel = clamp(to.vowel + 0.35f * mix.evolve * (s + 1.0f), 0.0f, 1.0f);
    }
    now_.vowel = glide(now_.vowel, to.vowel);
    if (to.vowel == 0.0f && now_.vowel < 0.002f) now_.vowel = 0.0f;
    now_.evolve = mix.evolve;
    now_.tilt = glide(now_.tilt, to.tilt);
    now_.chorus = glide(now_.chorus, to.chorus);
    now_.vibrato = glide(now_.vibrato, to.vibrato);
    now_.swing = glide(now_.swing, to.swing);
    now_.noise = glide(now_.noise, to.noise);
    now_.peak = glide(now_.peak, to.peak);
    now_.hard = glide(now_.hard, to.hard);
    now_.octave = glide(now_.octave, to.octave);
    // (what is nearly gone is gone)
    float *const f[7] = {&now_.tilt, &now_.chorus, &now_.vibrato, &now_.noise, &now_.peak, &now_.hard, &now_.octave};
    const float aim[7] = {to.tilt, to.chorus, to.vibrato, to.noise, to.peak, to.hard, to.octave};
    for (int i = 0; i < 7; i++) if (aim[i] == 0.0f && *f[i] < 0.002f && *f[i] > -0.002f) *f[i] = 0.0f;

    // The tilt up, the vowel, the peak, the octave and the harder wave bring energy (up to 11 dB, DURETE on a soft note):
    // brought back to the level of the sound without them, never louder (measured before and after).
    const bool level = same_gain_ < 1.0f || now_.tilt > 0.0f || now_.vowel > 0.0f || now_.peak > 0.0f || now_.octave > 0.0f || now_.hard > 0.0f;
    const float before = level ? easydaw_energy(mono, n) : 0.0f;

    // Tilt: darker (a low-pass about 1.2 kHz mixed in) or brighter (what is above about 1.5 kHz, added).
    if (now_.tilt != 0.0f || was.tilt != 0.0f) {
        // Darker: the low-pass goes down too as it's turned (1.2 kHz to about 80 Hz: a muffled, felt hammer).
        auto dark_of = [](float t) { return t < 0.0f ? -t : 0.0f; };
        const float d0 = dark_of(was.tilt), d1 = dark_of(now_.tilt);
        const float b0 = was.tilt > 0.0f ? was.tilt : 0.0f, b1 = now_.tilt > 0.0f ? now_.tilt : 0.0f;
        auto at_rate = [half](float k) { return half ? twice(k) : k; };
        float cd = at_rate(0.14f * exp2(-4.0f * d0)), wet = d0 * 1.5f > 1.0f ? 1.0f : d0 * 1.5f, br = 1.4f * b0;
        const float dcd = (at_rate(0.14f * exp2(-4.0f * d1)) - cd) * inv, dwet = ((d1 * 1.5f > 1.0f ? 1.0f : d1 * 1.5f) - wet) * inv;
        const float dbr = (1.4f * b1 - br) * inv;
        float st[2] = {low_dark_, low_bright_};
        easydaw_tilt(mono, n, st, cd, dcd, wet, dwet, br, dbr, half ? twice(0.18f) : 0.18f);   // (loops.ti.c, as each below)
        low_dark_ = st[0], low_bright_ = st[1];
    }
    // VOYELLE: the sound through a voice's two formants, A (800 Hz, 1.2 kHz) to O (400, 800 Hz), blended in.
    if (now_.vowel > 0.0f || was.vowel > 0.0f) {
        const float v0 = was.vowel, v1 = now_.vowel, q = 0.18f;
        float v = v0, f1 = 6.2831853f * (800.0f - 400.0f * v0) / kRate, f2 = 6.2831853f * (1200.0f - 400.0f * v0) / kRate;
        const float dv = (v1 - v0) * inv, df1 = (6.2831853f * (800.0f - 400.0f * v1) / kRate - f1) * inv,
                    df2 = (6.2831853f * (1200.0f - 400.0f * v1) / kRate - f2) * inv;
        float st[4] = {f1_low_, f1_band_, f2_low_, f2_band_};
        easydaw_vowel(mono, n, st, v, dv, f1, df1, f2, df2, q);
        const float l1 = st[0], b1 = st[1], l2 = st[2], b2 = st[3];
        const bool ok = l1 - l1 == 0.0f && b1 - b1 == 0.0f && l2 - l2 == 0.0f && b2 - b2 == 0.0f;
        f1_low_ = ok ? l1 : 0.0f, f1_band_ = ok ? b1 : 0.0f, f2_low_ = ok ? l2 : 0.0f, f2_band_ = ok ? b2 : 0.0f;
    }
    // A resonant peak (about 1.2 kHz), added.
    if (now_.peak > 0.0f || was.peak > 0.0f) {
        const float add = 0.75f * was.peak, dadd = (0.75f * now_.peak - add) * inv;   // (q 0.25, f1 0.157)
        float st[2] = {band_low_, band_};
        easydaw_peak(mono, n, st, add, dadd, half ? 0.3128f : 0.157f);   // (2 sin(pi f / rate): the same 1.2 kHz)
        band_low_ = st[0], band_ = st[1];
    }
    // OCTAVE +: the sound itself an octave up (its last hundredths of a second read twice as fast), under it.
    if (oct_on) octave_up(mono, n, was.octave, (now_.octave - was.octave) * inv, mix.turn, kRate), warm_o_ += n * uint32_t(per);

    // A harder wave: driven into the soft clip and brought back (never louder), blended in.
    if (now_.hard > 0.0f || was.hard > 0.0f) {
        // (driven harder, brought back to the level a usual note has: the change is heard on soft sounds too)
        const float g1 = 1.0f + 30.0f * now_.hard, back1 = 0.2f / soft_clip(0.2f * g1);
        const float h = was.hard, g = 1.0f + 30.0f * h, back = 0.2f / soft_clip(0.2f * g);
        easydaw_hard(mono, n, h, (now_.hard - h) * inv, g, (g1 - g) * inv, back, (back1 - back) * inv);
    }
    if (level) {
        float g = same_.follow(before, easydaw_energy(mono, n), half ? 2 * n : n);
        const bool on = now_.tilt > 0.0f || now_.vowel > 0.0f || now_.peak > 0.0f || now_.octave > 0.0f || now_.hard > 0.0f;
        if (!on && g > 0.98f) g = 1.0f;                // (all off, and what they brought forgotten: left alone)
        easydaw_ramp(mono, n, same_gain_, (g - same_gain_) * inv);
        same_gain_ = g;
    }
    // FM: the sound read back from a tiny delay whose length swings at the note's own frequency: its phase modulated at
    // audio rate, sidebands on the note's harmonics (BRUIT past half way; simon: not a ring modulator's clash).
    fm_now_ = glide(fm_now_, fm_to);
    if (fm_now_ < 0.002f && fm_to == 0.0f) fm_now_ = 0.0f;
    if (fm_on) {
        const float hz = mix.fm_hz > 20.0f ? mix.fm_hz : 110.0f;
        const float most = 0.3f * kRate / hz;           // (an index about 2 at full, whatever the note)
        float depth = most * fm_was, depth1 = most * fm_now_;
        depth = depth < 250.0f ? depth : 250.0f, depth1 = depth1 < 250.0f ? depth1 : 250.0f;
        const float ddepth = (depth1 - depth) * inv, step = hz / kRate;
        float mixed = fm_was > 0.0f ? 1.0f : 0.0f;       // (the dry sound while it fills, then the delay's)
        const float dmixed = ((fm_now_ > 0.0f ? 1.0f : 0.0f) - mixed) * inv;
        float st[3] = {depth, mixed, fm_phase_};
        easydaw_fm_delay(mono, n, fm_buf_, kFm - 1, &fm_at_, st, ddepth, dmixed, step);
        fm_phase_ = st[2];
        warm_f_ += n * uint32_t(per);
    }
    // A breath of noise, following the sound's own level (no hiss in silence).
    if (now_.noise > 0.0f || was.noise > 0.0f) {
        const float amount = 0.3f * was.noise;
        float st[3] = {amount, env_, noise_lp_};
        const float k[3] = {half ? twice(0.05f) : 0.05f, half ? twice(0.0004f) : 0.0004f, half ? twice(0.5f) : 0.5f};
        easydaw_tone_noise(mono, n, st, &seed_, (0.3f * now_.noise - amount) * inv, k);
        env_ = st[1], noise_lp_ = st[2];
    }
    // Vibrato (the pitch swinging about 5.5 Hz, up to a quarter of a tone) and chorus (a second copy a hair apart),
    // from a delay that is mixed in with the sound as it is.
    if (delay_on) {
        auto vmix = [](float v) { return v * 8.0f > 1.0f ? 1.0f : v * 8.0f; };
        float vib_mix = vmix(was.vibrato), depth_v = 30.0f / per * was.vibrato * was.swing, cho = was.chorus, depth_c = 40.0f / per * was.chorus;
        const float dvm = (vmix(now_.vibrato) - vib_mix) * inv, ddv = (30.0f / per * now_.vibrato * now_.swing - depth_v) * inv;
        const float dcho = (now_.chorus - cho) * inv, ddc = (40.0f / per * now_.chorus - depth_c) * inv;
        const float step_v = 5.5f / kRate, step_c = 0.7f / kRate;
        float st[6] = {vib_mix, depth_v, cho, depth_c, vib_phase_, cho_phase_};
        const float steps[8] = {dvm, ddv, dcho, ddc, step_v, step_c, 300.0f / per, 500.0f / per};
        easydaw_vibrato(mono, n, delay_, kDelay - 1, &at_, st, steps);
        vib_phase_ = st[4], cho_phase_ = st[5];
        warm_v_ += n * uint32_t(per);
    }
    const float last = mono[n ? n - 1 : 0];
    if (!(last - last == 0.0f)) new (this) ToneMods();   // (the safety: a sound gone wrong starts again from silence; made in place, its rings are too big for the stack)
}

}  // namespace easydaw
