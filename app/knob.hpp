#pragma once
// One encoder's hand: what a detent is worth, from the time between detents (Enaga sends one event a detent).
// Pure arithmetic, no clock: played again on a PC from the journal's real gestures (tests/knob.cpp).
//
// Slow = 1 a detent, then one smooth curve (~80 ms between detents = x1, 40 = x2, 20 = x4, 10 = x8, up to x16).
// Past kFullIn the hand goes all the way (simon): each detent a third of the setting, so an end is always reached.
// It has to be so: Enaga reads the pins ~750 times a second, and under ~7 ms a detent most are missed or read
// backwards (docs/DEVELOPERS.md): there is nothing left to count, only a way to follow.
#include <stdint.h>

namespace easydaw {

struct KnobTurn {
    int delta = 0;
    uint32_t at = 0, gap = 0;    // when, and since the detent before
    int by = 1;                  // how much it is worth, 1 to 16
    bool full = false;           // spun flat out: to the end
};

// `by` within a setting's range: an eighth at most on small ones; flat out, a third of any.
constexpr int knob_step(int by, bool full, int range) {
    const int most = range > 64 ? 16 : range / 8 > 1 ? range / 8 : 1;
    const int third = (range + 2) / 3;
    return full && third > most ? third : by > most ? most : by;
}

class Knob {
public:
    static constexpr uint32_t kHoldMs = 45;     // a reversed reading held back this long, waiting for the next one
    static constexpr uint32_t kTurnMs = 60;     // no hand turns back sooner than this out of a fast spin (journal: 109 ms at least)
    static constexpr int kFastPace = 12;        // a fast spin (ms a detent): reversed readings are the reader's
    static constexpr int kFullIn = 8, kFullOut = 15;   // flat out from this pace, until this one (a missed detent looks like a pause)

    // A reading. Returns how many turns it makes (0: held back or dropped; 2: the one held back, then this one).
    int read(int delta, uint32_t at, KnobTurn out[2]) {
        const bool back = (delta < 0) != (way_ < 0);
        if (back && !held_ && spin_ > 2 && pace_ <= kFastPace && at - onward_at_ < kTurnMs) {
            at_ = at;                           // (the hand is still spinning: the next gap counts from here)
            return 0;
        }
        int n = 0;
        if (held_) {
            const int held = held_;
            held_ = 0;
            if ((delta < 0) == (held < 0)) out[n++] = turn(held, held_at_);   // really turned back; else the knob skipping
        } else if (back && spin_ > 3 && at - at_ < 150) {
            held_ = delta, held_at_ = at;
            return 0;
        }
        out[n++] = turn(delta, at);
        return n;
    }
    // A reading held back and nothing after: it was the hand's.
    bool late(uint32_t now, KnobTurn &out) {
        if (!held_ || now - held_at_ <= kHoldMs) return false;
        const int held = held_;
        held_ = 0;
        out = turn(held, held_at_);
        return true;
    }

private:
    KnobTurn turn(int delta, uint32_t at) {
        KnobTurn t;
        t.delta = delta, t.at = at, t.gap = at - at_;
        const bool quick = t.gap < 250 && (delta < 0) == (way_ < 0);
        const int g = int(t.gap > 250 ? 250 : t.gap);
        pace_ = !quick ? 250 : spin_ < 2 ? g : (pace_ * 2 + g) / 3;   // (spin_: before this one)
        spin_ = quick ? spin_ + 1 : 1;
        at_ = onward_at_ = at, way_ = delta;
        // The first detent is always 1: a careful touch never jumps. Growing a little more while the turn lasts.
        const int ramp = 10 + (spin_ < 6 ? spin_ : 6);
        const int by = spin_ < 2 || pace_ >= 100 ? 1 : 80 * ramp / ((pace_ < 1 ? 1 : pace_) * 10);
        t.by = by < 1 ? 1 : by > 16 ? 16 : by;
        full_ = spin_ >= 4 && pace_ <= (full_ ? kFullOut : kFullIn);
        t.full = full_;
        return t;
    }
    int spin_ = 0, way_ = 0, pace_ = 250, held_ = 0;
    uint32_t at_ = 0, onward_at_ = 0, held_at_ = 0;
    bool full_ = false;
};

// The knob's two contacts, read by the app itself in audio() (every 1.33 ms, however busy the main context is) and
// counted a detent at a time. Enaga reads them once a main-loop pass: under a loaded song a pass lasts several blocks,
// and detents go by unseen even at a medium pace. Here the four positions of a detent are followed, so one of them
// may go by between two readings: the way last taken tells which.
class Contacts {
public:
    // The contacts now (bit 0, bit 1; 3 at rest, as Enaga's encoders.c). Returns -1, 0 or +1 detent.
    int read(uint32_t phase) {
        static constexpr uint8_t kPlace[4] = {2, 3, 1, 0};   // +: 3, 2, 0, 1, 3...
        const int place = kPlace[phase & 3];
        const int step = (place - place_) & 3;
        if (!known_) { known_ = true, place_ = place; at_ = place > 2 ? place - 4 : place; done_ = place == 2; return 0; }
        if (!step) return 0;
        place_ = place;
        const int move = step == 1 ? 1 : step == 3 ? -1 : 2 * way_;
        if (step != 2) way_ = move;
        at_ += move;                            // quarters of a detent since the last rest
        int out = 0;
        if (at_ >= 4) { if (!done_) out = 1; at_ -= 4, done_ = false; }   // (a rest passed, seen or not)
        else if (at_ <= -4) { if (!done_) out = -1; at_ += 4, done_ = false; }
        if (at_ == 0) done_ = false;            // (come back to the same rest too)
        else if (!done_ && !out && (at_ >= 2 || at_ <= -2)) done_ = true, out = at_ > 0 ? 1 : -1;   // half way: the detent counts
        return out;
    }

private:
    int place_ = 0, at_ = 0, way_ = 1;
    bool known_ = false, done_ = false;
};

// The detents seen in audio(), with their time, until the main context takes them. One writer, one reader.
class Detents {
public:
    struct Seen { uint32_t at; int8_t knob, delta; };
    void put(int knob, int delta, uint32_t at) {
        const uint32_t in = in_;
        if (in - out_ >= kSize) return;
        volatile Seen &s = seen_[in % kSize];
        s.at = at;
        s.knob = int8_t(knob);
        s.delta = int8_t(delta);
        in_ = in + 1;
    }
    bool take(Seen &to) {
        const uint32_t out = out_;
        if (out == in_) return false;
        const volatile Seen &s = seen_[out % kSize];
        to.at = s.at, to.knob = s.knob, to.delta = s.delta;
        out_ = out + 1;
        return true;
    }

private:
    static constexpr uint32_t kSize = 64;
    volatile Seen seen_[kSize] = {};
    volatile uint32_t in_ = 0, out_ = 0;
};

}  // namespace easydaw
