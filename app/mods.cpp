#include "mods.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {
using namespace enaga::dsp;
constexpr float kRate = float(ENAGA_SAMPLE_RATE);
float glide(float now, float to) { return now + (to - now) * 0.25f; }
}  // namespace

void ToneMods::process(float *mono, uint32_t n, const ToneMix &mix) {
    if (mix.idle() && now_.idle() && fm_now_ == 0.0f) return;
    now_.tilt = glide(now_.tilt, mix.tilt);
    now_.chorus = glide(now_.chorus, mix.chorus);
    now_.vibrato = glide(now_.vibrato, mix.vibrato);
    now_.noise = glide(now_.noise, mix.noise);
    now_.peak = glide(now_.peak, mix.peak);
    now_.hard = glide(now_.hard, mix.hard);
    now_.octave = glide(now_.octave, mix.octave);
    // (what is nearly gone is gone)
    float *const f[7] = {&now_.tilt, &now_.chorus, &now_.vibrato, &now_.noise, &now_.peak, &now_.hard, &now_.octave};
    const float to[7] = {mix.tilt, mix.chorus, mix.vibrato, mix.noise, mix.peak, mix.hard, mix.octave};
    for (int i = 0; i < 7; i++) if (to[i] == 0.0f && *f[i] < 0.002f && *f[i] > -0.002f) *f[i] = 0.0f;

    // Tilt: darker (a low-pass about 1.2 kHz mixed in) or brighter (what is above about 1.5 kHz, added).
    if (now_.tilt != 0.0f) {
        const float dark = now_.tilt < 0.0f ? -now_.tilt : 0.0f, bright = now_.tilt > 0.0f ? now_.tilt : 0.0f;
        float ld = low_dark_, lb = low_bright_;
        // Darker: the low-pass goes down too as it's turned (1.2 kHz to about 80 Hz: a muffled, felt hammer).
        const float cd = 0.14f * exp2(-4.0f * dark), wet = dark * 1.5f > 1.0f ? 1.0f : dark * 1.5f;
        for (uint32_t i = 0; i < n; i++) {
            const float x = mono[i];
            ld += cd * (x - ld);
            lb += 0.18f * (x - lb);
            mono[i] = x + wet * (ld - x) + 1.4f * bright * (x - lb);
        }
        low_dark_ = ld, low_bright_ = lb;
    }
    // A resonant peak (about 1.2 kHz), added.
    if (now_.peak > 0.0f) {
        const float q = 0.25f, f1 = 0.157f, add = 2.5f * now_.peak;
        float low = band_low_, band = band_;
        for (uint32_t i = 0; i < n; i++) {
            const float x = mono[i];
            low += f1 * band;
            const float high = x - low - q * band;
            band += f1 * high;
            mono[i] = x + add * band * 0.3f;
        }
        band_low_ = low, band_ = band;
    }
    // Octave above: the wave made positive (a full-wave rectifier) with its mean taken off, added. Rectified half
    // plain, half softened (about 600 Hz): a square's (8 BITS) size never changes, so plain it would give nothing.
    if (now_.octave > 0.0f) {
        const float add = 1.2f * now_.octave;
        float dc = dc_, lp = oct_lp_;
        for (uint32_t i = 0; i < n; i++) {
            const float x = mono[i];
            lp += 0.08f * (x - lp);
            const float y = 0.5f * x + lp, r = y < 0.0f ? -y : y;
            dc += 0.002f * (r - dc);
            mono[i] = x + add * (r - dc);
        }
        dc_ = dc, oct_lp_ = lp;
    }
    // A harder wave: driven into the soft clip and brought back (never louder), blended in.
    if (now_.hard > 0.0f) {
        // (driven harder, brought back to the level a usual note has: the change is heard on soft sounds too)
        const float h = now_.hard, g = 1.0f + 30.0f * h, back = 0.2f / soft_clip(0.2f * g);
        for (uint32_t i = 0; i < n; i++) {
            const float x = mono[i], y = soft_clip(x * g) * back;
            mono[i] = x + h * (y - x);
        }
    }
    // FM: the sound read back from a tiny delay whose length swings at the note's own frequency: its phase modulated at
    // audio rate, sidebands on the note's harmonics (BRUIT past half way; simon: not a ring modulator's clash).
    fm_now_ = glide(fm_now_, mix.fm);
    if (fm_now_ < 0.002f && mix.fm == 0.0f) fm_now_ = 0.0f;
    if (fm_now_ > 0.0f) {
        const float hz = mix.fm_hz > 20.0f ? mix.fm_hz : 110.0f;
        float depth = (0.3f * kRate / hz) * fm_now_;    // (an index about 2 at full, whatever the note)
        depth = depth < 250.0f ? depth : 250.0f;
        const float step = hz / kRate;
        uint32_t at = fm_at_;
        float ph = fm_phase_;
        for (uint32_t i = 0; i < n; i++) {
            fm_buf_[at] = mono[i];
            const float r = float(at) + float(kFm) - (2.0f + depth * (1.0f + sin_turns(ph)));
            const uint32_t k = uint32_t(int32_t(r));
            const float f = r - float(int32_t(r)), a = fm_buf_[k & (kFm - 1)], b = fm_buf_[(k + 1) & (kFm - 1)];
            mono[i] = a + (b - a) * f;
            ph += step;
            ph -= ph >= 1.0f ? 1.0f : 0.0f;
            at = (at + 1) & (kFm - 1);
        }
        fm_at_ = at, fm_phase_ = ph;
    }
    // A breath of noise, following the sound's own level (no hiss in silence).
    if (now_.noise > 0.0f) {
        const float amount = 0.3f * now_.noise;
        float env = env_, lp = noise_lp_;
        uint32_t seed = seed_;
        for (uint32_t i = 0; i < n; i++) {
            const float x = mono[i], a = x < 0.0f ? -x : x;
            env += (a > env ? 0.05f : 0.0004f) * (a - env);
            seed = seed * 1664525u + 1013904223u;
            lp += 0.5f * (float(int32_t(seed)) * (1.0f / 2147483648.0f) - lp);
            mono[i] = x + amount * env * lp;
        }
        env_ = env, noise_lp_ = lp;
        seed_ = seed;
    }
    // Vibrato (the pitch swinging about 5.5 Hz, up to a quarter of a tone) and chorus (a second copy a hair apart),
    // from a delay that is mixed in with the sound as it is.
    if (now_.vibrato > 0.0f || now_.chorus > 0.0f) {
        const float vib_mix = now_.vibrato * 8.0f > 1.0f ? 1.0f : now_.vibrato * 8.0f, depth_v = 30.0f * now_.vibrato;
        const float cho = now_.chorus, depth_c = 40.0f * now_.chorus;
        const float step_v = 5.5f / kRate, step_c = 0.7f / kRate;
        uint32_t at = at_;
        float pv = vib_phase_, pc = cho_phase_;
        for (uint32_t i = 0; i < n; i++) {
            const float x = mono[i];
            delay_[at] = x;
            const float dv = 300.0f + depth_v * sin_turns(pv), dc = 500.0f + depth_c * sin_turns(pc);
            pv += step_v, pc += step_c;
            pv -= pv >= 1.0f ? 1.0f : 0.0f, pc -= pc >= 1.0f ? 1.0f : 0.0f;
            const float rv = float(at) - dv, rc = float(at) - dc;
            const uint32_t iv = uint32_t(int32_t(rv + float(kDelay))) & (kDelay - 1), ic = uint32_t(int32_t(rc + float(kDelay))) & (kDelay - 1);
            const float fv = rv + float(kDelay) - float(int32_t(rv + float(kDelay))), fc = rc + float(kDelay) - float(int32_t(rc + float(kDelay)));
            const float tv = delay_[iv] + (delay_[(iv + 1) & (kDelay - 1)] - delay_[iv]) * fv;
            const float tc = delay_[ic] + (delay_[(ic + 1) & (kDelay - 1)] - delay_[ic]) * fc;
            const float y = x + vib_mix * (tv - x);
            mono[i] = y + 0.5f * cho * (tc - y);
            at = (at + 1) & (kDelay - 1);
        }
        at_ = at;
        vib_phase_ = pv, cho_phase_ = pc;
    }
}

}  // namespace easydaw
