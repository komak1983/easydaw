// The sound computed ahead (app/ahead.hpp) on a PC: python3 -B <sdk>/tools/host_test.py app ahead
#include <enaga/testing.hpp>

#include <algorithm>
#include <vector>

#include "../ahead.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
uint32_t filed = 0;
void file(Ahead &a) {                                  // audio(): a block filed, one tick in it, numbered
    static const float in[2 * kHalfFrames] = {};
    if (!a.room()) return;
    enaga::clock::Tick tick = {};
    tick.tick = filed++;
    tick.frame = 5;
    a.file(in, &tick, 1, enaga::clock::State{});
}
void compute(Ahead &a, std::vector<uint32_t> &ticks, uint32_t cycles) {
    AheadJob &job = a.next();
    for (uint32_t k = 0; k < job.tick_count; k++) ticks.push_back(job.ticks[k].tick);
    for (float &x : job.out) x = 0.5f;
    while (a.part() != kJobParts - 1) a.part_done(cycles / kJobParts);
    a.part_done(cycles / kJobParts);
}
}  // namespace

int main() {
    Checks t;
    static Ahead a;
    std::vector<uint32_t> ticks;
    float out[2 * ENAGA_BLOCK_FRAMES];
    const auto heard = [&] { return out[2 * ENAGA_BLOCK_FRAMES - 1] > 0.4f; };
    // On time: every job computed as it is filed whole.
    for (int i = 0; i < 10; i++) { file(a); a.play(out); while (a.pending()) compute(a, ticks, 1000); }
    t.check("on time: heard", heard());
    file(a), file(a);
    t.check("a job's second block's ticks 64 frames on", a.next().tick_count == 2 && a.next().ticks[0].frame == 5 && a.next().ticks[1].frame == 5 + kHalfFrames);
    a.play(out), a.play(out);
    // Nobody computing for as long as the lead: silent. Then one job every two blocks again (no time for more).
    for (int i = 0; i < 4; i++) { file(a); a.settle(); a.play(out); }
    t.check("nobody computing: silent", !heard());
    int silent = 0;
    for (int i = 0; i < 20; i++) {
        file(a);
        a.settle();
        if (i % 2 == 1 && a.pending()) compute(a, ticks, 1000);
        a.play(out);
        silent += i >= 2 && !heard() ? 1 : 0;
    }
    t.check("one job every two blocks is enough to be heard again", silent == 0);
    while (a.pending()) compute(a, ticks, 1000);
    bool all = true;
    for (uint32_t k = 0; k < ticks.size(); k++) all = all && ticks[k] == k;
    t.check("no tick lost or played twice by the jobs left out", all && ticks.size() == filed);
    // Overloaded, too late for the job due next: it is left out (one silence), the one after has its time.
    static Ahead b;
    std::vector<uint32_t> more;
    filed = 0;
    for (int i = 0; i < 8; i++) { file(b); if (i < 4 && b.pending()) compute(b, more, kJobCycles); b.audio_began(0); b.play(out); }
    // (4 blocks played or silent before the lead: the next audio() plays the third job, still to compute)
    const uint32_t before = b.rendered();
    b.take_lead(kBlockCycles / 2);
    t.check("overloaded and late: the job due next is left out", b.rendered() == before + 1);
    file(b);
    b.play(out);
    t.check("a job left out plays silent, not what its place held", !heard());
    // The main context away (a long frame), each job one block and a half: audio() alone computes it over two of its calls.
    static Ahead c;
    std::vector<uint32_t> alone;
    filed = 0;
    uint32_t now = 1000, longest = 0;
    int gaps = 0;
    const uint32_t cost = 3 * kBlockCycles / 2 / kJobParts;
    for (int i = 0; i < 60; i++) {
        const uint32_t from = now;
        c.audio_began(now);
        file(c);
        c.settle();
        while (c.must_render(now)) {
            if (c.part() == 0) for (uint32_t k = 0; k < c.next().tick_count; k++) alone.push_back(c.next().ticks[k].tick);
            for (float &x : c.next().out) x = 0.5f;
            now += cost, c.part_done(cost);
        }
        c.play(out);
        longest = std::max(longest, now - from);
        c.audio_took(now - from);
        gaps += i > 12 && !heard() ? 1 : 0;
        now = from + kBlockCycles;
    }
    t.check("the main context away, 75 %: heard all along", gaps == 0);
    t.check("never past audio()'s own block", longest < kBlockCycles);
    bool in_order = !alone.empty();
    for (uint32_t k = 0; k < alone.size(); k++) in_order = in_order && alone[k] == k;
    t.check("every tick once, in order", in_order);
    // Near the limit, the main context late once by a block: it gets its lead back by leaving a job out, instead of playing every
    // job after it by its second half only. Time in tenths of a block: audio() at each whole block, the main context between.
    static Ahead d;
    std::vector<uint32_t> late;
    filed = 0;
    int lost = 0, busy = 0;
    for (int i = 0; i < 200; i++) {
        d.audio_began(0);
        file(d);
        d.play(out);
        lost += i > 12 && !heard() ? 1 : 0;
        if (i == 60) busy += 25;                       // (away for two blocks and a half)
        for (int tenth = 0; tenth < 10; tenth++) {
            if (busy > 0) { busy--; if (busy == 0 && d.part() != 0) d.part_done(3 * kBlockCycles / 2 / kJobParts); continue; }
            if (!d.pending()) continue;
            d.take_lead(uint32_t(tenth) * (kBlockCycles / 10));
            if (!d.pending()) continue;
            for (uint32_t k = 0; k < d.next().tick_count; k++) late.push_back(d.next().ticks[k].tick);
            for (float &x : d.next().out) x = 0.5f;
            while (d.part() != kJobParts - 1) d.part_done(3 * kBlockCycles / 2 / kJobParts);
            busy = 18;                                 // (1.9 blocks for a job of two, its own cost 1.5: the screen takes the rest)
        }
    }
    t.check("late once near the limit: a few blocks, not every other one", lost > 0 && lost <= 6);
    return t.finish();
}
