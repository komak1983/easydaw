#include "master.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {
constexpr float kRate = float(ENAGA_SAMPLE_RATE);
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
    // eighth note (1-3), a 16th (4-6), a 32nd (7-9), a 64th (10).
    if (memory_l_) {
        if (stutter > 0) {
            const int size = (stutter - 1) / 3;
            const uint32_t length = uint32_t(clamp(sixteenth * 2.0f / float(1 << size), 240.0f, float(kMemory / 2)));
            if (stutter_was_ == 0 || (stutter_was_ - 1) / 3 != size) {
                loop_length_ = length;
                loop_start_ = (write_ + kMemory - length) % kMemory;
                loop_at_ = 0;
            }
        }
        stutter_was_ = stutter;
        for (uint32_t i = 0; i < frames; i++) {
            memory_l_[write_] = left[i];
            memory_r_[write_] = right[i];
            write_ = (write_ + 1) % kMemory;
            if (stutter > 0 && loop_length_ > 0) {
                const uint32_t at = (loop_start_ + loop_at_) % kMemory;
                // 2 ms fades at the loop's ends, so it doesn't click
                const uint32_t edge = 96, left_to_go = loop_length_ - loop_at_;
                float g = 1.0f;
                if (loop_at_ < edge) g = float(loop_at_) / float(edge);
                if (left_to_go < edge) g = float(left_to_go) / float(edge);
                left[i] = memory_l_[at] * g;
                right[i] = memory_r_[at] * g;
                loop_at_ = (loop_at_ + 1) % loop_length_;
            }
        }
    }
    // TRITURE: driven, fewer samples (held), fewer steps.
    if (crush > 0) {
        const float c = float(crush) * 0.1f, drive = 1.0f + 4.0f * c, makeup = 1.0f / (1.0f + 0.8f * c);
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
        const float amount = float(low ? -filter : filter) * 0.1f;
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
