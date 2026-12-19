#include "master.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {
constexpr float kRate = float(ENAGA_SAMPLE_RATE);
}

uint32_t MasterFx::piece(float sixteenth, int size) {
    return uint32_t(enaga::dsp::clamp(sixteenth * 2.0f / float(1 << size), 480.0f, float(kMemory / 2)));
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
    for (uint32_t i = 0; i < frames; i++) {
        const float l = left[i], r = right[i];
        const float al = l < 0.0f ? -l : l, ar = r < 0.0f ? -r : r, peak = al > ar ? al : ar;
        // The loudest of the next kLook frames (held that long), and the gain it needs, glided to.
        const bool up = peak >= hold, down = !up && hold_left > 0;
        hold_left = up ? kLook : hold_left - (down ? 1u : 0u);
        hold = up || (down && hold_left == 0) ? peak : hold;
        const float want = hold > kCeiling ? kCeiling * enaga::dsp::reciprocal(hold) : 1.0f;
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
    if (vowel > 0) {
        // A E I O U (and back to A), their first two formants; between two, both glide.
        static const float kF1[6] = {730, 530, 270, 570, 300, 730}, kF2[6] = {1090, 1840, 2290, 840, 870, 1090};
        const float at = float(vowel - 1) * (5.0f / 126.0f);
        int i = int(at);
        i = i > 4 ? 4 : i;
        const float t = at - float(i);
        const float g1 = 6.2831853f * (kF1[i] + t * (kF1[i + 1] - kF1[i])) / kRate;
        const float g2 = 6.2831853f * (kF2[i] + t * (kF2[i + 1] - kF2[i])) / kRate;
        constexpr float kDamp = 0.18f;                  // resonant: it talks
        const float wet = 0.85f, dry = 1.0f - wet;
        for (int s = 0; s < 2; s++) {
            float *x = side[s];
            float l1 = f1_[s][0], b1 = f1_[s][1], l2 = f2_[s][0], b2 = f2_[s][1];
            for (uint32_t n = 0; n < frames; n++) {
                const float in = x[n];
                l1 += g1 * b1;
                const float h1 = in - l1 - kDamp * b1;
                b1 += g1 * h1;
                l2 += g2 * b2;
                const float h2 = in - l2 - kDamp * b2;
                b2 += g2 * h2;
                x[n] = in * dry + (b1 + 0.7f * b2) * (wet * kDamp * 1.2f);
            }
            f1_[s][0] = l1, f1_[s][1] = b1, f2_[s][0] = l2, f2_[s][1] = b2;
        }
    }
    if (radio > 0) {                                    // 400 Hz to 2.5 kHz, a little more pinched as it turns
        const float a = float(radio) * (1.0f / 127.0f);
        const float gl = 0.051f, gh = 0.28f - 0.12f * a;
        for (int s = 0; s < 2; s++) {
            float *x = side[s];
            float lo = rlow_[s], hi = rhigh_[s];
            for (uint32_t n = 0; n < frames; n++) {
                const float in = x[n];
                hi += gh * (in - hi);                   // the highs gone
                lo += gl * (hi - lo);                   // the lows gone
                const float band = (hi - lo) * 1.6f;
                x[n] = in + a * (band - in);
            }
            rlow_[s] = lo, rhigh_[s] = hi;
        }
    }
    if (vinyl > 0) {                                    // a quiet hiss and rare crackles, the same on both sides
        const float a = float(vinyl) * (1.0f / 127.0f);
        const float hiss = 0.006f * a, every = 0.00012f * a;   // crackles: about 6 a second at full
        uint32_t seed = seed_;
        float lo0 = vlow_[0], pop = crackle_;
        for (uint32_t n = 0; n < frames; n++) {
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
        const float step = 4.0f;
        comp_now_ += want > comp_now_ ? (want - comp_now_ < step ? want - comp_now_ : step)
                                      : (comp_now_ - want < step ? want - comp_now_ : -step);
        const float a = comp_now_ * (1.0f / 127.0f);
        const float ratio = 1.0f + 5.0f * a, slope = 1.0f - 1.0f / ratio;
        const float rel = comp_now_ > 64.0f ? 0.00014f + (comp_now_ - 64.0f) * (0.00086f / 63.0f) : 0.00014f;
        comp_.set(-30.0f * a, ratio, 0.005f, 1.0f / (rel * 48000.0f), 6.0f, 18.0f * a * slope);
        comp_.process(left, right, int(frames));
        if (comp_now_ > 64.0f) {                       // past half way, grain too: a tube's warm drive, up to x3.5
            const float g = (comp_now_ - 64.0f) * (1.0f / 63.0f), drive = 1.0f + 2.5f * g, back = 1.0f / (1.0f + 1.2f * g);
            for (uint32_t i = 0; i < frames; i++) left[i] = soft_clip(left[i] * drive) * back;
            for (uint32_t i = 0; i < frames; i++) right[i] = soft_clip(right[i] * drive) * back;
        }
        if (comp == 0 && comp_now_ <= 0.0f) comp_.reset();
    }
    // Always: a gentle low cut (6 dB an octave, about 60 Hz), so the deepest lows don't swell the mix.
    for (int s = 0; s < 2; s++) {
        float *x = s ? right : left;
        float lp = cut_[s];
        for (uint32_t i = 0; i < frames; i++) {
            lp += kCutG * (x[i] - lp);
            x[i] -= lp;
        }
        cut_[s] = lp;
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
    if (low != 0 || high != 0) {
        const float gl = exp2(float(low) * (1.0f / 6.02f)) - 1.0f, gh = exp2(float(high) * (1.0f / 6.02f)) - 1.0f;
        constexpr float kLowG = 0.0322f, kHighG = 0.279f;   // 250 Hz and 2.5 kHz, as the tracks'
        float *side[2] = {left, right};
        for (int s = 0; s < 2; s++) {
            float *const o = side[s];
            float lo = low_[s], hi = high_[s];
            for (uint32_t i = 0; i < frames; i++) {
                const float x = o[i];
                lo += kLowG * (x - lo);
                hi += kHighG * (x - hi);
                o[i] = x + gl * lo + gh * (x - hi);
            }
            low_[s] = lo, high_[s] = hi;
        }
    } else {
        low_[0] = low_[1] = high_[0] = high_[1] = 0.0f;
    }
}

bool MasterFx::init() {
    memory_l_ = new float[kMemory];
    memory_r_ = new float[kMemory];
    if (!memory_l_ || !memory_r_) return false;
    for (uint32_t i = 0; i < kMemory; i++) memory_l_[i] = memory_r_[i] = 0.0f;
    return true;
}

void MasterFx::process(float *left, float *right, uint32_t frames, int filter, int crush, int stutter,
                       float sixteenth) {
    using namespace enaga::dsp;
    // BEGAIE: the mix goes on being kept; when it starts (or its size changes), the last piece is repeated: an
    // eighth note (1-32), a 16th (33-64), a 32nd (65-96), a 64th (97-127). Every change is faded (2 ms), so it never clicks:
    // in and out of it, from one size to the next (the old piece fades out, then the new one in), at the piece's
    // ends. A repeated piece is a little softer, as it piles up loud bits.
    if (memory_l_ && stutter == 0 && wet_ <= 0.0f) {   // off: the mix only kept (in two parts round the end)
        uint32_t w = write_;
        for (uint32_t done = 0; done < frames;) {
            uint32_t n = frames - done;
            n = n < kMemory - w ? n : kMemory - w;
            float *const ml = memory_l_ + w, *const mr = memory_r_ + w;
            const float *const l = left + done, *const r = right + done;
            for (uint32_t i = 0; i < n; i++) ml[i] = l[i], mr[i] = r[i];
            done += n;
            w = w + n < kMemory ? w + n : 0;
        }
        write_ = w;
        loop_length_ = 0;
        stutter_was_ = 0;
    } else if (memory_l_) {
        constexpr uint32_t edge = 96;
        if (stutter > 0) {
            const int size = (stutter - 1) / 32;
            if (stutter_was_ == 0 || loop_length_ == 0) {          // starts: this piece
                loop_size_ = size;
                loop_length_ = piece(sixteenth, size);
                loop_start_ = (write_ + kMemory - loop_length_) % kMemory;
                loop_at_ = 0;
                swap_left_ = 0;
            } else if (size != loop_size_ && swap_left_ == 0) {
                swap_left_ = edge;                                  // the old piece fades out first
                swap_size_ = size;
            }
        }
        stutter_was_ = stutter;
        const float target = stutter > 0 ? 1.0f : 0.0f, step = 1.0f / float(edge);
        for (uint32_t i = 0; i < frames; i++) {
            memory_l_[write_] = left[i];
            memory_r_[write_] = right[i];
            write_ = (write_ + 1) % kMemory;
            wet_ = wet_ < target ? (wet_ + step > target ? target : wet_ + step) : (wet_ - step < target ? target : wet_ - step);
            if (wet_ <= 0.0f) { if (stutter == 0) loop_length_ = 0; continue; }
            if (loop_length_ == 0) continue;
            const uint32_t at = (loop_start_ + loop_at_) % kMemory;
            const uint32_t left_to_go = loop_length_ - loop_at_;
            float g = 0.85f;
            if (loop_at_ < edge) g *= float(loop_at_) / float(edge);
            if (left_to_go < edge) g *= float(left_to_go) / float(edge);
            if (swap_left_ > 0) {
                g *= float(swap_left_) / float(edge);
                if (--swap_left_ == 0) {                            // faded out: the new piece, from now
                    loop_size_ = swap_size_;
                    loop_length_ = piece(sixteenth, loop_size_);
                    loop_start_ = (write_ + kMemory - loop_length_) % kMemory;
                    loop_at_ = 0;
                }
            }
            left[i] = left[i] * (1.0f - wet_) + memory_l_[at] * g * wet_;
            right[i] = right[i] * (1.0f - wet_) + memory_r_[at] * g * wet_;
            loop_at_ = (loop_at_ + 1) % loop_length_;
        }
    }
    // TRITURE: driven, fewer samples (held), fewer steps.
    if (crush > 0) {
        const float c = float(crush) * (1.0f / 127.0f), drive = 1.0f + 4.0f * c, makeup = 1.0f / (1.0f + 0.8f * c);
        const int hold = 1 + int(c * c * 12.0f);
        const float steps = exp2(10.0f - 7.0f * c), back = makeup / steps;
        int count = hold_count_;
        float hl = held_[0], hr = held_[1];
        for (uint32_t i = 0; i < frames; i++) {
            if (++count >= hold) {
                count = 0;
                hl = float(int(soft_clip(left[i] * drive) * steps)) * back;
                hr = float(int(soft_clip(right[i] * drive) * steps)) * back;
            }
            left[i] = hl;
            right[i] = hr;
        }
        hold_count_ = count, held_[0] = hl, held_[1] = hr;
    }
    // FILTRE: below 0 a low-pass coming down to about 100 Hz, above 0 a high-pass going up to about 7 kHz.
    if (filter != 0) {
        const bool low = filter < 0;
        const float amount = float(low ? -filter : filter) * (1.0f / 64.0f);
        const float hz = low ? 18000.0f * exp2(-7.5f * amount) : 30.0f * exp2(7.8f * amount);
        const float g = tan_pi(clamp(hz, 20.0f, 18000.0f) / kRate), k = 2.0f - 2.0f * 0.35f;
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        float *side[2] = {left, right};
        const float lp = low ? 1.0f : 0.0f, hp = 1.0f - lp;
        for (int s = 0; s < 2; s++) {
            float *const o = side[s];
            float c1 = ic1_[s], c2 = ic2_[s];
            for (uint32_t i = 0; i < frames; i++) {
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

float Blur::process(Side &s, float x) {
    // The tail coming round, darkened, with the new sound: then smeared by the all-passes.
    const float back = s.tail[s.tail_at];
    s.low += 0.22f * (back - s.low);
    float v = x + 0.6f * s.low;
    for (int k = 0; k < kStages; k++) {
        const float d = s.line[k][s.at[k]];
        const float w = v + 0.62f * d;
        s.line[k][s.at[k]] = w;
        v = d - 0.62f * w;
        if (++s.at[k] >= s.size[k]) s.at[k] = 0;
    }
    s.tail[s.tail_at] = v;
    if (++s.tail_at >= s.tail_size) s.tail_at = 0;
    return v;
}

void Blur::process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames) {
    for (uint32_t i = 0; i < frames; i++) {
        out_l[i] += 0.7f * process(side_[0], in_l[i]);
        out_r[i] += 0.7f * process(side_[1], in_r[i]);
    }
}

bool Dub::init() {
    delay_.init(1.5f, kRate);
    tape_.init(kRate);
    return true;
}

void Dub::process(float *left, float *right, uint32_t frames, float dub, float beat) {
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

void Comb::process(float *left, float *right, uint32_t frames, int amount, float hz) {
    using namespace enaga::dsp;
    const float target = float(amount) * (1.0f / 127.0f);
    if (target <= 0.0f && wet_ <= 0.0f) return;
    const float period = clamp(float(ENAGA_SAMPLE_RATE) / (hz > 1.0f ? hz : 130.8f), 8.0f, float(kLine - 4));
    const int whole = int(period);
    const float frac = period - float(whole), from = wet_, step = (target - from) / float(frames);
    float *const side[2] = {left, right};
    constexpr int mask = kLine - 1;
    for (int c = 0; c < 2; c++) {
        float *const d = line_[c], *const x = side[c];
        int at = at_;
        float w = from;
        for (uint32_t i = 0; i < frames; i++) {
            const float a0 = d[(at - whole) & mask], a1 = d[(at - whole - 1) & mask];
            const float back = a0 + frac * (a1 - a0);
            const float g = 0.55f + 0.4f * w;        // the ring: longer as it turns up
            const float y = x[i] + g * back;
            d[at] = soft_clip(y);                    // (never runs away)
            x[i] = x[i] + w * (y * (1.0f - g) * 1.6f - x[i]);   // towards the comb, level kept about the same
            at = (at + 1) & mask;
            w += step;
        }
        if (c == 1) at_ = at, wet_ = w;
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

