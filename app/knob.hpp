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
    int pace = 250;              // ms a detent now, over the last few (250: just begun, or turned back)
    int by = 1;                  // how much it is worth, 1 to 16
    bool full = false;           // spun flat out: to the end
};

// `by` within a setting's range: an eighth at most on small ones; flat out, a third of any.
constexpr int knob_step(int by, bool full, int range) {
    const int most = range > 64 ? 16 : range / 8 > 1 ? range / 8 : 1;
    const int third = (range + 2) / 3;
    return full && third > most ? third : by > most ? most : by;
}

// SCRATCH: how far a detent takes the hand (12 ms of the sound a unit). Slowly turned it goes less far, so a slow hand is a low
// scratch, and a quick one stays high (simon: it was nearly always high): 2.7 up to 14 ms a detent, down to 2 from 50 on.
constexpr float scratch_reach(int pace) {
    return pace <= 14 ? 2.7f : pace >= 50 ? 2.0f : 2.7f - float(pace - 14) * (0.7f / 36.0f);
}
// ... and in how long it goes there (ms): until the next detent comes, so the speed is even between two of them.
constexpr float scratch_glide(int pace) { return pace >= 250 ? 20.0f : pace > 60 ? 60.0f : float(pace); }

class Knob {
public:
    static constexpr int kSpinPace = 60;        // turning (ms a detent): slower, every reading is the hand's, at once
    static constexpr uint32_t kTurnMs = 60;     // no hand turns back sooner than this out of a turn (journals: 62 ms at least)
    static constexpr int kMost = 8;             // the turns a reading makes at most: those held back, then itself
    static constexpr int kFullIn = 8, kFullOut = 15;   // flat out from this pace, until this one (a missed detent looks like a pause)

    // A reading. Returns how many turns it makes. While the knob turns, one the other way is held back until kTurnMs
    // after the last one onward: the way before again, and it was the reader's, dropped (0 or 1 turn); else the hand's.
    int read(int delta, uint32_t at, KnobTurn out[kMost]) {
        int n = held_ && at - at_ >= kTurnMs ? let_go(out) : 0;
        if ((delta < 0) != (way_ < 0) && held_ < kMost - 1 && (held_ || (spin_ > 1 && pace_ < kSpinPace && at - at_ < kTurnMs))) {
            held_at_[held_++] = at;
            return n;
        }
        if (held_ && (delta < 0) != (way_ < 0)) n = let_go(out);   // (so many: the hand)
        else if (held_) at_ = held_at_[held_ - 1], held_ = 0;      // (still spinning: the next gap counts from there)
        out[n++] = turn(delta, at);
        return n;
    }
    // Readings held back and nothing after: they were the hand's.
    int late(uint32_t now, KnobTurn out[kMost]) { return held_ && now - at_ >= kTurnMs ? let_go(out) : 0; }

private:
    int let_go(KnobTurn *out) {
        const int n = held_, back = -way_;
        held_ = 0;
        for (int i = 0; i < n; i++) out[i] = turn(back, held_at_[i]);
        return n;
    }
    KnobTurn turn(int delta, uint32_t at) {
        KnobTurn t;
        t.delta = delta, t.at = at, t.gap = at - at_;
        const bool quick = t.gap < 250 && (delta < 0) == (way_ < 0);
        const int g = int(t.gap > 250 ? 250 : t.gap);
        pace_ = !quick ? 250 : spin_ < 2 ? g : (pace_ * 2 + g) / 3;   // (spin_: before this one)
        spin_ = quick ? spin_ + 1 : 1;
        at_ = at, way_ = delta;
        // The first detent is always 1: a careful touch never jumps. Growing a little more while the turn lasts.
        const int ramp = 10 + (spin_ < 6 ? spin_ : 6);
        const int by = spin_ < 2 || pace_ >= 100 ? 1 : 80 * ramp / ((pace_ < 1 ? 1 : pace_) * 10);
        t.by = by < 1 ? 1 : by > 16 ? 16 : by, t.pace = pace_;
        full_ = spin_ >= 4 && pace_ <= (full_ ? kFullOut : kFullIn);
        t.full = full_;
        return t;
    }
    int spin_ = 0, way_ = 0, pace_ = 250, held_ = 0;
    uint32_t at_ = 0, held_at_[kMost] = {};
    bool full_ = false;
};

// The knob's two contacts, read by the app itself in audio() (every 1.33 ms, however busy the main context is) and
// counted a detent at a time. Enaga reads them once a main-loop pass: under a loaded song a pass lasts several blocks,
// and detents go by unseen even at a medium pace.
// The contacts bounce, for longer than a reading on simon's B, C and D (recorded on the unit, 25 Dec 2026): so a
// detent is what is seen around its middle (both contacts low), never a sum of quarters, which a bounce puts out for the
// detents after it; and a way only guessed (a position gone by unseen) is never taken for one seen.
class Contacts {
public:
    // The contacts now (bit 0, bit 1; 3 at rest, as Enaga's encoders.c). +: 3, 2, 0, 1, 3... Returns -1, 0 or +1 detent.
    int read(uint32_t phase) {
        const int now = int(phase & 3), was = was_;
        if (!known_) { known_ = true, was_ = now, done_ = now != 3; return 0; }
        if (now == was) return 0;
        was_ = now;
        int out = 0;
        if (now == 3) {                                // at rest: the next detent starts afresh
            if (!done_) out = unsure_ ? way_ : across_;   // (the middle alone was seen: the way last taken)
            unsure_ = done_ = false, across_ = 0;
        } else if (now == 0) {                         // the middle: it came by one side, or straight from the rest
            across_ = 0;
            if (done_) return 0;
            if (was == 3) unsure_ = true;
            else out = was == 2 ? 1 : -1;
        } else {
            const int side = now == 2 ? 1 : -1;        // (a detent to the right goes in by 2 and out by 1)
            if (was == 0) {                            // out of the middle: it tells the way, if coming in didn't
                if (unsure_ && !done_) out = -side;
            } else if (was != 3) {                     // from one side to the other: by the rest or by the middle, unseen
                if (done_) done_ = false, across_ = 0;
                else if (side != way_) out = way_;
                else across_ = -side;                  // (the way back, if the rest comes next)
            }
        }
        if (out) way_ = out, done_ = now != 3, across_ = 0;
        return out;
    }

private:
    int was_ = 3, way_ = 1;
    int across_ = 0;             // gone from side to side against the way last taken: that way's detent, if nothing else follows
    bool known_ = false, done_ = false, unsure_ = false;   // done_: this detent is counted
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
