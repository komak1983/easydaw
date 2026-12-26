// EasyDAW: the sound computed a little ahead (simon, 21 Dec: "absorb the peaks with a light buffer"), and four of
// Enaga's blocks at a time (simon, 22 Dec: "double the buffer, whatever happens"; doubled again on 24 Dec).
//
// Enaga plays two buffers of 64 frames (1.33 ms) in turn, and audio() has one block to fill the next. A heavy block
// (a step's notes, the cache refilled) that takes longer is a click, even when the blocks around it are light.
// So audio() doesn't compute the sound: it files its input (the clock's ticks, the microphone) into a job and plays what
// was filed kAheadBlocks blocks earlier. A job is four of Enaga's blocks (kJobFrames, app/block.hpp: why). The main context
// computes the jobs as soon as they are filed whole (EasyDaw::render_pending, at the start of update() and draw()): from
// then a job has four blocks to be ready, as long as it lasts, and most tracks are done before that (Groove::work_ahead). The price: the sound comes out
// kAheadBlocks x 1.33 ms later (9.3 ms), everything by the same amount, so the steps keep their timing.
//
// If the main context is busy elsewhere as a job falls due (a frame drawn, the card, a song loaded), audio() computes
// it itself, in parts (kJobParts: the notes, each track, the effects): a job lasts four blocks and can cost more than one,
// so audio() begins it a few calls before it plays and goes on at the next call, never past its own block. The main
// context may take the job up again where audio() left it. In one piece (tried first) every job of more than one
// block, so any song above 50 %, played silent as soon as a frame took over two blocks. If it still isn't ready, or if
// the main context is in the middle of a part, the block plays silent.
//
// A job that played silent is not computed afterwards: its ticks go to the next job (fold) and the next job is
// computed at once. Computed all the same (before), it left the sound late for good: above about 80 % for
// long, a single late block made every block after it play silent until the load fell.
//
// Who writes what: audio() writes filed_ and played_, the one computing (main, or audio() while the main context is
// not computing) writes rendered_ and the costs. rendering_ (main only) says the main context is computing; audio()
// interrupts the main context, never the reverse, so a job is never computed by both.
#pragma once

#include <stdint.h>

#include <enaga/app.hpp>
#include <enaga/clock.hpp>

#include "block.hpp"

namespace easydaw {

constexpr uint32_t kAheadBlocks = 7;          // Enaga's blocks of delay (6: a few blocks lost everything on, a job then has less than its own length to be ready)
constexpr uint32_t kJobBlocks = kJobFrames / kHalfFrames;   // Enaga's blocks in a job: 4
constexpr uint32_t kAheadSlots = 8;           // jobs, a power of two: more than kAheadBlocks / kJobBlocks + 1
constexpr uint32_t kAheadTicks = 32;          // a job's ticks at most (a catch-up gives several)
constexpr int kJobParts = 11;                 // the parts a job is computed in (Groove::kRenderParts)
constexpr uint32_t kBlockCycles = 496000;     // one of Enaga's blocks, in the unit's cycles (372 MHz)
constexpr uint32_t kJobCycles = kJobBlocks * kBlockCycles;     // the time of the sound a job holds

struct AheadJob {
    float in[2 * kJobFrames];              // the input, as audio() got it
    float out[2 * kJobFrames];             // the sound computed
    enaga::clock::Tick ticks[kAheadTicks];
    uint32_t tick_count;
    enaga::clock::State clock;                // the clock when its first block was filed
    uint32_t block;                           // audio()'s count then (MIDI OUT, Groove::set_midi_base)
    bool skipped;                             // not computed (its time past): plays silent
};

class Ahead {
public:
    // audio(): is there room for this block? No when the main context is stuck in one job for 6 blocks or more: the block
    // is lost, its ticks left with the clock (the next block gets them).
    bool room() {
        if (filed_ % kJobBlocks != 0 || queued() - rendered_ < kAheadSlots) return true;
        dropped_ = dropped_ + 1;
        return false;
    }
    // audio(): this block's input, ticks and clock into the job being filled (each next block's ticks 64 frames on).
    void file(const float *in, const enaga::clock::Tick *ticks, uint32_t count, const enaga::clock::State &clock, uint32_t block = 0) {
        const uint32_t part = filed_ % kJobBlocks;
        AheadJob &job = jobs_[(filed_ / kJobBlocks) & (kAheadSlots - 1)];
        if (part == 0) job.skipped = false, job.tick_count = 0, job.clock = clock, job.block = block;
        uint32_t n = job.tick_count;
        for (uint32_t i = 0; i < count && n < kAheadTicks; i++) {
            job.ticks[n] = ticks[i];
            job.ticks[n++].frame += part * kHalfFrames;
        }
        job.tick_count = n;
        __builtin_memcpy(job.in + 2 * part * kHalfFrames, in, sizeof(float) * 2 * kHalfFrames);
        fence();
        filed_ = filed_ + 1;
    }

    // The main context, audio() leaving the sound to it (the song's export): does the next block filed begin a job; and the ring as if
    // all that is in it had been played, but the last blocks (silent ones).
    bool even() const { return filed_ % kJobBlocks == 0; }
    void play_from_here() { played_ = filed_ - kAheadBlocks; silent_ = true, tail_l_ = tail_r_ = 0.0f; }

    // The one computing: the next job to compute, while there is one.
    bool pending() const { return rendered_ != queued(); }
    uint32_t queued() const { return filed_ / kJobBlocks; }    // (the jobs filed whole)
    uint32_t rendered() const { return rendered_; }
    AheadJob &next() { return jobs_[rendered_ & (kAheadSlots - 1)]; }
    int part() const { return part_; }                         // the next part of it to compute
    void part_done(uint32_t cycles) {                          // that part computed; the last one: the job is ready
        if (!(ready_ & (1u << part_))) part_was_[part_] = part_cost_[part_], part_cost_[part_] = cycles;
        spent_ += cycles;
        if (part_ + 1 < kJobParts) { part_ = part_ + 1; return; }
        account(spent_);
        spent_ = 0;
        part_ = 0;
        fence();
        rendered_ = rendered_ + 1;
    }

    // The next job's parts that cost nothing, their track computed in the time left before (a bit a part), and what that cost.
    void set_ready(uint32_t parts) { ready_ = parts; }
    bool take_spare() {                        // the main context: nothing filed left to compute; computing from here to end()
        rendering_ = 1;
        fence();
        if (!pending()) return true;
        rendering_ = 0;
        return false;
    }
    void spare_done(uint32_t cycles) { spent_ += cycles; }
    // audio(), nothing left to compute: does it compute a track ahead? When the main context hasn't gone round since the
    // last audio() (a slow frame): kept for its return, all the tracks fell on it at once, too late for the job after.
    bool may_spare(uint32_t now) {
        const bool away = main_passes_ == spare_passes_;
        spare_passes_ = main_passes_;
        return away && !rendering_ && !pending() && now - audio_at_ < kBlockCycles / 3;
    }

    // What a job begun now may take, from audio(): the block's end less a fifth of it (the cache, its own end).
    uint32_t spare_room(uint32_t now) const { return kBlockCycles / 5 * 4 - (now - audio_at_); }

    // The one computing, before each job: the jobs that have begun to play silent are left out, their ticks given to the
    // job after (the steps they start are heard a little late, never lost).
    void skip_past() {
        while (blocks_left() < 0 && fold()) {}
    }
    // The main context, before each job: overloaded, what is left of the block and the next audio() are too short for the
    // job due next: it would play silent, and so would every one after it. Left out now, the next has its time and the
    // lead is back. One more silence instead of all of them. The guess is a hopeful one: when the job before came just too late
    // (its first block silent, its second heard) and this one is due next again, it isn't believed any more. (His song
    // M03 near its limit: 34 blocks silent in a row, every other one, for a single block of delay; 23 Dec.)
    void take_lead(uint32_t now) {
        skip_past();
        if (blocks_left() == 0 && (halves_ != 0 || int32_t(hopeful()) > left_of_block(now) + int32_t(kInlineMost))) fold();
    }

    // The main context: computing from here to end() (false: nothing to compute, nothing begun).
    bool begin() {
        rendering_ = 1;
        fence();
        if (pending()) return true;
        rendering_ = 0;
        return false;
    }
    // The next audio() plays another job than the next one: the main context has time for two parts of it at once.
    bool time_for_two() const { return blocks_left() > 0; }
    // The main context, before each part: may it compute it now? Not one of the job the next audio() plays when that
    // audio() would come in the middle (a frame or the card kept the main context away): it would play silent (simon's
    // first try: 420 clicks). audio() computes the rest then, with its whole block. now: the cycle counter (0 on a PC).
    bool may_start(uint32_t now) const {
        if (!pending()) return false;
        if (blocks_left() != 0) return true;                   // due a block later or more
        return int32_t(part_guess(part_)) < left_of_block(now);
    }
    // audio(): when it began (may_start), and the time it took (taken out of a job the main context was computing).
    void audio_began(uint32_t now) { audio_at_ = now; }
    void audio_took(uint32_t cycles) { audio_spent_ = audio_spent_ + cycles; last_audio_ += (int32_t(cycles) - last_audio_) / 2; }
    uint32_t audio_spent() const { return audio_spent_; }
    void end() { fence(); rendering_ = 0; }

    // audio(): the jobs already playing silent left out, unless the main context is in the middle of one.
    void settle() { if (!rendering_) skip_past(); }
    // audio(), before each part: does it compute one, the main context away? began: when this audio() did.
    // The job this call plays: while it fits. The next one: when what is left of it is more than the calls before it
    // plays can hold; always at the last of them (the main context has been away since it was filed).
    bool must_render(uint32_t now) {
        if (rendering_ || !pending()) return false;
        const uint32_t spent = now - audio_at_;
        // Not begun, and it can't be ready in time: left out now (one silence), or each job after it would be late too.
        if (part_ == 0 && blocks_left() >= 0 && spent + hopeful() > uint32_t(blocks_left() + 1) * kInlineMost) fold();
        const int32_t left = blocks_left();
        if (left > 1 && to_come() < uint32_t(left) * (kInlineMost / 2)) return false;   // (a part is never cut: up to half of a block lost)
        // Two blocks or more before it plays: half its cost more kept free. A track played by hand, or a song's first notes, may cost that
        // much more than the job before (0.73 of a block, then 1.17), and past its block, three are silent. The main context is back by then.
        if (left > 1 && spent + part_guess(part_) / 2 * 3 >= kInlineMost) return false;
        // (the one this call plays: closer to the block's end, a late part is a click for sure)
        return left == 0 ? spent + part_guess(part_) < kBlockCycles - kBlockCycles / 25 : spent + part_guess(part_) < kInlineMost;
    }

    // Overloaded for long (every track, every effect: simon's crash), audio() computing each block takes longer than
    // the block, the main loop never runs and Enaga drops the app after a second. So audio() leaves a block silent
    // when the main loop hasn't run for 16 blocks and the last few audio() took most of their block: the main loop goes on
    // (and its guard lightens the sound), clicks but never a crash. Enaga's menu (no update(), a light audio()) is
    // not taken for that.
    void main_alive() { main_passes_ = main_passes_ + 1; }   // main: each update()
    bool starving() {                                         // audio()
        if (main_passes_ != seen_passes_) { seen_passes_ = main_passes_; stale_ = 0; return false; }
        if (stale_ < 1000) stale_++;
        return stale_ > 16 && last_audio_ > int32_t(kBlockCycles - kBlockCycles / 7);
    }

    // audio(): out gets the block due (silence while the first ones are filed, or when its job isn't ready). Into a
    // silence and out of it, a fade across the block (from the last sample played, then in from 0): a soft gap, not a
    // step.
    void play(float *out) {
        constexpr uint32_t n = kHalfFrames;
        const AheadJob &job = jobs_[(played_ / kJobBlocks) & (kAheadSlots - 1)];
        const bool heard = due() && ready() && !job.skipped;
        if (due() && played_ % kJobBlocks == 0) halves_ = !heard && !job.skipped;   // (this job's first block missed: take_lead)
        if (heard) {
            __builtin_memcpy(out, job.out + 2 * n * (played_ % kJobBlocks), sizeof(float) * 2 * n);
            if (silent_)                                            // back from a silence: in from 0
                for (uint32_t i = 0; i < n; i++) {
                    const float g = float(i) * (1.0f / float(n));
                    out[2 * i] *= g, out[2 * i + 1] *= g;
                }
            silent_ = false;
        } else {
            float l = tail_l_, r = tail_r_;
            const float step = 1.0f / float(n);
            for (uint32_t i = 0; i < n; i++) {                      // the last sample played, down to 0
                const float g = 1.0f - float(i + 1) * step;
                out[2 * i] = l * g, out[2 * i + 1] = r * g;
            }
            silent_ = true;
            if (due()) late_ = late_ + 1;
        }
        tail_l_ = out[2 * n - 2], tail_r_ = out[2 * n - 1];
        if (due()) played_ = played_ + 1;
    }

    // The costs of computing a job, per mille of the time of the sound it holds (over 1000 is no click by itself: the tracks behind are
    // computed ahead).
    uint32_t load_average() const { return per_mille(smooth_ >> 7); }
    uint32_t load_peak() const { return per_mille(peak_); }
    uint32_t load_max(bool reset) {           // the highest since the last reset
        const uint32_t m = max_seen_ == max_reset_ ? max_ : 0;
        if (reset) max_reset_ = max_reset_ + 1;
        return per_mille(m);
    }
    // The blocks heard silent or lost: this ring's, plus audio()'s own past its time (Enaga's count).
    uint32_t clicks() const { return late_ + dropped_ + enaga::audio_overruns() - clicks_base_; }
    uint32_t late() const { return late_; }
    uint32_t dropped() const { return dropped_; }
    void clear_clicks() { clicks_base_ = late_ + dropped_ + enaga::audio_overruns(); }   // main: from 0 again (F3's CLR)

private:
    static void fence() { __asm__ __volatile__("" ::: "memory"); }
    bool due() const { return int32_t(filed_ - played_) > int32_t(kAheadBlocks); }
    bool ready() const { return int32_t(rendered_ - played_ / kJobBlocks) > 0; }
    // The next job to compute: how many blocks play before it (0: the next audio() plays it, below: too late).
    int32_t blocks_left() const { return int32_t(rendered_ * kJobBlocks - played_); }
    static constexpr uint32_t kInlineMost = kBlockCycles - kBlockCycles / 10;   // audio() computes parts up to this: past its
    // block, Enaga plays its last buffer again, and block after block that is a fast, shrill loop (simon, 21 Dec)
    int32_t left_of_block(uint32_t now) const { return int32_t(kBlockCycles) - int32_t(now - audio_at_); }   // until the next audio()
    uint32_t part_guess(int p) const {        // what a part should cost: the dearer of its last two, and an eighth
        const uint32_t most = part_cost_[p] > part_was_[p] ? part_cost_[p] : part_was_[p];
        return most ? most + most / 8 : kBlockCycles / 8;   // (never computed yet: a guess)
    }
    uint32_t to_come() const {                // what is left of the next job
        uint32_t sum = 0;
        for (int p = part_; p < kJobParts; p++) if (!(ready_ & (1u << p))) sum += part_guess(p);
        return sum;
    }
    // The next job left out, its ticks at the start of the one after. False: none after it, or no room for the ticks.
    bool fold() {
        if (part_ != 0 || queued() - rendered_ < 2) return false;   // (begun: its notes are started, it is finished)
        AheadJob &from = next(), &to = jobs_[(rendered_ + 1) & (kAheadSlots - 1)];
        const uint32_t a = from.tick_count, b = to.tick_count;
        if (a + b > kAheadTicks) return false;
        for (uint32_t i = b; i-- > 0;) to.ticks[a + i] = to.ticks[i];
        for (uint32_t i = 0; i < a; i++) to.ticks[i] = from.ticks[i], to.ticks[i].frame = 0;
        to.tick_count = a + b;
        from.skipped = true;
        fence();
        rendered_ = rendered_ + 1;
        return true;
    }
    uint32_t hopeful() const {                // the same without the margin, the mean of its last two: left out only if hopeless
        uint32_t sum = 0;
        for (int p = part_; p < kJobParts; p++) if (!(ready_ & (1u << p))) sum += part_cost_[p] / 2 + part_was_[p] / 2;
        return sum;
    }
    static uint32_t per_mille(uint32_t cycles) { return uint32_t(uint64_t(cycles) * 1000u / kJobCycles); }
    void account(uint32_t cycles) {
        const uint32_t capped = cycles < 4u * kJobCycles ? cycles : 4u * kJobCycles;
        smooth_ = smooth_ + capped - (smooth_ >> 7);
        if (max_seen_ != max_reset_) { max_seen_ = max_reset_; max_ = 0; }
        const uint32_t two = cycles / 2 + last_job_ / 2;   // (the tracks ahead are computed every other job: two together)
        last_job_ = cycles;
        if (two > max_) max_ = two;
        if (two > peak_) peak_ = two;
    }

    AheadJob jobs_[kAheadSlots];
    volatile uint32_t filed_ = 0, rendered_ = 0, played_ = 0;   // blocks filed, jobs computed, blocks played
    volatile int rendering_ = 0;
    volatile uint32_t audio_at_ = 0, audio_spent_ = 0;
    volatile int part_ = 0;                   // the next job's part to compute, the costs of each and of those done
    uint32_t part_cost_[kJobParts] = {}, part_was_[kJobParts] = {}, spent_ = 0, last_job_ = 0;
    volatile uint32_t ready_ = 0;
    volatile uint32_t main_passes_ = 0;
    uint32_t seen_passes_ = 0, stale_ = 0, spare_passes_ = 0;
    int32_t last_audio_ = 0;                     // (audio() only)
    float tail_l_ = 0.0f, tail_r_ = 0.0f;     // play: the last sample played
    bool silent_ = true;
    volatile uint32_t late_ = 0, dropped_ = 0;
    volatile uint32_t halves_ = 0;            // play: the last job begun came too late for its first block
    uint32_t clicks_base_ = 0;
    volatile uint32_t smooth_ = 0, max_ = 0, peak_ = 0, max_reset_ = 0, max_seen_ = 0;
};

}  // namespace easydaw
