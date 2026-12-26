// Every instrument taken after every other while a note of the first still sounds, as when the list is gone through playing, on
// each of the three free tracks: python3 -B <sdk>/tools/host_test.py app instruments
// (simon, on the unit: from SHAKU to CLARINET or ORGUE, a huge burst, then the whole song low for good.)
#include <enaga/testing.hpp>

#include <cmath>
#include <cstdio>
#include <memory>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
constexpr int kKinds[3] = {kBass, kPad, kPiano}, kCounts[3] = {kBassModelCount, kPadModelCount, kPianoModelCount};
constexpr int kAll = int(kBassModelCount) + int(kPadModelCount) + int(kPianoModelCount);

// The app's way (try_choice): the track's kind, then the instrument.
void take(Groove &g, int track, int which) {
    int k = 0;
    while (which >= kCounts[k]) which -= kCounts[k++];
    if (g.kind(track) != kKinds[k]) g.set_kind(track, kKinds[k]);
    g.pick_instrument(track, which);
}
double heard(Groove &g, double seconds) {              // the loudest
    double most = 0.0;
    for (int i = 0; i < int(seconds * 48000.0 / kJobFrames); i++) {
        float l[kJobFrames] = {}, r[kJobFrames] = {};
        g.render(nullptr, 0, l, r, kJobFrames);
        for (uint32_t k = 0; k < kJobFrames; k++) {
            const double a = std::fmax(std::fabs(double(l[k])), std::fabs(double(r[k])));
            if (!(a <= most)) most = a;
        }
    }
    return most * double(kVolumeStart * kVolumeStart) / double((kVolumeStart / 4) * (kVolumeStart / 4));
}
}  // namespace

int main() {
    Checks t;
    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    g->set_volume(kVolumeStart / 4);                    // (16 times softer, before the limiter: it hides nothing)
    for (int track = 0; track < kTrackCount; track++) g->clear_track(track);
    // held: the first note never let go; let go: its tail; ARCHET: as let go, the bow all the way.
    static const char *const kHow[3] = {"held", "let go", "let go, ARCHET at the end"};
    for (int track : {int(kBass), int(kPad), int(kPiano)})
        for (int how = 0; how < 3; how++) {
            double most = 0.0;
            int from = 0, to = 0, loud = 0;
            for (int a = 0; a < kAll; a++)
                for (int b = 0; b < kAll; b++) {
                    if (a == b) continue;
                    take(*g, track, a);
                    if (how == 2 && ((g->kind(track) == kPad && g->instrument(track) == kPadCello) || (g->kind(track) == kBass && g->instrument(track) == kBassUpright)))
                        g->set_strip(track, 0, 0), g->set_synth(track, 0, kSoundSettings + 6, 127);
                    g->hit(track, 2, 120);
                    double x = heard(*g, 0.15);
                    if (how) g->release(track, 2);
                    x = std::fmax(x, heard(*g, 0.01));
                    take(*g, track, b);
                    g->hit(track, 4, 120);
                    x = std::fmax(x, heard(*g, 0.25));
                    g->release(track, 4), g->release(track, 2);
                    x = std::fmax(x, heard(*g, 0.1));
                    if (!(x <= most)) most = x, from = a, to = b;
                    loud += !(x < 1.5);             // (two notes at full force: 1.2; the burst was in the hundreds)
                }
            char what[160];
            std::snprintf(what, sizeof what, "track %d, the note before %s: no burst (%.3f at most, from %d to %d; %d of %d)", track, kHow[how], most, from, to, loud, kAll * (kAll - 1));
            t.check(what, loud == 0);
        }
    return t.finish();
}
