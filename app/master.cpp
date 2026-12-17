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
    for (uint32_t i = 0; i < frames; i++) {
        const float l = left[i], r = right[i];
        const float al = l < 0.0f ? -l : l, ar = r < 0.0f ? -r : r, peak = al > ar ? al : ar;
        // The loudest of the next kLook frames (held that long), and the gain it needs, glided to.
        if (peak >= hold_) { hold_ = peak; hold_left_ = kLook; }
        else if (hold_left_ > 0 && --hold_left_ == 0) hold_ = peak;
        const float want = hold_ > kCeiling ? kCeiling / hold_ : 1.0f;
        gain_ += (want - gain_) * (want < gain_ ? kAttack : kRelease);
        const float dl = delay_l_[at_], dr = delay_r_[at_];
        delay_l_[at_] = l;
        delay_r_[at_] = r;
        at_ = at_ + 1 < kLook ? at_ + 1 : 0;
        float ol = dl * gain_, or_ = dr * gain_;
        ol = ol > kCeiling ? kCeiling : ol < -kCeiling ? -kCeiling : ol;   // (a safety: never past it)
        or_ = or_ > kCeiling ? kCeiling : or_ < -kCeiling ? -kCeiling : or_;
        left[i] = ol;
        right[i] = or_;
    }
}

namespace {
// log2 of x > 0, near enough for a level (0.01 at worst).
float log2_of(float x) {
    uint32_t bits;
    __builtin_memcpy(&bits, &x, 4);
    const float e = float(int((bits >> 23) & 255u) - 127);
    bits = (bits & 0x7fffffu) | 0x3f800000u;
    float m;
    __builtin_memcpy(&m, &bits, 4);
    return e + (-0.34484843f * m + 2.02466578f) * m - 0.67487759f;
}
}  // namespace

void Color::process(float *left, float *right, uint32_t frames, int vowel, int radio, int vinyl, int ring) {
    using namespace enaga::dsp;
    float *side[2] = {left, right};
    if (vowel > 0) {
        // A E I O U (and back to A), their first two formants; between two, both glide.
        static const float kF1[6] = {730, 530, 270, 570, 300, 730}, kF2[6] = {1090, 1840, 2290, 840, 870, 1090};
        const float at = float(vowel - 1) * (5.0f / 31.0f);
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
        const float a = float(radio) * (1.0f / 32.0f);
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
        const float a = float(vinyl) * (1.0f / 32.0f);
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
        const float a = float(ring) * (1.0f / 32.0f);
        const float w = 6.2831853f * 30.0f * exp2(4.3f * a) / kRate, c = 1.0f - 0.5f * w * w, sn = w;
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
    // The compressor: the level (fast up, slow down); every 16 frames, the gain it wants, glided to.
    const float a = float(comp) * (1.0f / 32.0f);
    const float threshold = -5.0f * a;                          // in octaves of level (6 dB each): to -30 dB
    const float slope = 1.0f - 1.0f / (1.0f + 5.0f * a);        // ratio 1:1 to 6:1
    const float makeup = -threshold * slope * 0.6f;
    // Past half way it lets go faster and faster (150 ms to 20 ms): the mix breathes, it pumps.
    const float release = comp > 16 ? 0.00014f + float(comp - 16) * (0.00086f / 16.0f) : 0.00014f;
    for (uint32_t i = 0; i < frames; i++) {
        const float l = left[i], r = right[i];
        if (comp > 0) {
            const float peak = (l < 0.0f ? -l : l) > (r < 0.0f ? -r : r) ? (l < 0.0f ? -l : l) : (r < 0.0f ? -r : r);
            env_ += (peak > env_ ? 0.004f : release) * (peak - env_);    // 5 ms up, 150 ms (to 20) down
            if ((count_++ & 15u) == 0) {
                const float over = log2_of(env_ + 1e-6f) - threshold;
                want_ = exp2((over > 0.0f ? -over * slope : 0.0f) + makeup);
            }
        } else {
            want_ = 1.0f;
        }
        gain_ += (want_ - gain_) * 0.01f;
        left[i] = l * gain_;
        right[i] = r * gain_;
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
        const float drive = 6.0f * exp2(float(limit - 1) * (4.4f / 31.0f));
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
        for (int s = 0; s < 2; s++)
            for (uint32_t i = 0; i < frames; i++) {
                const float x = side[s][i];
                low_[s] += kLowG * (x - low_[s]);
                high_[s] += kHighG * (x - high_[s]);
                side[s][i] = x + gl * low_[s] + gh * (x - high_[s]);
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
    // eighth note (1-8), a 16th (9-16), a 32nd (17-24), a 64th (25-32). Every change is faded (2 ms), so it never clicks:
    // in and out of it, from one size to the next (the old piece fades out, then the new one in), at the piece's
    // ends. A repeated piece is a little softer, as it piles up loud bits.
    if (memory_l_) {
        constexpr uint32_t edge = 96;
        if (stutter > 0) {
            const int size = (stutter - 1) / 8;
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
        const float c = float(crush) * (1.0f / 32.0f), drive = 1.0f + 4.0f * c, makeup = 1.0f / (1.0f + 0.8f * c);
        const int hold = 1 + int(c * c * 12.0f);
        const float steps = exp2(10.0f - 7.0f * c);
        for (uint32_t i = 0; i < frames; i++) {
            if (++hold_count_ >= hold) {
                hold_count_ = 0;
                held_[0] = float(int(soft_clip(left[i] * drive) * steps)) / steps * makeup;
                held_[1] = float(int(soft_clip(right[i] * drive) * steps)) / steps * makeup;
            }
            left[i] = held_[0];
            right[i] = held_[1];
        }
    }
    // FILTRE: below 0 a low-pass coming down to about 100 Hz, above 0 a high-pass going up to about 7 kHz.
    if (filter != 0) {
        const bool low = filter < 0;
        const float amount = float(low ? -filter : filter) * (1.0f / 16.0f);
        const float hz = low ? 18000.0f * exp2(-7.5f * amount) : 30.0f * exp2(7.8f * amount);
        const float g = tan_pi(clamp(hz, 20.0f, 18000.0f) / kRate), k = 2.0f - 2.0f * 0.35f;
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        float *side[2] = {left, right};
        for (int s = 0; s < 2; s++)
            for (uint32_t i = 0; i < frames; i++) {
                const float v0 = side[s][i];
                const float v3 = v0 - ic2_[s];
                const float v1 = a1 * ic1_[s] + a2 * v3;
                const float v2 = ic2_[s] + a2 * ic1_[s] + a3 * v3;
                ic1_[s] = 2.0f * v1 - ic1_[s];
                ic2_[s] = 2.0f * v2 - ic2_[s];
                side[s][i] = low ? v2 : v0 - k * v1 - v2;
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

}  // namespace easydaw
