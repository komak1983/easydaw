#include "recorder.hpp"

namespace easydaw {

namespace {

constexpr float kStartLevel = 0.02f;      // about -34 dB: a sound has started
constexpr float kQuietLevel = 0.01f;      // below this, it is quiet again
constexpr float kSilent = 1e-4f;

float magnitude(float x) { return x < 0.0f ? -x : x; }

}  // namespace

bool Recorder::init() {
    static_assert(kRing >= kLoopMaxFrames, "the longest take fits");
    buffer_ = new float[kRing];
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
        state_ = rolls_ && buffer_ ? kRolling : at_once_ && buffer_ ? kRecording : kWaiting;
        arms_seen_ = arms_heard_;                      // last: main sees the new state with it
    }
    const bool stop = stops_ != stops_heard_;
    stops_heard_ = stops_;
    if (stop) state_ = state_ == kRecording ? kDone : state_ == kWaiting || state_ == kRolling ? kIdle : int(state_);

    float peak = 0.0f;
    if (state_ == kRolling) {
        float *const ring = buffer_;
        const uint32_t from = length_;
        for (uint32_t i = 0; i < frames; i++) {
            const float x = 0.5f * (in[2 * i] + in[2 * i + 1]), m = magnitude(x);
            ring[(from + i) & (kRing - 1)] = x;
            peak = m > peak ? m : peak;
        }
        length_ = from + frames;                       // last: main reads what is before it
        level_ = peak;
        return;
    }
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

// Where the sound to keep begins: past the click of the key that started the recording. The recording runs from the
// press, and the microphone hears the key: a burst of a few ms in the first 0.4 s with nothing for 135 ms after it.
// Such a burst is left out when a sound follows it (the level is then judged on what follows: a loud click no
// longer hides a soft voice); alone, it is the sound (a tap recorded on purpose). Returns the frame the search
// starts from (0: all of it).
static uint32_t past_key_click(const float *in, uint32_t frames) {
    constexpr uint32_t kEarly = 19200, kBurst = 720, kAfter = 7200;   // 0.4 s; 15 ms; 150 ms
    uint32_t from = 0;
    for (int tries = 0; tries < 4; tries++) {
        float peak = 0.0f;
        for (uint32_t i = from; i < frames; i++)
            if (magnitude(in[i]) > peak) peak = magnitude(in[i]);
        if (peak < kSilent) break;
        const float gate = peak * (1.0f / 16.0f);
        uint32_t first = from;
        while (first < frames && magnitude(in[first]) < gate) first++;
        if (first >= kEarly || first + kAfter >= frames) break;
        bool alone = true;                             // nothing between 15 and 150 ms after it
        for (uint32_t i = first + kBurst; i < first + kAfter && alone; i++) alone = magnitude(in[i]) < gate;
        if (!alone) break;
        float later = 0.0f;                            // and a sound after it (else the burst is all there is)
        for (uint32_t i = first + kAfter; i < frames; i++)
            if (magnitude(in[i]) > later) later = magnitude(in[i]);
        if (later < kSilent || later < peak * (1.0f / 32.0f)) break;
        from = first + kBurst;
    }
    return from;
}

// A noise there from the very start (the hand on the key, the input settling), gone before the sound (simon's take: 0.3 s of it,
// then 0.15 s of nothing, then the voice). Left out when it begins within 40 ms, is over within 0.6 s, is followed by 80 ms of
// quiet at least, and the sound after it is 3 times as strong at least: a first word, or a breath that runs into one, stays.
// Judged without the rumble below 150 Hz, 10 ms at a time. Returns the frame the search starts from (0: all of it).
static uint32_t past_first_noise(const float *in, uint32_t frames) {
    constexpr uint32_t kPiece = 480, kPieces = 90, kQuietPieces = 8, kOver = 60;   // (0.9 s looked at first)
    if (frames < kPiece * kPieces) return 0;
    float strong[kPieces], low = in[0], low2 = 0.0f, top = 0.0f;
    const uint32_t pieces = frames / kPiece;
    for (uint32_t p = 0; p < pieces; p++) {
        float sum = 0.0f;
        for (uint32_t i = p * kPiece; i < (p + 1) * kPiece; i++) {
            low += 0.0196f * (in[i] - low);                // (twice a one-pole at 150 Hz, taken off)
            const float x = in[i] - low;
            low2 += 0.0196f * (x - low2);
            sum += (x - low2) * (x - low2);
        }
        if (p < kPieces) strong[p] = sum;
        top = sum > top ? sum : top;
    }
    const float quiet = top * (1.0f / 256.0f), loud = top * (1.0f / 9.0f);   // (energies: 1/16 and 1/3 of its level)
    uint32_t p = 0;
    while (p < 4 && strong[p] < quiet) p++;
    if (p == 4) return 0;                              // (nothing at the start)
    uint32_t still = 0, end = 0;                       // the quiet pieces up to here; where the first long quiet ends
    for (bool over = false; p < kPieces && strong[p] < loud; p++) {
        still = strong[p] < quiet ? still + 1 : 0;
        if (still == 1 && end == 0 && p > kOver) return 0;   // (too long for that: it is the sound)
        if (end != 0 && still == 0) over = true;       // (what comes next, however soft, is kept)
        if (still >= kQuietPieces && !over) end = p + 1;
    }
    if (end == 0 || p == kPieces) return 0;            // (no quiet after it, or nothing strong soon after)
    return (end - 3) * kPiece;                         // (30 ms before the quiet's end: a soft beginning is kept)
}

// The same at the other end: stopped by hand, the recording ends on the key's click, and the silence before it was kept (simon). A
// burst of 15 ms at most in the last 150 ms, nothing for 135 ms before it, is left out. A recording that ended by itself has
// half a second of quiet there: its last sound, however short, is never taken for a click. Returns the end of the search.
static uint32_t before_key_click(const float *in, uint32_t from, uint32_t frames) {
    constexpr uint32_t kLate = 7200, kBurst = 720, kBefore = 7200;
    float peak = 0.0f;
    if (frames < from + kLate + kBefore) return frames;
    for (uint32_t i = from; i < frames - kLate - kBefore; i++)   // (what is before both, the sound)
        if (magnitude(in[i]) > peak) peak = magnitude(in[i]);
    if (peak < kSilent) return frames;
    const float gate = peak * (1.0f / 16.0f);
    uint32_t last = frames - 1;
    while (last >= frames - kLate && magnitude(in[last]) < gate) last--;
    if (last < frames - kLate) return frames;          // (no click)
    for (uint32_t i = last - kBefore; i + kBurst < last; i++) if (magnitude(in[i]) >= gate) return frames;
    return last - kBurst;
}

uint32_t trim(const float *in, uint32_t frames, float *out, uint32_t max) {
    uint32_t from = past_first_noise(in, frames);
    from += past_key_click(in + from, frames - from);
    frames = before_key_click(in, from, frames);
    float peak = 0.0f;
    for (uint32_t i = from; i < frames; i++)
        if (magnitude(in[i]) > peak) peak = magnitude(in[i]);
    if (peak < kSilent) return 0;

    const float gate = peak * (1.0f / 16.0f);
    uint32_t first = from, last = frames - 1;
    while (first < frames && magnitude(in[first]) < gate) first++;
    while (last > first && magnitude(in[last]) < gate) last--;
    first = first > from + 96 ? first - 96 : from;                    // 2 ms before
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

uint32_t keep_in_time(const float *in, uint32_t frames, float *out, uint32_t max, int32_t shift, float *given) {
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
    if (given) *given = gain;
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
