// EasyDAW, mode song: two grooves, so that a song can follow another without a hole.
//
// One plays (on air), the other is filled meanwhile with the next song (from RAM: the shelf, storage.hpp). At the bar asked, the ticks
// go to the next one, counted from its own start: to it, PLAY was just pressed. The one that leaves gets no more ticks: its last notes, already
// sequenced (Groove::kLeadJobs jobs ahead), are heard up to the bar, where its tracks fall silent (over 5 ms); its delay, DUB and
// reverb ring on alone (Groove::ring_out) over the new one's first bars. (All of it kept playing, notes let go: 40 points
// of load, over 100 % with two full songs.) Nothing is copied or converted at the bar itself. clean: its echoes and reverb stop too (20 ms).
//
// Who writes what: the main context fills the idle groove and asks (arm, cancel); the one computing the sound (main, or audio()
// while main is away: app/ahead.hpp) does the change, in the job that holds the bar.
#pragma once

#include <stdint.h>

#include "ahead.hpp"
#include "chain.hpp"
#include "groove.hpp"

namespace easydaw {

class Decks {
public:
    Groove groove[2];

    // ---- main context ----
    int on_air() const { return on_air_; }
    bool leaving() const { return leaving_ >= 0 || dirty_; }   // the other one is still heard, or not rinsed yet: not to be filled
    void let_go() { clean_ = true; }                   // its tail ends now (27 ms): its groove is needed
    // Each pass: the one that has left is emptied of what it still held (its echoes would come back with its next song).
    void rinse_some() {
        if (!dirty_ || leaving_ >= 0) return;
        if (groove[1 - on_air_].rinse(rinsed_)) rinsed_ = rinsed_ + 1;
        else { rinsed_ = 0; dirty_ = false; }
    }
    bool armed() const { return armed_; }
    uint32_t changes() const { return changes_; }      // one more each time the next song has taken over
    // Stopped: what the one on air plays as (its place), from `from` ticks into it. (chain none: a morceau on its own.)
    void begin_with(const chain::Playing &playing, uint32_t from) {
        restart();
        playing_[on_air_] = playing;
        from_ = from;
    }
    // The other groove, filled, takes over when this one's clock (counted from its own start) comes to `at`, `from` ticks into its own.
    // The tempos: each song's own.
    // same: the same morceau again; what the hand did over it without REC stays, else the next one starts without any of it.
    void arm(uint32_t at, bool clean, float tempo_here, float tempo_next, const chain::Playing &next, uint32_t from, bool same = false) {
        armed_ = false;
        fence();
        here_ = false, same_ = same;
        at_ = base_ + at - from_;
        clean_ = clean;
        tempo_[on_air_] = tempo_here, tempo_[1 - on_air_] = tempo_next;
        playing_[1 - on_air_] = next;
        next_from_ = from;
        fence();
        armed_ = true;
    }
    // The same morceau, the same blocks: this groove goes on, a round more, at `at` of its own clock in the next place: no seam at all.
    void arm_here(uint32_t at, const chain::Playing &next) {
        armed_ = false;
        fence();
        at_ = base_ + at - from_;
        here_ = true;
        next_here_ = next;
        fence();
        armed_ = true;
    }
    void cancel() { armed_ = false; }
    // The hand over the song without REC (chain::Live), on the morceau heard. carry: with REC, the tracks cut and the lines written by it, still held
    // over the next place when it is the same morceau (handed to live there, until the main context writes them: chain_passed).
    chain::Live &live() { return live_[on_air_]; }
    const chain::Live &live() const { return live_[on_air_]; }
    void carry(uint64_t lanes, uint8_t tracks) { carry_tracks_ = tracks; carry_lanes_ = lanes; }
    const chain::Playing &playing() const { return playing_[on_air_]; }
    void set_playing(const chain::Playing &p) { if (!(playing_[on_air_] == p)) playing_[on_air_] = p; }   // (its automations or its length changed)
    // Enaga's tempo is to become this one's (0: nothing to do), once.
    float take_tempo() { const float t = tempo_due_; if (t > 0.0f) tempo_due_ = 0.0f; return t; }
    // Where the song on air is, from the clock all of them share.
    uint32_t own(uint32_t position) const { const uint32_t b = base_, f = from_; return (position < b ? 0 : position - b) + f; }
    int32_t since() const { return int32_t(from_) - int32_t(base_); }   // (what own() adds: the clock's ticks to its own)
    void restart() {                                   // PLAY, STOP
        armed_ = false;
        fence();
        base_ = 0;
        from_ = 0;
        clean_ = true;                                 // (the one that left: its tail goes in 27 ms, no click)
        playing_[0] = playing_[1] = chain::Playing();
        for (chain::Live &v : live_) v.on = 0, v.cut = 0, v.given = 0;
        carry_lanes_ = 0; carry_tracks_ = 0;
        for (Groove &g : groove) g.set_over(chain::Over()), g.song_lines(nullptr, 0, 0.0f);
    }
    // Stopped: the other one is the one heard from the next job on (render_pending until on_air says so).
    void put_on_air(int which) { restart(); turn_to_ = which; }
    // Around a passage every track is computed ahead, the open one too (simon, 26 Dec: a little later under the hand rather than a click):
    // whatever holds the main context then, what is left to do when due is the mix. ticks: how long before.
    bool passing(uint32_t position, uint32_t ticks) const {
        return (armed_ && !here_ && int32_t(at_ - position) < int32_t(ticks)) || (leaving_ >= 0 && jobs_ < kPassJobs);
    }

    // ---- the one computing ----
    uint32_t parts_ready(bool begun) const {
        const uint32_t ready = groove[on_air_].parts_ready(begun);
        return leaving_ < 0 || alone_ ? ready : ready & groove[leaving_].parts_ready(begun);
    }
    bool work_ahead(bool brief = false, uint32_t room = 0xffffffffu) {
        // The leaving one first: due before anything of the new one. Up to its bar only: past it, it would be computed for nobody. (Left
        // until due, its tracks and the new one's fell on the same few blocks: 23 ms lost at a passage, simon's journal, 26 Dec.)
        if (leaving_ >= 0 && !alone_ && groove[leaving_].work_ahead(brief, room, &last_)) return true;
        return groove[on_air_].work_ahead(brief, room);
    }
    void send_wires(uint32_t block) { for (Groove &g : groove) g.send_wires(block); }   // audio()
    void set_brief(bool on) { for (Groove &g : groove) g.set_brief(on); }
    void render_part(int part, AheadJob &job, float *left, float *right) {
        // (MIDI OUT: a job filed whole, computed before the next audio(); one block more in case it is late. About 5 ms before the sound.)
        if (part == 0) { begin(job); for (Groove &g : groove) g.set_midi_base(job.block + kJobBlocks + 1); }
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
        if (young_ >= Groove::kLeadJobs || part < Groove::kSendsPart) g.render_part(part, ticks_[on_air_], count_[on_air_], left, right, kJobFrames);
        if (part + 1 == kJobParts && young_ < Groove::kLeadJobs) young_++;
        g.set_clock_view(nullptr);
        if (part + 1 == kJobParts && leaving_ >= 0) meet(left, right);
    }

private:
    static constexpr uint32_t kDrain = Groove::kLeadJobs;   // jobs until the new song's first notes are heard: the old one's tracks are computed no longer
    static constexpr uint32_t kPassJobs = 12000 / kJobFrames;   // a quarter of a second after
    static constexpr uint32_t kFade = 1;               // the last of them, over which they fall silent (5 ms): two songs at once is more than the unit can do
    static constexpr uint32_t kLongest = 8 * 48000 / kJobFrames; // jobs: 8 s of tail at most (meet: 20 with a long DUB)
    static constexpr uint32_t kQuiet = 12000 / kJobFrames; // silent for a quarter of a second: gone
    static void fence() { __asm__ __volatile__("" ::: "memory"); }

    void begin(const AheadJob &job) {
        if (const int to = turn_to_; to >= 0 && leaving_ < 0 && !dirty_) {
            turn_to_ = -1;
            if (to != on_air_) {
                leaving_ = on_air_;                    // (stopped: as at a bar, what still rings going softly)
                on_air_ = to;
                base_ = 0;
                from_ = 0;
                base_was_ = 0, from_was_ = 0;
                tempo_[0] = tempo_[1] = job.clock.tempo;
                alone_ = false, jobs_ = quiet_ = 0;
                clean_ = true;
                groove[leaving_].set_live_track(-1);
                last_ = groove[leaving_].sequenced();
                gain_ = 1.0f, young_ = Groove::kLeadJobs;
            }
        }
        if (armed_ && !job.skipped)
            for (uint32_t i = 0; i < job.tick_count; i++)
                if (job.ticks[i].tick >= at_) { if (here_) go_on(); else change(); break; }
        // each groove its ticks and its clock, counted from its own start
        for (int d = 0; d < 2; d++) {
            if (d != on_air_ && d != leaving_) continue;
            enaga::clock::State &v = view_[d];
            v = job.clock;
            const uint32_t start = d == on_air_ ? base_ : base_was_, from = d == on_air_ ? from_ : from_was_;
            if (v.position < start) v.position = from, v.fraction = 0.0f;
            else v.position = v.position - start + from;
            if (leaving_ >= 0) v.tempo = tempo_[d];
            uint32_t n = 0;
            for (uint32_t i = 0; i < job.tick_count; i++) {
                const enaga::clock::Tick &t = job.ticks[i];
                if (d == on_air_ ? t.tick < base_ : t.tick >= base_) continue;
                ticks_[d][n] = t;
                ticks_[d][n].tick = t.tick - start + from;
                n++;
            }
            count_[d] = n;
        }
        if (const chain::Playing &p = playing_[on_air_]; p.chain && job.clock.running) {
            const uint32_t at = uint32_t(view_[on_air_].position);
            chain::Over o = chain::over_at(p, at);
            const chain::Live &hand = live_[on_air_];
            if (!p.hold && !(p.last && place_in(p, at) >= p.ticks)) o.mutes = uint8_t((o.mutes | hand.cut) & ~hand.given), o.given = uint8_t((o.given | hand.given) & ~hand.cut);
            groove[on_air_].set_over(o);
            if (p.hold) groove[on_air_].song_lines(nullptr, 0, 0.0f);   // (gone down into: the morceau's own)
            else groove[on_air_].song_lines(&p.chain->tracks, p.place, chain::along(p, at), &hand);
        }
        if (leaving_ < 0) return;
        jobs_++;
        alone_ = jobs_ > kDrain;
        if (jobs_ == kDrain + 1) groove[leaving_].hush();
        if (alone_) view_[leaving_].running = 0;
        groove[leaving_].set_dry(jobs_ + kFade <= kDrain ? 1.0f : alone_ ? 0.0f : float(kDrain - jobs_) / float(kFade));
    }
    void go_on() {
        armed_ = false;
        carry_over(live_[on_air_]);
        playing_[on_air_] = next_here_;
        changes_ = changes_ + 1;
    }
    void carry_over(chain::Live &v) {
        const chain::Playing &p = playing_[on_air_];
        if (!p.chain || (!carry_lanes_ && !carry_tracks_)) return;
        uint8_t off, on;
        p.chain->tracks.cuts_at(p.place, p.ticks, &off, &on);
        v.cut |= off & carry_tracks_, v.given |= on & carry_tracks_;
        for (int l = 0; l < chain::kTrackLanes; l++) {
            const chain::Line *const n = carry_lanes_ >> l & 1u ? p.chain->tracks.line(l, p.place) : nullptr;
            if (!n) continue;
            bool none;
            const float x = chain::line_at(*n, 1.0f, &none);
            if (!none) v.aim[l] = n->aim, v.value[l] = int8_t(x < 0.0f ? x - 0.5f : x + 0.5f), v.on |= uint64_t(1) << l;
        }
    }
    void change() {
        armed_ = false;
        chain::Live &next = live_[1 - on_air_];
        if (same_) carry_over(live_[on_air_]), next = live_[on_air_]; else next.on = 0, next.cut = 0, next.given = 0;
        leaving_ = on_air_;
        base_was_ = base_, from_was_ = from_;
        base_ = at_;
        from_ = next_from_;
        fence();
        on_air_ = 1 - on_air_;
        alone_ = false, jobs_ = quiet_ = 0;
        groove[leaving_].set_live_track(-1);
        last_ = groove[leaving_].sequenced();
        for (int d = 0; d < 2; d++) groove[d].set_own_tempo(tempo_[d]);
        tempo_due_ = tempo_[on_air_];
        gain_ = 1.0f, young_ = 0;
        changes_ = changes_ + 1;
    }
    void meet(float *left, float *right) {
        const float to = clean_ && jobs_ > kDrain ? (gain_ > 0.2f ? gain_ - 0.2f : 0.0f) : 1.0f;
        const float step = (to - gain_) / float(kJobFrames), g0 = gain_;
        float most = 0.0f;
        for (uint32_t i = 0; i < kJobFrames; i++) {
            const float g = g0 + step * float(i);
            const float l = l_[i] * g, r = r_[i] * g, a = l * l + r * r;
            most = a > most ? a : most;
            left[i] += l, right[i] += r;
        }
        gain_ = to;
        if (!alone_) return;
        quiet_ = most < 1e-8f ? quiet_ + 1 : 0;
        // (DUB on a time over a half: silent as long as that between two repeats, and longer to die away)
        const float repeat = groove[leaving_].dub_repeat();
        if (quiet_ > kQuiet + uint32_t(repeat * (48000.0f / float(kJobFrames))) || jobs_ > (repeat > 0.0f ? 5 * kLongest / 2 : kLongest) || (clean_ && gain_ <= 0.0f)) end_leaving();
    }
    void end_leaving() {
        groove[on_air_].set_own_tempo(0.0f), groove[leaving_].set_own_tempo(0.0f);
        groove[leaving_].ring_again();
        groove[leaving_].set_over(chain::Over());
        groove[leaving_].song_lines(nullptr, 0, 0.0f);
        fence();
        rinsed_ = 0;
        dirty_ = true;
        fence();
        leaving_ = -1;
    }

    volatile int on_air_ = 0, leaving_ = -1, turn_to_ = -1;
    volatile bool armed_ = false, clean_ = false, dirty_ = false;
    volatile int rinsed_ = 0;                          // rinse()'s steps done
    volatile uint32_t at_ = 0, next_from_ = 0;
    volatile uint32_t changes_ = 0;
    volatile float tempo_due_ = 0.0f;
    chain::Playing playing_[2], next_here_;
    bool here_ = false, same_ = false;
    volatile uint64_t carry_lanes_ = 0;
    volatile uint8_t carry_tracks_ = 0;
    chain::Live live_[2];
    float tempo_[2] = {};                              // each song's
    volatile uint32_t base_ = 0, from_ = 0;            // the tick the one on air started at, and where in it
    uint32_t base_was_ = 0, from_was_ = 0;
    bool alone_ = false;
    uint32_t jobs_ = 0, quiet_ = 0, young_ = Groove::kLeadJobs;
    float gain_ = 1.0f;
    enaga::clock::State view_[2] = {};
    enaga::clock::Tick ticks_[2][kAheadTicks];
    uint32_t count_[2] = {};
    float l_[kJobFrames], r_[kJobFrames];
    uint32_t last_ = 0;                                // the leaving one's tracks: computed up to there
};

}  // namespace easydaw
