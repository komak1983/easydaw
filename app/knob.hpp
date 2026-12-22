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

}  // namespace easydaw
