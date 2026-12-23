#include "recorder.hpp"

namespace easydaw {

namespace {

constexpr float kStartLevel = 0.02f;      // about -34 dB: a sound has started
constexpr float kQuietLevel = 0.01f;      // below this, it is quiet again
constexpr uint32_t kTick = 200;           // (frames of quiet a louder one takes back)
constexpr float kSilent = 1e-4f;

float magnitude(float x) { return x < 0.0f ? -x : x; }

}  // namespace

bool Recorder::init() {
    static_assert(kRing >= kLoopMaxFrames, "the longest take fits");
    buffer_ = new float[kRing];
    return buffer_ != nullptr;
}

// The built-in microphone hears the case: the hand's rumble, below any voice, most of what was left between the words
// (simon's take: two thirds of its noise). Off from 70 Hz down, 12 dB an octave.
inline void Recorder::cut_rumble(float *x, uint32_t frames) {
    constexpr float b = 0.993541f, a1 = -1.987041f, a2 = 0.987124f;
    float z1 = rumble_[0], z2 = rumble_[1];
    for (uint32_t i = 0; i < frames; i++) {
        const float v = b * x[i], y = v + z1;
        z1 = z2 - 2.0f * v - a1 * y;
        z2 = v - a2 * y;
        x[i] = y;
    }
    rumble_[0] = z1, rumble_[1] = z2;
}

inline void Recorder::hear_room(const float *x, uint32_t frames) {
    float sum = 0.0f;
    for (uint32_t i = 0; i < frames; i++) sum += x[i] * x[i];
    room_sum_ += sum, room_count_ += frames;
    if (room_count_ < 4800) return;
    const float now = room_sum_ / float(room_count_), was = room_;
    room_sum_ = 0.0f, room_count_ = 0;
    if (rooms_heard_ != rooms_) { rooms_heard_ = rooms_; room_ = 0.0f; return; }
    if (now < 1e-11f) return;                  // (the input cut: not the room)
    const float up = was * 1.005f;             // (13 dB a minute: a long note is not the room)
    room_ = was <= 0.0f || now < up ? now : up;
}

void Gate::step(uint32_t there) {
    for (; known_ <= node_ + 1 && uint32_t(known_ + 1) * kPiece <= there; known_++) {
        float sum = 0.0f;
        const uint32_t at = from_ + uint32_t(known_) * kPiece;
        for (uint32_t i = 0; i < uint32_t(kPiece); i++) { const float x = x_[(at + i) & mask_]; sum += x * x; }
        if (sum >= loud_ * float(kPiece)) heard_ = known_;
    }
    was_ = next_;
    next_ = heard_ >= node_ - kHold ? 1.0f : next_ * kFall > kLow ? next_ * kFall : kLow;
    if (node_ == 0) was_ = next_;
    node_++;
}

void Gate::apply(float *buf, uint32_t at, uint32_t n, uint32_t there) {
    if (over_ <= 0.0f) return;
    while (n > 0) {
        const uint32_t piece = at / kPiece, in = at - piece * kPiece;
        while (node_ < int(piece) + 2) step(there);
        const uint32_t m = n < kPiece - in ? n : kPiece - in;
        const float by = (next_ - was_) * (1.0f / float(kPiece)), g = was_ + by * float(in);
        if (was_ < 1.0f || next_ < 1.0f)
            for (uint32_t i = 0; i < m; i++) buf[i] *= g + by * float(i);
        buf += m, at += m, n -= m;
    }
}

void Recorder::hush() {
    float peak = 0.0f;
    const uint32_t n = length_;
    for (uint32_t i = 0; i < n; i++) if (magnitude(buffer_[i]) > peak) peak = magnitude(buffer_[i]);
    if (!Gate::clear(peak, room_)) return;
    Gate g;
    g.begin(buffer_, 0xffffffffu, 0, room_);
    g.apply(buffer_, 0, n, n);
}

inline void Recorder::take_in(const float *in, uint32_t frames) {
    if (cancels_ != cancels_heard_) {
        cancels_heard_ = cancels_;
        state_ = kIdle;
    }
    if (arms_ != arms_heard_) {
        arms_heard_ = arms_;
        length_ = 0;
        quiet_ = 0;
        heard_ = false;
        top_ = 0.0f;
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
            const float x = in[i], m = magnitude(x);
            ring[(from + i) & (kRing - 1)] = x;
            peak = m > peak ? m : peak;
        }
        length_ = from + frames;                       // last: main reads what is before it
        meter(peak, 0.9995f);                          // (a clipped peak shown about 0.2 s after the last)
        return;
    }
    for (uint32_t i = 0; i < frames; i++) {
        const float x = in[i];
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
            // The quiet before the sound doesn't end it; a tick in the quiet after it takes a little back, not all of it
            // (a hand on the case kept simon's take going for 3 s): any sound that lasts does.
            quiet_ = !heard_ ? 0 : m < kQuietLevel ? quiet_ + 1 : quiet_ > kTick ? quiet_ - kTick : 0;
            if (length_ >= limit_ || quiet_ >= quiet_end_) state_ = kDone;
        }
    }
    meter(peak, 1.0f);
}

void Recorder::process(const float *in, uint32_t frames) {
    constexpr uint32_t kMost = 128;
    float one[kMost];
    for (; frames > 0;) {                      // (one job: once round)
        const uint32_t n = frames < kMost ? frames : kMost;
        for (uint32_t i = 0; i < n; i++) one[i] = 0.5f * (in[2 * i] + in[2 * i + 1]);
        if (no_rumble_) cut_rumble(one, n);    // (always: settled when a take begins)
        hear_room(one, n);
        take_in(one, n);
        in += 2 * n, frames -= n;
    }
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

// Where the sound begins, past what was heard while getting ready (simon: a noise as the microphone starts, the time to begin):
// the last long quiet (80 ms) before the first strong sound ends there, 30 ms kept of it for a soft beginning. Judged 10 ms at a
// time, without the rumble below 150 Hz. What is before that quiet is all softer (a third at most), and it must be a noise there
// from the start and over within 0.6 s, or knocks (30 ms at most, an eighth as strong); easy: anything, 150 ms or more before.
// 0: nothing to leave out, or not sure (a soft first word).
constexpr int kPiece = 480, kPieces = int(kLoopMaxFrames) / kPiece, kQuiet = 8;
static float strong[kPieces];                          // (main context only)
struct Heard { int pieces; float quiet, loud, knock; };   // (energies: 1/16, 1/3, 1/8 of the sound's level)

static Heard listen(const float *in, uint32_t frames) {
    constexpr int kStrongest = 8;
    float most[kStrongest] = {}, low = frames ? in[0] : 0.0f, low2 = 0.0f;
    const int pieces = int(frames) / kPiece < kPieces ? int(frames) / kPiece : kPieces;
    for (int p = 0; p < pieces; p++) {
        float sum = 0.0f;
        for (int i = p * kPiece; i < (p + 1) * kPiece; i++) {
            low += 0.0196f * (in[i] - low);            // (twice a one-pole at 150 Hz, taken off)
            const float x = in[i] - low;
            low2 += 0.0196f * (x - low2);
            sum += (x - low2) * (x - low2);
        }
        strong[p] = sum;
        for (int k = 0; k < kStrongest; k++)           // (the strongest, in order)
            if (sum > most[k]) { const float was = most[k]; most[k] = sum; sum = was; }
    }
    const float top = most[kStrongest - 1];            // held for 80 ms in all: a knock is not the sound
    return {top > 0.0f ? pieces : 0, top * (1.0f / 256.0f), top * (1.0f / 9.0f), top * (1.0f / 64.0f)};
}

static uint32_t past_hesitation(const float *in, uint32_t frames, bool easy) {
    const Heard h = listen(in, frames);
    const int pieces = h.pieces;
    const float quiet = h.quiet, loud = h.loud, knock = h.knock;
    int first = 0;
    while (first < pieces && strong[first] < loud) first++;
    if (first == pieces) return 0;
    int end = first, from = 0;                         // the quiet: from .. end
    for (;; end = from) {
        while (end > 0 && strong[end - 1] >= quiet) end--;
        for (from = end; from > 0 && strong[from - 1] < quiet;) from--;
        if (end - from >= kQuiet) break;
        if (from == 0) return 0;
    }
    bool sure = true, any = false;
    for (int p = 0; p < from;) {                       // each noise before it (less than 80 ms apart: one)
        if (strong[p] < quiet) { p++; continue; }
        int last = p;
        float peak = 0.0f;
        for (int q = p; q < from && q - last < kQuiet; q++) {
            if (strong[q] < quiet) continue;
            last = q, peak = strong[q] > peak ? strong[q] : peak;
        }
        any = true;
        if (!(p < 4 && last < 60) && !(last - p < 3 && peak < knock)) sure = false;
        p = last + 1;
    }
    if (!any || !(sure || (easy && end - from >= 15))) return 0;
    return uint32_t(end - 3) * kPiece;
}

// The same at the other end (simon: the hands busy, REC comes long after the last note, or the recording ends by itself): the
// sound dies away down to the room's own noise, then 30 ms. What comes after is left out when it is knocks, or a faint noise in
// the last 0.6 s (the hand on its way to REC); easy: any noise of 0.2 s at most, however strong if a second after the rest.
uint32_t sound_end(const float *in, uint32_t frames, bool easy) {
    const Heard h = listen(in, frames);
    const int pieces = h.pieces;
    auto before = [&](int p) { while (p >= 0 && strong[p] < h.loud) p--; return p; };   // the strong piece at or before p
    int last = before(pieces - 1);
    if (last < 0) return frames;
    while (easy) {
        int from = last;                               // the strong pieces at the end, close together
        for (int p = last; (p = before(p - 1)) >= 0 && from - p <= kQuiet;) from = p;
        const int was = before(from - 1);
        if (was < 0 || last - from >= 20 || from - was < 100) break;
        last = was;
    }
    int end = last + 1;
    for (int still = 0; still < kQuiet; end++) {
        if (end >= pieces) return frames;
        still = strong[end] < h.quiet ? still + 1 : 0;
    }
    end -= kQuiet;
    for (int p = end + kQuiet; p < pieces;) {          // each noise after it
        if (strong[p] < h.quiet) { p++; continue; }
        const int from = p;
        int to = p;
        float peak = 0.0f;
        for (; p < pieces && p - to < kQuiet; p++)
            if (strong[p] >= h.quiet) to = p, peak = strong[p] > peak ? strong[p] : peak;
        const int count = to - from + 1;
        const bool faint = peak < h.knock;
        if (!(faint && count <= 3) && !(faint && from >= pieces - 60) && !(easy && count <= 20)) return frames;
    }
    float room = h.quiet * 0.125f;                     // the room: the quietest 0.1 s after it
    for (int p = end; p + 10 <= pieces; p++) {
        float sum = 0.0f;
        for (int k = 0; k < 10; k++) sum += strong[p + k];
        room = sum * 0.1f < room ? sum * 0.1f : room;
    }
    const float gone = 4.0f * room > h.quiet * 0.004f ? 4.0f * room : h.quiet * 0.004f;   // (or 48 dB under the sound)
    while (end < pieces && strong[end] > gone && strong[end] < h.quiet) end++;
    const uint32_t n = uint32_t(end + 3) * kPiece;
    return n < frames ? n : frames;
}

uint32_t sound_start(const float *in, uint32_t frames, bool easy) {
    uint32_t from = past_hesitation(in, frames, easy), first;
    from += past_key_click(in + from, frames - from);
    float peak = 0.0f;
    for (uint32_t i = from; i < frames; i++)
        if (magnitude(in[i]) > peak) peak = magnitude(in[i]);
    if (peak < kSilent) return 0;
    for (first = from; first < frames && magnitude(in[first]) < peak * (1.0f / 24.0f);) first++;
    return first > from + 240 ? first - 240 : from;
}

uint32_t onto_notch(uint32_t start, uint32_t frames, uint32_t notches, int *notch) {
    *notch = 0;
    if (frames < 2 || start >= frames) return 0;
    const uint64_t place = uint64_t(start) * notches, whole = frames - 1;
    const uint32_t k = uint32_t(place / whole);
    if (k == 0 || k >= notches) return 0;
    *notch = int(k);
    return uint32_t((place - uint64_t(k) * whole) / (notches - k));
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

uint32_t trim(const float *in, uint32_t frames, float *out, uint32_t max, bool head) {
    uint32_t from = head ? 0 : past_hesitation(in, frames, false);
    from += past_key_click(in + from, frames - from);
    frames = before_key_click(in, from, frames);
    const uint32_t end = head ? frames : from + sound_end(in + from, frames - from, false);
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
    if (end < frames && end > first) last = end - 1;                 // (to where it has died away)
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
