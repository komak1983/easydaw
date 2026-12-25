// A track's automations on a loop of its own, over the blocks (Groove::Loops), and how much they all move (set_dose), on a PC:
// python3 -B <sdk>/tools/host_test.py app loops
#include <enaga/testing.hpp>

#include <cmath>
#include <memory>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
std::unique_ptr<Groove> made() {
    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    for (int t = 0; t < kTrackCount; t++) g->clear_track(t);
    return g;
}
void job(Groove &g) {
    enaga::clock::Tick ticks[32];
    uint32_t count = 0;
    for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) {
        const uint32_t more = enaga::clock::ticks(ticks + count, 16);
        for (uint32_t k = count; k < count + more; k++) ticks[k].frame += at;
        count += more;
    }
    float l[kJobFrames] = {}, r[kJobFrames] = {};
    g.render(ticks, count, l, r, kJobFrames);
}
// Plays; `each` is called at each new 16th, with how many went by.
template <class F> void play(Groove &g, int steps, F each) {
    enaga::clock::set_tempo(240.0f);
    enaga::clock::start();
    int last = -1, seen = 0;
    for (int i = 0; i < 40000 && seen < steps; i++) {
        job(g);
        const int at = g.master_playhead();
        if (at < 0 || at == last) continue;
        each(seen++), last = at;
    }
    enaga::clock::stop();
    job(g);
}
void settle(Groove &g) { for (int i = 0; i < 200; i++) g.settle_some(); }
void let_go(Groove &g) { for (int i = 0; i < 260; i++) job(g); }   // (what was just written is heard as it is a moment: the hand first)
}  // namespace

int main() {
    Checks t;
    const int kPar = kReverb;                          // (a setting of a track's rows, not a note's)
    {   // On the blocks, as made; then its own: what the blocks had, one after the other; then written all along.
        auto g = made();
        for (int st = 0; st < 16; st++) {
            g->record_mix(kBass, kMixVolume, st, st);
            g->record_synth(kBass, 0, 1, st, 2 * st);
            g->record_strip(kBass, Groove::kCrunch, st, 3 * st);
            g->record_tone(kBass, 0, st, 4 * st);
            g->record_movement(kBass, 0, kPar, st, 5 * st);
        }
        g->copy_block(0, 1);
        for (int st = 0; st < 16; st++) g->record_mix(kPiano, kMixPan, st, st);
        t.check("a track on its blocks, as made", !g->own_loop(kBass) && g->track_halves(kBass) == 0 && g->loop_steps(kBass) == 16 && g->loops().stale);
        g->set_track_halves(kBass, 5);
        const auto at = [&](int st) { return g->mix_movement(kBass, kMixVolume, Groove::kExact + st); };
        t.check("its own loop: 2 bars and a half", g->own_loop(kBass) && g->loop_steps(kBass) == 40 && at(3) == 3 && at(19) == 3 && at(39) == 7);
        int wrong = 0;
        play(*g, 100, [&](int n) {
            const int w = n % 40 % 16;
            wrong += g->mix_now(kBass, kMixVolume) != w || g->synth_now(kBass, 0, 1) != 2 * w || g->strip_now(kBass, Groove::kCrunch) != 3 * w ||
                     g->tone_now(kBass, 0) != 4 * w || g->value_at(kBass, 0, kPar, g->master_playhead()) != 5 * w || g->mix_now(kPiano, kMixPan) != (g->block() == 0 ? n % 16 : g->mix(kPiano, kMixPan));
        });
        t.check("every kind of setting plays on it, the other tracks on their blocks", wrong == 0);
        for (int st = 0; st < 40; st++) {
            g->record_mix(kBass, kMixVolume, Groove::kExact + st, 40 + st);
            g->record_synth(kBass, 0, 1, Groove::kExact + st, st);
            g->record_strip(kBass, Groove::kCrunch, Groove::kExact + st, 100 - st);
            g->record_tone(kBass, 0, Groove::kExact + st, st + 7);
            g->record_movement(kBass, 0, kPar, Groove::kExact + st, 99 - st);
        }
        wrong = 0;
        play(*g, 100, [&](int n) {
            const int w = n % 40;
            wrong += g->mix_now(kBass, kMixVolume) != 40 + w || g->synth_now(kBass, 0, 1) != w || g->strip_now(kBass, Groove::kCrunch) != 100 - w ||
                     g->tone_now(kBass, 0) != w + 7 || g->value_at(kBass, 0, kPar, g->master_playhead()) != 99 - w || g->loop_step(kBass) != w;
        });
        t.check("longer than the blocks, all along", wrong == 0);
        const Groove::Loops kept = g->loops();
        const uint32_t serial = g->loops_serial();
        // A STEP held: that step of each round of the blocks.
        g->record_mix(kBass, kMixVolume, g->held_step(kBass, 0, 4), 11);
        t.check("a STEP held: that step of each bar", at(4) == 11 && at(20) == 11 && at(36) == 11 && at(5) == 45 && g->mix_movement(kBass, kMixVolume, g->held_step(kBass, 0, 4)) == 11);
        g->clear_mix_movement(kBass, kMixVolume, g->held_step(kBass, 0, 4));
        t.check("and given back", at(4) == kNoMovement && at(20) == kNoMovement);
        // A note's own stays on its step.
        g->record_movement(kBass, 0, kPitch, Groove::kExact + 18, 3);
        t.check("what a note carries stays the block's", g->movement(kBass, 0, kPitch, 2) == 3 || g->on_notes(kBass, kPitch));
        g->clear_synth_movements(kBass, 0, 1);
        g->clear_movements(kBass, 0, kPar);
        t.check("one setting's cleared", !g->synth_moving(kBass, 0, 1) && !g->has_movements(kBass, 0, kPar) && g->tone_moving(kBass, 0) && g->strip_moving(kBass, Groove::kCrunch));
        g->restore_loops(&kept, serial);
        t.check("put back (undo, the card)", g->loops_serial() == serial && g->synth_moving(kBass, 0, 1) && at(20) == 60 && g->loop_steps(kBass) == 40);
        g->set_track_halves(kBass, 0);
        t.check("the block's length: the blocks' own again", !g->own_loop(kBass) && g->mix_movement(kBass, kMixVolume, 5) == 5 && g->tone_movement(kBass, 0, 5) == 20 && g->synth_movement(kBass, 0, 1, 5) == kNoMovement);
        g->set_track_halves(kBass, 5);
        t.check("and back: its own, kept meanwhile", at(20) == 60);
        Groove::Loops bad = kept;
        bad.mark = 0;
        g->adopt_loops(&bad);
        t.check("a file that isn't one: none", !g->loops_used() && !g->own_loop(kBass));
        // Too many: said, nothing broken.
        for (int tr = 0; tr < kTrackCount; tr++) g->set_track_halves(tr, 2);
        for (int tr = 0; tr < kTrackCount; tr++) for (int r = 0; r < kRows; r++) for (int p = 0; p < kParamCount; p++) if (!g->on_notes(tr, p)) g->record_movement(tr, r, p, Groove::kExact + 1, 1);
        for (int r = 0; r < kRows; r++) for (int k = 0; k < 6; k++) g->record_synth(kDrums, r, k, Groove::kExact, 5);
        t.check("more settings than places: said", g->loops_full());
    }
    {   // One curve on its own loop among the others (simon, 25 Dec): over the blocks, over its track's loop, GLOBAL's.
        auto g = made();
        const int mix = g->lane_of(kBass, Groove::kLoopMix, kMixVolume), tone = g->lane_of(kBass, Groove::kLoopTone, 0), par = g->lane_of(kBass, Groove::kLoopParam, kPar);
        const int drum = g->lane_of(kDrums, Groove::kLoopParam, 3 * 16 + kFilter), cut = g->lane_of(kDrums, Groove::kLoopStrip, Groove::kDrumCut);
        for (int st = 0; st < 16; st++) {
            g->record_mix(kBass, kMixVolume, st, st), g->record_tone(kBass, 0, st, 4 * st), g->record_movement(kBass, 0, kPar, st, 5 * st);
            g->record_movement(kDrums, 3, kFilter, st, st), g->record_strip(kDrums, Groove::kDrumCut, st, 2 * st);
            g->record_strip(kBass, Groove::kCrunch, st, 3 * st);
        }
        const auto wrong = [&](int steps, int mix_n, int tone_n, int par_n, int rest_n) {
            int bad = 0;
            play(*g, steps, [&](int n) {
                bad += g->mix_now(kBass, kMixVolume) != n % mix_n % 16 || g->tone_now(kBass, 0) != 4 * (n % tone_n % 16) || g->value_at(kBass, 0, kPar, g->master_playhead()) != 5 * (n % par_n % 16) ||
                       g->strip_now(kBass, Groove::kCrunch) != 3 * (n % rest_n % 16) || g->value_at(kDrums, 3, kFilter, g->master_playhead()) != n % (mix_n == 16 ? 16 : 40) % 16 ||
                       g->strip_now(kDrums, Groove::kDrumCut) != 2 * (n % (mix_n == 16 ? 16 : 8));
            });
            return bad;
        };
        t.check("on the blocks", wrong(40, 16, 16, 16, 16) == 0);
        t.check("each its own, the others on the blocks", g->set_lane_apart(kBass, mix, 3) && g->set_lane_apart(kBass, tone, 5) && g->set_lane_apart(kBass, par, 1) && g->set_lane_apart(kDrums, drum, 5) &&
                g->set_lane_apart(kDrums, cut, 1) && !g->own_loop(kBass) && wrong(200, 24, 40, 8, 16) == 0);
        t.check("their lengths", g->lane_apart(mix) == 3 && g->loop_steps(kBass, mix) == 24 && g->loop_steps(kBass) == 16 && g->loops_heard(1u << kBass) == (1u << 2 | 1u << 4 | 1u << 0));
        int bad = 0;
        play(*g, 60, [&](int n) {                      // (REC: where each is)
            bad += g->rec_lane(kBass, mix) != Groove::kExact + n % 24 || g->rec_step(kBass, 0, kPar) != Groove::kExact + n % 8 || g->rec_step(kBass) != n % 16 ||
                   g->rec_lane(kBass, g->lane_of(kBass, Groove::kLoopStrip, Groove::kCrunch)) != n % 16;
        });
        t.check("where REC writes", bad == 0);
        g->record_mix(kBass, kMixVolume, Groove::kExact + 20, 77);
        t.check("written on its own, each round", g->mix_movement(kBass, kMixVolume, Groove::kExact + 20) == 77 && g->loops().mv[44][0] == 77 && g->mix_movement(kBass, kMixVolume, 4) == 4);
        const Groove::Loops kept = g->loops();
        g->set_lane_apart(kBass, mix, 0);
        t.check("back to the blocks: theirs again", g->lane_apart(mix) == 0 && g->mix_movement(kBass, kMixVolume, 4) == 4 && g->rec_lane(kBass, mix) < Groove::kExact);
        g->set_lane_apart(kBass, mix, 3);
        t.check("and back: its own, kept meanwhile", g->mix_movement(kBass, kMixVolume, Groove::kExact + 20) == 77);
        g->set_lane_apart(kBass, mix, 0), g->record_mix(kBass, kMixVolume, 4, 9), g->set_lane_apart(kBass, mix, 3);
        t.check("the blocks changed since: taken from them again", g->mix_movement(kBass, kMixVolume, Groove::kExact + 20) == 9);
        g->clear_mix_movements(kBass, kMixVolume);
        t.check("cleared: the blocks' isn't heard again", !g->mix_moving(kBass, kMixVolume) && g->tone_moving(kBass, 0));
        g->record_mix(kBass, kMixVolume, Groove::kExact + 2, 5);
        t.check("recorded again", g->mix_moving(kBass, kMixVolume) && g->mix_movement(kBass, kMixVolume, Groove::kExact + 2) == 5);
        g->adopt_loops(&kept);
        t.check("the card's: as it was", g->lane_apart(mix) == 3 && g->lane_apart(drum) == 5 && g->mix_movement(kBass, kMixVolume, Groove::kExact + 20) == 77);
        g->record_mix(kBass, kMixVolume, Groove::kExact + 20, 4), g->record_mix(kBass, kMixVolume, Groove::kExact + 4, 4);
        g->set_track_halves(kBass, 4);
        t.check("the track on a loop: the curves on their own stay so", g->lane_apart(tone) == 5 && g->own_loop(kBass) && wrong(200, 24, 40, 8, 32) == 0);
        g->set_lane_apart(kBass, tone, 0);
        t.check("one the track's again", g->lane_apart(tone) == 0 && wrong(100, 24, 32, 8, 32) == 0);
        g->set_track_halves(kBass, 0);
        t.check("the track on the blocks again", g->lane_apart(mix) == 3 && wrong(100, 24, 16, 8, 16) == 0);
        Groove::Loops before = kept;
        before.mark = 'Q';
        g->adopt_loops(&before);
        t.check("a file from before: every curve its track's", g->lane_apart(mix) == 0 && !g->loops_heard(1u << kBass));
        // GLOBAL's.
        g->set_auto_halves(4);
        for (int st = 0; st < 32; st++) g->record_master_movement(kMasterFilter, st, st), g->record_master_movement(kMasterCrush, st, st + 10);
        g->set_auto_apart(kMasterFilter, 3);
        const Groove::Autos autos = g->autos();
        for (int k = 0; k < 2; k++) {
            bad = 0;
            play(*g, 100, [&](int n) { bad += g->master_played(kMasterFilter) != n % 24 || g->master_played(kMasterCrush) != n % 32 + 10 || g->master_step(kMasterFilter) != n % 24; });
            t.check("GLOBAL's: one its own, the others the line's", bad == 0 && g->auto_apart(kMasterFilter) == 3 && g->auto_apart(kMasterCrush) == 0);
            g->adopt_autos(nullptr), g->adopt_autos(&autos);
        }
        g->clear_master_movements(kMasterFilter);
        t.check("cleared: the line's", g->auto_apart(kMasterFilter) == 0 && !g->has_master_movements(kMasterFilter));
    }
    {   // How much they move: around their own middle, never past their ends.
        auto g = made();
        g->set_tone(kBass, 0, 5);                      // (set by hand: far from where it moves)
        g->set_mix(kBass, kMixVolume, 70);
        for (int st = 0; st < 16; st++) g->record_tone(kBass, 0, st, st < 14 ? 100 : 30);   // (open, with one dip)
        for (int st = 0; st < 16; st++) g->record_master_movement(kMasterFilter, st, int(std::lround(40.0 * std::sin(st * 6.2831853 / 16))));
        const auto at = [&](int percent, int *low, int *high, int *filter_low, int *filter_high, int *middle) {
            g->set_dose(percent);
            settle(*g);
            *low = 999, *high = -999, *filter_low = 999, *filter_high = -999, *middle = 0;
            play(*g, 48, [&](int n) {
                if (n < 16) return;                    // (it glides)
                const int v = g->tone_now(kBass, 0), f = g->master_played(kMasterFilter);
                *low = v < *low ? v : *low, *high = v > *high ? v : *high;
                *filter_low = f < *filter_low ? f : *filter_low, *filter_high = f > *filter_high ? f : *filter_high;
                *middle += (f > 30) + (f < -30);
            });
        };
        int lo, hi, flo, fhi, ends, ends_full;
        at(100, &lo, &hi, &flo, &fhi, &ends_full);
        t.check("100 %: as recorded", lo == 30 && hi == 100 && flo == -40 && fhi == 40);
        at(0, &lo, &hi, &flo, &fhi, &ends);
        t.check("0 %: still, at its own mean, not at the setting", lo == hi && lo == 91 && flo == 0 && fhi == 0);
        t.check("a setting that doesn't move stays", g->mix_now(kBass, kMixVolume) == 70);
        at(50, &lo, &hi, &flo, &fhi, &ends);
        t.check("50 %: half as far either side", lo >= 60 && lo <= 61 && hi >= 95 && hi <= 96 && flo == -20 && fhi == 20);
        at(150, &lo, &hi, &flo, &fhi, &ends);
        std::printf("150 %%: %d to %d, filter %d to %d, near its ends %d steps of 32 (%d as recorded)\n", lo, hi, flo, fhi, ends, ends_full);
        t.check("150 %: never past its ends, longer near them", lo == 30 && hi == 100 && flo == -40 && fhi == 40 && ends > ends_full);
        // Every value, every dose: within its ends, and in the same order.
        g->set_dose(100);
        for (int d = 0; d <= Groove::kDoseMax; d += 10) {
            g->set_dose(d);
            settle(*g);
            int last = -999;
            bool ok = true;
            play(*g, 16, [&](int) {});
            play(*g, 16, [&](int n) { if (n < 1 || n > 4) return; const int f = g->master_played(kMasterFilter); ok = ok && f >= last && f <= 40; last = f; });
            if (!ok) t.check("in order at each dose", false);
        }
        // It glides: from 100 to 0, no jump.
        g->clear_master_movements(kMasterFilter);
        for (int st = 0; st < 16; st++) g->record_tone(kBass, 0, st, st < 8 ? 120 : 0);
        g->set_dose(100);
        settle(*g);
        let_go(*g);
        enaga::clock::set_tempo(60.0f);
        enaga::clock::start();
        for (int i = 0; i < 20; i++) job(*g);
        g->set_dose(0);
        settle(*g);
        int was = g->tone_now(kBass, 0), most = 0;
        for (int i = 0; i < 60; i++) { job(*g); const int v = g->tone_now(kBass, 0); most = std::abs(v - was) > most ? std::abs(v - was) : most; was = v; }
        t.check("it glides, no jump", was == 60 && most <= 6);
        enaga::clock::stop();
        // A track on its own loop, a step recorded while it is held back: its middle follows.
        g->set_track_halves(kBass, 4);
        for (int st = 0; st < 32; st++) g->record_tone(kBass, 0, Groove::kExact + st, 20 + st % 2 * 20), g->settle_some(), g->settle_some();
        settle(*g);
        t.check("the hand first: what was just written, as it is", [&] { bool as_is = false; play(*g, 3, [&](int n) { as_is = as_is || g->tone_now(kBass, 0) == 20 + n % 2 * 20; }); return as_is; }());
        let_go(*g);
        int off = 0;
        play(*g, 40, [&](int) { off += g->tone_now(kBass, 0) != 30; });
        t.check("on its own loop too, and what is recorded meanwhile", off == 0);
        g->full_dose();
        t.check("a song opened: 100 at once", g->dose() == Groove::kDoseAll);
    }
    return t.finish();
}
