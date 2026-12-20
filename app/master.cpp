#include "master.hpp"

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
    uint32_t at = at_;
    float block_peak = 0.0f;                           // the loudest of the block
    for (uint32_t i = 0; i < frames; i++) {
        const float l = left[i], r = right[i];
        const float al = l < 0.0f ? -l : l, ar = r < 0.0f ? -r : r, peak = al > ar ? al : ar;
        block_peak = peak > block_peak ? peak : block_peak;
    }
    if (gain_ >= 1.0f && hold_ <= kCeiling && block_peak <= kCeiling) {   // nothing to do: only late
        for (uint32_t i = 0; i < frames; i++) {
            const uint32_t k = (at + i) & mask;
            const float dl = delay_l_[k], dr = delay_r_[k];
            delay_l_[k] = left[i], delay_r_[k] = right[i];
            left[i] = dl, right[i] = dr;
        }
        at_ = (at + frames) & mask;
        hold_ = 0.0f, hold_left_ = 0;
        return;
    }
    float hold = hold_, gain = gain_;
    uint32_t hold_left = hold_left_;
    float seen = hold, want = hold > kCeiling ? kCeiling * enaga::dsp::reciprocal(hold) : 1.0f;   // the gain the held peak needs
    for (uint32_t i = 0; i < frames; i++) {
        const float l = left[i], r = right[i];
        const float al = l < 0.0f ? -l : l, ar = r < 0.0f ? -r : r, peak = al > ar ? al : ar;
        // The loudest of the next kLook frames (held that long), and the gain it needs, glided to.
        const bool up = peak >= hold, down = !up && hold_left > 0;
        hold_left = up ? kLook : hold_left - (down ? 1u : 0u);
        hold = up || (down && hold_left == 0) ? peak : hold;
        if (hold != seen) seen = hold, want = hold > kCeiling ? kCeiling * enaga::dsp::reciprocal(hold) : 1.0f;   // (only when it moves)
        gain += (want - gain) * (want < gain ? kAttack : kRelease);
        const uint32_t k = (at + i) & mask;
        const float dl = delay_l_[k], dr = delay_r_[k];
        delay_l_[k] = l, delay_r_[k] = r;
        float ol = dl * gain, or_ = dr * gain;
        ol = ol > kCeiling ? kCeiling : ol < -kCeiling ? -kCeiling : ol;   // (a safety: never past it)
        or_ = or_ > kCeiling ? kCeiling : or_ < -kCeiling ? -kCeiling : or_;
        left[i] = ol;
        right[i] = or_;
    }
    if (hold <= kCeiling && gain > 0.9999f) gain = 1.0f;   // back up: the quick way again
    hold_ = hold, gain_ = gain, hold_left_ = hold_left, at_ = (at + frames) & mask;
}

void Color::process(float *left, float *right, uint32_t frames, int vowel, int radio, int vinyl, int ring, int ring_tone) {
    using namespace enaga::dsp;
    float *side[2] = {left, right};
    const float inv = 1.0f / float(frames ? frames : 1);
    // (Every amount glides from the last block's to this one's, sample by sample: an automation's or a knob's step
    // clicked; turned on or off, it fades in or out over a few blocks.)
    const float mix_was = vowel_mix_;
    vowel_mix_ += ((vowel > 0 ? 1.0f : 0.0f) - vowel_mix_) * 0.3f;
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
        constexpr float kDamp = 0.18f;                  // resonant: it talks
        for (int s = 0; s < 2; s++) {
            float *x = side[s];
            float l1 = f1_[s][0], b1 = f1_[s][1], l2 = f2_[s][0], b2 = f2_[s][1];
            float a1 = g1_from, a2 = g2_from, w = 0.85f * mix_was;
            const float d1 = (g1 - a1) * inv, d2 = (g2 - a2) * inv, dw = (0.85f * vowel_mix_ - w) * inv;
            for (uint32_t n = 0; n < frames; n++) {
                a1 += d1, a2 += d2, w += dw;
                const float in = x[n];
                l1 += a1 * b1;
                const float h1 = in - l1 - kDamp * b1;
                b1 += a1 * h1;
                l2 += a2 * b2;
                const float h2 = in - l2 - kDamp * b2;
                b2 += a2 * h2;
                x[n] = in + w * ((b1 + 0.7f * b2) * (kDamp * 1.2f) - in);
            }
            f1_[s][0] = l1, f1_[s][1] = b1, f2_[s][0] = l2, f2_[s][1] = b2;
        }
    } else {
        f1_[0][0] = f1_[0][1] = f1_[1][0] = f1_[1][1] = f2_[0][0] = f2_[0][1] = f2_[1][0] = f2_[1][1] = 0.0f;
    }
    const float radio_was = radio_;
    radio_ = float(radio) * (1.0f / 127.0f);
    if (radio_ > 0.0f || radio_was > 0.0f) {            // 400 Hz to 2.5 kHz, a little more pinched as it turns
        const float gl = 0.051f;
        for (int s = 0; s < 2; s++) {
            float *x = side[s];
            float lo = rlow_[s], hi = rhigh_[s], a = radio_was;
            const float da = (radio_ - a) * inv;
            for (uint32_t n = 0; n < frames; n++) {
                a += da;
                const float gh = 0.28f - 0.12f * a;
                const float in = x[n];
                hi += gh * (in - hi);                   // the highs gone
                lo += gl * (hi - lo);                   // the lows gone
                const float band = (hi - lo) * 1.6f;
                x[n] = in + a * (band - in);
            }
            rlow_[s] = lo, rhigh_[s] = hi;
        }
    }
    const float vinyl_was = vinyl_;
    vinyl_ = float(vinyl) * (1.0f / 127.0f);
    if (vinyl_ > 0.0f || vinyl_was > 0.0f) {            // a quiet hiss and rare crackles, the same on both sides
        float a = vinyl_was;
        const float da = (vinyl_ - a) * inv, every = 0.00012f * vinyl_;   // crackles: about 6 a second at full
        uint32_t seed = seed_;
        float lo0 = vlow_[0], pop = crackle_;
        for (uint32_t n = 0; n < frames; n++) {
            a += da;
            const float hiss = 0.006f * a;
            seed = seed * 1664525u + 1013904223u;
            const float r = float(int32_t(seed)) * (1.0f / 2147483648.0f);   // -1 to 1
            lo0 += 0.25f * (r - lo0);
            const float chance = float(seed >> 8) * (1.0f / 16777216.0f);
            pop = chance < every ? 0.12f * a * (r < 0.0f ? -1.0f : 1.0f) : pop * 0.6f;
            const float add = lo0 * hiss + pop;
            left[n] = left[n] * (1.0f - 0.1f * a) + add;
            right[n] = right[n] * (1.0f - 0.1f * a) + add;
        }
        seed_ = seed, vlow_[0] = lo0, crackle_ = pop;
    }
    if (ring > 0) {                                     // ROBOT: the mix times a sine, 30 to 600 Hz
        const float a = float(ring) * (1.0f / 127.0f);
        const float w = 6.2831853f * 30.0f * exp2(4.3f * a + float(ring_tone) * (1.5f / 64.0f)) / kRate, c = 1.0f - 0.5f * w * w, sn = w;
        const float wet = 0.4f + 0.6f * a, dry = 1.0f - wet;
        float re = re_, im = im_;
        for (uint32_t n = 0; n < frames; n++) {
            const float r2 = re * c - im * sn;
            im = re * sn + im * c;
            re = r2;
            left[n] = left[n] * (dry + wet * re);
            right[n] = right[n] * (dry + wet * re);
        }
        const float m = re * re + im * im;              // kept on the circle
        const float k = 1.5f - 0.5f * m;
        re_ = re * k, im_ = im * k;
    }
}

void Mastering::process(float *left, float *right, uint32_t frames, int low, int high, int comp, int limit) {
    using namespace enaga::dsp;
    // COMPRESSEUR: Enaga's compressor (feed-forward, soft knee, in dB). The amount glides to the knob (a block at a
    // time), so the threshold and makeup never step. Past half way it lets go faster (150 ms to 20 ms): it pumps.
    if (comp > 0 || comp_now_ > 0.0f) {
        const float want = float(comp);
        const float step = 1.0f;                       // (a notch a block: the threshold and makeup in steps too small to hear)
        comp_now_ += want > comp_now_ ? (want - comp_now_ < step ? want - comp_now_ : step)
                                      : (comp_now_ - want < step ? want - comp_now_ : -step);
        const float a = comp_now_ * (1.0f / 127.0f);
        const float ratio = 1.0f + 5.0f * a, slope = 1.0f - 1.0f / ratio;
        const float rel = comp_now_ > 64.0f ? 0.00014f + (comp_now_ - 64.0f) * (0.00086f / 63.0f) : 0.00014f;
        comp_.set(-30.0f * a, ratio, 0.005f, 1.0f / (rel * 48000.0f), 6.0f, 0.0f);
        comp_.process(left, right, int(frames));
        {   // its makeup ramped across the block (set in the compressor, it stepped each block)
            const float makeup = exp2(18.0f * a * slope * (1.0f / 6.02f)), inv = 1.0f / float(frames ? frames : 1), dm = (makeup - makeup_) * inv;
            float m = makeup_;
            for (uint32_t i = 0; i < frames; i++) { m += dm; left[i] *= m; right[i] *= m; }
            makeup_ = makeup;
        }
        const float g = comp_now_ > 64.0f ? (comp_now_ - 64.0f) * (1.0f / 63.0f) : 0.0f;   // past half way, grain too: a tube's warm drive, up to x3.5
        const float drive = 1.0f + 2.5f * g, back = 1.0f / (1.0f + 1.2f * g);
        if (g > 0.0f || drive_ > 1.0f) {
            const float inv = 1.0f / float(frames ? frames : 1), dd = (drive - drive_) * inv, db = (back - back_) * inv;
            float d = drive_, b = back_;
            for (uint32_t i = 0; i < frames; i++) { d += dd, b += db; left[i] = soft_clip(left[i] * d) * b; }
            d = drive_, b = back_;
            for (uint32_t i = 0; i < frames; i++) { d += dd, b += db; right[i] = soft_clip(right[i] * d) * b; }
        }
        drive_ = drive, back_ = back;
        if (comp == 0 && comp_now_ <= 0.0f) comp_.reset();
    }
    // Always: a gentle low cut (6 dB an octave, about 60 Hz), so the deepest lows don't swell the mix.
    for (int s = 0; s < 2; s++) {                      // (Enaga's one-pole, block by block, taken off the sound)
        float *x = s ? right : left;
        enaga_one_pole p = {cut_[s]};
        float lows[ENAGA_BLOCK_FRAMES];
        for (uint32_t done = 0; done < frames; done += ENAGA_BLOCK_FRAMES) {
            const int n = int(frames - done < ENAGA_BLOCK_FRAMES ? frames - done : ENAGA_BLOCK_FRAMES);
            enaga_one_pole_process(&p, kCutG, x + done, lows, n);
            enaga_mix(x + done, lows, n, -1.0f);
        }
        cut_[s] = p.y;
    }
    // SATURATION (the old LIMITEUR), before GRAVE and AIGU (so they don't drive it): its own gain, x6 at 1 to x127
    // at 32 (+42 dB), into a tape-like curve (u - 4/27 u^3, flat past 1.5: gritty when pushed); then brought back to
    // the level that came in (the average heard, measured on both sides), never above it: never louder (a child,
    // with headphones). At 0, nothing.
    if (limit > 0) {
        const float drive = 6.0f * exp2(float(limit - 1) * (4.4f / 126.0f));
        float in = 0.0f, out = 0.0f;
        for (int s = 0; s < 2; s++) {
            float *x = s ? right : left;
            for (uint32_t i = 0; i < frames; i++) {
                const float v = x[i];
                float u = v * drive;
                u = u > 1.5f ? 1.5f : u < -1.5f ? -1.5f : u;
                const float y = u - (4.0f / 27.0f) * u * u * u;
                in += v < 0.0f ? -v : v;
                out += y < 0.0f ? -y : y;
                x[i] = y;
            }
        }
        sat_in_ += 0.15f * (in - sat_in_);                    // about 20 ms, block by block
        sat_out_ += 0.15f * (out - sat_out_);
        float want = sat_out_ > 1e-6f ? sat_in_ / sat_out_ : 1.0f / drive;
        want = want > 1.0f ? 1.0f : want;
        const float from = sat_gain_, step = (want - from) / float(frames ? frames : 1);
        for (int s = 0; s < 2; s++) {
            float *x = s ? right : left;
            float g = from;
            for (uint32_t i = 0; i < frames; i++) { g += step; x[i] *= g; }
        }
        sat_gain_ = want;
    } else {
        sat_in_ = sat_out_ = 0.0f;
        sat_gain_ = 0.5f;
    }
    const float gl = exp2(float(low) * (1.0f / 6.02f)) - 1.0f, gh = exp2(float(high) * (1.0f / 6.02f)) - 1.0f;
    if (low != 0 || high != 0 || gl_ != 0.0f || gh_ != 0.0f) {   // (GRAVE and AIGU glide across the block: a dB step clicked)
        constexpr float kLowG = 0.0322f, kHighG = 0.279f;   // 250 Hz and 2.5 kHz, as the tracks'
        float *side[2] = {left, right};
        const float inv = 1.0f / float(frames ? frames : 1), dl = (gl - gl_) * inv, dh = (gh - gh_) * inv;
        for (int s = 0; s < 2; s++) {
            float *const o = side[s];
            float lo = low_[s], hi = high_[s], gl = gl_, gh = gh_;
            for (uint32_t i = 0; i < frames; i++) {
                gl += dl, gh += dh;
                const float x = o[i];
                lo += kLowG * (x - lo);
                hi += kHighG * (x - hi);
                o[i] = x + gl * lo + gh * (x - hi);
            }
            low_[s] = lo, high_[s] = hi;
        }
        gl_ = gl, gh_ = gh;
    } else {
        low_[0] = low_[1] = high_[0] = high_[1] = 0.0f;
    }
}

void MasterFx::process(float *left, float *right, uint32_t frames, int filter, int crush) {
    using namespace enaga::dsp;
    // TRITURE: driven, fewer samples (held), fewer steps.
    if (crush > 0) {
        const float c = float(crush) * (1.0f / 127.0f), drive = 1.0f + 4.0f * c, makeup = 1.0f / (1.0f + 0.8f * c);
        const int hold = 1 + int(c * c * 12.0f);
        const float steps = exp2(10.0f - 7.0f * c), back = makeup / steps;
        int count = hold_count_;
        float hl = held_[0], hr = held_[1], in = 0.0f, out = 0.0f;
        for (uint32_t i = 0; i < frames; i++) {
            const float l = left[i], r = right[i];
            in += (l < 0.0f ? -l : l) + (r < 0.0f ? -r : r);
            if (++count >= hold) {
                count = 0;
                hl = float(int(soft_clip(l * drive) * steps)) * back;
                hr = float(int(soft_clip(r * drive) * steps)) * back;
            }
            out += (hl < 0.0f ? -hl : hl) + (hr < 0.0f ? -hr : hr);
            left[i] = hl;
            right[i] = hr;
        }
        hold_count_ = count, held_[0] = hl, held_[1] = hr;
        // Driven, it came out louder than it went in (simon: it saturated and ran away): brought back, never above.
        crush_in_ += 0.15f * (in - crush_in_), crush_out_ += 0.15f * (out - crush_out_);
        float want = crush_out_ > 1e-6f ? crush_in_ / crush_out_ : 1.0f;
        want = want > 1.0f ? 1.0f : want;
        const float step = (want - crush_gain_) / float(frames ? frames : 1);
        float g = crush_gain_;
        for (uint32_t i = 0; i < frames; i++) { g += step; left[i] *= g; right[i] *= g; }
        crush_gain_ = want;
    } else {
        crush_in_ = crush_out_ = 0.0f, crush_gain_ = 1.0f;
    }
    // FILTRE: below 0 a low-pass coming down to about 100 Hz, above 0 a high-pass going up to about 7 kHz.
    // Its coefficients glide from the last block's across this one (an automation's step in the cutoff clicked).
    filter_ += (float(filter) - filter_) * 0.25f;        // (a jump across the knob, low-pass to high-pass, glided over a few blocks)
    if (filter == 0 && filter_ < 0.05f && filter_ > -0.05f) filter_ = 0.0f;
    if (filter_ != 0.0f) {
        const bool low = filter_ < 0.0f;
        const float amount = (low ? -filter_ : filter_) * (1.0f / 64.0f);
        const float hz = low ? 18000.0f * exp2(-7.5f * amount) : 30.0f * exp2(7.8f * amount);
        const float g = tan_pi(clamp(hz, 20.0f, 18000.0f) / kRate), k = 2.0f - 2.0f * 0.35f;
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        float *side[2] = {left, right};
        const float lp = low ? 1.0f : 0.0f;
        const bool fresh = a_[0] < 0.0f;
        const float f1 = fresh ? a1 : a_[0], f2 = fresh ? a2 : a_[1], f3 = fresh ? a3 : a_[2], fl = fresh ? lp : lp_;
        const float inv = 1.0f / float(frames ? frames : 1), d1 = (a1 - f1) * inv, d2 = (a2 - f2) * inv, d3 = (a3 - f3) * inv, dl = (lp - fl) * inv;
        a_[0] = a1, a_[1] = a2, a_[2] = a3, lp_ = lp;
        for (int s = 0; s < 2; s++) {
            float *const o = side[s];
            float c1 = ic1_[s], c2 = ic2_[s], a1 = f1, a2 = f2, a3 = f3, lp = fl;
            for (uint32_t i = 0; i < frames; i++) {
                a1 += d1, a2 += d2, a3 += d3, lp += dl;
                const float hp = 1.0f - lp;
                const float v0 = o[i];
                const float v3 = v0 - c2;
                const float v1 = a1 * c1 + a2 * v3;
                const float v2 = c2 + a2 * c1 + a3 * v3;
                c1 = 2.0f * v1 - c1;
                c2 = 2.0f * v2 - c2;
                o[i] = lp * v2 + hp * (v0 - k * v1 - v2);
            }
            ic1_[s] = c1, ic2_[s] = c2;
        }
    } else {
        ic1_[0] = ic1_[1] = ic2_[0] = ic2_[1] = 0.0f;
        a_[0] = -1.0f;
    }
}

bool Blur::init() {
    static constexpr uint32_t kSizes[2][kStages] = {{1123, 1949, 2851, 4013}, {1291, 2083, 3119, 4441}};
    static constexpr uint32_t kTails[2] = {6007, 6553};
    for (int c = 0; c < 2; c++) {
        Side &s = side_[c];
        for (int k = 0; k < kStages; k++) {
            s.size[k] = kSizes[c][k];
            s.line[k] = new float[s.size[k]];
            if (!s.line[k]) return false;
            for (uint32_t i = 0; i < s.size[k]; i++) s.line[k][i] = 0.0f;
        }
        s.tail_size = kTails[c];
        s.tail = new float[s.tail_size];
        if (!s.tail) return false;
        for (uint32_t i = 0; i < s.tail_size; i++) s.tail[i] = 0.0f;
    }
    return true;
}

// One side, a block at a time: the tail read ahead (it is longer than a block, so nothing read is written before), the
// darkening in a first loop (its recurrence), then each all-pass over the block with no branch inside (a line is
// longer than a block, so the samples of one pass never meet), split only where the line wraps.
namespace {
inline void blur_pass(float *__restrict line, uint32_t at, float *__restrict v, uint32_t n) {
    uint32_t i = 0;
    for (; i + 4 <= n; i += 4) {                     // four side by side (GCC overlaps nothing across turns)
        float *const l = line + at + i;
        const float d0 = l[0], d1 = l[1], d2 = l[2], d3 = l[3];
        const float w0 = v[i] + 0.62f * d0, w1 = v[i + 1] + 0.62f * d1, w2 = v[i + 2] + 0.62f * d2, w3 = v[i + 3] + 0.62f * d3;
        l[0] = w0, l[1] = w1, l[2] = w2, l[3] = w3;
        v[i] = d0 - 0.62f * w0, v[i + 1] = d1 - 0.62f * w1, v[i + 2] = d2 - 0.62f * w2, v[i + 3] = d3 - 0.62f * w3;
    }
    for (; i < n; i++) {
        const float d = line[at + i];
        const float w = v[i] + 0.62f * d;
        line[at + i] = w;
        v[i] = d - 0.62f * w;
    }
}
}  // namespace

void Blur::process(Side &s, const float *in, float *out, uint32_t frames) {
    float v[ENAGA_BLOCK_FRAMES];
    const uint32_t ta = s.tail_at, first = s.tail_size - ta < frames ? s.tail_size - ta : frames;
    for (uint32_t i = 0; i < first; i++) v[i] = s.tail[ta + i];
    for (uint32_t i = first; i < frames; i++) v[i] = s.tail[i - first];
    float low = s.low;
    for (uint32_t i = 0; i < frames; i++) {
        low += 0.22f * (v[i] - low);
        v[i] = in[i] + 0.6f * low;
    }
    s.low = low;
    for (int k = 0; k < kStages; k++) {
        const uint32_t at = s.at[k], size = s.size[k], part = size - at < frames ? size - at : frames;
        blur_pass(s.line[k], at, v, part);
        if (part < frames) blur_pass(s.line[k], 0, v + part, frames - part);
        s.at[k] = at + frames >= size ? at + frames - size : at + frames;
    }
    for (uint32_t i = 0; i < first; i++) s.tail[ta + i] = v[i];
    for (uint32_t i = first; i < frames; i++) s.tail[i - first] = v[i];
    s.tail_at = ta + frames >= s.tail_size ? ta + frames - s.tail_size : ta + frames;
    for (uint32_t i = 0; i < frames; i++) out[i] += 0.7f * v[i];
}

void Blur::process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames) {
    for (; frames > ENAGA_BLOCK_FRAMES; frames -= ENAGA_BLOCK_FRAMES, in_l += ENAGA_BLOCK_FRAMES, in_r += ENAGA_BLOCK_FRAMES,
         out_l += ENAGA_BLOCK_FRAMES, out_r += ENAGA_BLOCK_FRAMES)
        process(in_l, in_r, out_l, out_r, ENAGA_BLOCK_FRAMES);   // (more than a block: a block at a time)
    process(side_[0], in_l, out_l, frames);
    process(side_[1], in_r, out_r, frames);
}

bool Repeat::init() {
    l_ = new int16_t[kFrames];
    r_ = new int16_t[kFrames];
    return l_ && r_;
}

namespace {
inline int16_t repeat_short(float x) {                 // (rounded by an offset; saturated with no branch on the unit)
    const int32_t v = int32_t(x * 16384.0f + 65536.5f) - 65536;
#ifdef __TMS320C6X__
    return int16_t(__builtin_c6x_sshl(v, 16) >> 16);
#else
    return int16_t(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
#endif
}
}  // namespace

void Repeat::process(float *left, float *right, uint32_t frames, bool on) {
    const float target = on ? 1.0f : 0.0f;
    {   // the mix's level, as it comes (the repeats are brought to it, never above)
        float e = 0.0f;
        for (uint32_t i = 0; i < frames; i++) e += left[i] * left[i] + right[i] * right[i];
        dry_ += (e * (1.0f / float(frames ? frames : 1)) - dry_) * 0.007f * float(frames) * (1.0f / 64.0f);
    }
    if (!on && mix_ == 0.0f) {                         // off: only where the round is kept
        if (start_ >= 0) pos_ = frames - uint32_t(start_), len_ = next_len_, caught_ = false, ready_ = false;
        else pos_ += frames;
        start_ = -1;
        return;
    }
    const float step = (target - mix_) / float(frames);
    float mix = mix_;
    for (uint32_t i = 0; i < frames; i++) {
        mix += step;
        if (int32_t(i) == start_) {                    // a new round: catch again
            pos_ = 0, len_ = next_len_ < kFrames ? next_len_ : kFrames, k_ = 0;
            caught_ = on, ready_ = false, caught_sum_ = 0.0f;
        }
        const float x = left[i], y = right[i];
        if (pos_ < len_) {
            if (caught_) l_[pos_] = repeat_short(x), r_[pos_] = repeat_short(y), caught_sum_ += x * x + y * y;
            if (pos_ + 1 == len_) {
                ready_ = caught_;
                const float c = caught_sum_ / float(len_ ? len_ : 1);
                level_ = c > dry_ && c > 1e-9f ? enaga::dsp::clamp(__builtin_sqrtf(dry_ / c), 0.25f, 1.0f) : 1.0f;
            }
        } else if (ready_ && len_ > 8) {
            const uint32_t fade = len_ / 4 < 96 ? len_ / 4 : 96, rest = len_ - k_;
            float g = float((k_ < rest ? k_ : rest)) / float(fade);
            g = (g > 1.0f ? 1.0f : g) * mix;
            const float lv = level_ * (1.0f / 16384.0f);
            left[i] = x + g * (float(l_[k_]) * lv - x);
            right[i] = y + g * (float(r_[k_]) * lv - y);
            if (++k_ >= len_) k_ = 0;
        }
        pos_++;
    }
    mix_ = target == 0.0f && mix < 0.002f ? 0.0f : target == 1.0f && mix > 0.998f ? 1.0f : mix;
    start_ = -1;
}

void HalfReverb::process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames, float wet) {
    for (; frames > ENAGA_BLOCK_FRAMES; frames -= ENAGA_BLOCK_FRAMES, in_l += ENAGA_BLOCK_FRAMES, in_r += ENAGA_BLOCK_FRAMES,
         out_l += ENAGA_BLOCK_FRAMES, out_r += ENAGA_BLOCK_FRAMES)
        process(in_l, in_r, out_l, out_r, ENAGA_BLOCK_FRAMES, wet);
    const uint32_t half = frames / 2;
    if (half == 0) return;
    float dl[ENAGA_BLOCK_FRAMES / 2], dr[ENAGA_BLOCK_FRAMES / 2], wl[ENAGA_BLOCK_FRAMES / 2] = {}, wr[ENAGA_BLOCK_FRAMES / 2] = {};
    for (uint32_t i = 0; i < half; i++) {
        dl[i] = 0.5f * (in_l[2 * i] + in_l[2 * i + 1]);
        dr[i] = 0.5f * (in_r[2 * i] + in_r[2 * i + 1]);
    }
    reverb_.process(dl, dr, wl, wr, int(half), wet);
    float pl = was_l_, pr = was_r_;
    for (uint32_t i = 0; i < half; i++) {            // each new sample, and halfway from the one before
        out_l[2 * i] += 0.5f * (pl + wl[i]);
        out_r[2 * i] += 0.5f * (pr + wr[i]);
        out_l[2 * i + 1] += wl[i];
        out_r[2 * i + 1] += wr[i];
        pl = wl[i], pr = wr[i];
    }
    was_l_ = pl, was_r_ = pr;
}

bool Dub::init() {
    delay_.init(1.5f, kRate);
    tape_.init(kRate);
    return true;
}

void Dub::process(float *left, float *right, uint32_t frames, float dub, float beat) {
    dub_ += (dub - dub_) * 0.2f;                         // (the knob's or an automation's step, glided)
    if (dub == 0.0f && dub_ < 0.002f) dub_ = 0.0f;
    dub = dub_;
    if (dub > 0.0f) tail_ = 4u * uint32_t(kRate);
    else if (tail_ == 0) return;
    else tail_ = tail_ > frames ? tail_ - frames : 0;
    using namespace enaga::dsp;
    // Longer with more DUB (a swoop as it is turned); the delay glides there by itself: that is the cassette.
    delay_.set(clamp(0.75f * beat * (0.7f + 0.6f * dub), 0.05f, 1.4f), 0.5f + 0.42f * dub, 0.45f, false);
    tape_.set(3.0f + 9.0f * dub, 0.3f + 0.7f * dub, 0.2f + 0.3f * dub, 6000.0f);
    float wet_l[ENAGA_BLOCK_FRAMES] = {}, wet_r[ENAGA_BLOCK_FRAMES] = {};
    delay_.process(left, right, wet_l, wet_r, int(frames), 0.7f * dub);
    tape_.process(wet_l, wet_r, wet_l, wet_r, int(frames));
    enaga_add(left, wet_l, int(frames));
    enaga_add(right, wet_r, int(frames));
}

// PEIGNE (simon): full at 80 of 127 (it took the whole knob); past it, the lows (under about 250 Hz) of the mix
// as it was come back in, all of them at 127, so the comb rings over a bass that stays.
void Comb::process(float *left, float *right, uint32_t frames, int amount, float hz) {
    using namespace enaga::dsp;
    constexpr float kFull = 80.0f, kLow = 0.0322f;       // (a one-pole at about 250 Hz)
    const float target = clamp(float(amount) * (1.0f / kFull), 0.0f, 1.0f);
    const float bass_target = clamp((float(amount) - kFull) * (1.0f / (127.0f - kFull)), 0.0f, 1.0f);
    if (target <= 0.0f && wet_ <= 0.0f) { bass_ = 0.0f; return; }
    const float period = clamp(float(ENAGA_SAMPLE_RATE) / (hz > 1.0f ? hz : 130.8f), 8.0f, float(kLine - 4));
    const int whole = int(period);
    const float frac = period - float(whole), from = wet_, step = (target - from) / float(frames);
    const float bass_from = bass_, bass_step = (bass_target - bass_from) / float(frames);
    float *const side[2] = {left, right};
    constexpr int mask = kLine - 1;
    for (int c = 0; c < 2; c++) {
        float *const d = line_[c], *const x = side[c];
        int at = at_;
        float w = from, b = bass_from, ld = low_dry_[c], lw = low_wet_[c];
        for (uint32_t i = 0; i < frames; i++) {
            const float a0 = d[(at - whole) & mask], a1 = d[(at - whole - 1) & mask];
            const float back = a0 + frac * (a1 - a0);
            const float g = 0.55f + 0.4f * w;        // the ring: longer as it turns up
            const float dry = x[i];
            const float y = dry + g * back;
            d[at] = soft_clip(y);                    // (never runs away)
            const float out = dry + w * (y * (1.0f - g) * 1.6f - dry);   // towards the comb, level kept about the same
            ld += kLow * (dry - ld);
            lw += kLow * (out - lw);
            x[i] = out + b * (ld - lw);              // the comb's lows swapped for the mix's
            at = (at + 1) & mask;
            w += step;
            b += bass_step;
        }
        low_dry_[c] = ld, low_wet_[c] = lw;
        if (c == 1) at_ = at, wet_ = w, bass_ = b;
    }
}

void Pump::process(float *left, float *right, uint32_t frames, int amount, float length) {
    const int32_t hit = hit_at_;
    hit_at_ = -1;
    if (amount <= 0) {
        age_ = 1e9f;
        return;
    }
    const float depth = float(amount) * (1.0f / 127.0f), back = 1.0f / (0.6f * (length > 100.0f ? length : 100.0f));
    float age = age_;
    for (uint32_t i = 0; i < frames; i++) {
        if (int32_t(i) == hit) age = 0.0f;
        // Down at once (in 2 ms: no click), then back up in a curve over 60 % of the beat.
        const float up = age * back, t = up < 1.0f ? up : 1.0f, attack = age < 96.0f ? age * (1.0f / 96.0f) : 1.0f;
        const float g = 1.0f - depth * attack * (1.0f - t) * (1.0f - t);
        left[i] *= g;
        right[i] *= g;
        age += 1.0f;
    }
    age_ = age > 1e9f ? 1e9f : age;
}

}  // namespace easydaw

