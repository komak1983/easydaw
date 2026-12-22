// The sound computed ahead (app/ahead.hpp) on a PC: python3 -B <sdk>/tools/host_test.py app ahead
#include <enaga/testing.hpp>

#include <vector>

#include "../ahead.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
uint32_t filed = 0;
void file(Ahead &a) {                                  // audio(): a block filed, one tick in it, numbered
    AheadJob *job = a.fill();
    if (!job) return;
    job->tick_count = 1;
    job->ticks[0].tick = filed++;
    job->ticks[0].frame = 5;
    a.publish();
}
void compute(Ahead &a, std::vector<uint32_t> &ticks, uint32_t cycles) {
    AheadJob &job = a.next();
    for (uint32_t k = 0; k < job.tick_count; k++) ticks.push_back(job.ticks[k].tick);
    for (float &x : job.out) x = 0.5f;
    a.done(cycles);
}
}  // namespace

int main() {
    Checks t;
    static Ahead a;
    std::vector<uint32_t> ticks;
    float out[2 * ENAGA_BLOCK_FRAMES];
    const auto heard = [&] { return out[2 * ENAGA_BLOCK_FRAMES - 1] > 0.4f; };
    // On time: every block computed as it is filed.
    for (int i = 0; i < 10; i++) { file(a); a.play(out); compute(a, ticks, 1000); }
    t.check("on time: heard", heard());
    // Three blocks with nobody computing: silent. Then one job a block again (no time for two).
    for (int i = 0; i < 5; i++) { file(a); a.play(out); }
    t.check("nobody computing: silent", !heard());
    int silent = 0;
    for (int i = 0; i < 10; i++) {
        file(a);
        a.skip_past();
        if (a.pending()) compute(a, ticks, 1000);
        a.play(out);
        silent += heard() ? 0 : 1;
    }
    t.check("one job a block is enough to be heard again", silent == 0);
    bool all = true;
    for (uint32_t k = 0; k < ticks.size(); k++) all = all && ticks[k] == k;
    t.check("no tick lost or played twice by the blocks left out", all && ticks.size() + kAheadBlocks == filed);
    // Overloaded, too late for the job due next: it is left out (one silent block), the one after has its time.
    static Ahead b;
    std::vector<uint32_t> more;
    filed = 0;
    for (int i = 0; i < 6; i++) { file(b); b.audio_began(0); b.play(out); if (i >= 2) while (b.pending() && b.rendered() + 2 < b.queued()) compute(b, more, kBlockCycles); }
    while (b.pending() && b.rendered() + kAheadBlocks < b.queued()) compute(b, more, kBlockCycles);
    const uint32_t before = b.rendered();
    b.take_lead(kBlockCycles / 2);
    t.check("overloaded and late: the job due next is left out", b.rendered() == before + 1);
    file(b);
    b.play(out);
    t.check("a job left out plays silent, not what its place held", !heard());
    return t.finish();
}
