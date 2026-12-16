#include "voice.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

constexpr float kRate = float(ENAGA_SAMPLE_RATE);
constexpr uint32_t kHop = 240;             // the level is measured every 5 ms
constexpr uint32_t kMaxHops = 6u * 48000u / kHop + 1;
constexpr uint32_t kMinGap = 20;           // slices at least 100 ms apart

float magnitude(float x) { return x < 0.0f ? -x : x; }

}  // namespace

void SliceVoice::start(const float *data, const volatile uint32_t *length, float from, float to, float ratio,
                       float velocity, float filter) {
    data_ = data;
    length_ = length;
    position_ = from;
    end_ = to;
    ratio_ = ratio;
    velocity_ = velocity;
    if (filter >= 0.999f) {
        lp_g_ = 0.0f;
    } else {
        const float hz = 150.0f * enaga::dsp::exp2(7.0f * enaga::dsp::clamp(filter, 0.0f, 1.0f));
        lp_g_ = 1.0f - enaga::dsp::exp(-2.0f * enaga::dsp::pi * hz / kRate);
    }
    lp1_ = lp2_ = 0.0f;
    age_ = 0;
    active_ = data && *length > 1 && to > from;
}

void SliceVoice::render_add(float *out, uint32_t frames) {
    if (!active_) return;
    const uint32_t length = *length_;
    const float end = end_ < float(length) - 1.0f ? end_ : float(length) - 1.0f;
    const float fade = 480.0f * ratio_;    // 10 ms of output before the end
    for (uint32_t i = 0; i < frames; i++) {
        if (position_ >= end) { active_ = false; return; }
        const uint32_t at = uint32_t(position_);
        const float t = position_ - float(at);
        float s = data_[at] + (data_[at + 1] - data_[at]) * t;
        if (end - position_ < fade) s *= (end - position_) / fade;
        position_ += ratio_;
        s *= velocity_;
        if (lp_g_ > 0.0f) {
            lp1_ += lp_g_ * (s - lp1_);
            lp2_ += lp_g_ * (lp1_ - lp2_);
            s = lp2_;
        }
        out[i] += s;
    }
    age_ += frames;
}

void find_slices(const float *data, uint32_t frames, uint32_t *starts, int count) {
    for (int i = 0; i < count; i++) starts[i] = 0;
    if (frames < uint32_t(count) * kHop * 2) {           // too short to cut by sound: equal parts
        for (int i = 0; i < count; i++) starts[i] = uint32_t(uint64_t(frames) * uint32_t(i) / uint32_t(count));
        return;
    }
    // The level every 5 ms, and how much it jumps.
    static float level[kMaxHops];
    const uint32_t hops = frames / kHop < kMaxHops ? frames / kHop : kMaxHops;
    float top = 0.0f;
    for (uint32_t h = 0; h < hops; h++) {
        float sum = 0.0f;
        for (uint32_t i = 0; i < kHop; i++) sum += magnitude(data[h * kHop + i]);
        level[h] = sum / float(kHop);
        if (level[h] > top) top = level[h];
    }
    // The strongest jumps, kMinGap apart, not at the very start.
    int found = 1;
    uint32_t chosen[16] = {0};
    bool taken[kMaxHops] = {};
    while (found < count) {
        float best = 0.0f;
        uint32_t at = 0;
        for (uint32_t h = 2; h < hops; h++) {
            const float jump = level[h] - 0.5f * (level[h - 1] + level[h - 2]);
            if (jump <= best || level[h] < 0.1f * top) continue;
            bool near = h < kMinGap;
            for (int k = 1; k < found && !near; k++) {
                const uint32_t c = chosen[k];
                near = (h > c ? h - c : c - h) < kMinGap;
            }
            if (near || taken[h]) continue;
            best = jump;
            at = h;
        }
        if (at == 0 || best < 0.05f * top) break;
        taken[at] = true;
        chosen[found++] = at;
    }
    for (int k = 0; k < found; k++) starts[k] = chosen[k] > 0 ? (chosen[k] - 1) * kHop : 0;   // 5 ms before
    // Too few: halve the longest slice until there are enough.
    while (found < count) {
        // sort what is there
        for (int a = 1; a < found; a++)
            for (int b = a; b > 0 && starts[b] < starts[b - 1]; b--) {
                const uint32_t tmp = starts[b];
                starts[b] = starts[b - 1];
                starts[b - 1] = tmp;
            }
        int longest = 0;
        uint32_t span = 0;
        for (int k = 0; k < found; k++) {
            const uint32_t end = k + 1 < found ? starts[k + 1] : frames;
            if (end - starts[k] > span) { span = end - starts[k]; longest = k; }
        }
        starts[found++] = starts[longest] + span / 2;
    }
    for (int a = 1; a < count; a++)
        for (int b = a; b > 0 && starts[b] < starts[b - 1]; b--) {
            const uint32_t tmp = starts[b];
            starts[b] = starts[b - 1];
            starts[b - 1] = tmp;
        }
}

}  // namespace easydaw
