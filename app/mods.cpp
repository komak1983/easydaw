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
    if (mix.idle() && now_.idle() && fm_now_ == 0.0f) { warm_v_ = warm_f_ = 0; return; }
    const ToneMix was = now_;
    const float fm_was = fm_now_, inv = 1.0f / float(n);
    // The delays (vibrato and chorus, FM) are heard only once they hold the sound (a stale or empty delay faded in
    // clicked): until then their stage runs, writing, at nothing.
    ToneMix to = mix;
    const bool delay_on = mix.vibrato > 0.0f || mix.chorus > 0.0f || was.vibrato != 0.0f || was.chorus != 0.0f;
    if (!delay_on) warm_v_ = 0;
    if (warm_v_ < 400) to.vibrato = to.chorus = 0.0f;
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
    now_.noise = glide(now_.noise, to.noise);
    now_.peak = glide(now_.peak, to.peak);
    now_.hard = glide(now_.hard, to.hard);
    now_.octave = glide(now_.octave, to.octave);
    // (what is nearly gone is gone)
    float *const f[7] = {&now_.tilt, &now_.chorus, &now_.vibrato, &now_.noise, &now_.peak, &now_.hard, &now_.octave};
    const float aim[7] = {to.tilt, to.chorus, to.vibrato, to.noise, to.peak, to.hard, to.octave};
    for (int i = 0; i < 7; i++) if (aim[i] == 0.0f && *f[i] < 0.002f && *f[i] > -0.002f) *f[i] = 0.0f;

    // Tilt: darker (a low-pass about 1.2 kHz mixed in) or brighter (what is above about 1.5 kHz, added).
    if (now_.tilt != 0.0f || was.tilt != 0.0f) {
        // Darker: the low-pass goes down too as it's turned (1.2 kHz to about 80 Hz: a muffled, felt hammer).
        auto dark_of = [](float t) { return t < 0.0f ? -t : 0.0f; };
        const float d0 = dark_of(was.tilt), d1 = dark_of(now_.tilt);
        const float b0 = was.tilt > 0.0f ? was.tilt : 0.0f, b1 = now_.tilt > 0.0f ? now_.tilt : 0.0f;
        float cd = 0.14f * exp2(-4.0f * d0), wet = d0 * 1.5f > 1.0f ? 1.0f : d0 * 1.5f, br = 1.4f * b0;
        const float dcd = (0.14f * exp2(-4.0f * d1) - cd) * inv, dwet = ((d1 * 1.5f > 1.0f ? 1.0f : d1 * 1.5f) - wet) * inv;
        const float dbr = (1.4f * b1 - br) * inv;
        float ld = low_dark_, lb = low_bright_;
        for (uint32_t i = 0; i < n; i++) {
            cd += dcd, wet += dwet, br += dbr;
            const float x = mono[i];
            ld += cd * (x - ld);
            lb += 0.18f * (x - lb);
            mono[i] = x + wet * (ld - x) + br * (x - lb);
        }
        low_dark_ = ld, low_bright_ = lb;
    }
    // VOYELLE: the sound through a voice's two formants, A (800 Hz, 1.2 kHz) to O (400, 800 Hz), blended in.
    if (now_.vowel > 0.0f || was.vowel > 0.0f) {
        const float v0 = was.vowel, v1 = now_.vowel, q = 0.18f;
        float v = v0, f1 = 6.2831853f * (800.0f - 400.0f * v0) / kRate, f2 = 6.2831853f * (1200.0f - 400.0f * v0) / kRate;
        const float dv = (v1 - v0) * inv, df1 = (6.2831853f * (800.0f - 400.0f * v1) / kRate - f1) * inv,
                    df2 = (6.2831853f * (1200.0f - 400.0f * v1) / kRate - f2) * inv;
        float l1 = f1_low_, b1 = f1_band_, l2 = f2_low_, b2 = f2_band_;
        for (uint32_t i = 0; i < n; i++) {
            v += dv, f1 += df1, f2 += df2;
            const float x = mono[i];
            l1 += f1 * b1;
            b1 += f1 * (x - l1 - q * b1);
            l2 += f2 * b2;
            b2 += f2 * (x - l2 - q * b2);
            const float formants = 2.2f * q * b1 + 1.5f * q * b2;
            mono[i] = x + v * (formants - 0.6f * x);
        }
        const bool ok = l1 - l1 == 0.0f && b1 - b1 == 0.0f && l2 - l2 == 0.0f && b2 - b2 == 0.0f;
        f1_low_ = ok ? l1 : 0.0f, f1_band_ = ok ? b1 : 0.0f, f2_low_ = ok ? l2 : 0.0f, f2_band_ = ok ? b2 : 0.0f;
    }
    // A resonant peak (about 1.2 kHz), added.
    if (now_.peak > 0.0f || was.peak > 0.0f) {
        const float q = 0.25f, f1 = 0.157f;
        float add = 0.75f * was.peak;
        const float dadd = (0.75f * now_.peak - add) * inv;
        float low = band_low_, band = band_;
        for (uint32_t i = 0; i < n; i++) {
            add += dadd;
            const float x = mono[i];
            low += f1 * band;
            const float high = x - low - q * band;
            band += f1 * high;
            mono[i] = x + add * band;
        }
        band_low_ = low, band_ = band;
    }
    // Octave above: the wave made positive (a full-wave rectifier) with its mean taken off, added. Rectified half
    // plain, half softened (about 600 Hz): a square's (8 BITS) size never changes, so plain it would give nothing.
    if (now_.octave > 0.0f || was.octave > 0.0f) {
        float add = 1.2f * was.octave;
        const float dadd = (1.2f * now_.octave - add) * inv;
        float dc = dc_, lp = oct_lp_;
        for (uint32_t i = 0; i < n; i++) {
            add += dadd;
            const float x = mono[i];
            lp += 0.08f * (x - lp);
            const float y = 0.5f * x + lp, r = y < 0.0f ? -y : y;
            dc += 0.002f * (r - dc);
            mono[i] = x + add * (r - dc);
        }
        dc_ = dc, oct_lp_ = lp;
    }
    // A harder wave: driven into the soft clip and brought back (never louder), blended in.
    if (now_.hard > 0.0f || was.hard > 0.0f) {
        // (driven harder, brought back to the level a usual note has: the change is heard on soft sounds too)
        const float g1 = 1.0f + 30.0f * now_.hard, back1 = 0.2f / soft_clip(0.2f * g1);
        float h = was.hard, g = 1.0f + 30.0f * h, back = 0.2f / soft_clip(0.2f * g);
        const float dh = (now_.hard - h) * inv, dg = (g1 - g) * inv, dback = (back1 - back) * inv;
        for (uint32_t i = 0; i < n; i++) {
            h += dh, g += dg, back += dback;
            const float x = mono[i], y = soft_clip(x * g) * back;
            mono[i] = x + h * (y - x);
        }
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
        uint32_t at = fm_at_;
        float ph = fm_phase_;
        for (uint32_t i = 0; i < n; i++) {
            depth += ddepth, mixed += dmixed;
            const float x = mono[i];
            fm_buf_[at] = x;
            const float r = float(at) + float(kFm) - (2.0f + depth * (1.0f + sin_turns(ph)));
            const uint32_t k = uint32_t(int32_t(r));
            const float f = r - float(int32_t(r)), a = fm_buf_[k & (kFm - 1)], b = fm_buf_[(k + 1) & (kFm - 1)];
            mono[i] = x + mixed * (a + (b - a) * f - x);
            ph += step;
            ph -= ph >= 1.0f ? 1.0f : 0.0f;
            at = (at + 1) & (kFm - 1);
        }
        fm_at_ = at, fm_phase_ = ph;
        warm_f_ += n;
    }
    // A breath of noise, following the sound's own level (no hiss in silence).
    if (now_.noise > 0.0f || was.noise > 0.0f) {
        float amount = 0.3f * was.noise;
        const float damount = (0.3f * now_.noise - amount) * inv;
        float env = env_, lp = noise_lp_;
        uint32_t seed = seed_;
        for (uint32_t i = 0; i < n; i++) {
            amount += damount;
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
    if (delay_on) {
        auto vmix = [](float v) { return v * 8.0f > 1.0f ? 1.0f : v * 8.0f; };
        float vib_mix = vmix(was.vibrato), depth_v = 30.0f * was.vibrato, cho = was.chorus, depth_c = 40.0f * was.chorus;
        const float dvm = (vmix(now_.vibrato) - vib_mix) * inv, ddv = (30.0f * now_.vibrato - depth_v) * inv;
        const float dcho = (now_.chorus - cho) * inv, ddc = (40.0f * now_.chorus - depth_c) * inv;
        const float step_v = 5.5f / kRate, step_c = 0.7f / kRate;
        uint32_t at = at_;
        float pv = vib_phase_, pc = cho_phase_;
        for (uint32_t i = 0; i < n; i++) {
            vib_mix += dvm, depth_v += ddv, cho += dcho, depth_c += ddc;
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
        warm_v_ += n;
    }
    const float last = mono[n ? n - 1 : 0];
    if (!(last - last == 0.0f)) *this = ToneMods();   // (the safety: a sound gone wrong starts again from silence)
}

}  // namespace easydaw
