// SWING, tight and wide, the drums' own over it, and what a knob turned while playing does to the notes, on a PC:
// python3 -B <sdk>/tools/host_test.py app swing
#include <enaga/testing.hpp>

#include <cmath>
#include <memory>
#include <vector>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
constexpr double kStepFrames = 6000.0;                  // a 16th at 120
std::unique_ptr<Groove> made() {
    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    for (int t = 0; t < kTrackCount; t++) g->clear_track(t);
    return g;
}
struct Note { double at; int row; };                    // (in steps from the start)
// The notes of a track, as they start (to a job: 2.7 ms); `each` is called before every job.
template <class F> std::vector<Note> notes(Groove &g, int track, double bars, F each) {
    uint32_t was[kRows];
    for (int r = 0; r < kRows; r++) was[r] = g.fired(track, r);
    enaga::clock::set_tempo(120.0f);
    enaga::clock::start();
    std::vector<Note> out;
    for (int i = 0; i < int(bars * 96000.0 / kJobFrames); i++) {
        each(i);
        enaga::clock::Tick ticks[32];
        uint32_t count = 0;
        for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) {
            const uint32_t more = enaga::clock::ticks(ticks + count, 16);
            for (uint32_t k = count; k < count + more; k++) ticks[k].frame += at;
            count += more;
        }
        float l[kJobFrames] = {}, r[kJobFrames] = {};
        g.render(ticks, count, l, r, kJobFrames);
        for (int row = 0; row < kRows; row++)
            for (; was[row] != g.fired(track, row); was[row]++) out.push_back({double(i) * kJobFrames / kStepFrames, row});
    }
    enaga::clock::stop();
    return out;
}
std::vector<Note> notes(Groove &g, int track, double bars) { return notes(g, track, bars, [](int) {}); }
// Whether the 16 notes of each bar fall where that swing puts them (a tick or so either way: the human swing).
bool falls(const std::vector<Note> &n, float swing, int bars) {
    if (int(n.size()) != 16 * bars) { std::printf("%d notes, not %d\n", int(n.size()), 16 * bars); return false; }
    for (int i = 0; i < int(n.size()); i++) {
        const double want = i + swing_late(i % 16, swing);
        if (std::fabs(n[size_t(i)].at - want) > 0.064 + kJobFrames / kStepFrames) { std::printf("step %d at %.3f, not %.3f (swing %.0f)\n", i, n[size_t(i)].at, want, double(swing)); return false; }
    }
    return true;
}
void all_steps(Groove &g, int track, int row) { for (int s = 0; s < 16; s++) g.set_step(track, row, s, true); }
}  // namespace

int main() {
    Checks t;
    // Where the steps go: the tight one the even 16ths' neighbours, the wide one the off beat and what is around it.
    t.check("tight: the 8ths stay", swing_late(2, 25.0f) == 0.0f && swing_late(1, 25.0f) == 0.5f);
    t.check("wide: the off beat at three quarters of the beat, the 16ths half way", swing_late(2, -25.0f) == 1.0f && swing_late(1, -25.0f) == 0.5f && swing_late(3, -25.0f) == 0.5f);
    for (int w : {-25, -16, -1, 0, 1, 16, 25})
        for (int track : {int(kDrums), int(kBass)}) {
            auto g = made();
            all_steps(*g, track, 3);
            g->set_swing(50 + w);
            t.check("the song's swing: every step in its place", falls(notes(*g, track, 3.99), float(w), 4));
        }
    // The drums' own over it: the kit's, one drum's, both; the other tracks stay.
    for (int song : {-25, -10, 0, 10, 25})
        for (int add : {-64, -30, 30, 64}) {
            for (int which = 0; which < 3; which++) {
                auto g = made();
                all_steps(*g, kDrums, 3), all_steps(*g, kBass, 2);
                g->set_swing(50 + song);
                if (which != 1) g->set_strip(kDrums, Groove::kKitSwing, which == 2 ? add / 2 : add);
                if (which != 0) g->set_strip(kDrums, Groove::kDrumSwing + 3, which == 2 ? add - add / 2 : add);
                t.check("the drums' SWING: every step in its place", falls(notes(*g, kDrums, 3.99), g->swing_of(kDrums, 3), 4));
                t.check("the drums' SWING: the bass stays", falls(notes(*g, kBass, 3.99), float(song), 4));
            }
            t.check("the end of the knob is the most, either way", Groove::swung_over(float(song), 64) == 25.0f && Groove::swung_over(float(song), -64) == -25.0f);
        }
    {   // One drum's: the others keep the song's.
        auto g = made();
        all_steps(*g, kDrums, 3);
        g->set_strip(kDrums, Groove::kDrumSwing + 5, 64);
        t.check("another drum's SWING: this one stays", falls(notes(*g, kDrums, 3.99), 0.0f, 4));
        for (int s = 0; s < 16; s++) g->record_strip(kDrums, Groove::kDrumSwing + 3, s, s < 8 ? 64 : 0);
        const auto n = notes(*g, kDrums, 0.99);
        t.near("a step's own SWING", n[1].at, 1.5, 0.03);
        t.near("a step without", n[9].at, 9.0, 0.01 + kJobFrames / kStepFrames);
    }
    {   // With DECALE: both.
        auto g = made();
        for (int s : {4, 5}) g->set_step(kDrums, 3, s, true);
        g->set_strip(kDrums, Groove::kKitSwing, 32), g->set_nudge(kDrums, 3, 5, 32), g->set_nudge(kDrums, 3, 4, -32);
        const auto n = notes(*g, kDrums, 0.99);
        t.check("with DECALE: two notes", n.size() == 2);
        t.near("DECALE early, on the beat", n[0].at, 3.75, 0.04), t.near("DECALE late, on a swung step", n[1].at, 5.5, 0.02 + kJobFrames / kStepFrames);
        auto s = made();
        s->set_step(kBass, 2, 5, true), s->set_swing(75), s->set_nudge(kBass, 2, 5, -32);
        t.near("DECALE early on a step the song swings", notes(*s, kBass, 0.99)[0].at, 5.25, 0.04);
    }
    {   // DECALE early on notes in a row: each once (they played twice).
        auto g = made();
        all_steps(*g, kDrums, 3);
        for (int s = 1; s < 16; s++) g->set_nudge(kDrums, 3, s, -30);
        const auto n = notes(*g, kDrums, 3.99);
        t.check("DECALE early, notes in a row: each once", n.size() == 64);
    }
    // Turned while playing: no note lost, none twice.
    for (int which = 0; which < 4; which++) {
        auto g = made();
        for (int r = 0; r < kRows; r++) all_steps(*g, kDrums, r);
        uint32_t dice = 77u + uint32_t(which);
        const auto n = notes(*g, kDrums, 39.95, [&](int i) {
            dice = dice * 1664525u + 1013904223u;
            if (i % 7 && which != 3) return;
            const int v = i > int(38 * 96000 / kJobFrames) ? 0 : int(dice >> 25) - 64;   // (still at the end: the last ones not cut)
            if (which == 0 || which == 3) g->set_swing(50 + v * 25 / 64);
            if (which == 1 || which == 3) g->set_strip(kDrums, Groove::kKitSwing, v);
            if (which == 2 || which == 3) g->set_strip(kDrums, Groove::kDrumSwing + int(dice >> 8 & 7u), v);
        });
        int count[kRows] = {};
        double close = 9.0, last[kRows];
        for (double &x : last) x = -9.0;
        for (const Note &x : n) { count[x.row]++; close = std::fmin(close, x.at - last[x.row]), last[x.row] = x.at; }
        std::printf("turned while playing, %d: %d %d %d %d %d %d %d %d notes of 640, %.2f steps apart at least\n", which, count[0], count[1], count[2], count[3], count[4], count[5], count[6], count[7], close);
        bool all = true;
        for (int c : count) all = all && c == 640;
        t.check("turned while playing: every note, once", all);
    }
    {   // REPETE with the drums' SWING: as many hits.
        int hits[2];
        for (int k = 0; k < 2; k++) {
            auto g = made();
            for (int s = 1; s < 16; s += 4) g->set_step(kDrums, 1, s, true), g->record_movement(kDrums, 1, kRoll, s, 60);
            if (k) g->set_strip(kDrums, Groove::kKitSwing, 40);
            hits[k] = int(notes(*g, kDrums, 7.99).size());
        }
        std::printf("rolls: %d hits, swung %d\n", hits[0], hits[1]);
        t.check("the rolls with it: as many hits", hits[0] > 40 && hits[0] == hits[1]);
    }
    return t.finish();
}
