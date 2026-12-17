#include "recorder.hpp"

namespace easydaw {

namespace {

constexpr float kStartLevel = 0.02f;      // about -34 dB: a sound has started
constexpr float kQuietLevel = 0.01f;      // below this, it is quiet again
constexpr float kSilent = 1e-4f;

float magnitude(float x) { return x < 0.0f ? -x : x; }

}  // namespace

bool Recorder::init() {
    buffer_ = new float[kVoiceMaxFrames];
    return buffer_ != nullptr;
}

void Recorder::process(const float *in, uint32_t frames) {
    if (cancels_ != cancels_heard_) {
        cancels_heard_ = cancels_;
        state_ = kIdle;
    }
    if (arms_ != arms_heard_) {
        arms_heard_ = arms_;
        length_ = 0;
        quiet_ = 0;
        heard_ = false;
        state_ = at_once_ && buffer_ ? kRecording : kWaiting;
        arms_seen_ = arms_heard_;                      // last: main sees the new state with it
    }
    const bool stop = stops_ != stops_heard_;
    stops_heard_ = stops_;
    if (stop) state_ = state_ == kRecording ? kDone : state_ == kWaiting ? kIdle : int(state_);

    float peak = 0.0f;
    for (uint32_t i = 0; i < frames; i++) {
        const float x = 0.5f * (in[2 * i] + in[2 * i + 1]);
        const float m = magnitude(x);
        if (m > peak) peak = m;
        if (state_ == kWaiting) {
            preroll_[preroll_at_] = x;
            preroll_at_ = (preroll_at_ + 1) % kPreroll;
            if (m > kStartLevel && buffer_) {          // it starts: the pre-roll first, then this frame on
                uint32_t n = 0;
                for (uint32_t k = 0; k < kPreroll; k++) buffer_[n++] = preroll_[(preroll_at_ + k) % kPreroll];
                length_ = n;
                quiet_ = 0;
                heard_ = true;
                state_ = kRecording;
            }
        } else if (state_ == kRecording) {
            buffer_[length_] = x;
            length_ = length_ + 1;
            if (m > kStartLevel) heard_ = true;
            quiet_ = m < kQuietLevel && heard_ ? quiet_ + 1 : 0;   // the quiet before the sound doesn't end it
            if (length_ >= limit_ || quiet_ >= quiet_end_) state_ = kDone;
        }
    }
    level_ = peak;
}

uint32_t trim(const float *in, uint32_t frames, float *out, uint32_t max) {
    float peak = 0.0f;
    for (uint32_t i = 0; i < frames; i++)
        if (magnitude(in[i]) > peak) peak = magnitude(in[i]);
    if (peak < kSilent) return 0;

    const float gate = peak * (1.0f / 16.0f);
    uint32_t first = 0, last = frames - 1;
    while (first < frames && magnitude(in[first]) < gate) first++;
    while (last > first && magnitude(in[last]) < gate) last--;
    first = first > 96 ? first - 96 : 0;                              // 2 ms before
    last = last + 1440 < frames ? last + 1440 : frames - 1;          // 30 ms after
    uint32_t n = last - first + 1;
    if (n > max) n = max;

    const float gain = 0.9f / peak;
    const uint32_t fade_in = 96, fade_out = n > 960 ? 960 : n;
    for (uint32_t i = 0; i < n; i++) {
        float g = gain;
        if (i < fade_in) g *= float(i) / float(fade_in);
        if (i >= n - fade_out) g *= float(n - 1 - i) / float(fade_out);
        out[i] = in[first + i] * g;
    }
    return n;
}

uint32_t keep_in_time(const float *in, uint32_t frames, float *out, uint32_t max, int32_t shift) {
    float peak = 0.0f;
    for (uint32_t i = 0; i < frames; i++)
        if (magnitude(in[i]) > peak) peak = magnitude(in[i]);
    if (peak < kSilent) return 0;
    const float gate = peak * (1.0f / 16.0f);
    uint32_t last = frames - 1;
    while (last > 0 && magnitude(in[last]) < gate) last--;
    last = last + 1440 < frames ? last + 1440 : frames - 1;          // 30 ms after
    const uint32_t skip = shift < 0 ? uint32_t(-shift) : 0, pad = shift > 0 ? uint32_t(shift) : 0;
    if (skip > last) return 0;
    uint32_t n = pad + (last + 1 - skip);
    if (n > max) n = max;
    const float gain = 0.9f / peak;
    const uint32_t fade_in = 96, fade_out = n > 960 ? 960 : n;
    for (uint32_t i = 0; i < n; i++) {
        if (i < pad) { out[i] = 0.0f; continue; }
        const uint32_t k = i - pad;
        float g = gain;
        if (k < fade_in) g *= float(k) / float(fade_in);
        if (i >= n - fade_out) g *= float(n - 1 - i) / float(fade_out);
        out[i] = in[skip + k] * g;
    }
    return n;
}

uint32_t fit_loop(const float *in, uint32_t frames, float *out, uint32_t max, uint32_t beat) {
    float peak = 0.0f;
    for (uint32_t i = 0; i < frames; i++)
        if (magnitude(in[i]) > peak) peak = magnitude(in[i]);
    if (peak < kSilent || beat == 0) return 0;
    const float gate = peak * (1.0f / 16.0f);
    uint32_t first = 0;
    while (first < frames && magnitude(in[first]) < gate) first++;
    first = first > 96 ? first - 96 : 0;
    const uint32_t have = frames - first;
    uint32_t beats = (have + beat / 2) / beat;
    if (beats < 1) beats = 1;
    while (beats > 1 && beats * beat > max) beats--;
    const uint32_t n = beats * beat < max ? beats * beat : max;
    const uint32_t kept = have < n ? have : n;
    const float gain = 0.9f / peak;
    const uint32_t fade_in = 96, fade_out = kept > 480 ? 480 : kept;
    for (uint32_t i = 0; i < n; i++) {
        if (i >= kept) { out[i] = 0.0f; continue; }
        float g = gain;
        if (i < fade_in) g *= float(i) / float(fade_in);
        if (i >= kept - fade_out) g *= float(kept - 1 - i) / float(fade_out);
        out[i] = in[first + i] * g;
    }
    return n;
}

}  // namespace easydaw
