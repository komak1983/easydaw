// EasyDAW: the song's clock, run ahead of Enaga's by the time the sound takes to come out (simon, 22 Dec: no gap between
// the clock and the sound, to play live with other machines).
//
// Enaga sends its MIDI clock and SYNC pulses as its own clock reaches each tick, and follows an outside clock the same way.
// The sound of a tick leaves 39 ms after audio() is given it (the ring of app/ahead.hpp, the steps' lead, the block
// being played): an EasyDAW that followed Enaga's ticks was 39 ms behind the machines it leads, and 40 behind the one it
// follows. So the steps follow this clock instead, that much ahead of Enaga's:
//   CLOCK SRC INT   PLAY starts this clock at once, and Enaga's (START, the first clock and pulse) as the first step is
//                   heard. The sound comes no later than before.
//   MIDI, SYNC      the first step can't be known before it comes: heard 40 ms late. Then this clock runs up to a
//                   half faster until it has its lead, before the second 16th.
// HORLOGE OUT and HORLOGE IN (MIDI D) add to it: a machine that takes 10 ms to answer is sent its clock 10 ms early.
// Turned while playing, this clock glides to its new place.
// Once started it is held to Enaga's position by its speed alone: every tick is given once, in order, and what a
// shaky outside clock does to Enaga's position (it waits at each clock for the next) is smoothed on the way.
//
// The app reads this clock (state(), running()) wherever it read Enaga's: to the sound, it is what Enaga's was.
//
// Who writes what: the main context asks (start, stop) and starts Enaga's clock (poll; clock_control is not for audio());
// audio() (block) does the rest. It interrupts the main context, never the reverse.
#pragma once

#include <stdint.h>

#include <enaga/clock.hpp>

#include "block.hpp"

namespace easydaw {

constexpr uint32_t kLeadBlocks = 29;             // INT: Enaga's blocks from a tick given to its sound (38.7 ms; clocks and steps both leave at a block's start)
constexpr int32_t kFollowFrames = 1888;          // MIDI, SYNC: the same and half a block, the clock taken at the block after it came

class Lead {
public:
    using Tick = enaga::clock::Tick;
    using State = enaga::clock::State;

    // ---- main context ----
    bool start() {                               // PLAY, from the first step; an outside clock: its master's to do (false)
        if (enaga::clock::source() != ENAGA_CLOCK_INTERNAL) return false;
        ask(kPlay);
        return true;
    }
    bool stop() {
        if (enaga::clock::source() != ENAGA_CLOCK_INTERNAL) return false;
        ask(kStop);
        due_ = 0;
        enaga::clock::stop();
        return true;
    }
    // As often as possible: Enaga's clock started when its time has come. (Late, a slow frame: this clock waits for it.)
    void poll() {
        if (!due_) return;
        due_ = 0;
        if (asked_ == seen_ && !enaga::clock::start()) ask(kStop);   // (CLOCK SRC changed meanwhile)
    }
    bool running() const { return asked_ != seen_ ? what_ == kPlay : out_.running != 0; }
    State state() const {
        State s;
        uint32_t turn;
        do {
            turn = turn_;
            fence();
            s = out_;
            fence();
        } while (turn != turn_);
        if (asked_ != seen_) {
            s.running = what_ == kPlay;
            if (s.running) s.position = 0, s.fraction = 0.0f;
        }
        return s;
    }
    // HORLOGE OUT, IN, ms (+: the clock sent earlier than the sound; the sound earlier than the clock followed).
    static constexpr int kMostMs = 50;
    void set_early(int out_ms, int in_ms) { early_out_ = out_ms; early_in_ = in_ms; }
    static bool outside() { return enaga::clock::source() != ENAGA_CLOCK_INTERNAL; }   // following another machine

    // The song's export, computed off line: audio() leaves this clock alone, and each block asked for is the next one, at the song's tempo.
    void drive(bool on) {
        if (on) { begin(0); what_ = kPlay; }
        on_ = on, met_ = false;
        due_ = 0;
        seen_ = asked_;
        out_ = enaga::clock::state();
        out_.running = on, out_.position = 0, out_.fraction = 0.0f;
    }
    uint32_t driven(Tick *out, uint32_t max, State &now) {
        if (asked_ != seen_) { seen_ = asked_; on_ = false; }   // (stop)
        now = enaga::clock::state();
        const uint32_t n = on_ ? go(out, max, now.tempo * float(ENAGA_CLOCK_PPQN) / (60.0f * float(ENAGA_SAMPLE_RATE))) : 0;
        now.running = on_, now.position = whole_, now.fraction = frac_;
        out_ = now;
        return n;
    }

    // ---- audio() ----
    // One of Enaga's blocks: its ticks, as enaga::clock::ticks gives them; `now`: this clock at its end.
    // (Out of line, at the end of tools/hot_text.txt's [hot]: inside audio() it moved all the code placed after it.)
    __attribute__((noinline)) uint32_t block(Tick *out, uint32_t max, State &now) {
#ifdef __EMSCRIPTEN__
        // In a web page, Enaga's stand-in clock only moves on as its ticks are taken (runtime/host/host.cpp).
        if (!outside()) {
            Tick passed[8];
            enaga::clock::ticks(passed, 8);
        }
#endif
        const State real = enaga::clock::state();
        const bool internal = real.source == ENAGA_CLOCK_INTERNAL;
        // How far ahead of Enaga's to be, in frames; below 0 (HORLOGE), behind it.
        const int32_t ahead = internal ? int32_t(kLeadBlocks * kHalfFrames) - 48 * early_out_ : kFollowFrames + 48 * early_in_;
        if (asked_ != seen_) {
            seen_ = asked_;
            due_ = 0;
            on_ = what_ == kPlay && internal;
            met_ = false;
            // Enaga's clock starts this many blocks after this one; before it, at once, and this one waits.
            const int32_t after = (ahead + int32_t(kHalfFrames) / 2) >> 6;
            if (on_) begin(0), start_in_ = after > 1 ? after - 1 : 0, wait_ = after < 1;
        }
        if (real.running) {
            const bool again = met_ && real.position + 24u < last_;   // (stopped and started within a block)
            if (!internal && (!on_ || !met_ || again)) {
                Tick first[1];
                begin(enaga::clock::ticks(first, 1) ? first[0].tick : real.position);
                wait_ = ahead < 0;
                on_ = true;
            }
            if (on_) met_ = true;
            last_ = real.position;
        } else if (met_ || !internal) {
            on_ = met_ = false;                    // (stopped by its master, or by Enaga)
        }

        uint32_t n = 0;
        if (on_) {
            const float per_frame = real.tempo * float(ENAGA_CLOCK_PPQN) / (60.0f * float(ENAGA_SAMPLE_RATE));
            float speed = 1.0f;
            if (met_) {
                const float behind = float(int32_t(real.position - whole_)) + (real.fraction - frac_) + per_frame * float(ahead - int32_t(kHalfFrames));
                if (behind > -0.01f) wait_ = false;
                speed = follow(behind);
            } else if (blocks_++ == start_in_) {
                due_ = 1;                          // (started from the main context, Enaga's clock ticks from the next block)
            }
            if (wait_) speed = 0.0f;
            n = go(out, max, per_frame * speed);       // (speed 0: no tick)
        }
        now = real;
        now.running = on_;
        now.position = whole_;
        now.fraction = frac_;
        out_ = now;
        fence();
        turn_ = turn_ + 1;
        return n;
    }

private:
    enum { kStop, kPlay };
    static void fence() { __asm__ __volatile__("" ::: "memory"); }
    void ask(int what) {
        what_ = what;
        fence();
        asked_ = asked_ + 1;
    }
    // A block on, `step` ticks a frame: the ticks from next_ on that fall in it. (next_ is whole_, just begun, or whole_ + 1.)
    __attribute__((always_inline)) uint32_t go(Tick *out, uint32_t max, float step) {
        const float end = frac_ + step * float(kHalfFrames);
        uint32_t n = 0;
        for (float at = float(int32_t(next_ - whole_)); at < end && n < max; at += 1.0f) {
            const float frame = at > frac_ ? (at - frac_) / step : 0.0f;
            out[n].tick = next_++;
            out[n++].frame = frame < float(kHalfFrames - 1) ? uint32_t(frame) : kHalfFrames - 1;
        }
        const uint32_t passed = uint32_t(end);
        whole_ += passed;
        frac_ = end - float(passed);
        return n;
    }
    void begin(uint32_t tick) { whole_ = next_ = last_ = tick, frac_ = 0.0f, blocks_ = 0; }
    // How fast to run, `behind` ticks of its place: 8 % a tick, gently, for what shakes; from a tick on (the lead to make
    // up as an outside clock starts) a quarter faster, nearly half from three on, more if far behind (its tempo jumped); well past its place (the
    // outside clock waits, or is gone), waiting too.
    static float follow(float behind) {
        const float speed = behind > 10.0f ? (behind < 30.0f ? 1.45f + (behind - 10.0f) * 0.24f : 6.25f) : behind > 3.0f ? 1.45f : behind > 1.0f ? 1.25f : behind < -1.0f ? 1.42f + behind * 0.5f : 1.0f + behind * 0.08f;
        return speed > 0.0f ? speed : 0.0f;
    }

    volatile uint32_t asked_ = 0, seen_ = 0, turn_ = 0;
    volatile int what_ = kStop, due_ = 0;
    State out_ = {};
    bool on_ = false, met_ = false;                // audio() only from here: running; Enaga's clock seen running with it
    bool wait_ = false;                            // at its first tick until Enaga's clock is far enough (HORLOGE)
    volatile int early_out_ = 0, early_in_ = 0;
    uint32_t whole_ = 0, next_ = 0, last_ = 0;
    int32_t blocks_ = 0, start_in_ = 0;
    float frac_ = 0.0f;
};

}  // namespace easydaw
