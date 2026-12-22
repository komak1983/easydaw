// The voices' VIBRATO, RETARD VIB, GLISSE, CHUTE HAUTEUR and VARIATION: python3 -B <sdk>/tools/host_test.py app voices
#include <enaga/testing.hpp>

#include <cmath>
#include <cstdio>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {

constexpr int kSplit = kVoice, kKey = kVoice2, kLooper = kVoice3;

// A groove whose three voices hold the same sound: a tone, or a tick every 12000 frames (a quarter of a second).
struct Rig {
    Groove g;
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
            t.check(what, j < 0.0085);
        }
        t.check("SCRATCH, the hand still: silent", rms(slice(out[2], 36000, 48000)) < 0.002);
        if (track != kLooper) continue;
        double off = 0;
        for (int how = 1; how < 4; how++) for (size_t i = 80000; i < 120000; i++) off = std::fmax(off, std::fabs(double(out[how][i]) - out[0][i]));
        t.below("SCRATCH let go: the LOOPER as if nobody had touched it", off, 0.002);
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
    return t.finish();
}
