#include "takes.hpp"

namespace easydaw {

namespace {

float size_of(float x) { return x < 0.0f ? -x : x; }
int32_t down(double x) {                       // (no libc: floor)
    const int32_t whole = int32_t(x);
    return double(whole) > x ? whole - 1 : whole;
}
uint32_t nearest(double x) { return x <= 0.0 ? 0u : uint32_t(x + 0.5); }
// Straight to `knee`, then rounder and rounder, never past 1.
float round_off(float x, float knee) {
    const float m = size_of(x);
    if (m <= knee) return x;
    const float room = 1.0f - knee, y = knee + room * (m - knee) / (m - knee + room);
    return x < 0.0f ? -y : y;
}
// A loop begins and ends at 0: 2 ms in, 5 ms out.
float edge(uint32_t at, uint32_t whole) {
    if (at < 96) return float(at) * (1.0f / 96.0f);
    return at + 240 > whole ? float(whole - 1 - at) * (1.0f / 240.0f) : 1.0f;
}
int allowed(int bars, int most, bool three) {  // the first length there is from `bars` on
    for (int n = 1; n <= 4; n++)
        if (n >= bars && n <= most && (three ? n == 1 || n == 3 : n != 3)) return n;
    return most;
}

constexpr uint32_t kFreeMost = 900000;         // (a pad held on a free tape: its last 18 s, the ring's room but what is played as it is put in place)

}  // namespace

int take_most(double bar_frames, bool three) {
    int most = 1;
    for (int n = 2; n <= 4; n++)
        if ((three ? n == 3 : n != 3) && double(n) * bar_frames <= double(kLoopMaxFrames) + 1.0) most = n;
    return most;
}

int take_bars(double done, int most, bool three) {
    const int whole = down(done);
    if (whole >= 1 && done - double(whole) < 0.5 && allowed(whole, most, three) == whole) return whole;   // (late: the bar before was the last)
    return allowed(whole + 1, most, three);
}

int take_whole(double done, int most, bool three) { return allowed(1 + down(done - 0.1), most, three); }

void Blend::hold(float *mix, const float *had, const float *in, uint32_t n, float w0, float w1) {
    if (n == 0) return;
    float a = 0.0f, b = 0.0f, c = 0.0f, top = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        const float m = size_of(mix[i]);
        a += had[i] * had[i], b += in[i] * in[i], c += m * m;
        top = m > top ? m : top;
    }
    const float each = 1.0f / float(n), by = was < 0.0f ? 1.0f : float(n) * (1.0f / 1440.0f);
    was = was < 0.0f ? a * each : was + (a * each - was) * by;
    more += (b * each - more) * by, sum += (c * each - sum) * by;
    const float most = was > more ? was : more;
    peak += (1.0f - peak) * float(n) * (1.0f / 4800.0f);
    if (top * peak > kTop) peak = kTop / top;
    float to = sum > most && sum > 1e-9f ? enaga::dsp::sqrt(most / sum) : 1.0f;
    to = to < peak ? to : peak;
    const float g0 = 1.0f + (k - 1.0f) * w0, g = (1.0f + (to - 1.0f) * w1 - g0) * each;
    for (uint32_t i = 0; i < n; i++) mix[i] *= g0 + g * float(i + 1);
    k = to;
}

void add_layer(float *loop, const float *in, uint32_t frames, float gain, float from, float to, Blend *blend) {
    const float by = frames ? (to - from) / float(frames) : 0.0f;
    for (uint32_t s = 0; s < frames; s += Blend::kMost) {
        const uint32_t n = frames - s < Blend::kMost ? frames - s : Blend::kMost;
        const float w = from + by * float(s);
        float mix[Blend::kMost], more[Blend::kMost], *const there = loop + s;
        for (uint32_t i = 0; i < n; i++) more[i] = in[s + i] * gain * (w + by * float(i)), mix[i] = there[i] + more[i];
        blend->hold(mix, there, more, n, w, w + by * float(n));
        for (uint32_t i = 0; i < n; i++) there[i] = round_off(mix[i], 0.9f);
    }
}

bool Takes::init(Groove *groove, Recorder *recorder, Host *host) {
    groove_ = groove, recorder_ = recorder, host_ = host;
    spare_ = new float[kLoopMaxFrames];
    return spare_ != nullptr;
}

// ---- audio ----

void Takes::heard(uint32_t frames, double tick, double ticks_a_frame, bool running, uint32_t late) {
    turn_ = turn_ + 1;                         // (odd: being written)
    __asm__ __volatile__("" ::: "memory");
    mark_.frame = recorder_->rolled() - frames;
    mark_.tick = tick, mark_.per = ticks_a_frame;
    mark_.half = groove_->sequenced(), mark_.late = late;
    mark_.running = running && recorder_->rolling(), mark_.playing = running && ticks_a_frame > 0.0;
    __asm__ __volatile__("" ::: "memory");
    turn_ = turn_ + 1;
}

// ---- main context ----

void Takes::follow(Groove *groove) {
    if (on() || groove == groove_) return;
    groove_ = groove;
    spare_row_ = -1, spare_id_ = 0;
    for (float &g : gain_) g = 0.0f;
}

Takes::Mark Takes::read() const {
    Mark m;
    uint32_t turn;
    do {
        turn = turn_;
        __asm__ __volatile__("" ::: "memory");
        m = mark_;
        __asm__ __volatile__("" ::: "memory");
    } while (turn != turn_ || (turn & 1u));
    if (!recorder_->rolling() || m.per <= 0.0) m.running = false;
    return m;
}

void Takes::listen(bool on) {
    if (on == listening_) return;
    listening_ = on;
    if (on && !this->on() && !recorder_->rolling()) recorder_->roll();
    if (!on && !this->on() && !fill_) hush_mic();
}

void Takes::measure() {
    const Mark m = read();
    const int per_bar = groove_->steps_per_bar(kVoice3, 0);
    three_ = groove_->length(kVoice3, 0) == 3 * per_bar;
    if (m.per > 0.0) most_ = take_most(bar_frames(m), three_);
}

void Takes::start(int row, bool layer) {
    const Mark m = read();
    if (state_ == kOff) {
        if (!recorder_->rolling()) recorder_->roll();
        state_ = kWait;
        row_ = row, layer_ = layer, next_ = -1;
        start_ = end_ = kNever;
        if (!m.running) return;                // (the microphone just opened: from the next bar, update())
        const double at = m.tick / kBarTicks;
        const int32_t bar = down(at);
        // A pad touched on the bar comes a little after it as often as before (an eighth of it at most): the microphone was open.
        const double since = double(m.frame) - frame_of(m, double(bar) * kBarTicks);
        start_ = bar >= 0 && at - double(bar) < 0.125 && since <= double(m.frame) ? bar : bar + 1;
        return;
    }
    if (state_ == kWait) { row_ = row, layer_ = layer; return; }
    next_ = row, next_layer_ = layer;
    if (end_ != kNever || !m.running) return;
    const double done = m.tick / kBarTicks - double(start_);
    end_ = start_ + (state_ == kTake ? take_bars(done, most_, three_) : 1 + down(done));
}

void Takes::end() {
    next_ = -1;
    if (state_ == kWait) { over(); return; }
    const Mark m = read();
    if (state_ == kLayer) { close_layer(m, recorder_->rolled()); over(); return; }
    if (state_ == kTake && end_ == kNever && m.running) end_ = start_ + take_bars(m.tick / kBarTicks - double(start_), most_, three_);
}

void Takes::tape(int row, const Tape &how) {
    if (state_ == kPut) {
        if (later_row_ >= 0) while (state_ == kPut && later_row_ >= 0) put_some();   // (a third so soon: the first is finished)
        if (state_ == kPut) { later_row_ = row, later_from_ = recorder_->rolled(), later_ended_ = false, tape_how_ = how; return; }
    }
    if (on()) return;
    tape_how_ = how;
    if (flip_) turn_over();
    if (!recorder_->rolling()) recorder_->roll();
    state_ = kWait, tape_ = true, layer_ = false;
    row_ = row, next_ = -1, start_ = end_ = kNever;
    groove_->set_loop_hush(row, how.keep <= 0.0f);     // (what stays under it is heard)
    if (unhush_ == row) unhush_ = -1;
    const Mark m = read();
    if (m.running && m.tick >= 0.0) state_ = kTape, from_ = seen_ = recorder_->rolled(), peak_ = 0.0f, put_aside_ = false;
}

void Takes::tape_end(bool keep) {
    if (!tape_ || !on()) return;
    if (state_ == kPut) { if (later_row_ >= 0 && !later_ended_) later_ended_ = true, later_keep_ = keep, later_to_ = recorder_->rolled(); return; }
    if (keep && state_ == kTape && put_begin(recorder_->rolled())) return;
    tape_over();
}

void Takes::tape_over() {
    unhush(row_, 20);
    tape_ = false, put_ = 0;
    if (later_row_ < 0) { over(); return; }
    // The pad held while this one was put in place: from when it was touched.
    row_ = later_row_, later_row_ = -1;
    state_ = kTape, tape_ = true, start_ = end_ = kNever;
    groove_->set_loop_hush(row_, tape_how_.keep <= 0.0f);
    if (unhush_ == row_) unhush_ = -1;
    from_ = seen_ = later_from_, peak_ = 0.0f, put_aside_ = false;
    if (later_ended_ && !(later_keep_ && put_begin(later_to_))) tape_over();
}

// What was played from from_ to `to`, at its place in the loop. Held longer than a round: the last one, as on a tape. false: nothing.
bool Takes::put_begin(uint32_t to) {
    const Mark m = read();
    if (m.per <= 0.0) return false;
    put_how_ = tape_how_;
    const uint32_t bar = nearest(double(put_how_.bars) * bar_frames(m)), whole = bar < kLoopMaxFrames ? bar : kLoopMaxFrames;
    double first = m.tick + double(int32_t(from_ - m.frame)) * m.per;
    if (first < 0.0) from_ += nearest(-first / m.per), first = 0.0;
    if (int32_t(to - from_) < int32_t(2 * kLayerFade)) return false;
    if (put_how_.free) { if (to - from_ > kFreeMost) from_ = to - kFreeMost; }
    else if (to - from_ > whole) from_ = to - whole, first = m.tick + double(int32_t(from_ - m.frame)) * m.per;
    if (int32_t(from_ - seen_) > 0) seen_ = from_;
    state_ = kPut, put_ = 1, put_at_ = 0;
    put_to_ = to, put_whole_ = whole, put_bars_ = (first / kBarTicks - double(put_how_.first)) / double(put_how_.bars);
    return true;
}

// A step of it: 0.7 s of sound at most, the sound's jobs between two pieces.
void Takes::put_some() {
    float *const loop = groove_->loop_frames(row_);
    constexpr uint32_t kStep = 4 * kPiece, kBreath = 4096;
    if (put_ == 1) {                           // how loud, the loop as it was set aside
        while (fill_) fill(true);
        for (uint32_t k = 0; k < kStep && int32_t(put_to_ - seen_) > 0; k += kBreath) {
            listen_to(put_to_ - seen_ < kBreath ? put_to_ : seen_ + kBreath);
            host_->breathe();
        }
        if (int32_t(put_to_ - seen_) > 0) return;
        if (peak_ < kHeard) { host_->take_empty(row_); tape_over(); return; }   // (only the room: as it was)
        put_ = 2;
        return;
    }
    if (put_ == 2) {
        if (!put_aside_) put_aside_ = true, spare_row_ = -1, spare_id_ = 0;
        set_aside();
        if (!aside()) return;
        host_->take_changes();
        // New, or the tempo moved since: its loop at this tempo, sounding as it was heard.
        const uint32_t had = spare_length_, apart = had > put_whole_ ? had - put_whole_ : put_whole_ - had;
        // (Free: a loop that is there keeps its length; shorter than the bars asked for now, it is first repeated to fill them.)
        put_lay_ = put_how_.free ? had < 2 : apart > put_whole_ / 256;
        put_round_ = put_lay_ ? put_whole_ : had;
        if (put_lay_) groove_->stop_loop(row_), groove_->set_loop_frames(row_, 0);
        put_ = put_lay_ ? 3 : 4, put_at_ = 0;
        return;
    }
    if (put_ == 3) {
        const uint32_t had = spare_length_, whole = put_whole_;
        const int times = had > 1 && put_how_.had > 0 && put_how_.bars > put_how_.had ? put_how_.bars / put_how_.had : 1;
        const uint32_t all = had * uint32_t(times);
        const double by = double(all) / double(whole);
        const float step = float(by);
        const float *const was = spare_;
        for (uint32_t k = 0; k < kStep && put_at_ < whole; k += kBreath) {
            const uint32_t from = put_at_, n = whole - from < kBreath ? whole - from : kBreath;
            const double start = double(from) * by;
            const uint32_t base = uint32_t(start);
            const float off = float(start - double(base));
            if (had < 2) for (uint32_t i = 0; i < n; i++) loop[from + i] = 0.0f;
            else for (uint32_t i = 0; i < n; i++) {
                const float x = off + float(i) * step;
                const uint32_t in = uint32_t(x), at = base + in;
                const float a = was[at < all ? at % had : had - 1], b = was[at + 1 < all ? (at + 1) % had : had - 1];
                loop[from + i] = a + (b - a) * (x - float(in));
            }
            put_at_ += n;
            host_->breathe();
        }
        if (put_at_ < whole) return;
        groove_->set_loop_frames(row_, whole);
        host_->take_lays(row_, uint32_t(put_how_.first), put_how_.bars);
        put_ = 4;
        return;
    }
    if (put_ == 4) {
        const float room = recorder_->room();
        // Over a loop that stays: as loud as its first take was brought to, never more. (Each take brought up to the top by itself,
        // what the microphone takes in of the headphones was as loud as the loop, and added to it at each round.)
        const float full = 0.9f / peak_, before = gain_[row_] > 0.0f ? gain_[row_] : last_gain_;
        gain_[row_] = last_gain_ = put_how_.keep > 0.0f && spare_length_ > 1 && before < full ? before : full;
        blend_.begin();
        gate_.begin(recorder_->ring(), kMask, from_, Gate::clear(peak_, room) ? room : 0.0f);
        put_first_ = nearest((put_bars_ - double(down(put_bars_))) * double(put_round_)) % put_round_;
        put_count_ = put_to_ - from_ < put_round_ ? put_to_ - from_ : put_round_;
        put_ = 5, put_at_ = 0;
        if (put_how_.free) for (float &x : put_last_) x = 0.0f;
        if (put_how_.free) for (float &x : put_low_) x = 0.0f;
        return;
    }
    if (put_how_.free && !put_free()) return;
    const float *const ring = recorder_->ring();
    const float gain = gain_[row_];
    const uint32_t round = put_round_, count = put_count_;
    const float gone = 1.0f - put_how_.keep;
    uint32_t since = 0;
    for (uint32_t k = 0; k < kStep && put_at_ < count && !put_how_.free;) {
        const uint32_t at = put_at_, put = (put_first_ + at) % round;
        uint32_t n = count - at < 256 ? count - at : 256;
        n = n < round - put ? n : round - put;
        float piece[256];
        for (uint32_t i = 0; i < n; i++) piece[i] = round_off(ring[(from_ + at + i) & kMask] * gain * edge(put + i, round), 0.9f);
        gate_.apply(piece, at, n, put_to_ - from_);
        const auto share = [&](uint32_t i) {   // (from the old to the new and back, never a step between)
            const uint32_t in = at + i, out = count - in, near = in < out ? in : out;
            return near < kLayerFade ? float(near) * (1.0f / float(kLayerFade)) : 1.0f;
        };
        if (gone == 1.0f) for (uint32_t i = 0; i < n; i++) loop[put + i] += (piece[i] - loop[put + i]) * share(i);
        else for (uint32_t s = 0; s < n; s += Blend::kMost) {
            const uint32_t some = n - s < Blend::kMost ? n - s : Blend::kMost;
            float mix[Blend::kMost], *const to = loop + put + s, *const in = piece + s;
            for (uint32_t i = 0; i < some; i++) {
                const float w = share(s + i);
                in[i] *= w, mix[i] = to[i] * (1.0f - w * gone) + in[i];
            }
            blend_.hold(mix, to, in, some, share(s), share(s + some));
            for (uint32_t i = 0; i < some; i++) to[i] = round_off(mix[i], 0.9f);
        }
        put_at_ += n, k += n, since += n;
        if (since >= kBreath) since = 0, host_->breathe();
    }
    if (put_at_ < count && !put_how_.free) return;
    const Mark m = read();
    if (m.playing) rejoin(row_, m.tick);
    pitch_row_ = row_, pitch_at_ = 0;
    spare_id_ = ++ids_;
    host_->take_kept(row_, round);
    host_->take_done(row_, spare_id_, !put_lay_);
    tape_over();
}

// (Free) a step of it: each frame heard, where the tape was at that moment. A tape slower than usual takes fewer frames (a low-pass
// first, or its highs would fold back), a faster one more (between two frames, a curve). true: all of it.
bool Takes::put_free() {
    float *const loop = groove_->loop_frames(row_);
    const float *const ring = recorder_->ring();
    const uint32_t count = put_to_ - from_, round = put_round_;
    const float gain = gain_[row_], gone = 1.0f - put_how_.keep;
    const Mark m = read();
    // (the tape's jobs are counted in the frames sequenced, heard `late` after, the LOOPER's own start aside)
    const uint32_t from = m.half * kHalfFrames - m.late + 2 * kHalfFrames + (from_ - m.frame);
    const double whole = double(round);
    uint32_t since = 0;
    for (uint32_t k = 0; k < 2 * kPiece && put_at_ < count;) {
        const uint32_t at = put_at_, x = from + at, job = x / kJobFrames, in = x % kJobFrames;
        const uint32_t n = count - at < kJobFrames - in ? count - at : kJobFrames - in;
        const Groove::TapePlace p = groove_->tape_place(job, row_), next = groove_->tape_place(job + 1, row_);
        // Its speed: from there to the next job's place, when nothing jumped between the two (its end gone round, a stutter).
        float by = p.by;
        const float went = (next.at - p.at) * (1.0f / float(kJobFrames)), near = by < 0.0f ? -by : by;
        if (went - by < 0.2f * near && by - went < 0.2f * near) by = went;
        double head = (double(p.at) + double(by) * double(in)) * whole;
        head -= whole * double(down(head / whole));
        double off = head - put_head_;
        off -= whole * double(down(off / whole + 0.5));
        if (at > 0 && off < 3.0 && off > -3.0) head = put_head_;   // (on from the frame before: none left out)
        const float speed = by * float(round), a = speed < 0.0f ? -speed : speed;
        float piece[kJobFrames + 3];
        for (int i = 0; i < 3; i++) piece[i] = put_last_[i];
        float *const now = piece + 3;
        for (uint32_t i = 0; i < n; i++) now[i] = ring[(from_ + at + i) & kMask] * gain;
        gate_.apply(now, at, n, count);
        // (two low-passes of two poles each, together flat up to a little under half of what the tape can hold there)
        const float corner = 0.21f * a < 0.23f ? 0.21f * a : 0.23f, g = enaga::dsp::sin_turns(corner) / enaga::dsp::sin_turns(corner + 0.25f);
        const float g1 = 1.0f / (1.0f + g * (g + 1.8478f)), g2 = 1.0f / (1.0f + g * (g + 0.7654f));
        float l0 = put_low_[0], l1 = put_low_[1], l2 = put_low_[2], l3 = put_low_[3];
        for (uint32_t i = 0; i < n; i++) {
            const float v3 = now[i] - l1, v1 = g1 * (l0 + g * v3), v2 = l1 + g * v1;
            l0 = 2.0f * v1 - l0, l1 = 2.0f * v2 - l1;
            const float u3 = v2 - l3, u1 = g2 * (l2 + g * u3), u2 = l3 + g * u1;
            l2 = 2.0f * u1 - l2, l3 = 2.0f * u2 - l3;
            const uint32_t here = at + i, out = count - here, close = here < out ? here : out;
            now[i] = close < kLayerFade ? u2 * float(close) * (1.0f / float(kLayerFade)) : u2;
        }
        put_low_[0] = l0, put_low_[1] = l1, put_low_[2] = l2, put_low_[3] = l3;
        for (int i = 0; i < 3; i++) put_last_[i] = piece[n + uint32_t(i)];
        if (a > 1e-4f) {
            const float each = 1.0f / speed;
            const double end = head + double(speed) * double(n);
            // The loop's frames gone over: head (in) to end (out), either way.
            int32_t i = speed > 0.0f ? -down(-head) : down(head);
            const int32_t last = speed > 0.0f ? -down(-end) : down(end), dir = speed > 0.0f ? 1 : -1;
            float t = float(double(i) - head) * each;       // (in frames heard, from this piece's first)
            const float hop = float(dir) * each;
            float mix[Blend::kMost], had[Blend::kMost], laid[Blend::kMost], w0 = 1.0f, w1 = 1.0f;
            int32_t where[Blend::kMost];
            uint32_t some = 0;
            const auto lay = [&] {
                if (gone < 1.0f) blend_.hold(mix, had, laid, some, w0, w1);
                for (uint32_t j = 0; j < some; j++) loop[where[j]] = round_off(mix[j], 0.9f);
                some = 0;
            };
            for (; i != last; i += dir, t += hop) {
                int32_t to = i;
                while (to < 0) to += int32_t(round);
                while (to >= int32_t(round)) to -= int32_t(round);
                int32_t base = int32_t(t);
                base = base < 0 ? 0 : base >= int32_t(n) ? int32_t(n) - 1 : base;
                const float f = t - float(base), *const y = piece + base;
                const float c = 0.5f * (y[2] - y[0]), v = y[1] - y[2], w = c + v, e = w + v + 0.5f * (y[3] - y[1]);
                const float s = (((e * f) - (w + e)) * f + c) * f + y[1];
                const uint32_t here = at + uint32_t(base), out = count - here, close = here < out ? here : out;
                const float in_it = close < kLayerFade ? float(close) * (1.0f / float(kLayerFade)) : 1.0f;
                if (some == 0) w0 = in_it;
                w1 = in_it;
                where[some] = to, had[some] = loop[to], laid[some] = s * edge(uint32_t(to), round);
                mix[some] = had[some] * (1.0f - in_it * gone) + laid[some];
                if (++some == Blend::kMost) lay();
            }
            lay();
            put_head_ = end - whole * double(down(end / whole));
        } else put_head_ = head;
        put_at_ += n, k += n, since += n;
        if (since >= 2048) since = 0, host_->breathe();
    }
    return put_at_ >= count;
}

void Takes::regroup() {
    const Mark m = read();
    for (int r = 0; r < kRows; r++) {
        int step;
        int32_t at;
        if (groove_->loop_length(r) < 2 || groove_->stem(r)) continue;
        if (m.playing && last_note(r, m.tick, &step, &at)) groove_->join(r, step, uint32_t(at));
        else groove_->stop_loop(r);
    }
}

void Takes::drop() {
    if (tape_) { tape_end(false); return; }
    if (state_ != kTake || made_) { end(); return; }
    next_ = -1;
    groove_->set_loop_hush(row_, false);
    over();
}

void Takes::unchain() {
    if (next_ < 0) return;
    next_ = -1;
    if (!made_) end_ = kNever;
}

void Takes::forget_all() {
    state_ = kOff, start_ = end_ = kNever, next_ = -1, tape_ = false, put_ = 0, later_row_ = -1;
    fill_ = flip_ = made_ = false;
    pitch_at_ = 0xffffffffu, unhush_ = -1;
    spare_row_ = -1, spare_id_ = 0;
    for (int r = 0; r < kRows; r++) gain_[r] = 0.0f, groove_->set_loop_hush(r, false);
    hush_mic();
    listening_ = false;
}

void Takes::keep_aside(int row) {
    if (flip_) turn_over();
    while (fill_) fill(true);
    row_ = row, spare_row_ = -1, spare_id_ = 0;
    do set_aside(), host_->breathe(); while (!aside());
}

int Takes::changed(int row, float gain) {
    gain_[row] = gain;
    if (gain > 0.0f) last_gain_ = gain;        // (0: its loop emptied)
    return spare_id_ = ++ids_;
}

void Takes::finish() {
    if (!on()) return;
    if (tape_) { tape_end(true); while (state_ == kPut) put_some(); return; }
    next_ = -1;
    Mark m = read();
    if (state_ == kLayer) close_layer(m, recorder_->rolled());
    if (state_ == kTake) {
        m.running = false;                     // (its loop starts with the next PLAY)
        listen_to(recorder_->rolled());
        if (!made_ && peak_ >= kHeard && m.per > 0.0) make(m, take_whole(m.tick / kBarTicks - double(start_), most_, three_));
        else if (!made_) groove_->set_loop_hush(row_, false), host_->take_empty(row_);
        if (fill_) fill_to_ = 0, fill(true);       // (what isn't played stays silent)
    }
    over();
}

void Takes::over() {
    if (next_ < 0 || end_ == kNever) {
        state_ = kOff, start_ = end_ = kNever, next_ = -1;
        if (!listening_ && !fill_) hush_mic();
        return;
    }
    row_ = next_, layer_ = next_layer_, start_ = end_;
    next_ = -1, end_ = kNever;
    begin();
}

void Takes::begin() {
    if (flip_) turn_over();
    const Mark m = read();
    measure();
    made_ = false;
    end_ = kNever;
    from_ = seen_ = over_ = nearest(frame_of(m, double(start_) * kBarTicks));
    over_round_ = kNever;
    over_gate_.begin(recorder_->ring(), kMask, from_, recorder_->room());
    peak_ = 0.0f;
    blend_.begin();
    if (layer_ && groove_->loop_length(row_) < 2) layer_ = false;
    state_ = layer_ ? kLayer : kTake;
    if (!layer_ && (groove_->loop_length(row_) > 1 || groove_->stem(row_))) groove_->set_loop_hush(row_, true);   // (recorded again: not heard meanwhile)
    spare_row_ = -1, spare_id_ = 0;            // (set aside once the one before is whole: update)
}

// The sound as it is now, kept (a piece at a time).
void Takes::set_aside() {
    if (spare_row_ < 0) {
        spare_row_ = row_, spare_length_ = groove_->made_length(kLoopSound + row_), aside_at_ = 0;
        spare_gain_ = gain_[row_], spare_new_ = false;
        if (spare_length_ < 2) spare_length_ = 0;
    }
    const uint32_t left = spare_length_ - aside_at_, n = left < 2 * kPiece ? left : 2 * kPiece;
    if (n == 0) return;
    __builtin_memcpy(spare_ + aside_at_, groove_->loop_frames(row_) + aside_at_, n * sizeof(float));
    aside_at_ += n;
}

void Takes::listen_to(uint32_t to) {
    const float *const ring = recorder_->ring();
    float peak = peak_;
    for (; int32_t(to - seen_) > 0; seen_++) {
        const float m = size_of(ring[seen_ & kMask]);
        peak = m > peak ? m : peak;
    }
    peak_ = peak;
}

// Frames of the ring into a loop of `whole` at `at`: levelled, a short fade at both of its ends.
void Takes::copy(float *to, uint32_t from, uint32_t count, uint32_t at, uint32_t whole, float gain) {
    const float *const ring = recorder_->ring();
    for (uint32_t i = 0; i < count; i++) to[at + i] = round_off(ring[(from + i) & kMask] * gain * edge(at + i, whole), 0.9f);
}

// The loop in place: what was played of it so far, its notes; its end follows (fill).
void Takes::make(const Mark &m, int bars) {
    while (fill_) fill(true);
    do set_aside(); while (!aside());
    host_->take_changes();
    const double whole_frames = double(bars) * bar_frames(m);
    uint32_t whole = nearest(whole_frames);
    whole = whole < kLoopMaxFrames ? whole : kLoopMaxFrames;
    const uint32_t there = recorder_->rolled() - from_, sure = m.running && there > Gate::kSees ? there - Gate::kSees : there;
    const uint32_t have = sure < whole ? sure : whole;   // (the rest, once the gate has seen a little further: fill)
    listen_to(from_ + (there < whole ? there : whole));
    const float gain = 0.9f / (peak_ > 1e-4f ? peak_ : 1e-4f);
    gain_[row_] = last_gain_ = gain;
    const float room = recorder_->room();
    gate_.begin(recorder_->ring(), kMask, from_, Gate::clear(peak_, room) ? room : 0.0f);
    groove_->stop_loop(row_);
    if (groove_->loop_length(row_) < 2) groove_->set_loop_frames(row_, 0);
    float *const loop = groove_->loop_frames(row_);
    for (uint32_t at = 0; at < whole; at += kPiece) {
        const uint32_t n = whole - at < kPiece ? whole - at : kPiece, k = at >= have ? 0 : have - at < n ? have - at : n;
        copy(loop, from_ + at, k, at, whole, gain);
        gate_.apply(loop + at, at, k, there);
        for (uint32_t i = k; i < n; i++) loop[at + i] = 0.0f;
        host_->breathe();
    }
    groove_->set_loop_frames(row_, whole);
    host_->take_lays(row_, uint32_t(start_), bars);
    end_ = start_ + bars;
    if (m.running) rejoin(row_, double(end_) * kBarTicks);
    unhush(row_, 40);
    fill_ = true, fill_row_ = row_, fill_from_ = from_, fill_at_ = have, fill_to_ = fill_whole_ = whole;
    made_ = true;
    spare_id_ = ++ids_;
    host_->take_done(row_, spare_id_, false);
}

void Takes::fill(bool now) {
    const uint32_t there = recorder_->rolled() - fill_from_, sure = now || !recorder_->rolling() ? there : there > Gate::kSees ? there - Gate::kSees : 0;
    const uint32_t to = sure < fill_to_ ? sure : fill_to_;
    if (to > fill_at_) {
        copy(groove_->loop_frames(fill_row_), fill_from_ + fill_at_, to - fill_at_, fill_at_, fill_whole_, gain_[fill_row_]);
        gate_.apply(groove_->loop_frames(fill_row_) + fill_at_, fill_at_, to - fill_at_, there);
        fill_at_ = to;
    }
    if (fill_at_ < fill_to_ && recorder_->rolling()) return;
    fill_ = false;
    pitch_row_ = fill_row_, pitch_at_ = 0;
    host_->take_kept(fill_row_, fill_whole_);
    if (!on() && !listening_) hush_mic();
}

// The note of that loop heard last at `tick`: its step, and where it began.
bool Takes::last_note(int row, double tick, int *step, int32_t *at) const {
    const int length = groove_->length(kVoice3, row);
    const int32_t now = down(tick / double(enaga::clock::sixteenth_ticks) + 1e-6);
    for (int32_t s = now; length > 0 && s >= 0 && s > now - length; s--)
        if (groove_->step(kVoice3, row, s % length)) { *step = s % length, *at = s * int32_t(enaga::clock::sixteenth_ticks); return true; }
    return false;
}

void Takes::rejoin(int row, double tick) {
    int step;
    int32_t at;
    if (last_note(row, tick, &step, &at)) groove_->join(row, step, uint32_t(at));
}

// A layer, up to `to` (last: it ends there). Its place in the loop is where the loop is heard, from its last note on.
void Takes::lay_over(const Mark &m, uint32_t to, bool last) {
    const uint32_t length = groove_->loop_length(row_);
    float *const loop = groove_->loop_frames(row_);
    const float *const ring = recorder_->ring();
    if (length < 2) return;
    listen_to(to);
    over_gate_.trust(peak_ < kHeard || Gate::clear(peak_, recorder_->room()));   // (a steady sound, all that was ever heard, is not the room)
    while (int32_t(to - over_) > 0) {
        int step;
        int32_t round;
        const double tick = m.tick + double(int32_t(over_ - m.frame)) * m.per;
        if (!last_note(row_, tick, &step, &round)) { over_ = to; break; }
        if (round != over_round_) {            // (a round begins: where it should be, unless it is there but for a few frames)
            const uint32_t at = nearest((tick - double(round)) / m.per) % length, off = at > over_at_ ? at - over_at_ : over_at_ - at;
            if (over_round_ == kNever || (off > 8 && off < length - 8)) over_at_ = at;
            over_round_ = round;
        }
        uint32_t n = to - over_;
        const uint32_t to_end = length - over_at_, to_seam = Recorder::kRing - (over_ & kMask);
        n = n < 256 ? n : 256, n = n < to_end ? n : to_end, n = n < to_seam ? n : to_seam;
        const auto level = [&](uint32_t frame) {
            const uint32_t in = frame - from_, out = to - frame;
            const float a = in < 256 ? float(in) * (1.0f / 256.0f) : 1.0f;
            const float b = last && out < kLayerFade ? float(out) * (1.0f / float(kLayerFade)) : 1.0f;
            return a < b ? a : b;
        };
        const float *more = ring + (over_ & kMask);
        float ends[256];
        const bool end = over_at_ < 96 || over_at_ + n + 240 > length;
        for (uint32_t i = 0; i < n; i++) ends[i] = end ? more[i] * edge(over_at_ + i, length) : more[i];
        over_gate_.apply(ends, over_ - from_, n, recorder_->rolled() - from_);
        more = ends;
        add_layer(loop + over_at_, more, n, gain_[row_] > 0.0f ? gain_[row_] : last_gain_, level(over_), level(over_ + n), &blend_);
        over_ += n, over_at_ += n;
        if (over_at_ >= length) over_at_ = 0;
    }
}

void Takes::close_layer(const Mark &m, uint32_t to) {
    if (state_ != kLayer) return;
    while (fill_) fill(true);
    if (int32_t(to - from_) > 0 && m.per > 0.0) {
        do set_aside(); while (!aside());
        lay_over(m, to, true);
    }
    if (peak_ < kHeard) {                      // (only the room: as it was)
        if (over_ != from_ && spare_row_ == row_) spare_id_ = ++ids_, flip(), spare_id_ = 0;
        host_->take_empty(row_);
        return;
    }
    host_->take_changes();
    pitch_row_ = row_, pitch_at_ = 0;
    spare_id_ = ++ids_;
    host_->take_kept(row_, groove_->made_length(kLoopSound + row_));
    host_->take_done(row_, spare_id_, true);
}

void Takes::flip() {
    if (flip_) { flip_ = false, unhush(spare_row_, 0); return; }   // (undone and done again at once)
    flip_ = true, flip_ms_ = now_;
    groove_->set_loop_hush(spare_row_, true);  // (silent in a few ms, then changed whole)
}

// The loop and what was set aside, the one for the other.
void Takes::turn_over() {
    flip_ = false;
    const int row = spare_row_;
    const uint32_t had = groove_->made_length(kLoopSound + row), most = had > spare_length_ ? had : spare_length_;
    float *const loop = groove_->loop_frames(row);
    for (uint32_t at = 0; at < most; at += kPiece) {
        const uint32_t end = most - at < kPiece ? most : at + kPiece;
        for (uint32_t i = at; i < end; i++) { const float x = loop[i]; loop[i] = spare_[i], spare_[i] = x; }
        host_->breathe();
    }
    const float gain = gain_[row];
    gain_[row] = spare_gain_, spare_gain_ = gain;
    groove_->set_loop_frames(row, spare_length_);
    spare_length_ = aside_at_ = had;
    spare_new_ = !spare_new_;
    pitch_row_ = row, pitch_at_ = 0;
    host_->take_kept(row, groove_->made_length(kLoopSound + row));
    unhush(row, 10);
    const Mark m = read();
    if (m.playing) rejoin(row, m.tick);        // (undone, redone: the microphone may be closed by now)
}

void Takes::unhush(int row, uint32_t ms) {
    if (unhush_ >= 0 && unhush_ != row) groove_->set_loop_hush(unhush_, false);
    unhush_ = row, unhush_at_ = now_ + ms;
}

void Takes::update(uint32_t now_ms) {
    now_ = now_ms;
    if (fill_) fill();
    if (unhush_ >= 0 && int32_t(now_ - unhush_at_) >= 0) groove_->set_loop_hush(unhush_, false), unhush_ = -1;
    if (flip_ && now_ - flip_ms_ >= 60 && !fill_) {
        turn_over();
    } else if (pitch_at_ < Groove::loop_pitches()) {
        groove_->loop_pitch_some(pitch_row_, pitch_at_, 4), pitch_at_ += 4;
    }
    if (!on()) return;
    const Mark m = read();
    if (tape_) {
        if (state_ == kPut) { if (!flip_) put_some(); return; }
        if (state_ == kWait) { if (m.running && m.tick >= 0.0) state_ = kTape, from_ = seen_ = recorder_->rolled(), peak_ = 0.0f, put_aside_ = false; return; }
        const uint32_t there = recorder_->rolled();   // (what can be done meanwhile, once it is surely no mere touch)
        if (there - from_ < 14400 || fill_ || flip_) return;
        listen_to(there - seen_ > 4 * kPiece ? seen_ + 4 * kPiece : there);
        if (peak_ < kHeard) return;                   // (nothing yet: the last take can still be undone)
        if (!put_aside_) put_aside_ = true, spare_row_ = -1, spare_id_ = 0;
        set_aside();
        return;
    }
    if (!m.running) {
        if (recorder_->rolling() && m.per > 0.0 && start_ != kNever) finish();   // (the music stopped, by another machine too)
        return;
    }
    const double at = m.tick / kBarTicks;
    if (start_ == kNever) start_ = down(at) + 1;
    if (state_ == kWait) {
        measure();
        if (at >= double(start_)) begin();
        return;
    }
    if (recorder_->rolled() - from_ > Recorder::kRing - 48000u && !made_ && state_ == kTake) { drop(); return; }   // (never: it ends by itself)
    if (!fill_ && !flip_ && !(made_ && state_ == kTake)) set_aside();
    const double ready = kReadyMs * 48.0 / bar_frames(m);
    if (state_ == kTake) {
        listen_to(recorder_->rolled());
        if (end_ == kNever && at >= double(start_ + most_) - ready) end_ = start_ + most_;
        if (end_ == kNever) return;
        if (!made_ && peak_ >= kHeard && at >= double(end_) - ready) make(m, end_ - start_);
        if (at < double(end_)) return;
        if (!made_) groove_->set_loop_hush(row_, false), host_->take_empty(row_);
        over();
    } else if (state_ == kLayer && !fill_ && spare_row_ == row_ && aside()) {
        const uint32_t rolled = recorder_->rolled();
        if (end_ != kNever && at >= double(end_)) {
            const uint32_t to = nearest(frame_of(m, double(end_) * kBarTicks));
            close_layer(m, int32_t(rolled - to) < 0 ? rolled : to);
            over();
        } else if (int32_t(rolled - kHeldBack - over_) > 0) {
            const uint32_t to = rolled - kHeldBack;
            lay_over(m, to - over_ > 4 * kPiece ? over_ + 4 * kPiece : to, false);
        }
    }
}

}  // namespace easydaw
