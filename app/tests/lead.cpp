// The song's clock ahead of Enaga's (app/lead.hpp) on a PC: python3 -B <sdk>/tools/host_test.py app lead
#include <enaga/testing.hpp>

#include "../lead.hpp"

using namespace enaga::testing;
using namespace easydaw;

int main() {
    Checks t;
    static Lead lead;
    // Blocks as on the unit: Enaga's clock first, then audio(), then the main context (kept away for `away` blocks as
    // Enaga's clock is due). Where the ticks of both fall, in frames: the sound of this one's kLeadBlocks later.
    const auto play = [&](float tempo, int away, int early, bool &ordered, double &first, double &worst) {
        enaga::clock::set_tempo(tempo);
        lead.set_early(early, 0);
        double ours[4096], theirs[4096];
        uint32_t n = 0, m = 0;
        ordered = lead.start() && lead.running() && lead.state().position == 0;
        for (uint32_t b = 0; b < 3000; b++) {
            enaga::clock::Tick real[16], ticks[16];
            const uint32_t k = enaga::clock::ticks(real, 16);
            for (uint32_t i = 0; i < k && m < 4096; i++) theirs[m++] = double(b * kHalfFrames);   // (sent at the block's start)
            Lead::State now;
            const uint32_t got = lead.block(ticks, 16, now);
            for (uint32_t i = 0; i < got && n < 4096; i++) {
                ordered = ordered && ticks[i].tick == n && ticks[i].frame < kHalfFrames;
                ours[n++] = double((b + kLeadBlocks) * kHalfFrames + ticks[i].frame);
            }
            if (b < kLeadBlocks - 1 || b >= kLeadBlocks - 1 + uint32_t(away)) lead.poll();
        }
        first = (ours[0] - theirs[0]) / 48.0, worst = 0.0;
        for (uint32_t i = 200; i < m && i < n; i++) {
            const double off = (ours[i] - theirs[i]) / 48.0 - double(early);
            if (off > worst || -off > worst) worst = off < 0.0 ? -off : off;
        }
        lead.stop();
        const bool stopped = !lead.running();
        enaga::clock::Tick none[16];
        Lead::State now;
        ordered = ordered && stopped && lead.block(none, 16, now) == 0 && !now.running;
    };
    for (float tempo : {60.0f, 133.0f, 300.0f}) {
        bool ordered;
        double first, worst;
        play(tempo, 0, 0, ordered, first, worst);
        t.check("every tick once, in order, and STOP", ordered);
        t.check("the first clock as the first step is heard", first == 0.0);
        t.check("then within a block of it", worst < 1.4);
        play(tempo, 5, 0, ordered, first, worst);                   // (a slow frame as it was due)
        t.check("started late: every tick once all the same", ordered);
        t.check("started late: back together", worst < 1.4);
        for (int early : {-50, -7, 10, 16, 17, 30, 50}) {        // (HORLOGE OUT: the clock that much before the sound)
            play(tempo, 0, early, ordered, first, worst);
            t.check("HORLOGE OUT: every tick once", ordered);
            t.check("HORLOGE OUT: from the first step", first > double(early) - 1.4 && first < double(early) + 1.4);
            t.check("HORLOGE OUT: and on", worst < 1.4);
        }
    }
    return t.finish();
}
