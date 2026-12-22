// EasyDAW: the sound computed a little ahead (simon, 21 Dec: "absorb the peaks with a light buffer"), and two of
// Enaga's blocks at a time (simon, 22 Dec: "double the buffer, whatever happens").
//
// Enaga plays two buffers of 64 frames (1.33 ms) in turn, and audio() has one block to fill the next. A heavy block
// (a step's notes, the cache refilled) that takes longer is a click, even when the blocks around it are light.
// So audio() doesn't compute the sound: it files its input (the clock's ticks, the microphone) into a job and plays what
// was filed kAheadBlocks blocks earlier. A job is two of Enaga's blocks (kRenderFrames, app/block.hpp: why). The main context
// computes the jobs as soon as they are filed whole (EasyDaw::render_pending, at the start of update() and draw()): from
// then a job has three blocks to be ready, for the two blocks of sound it holds. The price: the sound comes out
// kAheadBlocks x 1.33 ms later (5.3 ms), everything by the same amount, so the steps keep their timing.
//
// If the main context is busy elsewhere when a job falls due (a frame drawn, the card, a song loaded), audio()
// computes it itself if it fits in one block. If not, or if the main context is in the middle of it, the job plays
// silent.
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

constexpr uint32_t kAheadBlocks = 4;          // Enaga's blocks of delay (simon, 22 Dec: doubled, 5.3 ms)
constexpr uint32_t kJobBlocks = kRenderFrames / kHalfFrames;   // Enaga's blocks in a job: 2
constexpr uint32_t kAheadSlots = 4;           // jobs, a power of two: more than kAheadBlocks / kJobBlocks + 1
constexpr uint32_t kAheadTicks = 32;          // a job's ticks at most (a catch-up gives several)
constexpr uint32_t kBlockCycles = 496000;     // one of Enaga's blocks, in the unit's cycles (372 MHz)
constexpr uint32_t kJobCycles = kJobBlocks * kBlockCycles;     // the time of the sound a job holds

struct AheadJob {
    float in[2 * kRenderFrames];              // the input, as audio() got it
    float out[2 * kRenderFrames];             // the sound computed
    enaga::clock::Tick ticks[kAheadTicks];
    uint32_t tick_count;
    enaga::clock::State clock;                // the clock when its first block was filed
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
    // audio(): this block's input, ticks and clock into the job being filled (its second block's ticks 64 frames on).
    void file(const float *in, const enaga::clock::Tick *ticks, uint32_t count, const enaga::clock::State &clock) {
        const uint32_t part = filed_ % kJobBlocks;
        AheadJob &job = jobs_[(filed_ / kJobBlocks) & (kAheadSlots - 1)];
        if (part == 0) job.skipped = false, job.tick_count = 0, job.clock = clock;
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

    // The one computing: the next job to compute, while there is one.
    bool pending() const { return rendered_ != queued(); }
    uint32_t queued() const { return filed_ / kJobBlocks; }    // (the jobs filed whole)
    uint32_t rendered() const { return rendered_; }
    AheadJob &next() { return jobs_[rendered_ & (kAheadSlots - 1)]; }
    void done(uint32_t cycles) {
        account(cycles);
        fence();
        rendered_ = rendered_ + 1;
    }

    // The one computing, before each job: the jobs that have begun to play silent are left out, their ticks given to the
    // job after (the steps they start are heard a little late, never lost).
    void skip_past() {
        while (blocks_left() < 0 && fold()) {}
    }
    // The main context, before each job: overloaded (audio() can't compute the due job itself, inline_fits, and what is
    // left of the block is too short for it), the job due next would play silent, and so would every one after it:
    // left out now, the next has its time and the lead is back. One more silence instead of all of them.
    void take_lead(uint32_t now) {
        skip_past();
        if (blocks_left() != 0 || last_light() < kInlineMost) return;
        if (int32_t(kBlockCycles) - int32_t(now - audio_at_) < int32_t(last_[0] + kBlockCycles / 20)) fold();
    }

    // The main context: computing from here to end() (false: nothing to compute, nothing begun).
    bool begin() {
        rendering_ = 1;
        fence();
        if (pending()) return true;
        rendering_ = 0;
        return false;
    }
    // The main context, before each job: may it start the next one now? Not the job the next audio() plays when
    // that audio() is near (a frame or the card kept the main context away): begun now, it would still be under way
    // when it falls due and that block would play silent (simon's first try: 420 clicks). audio() computes it then,
    // with its whole block, as before. now: the cycle counter (0 on a PC).
    // Right after an audio() it may (that is how the main context takes the lead back after audio() computed one),
    // with half the block left at least and room for half again the costliest of the last two jobs (a step's notes
    // start over the blocks after it, kStepBlocksLate: costly jobs come together).
    bool may_start(uint32_t now) const {
        if (!pending()) return false;
        if (blocks_left() != 0) return true;                   // due a block later or more
        const int32_t left = int32_t(kBlockCycles) - int32_t(now - audio_at_);   // until the next audio()
        if (left < int32_t(kBlockCycles / 2)) return false;
        const uint32_t last = last_[0] > last_[1] ? last_[0] : last_[1];
        return left > int32_t(last + last / 2 + kBlockCycles / 10);
    }
    // audio(): when it began (may_start), and the time it took (taken out of a job the main context was computing).
    void audio_began(uint32_t now) { audio_at_ = now; }
    void audio_took(uint32_t cycles) { audio_spent_ = audio_spent_ + cycles; last_audio_ = cycles; }
    uint32_t audio_spent() const { return audio_spent_; }
    void end() { fence(); rendering_ = 0; }

    // audio(): the jobs already playing silent left out, unless the main context is in the middle of one.
    void settle() { if (!rendering_) skip_past(); }
    // audio(): the job due now is still to compute and the main context isn't computing: audio() does it.
    bool must_render() const { return due() && !ready() && !rendering_; }

    // Overloaded for long (every track, every effect: simon's crash), audio() computing each block takes longer than
    // the block, the main loop never runs and Enaga drops the app after a second. So audio() leaves a block silent
    // when the main loop hasn't run for 16 blocks and the last audio() took most of its block: the main loop goes on
    // (and its guard lightens the sound), clicks but never a crash. Enaga's menu (no update(), a light audio()) is
    // not taken for that.
    void main_alive() { main_passes_ = main_passes_ + 1; }   // main: each update()
    bool starving() {                                         // audio()
        if (main_passes_ != seen_passes_) { seen_passes_ = main_passes_; stale_ = 0; return false; }
        if (stale_ < 1000) stale_++;
        return stale_ > 16 && last_audio_ > kBlockCycles - kBlockCycles / 7;
    }

    // audio(): may it compute the due job itself? Only if the last jobs leave room in its block: an audio() past its
    // block makes Enaga play its last buffer again, and overloaded block after block that is a fast, shrill loop
    // (simon, 21 Dec). Then the block fades out to silence instead (play). One heavy job alone is tried, as before.
    // With no main loop running (Enaga's menu) it tries again after 8 blocks refused: nothing else would.
    bool inline_fits() {
        if (last_light() < kInlineMost) { refused_ = 0; return true; }   // (both last jobs heavy: overloaded for long)
        if (refused_ >= 8 && stale_ > 16) { refused_ = 0; return true; }      // (no main loop to compute any: Enaga's menu)
        refused_++;
        return false;
    }
    uint32_t last_cost() const { return last_[0]; }

    // audio(): out gets the block due (silence while the first ones are filed, or when its job isn't ready). Into a
    // silence and out of it, a fade across the block (from the last sample played, then in from 0): a soft gap, not a
    // step.
    void play(float *out) {
        constexpr uint32_t n = kHalfFrames;
        const AheadJob &job = jobs_[(played_ / kJobBlocks) & (kAheadSlots - 1)];
        if (due() && ready() && !job.skipped) {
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

    // The costs of computing a job, per mille of the time of the sound it holds (over 1000 is no click: a job has
    // 1500 to be ready).
    uint32_t load_average() const { return per_mille(smooth_ >> 7); }
    uint32_t load_peak() const { return per_mille(peak_); }
    uint32_t load_max(bool reset) {           // the highest since the last reset
        const uint32_t m = max_seen_ == max_reset_ ? max_ : 0;
        if (reset) max_reset_ = max_reset_ + 1;
        return per_mille(m);
    }
    // The blocks heard silent or lost: this ring's, plus audio()'s own past its time (Enaga's count).
    uint32_t clicks() const { return late_ + dropped_ + enaga::audio_overruns() - clicks_base_; }
    void clear_clicks() { clicks_base_ = late_ + dropped_ + enaga::audio_overruns(); }   // main: from 0 again (F3's CLR)

private:
    static void fence() { __asm__ __volatile__("" ::: "memory"); }
    bool due() const { return int32_t(filed_ - played_) > int32_t(kAheadBlocks); }
    bool ready() const { return int32_t(rendered_ - played_ / kJobBlocks) > 0; }
    // The next job to compute: how many blocks play before it (0: the next audio() plays it, below: too late).
    int32_t blocks_left() const { return int32_t(rendered_ * kJobBlocks - played_); }
    static constexpr uint32_t kInlineMost = kBlockCycles - kBlockCycles / 20;   // audio() computes a job up to this
    uint32_t last_light() const { return last_[0] < last_[1] ? last_[0] : last_[1]; }
    // The next job left out, its ticks at the start of the one after. False: none after it, or no room for the ticks.
    bool fold() {
        if (queued() - rendered_ < 2) return false;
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
    static uint32_t per_mille(uint32_t cycles) { return uint32_t(uint64_t(cycles) * 1000u / kJobCycles); }
    void account(uint32_t cycles) {
        last_[1] = last_[0], last_[0] = cycles;
        const uint32_t capped = cycles < 4u * kJobCycles ? cycles : 4u * kJobCycles;
        smooth_ = smooth_ + capped - (smooth_ >> 7);
        if (max_seen_ != max_reset_) { max_seen_ = max_reset_; max_ = 0; }
        if (cycles > max_) max_ = cycles;
        if (cycles > peak_) peak_ = cycles;
    }

    AheadJob jobs_[kAheadSlots];
    volatile uint32_t filed_ = 0, rendered_ = 0, played_ = 0;   // blocks filed, jobs computed, blocks played
    volatile int rendering_ = 0;
    volatile uint32_t audio_at_ = 0, audio_spent_ = 0;
    uint32_t last_[2] = {0, 0};
    volatile uint32_t main_passes_ = 0;
    uint32_t seen_passes_ = 0, stale_ = 0, last_audio_ = 0, refused_ = 0;   // (audio() only)
    float tail_l_ = 0.0f, tail_r_ = 0.0f;     // play: the last sample played
    bool silent_ = true;               // the last two jobs' costs (the one computing)
    volatile uint32_t late_ = 0, dropped_ = 0;
    uint32_t clicks_base_ = 0;
    volatile uint32_t smooth_ = 0, max_ = 0, peak_ = 0, max_reset_ = 0, max_seen_ = 0;
};

}  // namespace easydaw
