// EasyDAW, mode song (branch claude/mode-song, a study): two grooves, so that a song can follow another without a hole.
//
// One plays (on air), the other is filled meanwhile with the next song (from RAM: the shelf, storage.hpp). At the bar asked, the ticks
// go to the next one, counted from 0 again: to it, PLAY was just pressed. The one that leaves gets no more ticks: its last notes, already
// sequenced (Groove::kLeadJobs jobs ahead), are heard up to the bar, where its tracks fall silent (over 5 ms); its delay and reverb ring on alone
// (Groove::ring_out) over the new one's first bars. (All of it kept playing, notes let go: 40 points of load, over 100 % with two full songs.) Nothing is copied or converted at the bar itself.
//
// How they meet: kTails, as above; kCut, the same with 20 ms to fall silent; kBlend, both play together for some bars, one going
// down, the other up (the dearest: two songs at once).
//
// Who writes what: the main context fills the idle groove and asks (arm, cancel); the one computing the sound (main, or audio()
// while main is away: app/ahead.hpp) does the change, in the job that holds the bar.
#pragma once

#include <stdint.h>

#include "ahead.hpp"
#include "groove.hpp"

namespace easydaw {

class Decks {
public:
    enum Meet : uint8_t { kTails, kCut, kBlend };
    Groove groove[2];

    // ---- main context ----
    int on_air() const { return on_air_; }
    bool leaving() const { return leaving_ >= 0; }     // the other one is still heard: not to be filled yet
    bool armed() const { return armed_; }
    uint32_t changes() const { return changes_; }      // one more each time the next song has taken over
    // The other groove, filled, takes over `at` ticks after PLAY (this clock's); kBlend: it starts there, the one on air plays on
    // for `over` ticks. The tempos: each song's own (blended: the one on air's until the end of the blend).
    void arm(uint32_t at, Meet meet, uint32_t over, float tempo_here, float tempo_next) {
        armed_ = false;
        at_ = at;
        meet_ = meet;
        over_ = meet == kBlend ? over : 0;
        tempo_[on_air_] = tempo_here, tempo_[1 - on_air_] = tempo_next;
        fence();
        armed_ = true;
    }
    void cancel() { armed_ = false; }
    // Enaga's tempo is to become this one's (0: nothing to do), once.
    float take_tempo() { const float t = tempo_due_; if (t > 0.0f) tempo_due_ = 0.0f; return t; }
    uint32_t base() const { return base_; }            // the tick the one on air started at
    void restart() { base_ = 0; armed_ = false; if (leaving_ >= 0) end_leaving(); }   // PLAY, STOP
    void set_live(int track) { groove[on_air_].set_live_track(track); }

    // ---- the one computing ----
    uint32_t parts_ready(bool begun) const {
        const uint32_t ready = groove[on_air_].parts_ready(begun);
        return leaving_ < 0 || alone_ ? ready : ready & groove[leaving_].parts_ready(begun);
    }
    bool work_ahead() {
        if (groove[on_air_].work_ahead()) return true;
        // (nothing of the leaving one past its fade: it would be computed for nobody)
        return leaving_ >= 0 && !alone_ && (!ended_ || jobs_ == 0) && groove[leaving_].work_ahead();
    }
    void render_part(int part, AheadJob &job, float *left, float *right) {
        if (part == 0) begin(job);
        if (leaving_ >= 0) {                           // (first: its MIDI notes end before the new song's begin)
            Groove &g = groove[leaving_];
            if (part == 0) enaga_clear(l_, int(kJobFrames)), enaga_clear(r_, int(kJobFrames));
            g.set_clock_view(&view_[leaving_]);
            if (!alone_) g.render_part(part, ticks_[leaving_], count_[leaving_], l_, r_, kJobFrames);
            else if (part + 1 == kJobParts) g.ring_out(l_, r_, kJobFrames);
            g.set_clock_view(nullptr);
        }
        Groove &g = groove[on_air_];
        g.set_clock_view(&view_[on_air_]);
        // (its first notes are heard kLeadJobs jobs after they are sequenced: until then its effects and master have nothing to do)
        if (young_ >= Groove::kLeadJobs || part <= kTrackCount) g.render_part(part, ticks_[on_air_], count_[on_air_], left, right, kJobFrames);
        if (part + 1 == kJobParts && young_ < Groove::kLeadJobs) young_++;
        g.set_clock_view(nullptr);
        if (part + 1 == kJobParts && leaving_ >= 0) meet(left, right);
    }

private:
    static constexpr uint32_t kDrain = Groove::kLeadJobs;   // jobs until the new song's first notes are heard: the old one's tracks are computed no longer
    static constexpr uint32_t kFade = 2;               // the last of them, over which they fall silent (5 ms): two songs at once is more than the unit can do
    static constexpr uint32_t kLongest = 375 * 8;      // jobs: 8 s of tail at most
    static constexpr uint32_t kQuiet = 375 / 4;        // silent for a quarter of a second: gone
    static void fence() { __asm__ __volatile__("" ::: "memory"); }

    void begin(const AheadJob &job) {
        if (armed_ && !job.skipped)
            for (uint32_t i = 0; i < job.tick_count; i++)
                if (job.ticks[i].tick >= at_) { change(); break; }
        // each groove its ticks and its clock, counted from its own start
        for (int d = 0; d < 2; d++) {
            if (d != on_air_ && d != leaving_) continue;
            enaga::clock::State &v = view_[d];
            v = job.clock;
            const uint32_t from = d == on_air_ ? base_ : base_was_;
            if (v.position < from) v.position = 0, v.fraction = 0.0f;
            else v.position -= from;
            if (leaving_ >= 0) v.tempo = heard_[d];
            uint32_t n = 0;
            for (uint32_t i = 0; i < job.tick_count; i++) {
                const enaga::clock::Tick &t = job.ticks[i];
                if (d == on_air_ ? t.tick < base_ : t.tick >= base_ + over_) continue;
                ticks_[d][n] = t;
                ticks_[d][n++].tick -= from;
            }
            count_[d] = n;
        }
        if (leaving_ < 0) return;
        if (!ended_ && (!job.clock.running || job.clock.position >= base_ + over_)) ended_ = true, jobs_ = 0;
        if (ended_) {
            alone_ = ++jobs_ > kDrain;
            if (jobs_ == kDrain + 1) groove[leaving_].hush();
            if (alone_) view_[leaving_].running = 0;
            groove[leaving_].set_dry(jobs_ + kFade <= kDrain ? 1.0f : alone_ ? 0.0f : float(kDrain - jobs_) / float(kFade));
        }
        if (ended_ && over_ && !told_) {
            const float t = tempo_[on_air_];
            told_ = true, heard_[on_air_] = t;
            tempo_due_ = t;
            groove[on_air_].set_own_tempo(t);
        }
    }
    void change() {
        armed_ = false;
        leaving_ = on_air_;
        base_was_ = base_, base_ = at_;
        fence();
        on_air_ = 1 - on_air_;
        ended_ = told_ = alone_ = false, jobs_ = quiet_ = 0;
        groove[leaving_].set_live_track(-1);
        heard_[leaving_] = tempo_[leaving_], heard_[on_air_] = tempo_[over_ ? leaving_ : on_air_];   // (blended: one tempo, the old one, to its end)
        for (int d = 0; d < 2; d++) groove[d].set_own_tempo(heard_[d]);
        if (!over_) tempo_due_ = tempo_[on_air_];
        gain_ = 1.0f, in_ = 0.0f, young_ = 0;
        changes_ = changes_ + 1;
    }
    void meet(float *left, float *right) {
        float to = 1.0f, in = 1.0f;
        if (over_) {                                   // equal power across the blend
            const uint32_t p = view_[on_air_].position;
            const float x = p >= over_ ? 1.0f : float(uint32_t(p)) / float(over_);
            to = enaga::dsp::sin_turns(0.25f * (1.0f - x)), in = enaga::dsp::sin_turns(0.25f * x);
        } else if (meet_ == kCut && ended_ && jobs_ > kDrain) {
            to = gain_ > 0.1f ? gain_ - 0.1f : 0.0f;
        }
        const float step = (to - gain_) / float(kJobFrames), in_step = (in - in_) / float(kJobFrames);
        float most = 0.0f;
        for (uint32_t i = 0; i < kJobFrames; i++) {
            const float g0 = gain_ + step * float(i), g1 = over_ ? in_ + in_step * float(i) : 1.0f;
            const float l = l_[i] * g0, r = r_[i] * g0, a = l * l + r * r;
            most = a > most ? a : most;
            left[i] = left[i] * g1 + l, right[i] = right[i] * g1 + r;
        }
        gain_ = to, in_ = in;
        if (!ended_ || jobs_ <= kDrain) return;
        quiet_ = most < 1e-8f ? quiet_ + 1 : 0;
        if (quiet_ > kQuiet || jobs_ > kLongest || (meet_ == kCut && alone_)) end_leaving();
    }
    void end_leaving() {
        groove[on_air_].set_own_tempo(0.0f), groove[leaving_].set_own_tempo(0.0f);
        groove[leaving_].ring_again();
        fence();
        leaving_ = -1;
    }

    volatile int on_air_ = 0, leaving_ = -1;
    volatile bool armed_ = false;
    volatile uint32_t at_ = 0;
    volatile Meet meet_ = kTails;
    volatile uint32_t over_ = 0, changes_ = 0;
    volatile float tempo_due_ = 0.0f;
    float tempo_[2] = {}, heard_[2] = {};           // each song's; as each hears it just now
    uint32_t base_ = 0, base_was_ = 0;
    bool ended_ = false, told_ = false, alone_ = false;
    uint32_t jobs_ = 0, quiet_ = 0, young_ = Groove::kLeadJobs;
    float gain_ = 1.0f, in_ = 0.0f;
    enaga::clock::State view_[2] = {};
    enaga::clock::Tick ticks_[2][kAheadTicks];
    uint32_t count_[2] = {};
    float l_[kJobFrames], r_[kJobFrames];
};

}  // namespace easydaw
