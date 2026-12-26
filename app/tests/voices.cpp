// The voices' VIBRATO, RETARD VIB, GLISSE, CHUTE HAUTEUR and VARIATION: python3 -B <sdk>/tools/host_test.py app voices
#include <enaga/testing.hpp>

#include <cmath>
#include <cstdio>
#include <memory>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {

constexpr int kSplit = kVoice, kKey = kVoice2, kLooper = kVoice3;

// A groove whose three voices hold the same sound: a tone, or a tick every 12000 frames (a quarter of a second).
struct Rig {
    const std::unique_ptr<Groove> made{new Groove};    // (off the stack: a dozen of them in main() were over its 8 MB)
    Groove &g = *made;
    Rig(float hz, bool ticks = false) {
        enaga::clock::stop();
        g.init();
        for (int t = 0; t < kTrackCount; t++) g.clear_track(t);
        const uint32_t n = 96000;
        for (int which = 0; which < 3; which++) {
            float *to = which == 2 ? g.loop_frames(0) : g.voice_frames(which);
            for (uint32_t i = 0; i < n; i++) {
                const uint32_t in = i % 12000;
                to[i] = ticks ? (in >= 4000 && in < 4096 ? 0.8f * std::sin(6.2831853f * float(in - 4000) / 24.0f) : 0.0f)
                              : 0.4f * std::sin(6.2831853f * hz * float(i) / 48000.0f);
            }
        }
        uint32_t starts[kRows];
        for (int r = 0; r < kRows; r++) starts[r] = r ? 95000u + uint32_t(r) : 0u;   // SPLIT: the first piece is the sound
        for (int s = 0; s < 2; s++) g.set_voice_length(n, s), g.set_slices(starts, s);
        g.set_loop_length(0, n);
    }
};

Buffer run(Groove &g, double seconds) {
    return render(frames(seconds), [&](float *left, float *right, int n) {
        enaga::clock::Tick ticks[32];
        const uint32_t count = enaga::clock::ticks(ticks, 32);
        g.render(ticks, count, left, right, uint32_t(n));
    });
}
// The biggest jump of the wave's third difference: a click stands far above the tone's own.
double jump(const Buffer &x, size_t from, size_t to) {
    double most = 0;
    for (size_t i = from + 3; i < to && i < x.size(); i++) most = std::fmax(most, std::fabs(double(x[i]) - 3.0 * x[i - 1] + 3.0 * x[i - 2] - x[i - 3]));
    return most;
}
Buffer played(Rig &r, int track, double seconds, int row = 0) {
    r.g.hit(track, row, 110);
    return channel(run(r.g, seconds), 0);
}

}  // namespace

int main() {
    Checks t;
    char what[120];
    const int kTracks[3] = {kSplit, kKey, kLooper};
    const char *const kNames[3] = {"SPLIT", "KEY", "LOOPER"};

    // Each one on: no click, whatever its amount (against the same note without it).
    for (int v = 0; v < 3; v++) {
        const int track = kTracks[v];
        Rig dry(220.0f);
        const double own = jump(played(dry, track, 1.2), 2400, 48000);
        const int kLanes[3] = {Groove::kBassVibrato, Groove::kVoiceFrom, Groove::kVoiceVary};
        for (int k = 0; k < 3; k++)
            for (int amount : {-64, 1, 20, 64, 127}) {
                if (amount < 0 && !(track == kSplit && k == 1)) continue;
                Rig r(220.0f);
                r.g.set_strip(track, kLanes[k], amount);
                if (track == kKey) played(r, track, 0.3, 5), r.g.release(track, 5);
                const double j = jump(played(r, track, 1.2), 2400, 48000);
                std::snprintf(what, sizeof what, "%s, setting %d at %d: no click (%.4f, %.4f without it)", kNames[v], k, amount, j, own);
                t.check(what, j < own * 8.0 + 0.0004);   // (two octaves up, a tone's own is 8 times bigger a frame... at most)
            }
    }
    // Turned while the note sounds.
    {
        const int lane = Groove::kBassVibrato;
        Rig r(220.0f);
        Buffer x = played(r, kLooper, 0.5);
        const double own = jump(x, 2400, 24000);
        double most = 0;
        for (int amount : {127, 1, 127, 60, 0, 127}) {
            r.g.set_strip(kLooper, lane, amount);
            const Buffer y = channel(run(r.g, 0.15), 0);
            most = std::fmax(most, jump(y, 0, y.size()));
        }
        std::snprintf(what, sizeof what, "LOOPER, setting %d turned as it plays: no click (%.4f, %.4f before)", lane, most, own);
        t.check(what, most < own * 2.0 + 0.0004);
    }
    // VIBRATO: a loop's ticks stay where they were, turn after turn.
    {
        Rig a(0, true), b(0, true);
        b.g.set_strip(kLooper, Groove::kBassVibrato, 127);
        const Buffer x = played(a, kLooper, 12.0), y = played(b, kLooper, 12.0);
        const auto place = [](const Buffer &s, int k) {      // the middle of tick k's sound
            double sum = 0, at = 0;
            for (int i = 0; i < 6000; i++) { const double e = double(s[size_t(k * 12000 + 1000 + i)]) * s[size_t(k * 12000 + 1000 + i)]; sum += e, at += e * i; }
            return sum > 0 ? at / sum / 48.0 : -1000.0;
        };
        double most = 0;
        for (int k = 0; k < 47; k++) most = std::fmax(most, std::fabs(place(x, k) - place(y, k)));
        std::snprintf(what, sizeof what, "LOOPER, VIBRATO full, 12 s: every tick within 3 ms (%.2f ms)", most);
        t.check(what, most < 3.0);
    }
    // RETARD VIB: straight at first.
    {
        Rig r(220.0f), dry(220.0f);
        r.g.set_strip(kLooper, Groove::kBassVibrato, 127);
        r.g.set_strip(kLooper, Groove::kVibDelay, 127);
        const Buffer x = played(r, kLooper, 1.3), y = played(dry, kLooper, 1.3);
        double off = 0;
        for (size_t i = 0; i < 48000; i++) off = std::fmax(off, std::fabs(double(x[i]) - y[i]));
        t.below("RETARD VIB full: the first second as without VIBRATO", off, 1e-4);
    }
    // SCRATCH: the hand back and on, laid still, thrown end to end: no click (4 times faster, a tone's own is 64 times
    // bigger), silent where it stands still; let go, the LOOPER is exactly where it would have been.
    for (int v = 0; v < 3; v++) {
        const int track = kTracks[v];
        Buffer out[4];
        for (int how = 0; how < 4; how++) {
            Rig r(220.0f);
            r.g.hit(track, 0, 110);
            double now = 0;
            out[how] = channel(render(frames(2.6), [&](float *left, float *right, int n) {
                const double in = now - 0.4;
                const int place = how == 1 && in > 0 && in < 1.0 ? int(-30 * std::sin(in * 6.2831853 * 3)) : how == 2 && in > 0 && in < 0.7 ? -3
                                : how == 3 && in > 0 && in < 0.6 ? (int(in * 20) % 2 ? 64 : -64) : 0;
                r.g.set_strip(track, Groove::kScratch, place);
                enaga::clock::Tick ticks[32];
                const uint32_t count = enaga::clock::ticks(ticks, 32);
                r.g.render(ticks, count, left, right, uint32_t(n));
                now += n / 48000.0;
            }), 0);
            if (how == 0) continue;
            const double j = jump(out[how], 2400, 110000), own = jump(out[0], 2400, 48000);
            std::snprintf(what, sizeof what, "%s, SCRATCH %d: no click (%.4f, %.4f without it)", kNames[v], how, j, own);
            t.check(what, j < 0.0112);                    // (0.0085 before airy: its highs 2.5 dB louder at 8 kHz)
        }
        t.check("SCRATCH, the hand still: silent", rms(slice(out[2], 36000, 48000)) < 0.002);
        if (track != kLooper) continue;
        double off = 0;
        for (int how = 1; how < 4; how++) for (size_t i = 80000; i < 120000; i++) off = std::fmax(off, std::fabs(double(out[how][i]) - out[0][i]));
        t.below("SCRATCH let go: the LOOPER as if nobody had touched it", off, 0.002);
    }
    // SCRATCH: the hand gliding from place to place (as a knob turned slowly, then quickly), and laid on 0 just long enough for the
    // sound to come back when it moves again: no click (it clicked: a loop halfway back in was cut).
    for (int v = 0; v < 3; v++) {
        double worst = 0, own = 0;
        for (int late = 0; late < 9; late++) {         // (0: no hand)
            Rig r(220.0f);
            r.g.hit(kTracks[v], 0, 110);
            double now = 0;
            int was = 0;
            const Buffer x = channel(render(frames(1.4), [&](float *left, float *right, int n) {
                const double in = now - 0.3, round = 0.16 + 0.058 + 0.0014 * late;   // (moving, then still on 0 for 58 to 70 ms)
                const double at = in - round * int(in / round);
                const int place = late == 0 || in < 0 || in > 1.0 || at > 0.16 ? 0 : int(-20 * std::sin(at * 19.635));
                if (late && in >= 0 && in < 1.0 && place != was) r.g.set_hand(kTracks[v], float(place), late % 2 ? 12.0f : 45.0f), was = place;
                if (in >= 1.0) r.g.set_hand(-1), r.g.set_strip(kTracks[v], Groove::kScratch, 0);
                enaga::clock::Tick ticks[32];
                const uint32_t count = enaga::clock::ticks(ticks, 32);
                r.g.render(ticks, count, left, right, uint32_t(n));
                now += n / 48000.0;
            }), 0);
            (late ? worst : own) = std::fmax(late ? worst : own, jump(x, 2400, 65000));
        }
        std::snprintf(what, sizeof what, "%s, the hand gliding, back while the sound comes in: no click (%.4f, %.4f without it)", kNames[v], worst, own);
        t.check(what, worst < 0.0112);
    }
    // SCRATCH over GRAIN (KEY): the whole cloud turned by the hand, no click; and none from the grains near an end
    // of the sound, NUAGE scattering them past it.
    for (int cloud : {0, 60}) {
        for (int how = 0; how < 3; how++) {
            Rig r(220.0f);
            r.g.set_param(kKey, 0, kFx1, 90), r.g.set_param(kKey, 0, kFx2, cloud);
            r.g.hit(kKey, 0, 110);
            double now = 0;
            const Buffer x = channel(render(frames(3.0), [&](float *left, float *right, int n) {
                const double in = now - 0.6;
                r.g.set_strip(kKey, Groove::kScratch, in < 0 || in > 1.2 || how == 0 ? 0 : how == 1 ? int(30 * std::sin(in * 18.85)) : (int(in * 8) % 2 ? 64 : -64));
                enaga::clock::Tick ticks[32];
                const uint32_t count = enaga::clock::ticks(ticks, 32);
                r.g.render(ticks, count, left, right, uint32_t(n));
                now += n / 48000.0;
            }), 0);
            std::snprintf(what, sizeof what, "KEY, GRAIN and NUAGE %d, SCRATCH %d: no click (%.4f)", cloud, how, jump(x, 2400, 140000));
            t.check(what, jump(x, 2400, 140000) < 0.0085);
            t.above("KEY, GRAIN: still heard after the hand", rms(slice(x, 120000, 140000)), 0.02);
        }
    }
    // SCRATCH and PITCH recorded on the steps: under the hand, the hand is heard, exactly as with nothing recorded (simon).
    {
        Buffer out[3];
        for (int how = 0; how < 3; how++) {            // 0: nothing recorded; 1: recorded, the hand over it; 2: recorded, no hand
            Rig r(220.0f);
            if (how) for (int st = 0; st < kMaxSteps; st++) r.g.record_strip(kLooper, Groove::kScratch, st, 0), r.g.record_strip(kLooper, Groove::kBend, st, 0);
            r.g.hit(kLooper, 0, 110);
            double now = 0;
            enaga::clock::start();
            out[how] = channel(render(frames(1.0), [&](float *left, float *right, int n) {
                const int place = int(-30 * std::sin(now * 6.2831853 * 3));
                if (how < 2) r.g.set_hand(kLooper, place), r.g.set_strip(kLooper, Groove::kBend, 40), r.g.hold_bend(kLooper);
                enaga::clock::Tick ticks[32];
                const uint32_t count = enaga::clock::ticks(ticks, 32);
                r.g.render(ticks, count, left, right, uint32_t(n));
                now += n / 48000.0;
            }), 0);
            enaga::clock::stop();
        }
        double same = 0, other = 0;
        for (size_t i = 0; i < 48000; i++) same = std::fmax(same, std::fabs(double(out[1][i]) - out[0][i])), other = std::fmax(other, std::fabs(double(out[2][i]) - out[0][i]));
        t.below("SCRATCH and PITCH over what was recorded: the hand's", same, 1e-4);
        t.above("(without the hand: the steps')", other, 0.01);
    }
    // The hand first (simon): KEY full of notes held by pads and by steps, whatever their age.
    {
        Rig r(220.0f);
        r.g.set_param(kKey, 0, kFx1, 90);              // (GRAIN: held as long as the note)
        for (int row = 0; row < 3; row++) r.g.hit(kKey, row, 110);
        run(r.g, 0.05);
        for (int row = 3; row < kRows; row++) r.g.set_step(kKey, row, 0, true), r.g.set_param(kKey, row, kLength, 40);
        enaga::clock::set_tempo(120.0f), enaga::clock::start();
        run(r.g, 0.08);
        int held = 0;
        for (int row = 0; row < 3; row++) held += r.g.held_by_hand(kKey, row);
        t.check("KEY full: the three pads held, older than the steps' notes, all go on", held == 3 && r.g.voices_sounding(1) == 6);
        for (int row = 3; row < 6; row++) r.g.hit(kKey, row, 110);
        run(r.g, 0.05);
        held = 0;
        for (int row = 0; row < 6; row++) held += r.g.held_by_hand(kKey, row);
        t.check("three more pads: the steps' notes make room, not the pads'", held == 6);
        r.g.reset_playhead(), run(r.g, 2.1);           // (the steps' notes come round again)
        held = 0;
        for (int row = 0; row < 6; row++) held += r.g.held_by_hand(kKey, row);
        t.check("full of pads: the steps' notes left out", held == 6);
        enaga::clock::stop();
    }
    // GLISSE: from the note before to its own.
    {
        Rig r(220.0f);
        r.g.set_strip(kKey, Groove::kVoiceFrom, 127);
        played(r, kKey, 0.4, 0);
        r.g.release(kKey, 0);
        run(r.g, 0.6);
        const Buffer x = played(r, kKey, 2.0, 7);
        const double low = 220.0 * std::pow(2.0, (kVoiceNotes[0]) / 12.0), high = 220.0 * std::pow(2.0, kVoiceNotes[7] / 12.0);
        const double at = frequency(slice(x, 1200, 4800)), end = frequency(slice(x, 80000, 89600));
        std::snprintf(what, sizeof what, "GLISSE: starts near %.0f Hz (%.0f), ends at %.0f (%.0f)", low, at, high, end);
        t.check(what, std::fabs(at - low) < 0.35 * std::fabs(high - low) && std::fabs(end - high) < 6.0);
    }
    // CHUTE HAUTEUR: starts higher, then its own pitch. VARIATION: two hits differ.
    {
        Rig r(220.0f);
        r.g.set_strip(kSplit, Groove::kVoiceFrom, 64);
        const Buffer x = played(r, kSplit, 0.6);
        t.check("CHUTE HAUTEUR: higher at the start", frequency(slice(x, 200, 1200)) > 400.0);
        t.near("then its own pitch", frequency(slice(x, 14000, 23600)), 220.0, 4);
        Rig q(220.0f);
        q.g.set_strip(kSplit, Groove::kVoiceVary, 127);
        const Buffer one = played(q, kSplit, 2.5), two = played(q, kSplit, 0.5);
        double off = 0;
        for (size_t i = 0; i < 20000; i++) off = std::fmax(off, std::fabs(double(one[i]) - two[i]));
        t.check("VARIATION: no two hits the same", off > 0.01);
    }
    // SPLIT: ACCELERE left, a stutter wide apart at the end; no click; nothing at 0.
    {
        Rig a(220.0f), b(220.0f), c(0, true), d(0, true);
        b.g.set_strip(kSplit, Groove::kSplitSlow, 127), c.g.set_param(kSplit, 0, kFx1, 60), d.g.set_param(kSplit, 0, kFx1, 60), d.g.set_strip(kSplit, Groove::kSplitSlow, 127);
        const Buffer x = played(a, kSplit, 1.8), y = played(b, kSplit, 1.8), p = played(c, kSplit, 1.8), q = played(d, kSplit, 1.8);
        const double own = jump(x, 2400, 80000), slow = jump(y, 2400, 80000);
        std::snprintf(what, sizeof what, "ACCELERE left: no click (%.4f, %.4f without it)", slow, own);
        t.check(what, slow < own * 8.0 + 0.0004);
        double off = 0, with = 0;
        for (size_t i = 0; i < y.size(); i++) off = std::fmax(off, std::fabs(double(x[i]) - y[i])), with = std::fmax(with, std::fabs(double(p[i]) - q[i]));
        t.check("ACCELERE left: heard, alone and with BEGAIE", off > 0.05 && with > 0.05);
    }
    // and it slows down: a short burst at the sound's start, the time between two of them longer and longer.
    {
        Rig r(0.0f);
        float *to = r.g.voice_frames(0);
        for (uint32_t i = 0; i < 400; i++) to[i] = 0.8f * std::sin(6.2831853f * float(i) / 40.0f);
        r.g.set_strip(kSplit, Groove::kSplitSlow, 127);
        const Buffer x = played(r, kSplit, 1.9);
        double first = 0, last = 0;
        size_t at = 0;
        int count = 0;
        for (size_t i = 0; i < x.size(); i++)
            if (std::fabs(x[i]) > 0.05 && (count == 0 || i > at + 700)) {
                if (count == 1) first = double(i - at);
                if (count > 0) last = double(i - at);
                at = i, count++;
            } else if (std::fabs(x[i]) > 0.05 && i < at + 700 && i > at + 650) at = i - 650;
        std::snprintf(what, sizeof what, "ACCELERE left: slows down (%d bursts, %.0f frames between the first two, %.0f the last)", count, first, last);
        t.check(what, count >= 4 && last > 2.0 * first);
    }
    // ACCELERE to the right (kept under 0): the same burst closer and closer, on SPLIT and on the LOOPER, the track's or the pad's
    // own; and no click on a held tone.
    for (int which = 0; which < 4; which++) {
        const int track = which & 1 ? kLooper : kSplit;
        const auto set = [&](Groove &g) {
            if (which > 1) g.set_strip(track, Groove::kPadOwn + Groove::kPadSlow, -127);
            else if (track == kSplit) g.set_strip(track, Groove::kSplitSlow, -127);
            else g.set_sound(track, 3, -127);
        };
        Rig r(0.0f), a(220.0f), b(220.0f);
        float *to = track == kSplit ? r.g.voice_frames(0) : r.g.loop_frames(0);
        for (uint32_t i = 0; i < 400; i++) to[i] = 0.8f * std::sin(6.2831853f * float(i) / 40.0f);
        set(r.g), set(b.g);
        const Buffer x = played(r, track, 1.9), own = played(a, track, 1.8), fast = played(b, track, 1.8);
        std::vector<size_t> at;                        // (each burst: heard after a silence of 6 ms)
        size_t heard = 0;
        for (size_t i = 0; i < x.size(); i++)
            if (std::fabs(x[i]) > 0.05) {
                if (at.empty() || i > heard + 300) at.push_back(i);
                heard = i;
            }
        const double first = at.size() > 2 ? double(at[1] - at[0]) : 0, last = at.size() > 2 ? double(at.back() - at[at.size() - 2]) : 1e9;
        std::snprintf(what, sizeof what, "ACCELERE %d: speeds up (%d bursts, %.0f frames between the first two, %.0f the last)", which, int(at.size()), first, last);
        std::printf("  %s\n", what);
        t.check(what, at.size() >= 6 && last < 0.35 * first);
        const double j = jump(fast, 2400, 80000), dry = jump(own, 2400, 80000);
        std::snprintf(what, sizeof what, "ACCELERE %d: no click (%.4f, %.4f without it)", which, j, dry);
        std::printf("  %s\n", what);
        t.check(what, j < dry * 8.0 + 0.0004);
    }
    // A pad's own over the track's (simon: a pad held, that sound only): each is heard on its pad, the other pad bit for bit as it was.
    {
        const char *const names[3] = {"SPLIT", "KEY", "LOOPER"};
        for (int track : {kSplit, kKey, kLooper})
            for (int k = 0; k < 8; k++) {
                Buffer out[2][2];
                for (int with = 0; with < 2; with++)
                    for (int row = 0; row < 2; row++) {
                        Rig r(220.0f);
                        Groove &g = r.g;
                        uint32_t starts[kRows];
                        for (int i = 0; i < kRows; i++) starts[i] = uint32_t(i) * 12000u;
                        for (int s = 0; s < 2; s++) g.set_slices(starts, s);
                        for (int i = 0; i < 96000; i++) g.loop_frames(1)[i] = g.loop_frames(0)[i];
                        g.set_loop_length(1, 96000);
                        for (int i = 0; i < kRows; i++) {   // what the others need to be heard
                            if (track == kKey && k >= 4) g.set_param(track, i, kFx1, 60);
                            if (track == kKey && k == Groove::kPadTune) g.set_param(track, i, kFx2, 60);
                            if (track == kSplit && k == Groove::kPadVoice) g.set_param(track, i, kFx2, 80);
                            if (track == kLooper && k == Groove::kPadVoice) g.set_param(track, i, kFx1, 80);
                            if (track == kLooper && k == Groove::kPadVary) g.set_param(track, i, kFx2, 60);
                        }
                        if (with) g.set_strip(track, Groove::kPadOwn + k, k == Groove::kPadSlow ? 110 : 60);
                        if (track == kKey && k == Groove::kPadFrom) g.hit(track, 7, 100), run(g, 0.1), g.release(track, 7);
                        g.hit(track, row, 100);
                        Buffer x = channel(run(g, 0.4), 0);
                        g.release(track, row);
                        const Buffer end = channel(run(g, 0.6), 0);
                        x.insert(x.end(), end.begin(), end.end());
                        out[with][row] = x;
                    }
                double own = 0, other = 0;
                for (size_t i = 0; i < out[0][0].size(); i++) own = std::fmax(own, std::fabs(double(out[0][0][i]) - out[1][0][i])), other = std::fmax(other, std::fabs(double(out[0][1][i]) - out[1][1][i]));
                std::snprintf(what, sizeof what, "%s, a pad's own %d: heard on it (%.3f), not on the others (%.6f)", names[track == kSplit ? 0 : track == kKey ? 1 : 2], k, own, other);
                t.check(what, own > 0.01 && other == 0.0);
            }
        Rig r(220.0f);
        r.g.set_strip(kKey, Groove::kPadOwn + 8 + Groove::kPadGrain, 40), r.g.set_strip(kKey, Groove::kPadOwn + Groove::kPadGrain, 30);
        r.g.pad_back(kKey, 1);
        t.check("a pad back as made: its own gone, the others' kept", r.g.pad_over(kKey, 1, Groove::kPadGrain, -1) == 0 && r.g.pad_over(kKey, 0, Groove::kPadGrain, -1) == 30);
        r.g.record_strip(kKey, Groove::kPadOwn + Groove::kPadGrain, 5, -70);
        t.check("a pad's own recorded on a step", r.g.pad_over(kKey, 0, Groove::kPadGrain, 5) == -70 && r.g.pad_over(kKey, 0, Groove::kPadGrain, 4) == 30);
        t.check("held in the range", r.g.pad_with(kKey, 0, Groove::kPadGrain, 5, 20) == 0 && r.g.pad_with(kKey, 0, Groove::kPadGrain, 4, 120) == 127);
    }
    // LOOPER: ARRET BANDE, let go: lower and lower, then nothing, without a click; at 0 RELACHE as before.
    {
        Rig r(440.0f), z(440.0f);
        r.g.set_strip(kLooper, Groove::kVoiceFrom, 100);
        const Buffer on = played(r, kLooper, 0.5);
        played(z, kLooper, 0.5);
        r.g.release(kLooper, 0), z.g.release(kLooper, 0);
        const Buffer x = channel(run(r.g, 5.0), 0), y = channel(run(z.g, 1.0), 0);
        const double first = frequency(slice(x, 0, 4800)), later = frequency(slice(x, 40000, 52000)), own = jump(on, 2400, 24000), j = jump(x, 0, x.size());
        std::snprintf(what, sizeof what, "ARRET BANDE: %.0f Hz, then %.0f", first, later);
        t.check(what, first > 380.0 && later < 0.8 * first && later > 60.0);
        std::snprintf(what, sizeof what, "ARRET BANDE: no click (%.5f, %.5f before)", j, own);
        t.check(what, j < own * 2.0 + 0.0004);
        t.check("ARRET BANDE: over at the end; at 0, let go as before", rms(slice(x, 200000, 240000)) < 1e-5 && rms(slice(y, 30000, 48000)) < 1e-3);
    }
    // The LOOPER's LECTURE and KEY's MATIERE, a note's own: heard on its step only.
    for (int track : {kKey, kLooper}) {
        for (int p : {int(kOwnA), int(kOwnB)}) {
            const auto beat = [&](bool own, int moved) {
                Rig r(220.0f);
                r.g.set_step(track, 0, 0, true);
                if (track == kKey && p == kOwnB) r.g.set_param(kKey, 0, kFx1, 60);   // (NUAGE: of the grains)
                if (own) r.g.record_movement(track, 0, p, moved, track == kLooper && p == kOwnA ? 3 : 100);
                enaga::clock::set_tempo(120.0f);
                enaga::clock::start();
                const Buffer x = channel(run(r.g, 1.0), 0);
                enaga::clock::stop();
                return x;
            };
            const Buffer x = beat(false, 0), y = beat(true, 0), z = beat(true, 9);
            double off = 0, none = 0;
            for (size_t i = 0; i < x.size(); i++) off = std::fmax(off, std::fabs(double(x[i]) - y[i])), none = std::fmax(none, std::fabs(double(x[i]) - z[i]));
            std::snprintf(what, sizeof what, "%s, a note's own %d: heard (%.3f), another step's is not (%.3f)", track == kKey ? "KEY" : "LOOPER", p, off, none);
            t.check(what, off > 0.02 && none < 1e-6);
        }
    }
    // SPLIT's REPETE: 4 hits from one step.
    {
        Rig one(0, true), four(0, true);
        for (Rig *r : {&one, &four}) r->g.set_step(kSplit, 0, 0, true);
        four.g.record_movement(kSplit, 0, kOwnA, 0, roll_value(4, 0)), four.g.record_movement(kSplit, 0, kOwnB, 0, own_roll(4, 0));
        t.check("SPLIT, REPETE: 4 hits as set", four.g.step_hits(kSplit, 0, 0) == 4 && four.g.step_roll_steps(kSplit, 0, 0) == 4.0f && one.g.step_hits(kSplit, 0, 0) == 1);
        const auto hits = [](Groove &g) {
            const uint32_t from = g.fired(kSplit, 0);
            enaga::clock::set_tempo(120.0f);
            enaga::clock::start();
            run(g, 1.0);
            enaga::clock::stop();
            return int(g.fired(kSplit, 0) - from);
        };
        const int a = hits(one.g), b = hits(four.g);
        std::snprintf(what, sizeof what, "SPLIT, REPETE: played %d times (%d without it)", b, a);
        t.check(what, a == 1 && b == 4);
    }
    // ROBOT (SPLIT), GRAIN (KEY) turned while a note is held: heard before the next note, nothing on the way is a click, and at the end
    // it is the sound of a note played with them there. Not touched: to the bit the note as it was.
    for (int track : {kSplit, kKey}) {
        const int p = track == kSplit ? int(kFx2) : int(kFx1);
        const char *const name = track == kSplit ? "SPLIT, ROBOT" : "KEY, GRAIN";
        const auto held = [&](int from, int turns, int by) {   // 0.2 s as it is, then a turn every 10 ms, 1.6 s in all
            Rig r(220.0f);
            r.g.set_param(track, 0, p, from);
            Buffer x = played(r, track, 0.2);
            for (int i = 0; i < 140; i++) {
                if (i < turns) r.g.set_param(track, 0, p, std::fmin(127, std::fmax(0, from + by * (i + 1))));
                const Buffer y = channel(run(r.g, 0.01), 0);
                x.insert(x.end(), y.begin(), y.end());
            }
            return x;
        };
        for (int way = 0; way < 4; way++) {
            const int from = way == 1 ? 127 : way == 3 ? 30 : 0, turns = way == 2 ? 1 : 43, by = way == 1 ? -3 : way == 2 ? 127 : 3;
            const Buffer still = held(from, 0, 0), x = held(from, turns, by);
            double before = 0, after = 0;
            for (size_t i = 0; i < x.size() && i < still.size(); i++) {
                const double d = std::fabs(double(x[i]) - still[i]);
                if (i < 9600) before = std::fmax(before, d);
                else if (i < 24000) after = std::fmax(after, d);
            }
            const double j = jump(x, 2400, 72000), own = std::fmax(jump(still, 2400, 72000), jump(held(127, 0, 0), 2400, 72000));
            std::snprintf(what, sizeof what, "%s turned while held (%d): heard (%.3f), no click (%.4f, %.4f untouched)", name, way, after, j, own);
            t.check(what, before == 0.0 && after > 0.02 && j < own * 3.0 + 0.004);
        }
    }
    // One breath, or one stroke of the cello's bow, from note to note: a melody stays in one voice, a chord keeps all its notes.
    for (int wind : {int(kPadSax), int(kPadClarinet), int(kPadOboe), int(kPadFlute), int(kPadShaku), int(kPadCello)}) {
        static Groove g;
        static bool ready = g.init();
        run(g, 0.3);
        g.pick_instrument(kPad, wind);
        g.hit(kPad, 0, 100);
        run(g, 0.4);
        g.release(kPad, 0);
        run(g, 0.005);
        g.hit(kPad, 2, 100);
        run(g, 0.03);
        const int slurred = g.winds_singing(kPad);
        run(g, 0.2);
        g.hit(kPad, 4, 100);                           // (row 2 still held: a chord)
        run(g, 0.2);
        const int chord = g.winds_singing(kPad);
        g.release(kPad, 2), g.release(kPad, 4);
        run(g, 0.5);
        g.hit(kPad, 0, 100);
        run(g, 0.3);
        g.release(kPad, 0);
        run(g, 0.005);
        for (int r : {1, 3, 5}) g.hit(kPad, r, 100);
        run(g, 0.2);
        const int three = g.winds_singing(kPad);
        for (int r : {1, 3, 5}) g.release(kPad, r);
        run(g, 0.5);
        std::snprintf(what, sizeof what, "wind %d: a melody in one voice (%d), a chord whole (%d of 2, %d of 3 after a note)", wind, slurred, chord, three);
        t.check(what, ready && slurred <= 1 && chord == 2 && three == 3);
    }
    // ARCHET, from a slow bow to the finger (CONTREBAS: plucked at the end): another note linked, the same one again, clean and as loud.
    for (int track : {int(kPad), int(kBass)})
        for (int archet : {0, 48, 96, 127}) {
            static Groove g;
            static bool ready = g.init();
            run(g, 0.5);
            g.pick_instrument(track, track == kPad ? int(kPadCello) : int(kBassUpright));
            t.check("ARCHET: where it starts", ready && g.synth_get(track, 0, g.bow_slot(track)) == (track == kPad ? 64 : kSoundMax));
            g.set_synth(track, 0, g.bow_slot(track), archet);
            for (int r = 0; r < kRows; r++) g.set_param(track, r, kEcho, 0), g.set_param(track, r, kReverb, 0);
            Buffer x;
            for (int r : {0, 4, 4, 1, 7}) {
                g.hit(track, r, 100);
                const Buffer y = channel(run(g, 0.35), 0);
                x.insert(x.end(), y.begin(), y.end());
                g.release(track, r);
            }
            const double alone = jump(x, track == kBass && archet == 127 ? 0 : 4800, 16800), over = jump(x, 16800, x.size()), first = rms(slice(x, 4800, 16800)), all = rms(slice(x, 16800, x.size()));
            std::snprintf(what, sizeof what, "ARCHET %d on %s: no click from note to note (%.4f, one note %.4f), as loud (%.3f, %.3f)", archet, track == kPad ? "VIOLONCEL" : "CONTREBAS", over, alone, all, first);
            t.check(what, over < 2.5 * alone + 0.01 && all > 0.5 * first && all < 2.0 * first);
        }
    // FLUTE and NAPPE: VAGUE swings the level, never the pitch; PARTIELS brings the octave up, as loud; both turned while a note is held: no click.
    for (int model : {int(kPadFlute), int(kPadPad)}) {
        const auto note = [&](int vague, int partials, bool turned) {
            static Groove g;
            enaga::clock::stop();
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(kPad, model);
            for (int r = 0; r < kRows; r++) g.set_param(kPad, r, kEcho, 0), g.set_param(kPad, r, kReverb, 0), g.set_param(kPad, r, kFx1, vague);
            g.set_synth(kPad, 0, kSoundSettings + 6, turned ? 0 : partials);
            g.hit(kPad, 2, 95);
            Buffer x = channel(run(g, 1.0), 0);
            for (int i = 0; i < 3; i++) {
                if (turned) g.set_synth(kPad, 0, kSoundSettings + 6, i % 2 ? 0 : partials);
                const Buffer y = channel(run(g, 0.5), 0);
                x.insert(x.end(), y.begin(), y.end());
            }
            return x;
        };
        // The shares of a note's harmonics, the pitch's swing (cents) and the level's (dB), from its lowest one's phase.
        const float hz = 174.6f;
        const auto part = [&](const Buffer &x, float f, size_t from, size_t n) {
            double c = 0, s = 0;
            for (size_t i = 0; i < n; i++) {
                const double w = 0.5 - 0.5 * std::cos(2 * M_PI * double(i) / double(n)), a = 2 * M_PI * f * double(from + i) / 48000.0;
                c += w * x[from + i] * std::cos(a), s += w * x[from + i] * std::sin(a);
            }
            return std::pair<double, double>(2 * std::hypot(c, s) / (0.5 * double(n)) * 0.5, std::atan2(s, c));
        };
        const auto swing = [&](const Buffer &x, double *cents, double *db) {
            double lo = 1e9, hi = -1e9, flo = 1e9, fhi = -1e9, was = 0;
            for (size_t at = 48000; at + 2400 <= x.size(); at += 480) {
                const auto p = part(x, hz, at, 2400);
                if (at > 48000) {
                    double d = p.second - was;
                    d -= 2 * M_PI * std::round(d / (2 * M_PI));
                    const double c = 1731.2 * -d * 100.0 / (2 * M_PI * hz);
                    flo = std::fmin(flo, c), fhi = std::fmax(fhi, c);
                }
                was = p.second, lo = std::fmin(lo, p.first), hi = std::fmax(hi, p.first);
            }
            *cents = fhi - flo, *db = 20 * std::log10(hi / lo);
        };
        const Buffer still = note(0, 0, false), waved = note(127, 0, false), rich = note(0, 127, false), turned = note(0, 127, true);
        char what[160];
        if (model == kPadFlute) {                      // (the NAPPE's two waves beat)
            double c0, d0, c1, d1;
            swing(still, &c0, &d0), swing(waved, &c1, &d1);
            std::snprintf(what, sizeof what, "VAGUE on FLUTE: the level swings (%.1f dB, %.1f), not the pitch (%.1f cents, its own %.1f)", d1, d0, c1, c0);
            t.check(what, d1 > d0 + 3.0 && c1 < c0 + 6.0);
        }
        const auto octave = [&](const Buffer &x) { double p[2] = {}; for (int h = 0; h < 2; h++) p[h] = part(x, hz * float(h + 1), 48000, 48000).first; return p[1] / p[0]; };
        const char *name = model == kPadFlute ? "FLUTE" : "NAPPE";
        const double r0 = rms(slice(still, 48000, still.size())), r1 = rms(slice(rich, 48000, rich.size()));
        std::snprintf(what, sizeof what, "PARTIELS on %s: the octave comes up (%.2f, was %.2f), as loud (%.3f, %.3f)", name, octave(rich), octave(still), r1, r0);
        t.check(what, octave(rich) > 1.3 * octave(still) && r1 > 0.7 * r0 && r1 < 1.4 * r0);
        const double held = jump(rich, 24000, rich.size()), moved = jump(turned, 24000, turned.size());
        std::snprintf(what, sizeof what, "PARTIELS turned on %s: no click (%.4f, held %.4f)", name, moved, held);
        t.check(what, moved < 2.0 * held + 0.005);
    }
    // BRILLANT all the way left: a RHODES much darker, as loud (its highs only lost half a decibel).
    {
        const auto note = [&](int bright, double *highs) {
            static Groove g;
            enaga::clock::stop();
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(kPiano, 1);
            for (int r = 0; r < kRows; r++) g.set_param(kPiano, r, kEcho, 0), g.set_param(kPiano, r, kReverb, 0);
            g.set_sound(kPiano, 0, bright);
            g.hit(kPiano, 0, 95);
            Buffer x = channel(run(g, 0.8), 0);
            const double all = rms(x);
            for (int pass = 0; pass < 3; pass++) {     // (over 700 Hz or so)
                float low = 0.0f;
                for (float &v : x) low += 0.088f * (v - low), v -= low;
            }
            *highs = rms(x);
            return all;
        };
        double dark, made;
        const double a = note(0, &dark), b = note(kSoundMax / 2 + 1, &made);
        char what[120];
        std::snprintf(what, sizeof what, "BRILLANT on RHODES, left: darker (%.4f, as made %.4f), as loud (%.3f, %.3f)", dark, made, a, b);
        t.check(what, dark < 0.7 * made && a > 0.8 * b && a < 1.25 * b);
    }
    // The PIANO's board: wide, the same in mono, still ringing once the key is let go, then over;
    // another instrument taken while it rings: no click.
    {
        static Groove g;
        const auto fresh = [&]() {
            enaga::clock::stop();
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(kPiano, kPianoAcoustic);
            for (int r = 0; r < kRows; r++) g.set_param(kPiano, r, kEcho, 0), g.set_param(kPiano, r, kReverb, 0);
        };
        const auto sides = [](const Buffer &x) { Buffer l = channel(x, 0), r = channel(x, 1); for (size_t i = 0; i < l.size(); i++) l[i] = 0.5f * (l[i] - r[i]); return l; };
        const auto middle = [](const Buffer &x) { Buffer l = channel(x, 0), r = channel(x, 1); for (size_t i = 0; i < l.size(); i++) l[i] = 0.5f * (l[i] + r[i]); return l; };
        char what[160];
        fresh();
        for (int r : {0, 2, 4}) g.hit(kPiano, r, 100);
        const Buffer a = run(g, 0.5);
        for (int r : {0, 2, 4}) g.release(kPiano, r);
        const Buffer b = run(g, 4.5), s = sides(a), m = middle(a), tail = channel(b, 0);
        std::snprintf(what, sizeof what, "the PIANO is wide (its sides %.4f, its middle %.4f)", rms(s), rms(m));
        t.check(what, rms(s) > 0.3 * rms(m) && rms(s) < 0.9 * rms(m));
        const double soon = rms(slice(tail, 33600, 38400)), late = rms(slice(tail, 200000, 216000));
        std::snprintf(what, sizeof what, "its board rings after the key (%.5f after 0.7 s), then nothing (%.7f)", soon, late);
        t.check(what, soon > 1e-4 && late < 1e-5);
        fresh();
        for (int r : {0, 2, 4}) g.hit(kPiano, r, 100);
        const Buffer c = run(g, 0.25);
        g.set_instrument(kPiano, kPianoRhodes);
        const Buffer d = run(g, 0.5), dl = channel(d, 0), dr = channel(d, 1);
        const double before = std::fmax(jump(channel(c, 0), 2400, 12000), jump(channel(c, 1), 2400, 12000)), after = std::fmax(jump(dl, 0, 24000), jump(dr, 0, 24000));
        std::snprintf(what, sizeof what, "another instrument while it rings: no click (%.4f, before %.4f)", after, before);
        t.check(what, after < 2.0 * before + 0.002);
    }
    {   // Any instrument taken while another's note still rings (the list turned while playing): nothing louder than the two
        // (simon: from SHAKU to CLARINET or ORGUE, a huge burst).
        constexpr int kModels = 9;
        double most = 0.0;
        int from = 0, to = 0;
        for (int a = 0; a < kModels; a++)
            for (int b = 0; b < kModels; b++) {
                static WindVoice voice[kModels * kModels];
                WindVoice &v = voice[a * kModels + b];
                v.init();
                for (int note = 0; note < 2; note++) {
                    const float hz = note ? 440.0f : 220.0f;
                    v.start(a, hz, 1.0f, -1, 0.7f, 1.0f, 1.0f);
                    for (int i = 0; i < 300; i++) { float x[64] = {}; v.render_add(x, 64); }
                    if (note) v.note_off();
                    v.start(b, 1.5f * hz, 1.0f, -1, 0.7f, 1.0f, 1.0f);
                    for (int i = 0; i < 300; i++) {
                        float x[64] = {};
                        v.render_add(x, 64);
                        for (float y : x) if (!(std::fabs(double(y)) <= most)) most = std::fabs(double(y)), from = a, to = b;
                    }
                }
            }
        std::snprintf(what, sizeof what, "a wind after another still ringing: no burst (%.3g at most, from %d to %d)", most, from, to);
        t.check(what, most < 2.0);
    }
    return t.finish();
}
