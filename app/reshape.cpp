#include "reshape.hpp"

#include <new>

#include "reshape_loops.h"
#include "voice.hpp"

namespace easydaw {

namespace {
constexpr uint32_t kMostPeriods = 16u * 48000u / kPitchHop;
constexpr uint32_t kMostMarks = 16384;
constexpr float kPadUnder = 0.76f, kGrain = 0.68f;       // TENU, dirty: the pad under its grains
double placed(double at) { return double(int64_t(at + 0.5)); }   // (on a point: an attack is copied, not resampled)
float magnitude(float x) { return x < 0.0f ? -x : x; }
template <typename T> bool take(T *&p, uint32_t n) { return p || (p = new (std::nothrow) T[n]) != nullptr; }
}  // namespace

bool Reshaper::init() {
    if (window_) return true;
    if (!fft_.init(kSize)) return false;
    const bool ok = take(now_, kSize) && take(was_, kSize) && take(spec_, kSize) && take(turn_, kSize) && take(power_, kSize / 2 + 1) &&
                    take(add_, kSize) && take(mid_, kMid + 64) && take(table_, (EASYDAW_PHASES + 1) * EASYDAW_TAPS) && take(own_, kSize) &&
                    take(mark_, kMostMarks) && take(period_tab_, kMostPeriods) && take(lap_, kSize) && take(wide_, 2 * kSize + 2 * kHalfBand) && take(window_, kSize);
    if (!ok) return false;
    enaga::dsp::Fft::hann(window_, kSize);
    float sum = 0.0f;                                  // a low-pass at 12 kHz: half its points are 0
    for (int k = 0; k < (kHalfBand + 1) / 2; k++) {
        const float t = float(2 * k + 1), w = 0.5f + 0.5f * enaga::dsp::sin_turns(0.25f + 0.5f * t / float(kHalfBand + 1));
        half_band_[k] = ((k & 1) ? -1.0f : 1.0f) / (enaga::dsp::pi * t) * w, sum += 2.0f * half_band_[k];
    }
    for (float &h : half_band_) h *= 0.5f / sum;
    return true;
}

float Reshaper::piece(int64_t from, uint32_t n, float *to) const {
    int64_t a = from < 0 ? -from : 0, b = int64_t(n_) - from;
    a = a > int64_t(n) ? int64_t(n) : a, b = b > int64_t(n) ? int64_t(n) : b < a ? a : b;
    for (int64_t i = 0; i < a; i++) to[i] = 0.0f;
    if (b > a) __builtin_memcpy(to + a, in_ + from + a, uint32_t(b - a) * sizeof(float));
    for (int64_t i = b; i < int64_t(n); i++) to[i] = 0.0f;
    return 0.0f;
}

void Reshaper::begin(const float *in, uint32_t n, const Shape &shape, float *out, uint32_t max, const uint16_t *periods) {
    in_ = in, out_ = out, n_ = n, shape_ = shape;
    want_ = length(n, shape);
    want_ = want_ > max ? max : want_;
    pitch_ = enaga::dsp::semitones(float(shape.semitones));
    rate_ = shape.stretch * pitch_;
    made_ = 0, mid_n_ = 0, frame_ = -1, mid_out_ = 0, from_ = 0.0, hit_at_ = 0, laid_ = 0, body_ = 0;
    grain_at_ = grain_hit_ = 0;
    for (Grain &g : grain_) g.n = 0;
    busy_ = n > 1 && want_ > 0;
    // The way back to the pitch asked: a low-pass at the narrower of both rates, 32 points, 128 places between two of them.
    const bool cloud = shape.way == Shape::kHeld && shape.dirty;
    read_by_ = cloud ? 0.5f * pitch_ : pitch_;
    cut_ = read_by_ > 1.0f ? 0.94f / read_by_ : 0.94f;
    for (int k = 0; k < EASYDAW_TAPS / 2 - 1; k++) mid_[k] = 0.0f;
    mid_n_ = EASYDAW_TAPS / 2 - 1;
    read_ = 0.0;
    for (int i = 0; i < kSize; i++) add_[i] = 0.0f, was_[i] = 0.0f, spec_[i] = 0.0f;
    cloud_half_ = false;
    if (cloud) frame_ = 0;
    given_ = periods;
    stage_ = kTable, stage_at_ = 0;                    // (the rest of it a little at a time: step)
    voice_out_ = trip_end_ = 0.0, trip_ = 0;
    const float longer = magnitude(enaga::dsp::log2(shape.stretch)) * 0.5f, higher = magnitude(float(shape.semitones)) * (1.0f / 24.0f);
    pushed_ = longer > higher ? longer : higher;
    note_on_ = false, mark_at_ = 0, dice_ = 1, mark_was_ = high_was_[0] = high_was_[1] = 0xffffffffu;
}

// What a result needs first, a little at a time (a millisecond at most): with a loaded song playing, the main context must be back
// to the sound's own jobs soon.
void Reshaper::prepare() {
    if (stage_ == kTable) {
        const int to = int(stage_at_) + 8 < EASYDAW_PHASES + 1 ? int(stage_at_) + 8 : EASYDAW_PHASES + 1;
        make_table(int(stage_at_), to);
        stage_at_ = uint32_t(to);
        if (to > EASYDAW_PHASES) stage_ = kLoudest, stage_at_ = 0, top_ = 0.0f;
    } else if (stage_ == kLoudest) find_loudest();
    else if (stage_ == kFindHits) find_hits();
    else if (stage_ == kPeriods) {                     // (of a drum's sound: a voice's, a loop's are known)
        constexpr uint32_t some = 2;
        const uint32_t to = stage_at_ + some < periods_ ? stage_at_ + some : periods_;
        find_pitch(in_ + stage_at_ * kPitchHop, n_ - stage_at_ * kPitchHop, period_tab_ + stage_at_, to - stage_at_);
        stage_at_ = to;
        if (to == periods_) start_marks();
    } else find_marks();
}
void Reshaper::make_table(int from, int to) {
    for (int p = from; p < to; p++) {
        float *h = table_ + p * EASYDAW_TAPS, sum = 0.0f;
        for (int k = 0; k < EASYDAW_TAPS; k++) {
            const float t = float(k - (EASYDAW_TAPS / 2 - 1)) - float(p) / float(EASYDAW_PHASES), a = enaga::dsp::pi * cut_ * t;
            const float w = 0.5f + 0.5f * enaga::dsp::sin_turns(0.25f + t / float(EASYDAW_TAPS));
            h[k] = (magnitude(t) < 1e-4f ? 1.0f : enaga::dsp::sin_turns(0.5f * cut_ * t) / a) * w;
            sum += h[k];
        }
        for (int k = 0; k < EASYDAW_TAPS; k++) h[k] /= sum;
    }
}

// Where the hits start: 1.3 ms blocks of what is sharp in the sound, one well over the 20 ms before it.
void Reshaper::find_loudest() {                        // (roughly)
    const uint32_t blocks = n_ / kBlock, to = stage_at_ + 8 * kSomeBlocks < blocks ? stage_at_ + 8 * kSomeBlocks : blocks;
    float top = top_;
    for (uint32_t b = stage_at_; b < to; b += 8) {
        const float *x = in_ + b * kBlock;
        float e = 0.0f;
        for (uint32_t i = 1; i < kBlock; i++) { const float d = x[i] - 0.9f * x[i - 1]; e += d * d; }
        top = e > top ? e : top;
    }
    top_ = top, stage_at_ = to;
    if (to < blocks) return;
    stage_ = kFindHits, stage_at_ = 0, hits_ = 0, quiet_ = 40, sharp_ = last_ = 0.0f;
    for (float &p : past_) p = 0.0f;
}
void Reshaper::find_hits() {
    const uint32_t blocks = n_ / kBlock, to = stage_at_ + kSomeBlocks < blocks ? stage_at_ + kSomeBlocks : blocks;
    float sum = sharp_, last = last_;
    for (uint32_t b = stage_at_; b < to && hits_ < kMostHits; b++) {
        const float *x = in_ + b * kBlock;
        float e = 0.0f;
        for (uint32_t i = 0; i < kBlock; i++) { const float d = x[i] - 0.9f * last; e += d * d, last = x[i]; }
        if (quiet_ >= 40 && e > 0.003f * top_ && e > 6.0f * (sum * (1.0f / 16.0f))) {
            // Its very start, within the block before and this one: where it first goes over a tenth of its peak.
            const uint32_t from = b > 0 ? (b - 1) * kBlock : 0;
            float peak = 0.0f;
            uint32_t at = from;
            for (uint32_t i = from; i < (b + 1) * kBlock; i++) peak = magnitude(in_[i]) > peak ? magnitude(in_[i]) : peak;
            while (at < b * kBlock && magnitude(in_[at]) < 0.15f * peak) at++;
            hit_[hits_++] = at > 96 ? at - 96 : 0;      // (2 ms before)
            quiet_ = 0;
        }
        quiet_++;
        sum += e - past_[b & 15], past_[b & 15] = e;
        sum = sum < 0.0f ? 0.0f : sum;
    }
    sharp_ = sum, last_ = last, stage_at_ = to;
    if (to < blocks && hits_ < kMostHits) return;
    if (hits_ == 0 || hit_[0] > 0) {                   // what comes before the first one: a piece of its own
        for (uint32_t i = hits_ < kMostHits ? hits_ : kMostHits - 1; i > 0; i--) hit_[i] = hit_[i - 1];
        hit_[0] = 0, hits_ += hits_ < kMostHits ? 1 : 0;
    }
    hit_[hits_] = n_;
    if (shape_.way != Shape::kVoice) { stage_ = kReady; return; }
    periods_ = n_ / kPitchHop < kMostPeriods ? n_ / kPitchHop : kMostPeriods;
    if (given_) __builtin_memcpy(period_tab_, given_, periods_ * sizeof(uint16_t));
    if (given_ || periods_ == 0) start_marks(); else stage_ = kPeriods, stage_at_ = 0;
}

// The dirty VOIX and TENU can come out louder: what goes over 0.8 is bent under 1 (the card keeps no more).
void Reshaper::soften(uint32_t from) {
    if (!shape_.dirty || shape_.way == Shape::kHits) return;
    for (uint32_t i = from; i < made_; i++) {
        const float over = magnitude(out_[i]) - 0.8f;
        if (over > 0.0f) out_[i] = (0.8f + over / (1.0f + 5.0f * over)) * (out_[i] < 0.0f ? -1.0f : 1.0f);
    }
}

// n points at the pitch the sound was read at: brought back to the one asked, into out_.
void Reshaper::emit(const float *x, uint32_t n) {
    const uint32_t from = made_;
    if (read_by_ == 1.0f || shape_.way == Shape::kVoice) {
        const uint32_t m = want_ - made_ < n ? want_ - made_ : n;
        __builtin_memcpy(out_ + made_, x, m * sizeof(float));
        made_ += m;
        soften(from);
        busy_ = made_ < want_;
        return;
    }
    __builtin_memcpy(mid_ + mid_n_, x, n * sizeof(float));
    mid_n_ += n;
    const float room = float(mid_n_) - float(EASYDAW_TAPS) - 1.0f - float(read_);
    if (room <= 0.0f) return;
    uint32_t m = uint32_t(room / read_by_);
    m = want_ - made_ < m ? want_ - made_ : m;
    easydaw_resampled(mid_, table_, out_ + made_, m, float(read_), read_by_);
    made_ += m, read_ += double(m) * double(read_by_);
    const uint32_t done = uint32_t(read_);
    for (uint32_t i = done; i < mid_n_; i++) mid_[i - done] = mid_[i];
    mid_n_ -= done, read_ -= double(done);
    rest();
    if (shape_.way == Shape::kHeld && shape_.dirty) lay_grains(from), lay_over(from);
    soften(from);
    busy_ = made_ < want_;
}

// The time goes at the sound's own speed for the 40 ms after a hit (an attack, a consonant stays one), the rest makes up for it.
double Reshaper::kept(uint32_t hit, double longer) const {
    const double gap = double(hit_[hit + 1]) - double(hit_[hit]), room = gap * longer;
    const double keep = gap / 3.0 < room / 3.0 ? gap / 3.0 : room / 3.0;
    return keep > 1920.0 ? 1920.0 : keep;
}
double Reshaper::where(double out, double longer) {
    while (hit_at_ + 1 < hits_ && placed(double(hit_[hit_at_ + 1]) * longer) <= out) hit_at_++;
    const double a = double(hit_[hit_at_]), gap = double(hit_[hit_at_ + 1]) - a, room = gap * longer, gone = out - placed(a * longer);
    const double keep = kept(hit_at_, longer);
    if (gone <= keep || room - keep < 1.0) return a + gone;
    return a + keep + (gone - keep) * (gap - keep) / (room - keep);
}

// The attacks of the points out[at, at + n) as they were recorded, over what TENU made of them: joined in 4 ms just before, then
// back to TENU's, which by then plays the very same points.
void Reshaper::lay_attacks(float *x, uint32_t at, uint32_t n) {
    constexpr double lap = 192.0;
    for (uint32_t i = 0; i < n; i++) {
        const double o = double(at + i);
        while (laid_ + 1 < hits_ && placed(double(hit_[laid_ + 1]) * double(rate_)) - lap <= o) laid_++;
        const double gone = o - placed(double(hit_[laid_]) * double(rate_)), keep = kept(laid_, double(rate_));
        if (gone >= keep) continue;
        const float t = gone < 0.0 ? float((gone + lap) / lap) : gone < 0.5 * keep ? 1.0f : float((keep - gone) / (0.5 * keep));
        const int64_t in = int64_t(hit_[laid_]) + int64_t(gone);
        const float own = in >= 0 && in < int64_t(n_) ? in_[in] : 0.0f;
        x[i] += (own - x[i]) * t;
    }
}

// TENU. Two looks at the sound, a hop apart: how far each peak turned between them is how far it turns in the result; the
// bins round a peak turn with it, so that a note stays one note.
void Reshaper::step_held() {
    const int j = frame_++;
    const uint32_t hit = hit_at_;
    double centre = j < 0 ? double(j) * double(kHop) : where(double(j) * double(kHop), double(rate_));
    const bool fresh = j <= 0 || hit_at_ != hit;       // (a hit: as it was)
    if (rate_ > 1.0f && hit_at_ + 1 < hits_) {         // not into the next hit: it would be heard before its time
        const double gap = double(hit_[hit_at_ + 1] - hit_[hit_at_]), room = gap / 3.0 < 1200.0 ? gap / 3.0 : 1200.0, last = double(hit_[hit_at_ + 1]) - room;
        if (centre > last) centre = last - double((j * 5) & 7) * 0.04 * room;   // (never the very same look twice)
    }
    const int64_t at = int64_t(centre) - kSize / 2;
    piece(at - kHop, kSize, own_);
    easydaw_windowed(own_, window_, was_, kSize);
    fft_.forward(was_, was_);
    rest();
    piece(at, kSize, own_);
    easydaw_windowed(own_, window_, now_, kSize);
    fft_.forward(now_, now_);
    rest();
    constexpr int half = kSize / 2;
    const float low = now_[0], high = now_[1];
    now_[1] = 0.0f;
    easydaw_powers(now_, power_, half);
    int start = 0;
    int k = 1;
    float turn_re = 1.0f, turn_im = 0.0f;
    int peak = -1;
    auto fill = [&](int to) {
        for (int i = start; i < to; i++) turn_[2 * i] = turn_re, turn_[2 * i + 1] = turn_im;
        start = to;
    };
    if (!fresh) {
        for (k = 2; k < half - 2; k++) {
            const float p = power_[k];
            if (!(p > power_[k - 1] && p >= power_[k + 1] && p > power_[k - 2] && p >= power_[k + 2])) continue;
            if (peak >= 0) fill((peak + k + 1) / 2);
            peak = k;
            const float a = spec_[2 * k], b = spec_[2 * k + 1], c = was_[2 * k], s = was_[2 * k + 1];
            const float re = a * c + b * s, im = b * c - a * s, size = re * re + im * im;
            if (size > 1e-20f) {
                const float g = 1.0f / enaga::dsp::sqrt(size);
                turn_re = re * g, turn_im = im * g;
            } else turn_re = 1.0f, turn_im = 0.0f;
        }
    }
    fill(half);
    rest();
    easydaw_turned(now_, turn_, spec_, half);
    spec_[0] = low, spec_[1] = high;
    fft_.inverse(spec_, own_);
    rest();
    spec_[1] = 0.0f;
    easydaw_add_times(add_, own_, window_, 8.0f * float(kHop) / (3.0f * float(kSize)), kSize);
    if (j >= kSize / kHop / 2) {
        __builtin_memcpy(own_, add_, kHop * sizeof(float));
        lay_attacks(own_, uint32_t(j - kSize / kHop / 2) * kHop, kHop);
        rest();
        emit(own_, kHop);
    }
    for (int i = 0; i < kSize - kHop; i++) add_[i] = add_[i + kHop];
    for (int i = kSize - kHop; i < kSize; i++) add_[i] = 0.0f;
}

// FRAPPE. Each hit as it was recorded, its tail with it, at its new place: more time is silence, less leaves the tail's end out.
void Reshaper::step_moved(uint32_t a, uint32_t b, uint32_t first, uint32_t end) {
    const uint32_t gap = b - a;
    float *x = own_;
    if (body_ == 0) {                                  // (a short lap from what the last one still played)
        body_ = gap, fade_ = end - first <= gap ? 0 : gap / 4 < 1440 ? gap / 4 : 1440;
        const uint32_t m = end - mid_out_ < 96 ? end - mid_out_ : 96;
        const bool ringing = hit_at_ > 0 && uint32_t(from_) < a;   // (cut by this hit; else it had gone out)
        piece(a, m, x);
        if (ringing) piece(int64_t(from_), m, now_);
        for (uint32_t i = 0; i < m && hit_at_ > 0; i++) {
            const float t = (float(i) + 0.5f) / float(m), was = ringing ? now_[i] : 0.0f;
            x[i] = was + (x[i] - was) * t;
        }
        emit(x, m);
        mid_out_ += m, from_ = double(a + m);
        return;
    }
    const uint32_t gone = mid_out_ - first, left = end - mid_out_;
    uint32_t m = left < 1024 ? left : 1024;
    if (gone < body_) {
        m = body_ - gone < m ? body_ - gone : m;
        piece(int64_t(from_), m, x);
        for (uint32_t i = 0; i < m; i++) {
            const uint32_t to_go = body_ - gone - i;
            if (to_go < fade_) x[i] *= float(to_go) / float(fade_);
        }
        from_ += double(m);
    } else for (uint32_t i = 0; i < m; i++) x[i] = 0.0f;
    emit(x, m);
    mid_out_ += m;
}

// TENU, dirty: how loud each frequency is, and nothing of when: every look at the sound is laid with its waves shifted at random,
// so that nothing repeats and the notes melt into a pad. No other note is added (simon). At 24 kHz, for looks
// of 170 ms; in two goes each.
void Reshaper::step_cloud() {
    constexpr int half = kSize / 2, hop = kSize / 4;
    if (!cloud_half_) {
        double centre = double(frame_) * double(2 * hop) / double(rate_);
        while (hit_at_ + 1 < hits_ && double(hit_[hit_at_ + 1]) <= centre) hit_at_++;
        {                                              // (the hits themselves not in the pad: neither before their time nor blurred after)
            const double a = double(hit_[hit_at_]), b = double(hit_[hit_at_ + 1]), far = b - a < 8192.0 ? 0.5 * (b - a) : 4096.0;
            centre = centre < a + far ? a + far : centre > b - far ? b - far : centre;
        }
        const int64_t at = int64_t(centre) - kSize;
        piece(at - kHalfBand, 2 * kSize + 2 * kHalfBand, wide_);
        for (int i = 0; i < kSize; i++) {              // every other point, what is over 12 kHz taken off first
            if ((i & 511) == 511) rest();
            const float *x = wide_ + 2 * i + kHalfBand;
            float y = 0.5f * x[0];
            for (int k = 0; k < (kHalfBand + 1) / 2; k++) y += half_band_[k] * (x[2 * k + 1] + x[-2 * k - 1]);
            own_[i] = y;
        }
        easydaw_windowed(own_, window_, now_, kSize);
        rest();
        fft_.forward(now_, now_);
        cloud_half_ = true;
        return;
    }
    cloud_half_ = false;
    now_[0] = now_[1] = 0.0f;
    for (int i = 0; i < kSize; i++) spec_[i] = 0.0f;
    for (int k = 1; k < half; k++) {
        if ((k & 255) == 0) rest();
        const float re = now_[2 * k], im = now_[2 * k + 1];
        dice_ = dice_ * 1664525u + 1013904223u;
        const float t = float(dice_ >> 16) * (1.0f / 65536.0f), c = enaga::dsp::sin_turns(t + 0.25f), d = enaga::dsp::sin_turns(t);
        const float x = re * c - im * d, y = re * d + im * c;
        spec_[2 * k] = x, spec_[2 * k + 1] = y;
    }
    rest();
    fft_.inverse(spec_, own_);
    rest();
    {                                                  // (this look's notes start with their hit, not before)
        const float cut = float(0.5 * double(hit_[hit_at_]) * double(rate_) - double(frame_ * hop - half));
        const int n = cut < 0.0f ? 0 : cut > float(kSize) ? kSize : int(cut);
        for (int i = 0; i < n; i++) own_[i] = 0.0f;
        for (int i = n; i < n + 48 && i < kSize && n > 0; i++) own_[i] *= float(i - n) * (1.0f / 48.0f);
    }
    easydaw_add_times(add_, own_, window_, 1.333f, kSize);
    if (frame_++ >= half / hop) emit(add_, hop);
    for (int i = 0; i < kSize - hop; i++) add_[i] = add_[i + hop];
    for (int i = kSize - hop; i < kSize; i++) add_[i] = 0.0f;
}

// Grains of the recording over the pad, to be heard as such (simon): each its own length, place and level,
// one or two at a time, soft, never the same twice. None holds a hit: those are lay_over's.
void Reshaper::lay_grains(uint32_t from) {
    const double longer = double(shape_.stretch);
    for (uint32_t i = from; i < made_; i++) out_[i] *= kPadUnder;
    while (grain_at_ < made_) {
        const double o = double(grain_at_);
        while (grain_hit_ + 1 < hits_ && placed(double(hit_[grain_hit_ + 1]) * longer) <= o) grain_hit_++;
        const double a = double(hit_[grain_hit_]), b = double(hit_[grain_hit_ + 1]);
        const float n = 3000.0f + 4400.0f * dice(), read = n * pitch_;
        const double low = a + ((b - a) * 0.25 < 1920.0 ? (b - a) * 0.25 : 1920.0), high = b - double(read) - 96.0;
        double at = o / longer + double((dice() - 0.5f) * 9600.0f - 0.5f * read);
        at = at < low ? low + double(dice()) * 0.25 * (high - low) : at > high ? high - double(dice()) * 0.25 * (high - low) : at;
        const float level = kGrain * (0.6f + 0.8f * dice());
        if (high > low) for (Grain &g : grain_) if (g.n == 0) {
            g.first = grain_at_, g.n = uint32_t(n), g.in = at, g.level = level;
            break;
        }
        grain_at_ += 2600 + uint32_t(4000.0f * dice());
    }
    for (Grain &g : grain_) {
        if (g.n == 0) continue;
        uint32_t i = from > g.first ? from : g.first;
        const uint32_t end = g.first + g.n < made_ ? g.first + g.n : made_;
        const float turn = 1.0f / float(g.n);          // (in and out slowly: no grain knocks)
        while (i < end) {
            const uint32_t m = end - i < 256 ? end - i : 256;
            const double in = g.in + double(i - g.first) * double(pitch_);
            const int64_t whole = int64_t(in);
            piece(whole - (EASYDAW_TAPS / 2 - 1), uint32_t(float(m) * pitch_) + EASYDAW_TAPS + 4, wide_);
            easydaw_resampled(wide_, table_, own_, m, float(in - double(whole)), pitch_);
            for (uint32_t k = 0; k < m; k++) {
                const float t = float(i - g.first + k) * turn, d = t * (1.0f - t) * 4.0f;
                out_[i + k] += own_[k] * g.level * d * d;
            }
            i += m;
            rest();
        }
        if (g.first + g.n <= made_) g.n = 0;
    }
}

// The attacks as they were recorded (at the pitch asked), over the pad: sharp to the ear (simon), then melting into it.
void Reshaper::lay_over(uint32_t from) {
    constexpr float lap = 96.0f;
    const double longer = double(shape_.stretch);
    while (from < made_) {
        while (laid_ + 1 < hits_ && placed(double(hit_[laid_ + 1]) * longer) - double(lap) <= double(from)) laid_++;
        const double first = placed(double(hit_[laid_]) * longer), next = laid_ + 1 < hits_ ? placed(double(hit_[laid_ + 1]) * longer) - double(lap) : double(want_);
        const float gap = float(hit_[laid_ + 1] - hit_[laid_]), own = 0.9f * gap / pitch_, room = float(next - first);
        float keep = own < room ? own : room;
        keep = keep > 9600.0f ? 9600.0f : keep;        // (0.2 s, going out from a third of it on)
        const float gone = float(double(from) - first);
        uint32_t m = made_ - from < 256 ? made_ - from : 256;
        m = double(from + m) > next && next > double(from) ? uint32_t(next - double(from)) : m;
        m = m < 1 ? 1 : m;
        if (gone < keep) {
            const float at = gone * pitch_ + lap * pitch_;   // (from the lap's start: never under 0)
            const uint32_t whole = uint32_t(at);
            piece(int64_t(hit_[laid_]) - int64_t(lap * pitch_) + int64_t(whole) - (EASYDAW_TAPS / 2 - 1), uint32_t(float(m) * pitch_) + EASYDAW_TAPS + 4, wide_);
            easydaw_resampled(wide_, table_, own_, m, at - float(whole), pitch_);
            for (uint32_t i = 0; i < m; i++) {
                const float g = gone + float(i);
                float d = g < 0.0f ? (g + lap) / lap : g < 0.33f * keep ? 1.0f : (keep - g) / (0.67f * keep);
                d = d < 0.0f ? 0.0f : d > 1.0f ? 1.0f : d;
                const float pad = g < 0.0f ? 1.0f - d : enaga::dsp::sqrt(1.0f - d * d);
                out_[from + i] = out_[from + i] * pad + own_[i] * d;
            }
        }
        from += m;
        rest();
    }
}

// FRAPPE, dirty. A hit is copied as it is while it rings; what is left until the next one is made longer in 30 ms pieces, each
// joined where it goes on best; less time, by the same pieces, some left out.
void Reshaper::step_hits() {
    const uint32_t a = hit_[hit_at_], b = hit_[hit_at_ + 1];
    const double out_a = double(a) * rate_, out_b = double(b) * rate_;
    const uint32_t first = uint32_t(out_a + 0.5), end = uint32_t(out_b + 0.5);
    if (mid_out_ >= end) {
        if (hit_at_ + 1 < hits_) { hit_at_++, body_ = 0; return; }
        for (uint32_t i = 0; i < 512; i++) own_[i] = 0.0f;   // (past the end: silence until all is out)
        emit(own_, 512);
        return;
    }
    if (!shape_.dirty) { step_moved(a, b, first, end); return; }
    if (body_ == 0) {                                  // how long it rings: down to a tenth (20 dB), or three quarters of the way
        const uint32_t gap = b - a, most = gap - gap / 4;
        float peak = 0.0f, level = 0.0f;
        uint32_t i = 0;
        for (; i + 256 <= gap && i < most; i += 256) {
            float p = 0.0f;
            for (uint32_t k = 0; k < 256; k++) p = magnitude(in_[a + i + k]) > p ? magnitude(in_[a + i + k]) : p;
            peak = p > peak ? p : peak;
            level = p > level * 0.7f ? p : level * 0.7f;
            if (i >= 1440 && level < 0.1f * peak) break;
        }
        body_ = rate_ >= 1.0f ? i + 1 : (end - first) / 2 < 1440 ? (end - first) / 2 + 1 : 1440;   // (less time: its attack, the rest squeezed)
        // Joined to what was playing: a short lap into the hit's start.
        uint32_t m = end - mid_out_ < 96 ? end - mid_out_ : 96;
        float tail[96];
        piece(int64_t(from_), m, tail);
        piece(a, m, own_);
        if (hit_at_ > 0) for (uint32_t i2 = 0; i2 < m; i2++) { const float t = (float(i2) + 0.5f) / float(m); own_[i2] = tail[i2] + (own_[i2] - tail[i2]) * t; }
        emit(own_, m);
        mid_out_ += m, from_ = double(a + m);
        return;
    }
    const uint32_t gone = mid_out_ - first;
    if (gone < body_) {                                // the hit itself
        uint32_t m = body_ - gone < 1024 ? body_ - gone : 1024;
        m = end - mid_out_ < m ? end - mid_out_ : m;
        piece(int64_t(from_), m, own_);
        emit(own_, m);
        mid_out_ += m, from_ += double(m);
        return;
    }
    // The rest: from the end of the hit to the next, spread over the time there is.
    const double in_from = double(a + body_), in_left = double(b) - in_from, out_left = double(end - first) - double(body_);
    const double ideal = in_from + (out_left > 1.0 ? double(gone - body_) * in_left / out_left : 0.0);
    // Where near there the sound goes on best from what was just played: by the sound a quarter as fast, then to the point.
    // Never as far as the next hit (heard before its time, it would sound twice).
    const int64_t want = int64_t(from_);
    const uint32_t room = b - (a + body_), size = room < 2 * kLap ? 2 * kLap : room < kSplice + kLap ? room - kLap : kSplice;
    const uint32_t m = end - mid_out_ < size ? end - mid_out_ : size;
    const int64_t last = int64_t(b) - int64_t(m) - (end - mid_out_ > m ? int64_t(kLap) : 0);
    int64_t best = int64_t(ideal);
    best = best > last - int64_t(kReach) ? last - int64_t(kReach) : best;
    best = best < 0 ? 0 : best;
    {
        static_assert(kLap % 16 == 0 && kLap + 2 * kReach + 64 <= kSize);
        piece(want, kLap, now_);
        piece(best - kReach, kLap + 2 * kReach + 16, was_);
        constexpr uint32_t q = kLap / 4, lags = 2 * kReach / 4;
        easydaw_quarter(now_, spec_, q);
        easydaw_quarter(was_, turn_, q + lags);
        easydaw_match(spec_, turn_, q, power_, lags);
        float own = 1e-9f, top = -1e30f;
        for (uint32_t i = 0; i < q; i++) own += turn_[i] * turn_[i];
        uint32_t at = lags / 2;
        for (uint32_t l = 0; l < lags; l++) {
            const float s = power_[l] * magnitude(power_[l]);
            if (s > top * own) top = s / own, at = l;
            own += turn_[l + q] * turn_[l + q] - turn_[l] * turn_[l];
            own = own < 1e-9f ? 1e-9f : own;
        }
        const uint32_t lo = at * 4 > 4 ? at * 4 - 4 : 0;
        easydaw_match(now_, was_ + lo, kLap, power_, 9);
        uint32_t fine = 0;
        for (uint32_t l = 1; l < 9; l++) fine = power_[l] > power_[fine] ? l : fine;
        best += int64_t(lo + fine) - int64_t(kReach);
    }
    piece(best, m, own_);
    const uint32_t lap = m < kLap ? m : kLap;
    for (uint32_t i = 0; i < lap; i++) { const float t = (float(i) + 0.5f) / float(kLap); own_[i] = now_[i] + (own_[i] - now_[i]) * t; }
    emit(own_, m);
    mid_out_ += m, from_ = double(best) + double(m);
}

float Reshaper::period_at(float at, bool *voiced) const {
    uint32_t i = uint32_t(at * (1.0f / float(kPitchHop)));
    i = i < periods_ ? i : periods_ ? periods_ - 1 : 0;
    const float p = periods_ ? 0.25f * float(period_tab_[i]) : 0.0f;
    *voiced = p > 0.0f;
    return p > 0.0f ? p : 480.0f;
}

// VOIX: a mark at each of the voice's periods, each placed where the wave looks most like the one before.
void Reshaper::start_marks() { stage_ = kMarks, marks_ = 0, mark_next_ = 0.0f, mark_voiced_ = false; }
void Reshaper::find_marks() {
    float at = mark_next_;
    bool was = mark_voiced_;
    for (int some = 16; some > 0 && at < float(n_) && marks_ < kMostMarks; some--) {
        bool voiced;
        const float p = period_at(at, &voiced);
        uint32_t here = uint32_t(at);
        if (voiced && !was) {                          // the voice starts: on its first peak
            float top = 0.0f;
            const uint32_t to = here + uint32_t(p) < n_ ? here + uint32_t(p) : n_;
            for (uint32_t i = uint32_t(at); i < to; i++) if (magnitude(in_[i]) > top) top = magnitude(in_[i]), here = i;
        } else if (voiced && marks_ > 0) {
            const int64_t before = int64_t(mark_[marks_ - 1]);
            const uint32_t half = uint32_t(p * 0.5f) & ~15u, reach = uint32_t(p * 0.12f) + 2, size = half < 16 ? 16 : half;
            piece(before - size / 2, size, now_);
            piece(int64_t(at) - size / 2 - reach, size + 2 * reach + 8, was_);
            easydaw_match(now_, was_, size, power_, 2 * reach + 1);
            uint32_t best = reach;
            for (uint32_t l = 0; l <= 2 * reach; l++) best = power_[l] > power_[best] ? l : best;
            here = uint32_t(int64_t(at) + int64_t(best) - int64_t(reach));
        }
        mark_[marks_++] = here;
        at = float(here) + p;
        was = voiced;
    }
    mark_next_ = at, mark_voiced_ = was;
    if (at >= float(n_) || marks_ >= kMostMarks) stage_ = kReady;
}

// The dirty VOIX's place in the sound: its own, or a trip of 60 to 250 ms, backwards or from a little before.
float Reshaper::tripped(double out, float in_at) {
    if (out >= trip_end_) {
        const bool one = dice() < 0.08f + 0.38f * pushed_;
        trip_end_ = out + double(2900.0f + 9000.0f * dice());
        trip_out_ = out, trip_in_ = in_at, trip_ = !one ? 0 : dice() < 0.5f ? -1 : 1;
        if (trip_ == 1) trip_in_ -= 3000.0f + 7000.0f * dice();
    }
    if (trip_ == 0) return in_at;
    const float gone = float(out - trip_out_), at = trip_in_ + (trip_ < 0 ? -gone : gone);
    return at < 0.0f ? 0.0f : at;
}
// The grain's resonances moved, its note the same: smaller for a voice put higher, larger for one put lower or made longer.
uint32_t Reshaper::throat(uint32_t half) {
    const float by = enaga::dsp::semitones((shape_.semitones > 0 ? 1.0f : -1.0f) * (2.0f + 6.0f * pushed_));
    const uint32_t wide = by > 1.0f ? uint32_t(float(half) / by) : half;
    constexpr int pad = EASYDAW_TAPS;
    __builtin_memcpy(own_ + pad, now_, 2 * half * sizeof(float));
    for (int i = 0; i < pad; i++) own_[i] = own_[pad + 2 * half + i] = 0.0f;
    const float at = float(pad + half) - float(wide) * by - float(EASYDAW_TAPS / 2 - 1);
    easydaw_resampled(own_, table_, now_, 2 * wide, at < 0.0f ? 0.0f : at, by);
    return wide;
}
// The grain bent as in a small amplifier, no louder; what is left to multiply it by.
float Reshaper::drive(uint32_t n, float by) {
    const float peak = easydaw_loudest(now_, n);
    float was = 0.0f, is = 0.0f;
    easydaw_bent(now_, own_, n, by / (peak + 1e-6f), &was, &is);
    __builtin_memcpy(now_, own_, n * sizeof(float));
    return enaga::dsp::sqrt((was + 1e-9f) / (is + 1e-9f));
}

// VOIX. Grains two periods long, each laid a period of the new pitch after the last. Each is the two periods round its place in
// the sound, mixed by how near they are: the wave goes from one to the next as it did, only slower, and none is heard twice.
// Breath and consonants: never the same piece twice in a row either, a little further each time.
// The dirty one: on the nearest note at once (no fifth nor octave added: simon), its throat another size than the voice's, driven,
// hoarse, and it trips: backwards for a moment, or a few syllables' bits again. All of it more the further the settings are pushed.
void Reshaper::lay_grain() {
    double &out = voice_out_;
    float in_at = float(where(out, double(shape_.stretch)));
    if (shape_.dirty) in_at = tripped(out, in_at);
    while (mark_at_ > 0 && float(mark_[mark_at_]) > in_at) mark_at_--;
    while (mark_at_ + 2 < marks_ && float(mark_[mark_at_ + 1]) <= in_at) mark_at_++;
    const float m0 = marks_ ? float(mark_[mark_at_]) : 0.0f, m1 = mark_at_ + 1 < marks_ ? float(mark_[mark_at_ + 1]) : m0 + 480.0f;
    bool voiced, next_voiced;
    const float p0 = period_at(m0, &voiced), p1 = period_at(m1, &next_voiced);
    float t = (in_at - m0) / (m1 - m0);
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    const bool both = voiced && next_voiced;
    const bool second = !both && t > 0.5f;
    const float p = both ? p0 + (p1 - p0) * t : second ? p1 : p0;
    float here = second ? m1 : m0;
    const bool sung = second ? next_voiced : voiced;
    const uint32_t half = uint32_t(p);
    if (!sung) {                                   // (unvoiced: where it is, and not twice the same)
        const uint32_t mark = uint32_t(here);
        if (mark == mark_was_) {
            dice_ = dice_ * 1664525u + 1013904223u;
            here += float(int32_t(dice_ >> 16) % 900 - 450);
        }
        mark_was_ = mark;
    }
    float next = sung ? p / pitch_ : p;
    if (shape_.dirty && sung) {                    // on the nearest note (until it is clearly on the next)
        const float is = 12.0f * enaga::dsp::log2(48000.0f / (next * 440.0f)), off = is - note_;
        if (!note_on_ || off > 0.65f || off < -0.65f) note_ = float(int32_t(is + 200.5f) - 200), note_on_ = true;
        next = 48000.0f / (440.0f * enaga::dsp::semitones(note_));
    } else note_on_ = false;
    piece(int64_t(here) - half, 2 * half, now_);
    if (both) {
        if (shape_.stretch * pitch_ > 1.02f || shape_.dirty) {     // its highs, more breath than note: another period's near there each time
            uint32_t other = mark_at_;
            for (int tries = 0; tries < 4; tries++) {
                dice_ = dice_ * 1664525u + 1013904223u;
                other = mark_at_ + (dice_ >> 16) % 6;
                other = other < 2 ? 0 : other - 2;
                bool there = false;
                if (other < marks_) (void)period_at(float(mark_[other]), &there);
                if (there && other != high_was_[0] && other != high_was_[1]) break;
                other = mark_at_;
            }
            high_was_[1] = high_was_[0], high_was_[0] = other;
            const uint32_t n = 2 * half;
            piece(int64_t(m0) - half - 8, n + 16, spec_);
            piece(int64_t(m1) - half - 8, n + 16, turn_);
            easydaw_between(spec_, turn_, t, own_, n + 16);
            piece(int64_t(mark_[other]) - half - 8, n + 16, was_);
            easydaw_lows(own_, now_, n);
            easydaw_lows(was_, power_, n);
            const float mine = easydaw_highs(spec_ + 8, now_, own_, n), its = easydaw_highs(was_ + 8, power_, turn_, n);
            const float g = enaga::dsp::sqrt((mine + 1e-9f) / (its + 1e-9f));   // (about: for its level)
            easydaw_add_level(now_, turn_, g > 2.0f ? 2.0f : g, n);
        } else {
            piece(int64_t(m1) - half, 2 * half, was_);
            easydaw_between(now_, was_, t, own_, 2 * half);
            __builtin_memcpy(now_, own_, 2 * half * sizeof(float));
        }
    }
    float loud = enaga::dsp::sqrt(next / p);          // (about as loud as it was; far apart, no louder than a little)
    loud = loud > 1.2f ? 1.2f : loud;
    uint32_t wide = half;
    float late = 0.0f;
    if (shape_.dirty) {
        if (sung) wide = throat(half), loud *= enaga::dsp::sqrt(float(half) / float(wide)), late = (dice() - 0.5f) * (0.02f + 0.10f * pushed_) * next;
        loud *= drive(2 * wide, 1.4f + 5.8f * pushed_);
    }
    easydaw_picked(window_, lap_, 2 * wide, float(kSize) / float(2 * wide));
    const int64_t to = int64_t(out + double(late)) - int64_t(wide) - int64_t(mid_out_);
    const uint32_t skip = to < 0 ? uint32_t(-to) : 0;
    if (skip < 2 * wide) easydaw_add_times(add_ + (to < 0 ? 0 : to), now_ + skip, lap_ + skip, loud, 2 * wide - skip);
    out += double(next);
}

void Reshaper::step_voice() {
    for (int done = 0; done < 4 && voice_out_ - double(mid_out_) < double(kSize - 2048); done++) lay_grain();
    const double safe = voice_out_ - 1024.0 - double(mid_out_);   // (the longest period: 16 ms, 800)
    if (safe < 64.0) return;
    const uint32_t m = uint32_t(safe) < 1024 ? uint32_t(safe) : 1024;
    emit(add_, m);
    mid_out_ += m;
    for (int i = 0; i < kSize - int(m); i++) add_[i] = add_[i + m];
    for (int i = kSize - int(m); i < kSize; i++) add_[i] = 0.0f;
}

bool Reshaper::step() {
    if (!busy_) return false;
    if (stage_ != kReady) { prepare(); return true; }
    if (shape_.way == Shape::kHeld && shape_.dirty) step_cloud();
    else if (shape_.way == Shape::kHeld) step_held();
    else if (shape_.way == Shape::kHits) step_hits();
    else step_voice();
    return busy_;
}

}  // namespace easydaw
