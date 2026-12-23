#include "master.hpp"
#include "block.hpp"
#include "loops.h"
#include "lift.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {
constexpr float kRate = float(ENAGA_SAMPLE_RATE);
}

// The last stage: never above kCeiling. A loud peak turns the sound down at once, which comes back up over about a
// quarter of a second. Below the ceiling, the sound is untouched.
void Limiter::process(float *left, float *right, uint32_t frames) {
    constexpr uint32_t mask = kLook - 1;
    static_assert((kLook & mask) == 0, "kLook: a power of two");
    const uint32_t at = at_;
    const float block_peak = easydaw_peak2(left, right, frames);   // the loudest of the block (loops.ti.c, as below)
    if (block_peak > 1.0f) overs_ = overs_ + 1;     // (over 0 dB: it would have clipped)
    if (watch_) {                                   // (GLOBAL's bar, left and right)
        const float l = easydaw_peak2(left, left, frames), r = easydaw_peak2(right, right, frames);
        if (l > peak_l_) peak_l_ = l;
        if (r > peak_r_) peak_r_ = r;
    }
    if (gain_ >= 1.0f && hold_ <= kCeiling && block_peak <= kCeiling) {   // nothing to do: only late
        easydaw_late2(left, right, frames, delay_l_, delay_r_, at, mask);
        at_ = (at + frames) & mask;
        hold_ = 0.0f, hold_left_ = 0;
        return;
    }
    float state[2] = {hold_, gain_};
    easydaw_limit(left, right, frames, delay_l_, delay_r_, at, mask, state, &hold_left_, kCeiling, kAttack, kRelease);
    hold_ = state[0], gain_ = state[1], at_ = (at + frames) & mask;
    if (hold_ <= kCeiling && gain_ > 0.9999f) gain_ = 1.0f;   // back up: the quick way again
}

void Color::process(float *left, float *right, uint32_t frames, int vowel, int radio, int vinyl, int ring, int ring_tone) {
    using namespace enaga::dsp;
    float *side[2] = {left, right};
    const float inv = 1.0f / float(frames ? frames : 1);
    // (Every amount glides from the last block's to this one's, sample by sample: an automation's or a knob's step
    // clicked; turned on or off, it fades in or out over a few blocks.)
    const float mix_was = vowel_mix_;
    vowel_mix_ += ((vowel > 0 ? 1.0f : 0.0f) - vowel_mix_) * eased(0.3f, frames);
    if (vowel == 0 && vowel_mix_ < 0.002f) vowel_mix_ = 0.0f;
    if (vowel_mix_ > 0.0f || mix_was > 0.0f) {
        // A E I O U (and back to A), their first two formants; between two, both glide.
        static const float kF1[6] = {730, 530, 270, 570, 300, 730}, kF2[6] = {1090, 1840, 2290, 840, 870, 1090};
        const float at = float((vowel > 0 ? vowel : 1) - 1) * (5.0f / 126.0f);
        int i = int(at);
        i = i > 4 ? 4 : i;
        const float t = at - float(i);
        float g1 = 6.2831853f * (kF1[i] + t * (kF1[i + 1] - kF1[i])) / kRate;
        float g2 = 6.2831853f * (kF2[i] + t * (kF2[i + 1] - kF2[i])) / kRate;
        if (vowel == 0) g1 = g1_, g2 = g2_;             // (fading out: where it was)
        const float g1_from = mix_was > 0.0f ? g1_ : g1, g2_from = mix_was > 0.0f ? g2_ : g2;
        g1_ = g1, g2_ = g2;
        // Resonant (damping 0.18): it talks (loops.ti.c).
        const float glide[6] = {g1_from, g2_from, 0.85f * mix_was, (g1 - g1_from) * inv, (g2 - g2_from) * inv,
                                (0.85f * vowel_mix_ - 0.85f * mix_was) * inv};
        for (int s = 0; s < 2; s++) {
            float st[4] = {f1_[s][0], f1_[s][1], f2_[s][0], f2_[s][1]};
            easydaw_talk(side[s], frames, st, glide);
            f1_[s][0] = st[0], f1_[s][1] = st[1], f2_[s][0] = st[2], f2_[s][1] = st[3];
        }
    } else {
        f1_[0][0] = f1_[0][1] = f1_[1][0] = f1_[1][1] = f2_[0][0] = f2_[0][1] = f2_[1][0] = f2_[1][1] = 0.0f;
    }
    const float radio_was = radio_;
    radio_ = float(radio) * (1.0f / 127.0f);
    if (radio_ > 0.0f || radio_was > 0.0f) {            // 400 Hz to 2.5 kHz, a little more pinched as it turns
        for (int s = 0; s < 2; s++) {                   // the highs gone, then the lows (loops.ti.c)
            float st[2] = {rlow_[s], rhigh_[s]};
            easydaw_radio(side[s], frames, st, radio_was, (radio_ - radio_was) * inv);
            rlow_[s] = st[0], rhigh_[s] = st[1];
        }
    }
    const float vinyl_was = vinyl_;
    vinyl_ = float(vinyl) * (1.0f / 127.0f);
    if (vinyl_ > 0.0f || vinyl_was > 0.0f) {            // a quiet hiss and rare crackles, the same on both sides
        float st[2] = {vlow_[0], crackle_};             // crackles: about 6 a second at full (loops.ti.c)
        easydaw_vinyl(left, right, frames, st, &seed_, vinyl_was, (vinyl_ - vinyl_was) * inv, 0.00012f * vinyl_);
        vlow_[0] = st[0], crackle_ = st[1];
    }
    if (ring > 0) {                                     // ROBOT: the mix times a sine, 30 to 600 Hz
        const float a = float(ring) * (1.0f / 127.0f);
        const float w = 6.2831853f * 30.0f * exp2(4.3f * a + float(ring_tone) * (1.5f / 64.0f)) / kRate, c = 1.0f - 0.5f * w * w, sn = w;
        const float wet = 0.4f + 0.6f * a, dry = 1.0f - wet;
        float st[2] = {re_, im_};
        easydaw_ring(left, right, frames, st, c, sn, dry, wet);   // (loops.ti.c)
        const float re = st[0], im = st[1];
        const float m = re * re + im * im;              // kept on the circle
        const float k = 1.5f - 0.5f * m;
        re_ = re * k, im_ = im * k;
    }
}

// SATURATION's knob turned: the block through the last one's curve, at its gain, fading out (this block's fades in: a throw
// clicked). Out of process(), which stays small in the cache: only while the knob moves.
__attribute__((noinline)) void Mastering::sat_before(const float *left, const float *right, const float *low_l, const float *low_r,
                                                     uint32_t m, float kept) {
    float unused[2] = {0.0f, 0.0f};
    for (int s = 0; s < 2; s++) {
        float *const old = sat_old_[s];
        copy_sound(old, s ? right : left, m);
        if (sat_gain_ >= 0.0f) easydaw_saturate_tube(old, m, sat_drive_, sat_bias_, sat_clean_, unused);
        enaga_mix(old, s ? low_r : low_l, int(m), kept * sat_drive_);
    }
    const float was = sat_gain_ >= 0.0f ? sat_gain_ : 1.0f;   // (coming in: the sound as it was)
    easydaw_ramp2(sat_old_[0], sat_old_[1], m, was, -was / float(m));
}

void Mastering::process(float *left, float *right, uint32_t frames, int low, int high, int comp, int limit) {
    using namespace enaga::dsp;
    // SATURATION (the old LIMITEUR), first (simon: the compressor last, just before the limiter): its own gain (below),
    // into a tape-like curve (u - 4/27 u^3, flat past 1.5: gritty when pushed); then brought back to
    // the level that came in (the average heard, measured on both sides), never above it: never louder (a child,
    // with headphones). At 0, nothing.
    limit_now_ += (float(limit) - limit_now_) * eased(0.2f, frames);   // (glided over a few blocks: a recorded step never jumps)
    if (limit == 0 && limit_now_ < 0.05f) limit_now_ = 0.0f;
    if (limit_now_ > 0.0f) {
        // Heard from the first notches, evenly to the top (simon: nothing until half way, then it crushed): x2.1 at a quarter,
        // x4 half way, x7.5 at three quarters, x13 at the top; the curve off its centre as it drives, and a fifth of the
        // sound past it (easydaw_saturate_tube): the grain first, the hits less flattened.
        const float x = limit_now_ * (1.0f / 127.0f), drive = exp2(3.7f * x * (1.2f - 0.2f * x));
        const float bias = 0.75f * x * (1.5f - 0.5f * x), clean = 0.2f * x;
        const bool moving = enaga_abs(drive - sat_drive_) > 0.001f * drive;   // (the knob turned, or its step recorded)
        // The lows (under about 120 Hz) mostly kept out of it (simon: it saturated at once on the bass): 70 % of them
        // taken off before the curve and given back after, clean.
        constexpr float kSatLowG = 0.0156f, kSatLowKept = 0.7f;   // (1 - e^(-2 pi 120 / 48000))
        float lows[2][kRenderFrames];
        const uint32_t m = frames <= kRenderFrames ? frames : 0;   // (a block at most: always, from mix)
        for (int s = 0; s < 2 && m > 0; s++) {
            enaga_one_pole p = {sat_low_[s]};
            easydaw_one_pole_to(s ? right : left, lows[s], m, &p.y, kSatLowG);
            sat_low_[s] = p.y - p.y == 0.0f ? p.y : 0.0f;
            enaga_mix(s ? right : left, lows[s], int(m), -kSatLowKept);
        }
        if (moving && m > 0) sat_before(left, right, lows[0], lows[1], m, kSatLowKept);
        float sums[2] = {0.0f, 0.0f};
        easydaw_saturate_tube(left, frames, drive, bias, clean, sums);   // (loops.ti.c)
        easydaw_saturate_tube(right, frames, drive, bias, clean, sums);
        if (m > 0) {                                   // (given back at the curve's own gain for a soft sound: the level below
            enaga_mix(left, lows[0], int(m), kSatLowKept * drive);   // brings both back together)
            enaga_mix(right, lows[1], int(m), kSatLowKept * drive);
        }
        const float in = sums[0], out = sums[1];
        const float off = limit_now_ - float(limit), quick = off > 2.0f || off < -2.0f ? 1.0f : eased(0.15f, frames);   // (still gliding: its level follows at once)
        sat_in_ += quick * (in - sat_in_);                    // about 20 ms, block by block
        sat_out_ += quick * (out - sat_out_);
        float want = sat_out_ > 1e-6f ? sat_in_ / sat_out_ : 1.0f / drive;
        want = want > 1.0f ? 1.0f : want;
        // The same average, squarer, sounds louder (simon: it boosted): a little under it at the top (-2.3 dB; half way
        // it was 2 dB down, and hid what it did).
        want *= 1.0f / (1.0f + 0.3f * x * x);
        const float from = moving && m > 0 ? 0.0f : sat_gain_ < 0.0f ? want : sat_gain_;
        easydaw_ramp2(left, right, frames, from, (want - from) / float(frames ? frames : 1));
        if (moving && m > 0) enaga_mix(left, sat_old_[0], int(m), 1.0f), enaga_mix(right, sat_old_[1], int(m), 1.0f);
        sat_gain_ = want, sat_drive_ = drive, sat_bias_ = bias, sat_clean_ = clean;
    } else {
        sat_in_ = sat_out_ = 0.0f;
        sat_gain_ = -1.0f, sat_drive_ = 1.0f;
    }
    // Always: a gentle low cut (6 dB an octave, about 60 Hz), so the deepest lows don't swell the mix.
    for (int s = 0; s < 2; s++) {                      // (Enaga's one-pole, block by block, taken off the sound)
        float *x = s ? right : left;
        enaga_one_pole p = {cut_[s]};
        float lows[kRenderFrames];
        for (uint32_t done = 0; done < frames; done += kRenderFrames) {
            const int n = int(frames - done < kRenderFrames ? frames - done : kRenderFrames);
            easydaw_one_pole_to(x + done, lows, uint32_t(n), &p.y, kCutG);
            enaga_mix(x + done, lows, n, -1.0f);
        }
        cut_[s] = p.y;
    }
    const float gl = exp2(float(low) * (1.0f / 6.02f)) - 1.0f, gh = exp2(float(high) * (1.0f / 6.02f)) - 1.0f;
    if (low != 0 || high != 0 || gl_ != 0.0f || gh_ != 0.0f) {   // (GRAVE and AIGU glide across the block: a dB step clicked)
        constexpr float kLowG = 0.0322f, kHighG = 0.279f;   // 250 Hz and 2.5 kHz, as the tracks'
        float *side[2] = {left, right};
        const float inv = 1.0f / float(frames ? frames : 1), dl = (gl - gl_) * inv, dh = (gh - gh_) * inv;
        for (int s = 0; s < 2; s++) {
            float st[4] = {gl_, gh_, low_[s], high_[s]};
            easydaw_eq(side[s], frames, st, dl, dh, kLowG, kHighG);   // (loops.ti.c, as the tracks')
            low_[s] = st[2], high_[s] = st[3];
        }
        gl_ = gl, gh_ = gh;
    } else {
        low_[0] = low_[1] = high_[0] = high_[1] = 0.0f;
    }
    // COMPRESSEUR, last before the limiter (simon), after GRAVE and AIGU (they make room for it): Enaga's compressor
    // (feed-forward, soft knee, in dB). The amount glides to the knob (a block at a time), so the threshold and makeup
    // never step. Past half way it lets go faster (150 ms to 20 ms): it pumps.
    if (comp > 0 || comp_now_ > 0.0f) {
        const float want = float(comp);
        const float step = frames > kHalfFrames ? 2.0f : 1.0f;   // (a notch every 64 frames: the threshold and makeup in steps too small to hear)
        comp_now_ += want > comp_now_ ? (want - comp_now_ < step ? want - comp_now_ : step)
                                      : (comp_now_ - want < step ? want - comp_now_ : -step);
        const float a = comp_now_ * (1.0f / 127.0f);
        const float ratio = 1.0f + 5.0f * a, slope = 1.0f - 1.0f / ratio;
        const float rel = comp_now_ > 64.0f ? 0.00014f + (comp_now_ - 64.0f) * (0.00086f / 63.0f) : 0.00014f;
        comp_.set(-30.0f * a, ratio, 0.005f, 1.0f / (rel * 48000.0f), 6.0f, 0.0f);
        comp_.process(left, right, int(frames));
        {   // its makeup ramped across the block (set in the compressor, it stepped each block)
            const float makeup = exp2(8.0f * a * slope * (1.0f / 6.02f)),   // (+6.7 dB at most; was +15: simon, it boosted too much)
                         inv = 1.0f / float(frames ? frames : 1), dm = (makeup - makeup_) * inv;
            easydaw_ramp2(left, right, frames, makeup_, dm);
            makeup_ = makeup;
        }
        const float g = comp_now_ > 64.0f ? (comp_now_ - 64.0f) * (1.0f / 63.0f) : 0.0f;   // past half way, grain too: a tube's warm drive, up to x3.5
        const float drive = 1.0f + 2.5f * g, back = 1.0f / (1.0f + 1.2f * g);
        if (g > 0.0f || drive_ > 1.0f) {
            const float inv = 1.0f / float(frames ? frames : 1), dd = (drive - drive_) * inv, db = (back - back_) * inv;
            easydaw_drive(left, frames, drive_, dd, back_, db);
            easydaw_drive(right, frames, drive_, dd, back_, db);
        }
        drive_ = drive, back_ = back;
        if (comp == 0 && comp_now_ <= 0.0f) comp_.reset();
    }
}

void MasterFx::process(float *left, float *right, uint32_t frames, int filter, int crush) {
    using namespace enaga::dsp;
    // TRITURE: driven, fewer samples (held), fewer steps.
    crush_now_ += (float(crush) - crush_now_) * eased(0.2f, frames);   // (glided over a few blocks: a recorded step never jumps)
    if (crush == 0 && crush_now_ < 0.05f) crush_now_ = 0.0f;
    if (crush_now_ > 0.0f) {
        const float c = crush_now_ * (1.0f / 127.0f), drive = 1.0f + 4.0f * c, makeup = 1.0f / (1.0f + 0.8f * c);
        const int hold = 1 + int(c * c * 12.0f);
        const float steps = exp2(10.0f - 7.0f * c), back = makeup / steps;
        // What the held samples can't carry is taken off first, gently (simon: a voice's breath came out): a microphone's hiss, all
        // in the top, folded down to 1-8 kHz, 10 dB up against the voice half way. Two one-poles in the loop, coming down with
        // the hold; low on the knob they let all through.
        const float soft = exp2(-5.0f / (0.5f + 12.0f * c * c));
        if (crush_in_ == 0.0f) held_[2] = held_[4] = left[0], held_[3] = held_[5] = right[0];   // (coming in: from the sound as it is)
        int32_t count = hold_count_;
        float sums[2];
        easydaw_triture(left, right, frames, held_, &count, hold, drive, steps, back, soft, sums);   // (loops.ti.c)
        hold_count_ = count;
        for (int k = 2; k < 6; k++) if (!(held_[k] - held_[k] == 0.0f)) held_[k] = 0.0f;
        const float in = sums[0], out = sums[1];
        // Driven, it came out louder than it went in (simon: it saturated and ran away): brought back, never above.
        crush_in_ += eased(0.15f, frames) * (in - crush_in_), crush_out_ += eased(0.15f, frames) * (out - crush_out_);
        float want = crush_out_ > 1e-6f ? crush_in_ / crush_out_ : 1.0f;
        want = want > 1.0f ? 1.0f : want;
        want *= 1.0f / (1.0f + 0.5f * c);              // (denser sounds louder, simon: a little under, -3.5 dB at 127)
        const float step = (want - crush_gain_) / float(frames ? frames : 1);
        easydaw_ramp2(left, right, frames, crush_gain_, step);
        crush_gain_ = want;
    } else {
        crush_in_ = crush_out_ = 0.0f, crush_gain_ = 1.0f;
    }
    // FILTRE: below 0 a low-pass coming down to about 100 Hz, above 0 a high-pass going up to about 7 kHz.
    // Its coefficients glide from the last block's across this one (an automation's step in the cutoff clicked).
    filter_ += (float(filter) - filter_) * eased(0.25f, frames);        // (a jump across the knob, low-pass to high-pass, glided over a few blocks)
    if (filter == 0 && filter_ < 0.05f && filter_ > -0.05f) filter_ = 0.0f;
    const bool fresh = a_[0] < 0.0f, leaving = filter_ == 0.0f && !fresh;   // (its first block and one after its last: faded from and to the mix)
    if (filter_ != 0.0f || leaving) {
        const bool low = leaving ? lp_ > 0.5f : filter_ < 0.0f;
        float dry[2][kRenderFrames];
        const bool fade = (fresh || leaving) && frames <= kRenderFrames;
        if (fade) copy_sound(dry[0], left, frames), copy_sound(dry[1], right, frames);
        const float amount = (low ? -filter_ : filter_) * (1.0f / 64.0f);
        const float hz = low ? 18000.0f * exp2(-7.5f * amount) : 30.0f * exp2(7.8f * amount);
        const float g = tan_pi(clamp(hz, 20.0f, 18000.0f) / kRate), k = 2.0f - 2.0f * 0.35f;
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        float *side[2] = {left, right};
        const float lp = low ? 1.0f : 0.0f;
        const float f1 = fresh ? a1 : a_[0], f2 = fresh ? a2 : a_[1], f3 = fresh ? a3 : a_[2], fl = fresh ? lp : lp_;
        const float inv = 1.0f / float(frames ? frames : 1), d1 = (a1 - f1) * inv, d2 = (a2 - f2) * inv, d3 = (a3 - f3) * inv, dl = (lp - fl) * inv;
        a_[0] = a1, a_[1] = a2, a_[2] = a3, lp_ = lp;
        const float glide[8] = {f1, f2, f3, fl, d1, d2, d3, dl};
        for (int s = 0; s < 2; s++) {
            float st[2] = {ic1_[s], ic2_[s]};
            easydaw_svf(side[s], frames, st, glide, k);   // (loops.ti.c)
            ic1_[s] = st[0], ic2_[s] = st[1];
            if (fade) cross_in(side[s], dry[s], frames, fresh);
        }
    }
    if (filter_ == 0.0f) {
        ic1_[0] = ic1_[1] = ic2_[0] = ic2_[1] = 0.0f;
        a_[0] = -1.0f;
    }
}

bool WideEcho::init() {
    mid_ = new float[kLine];
    side_ = new float[kLine];
    if (!mid_ || !side_) return false;
    for (uint32_t i = 0; i < kLine; i++) mid_[i] = side_[i] = 0.0f;
    return true;
}

void WideEcho::process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames) {
    for (; frames > kRenderFrames; frames -= kRenderFrames, in_l += kRenderFrames, in_r += kRenderFrames,
         out_l += kRenderFrames, out_r += kRenderFrames)
        process(in_l, in_r, out_l, out_r, kRenderFrames);
    const uint32_t h = frames / 2;
    if (h == 0) return;
    if (now_ < 0.0f) now_ = want_;
    // A new time glides there over about a quarter second (a tape's pitch bend, no click).
    float to = now_ + (want_ - now_) * (float(h) * (1.0f / 6000.0f) < 1.0f ? float(h) * (1.0f / 6000.0f) : 1.0f);
    to = to < 32.0f ? 32.0f : to > float(kLine - 4) ? float(kLine - 4) : to;
    float dl[kRenderFrames / 2], dr[kRenderFrames / 2], wl[kRenderFrames / 2] = {}, wr[kRenderFrames / 2] = {};
    easydaw_halve(dl, in_l, h);
    easydaw_halve(dr, in_r, h);
    // feedback 0.45, the side x -1.8 each repeat (ping-pong, wider), seeded by 0.25 of the mid; darker each time
    static const float k[5] = {0.45f, 1.8f, 0.25f, 0.75f, 0.85f};
    at_ = easydaw_wide_echo(dl, dr, wl, wr, h, mid_, side_, kLine - 1, at_, now_, (to - now_) / float(h), st_, k);
    now_ = to;
    if (!(st_[0] - st_[0] == 0.0f && st_[1] - st_[1] == 0.0f)) {   // (the safety: never stuck)
        st_[0] = st_[1] = 0.0f;
        for (uint32_t i = 0; i < kLine; i++) mid_[i] = side_[i] = 0.0f;
        return;
    }
    float was[2] = {was_l_, was_r_};                  // each new sample, and halfway from the one before
    easydaw_up2_add(out_l, out_r, wl, wr, h, was);
    was_l_ = was[0], was_r_ = was[1];
}

void SafetyCut::process(float *left, float *right, uint32_t frames) {
    if (!set_) {
        enaga_biquad_design(&c1_, ENAGA_BIQUAD_HIGH_PASS, 20.0f, 0.5412f, 0.0f, float(ENAGA_SAMPLE_RATE));
        enaga_biquad_design(&c2_, ENAGA_BIQUAD_HIGH_PASS, 20.0f, 1.3066f, 0.0f, float(ENAGA_SAMPLE_RATE));
        set_ = true;
    }
    enaga_biquad_cascade(&l1_, &c1_, &l2_, &c2_, left, left, int(frames));
    enaga_biquad_cascade(&r1_, &c1_, &r2_, &c2_, right, right, int(frames));
}

bool Blur::init() {
    // (the lines as long in time as at 48 kHz: half as many samples)
    static constexpr uint32_t kSizes[kStages] = {563, 977, 1427, 2011};
    Side &s = side_;
    for (int k = 0; k < kStages; k++) {
        s.size[k] = kSizes[k];
        s.line[k] = new float[s.size[k]];
        if (!s.line[k]) return false;
        for (uint32_t i = 0; i < s.size[k]; i++) s.line[k][i] = 0.0f;
    }
    s.tail_size = 3001;
    s.tail = new float[s.tail_size];
    if (!s.tail) return false;
    for (uint32_t i = 0; i < s.tail_size; i++) s.tail[i] = 0.0f;
    return true;
}

// A block at a time: the tail read ahead (it is longer than a block, so nothing read is written before), the
// darkening in a first loop (its recurrence), then each all-pass over the block (a line is longer than a block, so the
// samples of one pass never meet), split only where the line wraps (loops.ti.c).

void Blur::process(Side &s, const float *in, float *out, uint32_t frames) {
    float v[kRenderFrames];
    const uint32_t ta = s.tail_at, first = s.tail_size - ta < frames ? s.tail_size - ta : frames;
    for (uint32_t i = 0; i < first; i++) v[i] = s.tail[ta + i];
    for (uint32_t i = first; i < frames; i++) v[i] = s.tail[i - first];
    s.low = easydaw_blur_dark(v, in, frames, s.low);
    for (int k = 0; k < kStages; k++) {
        const uint32_t at = s.at[k], size = s.size[k], part = size - at < frames ? size - at : frames;
        easydaw_blur_pass(s.line[k] + at, v, part);
        if (part < frames) easydaw_blur_pass(s.line[k], v + part, frames - part);
        s.at[k] = at + frames >= size ? at + frames - size : at + frames;
    }
    for (uint32_t i = 0; i < first; i++) s.tail[ta + i] = v[i];
    for (uint32_t i = first; i < frames; i++) s.tail[i - first] = v[i];
    s.tail_at = ta + frames >= s.tail_size ? ta + frames - s.tail_size : ta + frames;
    enaga_mix(out, v, int(frames), 0.7f);
}

void HalfReverb::process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames, float wet) {
    for (; frames > kRenderFrames; frames -= kRenderFrames, in_l += kRenderFrames, in_r += kRenderFrames,
         out_l += kRenderFrames, out_r += kRenderFrames)
        process(in_l, in_r, out_l, out_r, kRenderFrames, wet);
    const uint32_t half = frames / 2;
    if (half == 0) return;
    float dl[kRenderFrames / 2], dr[kRenderFrames / 2], wl[kRenderFrames / 2] = {}, wr[kRenderFrames / 2] = {};
    easydaw_halve(dl, in_l, half);
    easydaw_halve(dr, in_r, half);
    reverb_.process(dl, dr, wl, wr, int(half), wet);
    float was[2] = {was_l_, was_r_};                  // each new sample, and halfway from the one before
    easydaw_up2_add(out_l, out_r, wl, wr, half, was);
    was_l_ = was[0], was_r_ = was[1];
}

bool Dub::init() {
    delay_.init(2.1f, kRate);
    tape_.init(kRate);
    tape_.set(8.0f, 0.7f, 0.35f, 6000.0f);
    return true;
}

// Enaga's tape (enaga_tape_process, the same line, curve, high cut and hiss; its fields as Enaga 1.0.0 has them) for less:
// one side only on a mono track (Enaga's always does two: half its work, seven times a block), and the wander, a 0.6 Hz
// and a 6.3 Hz sine, worked out every 32 frames and straight in between (within a thousandth of a frame).
void play_tape(enaga_tape &t, const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t n) {
    while (n > 64 && t.centre - t.wow - t.flutter < float(n) + 1.0f) {   // (it reads all, then writes: never past what is written)
        play_tape(t, in_l, in_r, out_l, out_r, 64);
        in_l += 64, out_l += 64, n -= 64;
        if (in_r) in_r += 64, out_r += 64;
    }
    const auto wander = [&t](uint32_t i) {
        return t.centre + t.wow * enaga::dsp::sin_turns(float(t.wow_phase + i * t.wow_step) * (1.0f / 4294967296.0f))
               + t.flutter * enaga::dsp::sin_turns(float(t.flutter_phase + i * t.flutter_step) * (1.0f / 4294967296.0f));
    };
    for (int side = 0; side < (in_r ? 2 : 1); side++) {
        enaga_delay_line &line = side ? t.right : t.left;
        float *const out = side ? out_r : out_l;
        float from = wander(0);
        for (uint32_t at = 0; at < n; at += 32) {
            const uint32_t m = n - at < 32 ? n - at : 32;
            const float to = wander(at + m);
            easydaw_tape_read(line.buffer, line.mask, line.write + at, out + at, m, from, (to - from) / float(m));
            from = to;
        }
        easydaw_tape_write(line.buffer, line.mask, line.write, side ? in_r : in_l, n, t.drive, t.makeup);
        line.write = (line.write + n) & line.mask;
        easydaw_one_pole(out, n, side ? &t.cut_r.y : &t.cut_l.y, t.tone);
    }
    if (t.hiss > 0.0f) t.noise = easydaw_tape_hiss(out_l, in_r ? out_r : nullptr, n, t.noise, t.hiss);
    t.wow_phase += n * t.wow_step, t.flutter_phase += n * t.flutter_step;
}

void Dub::process(float *left, float *right, uint32_t frames, int choice, float beat) {
    choice = choice < 0 ? 0 : choice > 127 ? 127 : choice;
    if (choice != choice_) {                             // turned (or a recorded turn): awake, from now
        if (choice_ >= 0 && choice > 0) since_ = 0, awake_ = true;
        if (choice > 0) steps_ = steps_of(choice);
        choice_ = choice;
    }
    using namespace enaga::dsp;
    // Played: sent at half for a beat after the last turn, then less over a beat; the repeats nearly endless for that
    // beat, then shorter and shorter over a bar and a half until none (simon). Turned to 0: nothing more goes in.
    const float t = float(since_) * (1.0f / kRate), b = beat > 0.05f ? beat : 0.05f;
    const float send_to = choice_ == 0 ? 0.0f : t < b ? 0.5f : t < 2.0f * b ? 0.5f * (2.0f - t / b) : 0.0f;
    const float feedback = t < b ? 0.95f : t < 7.0f * b ? 0.95f * (1.0f - (t - b) / (6.0f * b)) : 0.0f;   // (a bar and a half: simon)
    if (awake_) {
        tail_ = 3u * uint32_t(kRate);                    // (after: the last repeats, through the tape)
        since_ = since_ < 0x40000000u ? since_ + frames : since_;
        awake_ = t < 7.0f * b;
    } else if (tail_ == 0) {
        dub_ = 0.0f;
        return;
    } else {
        tail_ = tail_ > frames ? tail_ - frames : 0;
    }
    const float from = dub_;
    dub_ += (send_to - dub_) * eased(0.2f, frames);                     // (the send glided: no step)
    if (send_to == 0.0f && dub_ < 0.002f) dub_ = 0.0f;
    // The time in steps at the tempo; the delay glides there by itself: that is the cassette.
    delay_.set(clamp(0.25f * steps_ * beat, 0.02f, 2.05f), awake_ ? feedback : 0.0f, 0.45f, false);
    // What goes into the echo without its lows (12 dB an octave under about 180 Hz, simon: a big echo on the bass is
    // only mud); every repeat comes from it, so none brings them back.
    float send_l[kRenderFrames], send_r[kRenderFrames];
    constexpr float kCut = 0.0233f;                      // (1 - e^(-2 pi 180 / 48000))
    const float *const in[2] = {left, right};
    float *const send[2] = {send_l, send_r};
    for (int c = 0; c < 2; c++) {
        const float *const x = in[c];
        float *const y = send[c];
        easydaw_low_cut(y, x, frames, low_[c], kCut);   // (loops.ti.c)
    }
    float wet_l[kRenderFrames] = {}, wet_r[kRenderFrames] = {};
    const float step = (dub_ - from) / float(frames ? frames : 1);
    for (int c = 0; c < 2; c++) {                        // (the send's amount, gliding across the block)
        float g = from, *const y = send[c];
        for (uint32_t i = 0; i < frames; i++) g += step, y[i] *= g;
    }
    delay_.process(send_l, send_r, wet_l, wet_r, int(frames), 0.9f);
    play_tape(*tape_.state(), wet_l, wet_r, send_l, send_r, frames);
    enaga_add(left, send_l, int(frames));
    enaga_add(right, send_r, int(frames));
}

// PEIGNE (simon): full at 80 of 127 (it took the whole knob); past it, the lows (under about 250 Hz) of the mix
// as it was come back in, all of them at 127, so the comb rings over a bass that stays.
void Comb::process(float *left, float *right, uint32_t frames, int amount, float hz) {
    using namespace enaga::dsp;
    // The whole course for the comb (simon: it is far better from 300-400 Hz up): the lows under about 350 Hz (12 dB an
    // octave) always the mix's own, given back clean, so it can be turned up hard with the bass and drums still there.
    // The knob glided over ~15 ms (simon: it jumped from one value to the next, a small click each).
    const float knob = clamp(float(amount) * (1.0f / 127.0f), 0.0f, 1.0f);
    float target = wet_ + (knob - wet_) * eased(0.1f, frames);
    if (knob <= 0.0f && target < 0.002f) target = 0.0f;
    const float bass_target = 1.0f;
    if (target <= 0.0f && wet_ <= 0.0f) { bass_ = 0.0f, period_ = 0.0f; return; }
    const float aim = clamp(float(ENAGA_SAMPLE_RATE) / (hz > 1.0f ? hz : 130.8f), 16.0f, float(kLine - 4));
    const float period = period_ <= 0.0f ? aim : period_;
    period_ = aim;                                       // (another note: crossfaded across this block)
    const int whole = int(period), whole2 = int(aim);
    const float frac = period - float(whole), from = wet_, step = (target - from) / float(frames);
    const float bass_from = bass_, bass_step = (bass_target - bass_from) / float(frames);
    float *const side[2] = {left, right};
    constexpr int mask = kLine - 1;
    // The ring longer as it turns up, kept from running away (soft clip), the level about the same, the comb's lows
    // swapped for the mix's (loops.ti.c).
    for (int c = 0; c < 2; c++) {
        float st[6] = {from, bass_from, low_dry_[c][0], low_wet_[c][0], low_dry_[c][1], low_wet_[c][1]};
        const uint32_t at = period == aim
            ? easydaw_comb(side[c], frames, line_[c], uint32_t(mask), uint32_t(at_), uint32_t(whole), frac, st, step, bass_step)
            : easydaw_comb_move(side[c], frames, line_[c], uint32_t(mask), uint32_t(at_), uint32_t(whole), frac, st, step,
                                bass_step, uint32_t(whole2), aim - float(whole2));
        low_dry_[c][0] = st[2], low_wet_[c][0] = st[3], low_dry_[c][1] = st[4], low_wet_[c][1] = st[5];
        if (c == 1) at_ = int(at), wet_ = st[0], bass_ = st[1];
    }
}

}  // namespace easydaw

