#include <chrono>
#include <pthread.h>
// The groove engine on a PC: python3 -B <sdk>/tools/host_test.py app
// Renders the engine as audio() does, with the clock running, and checks when and how loud the drums play.
// groove.wav (in app/build/host-test/) is there to listen to.
#include <enaga/testing.hpp>

#include <utility>
#include <vector>

#include <cmath>
#include <cstdio>

#include "../bass.hpp"
#include "../drums.hpp"
#include "../keys.hpp"
#include "../groove.hpp"
#include "../voice.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {

// Renders `seconds` of the groove with the test clock, as audio() would: interleaved stereo.
// The pitch of a tone rich in harmonics and breath (where zero crossings lie): its autocorrelation's first peak.
double pitch(const Buffer &b) {
    const size_t n = b.size();
    double m = 0;
    for (float x : b) m += x;
    m /= double(n);
    auto corr = [&](size_t lag) { double s = 0; for (size_t i = 0; i + lag < n; i++) s += (b[i] - m) * (b[i + lag] - m); return s; };
    size_t lag = 20;
    double prev = corr(lag - 1), now = corr(lag);
    while (lag < n / 2 && now <= prev) prev = now, now = corr(++lag);   // down to the first trough
    size_t best = lag;
    double top = now;
    for (size_t l = lag; l < n / 2 && l < size_t(rate / 30); l++) {   // the highest peak after it: the period
        const double c = corr(l);
        if (c > top) top = c, best = l;
    }
    const double a = corr(best - 1), c = corr(best + 1), d = a - 2 * top + c;
    return double(rate) / (double(best) + (d != 0 ? 0.5 * (a - c) / d : 0.0));
}

// The worst click: a jump in the slope far above the slope around it (a step in a setting, not the wave's own corners).
double click_ratio(const Buffer &x) {
    std::vector<float> d(x.size(), 0.0f);
    for (size_t i = 2; i < x.size(); i++) d[i] = std::fabs(x[i] - 2 * x[i - 1] + x[i - 2]);
    double worst = 0;
    for (size_t i = 300; i + 300 < x.size(); i++) {
        if (d[i] < 0.004f) continue;
        double sum = 0;
        for (int k = -256; k <= 256; k++) if (k < -3 || k > 3) sum += d[i + k];
        worst = std::fmax(worst, d[i] / (sum / 506.0 + 1e-4));
    }
    return worst;
}

// Every check runs with one of Enaga's blocks at a time here, with the unit's long ones (two: app/ahead.hpp) in groove_long.cpp.
#ifndef GROOVE_TEST_BLOCK
#define GROOVE_TEST_BLOCK kHalfFrames
#endif
uint32_t block = GROOVE_TEST_BLOCK;
template <class F> Buffer render(size_t frames, F f) { return enaga::testing::render(frames, f, int(block)); }

Buffer run(Groove &groove, double seconds) {
    return render(frames(seconds), [&](float *left, float *right, int n) {
        enaga::clock::Tick ticks[32];
        uint32_t count = enaga::clock::ticks(ticks, 8);
        for (uint32_t at = kHalfFrames; at < block; at += kHalfFrames) {   // (a call is 64 frames of the clock)
            const uint32_t more = enaga::clock::ticks(ticks + count, 8);
            for (uint32_t i = count; i < count + more; i++) ticks[i].frame += at;
            count += more;
        }
        groove.render(ticks, count, left, right, uint32_t(n));
    });
}

// The frames where the signal jumps above `threshold` after at least `gap` frames below it: the hits.
std::vector<long> onsets(const Buffer &mono, float threshold, long gap) {
    std::vector<long> found;
    long quiet = gap;
    for (size_t i = 0; i < mono.size(); i++) {
        if (std::abs(mono[i]) > threshold) {
            if (quiet >= gap) found.push_back(long(i));
            quiet = 0;
        } else {
            quiet++;
        }
    }
    return found;
}

}  // namespace

namespace {
void every_check(Checks &t) {

    // 8B BASSE sounds (its triangle, and FORME to the square in the menus).
    for (int model : {int(kBassChip)}) {
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_instrument(kBass, model);
        g.hit(kBass, 0, 127);
        const Buffer b = channel(run(g, 0.4), 0);
        t.above("an 8 BITS bass sounds", rms(b), 0.01);
    }

    // WAH (bass PISTE C1): heard on every bass, the 8 BITS too (they have no filter of their own); never louder than 2x.
    for (int model = 0; model < kBassModelCount; model++) {
        Buffer out[2];
        for (int on = 0; on < 2; on++) {
            enaga::clock::stop();
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(kBass, model);
            g.set_param(kBass, 0, kFx2, on ? 127 : 0);
            g.hit(kBass, 2, 100);
            out[on] = channel(run(g, 0.5), 0);
        }
        double d = 0.0;
        for (size_t i = 0; i < out[0].size(); i++) d += (out[0][i] - out[1][i]) * (out[0][i] - out[1][i]);
        d = std::sqrt(d / double(out[0].size())) / (rms(out[0]) + rms(out[1]) + 1e-9);
        std::printf("  WAH bass %d: %.3f (level %.3f -> %.3f)\n", model, d, rms(out[0]), rms(out[1]));
        t.above("WAH: heard on every bass", d, 0.15);
        t.below("WAH: not much louder", rms(out[1]), 2.0 * rms(out[0]) + 0.01);
        t.above("WAH: not much quieter", rms(out[1]), 0.4 * rms(out[0]));
    }

    // WAH to the left, BALAYE to the left: each its own sound, as loud as the note without, or about; from a side to the other
    // under a held note, no click. BALAYE goes round its middle notch by notch, and an old song's plays as it did.
    {
        Buffer way[5];
        for (int model = 0; model < kBassModelCount; model++) {
            for (int c = 0; c < 5; c++) {                  // none; both right; WAH left; BALAYE left; both left
                enaga::clock::stop();
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                g.set_instrument(kBass, model);
                g.set_param(kBass, 0, kFx2, c == 0 ? 0 : c == 2 || c == 4 ? -127 : 127);
                g.set_synth(kBass, 0, 3, Groove::unfold(c >= 3 ? -64 : 64));
                g.hit(kBass, 2, 100);
                way[c] = channel(run(g, 0.6), 0);
            }
            std::printf("  WAH both ways, bass %d: %.3f; %.3f, WAH left %.3f, BALAYE left %.3f, both %.3f\n", model, rms(way[0]), rms(way[1]), rms(way[2]), rms(way[3]), rms(way[4]));
            for (int c = 1; c < 5; c++) {
                t.below("WAH both ways: not much louder", rms(way[c]), 2.0 * rms(way[0]) + 0.01);
                t.above("WAH both ways: not much quieter", rms(way[c]), 0.35 * rms(way[0]));
            }
        }
        double sharp[2] = {};
        for (int on = 0; on < 2; on++) {
            enaga::clock::stop();
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(kBass, kBassSoft);
            g.hit(kBass, 0, 100);
            run(g, 0.3);
            for (int i = 0; i < 12; i++) {
                if (on) g.set_param(kBass, 0, kFx2, i % 2 ? 127 : -127), g.set_synth(kBass, 0, 3, Groove::unfold(i % 4 < 2 ? 90 : -90));
                const Buffer b = channel(run(g, 0.11), 0);
                for (size_t q = 3; q < b.size(); q++) sharp[on] = std::fmax(sharp[on], std::fabs(b[q] - 3.0 * b[q - 1] + 3.0 * b[q - 2] - b[q - 3]));
            }
        }
        std::printf("  WAH from a side to the other: sharpest %.5f, %.5f without\n", sharp[1], sharp[0]);
        t.below("WAH: no click from a side to the other", sharp[1], 0.003);
        Groove g;
        g.init();
        t.near("BALAYE: 15 ms in its middle", Groove::sweep_seconds(0), 0.015, 0.0005);
        t.near("BALAYE: 0.25 s at the end, the same to the left", Groove::sweep_seconds(-kSoundMax), Groove::sweep_seconds(kSoundMax), 1e-6);
        t.near("BALAYE: 0.25 s at the end", Groove::sweep_seconds(kSoundMax), 0.25, 0.005);
        t.check("BALAYE starts in its middle", Groove::unfold(g.synth_get(kBass, 0, 3)) == 0 && g.param(kBass, 0, kFx2) == 0);
        g.set_param(kBass, 0, kFx2, -90), g.set_synth(kBass, 0, 3, Groove::unfold(-50)), g.set_param(kPad, 0, kFx2, -90);
        g.record_movement(kBass, 0, kFx2, 3, -70);
        static Song song;
        g.save_to(song, 120);
        Groove h;
        h.init();
        int tempo = 0;
        t.check("WAH and BALAYE to the left: kept with the song, no other track's",
                h.load_from(song, &tempo) && h.param(kBass, 0, kFx2) == -90 && h.synth_get(kBass, 0, 3) == -50 && h.movement(kBass, 0, kFx2, 3) == -70 && h.param(kPad, 0, kFx2) == 0);
    }

    // ECRASE never cuts a soft sound away (KEY, a tone at 660 Hz), nor makes it louder: its steps go by the sound's own level.
    for (float level : {0.4f, 0.04f, 0.008f}) {
        double as_was = 0.0;
        for (int crush : {0, 40, 64, 90, 127}) {
            enaga::clock::stop();
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            constexpr uint32_t n = 48000;
            for (uint32_t i = 0; i < n; i++) g.voice_frames(1)[i] = level * std::sin(6.2831853f * 660.0f * float(i) / 48000.0f);
            g.set_voice_length(n, 1);
            g.set_param(kVoice2, 0, kReverb, 0), g.set_param(kVoice2, 0, kEcho, 0);
            g.set_tone(kVoice2, kToneCrush, crush);
            g.hit(kVoice2, 0, 110);
            const double heard = rms(channel(run(g, 0.6), 0));
            if (crush == 0) { as_was = heard; continue; }
            std::printf("  ECRASE %d on a tone at %.3f: %.2f of it\n", crush, double(level), heard / as_was);
            t.above("ECRASE: a soft sound still there", heard, 0.7 * as_was);
            t.below("ECRASE: no louder", heard, 1.3 * as_was);
        }
    }

    // WAH on a bass that glides from note to note: each note opens it again without a click. On BASSE DOUCE, that has nothing up
    // there by itself, what is sharp (the wave's third difference) at the new note against the same with WAH at 0.
    {
        double sharp[2] = {};
        for (int on = 0; on < 2; on++) {
            enaga::clock::stop();
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(kBass, kBassSoft);
            g.set_param(kBass, 0, kFx2, on ? 127 : 0);
            g.hit(kBass, 0, 100);
            run(g, 0.3);
            for (int i = 0; i < 8; i++) {
                const int row = i % 2 ? 0 : 3;
                g.hit(kBass, row, 100), g.release(kBass, 3 - row);
                const Buffer b = channel(run(g, 0.25 + 0.0037 * i), 0);
                for (size_t q = 3; q < 4800; q++) sharp[on] = std::fmax(sharp[on], std::fabs(b[q] - 3.0 * b[q - 1] + 3.0 * b[q - 2] - b[q - 3]));
            }
        }
        std::printf("  WAH, notes glided: sharpest %.5f, %.5f without\n", sharp[1], sharp[0]);
        t.below("WAH: no click on a note glided to", sharp[1], 0.003);
    }

    // ROBOT follows the sound's pitch: find_pitch on a buzz at 110, 220, 330 Hz, and nothing on noise.
    for (float hz : {110.0f, 220.0f, 330.0f}) {
        static float x[48000];
        for (int i = 0; i < 48000; i++) { const float ph = std::fmod(hz * float(i) / 48000.0f, 1.0f); x[i] = 0.5f * (2.0f * ph - 1.0f) + 0.2f * std::sin(6.2832f * 2.0f * hz * float(i) / 48000.0f); }
        uint16_t out[50];
        find_pitch(x, 48000, out, 50);
        const float found = 4.0f * 48000.0f / float(out[10] > 0 ? out[10] : 1);
        std::printf("  pitch %.0f Hz found %.1f Hz\n", hz, found);
        t.check("find_pitch: the buzz's pitch, within 2 %", std::fabs(found - hz) < 0.02f * hz);
    }
    {
        static float x[48000];
        uint32_t seed = 3;
        for (float &v : x) { seed = seed * 1664525u + 1013904223u; v = 0.3f * float(int32_t(seed)) / 2147483648.0f; }
        uint16_t out[50];
        find_pitch(x, 48000, out, 50);
        int some = 0;
        for (uint16_t o : out) some += o > 0;
        t.below("find_pitch: noise has (almost) none", some, 5);
    }
    // ROBOT (sample tracks): heard, smooth (no jump much bigger than the dry voice's own), never too loud.
    {
        static float wave[24000];
        static volatile uint32_t len = 24000;
        uint32_t seed = 1;
        for (int i = 0; i < 24000; i++) {   // a voice-like sound: a buzz at 140 Hz with a little breath
            seed = seed * 1664525u + 1013904223u;
            wave[i] = 0.4f * std::sin(2.0f * 3.14159f * 140.0f * float(i) / 48000.0f) * (1.0f + 0.5f * std::sin(float(i) * 0.0007f))
                      + 0.05f * (float(int32_t(seed >> 8) - (1 << 23)) / float(1 << 23));
        }
        float out[2][20000] = {};
        for (int on = 0; on < 2; on++) {
            SliceVoice v;
            v.start(wave, &len, 0.0f, 23000.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, false, on ? 1.0f : 0.0f);
            v.render_add(out[on], 20000);
        }
        double d = 0.0, a = 0.0, b = 0.0;
        float jump[2] = {}, top = 0.0f;
        for (int i = 1; i < 20000; i++) {
            d += (out[0][i] - out[1][i]) * (out[0][i] - out[1][i]), a += out[0][i] * out[0][i], b += out[1][i] * out[1][i];
            for (int k = 0; k < 2; k++) jump[k] = std::fabs(out[k][i] - out[k][i - 1]) > jump[k] ? std::fabs(out[k][i] - out[k][i - 1]) : jump[k];
            top = std::fabs(out[1][i]) > top ? std::fabs(out[1][i]) : top;
        }
        std::printf("  ROBOT: diff %.3f level %.3f -> %.3f, jump %.3f -> %.3f, peak %.3f\n", std::sqrt(d / a), std::sqrt(a / 2e4), std::sqrt(b / 2e4), jump[0], jump[1], top);
        t.above("ROBOT: heard", std::sqrt(d / a), 0.3);
        t.below("ROBOT: smooth", jump[1], 2.5f * jump[0]);
        t.below("ROBOT: never too loud", top, 1.2);
        t.above("ROBOT: not much quieter", std::sqrt(b / a), 0.4);
    }

    // TPS DELAI, free on DUB's times: an older song's whole steps sound as they did, and its knob thrown from end to end glides.
    {
        static Song song;
        Groove g;
        g.init();
        bool same = true, near = true;
        for (int n = 1; n <= 12; n++) {
            int tempo = 0;
            g.save_to(song, 120);
            song.version = kSongVersionV34;
            song.echo_time = uint8_t(n);
            same = same && g.load_from(song, &tempo) && Groove::echo_steps(g.echo_time()) == float(n);
            const int k = Groove::echo_knob(g.echo_time());
            near = near && k >= 1 && k <= 127 && std::fabs(Groove::echo_steps(k) - float(n < 8 ? n : 8)) < 0.06f;
        }
        t.check("TPS DELAI: a version 34 song's 1 to 12 steps as they were", same);
        t.check("TPS DELAI: each turned from the nearest place", near);
        WideEcho e;
        t.check("TPS DELAI: its lines", e.init());
        float top = 0.0f, jump = 0.0f, last = 0.0f;
        uint32_t at = 0;
        for (int b = 0; b < 6000; b++) {
            float in[64], l[64] = {}, r[64] = {};
            for (float &x : in) x = 0.3f * std::sin(2.0f * 3.14159265f * 10.0f * float(at++) / 48000.0f);
            const int k = b < 1500 ? 72 : (b / 150) % 2 ? 1 : 127;      // (thrown from end to end 5 times a second, then its half note at 60)
            e.set(0.25f * Groove::echo_steps(k));
            e.process(in, in, l, r, 64);
            for (float x : l) top = std::fmax(top, std::fabs(x)), jump = std::fmax(jump, std::fabs(x - last)), last = x;
        }
        std::printf("  TPS DELAI thrown: peak %.3f, largest step %.4f\n", double(top), double(jump));
        WideEcho trail;                                // (a hit, then silence: how far down after 43 repeats of 0.1 s, when Groove lets it sleep)
        t.check("DELAI: its lines, again", trail.init());
        float first = 0.0f, end = 0.0f;
        for (int b = 0; b < 3300; b++) {
            float in[64], l[64] = {}, r[64] = {};
            for (int i = 0; i < 64; i++) in[i] = b < 30 ? 0.3f * std::sin(2.0f * 3.14159265f * 200.0f * float(b * 64 + i) / 48000.0f) : 0.0f;
            trail.set(0.1f);
            trail.process(in, in, l, r, 64);
            for (int i = 0; i < 64; i++) (b < 150 ? first : end) = std::fmax(b < 150 ? first : b < 3225 ? 0.0f : end, std::fmax(std::fabs(l[i]), std::fabs(r[i])));
        }
        std::printf("  DELAI's trail: %.4f, then %.6f\n", double(first), double(end));
        t.below("DELAI: its trail is gone when it is put to sleep", end, 0.001f * first);
        t.below("TPS DELAI: thrown from end to end, no click (10 Hz: its pitch bends, no step)", jump, 0.15f * top);
    }

    // DUB: its knob turned wakes a tape delay that repeats the mix after the hit, never runs away, and dies away
    // once left alone (simon: a beat, then a bar). A song opened with it set doesn't wake it.
    {
        auto asleep = [](int dub) {
            Groove a;
            a.init();
            for (int tr = 0; tr < kTrackCount; tr++) a.clear_track(tr);
            run_clock(120.0f, 0);
            a.set_master(kMasterDub, dub);
            run(a, 0.05);
            a.hit(kDrums, kKick, 127);
            return channel(run(a, 1.0), 0);
        };
        const Buffer found = asleep(2), off = asleep(0);
        double apart = 0;
        for (size_t i = 0; i < found.size(); i++) apart += std::fabs(double(found[i] - off[i]));
        t.below("DUB: not woken by a value it found", apart / double(found.size()), 1e-4);
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        run_clock(120.0f, 0);
        g.set_master(kMasterDub, 2);
        run(g, 0.05);
        g.set_master(kMasterDub, 3);                   // turned: a dotted 8th
        g.hit(kDrums, kKick, 127);
        const Buffer b = channel(run(g, 1.5), 0);
        t.above("DUB: turned, it repeats after the hit", rms(Buffer(b.begin() + frames(0.8), b.end())), 0.001);
        t.below("DUB: never runs away", peak(b), 1.5);
        const Buffer gone = channel(run(g, 6.0), 0);
        t.below("DUB: left alone, it dies away", rms(Buffer(gone.end() - frames(1.0), gone.end())), 0.0005);
    }

    // Every drum of every kit answers each of its six synthesis settings (TIMBRE SON, DOSE BRUIT, VARIATION, DISTO SON,
    // ATTAQUE CLIC, TENSION): lowest against highest. (Left out: PERCUS 8, a bar's modes, has no pitch to drop;
    // TECHNO's kick, driven, hardly shows its noise.) And VAGUE moves the strings, as it does the pad.
    {
        int dead = 0;
        auto differ = [&](int track, int model, int row, auto low, auto high) {
            Buffer out[2];
            double level[2] = {}, diff = 0.0;
            for (int hi = 0; hi < 2; hi++) {
                enaga::clock::stop();
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                g.set_instrument(track, model);
                if (hi) high(g); else low(g);
                g.hit(track, row, 100);
                out[hi] = channel(run(g, 0.6), 0);
                level[hi] = rms(out[hi]);
            }
            for (size_t i = 0; i < out[0].size(); i++) diff += (out[0][i] - out[1][i]) * (out[0][i] - out[1][i]);
            return std::sqrt(diff / double(out[0].size())) / (level[0] + level[1] + 1e-9);
        };
        for (int kit = 0; kit < kKitCount; kit++)
            for (int drum = 0; drum < kRows; drum++)
                for (int k = 0; k < Groove::kDrumSynth; k++) {
                    if ((kit == kKitPercussion && drum == 7 && k == 5) || (kit == kKitTechno && drum == 0 && k == 1)) continue;
                    const double d = differ(kDrums, kit, drum, [&](Groove &g) { g.set_synth(kDrums, drum, k, Groove::kSynthMin[k]); },
                                            [&](Groove &g) { g.set_synth(kDrums, drum, k, Groove::kSynthMax[k]); });
                    if (d < 0.01) { dead++; std::printf("  no effect: kit %d drum %d setting %d (%.4f)\n", kit, drum, k, d); }
                }
        t.check("every drum answers its six synthesis settings", dead == 0);
        for (int model : {int(kPadStrings), int(kPadOrgan), int(kPadChoir), int(kPadFlute)})
            t.above("VAGUE moves the winds, strings, organ, choir too",
                    differ(kPad, model, 2, [&](Groove &g) { g.set_param(kPad, 2, kFx1, 0); }, [&](Groove &g) { g.set_param(kPad, 2, kFx1, kAmountMax); }), 0.05);
        for (int model : {int(kBassUpright), int(kBassChip)})
            t.above("GRAS drives the upright and the 8 BITS basses too",
                    differ(kBass, model, 2, [&](Groove &g) { g.set_param(kBass, 2, kFx1, 0); }, [&](Groove &g) { g.set_param(kBass, 2, kFx1, kAmountMax); }), 0.05);
    }

    // Every synthesis setting of every instrument (TRK 2-4) does something: its lowest against its highest.
    {
        int dead = 0;
        // The settings shown (SYNTHESE groups): bass, pad, piano. GLISSE (bass 1) needs two notes: left out.
        static const bool kShown[3][12] = {{0, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1},
                                           {1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1},
                                           {1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1}};
        for (int track : {int(kBass), int(kPad), int(kPiano)})
            for (int model = 0; model < kInstrumentCount[track]; model++)
                for (int k = 0; k < 15; k++) {
                    const bool chip = model == kInstrumentCount[track] - 1;   // 8 BITS: its own knobs (chip.hpp), all but 3
                    if (chip ? k == 3 : k >= 12 || !kShown[track == kBass ? 0 : track == kPad ? 1 : 2][k]) continue;
                    double level[2] = {}, diff = 0.0;
                    Buffer out[2];
                    for (int hi = 0; hi < 2; hi++) {
                        enaga::clock::stop();
                        Groove g;
                        g.init();
                        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                        g.set_instrument(track, model);
                        if (chip) g.chip_defaults(track);
                        if (chip && k == 11) g.set_synth(track, 0, 10, 64);   // (RAPPORT: the second oscillator's, heard with LOGIQUE)
                        g.set_synth(track, 0, k, hi ? 127 : -127);
                        g.hit(track, 2, 100);
                        Buffer held = channel(run(g, 0.4), 0);
                        g.release(track, 2);
                        const Buffer after = channel(run(g, 0.8), 0);
                        held.insert(held.end(), after.begin(), after.end());
                        out[hi] = held;
                        level[hi] = rms(out[hi]);
                    }
                    for (size_t i = 0; i < out[0].size(); i++) diff += (out[0][i] - out[1][i]) * (out[0][i] - out[1][i]);
                    diff = std::sqrt(diff / double(out[0].size())) / (level[0] + level[1] + 1e-9);
                    if (diff < (block > kJobFrames ? 0.029 : 0.03)) { dead++; std::printf("  no effect: track %d model %d setting %d (%.4f)\n", track, model, k, diff); }
                }
        t.check("every synthesis setting changes the sound", dead == 0);
    }

    // Every kit's every sound: heard, never too loud (prints each one's peak).
    for (int kit = 0; kit < kDrumKits; kit++)
        for (int s = 0; s < kSoundCount; s++) {
            float room[DrumVoice::kCut];
            DrumVoice d;
            d.set_room(room);
            d.set_kit(kit);
            d.set_sound(Sound(s));
            d.trigger(1.0f);
            static float buf[48000];
            for (float &x : buf) x = 0.0f;
            d.render_add(buf, 48000);
            float top = 0.0f, sum = 0.0f;
            for (float x : buf) { top = std::fabs(x) > top ? std::fabs(x) : top; sum += x * x; }
            std::printf("drum %d/%d peak %.2f energy %.1f\n", kit, s, top, sum);
            t.above("a drum is heard", top, 0.05);
            t.below("a drum is never too loud", top, 2.0);
        }

    // 8B PIANO and 8B NAPPE: heard, in range.
    for (int k = 1; k < 3; k++) {
        static float buf[24000];
        for (float &x : buf) x = 0.0f;
        PianoVoice p;
        PadVoice q;
        static const ChipSet set;
        p.set_chip(&set);
        if (k < 2) p.start(440.0f, 1.0f, 12000, 1.0f, 1.0f, 1.0f, kPianoChip), p.render_add(buf, 24000);
        else q.start_chip(&set, 440.0f, 1.0f, 12000), q.render_add(buf, 24000);
        float top = 0.0f;
        for (float x : buf) top = std::fabs(x) > top ? std::fabs(x) : top;
        t.above("an 8 BITS sound is heard", top, 0.05);
        t.below("an 8 BITS sound stays in range", top, 1.0);
    }

    // A drum hit again while it rings (or cut by a choke) never jumps: the wave carries on from where it was.
    for (int again : {0, 1}) {
        float room[DrumVoice::kCut];
        DrumVoice d;
        d.set_room(room);
        d.set_sound(kKick);
        d.trigger(1.0f);
        float a[480] = {}, b[480] = {};
        d.render_add(a, 480);
        if (again) d.trigger(1.0f); else d.choke();
        d.render_add(b, 480);
        float fresh = 0.0f, worst = 0.0f, prev = a[479];
        for (int i = 1; i < 480; i++) fresh = std::fabs(a[i] - a[i - 1]) > fresh ? std::fabs(a[i] - a[i - 1]) : fresh;   // (a fresh hit's own noisy start)
        for (float x : b) { worst = std::fabs(x - prev) > worst ? std::fabs(x - prev) : worst; prev = x; }
        t.check(again ? "a drum hit again over itself: no jump" : "a choked drum: no jump", worst <= fresh + 0.02f);
    }

    // An open hat played on its pad rings over the song's closed hats (simon); one of the song's, or a closed hat's pad, is cut as ever.
    for (int kit : {int(kKitElectro), int(kKitTechno), int(kKitBip), int(kKitAnalog), int(kKitAcoustic)}) {
        // the open hat by hand or on step 1; closed hats: the song's from step 2 on, a pad's, both open hats together
        auto after = [&](bool hand, bool song_open, bool song_closed, bool pad_closed) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(kDrums, kit);
            g.set_param(kDrums, kHatOpen, kLength, 64);            // (long, to hear it past the cut)
            g.set_param(kDrums, kHatClosed, kVelocity, 0);         // (the closed one silent: only its cut)
            if (song_open) g.set_step(kDrums, kHatOpen, 0, true);
            if (song_closed) g.set_step(kDrums, kHatClosed, 1, true);
            run_clock(120.0f, 0);
            run(g, 0.03);
            if (hand) g.hit(kDrums, kHatOpen, 127);
            run(g, 0.07);
            if (pad_closed) g.hit(kDrums, kHatClosed, 127);
            run(g, 0.06);
            const double left = peak(run(g, 0.05));
            enaga::clock::stop();
            return left;
        };
        const double free = after(true, false, false, false), over = after(true, false, true, false), both = after(true, true, true, false);
        const double cut = after(false, true, true, false), pad = after(true, false, false, true), all = after(true, true, true, true);
        std::printf("  open hat, kit %d: by hand %.4f, over the song's closed %.4f, with the song's open too %.4f | song's cut %.5f, cut by a pad %.5f, all %.5f\n",
                    kit, free, over, both, cut, pad, all);
        t.above("an open hat by hand rings", free, 0.005);
        t.above("over the song's closed hats", over, 0.7 * free);
        t.above("and over its open ones", both, 0.7 * free);
        t.below("the song's own open hat: cut", cut, 0.02 * free);
        t.below("a closed hat by hand cuts it", pad, 0.02 * free);
        t.below("and the song's with it", all, 0.02 * free);
    }

    // FORCE: 0 silent, then as a pad's touch (louder and louder all the way), on every kind of track.
    for (int track : {int(kDrums), int(kBass), int(kPad), int(kPiano)}) {
        auto loud = [&](int force) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            for (int r = 0; r < kRows; r++) g.set_param(track, r, kVelocity, force);
            g.hit(track, 0, 127);
            return peak(run(g, 0.4));
        };
        const double l0 = loud(0), l1 = loud(1), l8 = loud(8), l16 = loud(16), l32 = loud(32);
        std::printf("  FORCE track %d: 0 %.4f 1 %.4f 8 %.4f 16 %.4f 32 %.4f\n", track, l0, l1, l8, l16, l32);
        t.below("FORCE 0: silent", l0, 0.001);
        t.check("FORCE: louder all the way", l1 < 0.5 * l8 && l8 < 0.8 * l16 && l16 < 0.8 * l32);
        t.below("FORCE 1: very soft", l1, 0.1 * l32);
    }

    // Each drum alone, from a pad: it sounds, stays in range, and dies away.
    for (int s = 0; s < kSoundCount; s++) {
        Groove groove;
        groove.init();
        groove.hit(kDrums, s, 127);
        const Buffer out = run(groove, 3.0);
        const Buffer start = slice(out, 0, size_t(frames(0.3)) * 2), end = slice(out, size_t(frames(2.5)) * 2, out.size());
        t.above("drum sounds", peak(start), 0.05);
        t.below("drum stays under full scale", peak(start), 1.0);
        t.below("drum dies away", peak(end), 0.001);
        t.check("the hit is counted", groove.fired(kDrums, s) == 1);
    }

    // A pad plays at the top of the next block.
    {
        Groove groove;
        groove.hit(kDrums, kKick, 127);
        const Buffer out = channel(run(groove, 0.1), 0);
        t.check("a pad starts at once", first_above(out, 0.01) < 64 + long(Limiter::kLook));   // (the limiter looks ahead)
    }

    // A short drum on every beat at 120 BPM: once every 24,000 frames, on the frame.
    {
        Groove groove;
        for (int t = 0; t < kTrackCount; t++) groove.clear_track(t);
        for (int step : {0, 4, 8, 12}) groove.set_step(kDrums, kHatClosed, step, true);
        run_clock(120.0f, 0);
        const Buffer out = channel(run(groove, 2.2), 0);
        const std::vector<long> hits = onsets(out, 0.02f, 6000);
        if (!t.check("five hits in 2.2 s at 120 BPM", hits.size() == 5))
            for (long h : hits) std::printf("  hit at %ld\n", h);
        for (size_t i = 0; i < hits.size(); i++)
            t.near("on the beat (frame)", double(hits[i]), double(i) * 24000.0 + Limiter::kLook, 64);
        t.check("each counted", groove.fired(kDrums, kHatClosed) == 5);
        t.check("the playhead is on a step", groove.playhead() >= 0 && groove.playhead() < kSteps);
    }

    // Steps can be put on and taken off: one snare on step 3 (the 4th sixteenth), 0.375 s in at 120 BPM.
    {
        Groove groove;
        for (int t = 0; t < kTrackCount; t++) groove.clear_track(t);
        groove.toggle_step(kDrums, kSnare, 3);
        t.check("step on", groove.step(kDrums, kSnare, 3));
        run_clock(120.0f, 0);
        const Buffer out = channel(run(groove, 1.0), 0);
        t.near("snare on step 4", double(first_above(out, 0.01)), 18000.0, 64);
        groove.toggle_step(kDrums, kSnare, 3);
        t.check("step off", !groove.step(kDrums, kSnare, 3));
    }

    // DECALE: a snare on step 4 (18,000 frames at 120 BPM, a step 6,000) a quarter step late (+32), then a quarter
    // step early (-32: started from the step before).
    for (int v : {32, -32}) {
        Groove groove;
        for (int t = 0; t < kTrackCount; t++) groove.clear_track(t);
        groove.toggle_step(kDrums, kSnare, 3);
        groove.set_nudge(kDrums, kSnare, 3, v);
        run_clock(120.0f, 0);
        const Buffer out = channel(run(groove, 1.0), 0);
        t.near(v > 0 ? "DECALE +32: a quarter step late" : "DECALE -32: a quarter step early", double(first_above(out, 0.01)),
               18000.0 + double(v) * 6000.0 / 128.0, 96);
    }

    // The octave pages (TRK 2-4's pads and pianos): a step of a line holds a note a page, each with its own length and force.
    {
        double energy[2] = {0.0, 0.0};
        for (int both = 0; both < 2; both++) {
            Groove groove;
            for (int tr = 0; tr < kTrackCount; tr++) groove.clear_track(tr);
            groove.set_note(kPiano, 0, 0, 0, true);
            if (both) groove.set_note(kPiano, 0, 0, 1, true);
            run_clock(120.0f, 0);
            const Buffer out = channel(run(groove, 0.5), 0);
            for (float x : out) energy[both] += double(x) * double(x);
        }
        t.above("two octaves of a line sound together", energy[1], energy[0] * 1.2);

        Groove g;
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_note(kPiano, 2, 4, -1, true);
        t.check("a note alone on its page", g.step(kPiano, 2, 4) && g.note_on(kPiano, 2, 4, -1) && !g.note_on(kPiano, 2, 4, 0));
        g.record_note(kPiano, 2, kLength, 4, -1, 20);
        g.set_note(kPiano, 2, 4, 1, true);
        g.record_note(kPiano, 2, kLength, 4, 1, 3);
        g.record_note(kPiano, 2, kVelocity, 4, 1, 50);
        t.check("each page its own length", g.note_movement(kPiano, 2, kLength, 4, -1) == 20 && g.note_movement(kPiano, 2, kLength, 4, 1) == 3);
        t.check("each page its own force", g.step_force(kPiano, 2, 4, 1) == 50 && g.step_force(kPiano, 2, 4, -1) != 50);
        t.check("no move onto a note there", !g.move_note(kPiano, 2, 4, -1, 2) && g.note_on(kPiano, 2, 4, -1) && g.note_movement(kPiano, 2, kLength, 4, 1) == 3);
        t.check("no move past the last page", !g.move_note(kPiano, 2, 4, 1, 2));
        t.check("a moved note keeps its length and force", g.move_note(kPiano, 2, 4, 1, -1) && !g.note_on(kPiano, 2, 4, 1) && g.note_on(kPiano, 2, 4, 0) &&
                g.note_movement(kPiano, 2, kLength, 4, 0) == 3 && g.step_force(kPiano, 2, 4, 0) == 50);
        t.check("and back up again", g.move_note(kPiano, 2, 4, 0, 2) && g.note_movement(kPiano, 2, kLength, 4, 2) == 3 && g.movement(kPiano, 2, kLength, 4) == kNoMovement);
        // The bass and KEY by pages: one note a step of a line, its octave in its HAUTEUR.
        for (int tr : {int(kBass), int(kVoice2)}) {
            for (int r = 0; r < kRows; r++) for (int st = 0; st < kSteps; st++) g.set_step(tr, r, st, false), g.clear_movement(tr, r, kPitch, st);
            g.set_step(tr, 1, 4, true), g.mark_octave(tr, 1, 4, 1);
            t.check("a note kept with its octave is on that page", g.shown_on(tr, 1, 4, 1) && !g.shown_on(tr, 1, 4, 0) && g.shown_note(tr, 1, kPitch, 4, 1) == kNoMovement);
            g.record_shown(tr, 1, kPitch, 4, 1, 3), g.record_shown(tr, 1, kLength, 4, 1, 3);
            t.check("its own pitch over its page", g.movement(tr, 1, kPitch, 4) == 15 && g.shown_note(tr, 1, kPitch, 4, 1) == 3);
            t.check("moved by octaves, 2 at most", g.move_shown(tr, 1, 4, 1, -2) && g.movement(tr, 1, kPitch, 4) == -9 && !g.move_shown(tr, 1, 4, 0, -2) && g.movement(tr, 1, kLength, 4) == 3);
            g.set_shown(tr, 1, 4, 2, true);
            t.check("one put on another page takes its place", g.shown_pages(tr, 1, 4) == 16u && g.movement(tr, 1, kPitch, 4) == 24 && g.movement(tr, 1, kLength, 4) == kNoMovement);
            g.set_shown(tr, 1, 4, 0, false);
            const bool kept = g.step(tr, 1, 4);
            g.set_shown(tr, 1, 4, 2, false);
            t.check("taken off from its page only", kept && !g.step(tr, 1, 4));
        }

        // Another instrument on the track (simon, 28 Dec: every note came back to the main octave): the notes stay in theirs, in every block.
        {
            Groove h;
            h.init();
            const auto melody = [&] {
                h.set_note(kPiano, 0, 0, 0, true);
                h.set_note(kPiano, 1, 4, 1, true), h.record_note(kPiano, 1, kPitch, 4, 1, 3), h.record_note(kPiano, 1, kLength, 4, 1, 9);
                h.set_note(kPiano, 2, 8, -2, true);
                h.set_note(kPiano, 3, 12, -1, true), h.set_note(kPiano, 3, 12, 1, true);   // (doubled)
                h.set_note(kPiano, 4, 14, 2, true), h.record_note(kPiano, 4, kPitch, 14, 2, 3);   // (past the bass's 2 octaves)
            };
            const auto there = [&](const char *what) {
                t.check(what, h.note_pages(kPiano, 0, 0) == 4u && h.note_pages(kPiano, 1, 4) == 8u && h.note_movement(kPiano, 1, kPitch, 4, 1) == 3 && h.note_pages(kPiano, 2, 8) == 1u &&
                        h.note_pages(kPiano, 3, 12) == 10u && h.note_pages(kPiano, 4, 14) == 16u && h.note_movement(kPiano, 4, kPitch, 14, 2) == 3);
            };
            for (int tr = 0; tr < kTrackCount; tr++) h.clear_track(tr);
            melody();
            auto song = std::make_unique<Song>();
            h.save_to(*song, 120);
            Groove::Tried tried;
            h.try_instrument(&tried, kPiano, kBass, 0);
            t.check("tried as a bass: heard in its octave", h.pitch_movement(kPiano, 1, 4) == 15 && h.pitch_movement(kPiano, 2, 8) == -24);
            h.try_instrument(&tried, kPiano, kPad, 0), h.try_instrument(&tried, kPiano, kBass, 1);
            h.try_back(&tried);
            auto after = std::make_unique<Song>();
            h.save_to(*after, 120);
            t.check("tried and put back: not a byte moved", __builtin_memcmp(song.get(), after.get(), sizeof(Song)) == 0);
            h.set_kind(kPiano, kPad);
            there("a piano's notes in their octaves on a pad");
            h.set_kind(kPiano, kPiano);
            there("and with another piano");
            h.set_kind(kPiano, kBass);
            t.check("on a bass too", h.shown_pages(kPiano, 0, 0) == 4u && h.shown_pages(kPiano, 1, 4) == 8u && h.pitch_movement(kPiano, 1, 4) == 15 && h.shown_pages(kPiano, 2, 8) == 1u &&
                    h.shown_pages(kPiano, 3, 12) == 2u && h.pitch_movement(kPiano, 4, 14) == 15);
            h.set_kind(kPiano, kPiano);
            there("and back on a piano, the doubled one too");
            h.set_kind(kPiano, kBass);
            h.set_step(kPiano, 3, 12, false), h.set_step(kPiano, 3, 12, true), h.record_shown(kPiano, 3, kPitch, 12, -1, kNoMovement);
            h.set_kind(kPiano, kPiano);
            t.check("a note put again on the bass: alone", h.note_pages(kPiano, 3, 12) == 2u);
            // The song's other blocks too, and with undo (load_from, one block): seen as the undo list reads them.
            for (int r = 0; r < kRows; r++) h.clear_row(kPiano, r);
            melody();
            h.copy_block(0, 1);
            auto first = std::make_unique<Song>(), other = std::make_unique<Song>();
            h.save_to(*first, 120);
            const auto second = [&] { h.save_head(*other, 120, 1), h.save_movements(*other, kPiano, 1), h.save_pages(*other, melodic_slot(kPiano), 1); };
            h.set_kind(kPiano, kBass), second();
            t.check("another block's notes on a bass, in their octaves", other->movements[kPiano][1][kPitch][4] == 15 && other->movements[kPiano][2][kPitch][8] == -24);
            int tempo = 0;
            h.load_from(*first, &tempo, 0), second();
            const int m = melodic_slot(kPiano);
            t.check("undone: every block's back", h.kind(kPiano) == kPiano && other->pages[m][1][0][4] == 8 && other->pages[m][3][0][12] == 10 && other->movements[kPiano][1][kPitch][4] == kNoMovement);
            there("and the block undone");

            // A bass's own melody, on a pad and back.
            h.set_step(kBass, 2, 4, true), h.record_movement(kBass, 2, kPitch, 4, -14);
            h.set_kind(kBass, kPad);
            t.check("a bass's notes on a pad", h.note_pages(kBass, 2, 4) == 2u && h.note_movement(kBass, 2, kPitch, 4, -1) == -2);
            h.set_kind(kBass, kBass);
            t.check("and back", h.pitch_movement(kBass, 2, 4) == -14);
        }

        // Recorded live on a step still to come: that octave alone is left out once, the others of its line play.
        double heard[2] = {0.0, 0.0};
        for (int skip = 0; skip < 2; skip++) {
            Groove live;
            for (int tr = 0; tr < kTrackCount; tr++) live.clear_track(tr);
            live.set_note(kPiano, 0, 0, -1, true);
            if (skip) {
                live.set_note(kPiano, 0, 0, 1, true);
                live.skip_next(kPiano, 0, 0, 1);
            }
            run_clock(120.0f, 0);
            const Buffer out = channel(run(live, 0.4), 0);
            for (float x : out) heard[skip] += double(x) * double(x);
        }
        t.near("a skip leaves out its octave's note alone", heard[1], heard[0], heard[0] * 0.01);

        // Kept with the song, and read again.
        Song *song = new Song;
        g.save_to(*song, 120);
        Groove back;
        int tempo = 0;
        t.check("a song with pages loads", back.load_from(*song, &tempo));
        t.check("its pages too", back.note_pages(kPiano, 2, 4) == g.note_pages(kPiano, 2, 4) && back.note_movement(kPiano, 2, kLength, 4, 2) == 3 &&
                back.note_movement(kPiano, 2, kLength, 4, -1) == 20);

        // A song of version 33: its doubled octaves become notes of the pages, same length and force.
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_step(kPiano, 1, 0, true);
        g.set_step(kPiano, 1, 2, true);
        g.record_movement(kPiano, 1, kLength, 0, 30);
        g.save_to(*song, 120);
        song->version = kSongVersionV33;
        __builtin_memset(song->pages, 0x55, sizeof song->pages);     // (what a shorter file leaves there)
        song->movements[kPiano][1][kPitch][0] = 50 + 2;              // 2 semitones up, and its octave above
        song->movements[kPiano][1][kPitch][2] = 12;                  // an octave up, alone
        t.check("a version 33 song loads", back.load_from(*song, &tempo));
        t.check("its doubled octave: a note a page", back.note_pages(kPiano, 1, 0) == (1u << 2 | 1u << 3) && back.note_movement(kPiano, 1, kPitch, 0, 0) == 2 &&
                back.note_movement(kPiano, 1, kPitch, 0, 1) == 2 && back.note_movement(kPiano, 1, kLength, 0, 1) == 30);
        t.check("its note an octave up: on the page above", back.note_pages(kPiano, 1, 2) == 1u << 3);
        delete song;
    }

    // A long low note, and short ones two octaves up on the same line (simon's drone): the short ones don't cut it.
    {
        double tail[2] = {0.0, 0.0};
        for (int over = 0; over < 2; over++) {
            Groove groove;
            for (int tr = 0; tr < kTrackCount; tr++) groove.clear_track(tr);
            groove.set_note(kPad, 0, 0, -1, true);
            groove.record_note(kPad, 0, kLength, 0, -1, 127);
            if (over) for (int st = 2; st < 8; st += 2) {
                groove.set_note(kPad, 0, st, 1, true);
                groove.record_note(kPad, 0, kLength, st, 1, 1);
            }
            run_clock(120.0f, 0);
            const Buffer out = channel(run(groove, 1.9), 0);
            for (uint32_t i = 76800; i < 88800; i++) tail[over] += double(out[i]) * double(out[i]);   // 1.6 to 1.85 s
        }
        std::printf("  drone alone %.4f, under short notes %.4f\n", tail[0], tail[1]);
        t.above("a drone sounds under short notes of its line", tail[1], tail[0] * 0.5);
        t.above("a drone sounds", tail[0], 1e-3);
    }

    // A skip leaves out the next step's hit once (live recording, where the pad already played it).
    {
        Groove groove;
        for (int t = 0; t < kTrackCount; t++) groove.clear_track(t);
        groove.set_step(kDrums, kHatClosed, 0, true);
        groove.skip_next(kDrums, kHatClosed, 0);
        run_clock(120.0f, 0);
        const Buffer out = channel(run(groove, 2.2), 0);
        const std::vector<long> hits = onsets(out, 0.02f, 6000);
        t.check("the skipped step is silent once, then plays", hits.size() == 1);
        if (!hits.empty()) t.near("next time round (frame)", double(hits[0]), 96000.0, 96);   // (the hat at 24 kHz: softer top, found a little later)
    }

    // The whole default beat, loud, for listening: stays in a sane range.
    {
        Groove groove;
        groove.init();
        groove.set_step(kDrums, kClap, 12, true);
        groove.set_step(kDrums, kTomLow, 14, true);
        groove.set_step(kDrums, kTomHigh, 15, true);
        groove.set_step(kDrums, kRim, 6, true);
        groove.set_step(kDrums, kHatOpen, 10, true);
        groove.set_echo(kDrums, kRim, 6);
        groove.set_swing(60);
        run_clock(100.0f, 0);
        const Buffer out = run(groove, 6.0);
        t.below("the beat stays under 1.5 before the soft clip", peak(out), 1.5);
        t.above("and is loud enough", rms(out), 0.03);
        write_wav(output("groove.wav"), out);
    }

    // The bass: a pad plays its note at its pitch while held, and stops after its release.
    {
        enaga::clock::stop();                          // the clock the tests before left running
        Groove groove;
        groove.init();
        groove.hit(kBass, 0, 127);                     // C2, 65.4 Hz
        Buffer held = channel(run(groove, 1.0), 0);
        t.above("the bass sounds", rms(slice(held, 4800, 48000)), 0.05);
        t.near("at C2 (its octave-down sine: 32.7 Hz under a 65.4 Hz saw)", frequency(slice(held, 24000, 48000)), 65.4, 4);
        t.check("a bass pad is counted", groove.fired(kBass, 0) == 1);
        groove.release(kBass, 0);
        const Buffer after = channel(run(groove, 1.0), 0);
        t.below("and stops once let go", peak(slice(after, 24000, 48000)), 0.001);
    }

    // The upright bass (CONTREBAS) fades out and stays out: no burst when its release ends.
    {
        enaga::clock::stop();
        Groove groove;
        groove.init();
        for (int tr = 0; tr < kTrackCount; tr++) groove.clear_track(tr);
        groove.pick_instrument(kBass, kBassUpright);
        groove.hit(kBass, 2, 110);
        run(groove, 0.3);
        groove.release(kBass, 2);
        const Buffer after = channel(run(groove, 1.5), 0);
        t.below("CONTREBAS: silent once let go (no burst at the end of its fade)", peak(slice(after, frames(0.15), frames(1.5))), 0.02);
    }

    // ECHO MIDI on a pad played by hand, as on a step: the note comes back after it is let go, then ends.
    for (int track : {int(kBass), int(kPiano), int(kPad)}) {
        double level[2] = {};
        for (int on = 0; on < 2; on++) {
            enaga::clock::stop();
            Groove groove;
            groove.init();
            for (int tr = 0; tr < kTrackCount; tr++) groove.clear_track(tr);
            groove.set_param(track, 2, kEcho, 0), groove.set_param(track, 2, kReverb, 0);
            groove.set_strip(track, Groove::kEchoRepeats, on ? 64 : 0);
            groove.set_strip(track, Groove::kEchoSteps, 40);
            groove.hit(track, 2, 100);
            run(groove, 0.1);
            groove.release(track, 2);
            const Buffer after = channel(run(groove, 14.0), 0);
            level[on] = rms(slice(after, frames(0.5), frames(2.5)));
            if (on) t.below("ECHO MIDI on a pad: its repeats end", peak(slice(after, frames(13.0), frames(14.0))), 0.01);
        }
        t.above("ECHO MIDI on a pad played by hand: it repeats", level[1], 4.0 * level[0] + 0.003);
    }

    // FAIBLIT: at 0 the fall as made; left, less of it, right, more.
    {
        double level[3] = {};
        for (int k = 0; k < 3; k++) {
            enaga::clock::stop();
            Groove groove;
            groove.init();
            for (int tr = 0; tr < kTrackCount; tr++) groove.clear_track(tr);
            groove.set_param(kPiano, 2, kEcho, 0), groove.set_param(kPiano, 2, kReverb, 0);
            groove.set_strip(kPiano, Groove::kEchoRepeats, 64);
            groove.set_strip(kPiano, Groove::kEchoSteps, 40);
            groove.set_strip(kPiano, Groove::kEchoFall, k == 0 ? -64 : k == 1 ? 0 : 64);
            groove.hit(kPiano, 2, 100);
            run(groove, 0.1);
            groove.release(kPiano, 2);
            level[k] = rms(slice(channel(run(groove, 5.0), 0), frames(0.9), frames(5.0)));
        }
        t.above("FAIBLIT to the left: louder repeats", level[0], 1.15 * level[1]);
        t.above("FAIBLIT to the right: softer repeats", level[1], 1.15 * level[2]);
    }

    // A drum's FLANGER is its own setting: heard when turned; the kit's own strip settings start none
    // (one that nothing reads on the drums).
    {
        Buffer out[3];
        for (int k = 0; k < 3; k++) {
            enaga::clock::stop();
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            if (k == 1) g.set_strip(kDrums, Groove::kDrumFlange, 110);
            if (k == 2) g.set_strip(kDrums, Groove::kBassOctave, 127);
            g.hit(kDrums, 0, 100);
            out[k] = channel(run(g, 0.5), 0);
        }
        double off[3] = {};
        for (int k = 1; k < 3; k++) {
            for (size_t i = 0; i < out[0].size(); i++) out[k][i] -= out[0][i];
            off[k] = rms(out[k]);
        }
        t.above("a drum's FLANGER is heard", off[1], 0.1 * rms(out[0]));
        t.below("the kit's own settings start no drum's FLANGER", off[2], 0.01 * rms(out[0]));
    }

    // The kit's knobs over SYNTHESE's (no pad held): on every drum as each drum's own turned as much, the differences between them
    // kept, on the song's steps too; an older song reads without them.
    {
        constexpr int kKnobs = Groove::kDrumSynth + 4;
        auto own = [](int k, int row) { return k < Groove::kDrumSynth + 2 ? Groove::kDrumFlange + row * 2 + (k - Groove::kDrumSynth) : Groove::kDrumRing + row * 2 + (k - Groove::kDrumSynth - 2); };
        auto played = [&](int row, int k, int each, int kit, int note) {
            enaga::clock::stop();
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_synth(kDrums, row, 0, 30), g.set_strip(kDrums, own(Groove::kDrumSynth, row), 40), g.set_strip(kDrums, own(Groove::kDrumSynth + 2, row), 40);
            if (k < Groove::kDrumSynth) g.set_synth(kDrums, row, k, g.synth_get(kDrums, row, k) + each);
            else g.set_strip(kDrums, own(k, row), g.strip_get(kDrums, own(k, row)) + each);
            g.set_strip(kDrums, Groove::kKit + k, kit);
            if (note) g.set_strip(kDrums, Groove::kKitNote, note);
            g.hit(kDrums, row, 100);
            return channel(run(g, 0.3), 0);
        };
        bool same = true, heard = true;
        for (int k = 0; k < kKnobs - 1; k++)
            for (int row : {int(kKick), int(kSnare)}) {
                const Buffer kit = played(row, k, 0, 35, 0), each = played(row, k, 35, 0, 0), none = played(row, k, 0, 0, 0);
                double off = 0.0, moved = 0.0;
                for (size_t i = 0; i < kit.size(); i++) off += std::abs(kit[i] - each[i]), moved += std::abs(kit[i] - none[i]);
                same = same && off < 1e-6, heard = heard && (moved > 0.0 || k == 2 || k == 3);
            }
        t.check("the kit's knobs of SYNTHESE: as each drum's own turned as much", same);
        t.check("the kit's knobs of SYNTHESE: heard", heard);
        static Groove g, was;
        g.init(), was.init();
        g.set_synth(kDrums, 0, 0, 20), g.set_synth(kDrums, 1, 0, 60);
        g.set_strip(kDrums, Groove::kKit, 90);
        t.check("the kit's knob: each drum's, held in the range", g.drum_synth(0, 0, -1) == 110 && g.drum_synth(1, 0, -1) == 127);
        g.set_strip(kDrums, Groove::kKit, 10);
        t.check("the kit's knob back: the differences are still there", g.drum_synth(0, 0, -1) == 30 && g.drum_synth(1, 0, -1) == 70);
        bool up = true;
        for (int v = 0; v <= 100; v += 10) up = up && g.ring_midi(v, 1) > g.ring_midi(v) && g.ring_midi(v, 2) > g.ring_midi(v, 1) && g.ring_midi(v, 0) == g.ring_midi(v);
        t.check("NOTE ANNEAU, the kit's: a note of the GAMME up each", up && g.ring_midi(127, 35) <= g.ring_midi(0) + 60 && g.ring_midi(0, -35) == g.ring_midi(0));
        g.set_kit(kFilter, 0), g.set_param(kDrums, 0, kFilter, 80);
        g.record_strip(kDrums, Groove::kit_move(kFilter), 5, -30);
        t.check("the kit's FILTRE recorded: at rest, as set", g.kit_now(kFilter) == 0 && g.strip_movement(kDrums, Groove::kit_move(kFilter), 5) == -30);
        g.strip_flush();
        constexpr int kOld = Groove::old_strip_lanes(5), kNew = Groove::kStripLanes;
        std::vector<int8_t> old(Groove::strip_bytes(), int8_t(99));
        for (int l = 0; l < kOld; l++) old[size_t(l)] = g.strip_memory()[l];
        for (int i = 0; i < kOld * kMaxSteps; i++) old[size_t(kOld + i)] = g.strip_memory()[kNew + i];
        Groove::widen_strip(old.data(), 5);
        bool fine = true;
        for (int l = 0; l < kNew; l++) fine = fine && old[size_t(l)] == (l < kOld ? g.strip_memory()[l] : Groove::strip_start(l));
        for (int i = 0; i < kNew * kMaxSteps; i++) fine = fine && old[size_t(kNew + i)] == (i < kOld * kMaxSteps ? g.strip_memory()[kNew + i] : int8_t(kNoMovement));
        t.check("STRIP.BIN before the kit's knobs: widened", fine);
    }

    // A drum's ANNEAU: nothing at 0 (whatever its note), heard and about as loud when turned; its note is the GAMME's.
    {
        Buffer out[4];
        for (int k = 0; k < 4; k++) {
            enaga::clock::stop();
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            if (k == 1) g.set_strip(kDrums, Groove::kDrumRing + 2 * kSnare + 1, 20);
            if (k >= 2) g.set_strip(kDrums, Groove::kDrumRing + 2 * kSnare, k == 2 ? 64 : 127);
            g.hit(kDrums, kSnare, 100);
            out[k] = channel(run(g, 0.5), 0);
        }
        double off[4] = {};
        for (int k = 1; k < 4; k++) {
            Buffer d = out[k];
            for (size_t i = 0; i < d.size(); i++) d[i] -= out[0][i];
            off[k] = rms(d);
        }
        t.below("ANNEAU at 0: its note changes nothing", off[1], 1e-6);
        t.above("a drum's ANNEAU is heard", off[2], 0.3 * rms(out[0]));
        t.above("ANNEAU at its top: more", off[3], off[2]);
        for (int k = 2; k < 4; k++) t.check("ANNEAU keeps the level", rms(out[k]) > 0.75 * rms(out[0]) && rms(out[k]) < 1.3 * rms(out[0]));
        Groove g;
        g.init();
        t.check("NOTE ANNEAU: from its lowest note up five octaves", g.ring_midi(127) - g.ring_midi(0) == 60);
        bool inside = true;
        const uint32_t notes = g.comb_scale();
        for (int v = 0; v <= 127; v++) inside = inside && (notes >> ((g.ring_midi(v) - g.ring_midi(0)) % 12) & 1u);
        t.check("NOTE ANNEAU: the GAMME's notes only", inside);
    }

    // A song kept before ANNEAU: its PISTE and its blocks come back at their places.
    {
        static Groove g, was;
        g.init(), was.init();
        g.set_strip(kDrums, Groove::kDrumFlange + 3, 77), g.set_strip(kVoice, Groove::kRobotVoice, 12);
        g.record_strip(kDrums, Groove::kDrumFlange + 15, 63, 41);
        g.strip_flush();
        std::vector<int8_t> old(Groove::strip_bytes(), int8_t(99));
        constexpr int kOld = Groove::kStripOldLanes, kNew = Groove::kStripLanes;
        for (int l = 0; l < kOld; l++) old[size_t(l)] = g.strip_memory()[l];
        for (int i = 0; i < kOld * kMaxSteps; i++) old[size_t(kOld + i)] = g.strip_memory()[kNew + i];
        Groove::widen_strip(old.data(), 6);
        bool same = true;
        for (uint32_t i = 0; i < Groove::strip_bytes(); i++) same = same && old[i] == g.strip_memory()[i];
        t.check("STRIP.BIN before ANNEAU: widened", same);
        // (BLOCS.BIN: the same file with ANNEAU's lanes taken out of each block)
        g.set_step(kPiano, 3, 5, true);
        g.record_strip(kBass, Groove::kLofi, 9, 55);
        const uint32_t pages = (g.old_block_bytes(6) - g.old_block_bytes(7)) / 4, now = (g.block_bytes() - 16) / 4, before = (g.old_block_bytes(6) - 16) / 4;
        std::vector<uint8_t> kept(g.block_memory(), g.block_memory() + g.block_bytes()), less(kept.begin(), kept.begin() + 16);
        t.check("BLOCS.BIN before ANNEAU: its size", now - before == Groove::new_bytes(6));
        for (uint32_t b = 0; b < 4; b++) {
            const uint8_t *p = kept.data() + 16 + b * now;
            less.insert(less.end(), p, p + before - pages);
            less.insert(less.end(), p + now - pages, p + now);
        }
        __builtin_memcpy(was.park_blocks(), less.data(), less.size());
        was.widen_blocks(6);
        bool back = true;
        for (size_t i = 0; i < kept.size(); i++) back = back && was.block_memory()[i] == kept[i];
        t.check("BLOCS.BIN before ANNEAU: widened", back);
        t.check("BLOCS.BIN before ANNEAU: used", was.adopt_blocks());
    }

    // Held CLR gives back a setting's start: an 8 BITS instrument's are its own.
    for (int track : {int(kBass), int(kPiano), int(kPad)}) {
        Groove g;
        g.set_instrument(track, kInstrumentCount[track] - 1);
        g.chip_defaults(track);
        for (int q = 0; q < 15; q++) t.check("8 BITS: a setting's start is the one it is made with", g.synth_get(track, 0, q) == g.synth_start(track, q));
        t.check("8 BITS: made dry", g.param_start(track, kReverb) == 0 && g.param_start(track, kEcho) == 0);
        g.set_instrument(track, 0);
        t.check("another instrument: SON's start", g.synth_start(track, 1) == kSoundStart[track][1] && g.synth_start(track, 6) == 0);
    }

    // The knobs kept beside the song, for the undo list: taken, then put back; nothing marked changed when they are the same.
    {
        Groove g;
        g.reset_strip();
        g.set_synth(kBass, 0, 5, 90), g.set_strip(kBass, Groove::kLofi, 80);
        int8_t knobs[Groove::kSideKnobs];
        g.side_knobs(knobs);
        g.set_synth(kBass, 0, 5, 0), g.set_strip(kBass, Groove::kLofi, 0);
        g.set_side_knobs(knobs);
        t.check("the knobs beside the song come back", g.synth_get(kBass, 0, 5) == 90 && g.strip_get(kBass, Groove::kLofi) == 80);
        const uint32_t synth = g.synth_serial(), strip = g.strip_serial();
        g.set_side_knobs(knobs);
        t.check("the same again: nothing to keep", g.synth_serial() == synth && g.strip_serial() == strip);
    }

    // The kit's knobs stop where the screen's drawing does.
    {
        Groove g;
        for (int p = 0; p < kParamCount; p++) {
            g.set_kit(p, 127);
            t.check("the kit's knob: no further than the setting is wide", g.kit(p) == Groove::kit_most(p));
            g.set_kit(p, -127);
            t.check("as far down", g.kit(p) == -Groove::kit_most(p));
            g.set_kit(p, 0);
        }
    }

    // One bass note on a step: putting another there takes the first off.
    {
        Groove groove;
        groove.clear_track(kBass);
        groove.set_step(kBass, 2, 5, true);
        groove.set_step(kBass, 4, 5, true);
        t.check("the new note is on", groove.step(kBass, 4, 5));
        t.check("the old one is off", !groove.step(kBass, 2, 5));
        groove.set_step(kDrums, kKick, 5, true);
        groove.set_step(kDrums, kSnare, 5, true);
        t.check("drums can share a step", groove.step(kDrums, kKick, 5) && groove.step(kDrums, kSnare, 5));
    }

    // A drum an octave up is shorter; the pitch stays in range.
    {
        enaga::clock::stop();
        Groove a, b;
        a.init();
        b.init();
        b.set_param(kDrums, kTomLow, kPitch, 12);
        a.hit(kDrums, kTomLow, 127);
        b.hit(kDrums, kTomLow, 127);
        const Buffer low = channel(run(a, 1.0), 0), high = channel(run(b, 1.0), 0);
        t.above("an octave up is higher", frequency(slice(high, 4000, 9000)), 1.8 * frequency(slice(low, 4000, 9000)));
        b.set_param(kDrums, kTomLow, kPitch, 40);
        t.check("the pitch is kept within two octaves", b.param(kDrums, kTomLow, kPitch) == 24);
    }

    // The echo repeats a hit a dotted eighth later (0.375 s at 120 BPM).
    {
        Groove groove;
        groove.init();
        for (int tr = 0; tr < kTrackCount; tr++) groove.clear_track(tr);
        groove.set_step(kDrums, kHatClosed, 0, true);
        groove.set_echo(kDrums, kHatClosed, 40);
        run_clock(120.0f, 0);
        const Buffer out = channel(run(groove, 0.9), 0);
        t.above("an echo after 0.375 s", peak(slice(out, 17800, 19000)), 0.02);
    }

    // The music kept and brought back: steps, settings, movements, sends, swing, tempo.
    {
        Groove a, b;
        a.set_step(kBass, 6, 9, true);
        a.set_param(kDrums, kSnare, kFilter, 30);
        a.record_movement(kBass, 0, kLength, 5, 9);
        a.set_echo(kDrums, kClap, 7);
        a.set_reverb(kBass, 2, 4);
        a.set_swing(62);
        Song song;
        a.save_to(song, 133);
        b.clear_track(kDrums);
        int tempo = 0;
        t.check("a song loads", b.load_from(song, &tempo));
        t.check("with its steps", b.step(kBass, 6, 9) && b.step(kDrums, kKick, 0));
        t.check("its settings and movements", b.param(kDrums, kSnare, kFilter) == 30 && b.movement(kBass, 0, kLength, 5) == 9);
        t.check("its sends, swing and tempo", b.echo(kDrums, kClap) == 7 && b.reverb(kBass, 2) == 4 && b.swing() == 62 && tempo == 133);
        song.version = 99;
        t.check("another version is refused", !b.load_from(song, &tempo));
    }

    // The reverb: a hit's tail rings on long after the dry drum is over.
    {
        enaga::clock::stop();
        Groove dry, wet;
        dry.init();
        wet.init();
        wet.set_reverb(kDrums, kHatClosed, 80);         // (80: the hat at 24 kHz has less top to send)
        dry.hit(kDrums, kHatClosed, 127);
        wet.hit(kDrums, kHatClosed, 127);
        const Buffer d = channel(run(dry, 1.0), 0), w = channel(run(wet, 1.0), 0);
        t.above("the reverb's tail", rms(slice(w, 12000, 19200)), 20.0 * rms(slice(d, 12000, 19200)) + 5e-5);   // (the richer reverb: 2 dB less of a hat then, a snare 4 more)
    }

    // The swing moves the odd steps later: step 1 at 66 % of the pair instead of 50 %.
    {
        Groove groove;
        groove.init();
        for (int tr = 0; tr < kTrackCount; tr++) groove.clear_track(tr);
        groove.set_step(kDrums, kHatClosed, 1, true);
        groove.set_swing(66);
        run_clock(120.0f, 0);
        const Buffer out = channel(run(groove, 0.5), 0);
        // 120 BPM: a pair of 16ths is 12,000 frames; 66 % of it is about 7,920 (to the nearest tick, 7,875).
        // (a tick either way one time in four each: the human swing, 250 frames at 120)
        t.near("the swung step (frame)", double(first_above(out, 0.01)), 7875.0 + Limiter::kLook, 130 + 250);
    }

    // A note's DUREE to 4 bars (simon): what is kept and its quarters of a step, both ways; what songs kept already, the same.
    {
        bool both = true, old = true, full = true;
        for (int k : {int(kBass), int(kPad), int(kPiano), int(kVoice2), int(kVoice3)}) {
            for (int v = 1; v <= length_most(k); v++) both = both && note_code(k, note_quarters(k, v)) == v;
            for (int s = 1; s <= 64; s++) full = full && note_quarters(k, note_code(k, s * 4)) == s * 4;
            for (int v = 1; v <= 32; v++) {
                const int by = v <= 16 ? v : 16 + (v - 16) * 3;
                old = old && note_quarters(k, v) == (k == kBass ? by : k == kPad ? v * 4 : k == kPiano ? v * 2 : by * 4);
            }
        }
        t.check("DUREE: every length kept comes back", both);
        t.check("DUREE: every whole step to 64, on each instrument", full);
        t.check("DUREE: as songs kept it", old);
        for (int track : {int(kBass), int(kPad), int(kPiano), int(kVoice2), int(kVoice3)}) {
            Groove g;
            g.init();
            g.record_movement(track, 0, kLength, 0, note_code(track, 256));
            t.check("a note of 4 bars", g.step_span(track, 0, 0) == 64.0f);
        }
        double late[2];                                // the bass, 3 bars and a half on: a note of 4 bars is there, one of 3 is not
        for (int k = 0; k < 2; k++) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_length(kBass, 0, 64);
            g.set_step(kBass, 0, 0, true);
            g.record_movement(kBass, 0, kLength, 0, note_code(kBass, k ? 256 : 192));
            run_clock(240.0f, 0);
            const Buffer out = channel(run(g, 3.6), 0);
            late[k] = rms(slice(out, 160000, 168000));
        }
        t.below("a bass note of 3 bars is over where one of 4 still sounds", late[0], 0.1 * late[1]);
    }
    // The bass's note length: a quarter step against two steps, the same note on step 0 at 120 BPM.
    {
        double level[2];
        const int lengths[2] = {1, 8};
        for (int k = 0; k < 2; k++) {
            Groove groove;
            groove.init();
            for (int tr = 0; tr < kTrackCount; tr++) groove.clear_track(tr);
            groove.set_step(kBass, 0, 0, true);
            groove.record_movement(kBass, 0, kLength, 0, lengths[k]);   // (the note's own)
            run_clock(120.0f, 0);
            const Buffer out = channel(run(groove, 0.5), 0);
            level[k] = rms(slice(out, 4500, 5900));    // after a quarter step (1,500 frames), before the next step (from 4500: the master's
            // safety low cut delays the sub's lows a little, 15 ms at 33 Hz)
        }
        t.below("a short note is over before a long one", level[0], 0.3 * level[1]);
        {   // the song's DUREE: the long note made short, as the short one
            Groove groove;
            groove.init();
            for (int tr = 0; tr < kTrackCount; tr++) groove.clear_track(tr);
            groove.set_step(kBass, 0, 0, true);
            groove.record_movement(kBass, 0, kLength, 0, 8);
            groove.set_master(kMasterLength, -kLengthAddMax);
            run_clock(120.0f, 0);
            const Buffer out = channel(run(groove, 0.5), 0);
            t.below("the song's DUREE all the way down shortens every note", rms(slice(out, 4500, 5900)), 0.3 * level[1]);
        }
        Groove g;
        g.set_param(kBass, 5, kLength, 50);
        t.check("the length stays in range, for the whole bass", g.param(kBass, 0, kLength) == kLengthAddMax);
        {   // DUREE in steps, the track's and the song's added up: the same on every track (in its own units: kUnit a step)
            const float kUnit[kTrackCount] = {16.0f, 4.0f, 16.0f, 1.0f, 2.0f, 1.0f, 1.0f};
            bool as_written = true, more = true, least = true, sum = true;
            for (int tr = 0; tr < kTrackCount; tr++) {
                Groove n;
                n.init();
                const bool whole = n.kind(tr) == kDrums || n.kind(tr) == kVoice;
                n.set_param(tr, 0, kLength, 0);
                const float own = n.length_units(tr, 0, -1);
                as_written = as_written && n.master(kMasterLength) == 0 && own >= 1.0f;
                n.set_master(kMasterLength, 4);              // (+1 step)
                more = more && n.length_units(tr, 0, -1) == own + kUnit[tr];
                n.set_master(kMasterLength, whole ? 1 : 9);   // (+1/4, +3 steps), then one step off by the track's
                n.set_param(tr, 0, kLength, whole ? 2 : -4);
                sum = sum && n.length_units(tr, 0, -1) == own + kUnit[tr] * (whole ? 0.75f : 2.0f);
                n.set_master(kMasterLength, -kLengthAddMax);
                least = least && n.length_units(tr, 0, -1) == kUnit[tr] * (whole ? 0.0625f : 0.25f);
            }
            t.check("DUREE at 0: the notes as written", as_written);
            t.check("DUREE +1: a step more on every track", more);
            t.check("DUREE: the track's and the song's add up", sum);
            t.check("DUREE all the way down: a note is still heard", least);
            static Song song;
            Groove a, b;
            a.init(), b.init();
            for (int st = 0; st < 3; st++) a.record_master_movement(kMasterLength, st, st - 1), a.record_master_movement(kMasterTranspose, st, st - 1);
            a.record_master_movement(kMasterVerbSize, 3, 127);
            a.save_to(song, 120);
            int tempo = 0;
            bool kept = b.load_from(song, &tempo);
            for (int st = 0; st < 3; st++) kept = kept && b.master_movement(kMasterLength, st) == st - 1 && b.master_movement(kMasterTranspose, st) == st - 1;
            t.check("the song's movements kept, -1, 0 and 127 too", kept && b.master_movement(kMasterVerbSize, 3) == 127 &&
                    b.master_movement(kMasterVerbSize, 4) == kNoMovement);
            a.save_to(song, 120);                            // a version 35 song
            song.version = kSongVersionV35;
            for (auto &lane : song.more_master_movements) for (int8_t &m : lane) m = 0;
            song.more_master_movements[kMasterTranspose - kMasterCount][5] = 8;     // (7, + 1)
            song.more_master_movements[kMasterVerbSize - kMasterCount][5] = -128;   // (127, + 1)
            song.more_master[kMasterLength - kMasterCount] = 8, song.params[kBass][0][kLength] = 8;
            t.check("an older song: its notes as written, its movements kept", b.load_from(song, &tempo) && b.master(kMasterLength) == 0 &&
                    b.param(kBass, 0, kLength) == 0 && b.master_movement(kMasterTranspose, 5) == 7 && b.master_movement(kMasterVerbSize, 5) == 127);
        }
    }

    // A recorded movement: step 0 plays with the filter open although the setting is closed.
    {
        double bright[2];
        for (int k = 0; k < 2; k++) {
            Groove groove;
            groove.init();
            for (int tr = 0; tr < kTrackCount; tr++) groove.clear_track(tr);
            groove.set_step(kBass, 0, 0, true);
            groove.set_param(kBass, 0, kFilter, 0);
            groove.record_movement(kBass, 0, kLength, 0, 8);
            if (k == 1) groove.record_movement(kBass, 0, kFilter, 0, 100);
            run_clock(120.0f, 0);
            const Buffer out = channel(run(groove, 0.25), 0);
            Buffer diff(out.size() - 1);                 // the change from frame to frame: more when brighter
            for (size_t i = 0; i + 1 < out.size(); i++) diff[i] = out[i + 1] - out[i];
            bright[k] = rms(slice(diff, 3000, 11000)) / rms(slice(out, 3000, 11000));
        }
        t.above("the movement opens the filter", bright[1], 2.0 * bright[0]);
        Groove g;
        t.check("no movements at first", !g.has_movements(kBass, 0) && g.movement(kBass, 0, kFilter, 3) == kNoMovement);
        g.record_movement(kBass, 0, kLength, 3, 6);
        t.check("a movement is kept", g.has_movements(kBass, 0) && g.movement(kBass, 0, kLength, 3) == 6);
        g.clear_movements(kBass, 0);
        t.check("and cleared", !g.has_movements(kBass, 0));
    }

    // The bass's glide: a long note into the next one slides up to it; a short one jumps.
    {
        double during[2], after[2];
        const int lengths[2] = {3, 8};
        for (int k = 0; k < 2; k++) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_step(kBass, 0, 0, true);                // C2, then C3 on the next step
            g.set_step(kBass, 5, 1, true);
            for (int st : {0, 1}) g.record_movement(kBass, 0, kLength, st, lengths[k]);
            g.set_param(kBass, 0, kFilter, 0);
            run_clock(120.0f, 0);
            const Buffer out = channel(run(g, 0.4), 0);
            during[k] = frequency(slice(out, 6000 + 200, 6000 + 2400));
            after[k] = frequency(slice(out, 6000 + 7000, 6000 + 11000));
        }
        // With the filter closed, the octave-down sine is what crosses zero: C3's is 65.4 Hz.
        t.below("long notes glide: lower than the jump at first", during[1], 0.8 * during[0]);
        t.near("short notes get to C3", after[0], 65.4, 3);
        t.near("and so do long ones", after[1], 65.4, 3);
    }

    // Drums: a recorded pitch movement plays on its step only; the filter and the length shape the sound.
    {
        enaga::clock::stop();
        Groove plain, low, short_tom;
        for (Groove *g : {&plain, &low, &short_tom}) g->init();
        low.set_param(kDrums, kTomLow, kFilter, 0);
        short_tom.set_param(kDrums, kTomLow, kLength, -32);   // DUREE: a 16th of the sound
        for (Groove *g : {&plain, &low, &short_tom}) g->hit(kDrums, kTomLow, 127);
        const Buffer p = channel(run(plain, 0.6), 0), l = channel(run(low, 0.6), 0), s = channel(run(short_tom, 0.6), 0);
        t.below("the closed filter is quieter", rms(slice(l, 0, 4800)), 0.8 * rms(slice(p, 0, 4800)));
        t.below("the short one dies sooner", rms(slice(s, 9600, 19200)), 0.2 * rms(slice(p, 9600, 19200)));

        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_step(kDrums, kTomLow, 0, true);
        g.set_step(kDrums, kTomLow, 8, true);
        g.record_movement(kDrums, kTomLow, kPitch, 8, 12);   // step 9 an octave up
        t.check("the drum shows its movement", g.has_movements(kDrums, kTomLow) && !g.has_movements(kDrums, kKick));
        run_clock(120.0f, 0);
        const Buffer out = channel(run(g, 1.2), 0);
        const double first = frequency(slice(out, 4000, 9000)), second = frequency(slice(out, 48000 + 4000, 48000 + 9000));
        t.above("the moved step is an octave up", second, 1.8 * first);
    }

    // CLR twice: the whole track as new, the other tracks untouched.
    {
        Groove g;
        g.init();
        g.set_param(kDrums, kSnare, kPitch, 5);
        g.set_echo(kDrums, kSnare, 7);
        g.set_reverb(kDrums, kKick, 4);
        g.record_movement(kDrums, kSnare, kFilter, 3, 20);
        g.set_param(kBass, 0, kLength, 9);
        g.set_length(kDrums, kSnare, 5);
        g.set_steps_per_bar(kDrums, kKick, 12);
        g.set_sound(kDrums, 3, 30);
        g.set_sound(kVoice, 3, 30);                    // SPLIT's HASARD
        g.reset_track(kVoice);
        t.check("a track reset: its SON settings as new (HASARD)", g.sound(kVoice, 3) == kSoundStart[kVoice][3]);
        g.reset_track(kDrums);
        t.check("the drums' SON as new", g.sound(kDrums, 3) == kSoundStart[kDrums][3]);
        t.check("the drum lengths and steps per bar as new", g.length(kDrums, kSnare) == kSteps &&
                                                             g.length(kDrums, kKick) == kSteps &&
                                                             g.steps_per_bar(kDrums, kKick) == kSteps);
        bool empty = true;
        for (int r = 0; r < kRows; r++)
            for (int st = 0; st < kSteps; st++) empty = empty && !g.step(kDrums, r, st);
        t.check("no drum notes left", empty);
        t.check("the drum knobs as new", g.param(kDrums, kSnare, kPitch) == kParamStart[kDrums][kPitch] &&
                                             g.echo(kDrums, kSnare) == 0 && g.reverb(kDrums, kKick) == 0);
        t.check("no drum movements", !g.has_movements(kDrums, kSnare));
        t.check("the bass kept", g.param(kBass, 0, kLength) == 9 && g.step(kBass, 0, 0));
        g.set_sound(kBass, 1, 100);                    // GLISSE up, then another bass: as made again
        g.set_synth(kBass, 0, 6, 90);
        g.set_strip(kBass, Groove::kBassWidth, 80);
        g.set_param(kBass, 0, kLength, 11);
        g.reset_instrument(kBass);
        t.check("another instrument: its SYNTHESE as made", g.sound(kBass, 1) == kSoundStart[kBass][1] &&
                g.synth_get(kBass, 0, 6) == 0 && g.strip_get(kBass, Groove::kBassWidth) == 0);
        t.check("another instrument: the notes' DUREE kept", g.param(kBass, 0, kLength) == 11);
    }

    // The voice: slices cut where the sound starts; CHOP plays a slice, MELODY the whole sound at a note.
    {
        enaga::clock::stop();
        const uint32_t n = 48000 * 2;
        static float sound[n];
        const uint32_t onsets[4] = {96, 26400, 50400, 74400};   // trimmed: the first sound starts at once
        for (uint32_t i = 0; i < n; i++) sound[i] = 0.0f;
        for (int k = 0; k < 4; k++)
            for (uint32_t i = 0; i < 12000; i++)
                sound[onsets[k] + i] = 0.8f * std::exp(-float(i) / 3000.0f) *
                                       std::sin(6.2831853f * 220.0f * float(k + 1) * float(i) / 48000.0f);
        uint32_t starts[kRows];
        find_slices(sound, n, starts, kRows);
        int found = 0;
        for (int k = 0; k < 4; k++)
            for (int r = 0; r < kRows; r++)
                if (starts[r] + 480 >= onsets[k] && starts[r] <= onsets[k] + 480) { found++; break; }
        t.check("each sound start has a slice", found == 4);
        bool sorted = true;
        for (int r = 1; r < kRows; r++) sorted = sorted && starts[r] > starts[r - 1];
        t.check("eight slices in order", sorted);

        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        for (uint32_t i = 0; i < n; i++) g.voice_frames()[i] = sound[i];
        g.set_voice_length(n);
        g.set_slices(starts);
        g.set_param(kVoice, 0, kLength, -3);   // DUREE: a quarter of the slice
        int row = 0;
        for (int r = 0; r < kRows; r++) if (starts[r] + 480 >= onsets[1] && starts[r] <= onsets[1] + 480) row = r;
        g.hit(kVoice, row, 127);
        const Buffer chop = channel(run(g, 0.3), 0);
        t.near("CHOP plays its slice", frequency(slice(chop, 600, 2900)), 440.0, 15);   // (while it plays: DUREE ends it near 3000, the
        // safety low cut's last ripple after it, far down, would be counted)

        Groove m;
        m.init();
        for (int tr = 0; tr < kTrackCount; tr++) m.clear_track(tr);
        for (uint32_t i = 0; i < n; i++) m.voice_frames(1)[i] = sound[i];
        m.set_voice_length(n, 1);
        m.set_slices(starts, 1);
        m.hit(kVoice2, 7, 127);                        // KEY, row 7: 5 semitones up
        const Buffer mel = channel(run(m, 0.2), 0);
        t.near("MELODY plays the sound from its start, at its note", frequency(slice(mel, 2400, 6000)),
               220.0 * std::pow(2.0, kVoiceNotes[7] / 12.0), 12);
    }

    // Three voice tracks, each with its own recording: voice 3 plays its sound, voice 1 (empty) stays silent.
    {
        enaga::clock::stop();
        const uint32_t n = 48000;
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        const int v3 = voice_slot(kVoice3);
        for (uint32_t i = 0; i < n; i++) g.voice_frames(v3)[i] = float(0.5 * std::sin(2.0 * M_PI * 330.0 * i / 48000.0));
        uint32_t starts[kRows];
        find_slices(g.voice_frames(v3), n, starts, kRows);
        g.set_slices(starts, v3);
        g.set_voice_length(n, v3);
        t.check("the voices have their own sound and mode", g.voice_length(0) == 0 && g.voice_length(v3) == n &&
                                                            g.voice_mode(0) == kChop && g.voice_mode(1) == kMelody &&
                                                            g.voice_mode(v3) == kLoop);
        g.hit(kVoice, 5, 127);
        t.below("voice 1 has nothing to play", rms(channel(run(g, 0.2), 0)), 1e-4);
        g.hit(kVoice3, 5, 127);
        t.below("the LOOPER plays its loops, not the voice's sound", rms(channel(run(g, 0.2), 0)), 1e-4);
        g.release(kVoice3, 5);
        (void)run(g, 0.05);
        for (uint32_t i = 0; i < n; i++) g.loop_frames(5)[i] = float(0.5 * std::sin(2.0 * M_PI * 330.0 * i / 48000.0));
        g.set_loop_length(5, n);
        g.hit(kVoice3, 5, 127);                       // its loop 6, at its own pitch, while the pad is held
        const Buffer out = channel(run(g, 0.2), 0);
        t.near("voice 3 plays its own loop", frequency(slice(out, 2400, 6000)), 330.0, 12);
        g.release(kVoice3, 5);                        // let go: it stops
        (void)run(g, 0.1);
        t.below("the LOOPER's pad let go stops its loop", rms(channel(run(g, 0.2), 0)), 1e-4);
        g.hit(kVoice3, 2, 127);
        t.below("an empty loop plays nothing", rms(channel(run(g, 0.2), 0)), 1e-4);
        g.release(kVoice3, 2);
        {                                             // its own VOLUME, DEBUT, FIN: the other loops keep theirs
            Groove w;
            w.init();
            for (int tr = 0; tr < kTrackCount; tr++) w.clear_track(tr);
            for (int r : {1, 2}) {                    // a tone, then as long a silence
                for (uint32_t i = 0; i < n; i++) w.loop_frames(r)[i] = i < n / 2 ? float(0.5 * std::sin(2.0 * M_PI * 330.0 * i / 48000.0)) : 0.0f;
                w.set_loop_length(r, n);
            }
            w.set_param(kVoice3, 1, kDrumGain, 0);
            w.hit(kVoice3, 1, 127);
            t.below("LOOPER: VOLUME 0, silent", rms(channel(run(w, 0.2), 0)), 1e-4);
            t.check("LOOPER: the other loop keeps its VOLUME", w.param(kVoice3, 2, kDrumGain) == kDrumGainStart);
            w.release(kVoice3, 1);
            w.set_param(kVoice3, 2, kStart, 0);       // from the middle: the silence
            w.hit(kVoice3, 2, 127);
            t.below("LOOPER: DEBUT in the middle, from there", rms(channel(run(w, 0.2), 0)), 1e-4);
            w.release(kVoice3, 2);
            (void)run(w, 0.1);
            w.set_param(kVoice3, 2, kStart, -kFineMax);
            w.set_param(kVoice3, 2, kDrumPan, 64);    // its own HAUTEUR: a semitone up (a correction, +-4)
            w.hit(kVoice3, 2, 127);
            t.near("LOOPER: its own HAUTEUR", frequency(slice(channel(run(w, 0.2), 0), 2400, 7200)), 349.6, 6);
            w.release(kVoice3, 2);
            (void)run(w, 0.1);
            for (int far : {127, -127}) {             // and as far as it goes: two tones (330 Hz played)
                w.set_param(kVoice3, 2, kDrumPan, far);
                w.hit(kVoice3, 2, 127);
                t.near("LOOPER: its own HAUTEUR, two tones", frequency(slice(channel(run(w, 0.2), 0), 2400, 7200)), far > 0 ? 415.8 : 261.9, 6);
                w.release(kVoice3, 2);
                (void)run(w, 0.1);
            }
            w.set_param(kVoice3, 2, kDrumPan, 0);
            w.set_param(kVoice3, 2, kEnd, -64);       // a quarter: the tone only, round and round
            w.hit(kVoice3, 2, 127);
            t.above("LOOPER: FIN at a quarter, the tone goes on", rms(slice(channel(run(w, 1.5), 0), 48000, 72000)), 0.05);
            w.release(kVoice3, 2);
        }
        for (const float now : {120.0f, 90.0f, 150.0f, 133.0f}) {   // SUIT TEMPO: made at 120, a click a beat on a 330 Hz tone, 8 s
            static Groove w;
            w.init();
            for (int tr = 0; tr < kTrackCount; tr++) w.clear_track(tr);
            const uint32_t whole = 8 * 48000;
            for (uint32_t i = 0; i < whole; i++) w.loop_frames(1)[i] = float((i % 24000 < 4800 ? 0.5 : 0.0) * std::sin(2.0 * M_PI * 330.0 * i / 48000.0));
            w.set_loop_length(1, whole);
            w.set_loop_base(1, 120.0f);
            w.set_length(kVoice3, 64);
            w.set_step(kVoice3, 1, 0, true);
            w.record_movement(kVoice3, 1, kLength, 0, note_length_of(64));
            run_clock(now, 0);
            const double beat = 60.0 / double(now) * 48000.0;
            const Buffer on = channel(run(w, float(17.5 * beat / 48000.0)), 0);   // a round and the start of the next
            enaga::clock::stop();
            (void)run(w, 0.1);
            double worst = 0.0, first = 0.0, again = 0.0;
            for (int k = 1; k < 17; k++) {            // each beat's click starts where the song's beat is
                uint32_t at = uint32_t(k * beat - 2000.0);
                while (at < on.size() && std::fabs(on[at]) < 0.01f) at++;
                if (k == 1) first = double(at) - k * beat;
                (k < 16 ? worst : again) = std::fmax(k < 16 ? worst : again, std::fabs(double(at) - k * beat - first));   // (16: the next round, its note's)
            }
            std::printf("  loop made at 120, song at %.0f: %.1f Hz, beats off by %.2f ms at most, the next round by %.2f\n", double(now), frequency(slice(on, uint32_t(3 * beat) + 800, uint32_t(3 * beat) + 3600)), worst / 48.0, again / 48.0);
            t.near("LOOPER: SUIT TEMPO, as high as it is fast", frequency(slice(on, uint32_t(3 * beat) + 800, uint32_t(3 * beat) + 3600)), 330.0 * now / 120.0, 4);
            t.below("LOOPER: SUIT TEMPO, on the song's beats to its end", worst / 48.0, 0.3);
            t.below("LOOPER: SUIT TEMPO, its note again: within a block, as any note", again, GROOVE_TEST_BLOCK + 32.0);
        }
        for (const bool follows : {false, true}) {   // the tempo turned while it plays (120 to 150): the next beats where they fall, or its own speed
            static Groove w;
            w.init();
            for (int tr = 0; tr < kTrackCount; tr++) w.clear_track(tr);
            for (uint32_t i = 0; i < 8 * 48000; i++) w.loop_frames(1)[i] = float((i % 24000 < 4800 ? 0.5 : 0.0) * std::sin(2.0 * M_PI * 330.0 * i / 48000.0));
            w.set_loop_length(1, 8 * 48000);
            w.set_loop_base(1, follows ? 120.0f : 0.0f);
            w.set_length(kVoice3, 64);
            w.set_step(kVoice3, 1, 0, true);
            w.record_movement(kVoice3, 1, kLength, 0, note_length_of(64));
            run_clock(120.0f, 0);
            Buffer on = channel(run(w, 1.75), 0);      // 3 beats and a half
            const uint32_t turned = uint32_t(on.size());
            enaga::clock::set_tempo(150.0f);
            const Buffer then = channel(run(w, 1.0), 0);
            enaga::clock::stop();
            (void)run(w, 0.1);
            uint32_t at = 0;
            while (at < then.size() && std::fabs(then[at]) < 0.01f) at++;
            const double want = follows ? 9600.0 : 12000.0;   // half a beat, at 150 or at its own 120
            std::printf("  tempo turned at %u, SUIT TEMPO %s: the next click %.1f ms off\n", turned, follows ? "OUI" : "NON", (double(at) - want) / 48.0);
            t.near("LOOPER: the tempo turned while it plays", at, want, 480);
        }
        {                                             // its steps: each starts it again from its start; STOP ends it
            Groove w;
            w.init();
            for (int tr = 0; tr < kTrackCount; tr++) w.clear_track(tr);
            for (uint32_t i = 0; i < n; i++) w.loop_frames(1)[i] = i < 4800 ? float(0.5 * std::sin(2.0 * M_PI * 330.0 * i / 48000.0)) : 0.0f;
            w.set_loop_length(1, n);
            w.set_step(kVoice3, 1, 4, true);          // the second beat (0.5 s at 120)
            run_clock(120.0f, 0);
            const Buffer on = channel(run(w, 0.65), 0);
            t.below("LOOPER: nothing before its step", rms(slice(on, 0, 23000)), 1e-4);
            t.above("LOOPER: its step starts it", rms(slice(on, 24500, 28000)), 0.05);
            enaga::clock::stop();
            (void)run(w, 0.1);
            t.below("LOOPER: STOP ends it", rms(channel(run(w, 0.2), 0)), 1e-4);
            w.hit(kVoice3, 1, 127);                    // stopped: a pad, only while held
            (void)run(w, 0.05);
            t.check("LOOPER: a pad plays it at once", w.loop_playing(1));
            w.release(kVoice3, 1);
            (void)run(w, 0.2);
            t.check("LOOPER: let go, it ends", !w.loop_playing(1));
        }

        // ENVERS (knob C pushed, every voice): played from the end. A tone then a silence: the silence comes first.
        for (int track : {kVoice, kVoice2}) {
            Groove rv;
            rv.init();
            for (int tr = 0; tr < kTrackCount; tr++) rv.clear_track(tr);
            const int s = voice_slot(track);
            for (uint32_t i = 0; i < n; i++)
                rv.voice_frames(s)[i] = i < n / 4 ? float(0.5 * std::sin(2.0 * M_PI * 330.0 * i / 48000.0)) : 0.0f;
            uint32_t cuts[kRows] = {0, 6000, 12000, 18000, 24000, 30000, 36000, 42000};
            rv.set_slices(cuts, s);
            rv.set_voice_length(n, s);
            const int row = track == kVoice ? 0 : 5;  // SPLIT: the first slice, tone then quiet; KEY: its own pitch
            rv.set_param(track, row, kReverse, 1);   // that pad's own
            if (track == kVoice) {
                for (uint32_t i = 0; i < 6000; i++) rv.voice_frames(s)[i] = i < 3000 ? 0.5f * float(std::sin(2.0 * M_PI * 330.0 * i / 48000.0)) : 0.0f;
            }
            rv.hit(track, row, 127);
            const Buffer back = channel(run(rv, 1.0), 0);
            if (track == kVoice) {
                t.below("SPLIT ENVERS: the silence first", rms(slice(back, 0, 2400)), 1e-4);
                t.above("SPLIT ENVERS: then the tone", rms(slice(back, 3600, 5400)), 0.02);
            } else {
                t.below("KEY ENVERS: the silence first", rms(slice(back, 0, 24000)), 1e-4);
                t.above("KEY ENVERS: then the tone", rms(slice(back, 40000, 46000)), 0.05);
            }
        }
        {
            Groove rv;
            rv.init();
            for (int tr = 0; tr < kTrackCount; tr++) rv.clear_track(tr);
            const int s3 = voice_slot(kVoice3);
            for (uint32_t i = 0; i < n; i++)
                rv.voice_frames(s3)[i] = i < n / 4 ? float(0.5 * std::sin(2.0 * M_PI * 330.0 * i / 48000.0)) : 0.0f;
            (void)s3;
            for (uint32_t i = 0; i < n; i++)
                rv.loop_frames(5)[i] = i < n / 4 ? float(0.5 * std::sin(2.0 * M_PI * 330.0 * i / 48000.0)) : 0.0f;
            rv.set_loop_length(5, n);
            rv.set_param(kVoice3, 5, kReverse, 1);   // that loop's own
            rv.hit(kVoice3, 5, 127);
            const Buffer back = channel(run(rv, 1.0), 0);
            t.below("ENVERS: the silence first", rms(slice(back, 0, 24000)), 1e-4);
            t.above("ENVERS: then the tone", rms(slice(back, 40000, 46000)), 0.05);
        }

        // BOUCLE (KEY's SON B) and the LOOPER: a held note goes on past its sound's end until let go, then stops.
        for (int track : {kVoice2, kVoice3}) {
            Groove lp;
            lp.init();
            for (int tr = 0; tr < kTrackCount; tr++) lp.clear_track(tr);
            const int s = voice_slot(track);
            const uint32_t m = 24000;   // half a second
            float *data = track == kVoice3 ? lp.loop_frames(5) : lp.voice_frames(s);
            for (uint32_t i = 0; i < m; i++) data[i] = float(0.5 * std::sin(2.0 * M_PI * 330.0 * i / 48000.0));
            if (track == kVoice3) lp.set_loop_length(5, m);
            else lp.set_voice_length(m, s);
            if (track == kVoice2) lp.set_sound(kVoice2, 1, 6);
            lp.hit(track, 5, 127);
            const Buffer held = channel(run(lp, 1.5), 0);
            t.above(track == kVoice2 ? "BOUCLE: still sounding after its end" : "LOOPER: still going round",
                    rms(slice(held, 60000, 70000)), 0.05);
            lp.release(track, 5);
            (void)run(lp, 0.2);
            t.below(track == kVoice2 ? "BOUCLE: let go, it stops" : "LOOPER: let go, it stops",
                    rms(channel(run(lp, 0.2), 0)), 1e-4);
        }

        Song song;
        g.save_to(song, 100);
        Groove h;
        int tempo = 0;
        t.check("the song comes back", h.load_from(song, &tempo));
    }

    // A version 9 Song (five tracks) comes back, the new voices empty.
    {
        static SongV9 v9;
        v9 = SongV9{};
        v9.magic = kSongMagic;
        v9.version = 9;
        v9.tempo = 97;
        v9.voice_mode = kMelody;
        for (int tr = 0; tr < kFiveTracks; tr++)
            for (int r = 0; r < kRows; r++) {
                v9.lengths[tr][r] = v9.steps_per_bar[tr][r] = kSteps;
                for (int p = 0; p < kParamsV12; p++) {
                    v9.params[tr][r][p] = int8_t(kParamStartV25[tr][p]);
                    for (int st = 0; st < kMaxSteps; st++) v9.movements[tr][r][p][st] = int8_t(kNoMovement);
                }
            }
        v9.rows[kPiano][2][0] = 0x0101;
        v9.params[kPiano][0][kFx1] = 6;
        static Song song;
        Groove h;
        int tempo = 0;
        t.check("a version 9 song is read", upgrade(v9, song) && h.load_from(song, &tempo) && tempo == 97);
        t.check("its piano is kept", h.step(kPiano, 2, 8) && h.param(kPiano, 0, kFx1) == scale26(19));   // 6 of 10: 19 of 32
        bool empty = true;
        for (int r = 0; r < kRows; r++) empty = empty && !h.step(kVoice2, r, 0) && h.param(kVoice2, r, kLength) == 0;
        t.check("voice 2 starts empty", empty);
    }

    // Velocity: softer at 5 than at 10, on a step too; a version 2 Song comes back with full velocity.
    {
        enaga::clock::stop();
        Groove loud, soft;
        for (Groove *g : {&loud, &soft}) g->init();
        soft.set_param(kDrums, kSnare, kVelocity, 64);
        for (Groove *g : {&loud, &soft}) g->hit(kDrums, kSnare, 127);
        const double l = rms(slice(channel(run(loud, 0.2), 0), 0, 4800));
        const double s5 = rms(slice(channel(run(soft, 0.2), 0), 0, 4800));
        t.near("velocity 64 is half as loud", s5 / l, 0.5, 0.08);

        Groove g;
        g.init();
        g.record_movement(kBass, 0, kVelocity, 3, 2);
        t.check("velocity movements are kept", g.movement(kBass, 0, kVelocity, 3) == 2 && g.param(kBass, 0, kVelocity) == kAmountMax);

        static SongV2 old;
        old = SongV2{};
        old.magic = kSongMagic;
        old.version = 2;
        old.params[kBass][0][kPitch] = 5;
        for (int tr = 0; tr < kOldTracks; tr++)
            for (int r = 0; r < kRows; r++)
                for (int p = 0; p < 3; p++)
                    for (int st = 0; st < kSteps; st++) old.movements[tr][r][p][st] = int8_t(kNoMovement);
        old.movements[kBass][0][kPitch][2] = 7;
        old.tempo = 110;
        Song song;
        int tempo = 0;
        Groove h;
        h.init();
        t.check("a version 2 song is read", upgrade(old, song) && h.load_from(song, &tempo) && tempo == 110);
        t.check("with its pitch and movements", h.param(kBass, 0, kPitch) == 5 && h.movement(kBass, 0, kPitch, 2) == 2 && h.step_value(kBass, 0, kPitch, 2) == 7);   // (a note's pitch over HAUTEUR)
        t.check("and full velocity", h.param(kBass, 0, kVelocity) == kAmountMax && h.movement(kBass, 0, kVelocity, 2) == kNoMovement);
    }

    // A version 19 song: read, each voice pad gets the track's ENVERS, and plays all of its piece (DEBUT 0, FIN 32).
    {
        static SongV19 old;
        __builtin_memset(&old, 0, sizeof old);
        old.magic = kSongMagic;
        old.version = 19;
        old.tempo = 100;
        old.params[kVoice3][0][kReverse] = 1;
        old.params[kVoice3][0][kDrumGain] = 26;
        old.rows[kVoice3][3][0] = 1;
        static Song song;
        Groove h;
        int tempo = 0;
        t.check("a version 19 song is read", upgrade(old, song) && h.load_from(song, &tempo) && tempo == 100);
        t.check("its loops each have ENVERS, DEBUT and FIN at the ends", h.param(kVoice3, 3, kReverse) == 1 &&
                h.param(kVoice3, 3, kStart) == -kFineMax && h.param(kVoice3, 3, kEnd) == kFineMax && h.step(kVoice3, 3, 0));
    }

    // The free tracks: TRK 4 (the pad's slot) as a bass, plays a bass note; two basses at once; kept in the song.
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_kind(kPad, kBass);
        t.check("a free track takes another engine", g.kind(kPad) == kBass && g.kind(kBass) == kBass &&
                g.param(kPad, 0, kLength) == kParamStart[kBass][kLength]);
        g.hit(kPad, 5, 70);
        const Buffer one = channel(run(g, 0.4), 0);
        t.above("TRK 4 as a bass sounds", rms(slice(one, 2400, 9600)), 0.01);
        const double f = pitch(slice(one, 4800, 12000));
        t.near("at the bass's note (or its octave down)", f < 98 ? 2 * f : f, 130.8, 130.8 * 0.03);
        g.hit(kBass, 3, 70);   // (a little up: the master cuts below 60 Hz)
        const Buffer two = channel(run(g, 0.3), 0);
        t.above("and the bass with it: both", rms(slice(two, 2400, 9600)), rms(slice(one, 2400, 9600)) * 1.02);
        g.release(kPad, 5);
        g.release(kBass, 3);
        (void)run(g, 1.0);
        t.below("both stop once let go", rms(channel(run(g, 0.2), 0)), 1e-4);
        g.set_drum(0, kKitTechno, kSnare);              // pad 1: TECHNO's snare
        static Song song;
        g.save_to(song, 100);
        Groove h;
        h.init();
        int tempo = 0;
        t.check("the engines and own drums are kept in the song", h.load_from(song, &tempo) && h.kind(kPad) == kBass &&
                h.kind(kPiano) == kPiano && h.drum_kit(0) == kKitTechno && h.drum_sound(0) == kSnare && h.drum_sound(1) == 1);
        h.hit(kDrums, 0, 110);
        t.above("pad 1 plays its own drum", rms(channel(run(h, 0.2), 0)), 0.005);
        h.set_instrument(kDrums, kKitBip);
        t.check("a whole kit chosen: the 8 pads its own again", h.drum_kit(0) == kKitBip && h.drum_sound(0) == 0);
        // SON's second block: kept in the song, each changes the bass, none blows up; voices have none.
        h.set_tone(kBass, kToneDrive, 20);
        h.set_tone(kPiano, kToneRadio, 9);
        h.record_tone(kDrums, kToneCrush, 5, 30);
        h.save_to(song, 100);
        Groove k;
        k.init();
        t.check("SON's 4 below are kept in the song", k.load_from(song, &tempo) && k.tone(kBass, kToneDrive) == 20 &&
                k.tone(kPiano, kToneRadio) == 9 && k.tone(kDrums, kToneComp) == 0 && k.tone(kVoice, kToneComp) == 0);
        t.check("and their movements on the steps", k.tone_movement(kDrums, kToneCrush, 5) == 30 &&
                k.tone_movement(kDrums, kToneCrush, 4) == kNoMovement && k.tone_movement(kBass, kToneDrive, 5) == kNoMovement);
        {   // a song kept in version 20: the same, nothing moving
            static SongV20 old;
            __builtin_memcpy(&old, &song, sizeof old);
            old.version = 20;
            static Song up;
            Groove u;
            u.init();
            t.check("a version 20 song upgrades", upgrade(old, up) && u.load_from(up, &tempo) && u.kind(kPad) == kBass &&
                    u.tone(kBass, kToneDrive) == scale26(20) && u.tone_movement(kDrums, kToneCrush, 5) == kNoMovement &&
                    u.tone_movement(kPiano, kToneRadio, 63) == kNoMovement);
        }
        Groove plain;
        plain.init();
        plain.hit(kBass, 0, 110);
        const Buffer dry = channel(run(plain, 0.3), 0);
        for (int q = 0; q < kToneSettings + 1; q++) {   // (RADIO: LOFI's second half now, PISTE D3)
            Groove w;
            w.init();
            if (q == kToneRadio) continue;
            if (q == kToneSettings) w.set_strip(kBass, Groove::kLofi, 110);
            else w.set_tone(kBass, q, 32);
            w.hit(kBass, 0, 110);
            const Buffer wet = channel(run(w, 0.3), 0);
            double diff = 0.0;
            bool fine = true;
            for (size_t i = 0; i < wet.size(); i++) diff += std::abs(wet[i] - dry[i]), fine = fine && wet[i] == wet[i];
            char name[48];
            std::snprintf(name, sizeof name, "SON below %d at full changes the bass", q);
            t.check(name, fine && diff > 1.0 && peak(wet) < 1.0);
        }
    }

    // Every setting records on the steps: an echo movement sends that step's hit to the echo, not the others.
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_step(kDrums, kHatClosed, 0, true);
        g.set_step(kDrums, kHatClosed, 8, true);
        g.record_movement(kDrums, kHatClosed, kEcho, 8, 40);   // step 9 only into the echo
        run_clock(120.0f, 0);
        const Buffer out = channel(run(g, 1.6), 0);
        t.below("no echo after step 1", peak(slice(out, 17800, 19000)), 0.01);
        t.above("an echo after step 9", peak(slice(out, 48000 + 17800, 48000 + 19000)), 0.02);
        for (int p = 0; p < kParamCount; p++) g.record_movement(kBass, 0, p, 5, kParamMin[p]);
        bool all = true;
        for (int p = 0; p < kParamCount; p++) all = all && g.movement(kBass, 0, p, 5) == (p == kLength ? 1 : kParamMin[p]);   // (a note lasts 1 at least)
        t.check("each setting takes movements", all && kParamCount == 15);

        static SongV3 v3;
        v3 = SongV3{};
        v3.magic = kSongMagic;
        v3.version = 3;
        for (int tr = 0; tr < kOldTracks; tr++)
            for (int r = 0; r < kRows; r++)
                for (int p = 0; p < 4; p++)
                    for (int st = 0; st < kSteps; st++) v3.movements[tr][r][p][st] = int8_t(kNoMovement);
        v3.params[kDrums][kSnare][kVelocity] = 4;
        v3.echo[kDrums][kSnare] = 6;
        v3.reverb[kBass][3] = 5;
        v3.tempo = 100;
        Song song;
        int tempo = 0;
        Groove h;
        h.init();
        t.check("a version 3 song is read", upgrade(v3, song) && h.load_from(song, &tempo));
        t.check("with its velocity and sends", h.param(kDrums, kSnare, kVelocity) == scale26(13) && h.echo(kDrums, kSnare) == scale26(19) &&
                                                   h.reverb(kBass, 0) == scale26(16));   // 0-10 then, 0-32 now
    }

    // Longer patterns: doubling copies the steps and movements; a short track goes round on its own.
    {
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_step(kDrums, kSnare, 4, true);
        g.record_movement(kDrums, kSnare, kPitch, 4, 3);
        t.check("doubled to 2 bars", g.duplicate(kDrums) && g.length(kDrums) == 32);
        t.check("the copy has the step and its movement", g.step(kDrums, kSnare, 20) && g.movement(kDrums, kSnare, kPitch, 20) == 3);
        t.check("then 4 bars, then no more", g.duplicate(kDrums) && g.length(kDrums) == 64 && !g.duplicate(kDrums));
        t.check("a step in bar 4", (g.set_step(kDrums, kKick, 60, true), g.step(kDrums, kKick, 60)) && !g.step(kDrums, kKick, 44));
        t.check("the bass still 1 bar", g.length(kBass) == 16);
        g.set_count(kDrums, kTomLow, 1, 5);
        t.check("one drum shorter in bar 2", g.count(kDrums, kTomLow, 1) == 5 && g.count(kDrums, kTomLow, 0) == 16 &&
                                             g.count(kDrums, kSnare, 1) == 16 && g.length(kDrums) == 64);
        g.set_count(kBass, 3, 0, 7);
        t.check("each note its own", g.count(kBass, 3, 0) == 7 && g.count(kBass, 6, 0) == 16);
        g.set_stretch(kBass, 3, 0, 4);
        t.check("stretched: its count at most as much", g.stretch(kBass, 3, 0) == 4 && g.count(kBass, 3, 0) == 4);
        g.set_master(kMasterArp, 20);
        g.set_master(kMasterLength, 8);
        g.record_master_movement(kMasterLength, 3, 20);
        {
            static Song kept;
            g.save_to(kept, 120);
            Groove k;
            k.init();
            t.check("a fresh song: the song's DUREE as written", k.master(kMasterLength) == 0 && k.master(kMasterArp) == 0);
            t.check("counts, stretches, the song's ARPEGE and DUREE kept in the song",
                    k.load_from(kept, nullptr) && k.count(kDrums, kTomLow, 1) == 5 && k.stretch(kBass, 3, 0) == 4 &&
                        k.master(kMasterArp) == 20 && k.master(kMasterLength) == 8 &&
                        k.master_movement(kMasterLength, 3) == 20 && k.master_movement(kMasterLength, 4) == kNoMovement);
        }
        g.reset_track(kBass);
        t.check("all cleared: 16 again", g.count(kBass, 3, 0) == 16 && g.stretch(kBass, 3, 0) == 16);

        enaga::clock::stop();
        Groove five;
        five.init();
        for (int tr = 0; tr < kTrackCount; tr++) five.clear_track(tr);
        five.set_count(kDrums, kHatClosed, 0, 5);         // the hat alone: 5 steps, again from each bar
        five.set_step(kDrums, kHatClosed, 0, true);
        five.set_step(kDrums, kKick, 15, true);          // the kick, 16 long, silent in this second
        run_clock(120.0f, 0);
        const Buffer out = channel(run(five, 1.05), 0);   // 8 steps of 0.125 s: hits at steps 0 and 5
        const std::vector<long> hits = onsets(out, 0.02f, 6000);
        if (!t.check("a 5-step track plays every 5 steps", hits.size() == 2))
            std::printf("  hits: %d\n", int(hits.size()));
        else
            t.near("the second at step 5", double(hits[1]) / 48000.0, 0.625, 0.01);
        {                                             // and it goes on round over the bar: step 20, not 16
            (void)run(five, 1.6);                         // to step 21: 0 5 10 15 20 (not 16 and 21 as from each bar)
            if (!t.check("a 5-step row slides over the bar (polymetry)", five.fired(kDrums, kHatClosed) == 5))
                std::printf("  hat hits: %d\n", int(five.fired(kDrums, kHatClosed)));
        }

        {                                             // the drums, 32 a bar: two pages of 16 played in the one bar
            enaga::clock::stop();
            Groove fast;
            fast.init();
            for (int tr = 0; tr < kTrackCount; tr++) fast.clear_track(tr);
            fast.set_stretch(kDrums, kHatClosed, 0, 32);
            fast.set_step(kDrums, kHatClosed, step_id(0, 0, 0), true);
            fast.set_step(kDrums, kHatClosed, step_id(0, 1, 0), true);
            run_clock(120.0f, 0);
            (void)run(fast, 1.9);                         // a bar of 2 s at 120: the two pages' first steps at 0 and at 1 s
            if (!t.check("ETIRE 32: two pages in a bar", fast.stretch(kDrums, kHatClosed, 0) == 32 && fast.fired(kDrums, kHatClosed) == 2))
                std::printf("  hat hits: %d\n", int(fast.fired(kDrums, kHatClosed)));
        }

        {                                             // 64 a bar: the fourth page's first step at 1.5 s, every bar
            enaga::clock::stop();
            Groove big;
            big.init();
            for (int tr = 0; tr < kTrackCount; tr++) big.clear_track(tr);
            big.set_stretch(kDrums, kHatClosed, 0, 64);
            big.set_step(kDrums, kHatClosed, step_id(0, 3, 0), true);
            run_clock(120.0f, 0);
            (void)run(big, 3.9);
            t.check("ETIRE 64: four pages in one bar", big.fired(kDrums, kHatClosed) == 2);
        }

        {                                             // a bar stretched doesn't slow the next one: bar 2 starts at 2 s
            enaga::clock::stop();
            Groove two;
            two.init();
            for (int tr = 0; tr < kTrackCount; tr++) two.clear_track(tr);
            two.set_length(kDrums, kHatClosed, 32);
            two.set_stretch(kDrums, kHatClosed, 0, 32);
            two.set_step(kDrums, kHatClosed, step_id(0, 1, 0), true);
            two.set_step(kDrums, kHatClosed, step_id(1, 0, 0), true);
            run_clock(120.0f, 0);
            (void)run(two, 1.9);
            const int before = two.fired(kDrums, kHatClosed);
            (void)run(two, 0.3);
            t.check("ETIRE 32: the next bar plays on time", before == 1 && two.fired(kDrums, kHatClosed) == 2);
        }

        {                                             // the extra pages' settings are kept apart and come back
            Groove g;
            g.init();
            g.set_stretch(kDrums, kKick, 0, 40);
            g.set_step(kDrums, kKick, step_id(0, 2, 3), true);
            g.record_movement(kDrums, kKick, kRoll, step_id(0, 2, 3), 80);
            g.ext_flush();
            Groove h;
            h.init();
            for (uint32_t i = 0; i < g.ext_file_bytes(); i++) h.ext_memory()[i] = g.ext_memory()[i];
            t.check("drums extra pages: kept in a file and back", h.ext_adopt() && h.step(kDrums, kKick, step_id(0, 2, 3)) &&
                                                                  h.movement(kDrums, kKick, kRoll, step_id(0, 2, 3)) == 80 &&
                                                                  !h.step(kDrums, kKick, step_id(0, 1, 3)));
        }

        static SongV4 v4;
        v4 = SongV4{};
        v4.magic = kSongMagic;
        v4.version = 4;
        for (int tr = 0; tr < kOldTracks; tr++)
            for (int r = 0; r < kRows; r++)
                for (int p = 0; p < kOldParams; p++)
                    for (int st = 0; st < kSteps; st++) v4.movements[tr][r][p][st] = int8_t(kNoMovement);
        v4.rows[kBass][2] = 1u << 7;
        v4.movements[kBass][0][kEcho][7] = 9;
        v4.tempo = 90;
        static Song song;
        int tempo = 0;
        Groove h;
        h.init();
        t.check("a version 4 song is read", upgrade(v4, song) && h.load_from(song, &tempo) && tempo == 90);
        t.check("one bar, its notes and movements", h.length(kBass) == 16 && h.step(kBass, 2, 7) &&
                                                       h.movement(kBass, 0, kEcho, 7) == scale26(29) &&
                                                       h.movement(kBass, 0, kEcho, 23) == kNoMovement);
    }

    // Steps per bar: a row in 12 plays triplets, on its own grid; its length follows (a bar: 12).
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_stretch(kDrums, kHatClosed, 0, 12);
        t.check("12 per bar, 12 long", g.stretch(kDrums, kHatClosed, 0) == 12 && g.count(kDrums, kHatClosed, 0) == 12 &&
                                           g.stretch(kDrums, kKick, 0) == 16);
        g.set_step(kDrums, kHatClosed, 1, true);   // the second triplet eighth: a sixth of a beat... 2 s / 12 at 120
        g.set_step(kDrums, kHatClosed, 3, true);   // the second beat
        run_clock(120.0f, 0);
        const Buffer out = channel(run(g, 1.0), 0);
        const std::vector<long> hits = onsets(out, 0.02f, 3000);
        if (t.check("two triplet hits", hits.size() == 2)) {
            t.near("the first at 1/12 bar", double(hits[0]) / 48000.0, 2.0 / 12.0, 0.004);
            t.near("the second on beat 2", double(hits[1]) / 48000.0, 0.5, 0.004);
        }
        g.set_stretch(kBass, 4, 0, 6);
        t.check("a bass note its own", g.stretch(kBass, 4, 0) == 6 && g.stretch(kBass, 0, 0) == 16);

        Song &song = *new Song;
        g.save_to(song, 120);
        Groove h;
        h.init();
        t.check("kept in the song", h.load_from(song, nullptr) && h.stretch(kDrums, kHatClosed, 0) == 12 &&
                                        h.count(kDrums, kHatClosed, 0) == 12 && h.stretch(kBass, 4, 0) == 6 && h.stretch(kBass, 0, 0) == 16);
        delete &song;
    }

    // The pad and the piano: a chord on a step, all its notes; the pad rises slowly and holds for its length; the
    // piano strikes at once and rings down. A version 7 song comes back with them empty.
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        for (int r : {0, 1, 3}) g.set_step(kPad, r, 0, true);   // C, E flat, G
        t.check("a chord on one step", g.step(kPad, 0, 0) && g.step(kPad, 1, 0) && g.step(kPad, 3, 0));
        run_clock(120.0f, 0);
        const Buffer pad = channel(run(g, 2.0), 0);
        t.below("the pad rises slowly", rms(slice(pad, 0, 2400)), 0.5 * rms(slice(pad, 24000, 36000)));
        t.above("and holds", rms(slice(pad, 24000, 36000)), 0.02);
        t.below("then fades after its 8 steps", rms(slice(pad, 90000, 96000)), 0.35 * rms(slice(pad, 24000, 36000)));   // (the held chord a little limited)

        enaga::clock::stop();
        Groove p;
        p.init();
        for (int tr = 0; tr < kTrackCount; tr++) p.clear_track(tr);
        p.set_instrument(kPiano, kPianoRhodes);                   // (the acoustic piano's partials are stretched)
        p.hit(kPiano, 5, 120);                                    // C5 (MIDI 72), held
        const Buffer piano = channel(run(p, 2.0), 0);
        t.check("the piano strikes at once", first_above(piano, 0.01) < 200);
        t.near("at its note", frequency(slice(piano, 48000, 72000)), 523.3, 6);   // once the bark has gone
        t.below("and rings down", rms(slice(piano, 72000, 96000)), 0.5 * rms(slice(piano, 2400, 12000)));
        p.release(kPiano, 5);
        const Buffer gone = channel(run(p, 0.5), 0);
        t.below("let go, it stops", rms(slice(gone, 12000, 24000)), 0.001);

        static SongV7 v7;
        v7 = SongV7{};
        v7.magic = kSongMagic;
        v7.version = 7;
        for (int tr = 0; tr < kOldTracks; tr++)
            for (int r = 0; r < kRows; r++) {
                v7.lengths[tr][r] = 16;
                v7.steps_per_bar[tr][r] = tr == kDrums && r == kHatClosed ? 12 : 16;
                for (int q = 0; q < kOldParams; q++)
                    for (int st = 0; st < kMaxSteps; st++) v7.movements[tr][r][q][st] = int8_t(kNoMovement);
            }
        v7.rows[kVoice][2][0] = 1u << 4;
        v7.tempo = 111;
        Song &song = *new Song;
        int tempo = 0;
        Groove h;
        h.init();
        t.check("a version 7 song is read", upgrade(v7, song) && h.load_from(song, &tempo) && tempo == 111);
        t.check("with its voice and triplets", h.step(kVoice, 2, 4) && h.stretch(kDrums, kHatClosed, 0) == 12);
        t.check("the pad and piano empty, as new", !h.step(kPad, 0, 0) && h.param(kPad, 0, kLength) == 0);
        delete &song;
    }

    // KEY's grains: GRAIN stretches a short note into a longer texture; at 0 it plays as it was.
    {
        enaga::clock::stop();
        const uint32_t n = 24000;
        static float tone[n];
        for (uint32_t i = 0; i < n; i++) tone[i] = 0.5f * std::sin(6.2831853f * 330.0f * float(i) / 48000.0f);
        uint32_t starts[kRows];
        for (int r = 0; r < kRows; r++) starts[r] = uint32_t(r) * (n / kRows);   // 62.5 ms slices
        Groove plain, grainy;
        for (Groove *g : {&plain, &grainy}) {
            g->init();
            for (int tr = 0; tr < kTrackCount; tr++) g->clear_track(tr);
            for (uint32_t i = 0; i < n; i++) g->voice_frames(1)[i] = tone[i];
            g->set_voice_length(n, 1);
            g->set_slices(starts, 1);
            g->set_param(kVoice2, 0, kLength, -13);       // DUREE: 7 steps off, 1 of 8 left: 0.1 s
        }
        grainy.set_param(kVoice2, 0, kFx1, 10);
        grainy.set_param(kVoice2, 0, kFx2, 3);
        plain.set_sound(kVoice2, 1, 0);               // RELACHE 0: over at once
        plain.hit(kVoice2, 5, 127);
        grainy.hit(kVoice2, 5, 127);
        const Buffer p0 = channel(run(plain, 0.1), 0);
        plain.release(kVoice2, 5);
        (void)p0;
        const Buffer p = channel(run(plain, 0.4), 0), g = channel(run(grainy, 0.5), 0);
        t.below("the plain note, let go, is over by 0.12 s", rms(slice(p, 1200, 4800)), 0.001);
        t.above("the grains still sound at 0.3 s", rms(slice(g, 12000, 16800)), 0.05);
        t.near("near the slice's pitch", frequency(slice(g, 4800, 14400)), 330.0, 25.0);
    }

    // GRAVE and AIGU: a kick louder with GRAVE up, a hi-hat softer with AIGU down.
    {
        enaga::clock::stop();
        Groove flat, eq;
        for (Groove *g : {&flat, &eq}) g->init();
        eq.set_mix(kDrums, kMixLow, 12);
        for (Groove *g : {&flat, &eq}) g->hit(kDrums, kKick, 127);
        const double f = rms(slice(channel(run(flat, 0.3), 0), 0, 9600)), e = rms(slice(channel(run(eq, 0.3), 0), 0, 9600));
        t.above("GRAVE +12: the kick louder", e / f, 1.6);
        Groove dull;
        dull.init();
        dull.set_mix(kDrums, kMixHigh, -12);
        Groove bright;
        bright.init();
        // (a hit before: AIGU glides in, a job at a time, only while the drums sound)
        for (Groove *g : {&dull, &bright}) g->hit(kDrums, kHatClosed, 127), run(*g, 0.5), g->hit(kDrums, kHatClosed, 127);
        const double d = rms(slice(channel(run(dull, 0.2), 0), 0, 4800)), b = rms(slice(channel(run(bright, 0.2), 0), 0, 4800));
        t.below("AIGU -12: the hi-hat softer", d / b, 0.6);
        t.check("GRAVE stays within 12 dB", (eq.set_mix(kDrums, kMixLow, 40), eq.mix(kDrums, kMixLow) == 12));
    }

    // The metronome: the song empty, a soft tick on each beat; none once there is a note.
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        t.check("an empty song is empty", g.empty());
        g.set_metronome(true);
        run_clock(120.0f, 0);
        const Buffer ticks = channel(run(g, 1.0), 0);
        t.above("the metronome ticks", rms(ticks), 0.002);
        t.below("softly", rms(ticks), 0.03);
        // MODE SIMPLE (simon): the clock at half the tempo said, a beat 2 STEPs: as many ticks as in the whole app, the bar's higher.
        const auto count = [](float tempo, int beat, int *high) {
            enaga::clock::stop();
            Groove m;
            m.init();
            for (int tr = 0; tr < kTrackCount; tr++) m.clear_track(tr);
            m.set_metronome(true, beat);
            run_clock(tempo, 0);
            const Buffer x = channel(run(m, 3.9), 0);
            int found = 0;
            *high = 0;
            for (size_t i = 0; i + 720 < x.size(); i++) {
                if (x[i] < 0.0005 && x[i] > -0.0005) continue;
                int turns = 0;
                for (size_t k = i + 1; k < i + 480; k++) turns += (x[k] >= 0.0) != (x[k - 1] >= 0.0);
                found++, *high += turns > 34;                  // (10 ms: 40 turns at 2000 Hz, 28 at 1400)
                i += 4800;
            }
            return found;
        };
        int whole = 0, simple = 0;
        t.check("120: 8 beats in 2 bars", count(120.0f, 4, &whole) == 8 && whole == 2);
        t.check("the clock at 60, 2 STEPs a beat: the same", count(60.0f, 2, &simple) == 8 && simple == 2);
        g.set_step(kDrums, kKick, 0, true);
        t.check("a note: not empty", !g.empty());
        enaga::clock::stop();
    }

    // The tracks' effects: ROULE plays a drum again within its step; ARPEGE spreads a chord; CRUNCH and GRAS
    // change the sound.
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        (void)g;
        {                                             // ENVELOPPE (the drums' kFx2): the low-pass closes as a hit dies
            auto edge = [](int amount) {
                enaga::clock::stop();
                Groove e;
                e.init();
                for (int tr = 0; tr < kTrackCount; tr++) e.clear_track(tr);
                e.set_param(kDrums, kSnare, kFx2, amount);
                e.hit(kDrums, kSnare, 127);
                const Buffer o = channel(run(e, 0.3), 0);
                double d = 0.0, a = 0.0;            // roughness against level, after the first 60 ms
                for (size_t i = 2880; i + 2 < o.size(); i++) d += std::fabs(o[i + 2] - 2.0 * o[i + 1] + o[i]), a += std::fabs(o[i + 1]);
                return a > 0.0 ? d / a : 0.0;
            };
            // (half way: the drums at 24 kHz have less top for it to take away at a quarter)
            t.check("ENVELOPPE: the hit darker as it goes", edge(64) < 0.7 * edge(0));
        }

        enaga::clock::stop();
        Groove a;
        a.init();
        for (int tr = 0; tr < kTrackCount; tr++) a.clear_track(tr);
        for (int r : {0, 3}) a.set_step(kPiano, r, 0, true);
        a.set_param(kPiano, 0, kFx2, 1);                     // ARPEGE HAUT
        for (int r : {0, 3}) a.record_movement(kPiano, r, kLength, 0, 16);   // each note held 8 steps (piano: half steps), 2 s at 60 BPM
        t.check("a chord's notes: each its own DUREE and FORCE (version 31)", [&] {
            a.record_movement(kPiano, 3, kVelocity, 0, 40);
            const bool own = a.movement(kPiano, 0, kVelocity, 0) == kNoMovement && a.movement(kPiano, 3, kVelocity, 0) == 40;
            a.clear_movements(kPiano, 3, kVelocity);
            return own;
        }());
        a.set_strip(kPiano, Groove::kArpSpeed, 84);          // RYTHME ARP: half a step apart
        run_clock(60.0f, 0);
        (void)channel(run(a, 0.08), 0);
        t.check("ARPEGE: the low note at once, the high one not yet", a.fired(kPiano, 0) == 1 && a.fired(kPiano, 3) == 0);
        (void)channel(run(a, 0.1), 0);
        t.check("then the high one", a.fired(kPiano, 3) == 1);
        (void)channel(run(a, 0.5), 0);
        if (!t.check("ARPEGE: round and round while held", a.fired(kPiano, 0) >= 2 && a.fired(kPiano, 3) >= 2))
            std::printf("  fired %d %d\n", int(a.fired(kPiano, 0)), int(a.fired(kPiano, 3)));

        // MUET (simon): the sequencer only. A pad held on a muted arpeggio track goes round, a step never joins it.
        {
            enaga::clock::stop();
            static Groove m;
            m.init();
            for (int tr = 0; tr < kTrackCount; tr++) m.clear_track(tr);
            for (int st = 0; st < 16; st += 2) m.set_step(kPiano, 5, st, true);
            m.set_param(kPiano, 0, kFx2, 1);
            m.set_strip(kPiano, Groove::kArpSpeed, 84);
            m.set_muted(kPiano, true);
            run_clock(60.0f, 0);
            m.hit(kPiano, 0, 100);
            (void)channel(run(m, 1.0), 0);
            if (!t.check("MUET: a pad's arpeggio goes on over the muted steps", m.fired(kPiano, 0) >= 3 && m.fired(kPiano, 5) == 0))
                std::printf("  fired %d %d\n", int(m.fired(kPiano, 0)), int(m.fired(kPiano, 5)));
            enaga::clock::stop();
        }
        // Every note on joins the round: one on step 0 held long, another on step 2: both go round after (simon:
        // some were left out, the second step's notes reset the round).
        {
            enaga::clock::stop();
            Groove b;
            b.init();
            for (int tr = 0; tr < kTrackCount; tr++) b.clear_track(tr);
            b.set_step(kPiano, 0, 0, true);
            b.set_step(kPiano, 3, 2, true);
            b.set_param(kPiano, 0, kFx2, 1);                 // ARPEGE HAUT
            b.record_movement(kPiano, 0, kLength, 0, 16);   // each held 8 steps (on its own line)
            b.record_movement(kPiano, 3, kLength, 2, 16);
            b.set_strip(kPiano, Groove::kArpSpeed, 84);
            run_clock(60.0f, 0);
            (void)channel(run(b, 0.6), 0);                   // past step 2 (0.25 s a step at 60 BPM)
            const uint32_t low = b.fired(kPiano, 0), high = b.fired(kPiano, 3);
            (void)channel(run(b, 0.6), 0);
            if (!t.check("ARPEGE: notes of different steps all go round", b.fired(kPiano, 0) >= low + 2 && b.fired(kPiano, 3) >= high + 2))
                std::printf("  fired %d->%d %d->%d\n", int(low), int(b.fired(kPiano, 0)), int(high), int(b.fired(kPiano, 3)));
        }
        // RYTHME ARP: each beat's time named is the one played, two beats at 0; ARPEGE OFF: the chord at once. A single note held repeats.
        {
            enaga::clock::stop();
            Groove c;
            c.init();
            for (int tr = 0; tr < kTrackCount; tr++) c.clear_track(tr);
            for (int r : {0, 3}) c.set_step(kPiano, r, 0, true);
            c.set_param(kPiano, 0, kFx2, 1);
            run_clock(60.0f, 0);
            (void)channel(run(c, 0.05), 0);
            t.check("RYTHME ARP 0: one note, the other two beats later", c.fired(kPiano, 0) == 1 && c.fired(kPiano, 3) == 0);
            c.set_param(kPiano, 0, kFx2, 0);
            enaga::clock::stop();
            run_clock(60.0f, 0);
            (void)channel(run(c, 0.05), 0);
            t.check("ARPEGE OFF: the chord at once", c.fired(kPiano, 0) == 2 && c.fired(kPiano, 3) == 1);
            bool exact = true, faster = true;
            for (float bpm : {60.0f, 97.0f, 120.0f, 180.0f}) {
                run_clock(bpm, 0);
                int32_t last = 1 << 30;
                for (int v = 0; v <= Groove::kArpMarkAt[Groove::kArpMarks - 1]; v++) {
                    c.set_strip(kPiano, Groove::kArpSpeed, v);
                    const int32_t n = c.arp_every(kPiano, -1);
                    faster = faster && n < last, last = n;
                    for (int k = 0; k < Groove::kArpMarks; k++) {
                        const float want = Groove::kArpMarkSteps[k] * 15.0f * 48000.0f / bpm;
                        if (v == Groove::kArpMarkAt[k] && std::fabs(float(n) - want) > 2.0f) exact = false;
                    }
                }
                enaga::clock::stop();
            }
            t.check("RYTHME ARP: a time named is the time played, at any tempo", exact);
            t.check("RYTHME ARP: every notch faster than the one before", faster);
            {
                bool tighter = true;
                for (int v = 86; v <= kSoundMax; v++) tighter = tighter && Groove::strum_ms(v) < Groove::strum_ms(v - 1);
                t.check("STRUM: from 80 ms to 10, tighter each notch", tighter && Groove::strumming(85) && !Groove::strumming(84) && Groove::strum_ms(85) == 80 && Groove::strum_ms(127) == 10);
            }
            t.check("RYTHME ARP: a new track plays on the beat, one with no strip kept a 16th", Groove::arp_steps(Groove::strip_start(kPiano, Groove::kArpSpeed)) == 4.0f && Groove::arp_steps(Groove::strip_before(Groove::strip_lane(kPiano, Groove::kArpSpeed))) == 1.0f);
            enaga::clock::stop();
            // An older song's knobs: ARPEGE at RYTHME ARP 0 played the chord at once: it still does (ARPEGE off); the other speeds as near as can be.
            {
                Groove o;
                o.init();
                o.set_param(kPiano, 0, kFx2, 30), o.set_param(kPad, 0, kFx2, 30);
                o.set_sound(kVoice, 2, 100);
                o.strip_flush();
                int8_t *kept = o.strip_memory();
                const auto lane = [](int t, int k) { return Groove::strip_lane(t, k); };
                kept[lane(kDrums, Groove::kArpSpeed)] = 0;
                kept[lane(kPiano, Groove::kArpSpeed)] = 0, kept[lane(kPad, Groove::kArpSpeed)] = 64;
                o.strip_adopt();
                const bool once = !o.arp_on(kPiano) && o.strip_get(kPiano, Groove::kArpSpeed) == Groove::kArpBefore;
                const float steps = Groove::arp_steps(o.strip_get(kPad, Groove::kArpSpeed));   // (it was 8 (1 - 64 / 127)^2: 1.97 steps)
                const bool robot = o.strip_get(kVoice, Groove::kRobotVoice) == 36 && o.sound(kVoice, 2) == 64;
                const int was = o.strip_get(kPad, Groove::kArpSpeed);
                o.strip_adopt();                              // (read again: nothing changes twice)
                t.check("an older song's RYTHME ARP and VOIX ROBOT", once && o.arp_on(kPad) && steps > 1.9f && steps < 2.05f && robot && o.strip_get(kPad, Groove::kArpSpeed) == was);
            }
            // STRUM: a chord swept once, in ARPEGE's way, its own notes only, then nothing until the next.
            {
                Groove s;
                s.init();
                for (int tr = 0; tr < kTrackCount; tr++) s.clear_track(tr);
                for (int r : {0, 2, 4, 6}) s.set_step(kPiano, r, 0, true), s.record_movement(kPiano, r, kLength, 0, 32);
                s.set_param(kPiano, 0, kFx2, 1);
                s.set_synth(kPiano, 0, 3, 127);                // (OCTAVE ARP 3: nothing here)
                s.set_strip(kPiano, Groove::kArpSpeed, 95);   // 58 ms from one to the next
                run_clock(60.0f, 0);
                bool order = true;
                for (int n = 1; n <= 4; n++) {
                    (void)channel(run(s, n == 1 ? 0.045 : 0.058), 0);
                    for (int k = 0; k < 4; k++) order = order && s.fired(kPiano, 2 * k) == uint32_t(k < n ? 1 : 0);
                }
                t.check("STRUM: the notes one after the other, 58 ms apart, low to high", order);
                (void)channel(run(s, 1.5), 0);
                bool once = true;
                for (int k = 0; k < 8; k++) once = once && s.fired(kPiano, k) == uint32_t(k % 2 ? 0 : 1);
                t.check("STRUM: once only, no other note", once);
                enaga::clock::stop();
                s.set_strip(kPiano, Groove::kArpSpeed, 127);
                s.set_param(kPiano, 0, kFx2, 30);             // BAS
                run_clock(60.0f, 0);
                (void)channel(run(s, 0.018), 0);
                const bool high_first = s.fired(kPiano, 6) == 2 && s.fired(kPiano, 0) == 1;
                (void)channel(run(s, 0.05), 0);
                t.check("STRUM: BAS from the top, 10 ms apart", Groove::arp_mode(30) == 2 && high_first && s.fired(kPiano, 0) == 2);
                enaga::clock::stop();
                (void)channel(run(s, 0.3), 0);
                // Pads: each once, the chord's together swept; one let go early still heard, and none left hanging.
                s.set_param(kPiano, 0, kFx2, 1);
                s.set_strip(kPiano, Groove::kArpSpeed, 95);
                for (int r : {1, 3, 5}) s.hit(kPiano, r, 100);
                (void)channel(run(s, 0.02), 0);
                const bool one_first = s.fired(kPiano, 1) == 1 && s.fired(kPiano, 3) == 0;
                s.release(kPiano, 5);
                (void)channel(run(s, 0.6), 0);
                t.check("STRUM on the pads: swept once, the one let go early too", one_first && s.fired(kPiano, 1) == 1 && s.fired(kPiano, 3) == 1 && s.fired(kPiano, 5) == 1);
            }
            Groove one;
            one.init();
            for (int tr = 0; tr < kTrackCount; tr++) one.clear_track(tr);
            one.set_step(kPad, 1, 0, true);
            one.set_param(kPad, 0, kFx2, 70);                 // HAUT over 2 octaves
            one.record_movement(kPad, 0, kLength, 0, 8);
            one.set_strip(kPad, Groove::kArpSpeed, 76);
            run_clock(60.0f, 0);
            (void)channel(run(one, 1.5), 0);
            if (!t.check("ARPEGE: a single note repeats", one.fired(kPad, 1) >= 3))
                std::printf("  fired %d\n", int(one.fired(kPad, 1)));
        }

        // FORCE 0: silent.
        Groove quiet;
        quiet.init();
        for (int tr = 0; tr < kTrackCount; tr++) quiet.clear_track(tr);
        quiet.set_param(kDrums, kKick, kVelocity, 0);
        quiet.hit(kDrums, kKick, 127);
        t.below("FORCE 0 is silent", rms(channel(run(quiet, 0.2), 0)), 1e-5);

        enaga::clock::stop();
        Groove clean, dirty;
        for (Groove *x : {&clean, &dirty}) {
            x->init();
            for (int tr = 0; tr < kTrackCount; tr++) x->clear_track(tr);
        }
        dirty.set_param(kDrums, kSnare, kFx1, 64);      // (its sound: a low CRUNCH mostly brought level, held now)
        clean.hit(kDrums, kSnare, 127);
        dirty.hit(kDrums, kSnare, 127);
        const Buffer c = channel(run(clean, 0.1), 0), d = channel(run(dirty, 0.1), 0);
        double diff = 0.0;
        for (size_t i = 0; i < c.size(); i++) diff += (c[i] - d[i]) * (c[i] - d[i]);
        t.above("CRUNCH changes the snare", std::sqrt(diff / double(c.size())), 0.2 * rms(c));
        t.below("and stays in range", peak(d), 1.0);
        {   // CRUNCH, a fuzz on a held bass: more of it all the way up, as loud, its lowest partial left as it was
            auto bass = [](int v, double *low) {
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                g.set_strip(kBass, Groove::kCrunch, v);
                g.hit(kBass, 0, 110);
                run(g, 0.4);
                const Buffer x = channel(run(g, 0.5), 0);
                Buffer lp = x;                         // (under about 90 Hz)
                for (int turn = 0; turn < 3; turn++) for (size_t i = 1; i < lp.size(); i++) lp[i] = lp[i - 1] + 0.0118f * (lp[i] - lp[i - 1]);
                *low = rms(lp);
                return x;
            };
            double low0, low1, low2;
            const Buffer off = bass(0, &low0), half = bass(64, &low1), full = bass(127, &low2);
            std::printf("  CRUNCH on a bass: level x%.2f x%.2f, lows x%.2f x%.2f\n", rms(half) / rms(off), rms(full) / rms(off), low1 / low0, low2 / low0);
            t.check("CRUNCH: as loud at any setting", rms(half) < 1.3 * rms(off) && rms(full) < 1.4 * rms(off) && rms(full) > 0.7 * rms(off));
            t.check("CRUNCH: the lows left", low1 > 0.75 * low0 && low1 < 1.3 * low0 && low2 > 0.75 * low0 && low2 < 1.35 * low0);
        }
        for (int worn : {0, 10}) {                     // ABIME: the drum chokes as it dies, and never runs away
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_sound(kDrums, 2, worn);
            g.set_param(kDrums, kSnare, kFx1, 127);
            g.hit(kDrums, kSnare, 127);
            t.below("CRUNCH SON with ABIME stays in range", peak(run(g, 0.5)), 1.0);
        }
    }

    // The global effects and the volume, on the whole mix.
    {
        enaga::clock::stop();
        auto loud = [](Groove &g) {
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            run(g, 0.05);                                  // (the settings glide there first)
            g.hit(kDrums, kSnare, 127);
            return rms(channel(run(g, 0.2), 0));
        };
        Groove plain, muted, dark;
        const double base = loud(plain);
        muted.set_volume(0);
        t.below("VOLUME 0 is silent", loud(muted), 1e-6);
        dark.set_master(kMasterFilter, -64);
        t.below("FILTRE -10 takes most of a snare away", loud(dark), base * 0.5);
        {   // TRITURE: bits of the song again, on its sixteenths, now and then low on the knob, nearly always at the top
            constexpr int kN = 32 * 6000;                  // 8 beats at 120
            static float in[kN], l[kN], r[kN];
            static int16_t ring[2 * Grinder::kRing];
            struct Heard { double changed, late, sharp, back; };
            auto grind = [&](int amount, int block, int off_at) {
                for (int i = 0; i < kN; i++) in[i] = l[i] = r[i] = float(0.5 * std::sin(i * 0.0131 + 3.0 * std::sin(i * 0.00007)));
                Grinder g;
                for (int i = 0; i + block <= kN; i += block)
                    g.process(l + i, r + i, uint32_t(block), i < off_at ? amount : 0, float(i) / 24000.0f, 1.0f / 24000.0f, ring);
                Heard h = {};
                int clean = 1000;
                for (int i = 2; i < kN; i++) {
                    const bool other = std::fabs(l[i] - in[i]) > 1e-4;
                    h.changed += other ? 1.0 / off_at : 0.0;
                    if (other && clean > 200) h.late = std::fmax(h.late, std::fabs(i % 6000 - 0.0) < 5900 ? i % 6000 : 0);   // (where an event starts)
                    clean = other ? 0 : clean + 1;
                    h.sharp = std::fmax(h.sharp, std::fabs(l[i] - 2.0 * l[i - 1] + l[i - 2]));
                    if (i > off_at + block) h.back = std::fmax(h.back, std::fabs(l[i] - in[i]));
                }
                return h;
            };
            for (int block : {64, 128}) {
                const Heard low = grind(32, block, kN), mid = grind(70, block, kN), top = grind(127, block, kN / 2), off = grind(0, block, kN);
                std::printf("  TRITURE (%d): changed %.2f %.2f %.2f, starts at most %.0f late, sharpest %.4f\n", block, low.changed, mid.changed, top.changed, mid.late, top.sharp);
                t.below("TRITURE 0 is the song", off.changed, 1e-9);
                t.check("TRITURE: more of it as it is turned up", low.changed > 0.03 && low.changed < mid.changed && mid.changed < top.changed && top.changed > 0.8);
                t.below("TRITURE: starts on the sixteenths", std::fmax(low.late, mid.late), 60);
                t.below("TRITURE: no click", std::fmax(mid.sharp, top.sharp), 0.01);
                t.below("TRITURE turned off: the song where it is", top.back, 1e-9);
                // To the left: added to the song, its highs alone, well behind; off, the song where it is.
                double song = 0.0, more = 0.0, lows = 0.0, low_of = 0.0;
                for (int i = 0; i < kN; i++) in[i] = l[i] = r[i] = float(0.4 * std::sin(i * 0.0131) + 0.1 * std::sin(i * 0.61) * ((i / 3000) & 1));
                Grinder g;
                for (int i = 0; i + block <= kN; i += block)
                    g.process(l + i, r + i, uint32_t(block), i < kN / 2 ? -127 : 0, float(i) / 24000.0f, 1.0f / 24000.0f, ring);
                double back = 0.0;
                for (int i = 0; i < kN; i++) {
                    const double d = double(l[i]) - double(in[i]);
                    if (i > kN / 2 + block) { back = std::fmax(back, std::fabs(d)); continue; }
                    song += double(in[i]) * double(in[i]), more += d * d;
                    low_of += 0.01 * (d - low_of), lows += low_of * low_of;
                }
                std::printf("  TRITURE added (%d): %.1f dB, its lows %.1f dB\n", block, 10.0 * std::log10(more / song), 10.0 * std::log10(lows / song));
                t.check("TRITURE added: heard, behind the song", more > song * 1e-5 && more < song * 0.05);
                t.below("TRITURE added: no lows of its own", lows, song * 0.001);
                t.below("TRITURE added, off: the song where it is", back, 1e-9);
            }
        }

        // A version 10 song comes back with the SON settings, effects and volume as made.
        static SongV10 v10;
        v10 = SongV10{};
        v10.magic = kSongMagic;
        v10.version = 10;
        v10.tempo = 123;
        v10.swing = 60;
        for (int tr = 0; tr < kTrackCount; tr++)
            for (int r = 0; r < kRows; r++) {
                v10.lengths[tr][r] = v10.steps_per_bar[tr][r] = kSteps;
                for (int p = 0; p < kParamsV12; p++) {
                    v10.params[tr][r][p] = int8_t(kParamStartV25[tr][p]);
                    for (int st = 0; st < kMaxSteps; st++) v10.movements[tr][r][p][st] = int8_t(kNoMovement);
                }
            }
        v10.rows[kVoice3][4][1] = 0x0010;
        static Song song;
        Groove h;
        int tempo = 0;
        t.check("a version 10 song is read", upgrade(v10, song) && h.load_from(song, &tempo) && tempo == 123);
        t.check("its notes kept, the new settings as made", h.step(kVoice3, 4, 20) && h.volume() == kVolumeStart &&
                                                           h.sound(kVoice3, 2) == kSoundStart[kVoice3][2] && h.master(kMasterCrush) == 0 &&
                                                           !h.has_master_movements(kMasterDub));

        // Global effects' movements and SON settings are kept with the song.
        Groove k;
        k.set_sound(kBass, 1, 9);
        k.record_master_movement(kMasterStutter, 3, 7);
        k.set_volume(4);
        k.save_to(song, 100);
        Groove back;
        t.check("SON, effects' movements kept, volume back to its start (the unit's knob)", back.load_from(song, nullptr) && back.sound(kBass, 1) == 9 &&
                                                          back.master_movement(kMasterStutter, 3) == 7 && back.volume() == kVolumeStart);
    }

    // GAMME and NOTE: the rows follow the scale and key; a step's movement changes them (a chord change).
    {
        Groove g;
        t.check("PENTA MINEUR in DO as made", g.note(kBass, 1) == 39 && g.note(kPiano, 5) == 72 && g.note(kVoice, 5) == 0);
        g.set_master(kMasterScale, 2);                // MAJEUR
        g.set_master(kMasterKey, 2);                  // RE
        t.check("MAJEUR in RE", g.note(kBass, 2) == 36 + 2 + 4 && g.note(kPad, 7) == 48 + 2 + 12);
        g.set_master(kMasterKey, 9);                  // LA: down, not up
        t.check("LA goes down", g.note(kBass, 0) == 33);

        enaga::clock::stop();
        Groove p;
        p.init();
        for (int tr = 0; tr < kTrackCount; tr++) p.clear_track(tr);
        p.set_master(kMasterKey, 7);                  // SOL: five below DO
        p.set_instrument(kPiano, kPianoRhodes);
        p.hit(kPiano, 5, 127);
        t.near("the piano plays in SOL", frequency(slice(channel(run(p, 1.6), 0), 48000, 72000)), 392.0, 6);   // once the bark has gone
        p.release(kPiano, 5);
        (void)run(p, 2.0);
        p.set_octave(kPiano, 1);                      // the black button: an octave up
        p.hit(kPiano, 5, 127);
        t.near("an octave up", frequency(slice(channel(run(p, 1.6), 0), 48000, 72000)), 784.0, 12);
        p.set_octave(kPiano, 9);
        t.check("two octaves at most", p.octave(kPiano) == 2);
        {
            static Song kept;
            p.save_to(kept, 120);
            Groove q;
            q.init();
            int tempo = 0;
            q.load_from(kept, &tempo);
            t.check("the octave is kept with the song", q.octave(kPiano) == 2);
            static SongV15 old;                       // a version 14 song: its amounts went 0 to 10
            old = SongV15{};
            old.magic = kSongMagic;
            old.version = 14;
            for (int tr = 0; tr < kTrackCount; tr++)
                for (int r = 0; r < kRows; r++)
                    for (int q = 0; q < kParamCount; q++) {
                        old.params[tr][r][q] = int8_t(kParamStartV14[tr][q]);
                        for (int st = 0; st < kMaxSteps; st++) old.movements[tr][r][q][st] = int8_t(kNoMovement);
                    }
            old.params[kPad][0][kFx1] = 5;
            old.movements[kPad][0][kEcho][3] = 10;
            old.octaves[kPiano] = 1;
            old.tempo = 100;
            static Song now;
            Groove u;
            u.init();
            t.check("a version 14 song is read", upgrade(old, now) && u.load_from(now, &tempo));
            t.check("its amounts now 0 to 32", u.param(kPad, 0, kFx1) == scale26(16) && u.movement(kPad, 0, kEcho, 3) == scale26(32) &&
                                                u.param(kPad, 0, kVelocity) == scale26(26) && u.octave(kPiano) == 1 &&
                                                u.mix(kPad, kMixLow) == 0);
        }

        static SongV11 v11;
        v11 = SongV11{};
        v11.magic = kSongMagic;
        v11.version = 11;
        v11.tempo = 101;
        v11.volume = 6;
        v11.echo_time = 4;
        v11.master[kMasterDub] = 3;
        for (int tr = 0; tr < kTrackCount; tr++) {
            for (int r = 0; r < kRows; r++) {
                v11.lengths[tr][r] = v11.steps_per_bar[tr][r] = kSteps;
                for (int q = 0; q < kParamsV12; q++) {
                    v11.params[tr][r][q] = int8_t(kParamStartV25[tr][q]);
                    for (int st = 0; st < kMaxSteps; st++) v11.movements[tr][r][q][st] = int8_t(kNoMovement);
                }
            }
            for (int k = 0; k < kSoundSettings; k++) v11.sounds[tr][k] = int8_t(kSoundStartV18[tr][k]);
        }
        for (int q = 0; q < kOldMasters; q++)
            for (int st = 0; st < kMaxSteps; st++) v11.master_movements[q][st] = int8_t(kNoMovement);
        static Song song;
        Groove h;
        int tempo = 0;
        t.check("a version 11 song is read", upgrade(v11, song) && h.load_from(song, &tempo) && tempo == 101);
        t.check("its effects kept, in PENTA MINEUR, DO (DUB off: a time now, version 33)", h.master(kMasterDub) == 0 && h.volume() == kVolumeStart &&
                                                        h.echo_time() == 88 && h.master(kMasterScale) == 0 &&
                                                        h.master(kMasterKey) == 0);
    }

    // ROULE and FORME: a note's hits repeated within its step, each softer or louder.
    {
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_step(kDrums, kKick, 0, true);
        g.set_param(kDrums, kKick, kRoll, 127);
        run_clock(120.0f, 0);
        (void)run(g, 0.4);
        t.check("ROULE: 8 hits in the step", g.fired(kDrums, kKick) == 8);
        Groove h;
        h.init();
        for (int tr = 0; tr < kTrackCount; tr++) h.clear_track(tr);
        h.set_step(kDrums, kKick, 0, true);
        run_clock(120.0f, 0);
        (void)run(h, 0.4);
        t.check("no ROULE: one hit", h.fired(kDrums, kKick) == 1);
        // Each drum on its own: the snare rolls, the kick on the same step doesn't; DUREE ROULEMENT spreads the hits.
        Groove u;
        u.init();
        for (int tr = 0; tr < kTrackCount; tr++) u.clear_track(tr);
        u.set_step(kDrums, kKick, 0, true);
        u.set_step(kDrums, kSnare, 0, true);
        u.set_param(kDrums, kSnare, kRoll, 127);
        run_clock(120.0f, 0);
        (void)run(u, 0.4);
        t.check("ROULE: that drum only", u.fired(kDrums, kSnare) == 8 && u.fired(kDrums, kKick) == 1);
        Groove w;
        w.init();
        for (int tr = 0; tr < kTrackCount; tr++) w.clear_track(tr);
        w.set_step(kDrums, kKick, 0, true);
        w.set_param(kDrums, kKick, kRoll, 127);
        w.set_param(kDrums, kKick, kShape, 127);
        run_clock(120.0f, 0);
        (void)run(w, 0.4);
        const int early = w.fired(kDrums, kKick);
        (void)run(w, 1.4);
        t.check("DUREE ROULEMENT: 8 hits spread over the bar", early >= 2 && early < 8 && w.fired(kDrums, kKick) == 8);
    }

    // A new block is empty (not the starter song); blocks follow each other at their real length.
    {
        Groove g;
        g.init();
        const bool had = g.step(kDrums, kKick, 0) || g.step(kDrums, kHatClosed, 0);
        g.select_block(1);
        t.check("a new block is empty", had && !g.step(kDrums, kKick, 0) && !g.step(kDrums, kHatClosed, 0));
    }
    // Blocks: block 0 has a kick, block 1 a snare; both on, one bar each: kick, snare, kick... (real lengths).
    {
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_step(kDrums, kKick, 0, true);
        g.copy_block(0, 1);                        // block 1 as block 0, and on
        g.select_block(1);
        g.set_step(kDrums, kKick, 0, false);
        g.set_step(kDrums, kSnare, 0, true);
        g.select_block(0);
        t.check("blocks: two on, one live", g.blocks_enabled() == 2 && g.block() == 0);
        run_clock(120.0f, 0);
        (void)run(g, 16.5);
        t.check("blocks: one bar each, one after the other", g.fired(kDrums, kKick) == 5 && g.fired(kDrums, kSnare) == 4);
        {   // turned off while it plays: it ends, then the others only
            const auto left = [&](int blocks, int off, bool chosen, uint8_t place, int *kick, int *snare) {
                Groove b;
                b.init();
                for (int tr = 0; tr < kTrackCount; tr++) b.clear_track(tr);
                b.set_step(kDrums, kKick, 0, true);
                for (int k = 1; k < blocks; k++) {
                    b.copy_block(0, k);
                    b.select_block(k);
                    b.set_step(kDrums, kKick, 0, false);
                    b.set_step(kDrums, kSnare, 0, true);
                }
                b.select_block(0);
                run_clock(120.0f, 0);
                (void)run(b, 1.0);                     // (in the first bar, block 0 heard)
                const bool playing = b.block() == 0;
                if (place) b.set_place_blocks(place);
                if (off >= 0) b.toggle_block(off);
                if (chosen) b.request_block(3);        // (one that is off)
                (void)run(b, 7.0);
                *kick = b.fired(kDrums, kKick), *snare = b.fired(kDrums, kSnare);
                return playing ? b.block() : -1;
            };
            int k = 0, s = 0;
            int at = left(2, 0, false, 0, &k, &s);
            t.check("blocks: two on, the one playing turned off, the other from the next bar", at == 1 && k == 1 && s >= 3);
            at = left(3, 0, false, 0, &k, &s);
            t.check("blocks: three on, the same", at > 0 && k == 1 && s >= 3);
            at = left(2, 1, false, 0, &k, &s);
            t.check("blocks: the other one turned off, this one goes round", at == 0 && k >= 4 && s == 0);
            at = left(2, -1, false, 1, &k, &s);
            t.check("blocks: cut by a song's place while it plays", at == 1 && k == 1 && s >= 3);
            at = left(2, 0, false, 2, &k, &s);
            t.check("blocks: turned off where the place cuts the other: the one left", at == 1 && k == 1 && s >= 3);
            at = left(1, -1, true, 0, &k, &s);
            t.check("blocks: one that is off chosen by hand goes round, to be made", at == 3);
            at = left(2, 0, true, 0, &k, &s);
            t.check("blocks: turned off and another chosen: the one chosen", at == 3 && k == 1);
        }
        Groove h;
        h.init();
        t.check("blocks: the last one on can't go off", h.blocks_enabled() == 1 && !h.toggle_block(0));
    }
    // The block store kept and read back (BLOCS.BIN): the live block is the song's, the others the file's.
    {
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_step(kDrums, kKick, 0, true);
        g.copy_block(0, 1);
        g.select_block(1);
        g.set_step(kDrums, kKick, 0, false);
        g.set_step(kDrums, kSnare, 3, true);
        g.select_block(0);
        g.flush_block();
        std::vector<uint8_t> kept(g.block_memory(), g.block_memory() + g.block_bytes());
        g.set_step(kDrums, kHatClosed, 5, true);       // the song file's live block: one more note than the store's
        g.reset_blocks();
        __builtin_memcpy(g.park_blocks(), kept.data(), kept.size());
        const bool adopted = g.adopt_blocks();
        const bool live_ok = g.block() == 0 && g.step(kDrums, kKick, 0) && g.step(kDrums, kHatClosed, 5);
        g.select_block(1);
        t.check("blocks: kept and read back", adopted && live_ok && g.step(kDrums, kSnare, 3) && !g.step(kDrums, kKick, 0)
                && g.blocks_enabled() == 2);
        g.select_block(0);
        t.check("blocks: the live one kept its notes across a change", g.step(kDrums, kHatClosed, 5));
    }
    // Each block its own GAMME and TONALITE: a copied block takes its source's, then changes alone; kept in the store.
    {
        Groove g;
        g.init();
        g.set_master(kMasterScale, 2), g.set_master(kMasterKey, 5);
        g.copy_block(0, 1);
        g.select_block(1);
        const bool copied = g.master(kMasterScale) == 2 && g.master(kMasterKey) == 5;
        g.set_master(kMasterScale, 4), g.set_master(kMasterKey, 7);
        g.select_block(0);
        const bool back = g.master(kMasterScale) == 2 && g.master(kMasterKey) == 5;
        g.select_block(1);
        const bool own = g.master(kMasterScale) == 4 && g.master(kMasterKey) == 7;
        g.toggle_block(2);                             // a new block: the live one's
        g.select_block(2);
        const bool made = g.master(kMasterScale) == 4 && g.master(kMasterKey) == 7;
        g.select_block(0);
        g.flush_block();
        std::vector<uint8_t> kept(g.block_memory(), g.block_memory() + g.block_bytes());
        g.reset_blocks();
        g.set_master(kMasterScale, 2), g.set_master(kMasterKey, 5);   // (the song file's: the live block's)
        __builtin_memcpy(g.park_blocks(), kept.data(), kept.size());
        g.adopt_blocks();
        g.select_block(1);
        t.check("blocks: each its own GAMME and TONALITE", copied && back && own && made && g.master(kMasterScale) == 4 && g.master(kMasterKey) == 7);
    }

    // The pencil: an instrument tried, then the track's own put back: settings, notes and automations as they were.
    {
        static Groove g;
        static Song before, after;
        static int8_t side[Groove::kSideKnobs], side_after[Groove::kSideKnobs];
        g.init();
        g.set_kind(kPiano, kPiano), g.set_instrument(kPiano, 2);
        g.set_param(kPiano, 3, kFilter, 40), g.set_synth(kPiano, 0, 1, 77), g.set_synth(kPiano, 0, 9, 33);
        g.set_tone(kPiano, 1, 55), g.set_mix(kPiano, kMixVolume, 61), g.set_strip(kPiano, 2, 44);
        g.set_step(kPiano, 3, 4, true), g.record_synth(kPiano, 0, 1, 4, 90);
        g.save_to(before, 100), g.side_knobs(side);
        Groove::Tried was;
        bool heard = true;
        for (int e = 0; e < 3; e++) {
            const int engine = e == 0 ? int(kBass) : e == 1 ? int(kPad) : int(kPiano);
            for (int i = 0; i < kInstrumentCount[engine]; i++) {
                g.try_instrument(&was, kPiano, engine, i);
                heard = heard && g.kind(kPiano) == engine && g.instrument(kPiano) == i;
                g.hit(kPiano, 3, 100);
                const Buffer out = run(g, 0.3);
                double sum = 0.0;
                for (float v : out) sum += double(v) * v;
                heard = heard && sum > 1e-4;
            }
        }
        g.try_back(&was);
        g.save_to(after, 100), g.side_knobs(side_after);
        t.check("an instrument tried: each one heard on a pad held", heard);
        t.check("an instrument tried: the track's own back whole", was.track < 0 && __builtin_memcmp(&before, &after, sizeof before) == 0 &&
                __builtin_memcmp(side, side_after, sizeof side) == 0);
    }

    // GAMME PERSO: a pad's note moved on one track or on all, each block's own, kept in the song and beside the blocks.
    {
        Groove g;
        g.init();
        g.set_master(kMasterScale, 3);                 // MINEUR
        const int bass = g.note(kBass, 2), pad = g.note(kPad, 2), high = g.note(kPad, 7);
        g.start_perso(3), g.set_master(kMasterScale, kScalePerso);
        bool same = true;
        for (int r = 0; r < kRows; r++) same = same && g.degree(kPad, r) == kScales[3][r] && g.degree(-1, r) == kScales[3][r];
        t.check("PERSO: made from the scale heard, the same notes", same && g.note(kBass, 2) == bass);
        g.move_pad(kBass, 2, 1), g.move_pad(-1, 7, -12);
        t.check("PERSO: a track's pad is its own, the song's is every track's",
                g.note(kBass, 2) == bass + 1 && g.note(kPad, 2) == pad && g.note(kPad, 7) == high - 12);
        t.check("PERSO: two octaves at most", g.move_pad(kPad, 0, 24) && !g.move_pad(kPad, 0, 1) && g.move_pad(kPad, 0, -24));
        static Song song;
        g.save_to(song, 100);
        {
            Groove k;
            int was = 0;
            k.init();
            k.load_from(song, &was);
            const bool kept = k.perso_from() == 3 && k.degree(-1, 7) == kScales[3][7] - 12;
            k.move_pad(-1, 4, 2), k.perso_back(4);
            t.check("PERSO: one pad back, the others as they are", k.degree(-1, 4) == kScales[3][4] && k.degree(-1, 7) == kScales[3][7] - 12);
            k.perso_back();
            t.check("PERSO: back on the scale it came from, a track's own pad kept", kept && k.master(kMasterScale) == kScalePerso &&
                    k.degree(-1, 7) == kScales[3][7] && k.note(kBass, 2) == bass + 1);
            k.move_pad(-1, 1, 5);
            k.pads_memory()[(k.block() * (1 + kTrackCount) + 1) * kRows] = 0;   // (made before the scale was kept)
            t.check("PERSO: the scale it came from guessed", k.perso_from() == 3);
        }
        g.set_master(kMasterScale, 2);
        const bool scale = g.note(kBass, 2) == bass + 1;   // (MAJEUR's third: MINEUR's raised)
        g.set_master(kMasterScale, 0);
        const bool pure = g.degree(kBass, 2) == kScales[0][2];
        g.set_master(kMasterScale, kScalePerso);
        t.check("PERSO: a scale chosen puts every pad on it, PERSO again as it was", scale && pure && g.note(kBass, 2) == bass + 1);
        g.toggle_block(1);
        g.select_block(1);
        const bool made = g.note(kBass, 2) == bass + 1;
        g.move_pad(kBass, 2, 1);
        g.select_block(0);
        t.check("PERSO: each block its own, a new one from the last", made && g.note(kBass, 2) == bass + 1);
        int tempo = 0;
        g.load_from(song, &tempo, 1);                  // (the undo list: block 1's as saved, block 0 as it is)
        g.move_pad(kBass, 2, 3);
        g.select_block(1);
        t.check("PERSO: undo puts back that block's only", g.note(kBass, 2) == bass + 1);
        g.move_pad(kBass, 2, 4);
        g.save_to(song, 100);                          // to the card and back, the other blocks beside
        g.flush_block();
        std::vector<uint8_t> kept(g.block_memory(), g.block_memory() + g.block_bytes());
        std::vector<int8_t> pads(g.pads_memory(), g.pads_memory() + Groove::pads_bytes());
        Groove h;
        h.init();
        h.load_from(song, &tempo);
        h.reset_blocks();
        __builtin_memcpy(h.park_blocks(), kept.data(), kept.size());
        h.adopt_blocks();
        h.adopt_pads(pads.data());
        const bool live = h.block() == 1 && h.note(kBass, 2) == bass + 5;
        h.select_block(0);
        t.check("PERSO: read again, every block's", live && h.note(kBass, 2) == bass + 4);
        const bool moved = h.pads_moved(kBass) && !h.pads_moved(kPiano);
        h.clear_pads(kBass);
        t.check("PERSO: a track's pads back on the song's", moved && !h.pads_moved(kBass) && h.note(kBass, 2) == bass && h.note(kPad, 7) == high - 12);
    }
    {   // (simon, 26 Dec) DUB up to a bar: set, drawn, saved and read again; up to a half, the bytes are those of before
        Groove g, h;
        g.init(), h.init();
        bool same = true;
        for (int v = 0; v <= Dub::kMost; v++) g.set_master(kMasterDub, v), same = same && g.master(kMasterDub) == v;
        t.check("dub: every value kept", same && (g.set_master(kMasterDub, 999), g.master(kMasterDub) == Dub::kMost));
        g.set_auto_halves(16);
        for (int st = 0; st < 128; st++) g.record_master_movement(kMasterDub, st, st + 32);
        const Groove::Autos kept = g.autos();
        h.adopt_autos(&kept);
        for (int st = 0; st < 128; st++) same = same && g.master_movement(kMasterDub, st) == st + 32 && h.master_movement(kMasterDub, st) == st + 32;
        t.check("dub: its automation up to a bar, read again from the card", same);
        auto file = std::make_unique<Song>();
        int tempo = 0;
        g.set_master(kMasterDub, 150);
        g.save_to(*file, 120);
        h.load_from(*file, &tempo);
        t.check("dub: in the song's file", h.master(kMasterDub) == 150);
        g.set_master(kMasterDub, 119);
        g.save_to(*file, 120);
        h.load_from(*file, &tempo);
        t.check("dub: a song from before, its own value", h.master(kMasterDub) == 119);
    }
    {   // GLOBAL's automations on a loop of their own (VALUE in GLOBAL): longer than the block, over the blocks
        Groove g;
        g.init();
        for (int st = 0; st < 16; st++) g.record_master_movement(kMasterFilter, st, st - 40);   // (the block's: 1 bar)
        t.check("autos: the block's length as made", g.auto_halves() == 0 && g.master_steps() == 16);
        g.set_auto_halves(16);
        bool same = g.master_steps() == 128;
        for (int st = 0; st < 128; st++) same = same && g.master_movement(kMasterFilter, st) == st % 16 - 40;
        t.check("autos: longer, what was there goes round in it", same);
        const Groove::Autos kept = g.autos();
        const uint32_t serial = g.auto_serial();
        for (int st = 0; st < 128; st++) g.record_master_movement(kMasterFilter, st, st - 64);
        g.set_auto_halves(4);
        g.set_auto_halves(16);
        same = true;
        for (int st = 0; st < 128; st++) same = same && g.master_movement(kMasterFilter, st) == st - 64;
        t.check("autos: shorter and back, nothing lost", same && g.has_master_movements(kMasterFilter));
        g.set_auto_halves(0);
        t.check("autos: the block's own again", g.master_movement(kMasterFilter, 3) == -37);
        g.set_auto_halves(16);
        t.check("autos: its own kept meanwhile", g.master_movement(kMasterFilter, 100) == 36);
        // Played: 9 bars over two blocks of one bar: the setting at each step.
        g.copy_block(0, 1);
        enaga::clock::set_tempo(240.0f);
        enaga::clock::start();
        int last = -1, wrong = 0, seen = 0, blocks = 0;
        for (int b = 0; b < 4000 && seen < 9 * 16; b++) {
            run(g, 0.005);
            const int at = g.master_step();
            if (at < 0 || at == last) continue;
            wrong += g.master_played(kMasterFilter) != at - 64 || (last >= 0 && at != (last + 1) % 128);
            blocks |= 1 << g.block();
            last = at, seen++;
        }
        t.check("autos: played over the blocks, all along and round again", seen == 9 * 16 && wrong == 0 && blocks == 3);
        enaga::clock::stop();
        enaga::clock::set_tempo(120.0f);
        g.clear_master_movements(kMasterFilter);
        t.check("autos: cleared", !g.has_master_movements(kMasterFilter) && g.master_movement(kMasterFilter, 5) == kNoMovement);
        g.restore_autos(kept, serial);
        t.check("autos: put back (undo, the card)", g.auto_serial() == serial && g.auto_halves() == 16 && g.master_movement(kMasterFilter, 17) == -39);
        g.clear_master_movements(kMasterFilter);
        t.check("autos: a state's number is never used twice", g.auto_serial() > serial);
        Groove::Autos bad = kept;
        bad.halves = 33;
        g.adopt_autos(&bad);
        t.check("autos: a file that isn't one: none", g.auto_halves() == 0 && g.master_steps() == g.song_steps());
        // A bar and a half, over a beat of one bar; an older file's, in bars; a song made on its blocks' lengths.
        g.adopt_autos(nullptr);
        g.set_auto_halves(3);
        for (int st = 0; st < 24; st++) g.record_master_movement(kMasterFilter, st, st - 12);
        enaga::clock::set_tempo(240.0f);
        enaga::clock::start();
        last = -1, wrong = 0, seen = 0;
        for (int b = 0; b < 4000 && seen < 5 * 24; b++) {
            run(g, 0.005);
            const int at = g.master_step();
            if (at < 0 || at == last) continue;
            wrong += g.master_played(kMasterFilter) != at - 12 || (last >= 0 && at != (last + 1) % 24);
            last = at, seen++;
        }
        t.check("autos: a bar and a half, round and round", seen == 5 * 24 && wrong == 0);
        enaga::clock::stop();
        enaga::clock::set_tempo(120.0f);
        Groove::Autos old = kept;
        old.mark = 'A', old.halves = 8;
        g.adopt_autos(&old);
        t.check("autos: an older file, in bars", g.auto_halves() == 16 && g.master_movement(kMasterFilter, 17) == -39);
        g.adopt_autos(nullptr);
        g.own_autos();                                 // (two blocks of one bar, the first one's movements in both)
        t.check("autos: from the blocks' lengths, one after the other", g.auto_halves() == 4 && g.master_movement(kMasterFilter, 19) == -37);
        Groove fresh;
        fresh.init();
        fresh.own_autos();
        t.check("autos: none, 4 bars", fresh.auto_halves() == 8 && !fresh.has_autos());
    }

    // PENTE of the rolls (SON 4 of the drums): down, each hit softer; 64, all alike. The hits' loudness: kick energy.
    {
        double energy[3] = {};
        const int slopes[3] = {0, 64, 127};
        for (int pass = 0; pass < 3; pass++) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_step(kDrums, kKick, 0, true);
            g.set_param(kDrums, kKick, kRoll, 127);
            g.set_param(kDrums, kKick, kReverse, slopes[pass] - 64);
            run_clock(120.0f, 0);
            const Buffer out = channel(run(g, 0.13), 0);
            const size_t half = out.size() / 2;
            double a = 0, b = 0;
            for (size_t i = 0; i < out.size(); i++) (i < half ? a : b) += double(out[i]) * double(out[i]);
            energy[pass] = b / (a > 1e-12 ? a : 1e-12);   // the later half against the first
        }
        t.check("PENTE: down, the roll dies away; up, it swells", energy[0] < energy[1] && energy[1] < energy[2]);
    }

    // Synthesis settings: each drum's own and TRK 2-4's, changing the sound, recorded on the steps, kept in their file.
    {
        auto diff = [](const Buffer &a, const Buffer &b) {
            double d = 0;
            for (size_t i = 0; i < a.size() && i < b.size(); i++) d += std::fabs(double(a[i]) - double(b[i]));
            return d;
        };
        auto drum = [&](int k, int v, bool record) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_step(kDrums, kSnare, 0, true);
            if (record) g.record_synth(kDrums, kSnare, k, 0, v); else g.set_synth(kDrums, kSnare, k, v);
            run_clock(120.0f, 0);
            return channel(run(g, 0.25), 0);
        };
        const Buffer base = drum(0, 0, false);
        for (int k = 0; k < Groove::kDrumSynth; k++) {
            const int v = k == 1 ? -60 : 120;
            t.check("a drum's synthesis setting changes its sound", diff(base, drum(k, v, false)) > 1.0);
        }
        t.check("and recorded on the step, as much", diff(drum(2, 120, false), drum(2, 120, true)) < 1e-3 && diff(base, drum(3, 120, true)) > 1.0);
        Groove a;
        a.init();
        a.set_synth(kDrums, 3, 2, 55);
        a.set_synth(kDrums, 3, 1, -20);
        a.record_synth(kDrums, 3, 3, 5, 99);
        a.set_synth(kPad, 0, 6, 40);
        a.record_synth(kPad, 0, 7, 9, 77);
        a.synth_flush();
        Groove b;
        b.init();
        for (uint32_t i = 0; i < Groove::synth_bytes(); i++) b.synth_memory()[i] = a.synth_memory()[i];
        b.synth_adopt();
        t.check("the synthesis settings and their steps survive their file", b.synth_get(kDrums, 3, 2) == 55 && b.synth_get(kDrums, 3, 1) == -20 &&
                b.synth_movement(kDrums, 3, 3, 5) == 99 && b.synth_get(kPad, 0, 6) == 40 && b.synth_movement(kPad, 0, 7, 9) == 77 &&
                b.synth_movement(kPad, 0, 7, 10) == kNoMovement);
        // A note held on a pad while each SYNTHESE knob turns all the way (simon, on the oboe), every instrument of the
        // three engines: it never cuts out (no 30 ms with under a fifth of the one before, nor silent).
        for (int engine : {kBass, kPiano, kPad})
            for (int model = 0; model < kInstrumentCount[engine]; model++)
                for (int k = 0; k < Groove::kMelodicSynth; k++) {
                    Groove g;
                    g.init();
                    for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                    g.set_kind(kPad, engine);
                    g.set_instrument(kPad, model);
                    g.hit(kPad, 2, 100);                   // held (no release)
                    run_clock(120.0f, 0);
                    (void)run(g, 0.1);                     // its attack over
                    double before = rms(run(g, 0.03));
                    bool cut = before < 0.002;
                    int worst = -1;
                    for (int v = 0; v <= 127 && !cut; v += 8) {
                        if (k < kSoundSettings) g.set_sound(kPad, k, v); else g.set_synth(kPad, 0, k, v);
                        const double l = rms(run(g, 0.03));
                        if (l < 0.2 * before || l < 0.0005) cut = true, worst = v;
                        before = l;
                    }
                    if (cut) {
                        char what[112];
                        std::snprintf(what, sizeof what, "engine %d model %d held, setting %d turned: no cut (at %d)", engine, model, k, worst);
                        t.check(what, false);
                    }
                }
        // FILTRE of TRK 2-4 (1.1.1): an analog filter after the instrument; each type and its peak change the sound, safely.
        for (int engine : {kBass, kPiano, kPad}) {
            auto play = [&](int freq, int type, int reso, int env = 0) {
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                g.set_kind(kBass, engine);
                g.set_step(kBass, 0, 0, true);
                g.set_param(kBass, 0, kFilter, freq);
                g.set_strip(kBass, Groove::kLowCut, type);
                g.set_strip(kBass, Groove::kLowReso, reso);
                g.set_strip(kBass, Groove::kFilterEnv, env);
                run_clock(120.0f, 0);
                return channel(run(g, 0.5), 0);
            };
            const Buffer open = play(100, 0, 0);
            {
                const Buffer still = play(40, 0, 0), up = play(40, 0, 0, 64), down = play(70, 0, 0, -64);
                t.check("ENV FILTRE up: each note opens the filter", diff(still, up) > 0.3);
                t.check("ENV FILTRE down: each note closes it", diff(play(70, 0, 0), down) > 0.3);
                t.below("ENV FILTRE: never clips", peak(up), Limiter::kCeiling + 1e-4);
            }
            for (int type : {0, 64, 127}) {   // LP24 BP12 HP24: every choice its own sound
                const Buffer b = play(45, type, 0), c = play(45, type == 127 ? 0 : type == 0 ? 64 : 127, 0);
                char what[80];
                std::snprintf(what, sizeof what, "engine %d TYPE FILTRE %d: not the same as the next", engine, type);
                t.check(what, diff(b, c) > 0.1);
            }
            for (int type : {0, 64, 127})
                for (int reso : {0, 127}) {
                    const Buffer b = play(35, type, reso);
                    bool finite = true;
                    for (float x : b) finite = finite && std::isfinite(x);
                    char what[96];
                    std::snprintf(what, sizeof what, "engine %d FILTRE type %d reso %d: changes the sound, finite", engine, type, reso);
                    t.check(what, finite && diff(open, b) > 0.3);
                    std::snprintf(what, sizeof what, "engine %d FILTRE type %d reso %d: never clips", engine, type, reso);
                    t.below(what, peak(b), Limiter::kCeiling + 1e-4);
                }
        }
        // NAPPE (and CORDES) played very fast, each note at its own force: no click (simon). A note played again
        // while it sounds changed its level at once, and the many-notes gain stepped at each block: 26 clicks here.
        for (int model : {int(kPadPad), int(kPadStrings)}) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(kPad, model);
            Buffer all;
            unsigned seed = 1;
            for (int k = 0; k < 120; k++) {
                seed = seed * 1103515245u + 12345u;
                const int r = int((seed >> 16) % 8), v = 40 + int((seed >> 8) % 87);
                g.hit(kPad, r, v);
                const Buffer b = channel(run(g, 0.045), 0);
                all.insert(all.end(), b.begin(), b.end());
                g.release(kPad, r);
            }
            double worst = 0;
            for (size_t i = 2; i < all.size(); i++) worst = std::fmax(worst, std::fabs(double(all[i]) - 2.0 * all[i - 1] + all[i - 2]));
            char what[64];
            std::snprintf(what, sizeof what, "pad model %d played fast: no click", model);
            t.below(what, worst, model == kPadStrings ? 0.02 : 0.01);   // (CORDES a bowed saw since 1.7.6: brighter, its own wave's edges)
        }
        // NAPPE automations (simon: clicks): a held chord, VIBRATO / BRUIT / FILTRE moving at every step, and a knob
        // turned on it (RESO, ENV FILTRE, TYPE): every setting glides sample by sample, the delays filled before heard.
        for (int lane = 0; lane < 8; lane++) {   // (6, 7: VOYELLE, EVOLUTION)
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(kPad, kPadPad);
            Buffer all;
            if (lane < 3 || lane >= 6) {
                for (int r : {0, 2, 4}) { g.set_step(kPad, r, 0, true); g.record_movement(kPad, r, kLength, 0, 127); }
                for (int st = 0; st < 16; st++) {
                    const int v = (st * 53) % 128;
                    if (lane == 0) g.record_movement(kPad, 0, kFilter, st, v - 64);
                    else g.record_synth(kPad, 0, lane == 1 ? 6 : lane == 2 ? 8 : lane + 7, st, v);
                }
                enaga::clock::set_tempo(120.0f);
                enaga::clock::start();
                all = channel(run(g, 2.0), 0);
                enaga::clock::stop();
            } else {
                for (int r = 0; r < 4; r++) g.hit(kPad, r * 2, 110);
                all = channel(run(g, 0.5), 0);
                for (int k = 0; k < 128; k++) {
                    const int v = k < 64 ? k * 2 : 254 - k * 2;
                    if (lane == 3) g.set_strip(kPad, Groove::kLowReso, v);
                    else if (lane == 4) g.set_strip(kPad, Groove::kFilterEnv, v - 64);
                    else g.set_strip(kPad, Groove::kLowCut, v);
                    const Buffer b = channel(run(g, 0.02), 0);
                    all.insert(all.end(), b.begin(), b.end());
                }
            }
            char what[64];
            std::snprintf(what, sizeof what, "NAPPE setting %d moving: no click", lane);
            t.below(what, click_ratio(all), 25.0);
        }
        // PISTE is the same on every track (simon): each of its settings changes the drums, the bass, the pad and a
        // voice, stays finite, never much louder.
        {
            auto play = [](int track, int k, int v) {
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                if (track == kDrums) for (int st : {0, 4, 8, 12}) g.set_step(kDrums, kKick, st, true), g.set_step(kDrums, kHatClosed, st + 2, true);
                else g.set_step(track, 0, 0, true), g.record_movement(track, 0, kLength, 0, 127);
                if (k >= 0) g.set_strip(track, k, v);
                enaga::clock::set_tempo(120.0f);
                enaga::clock::start();
                const Buffer b = channel(run(g, 2.0), 0);
                enaga::clock::stop();
                return b;
            };
            const int ks[] = {Groove::kFreq, Groove::kLowReso, Groove::kFlanger, Groove::kLofi, Groove::kCrunch, Groove::kHache, Groove::kAutoPan};
            const int vs[] = {40, 120, 90, 110, 100, 60, 127};
            for (int track : {int(kDrums), int(kBass), int(kPad)}) {
                const Buffer dry = play(track, -1, 0);
                double top = 0;
                for (float x : dry) top = std::fmax(top, std::fabs(double(x)));
                int changed = 0;
                for (int i = 0; i < 7; i++) {
                    if (ks[i] == Groove::kFreq && track != kDrums) continue;   // (TRK 2-4: their FILTRE)
                    const Buffer wet = play(track, ks[i], vs[i]);
                    double d = 0, p = 0;
                    bool fine = true;
                    for (size_t j = 0; j < wet.size() && j < dry.size(); j++) d += std::fabs(double(wet[j] - dry[j])), p = std::fmax(p, std::fabs(double(wet[j]))), fine = fine && std::isfinite(wet[j]);
                    if (d > 1.0) changed++;
                    else std::printf("  PISTE track %d setting %d: no change (%f)\n", track, ks[i], d);
                    if (!fine || p > 1.5 * top + 0.1) { std::printf("  PISTE track %d setting %d: %f vs %f\n", track, ks[i], p, top); t.check("PISTE: finite, no louder", false); }
                }
                t.check("PISTE: every setting changes every track", changed >= (track == kDrums ? 7 : 6));
            }
            // BAISSE: the bass lower under the kick (the drums' lows followed), the same with it at 0.
            auto ducked = [](int amount, int squeeze = 0) {
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                for (int st : {0, 4, 8, 12}) g.set_step(kDrums, kKick, st, true);
                g.set_track_pan(kDrums, kPanMax), g.set_track_pan(kPad, -kPanMax);   // (POMPE hears the drums as they leave their track: the pad alone on the left)
                g.set_step(kPad, 0, 0, true), g.record_movement(kPad, 0, kLength, 0, 127);
                g.set_strip(kPad, Groove::kDuck, amount);
                g.set_tone(kPad, 0, squeeze);
                enaga::clock::set_tempo(120.0f);
                enaga::clock::start();
                const Buffer b = channel(run(g, 2.0), 0);
                enaga::clock::stop();
                double e = 0;
                for (float x : b) e += double(x) * x;
                return e;
            };
            {   // HACHE on a held pad chord, every length: swells, never a click
                for (int c = 1 - Groove::kChopChoices; c < Groove::kChopChoices; c++) {
                    if (c == 0) continue;
                    Groove g;
                    g.init();
                    for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                    for (int r : {0, 2, 4}) g.set_step(kPad, r, 0, true), g.record_movement(kPad, r, kLength, 0, 127);
                    g.set_strip(kPad, Groove::kHache, Groove::chop_middle(c));
                    enaga::clock::set_tempo(120.0f);
                    enaga::clock::start();
                    const Buffer b = channel(run(g, 2.0), 0);
                    enaga::clock::stop();
                    char what[48];
                    std::snprintf(what, sizeof what, "HACHE %d: no click", c);
                    t.below(what, click_ratio(b), 25.0);
                }
            }
            {   // HACHE NOIRE: silent before the next beat (simon: too much went through between)
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                for (int r : {0, 2, 4}) g.set_step(kPad, r, 0, true), g.record_movement(kPad, r, kLength, 0, 127);
                g.set_strip(kPad, Groove::kHache, Groove::chop_middle(2));
                g.set_param(kPad, 0, kReverb, 0);            // (the dry track: its reverb send is not cut)
                run_clock(120.0f, 0);
                const Buffer b = channel(run(g, 2.0), 0);
                enaga::clock::stop();
                double head = 0, tail = 0;
                for (long beat = 24000; beat + 24000 <= long(b.size()); beat += 24000)
                    for (long i = 0; i < 4800; i++) {
                        head += double(b[beat + 480 + i]) * b[beat + 480 + i];
                        tail += double(b[beat + 18000 + i]) * b[beat + 18000 + i];
                    }
                t.below("HACHE: the end of each beat near silence", tail / (head + 1e-12), 0.003);
            }
            {   // HACHE to the left: open on the off beat, silent on the beat; from one side to the other, no click
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                for (int r : {0, 2, 4}) g.set_step(kPad, r, 0, true), g.record_movement(kPad, r, kLength, 0, 127);
                g.set_strip(kPad, Groove::kHache, Groove::chop_middle(-2));
                g.set_param(kPad, 0, kReverb, 0);
                run_clock(120.0f, 0);
                Buffer b = channel(run(g, 2.0), 0);
                double on = 0, off = 0;
                for (long beat = 24000; beat + 24000 <= long(b.size()); beat += 24000)
                    for (long i = 0; i < 4800; i++) on += double(b[beat + 6000 + i]) * b[beat + 6000 + i], off += double(b[beat + 12480 + i]) * b[beat + 12480 + i];
                t.below("HACHE off the beat: near silence before it", on / (off + 1e-12), 0.003);
                b.clear();
                for (int k = 0; k < 12; k++) {
                    g.set_strip(kPad, Groove::kHache, Groove::chop_middle(k % 3 == 0 ? 3 : k % 3 == 1 ? -3 : 0));
                    const Buffer more = channel(run(g, 0.13), 0);
                    b.insert(b.end(), more.begin(), more.end());
                }
                enaga::clock::stop();
                t.below("HACHE from one side to the other: no click", click_ratio(b), 25.0);
                g.set_strip(kPad, Groove::kHache, -200);
                t.check("HACHE: as far left as right, its choices the same", g.strip_get(kPad, Groove::kHache) == -127 && Groove::chop_choice(-127) == 8 && Groove::chop_choice(Groove::chop_middle(-3)) == 3);
            }
            for (int c : {3, 5, 7}) {   // HACHE's triplets (simon, 25 Dec): 6, 12 and 24 a bar, each bar the same, still so 20 bars later, SWING or not
                const int each = c == 3 ? 16000 : c == 5 ? 8000 : 4000;
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                for (int r : {0, 2, 4}) g.set_step(kPad, r, 0, true), g.record_movement(kPad, r, kLength, 0, 127);
                g.set_strip(kPad, Groove::kHache, Groove::chop_middle(c)), g.set_param(kPad, 0, kReverb, 0);
                g.set_swing(70);
                run_clock(120.0f, 0);
                const Buffer b = channel(run(g, 44.0), 0);
                enaga::clock::stop();
                double open = 0, shut = 0;
                for (long bar : {1L, 20L})
                    for (long k = 0; k < 96000 / each; k++)
                        for (long i = 0; i < each / 8; i++) {
                            const long at = bar * 96000 + k * each + i - long(block - kHalfFrames);   // (run()'s clock is read at the end of a call)
                            const float on = b[size_t(at + each / 6)], off = b[size_t(at + each * 7 / 8)];
                            open += double(on) * on, shut += double(off) * off;
                        }
                char what[64];
                std::snprintf(what, sizeof what, "HACHE, triplets %d: on the bar, still so 20 bars later", c);
                t.below(what, shut / (open + 1e-12), 0.05);
            }
            const double plain = ducked(0), under = ducked(127);
            const double glued = ducked(0, 127), glued_under = ducked(127, 127);
            printf("  POMPE: %.1f dB, with COMPRESSE full %.1f dB\n", 10 * std::log10(under / plain), 10 * std::log10(glued_under / glued));
            t.check("POMPE: as deep with COMPRESSE", std::fabs(10 * std::log10((glued_under / glued) / (under / plain))) < 1.0);
            std::printf("  POMPE: %f -> %f\n", plain, under);
            t.check("POMPE: the pad lower under the kick", under < 0.8 * plain && under > 0.05 * plain);
        }
        // GUITARE's MARTEAU past 0.6: a bow, the string kept going while held (simon: a violin); plucked, it dies away.
        {
            auto tail = [](float hammer) {
                PianoVoice v;
                v.set_shape(hammer, 0.0f, 0.0f);
                v.start(220.0f, 0.8f, -1, 0.7f, 0.4f, 1.0f, 6);
                std::vector<float> b(48000 * 3, 0.0f);
                for (size_t at = 0; at < b.size(); at += 128) v.render_add(b.data() + at, 128);
                double e = 0, top = 0;
                for (size_t i = b.size() - 4800; i < b.size(); i++) e += double(b[i]) * b[i];
                for (float x : b) top = std::fmax(top, std::fabs(double(x)));
                return std::pair<double, double>(e, top);
            };
            const auto plucked = tail(0.0f), bowed = tail(1.0f);
            std::printf("  GUITARE after 3 s: plucked %.6f (peak %.3f), bowed %.6f (peak %.3f)\n", plucked.first,
                        plucked.second, bowed.first, bowed.second);
            t.check("GUITARE bowed keeps sounding while held", bowed.first > 4.0 * plucked.first);
            t.check("GUITARE bowed no louder than plucked", bowed.second < 1.1 * plucked.second);
        }
        // A note played an octave up keeps it over HAUTEUR: HAUTEUR turned moves it too (simon).
        {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.mark_octave(kBass, 0, 3, 1);
            const int before = g.step_value(kBass, 0, kPitch, 3);
            g.set_param(kBass, 0, kPitch, g.param(kBass, 0, kPitch) + 2);
            t.check("an octave mark follows HAUTEUR", g.step_value(kBass, 0, kPitch, 3) == before + 2 && g.octave_mark(kBass, 0, 3) == 1);
        }
        // Notes, track apart (simon, version 29): a note keeps its own length and pitch; the track's DUREE adds
        // steps or takes some off (0 as they are), its HAUTEUR transposes; a step without a length lasts as made, never the knob.
        {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_step(kBass, 0, 0, true);
            g.set_step(kBass, 0, 1, true);
            g.record_movement(kBass, 0, kLength, 0, 4);
            const bool own = g.length_units(kBass, 0, 0) == 4.0f && g.length_units(kBass, 0, 1) == float(kNoteLengthStart[kBass]);
            g.set_param(kBass, 0, kLength, -2);
            const bool half = g.length_units(kBass, 0, 0) == 2.0f && g.length_units(kBass, 0, 1) == 1.0f;
            g.set_param(kBass, 0, kLength, 4);
            const bool twice = g.length_units(kBass, 0, 0) == 8.0f && g.movement(kBass, 0, kLength, 0) == 4;
            t.check("DUREE adds to the notes' own lengths", own && half && twice);
            g.record_movement(kBass, 0, kPitch, 3, 7);
            g.set_param(kBass, 0, kPitch, 2);
            g.set_param(kDrums, kSnare, kReverb, 50);
            g.set_kit(kReverb, 10);
            const bool over = g.value_at(kDrums, kSnare, kReverb, -1) == 60 && g.param(kDrums, kSnare, kReverb) == 50;
            g.set_kit(kReverb, 0);
            t.check("the kit's knob goes over a drum's own, never erasing it", over && g.value_at(kDrums, kSnare, kReverb, -1) == 50);
            t.check("HAUTEUR transposes a note's own pitch", g.step_value(kBass, 0, kPitch, 3) == 9 && g.step_value(kBass, 0, kPitch, 4) == 2);
            static Song song;
            g.set_param(kBass, 0, kPitch, 5);
            g.save_to(song, 120);
            song.version = kSongVersionV28;
            song.params[kBass][0][kLength] = 6;                  // the old DUREE, twice as made (3)
            song.movements[kBass][0][kLength][0] = 4;
            song.movements[kBass][0][kPitch][2] = int8_t(kOctaveMarkV28 + 1);
            song.movements[kBass][0][kPitch][3] = 7;             // an old automation, HAUTEUR 5
            Groove h;
            h.init();
            t.check("a version 28 song keeps what it played", h.load_from(song, nullptr) && h.param(kBass, 0, kLength) == 0 &&
                    h.movement(kBass, 0, kLength, 0) == 8 && h.movement(kBass, 0, kLength, 1) == 6 && h.movement(kBass, 0, kLength, 2) == kNoMovement &&
                    h.step_value(kBass, 0, kPitch, 2) == 17 && h.step_value(kBass, 0, kPitch, 3) == 7);
        }
        // PEIGNE: the mix's lows always kept (simon): a 60 Hz tone hardly changed even at 127, a 1 kHz one combed.
        {
            auto low_left = [](int amount, double hz = 60.0) {
                Comb c;
                double e = 0;
                for (int b = 0; b < 400; b++) {
                    float l[64], r[64];
                    for (int i = 0; i < 64; i++) l[i] = r[i] = 0.3f * float(std::sin(6.2831853 * hz * double(b * 64 + i) / 48000.0));
                    c.process(l, r, 64, amount, 220.0f);
                    if (b > 200) for (int i = 0; i < 64; i++) e += double(l[i]) * l[i];
                }
                return e;
            };
            const double dry = low_left(0), full = low_left(127), hi_dry = low_left(0, 1050.0), hi_full = low_left(127, 1050.0);
            std::printf("  PEIGNE 127: 60 Hz %.3f of dry, 1050 Hz %.3f\n", full / dry, hi_full / hi_dry);
            t.check("PEIGNE 127: the lows kept", std::fabs(full - dry) < 0.15 * dry);
            t.check("PEIGNE 127: the mids combed", std::fabs(hi_full - hi_dry) > 0.3 * hi_dry);
        }
        // A voice pad's HAUTEUR and a drum's PAN go as far down as up (simon: HAUTEUR stopped at -4).
        {
            Groove g;
            g.init();
            g.set_param(kVoice, 0, kDrumPan, -64);
            g.set_param(kDrums, 0, kDrumPan, -64);
            t.check("HAUTEUR and PAN down to -64", g.param(kVoice, 0, kDrumPan) == -64 && g.param(kDrums, 0, kDrumPan) == -64);
            bool as_was = true;                       // (a song made before: the same pitch, bit for bit)
            for (int v = -64; v <= 64; v++) as_was = as_was && Groove::own_tune(v) == (1.0f / 64.0f) * float(v);
            t.check("HAUTEUR up to a semitone: as it was", as_was);
            t.check("HAUTEUR: 2, 3 and 4 semitones exact", std::fabs(Groove::own_tune(85) - 2.0f) < 1e-5f && std::fabs(Groove::own_tune(-106) + 3.0f) < 1e-5f && std::fabs(Groove::own_tune(127) - 4.0f) < 1e-5f);
            g.set_param(kVoice, 0, kDrumPan, -127), g.set_param(kVoice2, 0, kDrumPan, 127), g.set_param(kDrums, 0, kDrumPan, 127);
            g.record_movement(kVoice, 0, kDrumPan, 3, 127);
            static Song kept;
            g.save_to(kept, 120);
            static Groove again;
            again.init();
            int its = 0;
            const bool read = again.load_from(kept, &its);
            t.check("HAUTEUR to two tones, kept; a drum's PAN as it was", read && again.param(kVoice, 0, kDrumPan) == -127 && again.param(kVoice2, 0, kDrumPan) == 127 &&
                    again.movement(kVoice, 0, kDrumPan, 3) == 127 && again.param(kDrums, 0, kDrumPan) == 64);
        }
        // A drum's pad goes dark soon after its sound can't be heard any more (simon: a pad still lit says a note plays).
        {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            for (int r = 0; r < kRows; r++) g.hit(kDrums, r, 100);
            double lit = 0, heard = 0;
            for (int k = 0; k < 200; k++) {
                const Buffer b = run(g, 0.02);
                double m = 0;
                for (float x : b) m = std::fmax(m, std::fabs(double(x)));
                bool any = false;
                for (int r = 0; r < kRows; r++) any = any || g.row_sounding(kDrums, r);
                if (any) lit = 0.02 * (k + 1);
                if (m > 0.003) heard = 0.02 * (k + 1);
            }
            t.check("drum pads dark at most 0.5 s after the sound", heard > 0.1 && lit < heard + 0.5);
        }
        // A struck note held (METAL, MARIMBA, KALIMBA): it fades and ends on its own, never comes back (simon heard
        // KALIMBA go round), and its pad is lit while it sounds, not after.
        for (int model : {kPianoBells, kPianoMarimba, kPianoKalimba}) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_kind(kPiano, kPiano);
            g.set_instrument(kPiano, model);
            g.hit(kPiano, 3, 100);
            const Buffer b = channel(run(g, 1.0), 0);
            char what[80];
            std::snprintf(what, sizeof what, "struck model %d: its pad lit while it sounds", model);
            t.check(what, rms(b) > 0.001 && g.row_sounding(kPiano, 3));
            double before = 1e9;
            bool falls = true;
            for (int k = 0; k < 12; k++) {             // held 12 s: always softer (no new strike)
                const double now = rms(channel(run(g, 1.0), 0));
                falls = falls && (now <= before * 1.05 + 1e-6);
                before = now;
            }
            std::snprintf(what, sizeof what, "struck model %d held: only fades, then ends (pad dark)", model);
            t.check(what, falls && before < 1e-4 && !g.row_sounding(kPiano, 3));
            g.release(kPiano, 3);
        }
        // DURETE on the struck modes (METAL, MARIMBA, KALIMBA): clearly heard, not a trace (simon: nothing on KALIMBA).
        for (int model : {kPianoBells, kPianoMarimba, kPianoKalimba}) {
            auto note = [&](int v) {
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                g.set_kind(kBass, kPiano);
                g.set_instrument(kBass, model);
                g.set_step(kBass, 0, 0, true);
                g.set_synth(kBass, 0, 4, v);                   // DURETE
                run_clock(120.0f, 0);
                return channel(run(g, 0.5), 0);
            };
            const Buffer soft = note(0), hard = note(127);
            double sum = 0;
            for (float x : soft) sum += std::fabs(double(x));
            char what[64];
            std::snprintf(what, sizeof what, "DURETE heard on struck model %d", model);
            t.check(what, sum > 0.0 && diff(soft, hard) / sum > 0.25);
        }
        // METAL, a struck metal: INHARMONIE goes from the bar to the tube, the bell and the plate, each another sound at
        // about the same level (simon: room when the settings are pushed), and let go it rings on, then ends.
        {
            auto metal = [&](int v, bool let_go) {
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                g.set_instrument(kPiano, kPianoBells);
                g.set_synth(kPiano, 0, kSoundSettings + 5, v);  // INHARMONIE
                g.hit(kPiano, 0, 110);
                Buffer b = channel(run(g, 0.5), 0);
                if (let_go) {
                    g.release(kPiano, 0);
                    b = channel(run(g, 0.2), 0);
                    run(g, 8.0);
                    t.check("METAL let go: ends", !g.row_sounding(kPiano, 0));
                }
                return b;
            };
            const Buffer shapes[4] = {metal(0, false), metal(42, false), metal(85, false), metal(127, false)};
            double lo = 1e9, hi = 0;
            for (int k = 0; k < 4; k++) {
                lo = std::fmin(lo, rms(shapes[k])), hi = std::fmax(hi, rms(shapes[k]));
                double sum = 0;
                for (float x : shapes[k]) sum += std::fabs(double(x));
                if (k) t.check("METAL: each shape its own sound", diff(shapes[k - 1], shapes[k]) / sum > 0.4);
            }
            t.check("METAL: the shapes about as loud", lo > 0.0 && hi / lo < 1.5);
            // In tune down low too (two_cos: its resonators were 85 cents flat two octaves down).
            Groove low;
            low.init();
            for (int tr = 0; tr < kTrackCount; tr++) low.clear_track(tr);
            low.set_instrument(kPiano, kPianoBells);
            low.set_octave(kPiano, -2);
            low.hit(kPiano, 0, 110);
            const Buffer b = channel(run(low, 2.0), 0);
            double best = -1.0, cents = 0.0;
            for (int c = -120; c <= 120; c += 5) {              // where its sound is the strongest, around C2
                const double w = 2.0 * 3.14159265358979 * 65.4064 * std::pow(2.0, c / 1200.0) / 48000.0;
                double re = 0, im = 0;
                for (size_t i = 0; i < b.size(); i++) re += b[i] * std::cos(w * double(i)), im += b[i] * std::sin(w * double(i));
                if (re * re + im * im > best) best = re * re + im * im, cents = c;
            }
            t.check("METAL: a low note in tune", std::fabs(cents) <= 10.0);
            t.check("METAL let go: rings on", rms(metal(0, true)) > 0.25 * rms(shapes[0]));
        }
        // The three engines of TRK 2: each new setting changes the sound, none louder.
        for (int engine : {kBass, kPiano, kPad}) {
            auto note = [&](int k, int v) {
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                g.set_kind(kBass, engine);
                g.set_step(kBass, 0, 0, true);
                g.set_param(kBass, 0, kEcho, 24), g.set_param(kBass, 0, kReverb, 40);   // (as the piano started before 1.1.1: the same room whatever the defaults)
                if (v) g.set_synth(kBass, 0, k, v);
                run_clock(120.0f, 0);
                return channel(run(g, 0.5), 0);
            };
            const Buffer plain = note(4, 0);
            double peak = 0;
            for (float x : plain) peak = std::fmax(peak, std::fabs(double(x)));
            t.check("an engine plays", peak > 0.001);
            int changed = 0;
            for (int k = 4; k < Groove::kMelodicSynth; k++) {
                const Buffer b2 = note(k, 127);
                double p2 = 0;
                bool finite = true;
                for (float x : b2) p2 = std::fmax(p2, std::fabs(double(x))), finite = finite && std::isfinite(x);
                changed += diff(plain, b2) > 0.5;
                if (!finite || p2 > 1.2 * peak + 0.25) {   // (0.25: the safety low cut takes a little off the plain note's first peak)
                    std::printf("  LOUD engine %d k %d: %f vs %f\n", engine, k, p2, peak); t.check("a synthesis setting is finite and no louder", false); }
            }
            std::printf("  engine %d: %d of %d new settings change the sound\n", engine, changed, Groove::kMelodicSynth - 4);
            t.check("most of an engine's new settings change its sound", changed >= 6);
        }
    }

    // The CHOEUR's VOYELLE is a formant filter: recorded per step it moves the sound, no louder, no click, and at 0 it is as made.
    {
        auto sung = [&](int still, bool moving) {
            enaga::clock::stop();
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(kPad, kPadChoir);
            const int k = kSoundSettings + 9;
            g.set_synth(kPad, 0, k, still);
            if (moving) for (int st = 0; st < 16; st++) g.record_synth(kPad, 0, k, st, st % 2 ? 127 : 0);
            run_clock(120.0f, 0);
            for (int r : {0, 2, 4}) g.hit(kPad, r, 110);
            return channel(run(g, 2.0), 0);
        };
        const Buffer plain = sung(0, false), moved = sung(0, true);
        // (clicks looked for once the attack has settled: a click is measured against the sound around it)
        const Buffer still_on = slice(plain, 24000, 96000), moved_on = slice(moved, 24000, 96000);
        double apart = 0;
        for (size_t i = 0; i < plain.size(); i++) apart += std::fabs(double(plain[i]) - double(moved[i]));
        t.above("CHOEUR: VOYELLE recorded per step moves the sound", apart, 1.0);
        t.below("CHOEUR: VOYELLE never much louder", peak(moved), 1.3 * peak(plain) + 0.05);
        t.below("CHOEUR: VOYELLE automated doesn't click", click_ratio(moved_on), 1.5 * click_ratio(still_on) + 1.0);
        for (int v : {32, 64, 95, 127}) t.below("CHOEUR: each vowel about as loud", rms(sung(v, false)), 1.5 * rms(plain));
    }

    // A note paused on its own: the snare stays quiet, the kick plays.
    {
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        for (int st = 0; st < 16; st++) { g.set_step(kDrums, kKick, st, true); g.set_step(kDrums, kSnare, st, true); }
        g.set_row_paused(kDrums, kSnare, true);
        run_clock(120.0f, 0);
        (void)run(g, 0.4);
        t.check("a paused note plays nothing, the others do", g.fired(kDrums, kSnare) == 0 && g.fired(kDrums, kKick) > 0);
        g.resume_all();
        (void)run(g, 0.4);
        t.check("a paused note plays again once resumed", g.fired(kDrums, kSnare) > 0);
    }

    // A track paused: its notes stay quiet, the playhead goes on; resumed, it plays again.
    {
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        for (int st = 0; st < 16; st++) g.set_step(kDrums, kKick, st, true);
        g.set_paused(kDrums, true);
        run_clock(120.0f, 0);
        (void)run(g, 0.4);
        t.check("a paused track plays nothing", g.fired(kDrums, kKick) == 0);
        g.resume_all();
        (void)run(g, 0.4);
        t.check("and again once resumed", g.fired(kDrums, kKick) > 0);
    }

    // A version 25 song (0-32, pans +-16) is read as 0-127, pans +-64: the same settings, finer.
    {
        static Song v25;
        Groove a;
        a.init();
        a.save_to(v25, 100);
        v25.version = 25;
        v25.volume = 26;
        v25.track_volume[kBass] = 16;
        v25.track_pan[kBass] = -16;
        v25.params[kVoice3][2][kDrumPan] = 8;               // a loop's HAUTEUR: 8 semitones
        v25.params[kDrums][kSnare][kDrumGain] = 26;
        v25.params[kBass][0][kEcho] = 32;
        v25.movements[kBass][0][kEcho][4] = 16;
        v25.sounds[kPad][1] = 8;
        v25.master[kMasterFilter] = -16;
        v25.master[kMasterCrush] = 16;
        v25.more_master[kMasterVerbSize - kMasterCount] = 0;   // (16 as made)
        Groove b;
        b.init();
        t.check("a version 25 song is read", b.load_from(v25, nullptr));
        t.check("volumes 0-127", b.volume() == 103 && b.track_volume(kBass) == 64 && b.param(kDrums, kSnare, kDrumGain) == 103);
        t.check("pans and HAUTEUR +-64", b.track_pan(kBass) == -64 && b.param(kVoice3, 2, kDrumPan) == 64);   // (8 semitones: now as far as a correction goes)
        t.check("amounts and movements", b.param(kBass, 0, kEcho) == 127 && b.movement(kBass, 0, kEcho, 4) == 64 && b.sound(kPad, 1) == 32);
        t.check("global effects", b.master(kMasterFilter) == -64 && b.master(kMasterCrush) == 64 && b.master(kMasterVerbSize) == 64);
    }

    // Each voice its own sound: one recorded into VOIX 2 is heard there only.
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        float *two = g.voice_frames(1);
        for (uint32_t i = 0; i < 48000; i++) two[i] = 0.5f * std::sin(6.2831853f * 440.0f * float(i) / 48000.0f);
        uint32_t starts[kRows];
        for (int r = 0; r < kRows; r++) starts[r] = uint32_t(r) * 6000u;
        g.set_slices(starts, 1);
        g.set_voice_length(48000, 1);
        for (int v = 0; v < kVoiceTracks; v++) {
            g.hit(kVoiceTrack[v], 5, 110);
            const double level = rms(channel(run(g, 0.1), 0));
            g.release(kVoiceTrack[v], 5);
            (void)run(g, 2.0);
            char what[64];
            std::snprintf(what, sizeof what, "voice %d %s", v + 1, v == 1 ? "plays its own sound" : "stays silent");
            if (v == 1) t.above(what, level, 0.01);
            else t.below(what, level, 1e-4);
        }
        // A pad held while its row plays again (a step of the song on the same row): letting the pad go ends both
        // voices. The pad's own used to stay held for ever, silent at the sound's end and costing its grains.
        g.set_param(kVoice2, 0, kFx1, 100);              // GRAIN
        g.hit(kVoice2, 5, 110);
        (void)run(g, 0.05);
        g.hit(kVoice2, 5, 110);                          // the row again, the pad still down
        (void)run(g, 0.05);
        t.check("a pad held, its row played again: two voices", g.voices_sounding(1) == 2);
        g.release(kVoice2, 5);
        (void)run(g, 6.0);
        t.check("the pad let go: no voice left going", g.voices_sounding(1) == 0);
        g.set_param(kVoice2, 0, kFx1, 0);
    }

    // A muted track plays nothing; kept with the song.
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_muted(kDrums, true);
        g.set_step(kDrums, kKick, 0, true);
        run_clock(120.0f, 0);
        t.below("a muted drum's sequencer is silent", rms(channel(run(g, 0.4), 0)), 1e-4);
        enaga::clock::stop();
        g.hit(kDrums, kKick, 127);
        t.above("but its pads still play", rms(channel(run(g, 0.2), 0)), 0.01);
        g.set_muted(kDrums, false);
        g.hit(kDrums, kKick, 127);
        t.above("heard again", rms(channel(run(g, 0.2), 0)), 0.01);
        g.set_muted(kBass, true);
        Song song;
        g.save_to(song, 100);
        Groove h;
        t.check("the mutes are kept", h.load_from(song, nullptr) && h.muted(kBass) && !h.muted(kDrums));
    }

    // The undo list: a state goes back into its own block, live or not, and leaves the other's notes and the mutes.
    {
        enaga::clock::stop();
        auto held = std::make_unique<Groove>();
        Groove &g = *held;
        t.check("undo: init", g.init());
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_step(kDrums, kKick, 0, true);
        g.set_master(kMasterKey, 2);
        auto first = std::make_unique<Song>(), again = std::make_unique<Song>();
        g.save_to(*first, 100);
        g.set_step(kDrums, kKick, 4, true);
        g.record_movement(kDrums, kKick, kPitch, 4, 9);
        g.select_block(1);
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_step(kDrums, kSnare, 3, true);
        g.set_master(kMasterKey, 5);
        g.set_muted(kBass, true);
        t.check("undo in a block that isn't live", g.load_from(*first, nullptr, 0) && g.block() == 1);
        t.check("the live block keeps its notes", g.step(kDrums, kSnare, 3) && !g.step(kDrums, kKick, 0));
        t.check("its NOTE and the mutes too", g.master(kMasterKey) == 5 && g.muted(kBass));
        g.save_head(*again, 100, 0);
        for (int tr = 0; tr < kTrackCount; tr++) g.save_movements(*again, tr, 0);
        for (int m = 0; m < kMelodicCount; m++) g.save_pages(*again, m, 0);
        again->mutes = first->mutes;
        t.check("read again, that block is as it was", __builtin_memcmp(again.get(), first.get(), sizeof(Song)) == 0);
        g.select_block(0);
        t.check("and so it plays", g.step(kDrums, kKick, 0) && !g.step(kDrums, kKick, 4) && g.master(kMasterKey) == 2 &&
                g.movement(kDrums, kKick, kPitch, 4) == kNoMovement);
    }

    // The instruments (OK): each of the pad's and the piano's plays its note, and stops once let go.
    {
        enaga::clock::stop();
        struct Case { int track, model; const char *name; double hz; };   // hz 0: rich, just heard; -1: short
        const Case cases[] = {
            {kPiano, kPianoAcoustic, "acoustic piano", 0}, {kPiano, kPianoRhodes, "rhodes", 523.3},
            {kPiano, kPianoCymbalum, "cymbalum", -1}, {kPiano, kPianoBells, "bells", 0},
            {kPiano, kPianoMarimba, "marimba", -1}, {kPiano, kPianoKalimba, "kalimba", 523.3},
            {kPiano, kPianoGuitar, "guitar", 523.3},
            {kPad, kPadPad, "pad", 0}, {kPad, kPadStrings, "strings", 0}, {kPad, kPadCello, "cello", 0}, {kPad, kPadOrgan, "organ", 261.6},
            {kPad, kPadChoir, "choir", 0}, {kPad, kPadFlute, "flute", 261.6}, {kPad, kPadShaku, "shaku", 261.6}, {kPad, kPadClarinet, "clarinet", 523.3},
            {kPad, kPadOboe, "oboe", 261.6}, {kPad, kPadSax, "sax", 261.6},
        };
        for (const Case &c : cases) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            for (int r = 0; r < kRows; r++) g.set_param(c.track, r, kEcho, 0), g.set_param(c.track, r, kReverb, 0);
            g.set_instrument(c.track, c.model);
            g.hit(c.track, 5, 110);                      // DO: 523 Hz on the piano, 262 on the pad
            const Buffer held = channel(run(g, 1.2), 0);
            char what[64];
            std::snprintf(what, sizeof what, "the %s plays its note", c.name);
            if (c.hz < 0) t.above(what, rms(slice(held, 0, 9600)), 0.01);   // short: heard at once, gone soon
            else if (c.hz > 0) t.near(what, pitch(slice(held, 28800, 36000)), c.hz, c.hz * 0.02);
            else t.above(what, rms(slice(held, 28800, 57600)), 0.01);   // too rich to count its waves
            g.release(c.track, 5);
            (void)run(g, 4.0);
            std::snprintf(what, sizeof what, "the %s stops once let go", c.name);
            t.below(what, rms(channel(run(g, 0.2), 0)), 1e-4);
        }
    }

    // simon's crash: 4 tracks playing, CORDES on the pad, chords of all 8 notes, changing instruments while it
    // plays; then everything at once (every voice, grains, loops, effects). It must go on, and not too slowly.
    {
        Groove g;
        g.init();
        g.load_default_beat();
        for (int st = 0; st < kSteps; st += 2)
            for (int r = 0; r < kRows; r++) g.set_step(kPad, r, st, true), g.set_step(kPiano, r, st, true);
        for (int st = 0; st < kSteps; st++) g.set_step(kBass, st % kRows, st, true);
        g.set_instrument(kPad, kPadStrings);
        run_clock(180.0f, 0);
        bool fine = true;
        for (int round = 0; round < 40 && fine; round++) {
            g.set_instrument(kPad, round % kPadModelCount);
            g.set_instrument(kPiano, round % kPianoModelCount);
            g.set_instrument(kDrums, round % kKitCount);
            g.set_param(kPad, 0, kFx2, round % 3 == 0 ? 7 : 0);   // ARPEGE now and then
            const Buffer out = run(g, 0.25);
            for (float x : out) fine = fine && x == x && x < 50.0f && x > -50.0f;
        }
        t.check("4 tracks, CORDES, chords, instruments changed while playing: no crash, no blow-up", fine);
        // Everything at once: the voices with sounds, every row on every step, grains and loops.
        for (int v = 0; v < kVoiceTracks; v++) {
            for (uint32_t i = 0; i < 48000; i++) g.voice_frames(v)[i] = float(0.3 * std::sin(i * 0.05));
            uint32_t cuts[kRows] = {0, 6000, 12000, 18000, 24000, 30000, 36000, 42000};
            g.set_slices(cuts, v);
            g.set_voice_length(48000, v);
        }
        for (int r = 0; r < kRows; r++) {
            for (uint32_t i = 0; i < 48000; i++) g.loop_frames(r)[i] = float(0.3 * std::sin(i * 0.03));
            g.set_loop_length(r, 48000);
        }
        for (int tr = 0; tr < kTrackCount; tr++)
            for (int st = 0; st < kSteps; st++)
                for (int r = 0; r < kRows; r++) g.set_step(tr, r, st, true);
        g.set_param(kVoice2, 0, kFx1, 10);
        g.set_param(kVoice2, 0, kFx2, 10);
        g.set_param(kVoice, 0, kFx1, 10);
        g.set_param(kVoice, 0, kReverb, 10);
        g.set_instrument(kPad, kPadStrings);
        g.set_instrument(kPiano, kPianoAcoustic);
        g.set_master(kMasterCrush, 5);
        g.set_master(kMasterStutter, 5);
        const auto t0 = std::chrono::steady_clock::now();
        const Buffer all = run(g, 4.0);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        bool ok = true;
        for (float x : all) ok = ok && x == x;
        t.check("everything at once: still sound, no NaN", ok);
        t.below("everything at once: never clips (the limiter)", peak(all), Limiter::kCeiling + 1e-4);
        {   // the limiter comes back up whatever the burst before it, cut short or dying away (simon: the whole song stayed low)
            int low = 0;
            float loudest = 0.0f;
            uint32_t seed = 1;
            for (int k = 0; k < 400; k++) {
                Limiter limiter;
                const float hz = k & 1 ? 60.0f : 100.0f + 7.0f * float(k), burst = 1.5f + float(k % 7), length = 200.0f + 7.0f * float(k);
                float last = 0.0f;
                for (int b = 0; b < 400; b++) {
                    float l[kJobFrames], r[kJobFrames];
                    for (uint32_t i = 0; i < kJobFrames; i++) {
                        const float n = float(b * int(kJobFrames) + int(i));
                        seed = seed * 1664525u + 1013904223u;
                        const float hit = k & 2 ? float(int32_t(seed)) / 2147483648.0f : std::sin(6.2831853f * hz * n / 48000.0f);
                        const float env = k & 4 ? std::exp(-n / length) : n < length ? 1.0f : 0.0f;
                        l[i] = r[i] = 0.5f * std::sin(6.2831853f * 220.0f * n / 48000.0f) + burst * env * hit;
                    }
                    limiter.process(l, r, kJobFrames);
                    if (b >= 390) for (float x : l) last = std::fmax(last, std::fabs(x));
                    for (float x : l) loudest = std::fmax(loudest, std::fabs(x));
                }
                low += last < 0.49f;
            }
            t.check("the limiter: back up after any burst", low == 0);
            t.below("the limiter: never past its ceiling", loudest, Limiter::kCeiling + 1e-4);
        }
        {   // the free tracks: all three as the heaviest engine (NAPPE, its strings and its sax), all at once
            Groove h;
            h.init();
            for (int tr = 0; tr < kTrackCount; tr++)
                for (int st = 0; st < kSteps; st++)
                    for (int r = 0; r < kRows; r++) h.set_step(tr, r, st, true);
            const auto a0 = std::chrono::steady_clock::now();
            (void)run(h, 2.0);
            const double usual = std::chrono::duration<double>(std::chrono::steady_clock::now() - a0).count();
            h.set_kind(kBass, kPad);
            h.set_kind(kPiano, kPad);
            h.set_instrument(kBass, kPadStrings);
            h.set_instrument(kPad, kPadSax);
            h.set_instrument(kPiano, kPadStrings);
            const auto b0 = std::chrono::steady_clock::now();
            const Buffer three = run(h, 2.0);
            const double heavy = std::chrono::duration<double>(std::chrono::steady_clock::now() - b0).count();
            std::printf("  (3 NAPPE tracks: %.2fx the usual song's time)\n", heavy / usual);
            bool fine = true;
            for (float x : three) fine = fine && x == x;
            t.check("three NAPPE tracks at once: no NaN", fine);
            t.below("three NAPPE tracks at once: never clips", peak(three), Limiter::kCeiling + 1e-4);
        }
        // (Version 1.1.1: the pad and piano start dry, so the plain mix is quieter, and a high-pass taking the bass away lets
        // the master's limiter go: a fixed floor, below what the plain mix measured with their old echo and reverb, 0.52.)
        const double plain_level = std::fmax(rms(run(g, 0.8)), 0.45);
        for (int p : {int(kMasterFilter), int(kMasterCrush), int(kMasterStutter), int(kMasterDub), int(kMasterComp),
                      int(kMasterLimit), int(kMasterLow), int(kMasterHigh), int(kMasterVowel), int(kMasterRadio),
                      int(kMasterVinyl), int(kMasterCombNote), int(kMasterTranspose), int(kMasterLength)})
            for (int v : {kMasterMin[p], kMasterMax[p], 4, 16, 28}) {   // each global effect, all the way, and changing
                g.set_master(kMasterCrush, 0);
                g.set_master(kMasterStutter, 0);
                g.set_master(p, v);
                const Buffer out = run(g, 0.4);
                char what[64];
                std::snprintf(what, sizeof what, "global effect %d at %d: never clips", p, v);
                t.below(what, peak(out), Limiter::kCeiling + 1e-4);
                bool fine = true;
                for (float x : out) fine = fine && x == x;
                std::snprintf(what, sizeof what, "global effect %d at %d: no NaN", p, v);
                t.check(what, fine);
                if (p == kMasterComp || p == kMasterLow || p == kMasterHigh || p == kMasterDub) continue;
                std::snprintf(what, sizeof what, "global effect %d at %d: not louder (headphones)", p, v);
                t.below(what, rms(out), 1.25 * plain_level);
            }
        for (int p = kMasterVowel; p < kMasterAll; p++) g.set_master(p, master_start(p));
        g.set_master(kMasterFilter, 0);
        g.set_master(kMasterDub, 0);
        for (int p : {int(kMasterComp), int(kMasterLimit), int(kMasterLow), int(kMasterHigh)}) g.set_master(p, 0);
        for (int model : {int(kFlute), int(kClarinet), int(kOboe), int(kSax), int(kShaku)})   // blown tubes: in tune, sounding
            for (float hz : {65.4f, 130.8f, 261.6f, 523.3f}) {
                WindVoice v;   // a fresh tube each time (its two lines are never freed: a test)
                const bool ready = v.init();
                Buffer b(48000, 0.0f);
                v.start(model, hz, 0.8f, 30000, 0.7f, 1.0f, 1.0f);
                for (size_t i = 0; i < b.size(); i += 64) {
                    if (!v.half()) { v.render_add(b.data() + i, 64); continue; }
                    float low[32] = {};                // (made at 24 kHz: each frame twice)
                    v.render_add(low, 32);
                    for (size_t k = 0; k < 64; k++) b[i + k] = low[k / 2];
                }
                char what[80];
                std::snprintf(what, sizeof what, "wind %d at %.0f Hz sounds", model, double(hz));
                t.above(what, rms(slice(b, 12000, 24000)), 0.01);
                std::snprintf(what, sizeof what, "wind %d at %.0f Hz in tune", model, double(hz));
                const double want = (model == kFlute && hz < 70) || model == kClarinet ? 2 * hz : hz;   // too low for a flute: an octave up; the clarinet an octave up (where it sings, simon)
                t.near(what, pitch(slice(b, 12000, 20000)), want, want * 0.03);
                std::snprintf(what, sizeof what, "wind %d at %.0f Hz not too loud", model, double(hz));
                t.below(what, peak(b), 0.9);
                (void)ready;
            }
        for (int model = 0; model < kBassModelCount; model++) {   // the bass played again, held or let go: no jump
            // The basses run at BassVoice::rate() (24 kHz) in blocks of half the engine's: the frames below are
            // the 48 kHz times divided by k, so the windows land at the same moments of the note.
            constexpr int k = int(ENAGA_SAMPLE_RATE / BassVoice::rate()), blk = ENAGA_BLOCK_FRAMES / k;
            static BassVoice b;
            b.set_model(model);
            b.set_cutoff(0.5f);
            b.set_shape(0.045f, 0.16f, model < 4 ? 0.0f : 1.0f);   // (CLAQUE at 0: its distorted attack is steep on purpose, below)
            static float buf[24000];
            for (float &x : buf) x = 0.0f;
            b.note_on(65.4f, 1.0f);
            for (int i = 0; i < 9600 / k; i += blk) b.render_add(buf + i, blk);
            b.note_off();
            for (int i = 9600 / k; i < 9792 / k; i += blk) b.render_add(buf + i, blk);
            b.note_on(98.0f, 1.0f);
            for (int i = 9792 / k; i < 24000 / k; i += blk) b.render_add(buf + i, blk);
            double steady = 0, jump = 0;
            for (int i = 4001 / k; i < 9000 / k; i++) steady = std::fmax(steady, std::fabs(buf[i] - buf[i - 1]));
            for (int i = 9790 / k; i < 10100 / k; i++) jump = std::fmax(jump, std::fabs(buf[i] - buf[i - 1]));
            char what[64];
            std::snprintf(what, sizeof what, "bass %d played again: no click", model);
            // (8B BASSE: its resonant sweep opens bright at each note, smooth swings to 0.031 a frame; its filter goes on
            // through the new note and rings out after the last one: no step, see the second differences)
            t.below(what, jump, std::fmax(steady * 1.6, (model == kBassChip ? 0.02 : 0.012) * k));
            b.note_off();
            for (int i = 0; i < 24000 / k; i += blk) b.render_add(buf, blk);
            if (model < 4) {                           // with CLAQUE: no steeper than that attack from silence
                double start[2] = {};
                for (int again = 0; again < 2; again++) {
                    static BassVoice c;
                    c = BassVoice{};
                    c.set_model(model), c.set_cutoff(0.5f), c.set_shape(0.045f, 0.16f, 2.0f);
                    for (float &x : buf) x = 0.0f;
                    if (again) c.note_on(98.0f, 1.0f);
                    for (int i = 0; i < 9600 / k; i += blk) c.render_add(buf + i, blk);
                    if (again) c.note_off();
                    for (int i = 9600 / k; i < 9792 / k; i += blk) c.render_add(buf + i, blk);
                    c.note_on(98.0f, 1.0f);
                    for (int i = 9792 / k; i < 12000 / k; i += blk) c.render_add(buf + i, blk);
                    for (int i = 9790 / k; i < 11000 / k; i++) start[again] = std::fmax(start[again], std::fabs(buf[i] - buf[i - 1]));
                }
                std::snprintf(what, sizeof what, "bass %d played again, CLAQUE: no steeper than its attack", model);
                t.below(what, start[1], 1.25 * start[0]);
            }
        }
        for (int model = 0; model < kPianoModelCount; model++) {   // TRK 3 struck hard again while ringing: no jump
            PianoVoice v;
            float buf[2048] = {};
            v.start(440.0f, 1.0f, -1, 1.0f, 1.0f, 1.0f, model);
            v.render_add(buf, 1000);
            v.start(440.0f, 1.0f, -1, 1.0f, 1.0f, 1.0f, model);
            v.render_add(buf + 1000, 1048);
            float worst = 0.0f, typical = 0.0f;
            for (int i = 990; i < 1010; i++) worst = std::fmax(worst, std::fabs(buf[i + 1] - buf[i]));
            for (int i = 1100; i < 2000; i++) typical = std::fmax(typical, std::fabs(buf[i + 1] - buf[i]));
            char what[64];
            std::snprintf(what, sizeof what, "piano model %d struck again: no click", model);
            t.check(what, worst <= typical * 1.2f + 1e-3f);
        }
        {                                             // the mastering on its own: soft then loud
            auto level = [](int comp, int limit, int low, size_t from, size_t to) {
                static float l[48000], r[48000];
                for (int i = 0; i < 48000; i++) l[i] = r[i] = float((i < 24000 ? 0.05 : 0.5) * std::sin(i * 0.05));
                Mastering m;
                for (int i = 0; i < 48000; i += 64) m.process(l + i, r + i, 64, low, 0, comp, limit);
                double sum = 0.0;
                for (size_t i = from; i < to; i++) sum += double(l[i]) * l[i];
                return std::sqrt(sum / double(to - from));
            };
            const double plain = level(0, 0, 0, 36000, 48000) / level(0, 0, 0, 12000, 24000);
            const double squeezed = level(127, 0, 0, 36000, 48000) / level(127, 0, 0, 12000, 24000);
            t.check("COMPRESSEUR: loud and soft closer", squeezed < 0.6 * plain);
            t.below("SATURATION: never louder (soft part)", level(0, 127, 0, 12000, 24000), 1.05 * level(0, 0, 0, 12000, 24000));
            t.below("SATURATION: never louder (loud part)", level(0, 127, 0, 36000, 48000), 1.05 * level(0, 0, 0, 36000, 48000));
            t.near("off: as it was", level(0, 0, 0, 12000, 24000), 0.05 / std::sqrt(2.0), 0.002);
            auto edge = [](int limit, double amp = 0.5) {   // the sine's roughness: harmonics added
                static float l[48000], r[48000];
                for (int i = 0; i < 48000; i++) l[i] = r[i] = float(amp * std::sin(i * 0.05));
                Mastering m;
                for (int i = 0; i < 48000; i += 64) m.process(l + i, r + i, 64, 0, 0, 0, limit);
                double d = 0.0, a = 0.0;   // second difference against the level: a pure sine keeps 0.05^2
                for (int i = 24000; i < 47998; i++) d += std::fabs(l[i + 2] - 2.0 * l[i + 1] + l[i]), a += std::fabs(l[i + 1]);
                return d / a;
            };
            t.above("SATURATION pushed: grain (harmonics)", edge(127), 1.5 * edge(0));
            t.near("SATURATION at 0: clean", edge(0), 0.0025, 0.0003);
            // (heard from its first quarter and more at each, simon: nothing until half way; the lows mostly kept out of it)
            auto grain = [](int limit, double amp = 0.15) {                    // what a sine's fit leaves, against the whole
                static float l[48000], r[48000];
                for (int i = 0; i < 48000; i++) l[i] = r[i] = float(amp * std::sin(i * 0.05));
                Mastering m;
                for (int i = 0; i < 48000; i += 64) m.process(l + i, r + i, 64, 0, 0, 0, limit);
                double s = 0.0, c = 0.0, all = 0.0;
                const int n = int(100.0 * 2.0 * 3.14159265358979 / 0.05);
                for (int i = 48000 - n; i < 48000; i++) s += l[i] * std::sin(i * 0.05), c += l[i] * std::cos(i * 0.05), all += double(l[i]) * l[i];
                return std::sqrt(std::fmax(0.0, 1.0 - 2.0 * (s * s + c * c) / (n * all)));
            };
            std::printf("  SATURATION's grain at each quarter: %.3f %.3f %.3f %.3f\n", grain(32), grain(64), grain(96), grain(127));
            t.above("SATURATION: heard from the first quarter", grain(32, 0.3), 0.02);   // (a loud sound; half as loud, at each quarter:)
            t.check("SATURATION: more at each quarter", grain(64) > 1.3 * grain(32) && grain(96) > 1.05 * grain(64) && grain(127) > grain(96));
            t.above("SATURATION at the top: heard on a soft sound too", edge(127, 0.1), 1.2 * edge(0, 0.1));
        }
        std::printf("  everything at once: 4 s of audio in %.3f s on this PC\n", seconds);
    }

    // ON / OFF recorded on the song's steps: what the step says, else the track's own; kept with the song; a
    // version 16 song comes back without any.
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        g.record_mute(kBass, 4, true);
        t.check("ON / OFF on a step: recorded", g.has_mute_movements(kBass) && !g.has_mute_movements(kDrums) &&
                                                   !g.muted_now(kBass));
        static Song song;
        g.save_to(song, 120);
        Groove h;
        h.init();
        t.check("kept with the song", h.load_from(song, nullptr) && h.has_mute_movements(kBass));
        h.clear_mute_movements(kBass);
        t.check("and cleared", !h.has_mute_movements(kBass));
        static SongV17 v17;
        v17 = SongV17{};
        v17.magic = kSongMagic;
        v17.version = 17;
        v17.tempo = 120;
        v17.mute_set[4] = 1u << kBass;
        static Song up;
        t.check("a version 17 song: its ON / OFF kept, the drum mix as made",
                upgrade(v17, up) && up.version == kSongVersionV24 && h.load_from(up, nullptr) && h.has_mute_movements(kBass) &&
                h.param(kDrums, kKick, kDrumGain) == kDrumGainStart && h.param(kDrums, kKick, kDrumPan) == 0);
        {                                             // version 27: TRK 2-4's FILTRE, now the track's analog filter, opens
            static Song old;
            blank(old);                               // (a version 24 song, made 26 then 27 on loading)
            old.params[kBass][0][kFilter] = 40;
            old.movements[kBass][0][kFilter][3] = 20;
            Groove k;
            k.init();
            t.check("version 27: the bass's FILTRE wide open, its old movements gone",
                    k.load_from(old, nullptr) && k.param(kBass, 0, kFilter) == 100 && k.movement(kBass, 0, kFilter, 3) == kNoMovement);
        }
        {                                             // version 18: the same shape, its settings to 0-32
            static SongV18 v18;
            static Song made;
            blank(made);
            v18 = SongV18{};
            v18.magic = kSongMagic;
            v18.version = 18;
            v18.tempo = 100;
            for (int tr = 0; tr < kTrackCount; tr++)
                for (int r = 0; r < kRows; r++)
                    for (int p = 0; p < kParamCount; p++) {
                        v18.params[tr][r][p] = int8_t(kParamStartV18[tr][p]);
                        for (int st = 0; st < kMaxSteps; st++) v18.movements[tr][r][p][st] = int8_t(kNoMovement);
                    }
            for (int p = 0; p < kMastersV18; p++)
                for (int st = 0; st < kMaxSteps; st++) v18.master_movements[p][st] = int8_t(kNoMovement);
            for (int tr = 0; tr < kTrackCount; tr++)
                for (int st = 0; st < kMaxSteps; st++)
                    v18.volume_movements[tr][st] = v18.pan_movements[tr][st] = v18.eq_movements[0][tr][st] = v18.eq_movements[1][tr][st] = int8_t(kNoMovement);
            v18.volume = 8;
            v18.sounds[kBass][1] = 5;
            v18.params[kDrums][kKick][kLength] = 5;
            v18.params[kBass][0][kLength] = 7;
            v18.master[kMasterFilter] = -10;
            v18.track_volume[kPad] = 10;
            v18.track_pan[kBass] = -5;
            static Song now;
            Groove h18;
            t.check("a version 18 song: every setting now 0-32",
                    upgrade(v18, now) && h18.load_from(now, nullptr) && h18.volume() == kVolumeStart && h18.sound(kBass, 1) == scale26(16) &&
                    h18.param(kDrums, kKick, kLength) == 0 && h18.param(kBass, 0, kLength) == 0 &&
                    h18.master(kMasterFilter) == -64 && h18.track_volume(kPad) == kTrackVolumeMax && h18.track_pan(kBass) == -64 &&
                    h18.master(kMasterComp) == 0 && h18.master(kMasterLow) == 0);
        }
        static SongV16 old;
        old = SongV16{};
        old.magic = kSongMagic;
        old.version = 16;
        old.tempo = 120;
        t.check("a version 16 song: as it was, no ON / OFF on the steps",
                upgrade(old, up) && up.version == kSongVersionV24 && up.tempo == 120 && h.load_from(up, nullptr) &&
                !h.has_mute_movements(kBass));
    }

    // A track's VOLUME (0: silent) and PAN (all to one side), kept with the song.
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        for (int q = 0; q < kRows; q++) g.set_param(kDrums, q, kEcho, 0), g.set_param(kDrums, q, kReverb, 0);
        g.set_track_volume(kDrums, 0);
        g.hit(kDrums, kKick, 127);
        t.below("VOLUME 0: the drums are silent", rms(channel(run(g, 0.3), 0)), 1e-5);
        g.set_track_volume(kDrums, kTrackVolumeStart);
        g.set_track_pan(kDrums, kPanMax);
        g.hit(kDrums, kKick, 127);
        const Buffer both = run(g, 0.3);
        t.below("PAN to the right: nothing on the left", rms(channel(both, 0)), 1e-5);
        t.above("and all on the right", rms(channel(both, 1)), 0.01);
        g.record_volume(kBass, 3, 2);
        static Song song;
        g.save_to(song, 100);
        Groove h;
        int tempo = 0;
        t.check("volume and pan kept", h.load_from(song, &tempo) && h.track_pan(kDrums) == kPanMax &&
                                       h.volume_movement(kBass, 3) == 2 && h.track_volume(kBass) == kTrackVolumeStart);
        static SongV13 v13;
        v13 = SongV13{};
        v13.magic = kSongMagic;
        v13.version = 13;
        v13.tempo = 88;
        static Song up;
        t.check("a version 13 song is read, volumes as made", upgrade(v13, up) && h.load_from(up, &tempo) && tempo == 88 &&
                                                               h.track_volume(kPiano) == 103);   // (the old as made; 80 since 1.8)
    }

    // Every kit's every sound: heard, not too loud, and a sound of its own (not the same as its neighbour's).
    {
        enaga::clock::stop();
        bool all_heard = true, none_loud = true, all_differ = true;
        for (int k = 0; k < kKitCount; k++) {
            double last = -1.0;
            for (int r = 0; r < kRows; r++) {
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                for (int q = 0; q < kRows; q++) g.set_param(kDrums, q, kEcho, 0), g.set_param(kDrums, q, kReverb, 0);
                g.set_instrument(kDrums, k);
                g.hit(kDrums, r, 127);
                const Buffer out = channel(run(g, 0.5), 0);
                const double level = rms(slice(out, 0, 12000)), top = peak(out);
                if (level < 0.0035) { all_heard = false; std::printf("  kit %d sound %d: %f\n", k, r, level); }   // (0.005 before the drums came 3 dB down)
                if (top > 1.6) { none_loud = false; std::printf("  kit %d sound %d peaks %f\n", k, r, top); }
                const double f = frequency(slice(out, 0, 6000)) + 1000.0 * level;
                if (last >= 0.0 && f == last) all_differ = false;
                last = f;
            }
        }
        t.check("every kit's sounds are heard", all_heard);
        t.check("none too loud", none_loud);
        t.check("each its own", all_differ);
    }

    // The bass's: each plays, at its note; the drum kits': each kick sounds, and they differ.
    {
        enaga::clock::stop();
        const char *names[kBassModelCount] = {"bass", "acid bass", "soft bass", "plucked bass", "upright bass", "tuba"};
        for (int m = 0; m < kBassModelCount; m++) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            for (int r = 0; r < kRows; r++) g.set_param(kBass, r, kEcho, 0), g.set_param(kBass, r, kReverb, 0);
            g.set_instrument(kBass, m);
            g.hit(kBass, 5, 110);                        // DO 3: 131 Hz
            const Buffer held = channel(run(g, 0.4), 0);
            char what[64];
            std::snprintf(what, sizeof what, "the %s sounds", names[m]);
            t.above(what, rms(slice(held, 2400, 9600)), 0.01);
            std::snprintf(what, sizeof what, "the %s plays its note", names[m]);
            const double f = pitch(slice(held, 4800, 12000));   // or its octave-down sine (most have one)
            t.near(what, f < 98 ? 2 * f : f, 130.8, 130.8 * 0.03);
            if (m == kBassUpright)                     // round, not spiky as a guitar
                t.below("the upright bass is round (crest)", peak(slice(held, 4800, 12000)) / rms(slice(held, 4800, 12000)), 2.5);
            if (m == kBassTuba)                        // a punchy start
                t.above("the tuba speaks at once (10 ms)", peak(slice(held, 0, 480)), 0.05);
            std::snprintf(what, sizeof what, "the %s never clips", names[m]);
            t.below(what, peak(held), Limiter::kCeiling + 1e-4);
            g.release(kBass, 5);
            (void)run(g, 1.0);
            std::snprintf(what, sizeof what, "the %s stops once let go", names[m]);
            t.below(what, rms(channel(run(g, 0.2), 0)), 1e-4);
        }
        for (int m : {0, 1, 2, 3}) {   // CLAQUE (simon): a distorted attack, short, the lows clean, as loud
            char what[96];
            Buffer x[2];
            for (int i = 0; i < 2; i++) {
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                g.set_instrument(kBass, m);
                for (int r = 0; r < kRows; r++) g.set_param(kBass, r, kEcho, 0), g.set_param(kBass, r, kReverb, 0);
                g.set_sound(kBass, 2, i == 0 ? 0 : 127);
                g.hit(kBass, 5, 110);
                x[i] = channel(run(g, 0.5), 0);
            }
            double after = 0.0;
            for (size_t k = 9600; k < x[0].size(); k++) after = std::fmax(after, std::fabs(double(x[1][k]) - x[0][k]));
            std::snprintf(what, sizeof what, "CLAQUE, bass %d: over in 0.2 s", m);
            t.below(what, after, 0.002);
            std::snprintf(what, sizeof what, "CLAQUE, bass %d: as loud (its first 60 ms)", m);
            t.near(what, rms(slice(x[1], 0, 2880)) / rms(slice(x[0], 0, 2880)), 1.0, 0.35);
        }
        {   // CLAQUE: a brighter start (its slope, steeper)
            double edge[2] = {};
            for (int i = 0; i < 2; i++) {
                Groove g;
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                for (int r = 0; r < kRows; r++) g.set_param(kBass, r, kEcho, 0), g.set_param(kBass, r, kReverb, 0);
                g.set_sound(kBass, 2, i == 0 ? 0 : 127);
                g.hit(kBass, 5, 110);
                const Buffer b = channel(run(g, 0.1), 0);
                for (size_t k = 1; k < b.size(); k++) edge[i] += (b[k] - b[k - 1]) * (b[k] - b[k - 1]);
            }
            t.check("CLAQUE makes the bass brighter", edge[1] > 4.0 * edge[0]);
        }
        double level[kKitCount] = {};
        for (int k = 0; k < kKitCount; k++) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            for (int r = 0; r < kRows; r++) g.set_param(kDrums, r, kEcho, 0), g.set_param(kDrums, r, kReverb, 0);
            g.set_instrument(kDrums, k);
            g.hit(kDrums, kKick, 110);
            level[k] = rms(slice(channel(run(g, 0.5), 0), 0, 24000));
            char what[64];
            std::snprintf(what, sizeof what, "kit %d's kick sounds", k);
            t.above(what, level[k], 0.01);
        }
        t.check("the kits sound apart", level[0] != level[1] && level[1] != level[2] && level[2] != level[3]);
        Song song;
        Groove a;
        a.set_instrument(kPiano, kPianoKalimba);
        a.set_instrument(kDrums, kKitBip);
        a.set_instrument(kVoice, 3);                    // a voice has only one
        a.save_to(song, 100);
        Groove b;
        t.check("the instruments are kept", b.load_from(song, nullptr) && b.instrument(kPiano) == kPianoKalimba &&
                                                b.instrument(kDrums) == kKitBip && b.instrument(kVoice) == 0);
    }

    // Played as sequenced (simon): a pad hit and the same hit recorded on a step off the beat sound as loud.
    for (int track : {int(kDrums), int(kBass), int(kPad), int(kPiano)}) {
        double level[2] = {};
        for (int i = 0; i < 2; i++) {
            Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            for (int r = 0; r < kRows; r++) g.set_param(track, r, kEcho, 0), g.set_param(track, r, kReverb, 0);
            if (i == 0) {
                g.hit(track, 2, 90);
                level[i] = peak(channel(run(g, 0.4), 0));
            } else {
                g.set_step(track, 2, 1, true);
                g.record_movement(track, 2, kVelocity, 1, int(pad_level(90) * float(kAmountMax) + 0.5f));
                run_clock(120.0f, 0);
                level[i] = peak(slice(channel(run(g, 0.5), 0), frames(0.12), frames(0.5)));
                enaga::clock::stop();
            }
        }
        char what[64];
        std::snprintf(what, sizeof what, "track %d: a recorded hit sounds as played", track);
        t.above(what, level[0], 0.005);
        t.below(what, std::fabs(level[1] - level[0]) / (level[0] + 1e-9), 0.06);
    }

    // GLOBAL PEIGNE and POMPE (simon's new master effects): each changes the mix while the beat plays.
    {
        auto take = [](int which, int v) {
            Groove g;
            g.init();
            g.load_default_beat();
            if (which >= 0) g.set_master(which, v);
            run_clock(120.0f, 0);
            const Buffer out = channel(run(g, 2.0), 0);
            enaga::clock::stop();
            return out;
        };
        const Buffer plain = take(-1, 0);
        const Buffer fx = take(int(kMasterStutter), 110);
        double diff = 0;
        for (size_t i = 0; i < plain.size(); i++) diff += std::fabs(double(fx[i] - plain[i]));
        t.above("PEIGNE changes the mix", diff / double(plain.size()), 0.003);
        t.below("PEIGNE never clips", peak(fx), 1.0);
        // NOTE PEIGNE: another note of the GAMME, another comb.
        auto comb_on = [&](int degree) {
            Groove g;
            g.init();
            g.load_default_beat();
            g.set_master(kMasterStutter, 110);
            g.set_master(kMasterCombNote, degree);
            run_clock(120.0f, 0);
            const Buffer out = channel(run(g, 1.0), 0);
            enaga::clock::stop();
            return out;
        };
        const Buffer c0 = comb_on(0), c4 = comb_on(4);
        double moved = 0;
        for (size_t i = 0; i < c0.size(); i++) moved += std::fabs(double(c4[i] - c0[i]));
        t.above("NOTE PEIGNE moves the comb's note", moved / double(c0.size()), 0.002);
        // An octave of the GAMME up, one down (simon), note by note; those up as a song from before version 36 had them.
        {
            Groove g;
            g.init();
            bool same = true, up = true, tuned = true, whole = true;
            for (int s = 0; s <= kScalePerso; s++) {
                g.set_master(kMasterScale, s);
                const int octave = g.comb_octave();
                int before = -13;
                for (int n = -octave; n <= octave; n++) {
                    g.set_master(kMasterCombNote, n);
                    const int d = g.comb_degree();
                    if (n >= 0) same = same && d == g.degree(-1, n);
                    up = up && d > before, before = d;
                    bool in = false;
                    for (int r = 0; r < kRows; r++) in = in || (g.degree(-1, r) - d) % 12 == 0;
                    if (n == -octave) whole = whole && d == -12;
                    tuned = tuned && in;
                }
                whole = whole && before == 12;
                g.set_master(kMasterCombNote, kCombOctave);
                whole = whole && g.comb_degree() == 12;
            }
            t.check("NOTE PEIGNE: its notes up as before", same);
            t.check("NOTE PEIGNE: each notch higher, on the GAMME", up && tuned);
            t.check("NOTE PEIGNE: an octave each way on every GAMME", whole);
        }
        {   // Its movements under NOTE, and HAUTEUR's, kept with the song (-1 was lost); a song of version 35: as they were.
            Groove g, h;
            g.init(), h.init();
            for (int st = 0; st < 12; st++) g.record_master_movement(kMasterCombNote, st, st - 8), g.record_master_movement(kMasterTranspose, st, st - 8);
            auto song = std::make_unique<Song>();
            g.save_to(*song, 120);
            int tempo;
            bool kept = h.load_from(*song, &tempo, 0);
            for (int st = 0; st < 12; st++) kept = kept && h.master_movement(kMasterCombNote, st) == st - 8 && h.master_movement(kMasterTranspose, st) == st - 8;
            t.check("NOTE PEIGNE and HAUTEUR: every movement kept", kept && h.master_movement(kMasterCombNote, 12) == kNoMovement);
            g.save_to(*song, 120);
            for (int st = 0; st < 12; st++) song->more_master_movements[kMasterTranspose - kMasterCount][st] = int8_t(st - 8 + 1);
            song->version = kSongVersionV35;
            bool old = h.load_from(*song, &tempo, 0);
            for (int st = 0; st < 12; st++) old = old && h.master_movement(kMasterTranspose, st) == (st == 7 ? int(kNoMovement) : st - 8);
            t.check("HAUTEUR's movements of a version 35 song as they were", old);
            // VIOLONCELLE came after CORDES (version 37): an older song's instruments stay the same.
            g.set_kind(kBass, kPad), g.set_instrument(kBass, kPadChip), g.set_instrument(kPad, kPadStrings), g.set_instrument(kPiano, kPianoGuitar);
            g.save_to(*song, 120);
            song->instruments[kBass] -= 2, song->version = kSongVersionV36;   // (and SHAKU after FLUTE, version 39)
            bool same = h.load_from(*song, &tempo, 0) && h.instrument(kBass) == kPadChip && h.instrument(kPad) == kPadStrings && h.instrument(kPiano) == kPianoGuitar;
            g.set_instrument(kPad, kPadOboe), g.save_to(*song, 120);
            song->instruments[kBass] -= 2, song->instruments[kPad] -= 2, song->version = kSongVersionV36;
            t.check("a version 36 song: its instruments as they were", same && h.load_from(*song, &tempo, 0) && h.instrument(kPad) == kPadOboe);
            bool still = true;                         // (version 39: only those after FLUTE move)
            for (int pad : {int(kPadChoir), int(kPadFlute), int(kPadClarinet), int(kPadSax), int(kPadChip)}) {
                g.set_instrument(kPad, pad), g.save_to(*song, 120);
                for (int tr : {int(kBass), int(kPad)}) if (song->instruments[tr] > kPadShaku) song->instruments[tr]--;
                song->version = kSongVersionV38;
                still = still && h.load_from(*song, &tempo, 0) && h.instrument(kPad) == pad && h.instrument(kBass) == kPadChip;
            }
            t.check("a version 38 song: its instruments as they were", still);
            // CONTREBAS' CLAQUE became ARCHET, the other way round (version 38): plucked stays plucked, bowed stays bowed.
            bool as_was = true;
            for (const auto &[claque, archet] : {std::pair<int, int>{64, kSoundMax}, {kSoundMax, 48}}) {
                g.set_kind(kBass, kBass), g.set_instrument(kBass, kBassUpright), g.set_sound(kBass, 2, claque), g.save_to(*song, 120);
                song->version = kSongVersionV37;
                as_was = as_was && h.load_from(*song, &tempo, 0) && h.sound(kBass, 2) == archet;
            }
            t.check("a version 37 song: CONTREBAS plucked or bowed as it was", as_was);
        }
        // Another note under a held chord: no click (an octave slid by jumps, five times the ringing's own steps).
        for (const auto &[from, to] : {std::pair<float, float>{130.81f, 523.25f}, {523.25f, 130.81f}, {130.81f, 261.63f}}) {
            Comb c;
            std::vector<double> y;
            for (int b = 0; b < 750; b++) {
                float l[128], r[128];
                for (int i = 0; i < 128; i++) {
                    double v = 0;
                    for (double f : {110.0, 220.0, 261.6, 329.6})
                        for (int h = 1; h < 16; h++) v += std::sin(6.2831853 * f * h * double(b * 128 + i) / 48000.0) / h;
                    l[i] = r[i] = 0.06f * float(v);
                }
                c.process(l, r, 128, 127, b < 375 ? from : to);
                y.insert(y.end(), l, l + 128);
            }
            const auto jag = [&](int a, int b) {
                double m = 0;
                for (int i = a * 128; i < b * 128; i++) m = std::max(m, std::fabs(y[i + 1] - 3 * y[i] + 3 * y[i - 1] - y[i - 2]));
                return m;
            };
            t.below("NOTE PEIGNE turned: no click", jag(375, 450) / std::max(jag(300, 375), jag(675, 749)), 1.6);
        }
    }
    // DUB: its repeats without the lows (simon): a 50 Hz tone echoes far less than a 1 kHz one.
    {
        auto echo_of = [](float hz) {
            Dub d;
            d.init();
            double tail = 0;
            for (int b = 0; b < 48000 / 64; b++) {
                float l[64], r[64];
                for (int i = 0; i < 64; i++) l[i] = r[i] = b < 75 ? 0.3f * std::sin(6.2831853f * hz * float(b * 64 + i) / 48000.0f) : 0.0f;
                d.process(l, r, 64, b == 0 ? 0 : 3, 0.5f);   // (turned at once: awake)
                if (b >= 300) for (int i = 0; i < 64; i++) tail += double(l[i]) * l[i];
            }
            return tail;
        };
        t.below("DUB: the bass hardly echoes", echo_of(50.0f) / echo_of(1000.0f), 0.2);
    }

    // The movements under the playhead are kept side by side for the audio (Groove's col_): one written, cleared
    // or changed wholesale while the song plays is what plays at once; a step ahead comes with its own.
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        run_clock(120.0f, 0);
        (void)run(g, 0.3);
        const int head = g.master_playhead(), later = (head + 2) % g.song_steps();
        t.check("the song runs", head >= 0);
        g.record_mix(kBass, kMixPan, head, 20);
        g.record_tone(kPad, 1, head, 77);
        g.record_mute(kPiano, head, true);
        g.record_strip(kBass, 0, later, 3);
        t.check("a movement written under the playhead: read at once (a recorded mute: never, mutes are live only)",
                g.mix_now(kBass, kMixPan) == 20 && g.tone_now(kPad, 1) == 77 && !g.muted_now(kPiano));
        g.set_muted(kPiano, true);
        t.check("SOLO: that track alone, even muted", g.turn_solo(kPiano) && g.solo() == kPiano && !g.silent(kPiano) && g.silent(kBass) && g.muted(kBass));
        t.check("another in solo: only that one", g.turn_solo(kBass) && g.solo() == kBass && g.silent(kPiano) && !g.silent(kBass) && g.silent(kDrums));
        Song kept = {};
        g.save_to(kept, 120);
        t.check("the song keeps the mutes, not the solo", kept.mutes == 1u << kPiano);
        t.check("solo over: the mutes as before", !g.turn_solo(kBass) && g.solo() < 0 && g.mutes().now == 1u << kPiano);
        g.turn_solo(kBass), g.set_muted(kDrums, false);
        t.check("a mute off during a solo: heard too", g.solo() < 0 && !g.silent(kDrums) && !g.silent(kBass) && g.silent(kPad));
        g.turn_solo(kDrums);
        t.check("then a solo and its end: back to those two", !g.turn_solo(kDrums) && g.mutes().now == (Groove::kAllTracks & ~(1u << kDrums | 1u << kBass)));
        for (int tr = 0; tr < kTrackCount; tr++) g.set_muted(tr, tr != kPad);
        t.check("a track left alone by its mutes: its solo's end, all heard", !g.turn_solo(kPad) && g.mutes().now == 0);
        g.set_muted(kPiano, true);
        g.set_muted(kPiano, false);
        g.clear_mix_movement(kBass, kMixPan, head);
        t.check("and cleared: the setting again", g.mix_now(kBass, kMixPan) == g.mix(kBass, kMixPan));
        g.clear_mute_movements(kPiano);
        (void)run(g, 0.005);
        t.check("all of a track's cleared: gone within a block", !g.muted_now(kPiano) && g.tone_now(kPad, 1) == 77);
        while (g.master_playhead() != later) (void)run(g, 0.01);
        t.check("two steps on: that step's own", g.strip_now(kBass, 0) == 3 && g.tone_now(kPad, 1) == g.tone(kPad, 1));
        (void)run(g, 0.2);
        t.check("and past it: the setting", g.strip_now(kBass, 0) == g.strip_get(kBass, 0));
        enaga::clock::stop();
        g.reset_playhead();
        g.record_tone(kPad, 1, 0, 50);
        (void)run(g, 0.005);
        t.check("stopped: the settings", g.tone_now(kPad, 1) == g.tone(kPad, 1));
    }

    // A pad pressed again at once (it lands in two goes): the same note, firmer, never a second one.
    for (int tk : {int(kDrums), int(kBass), int(kPad), int(kPiano)}) {
        enaga::clock::stop();
        static Groove soft, lifted, fresh;
        for (Groove *g : {&soft, &lifted, &fresh}) { g->init(); for (int tr = 0; tr < kTrackCount; tr++) g->clear_track(tr); g->set_sound(kBass, 2, 0); run(*g, 0.05); }   // (CLAQUE at 0: its distorted attack is no click)
        soft.hit(tk, 0, 40); lifted.hit(tk, 0, 40); fresh.hit(tk, 0, 110);
        run(soft, 0.015); run(fresh, 0.015);
        Buffer b = channel(run(lifted, 0.015), 0);     // (from before the lift: its moment is in what is checked)
        lifted.lift(tk, 0, 110);
        const Buffer a = channel(run(soft, 0.3), 0), b2 = channel(run(lifted, 0.3), 0), c = channel(run(fresh, 0.3), 0);
        b.insert(b.end(), b2.begin(), b2.end());
        if (tk == kPad || tk == kPiano) {             // (their notes: no click; how loud is the engines' own business)
            t.below(tk == kPad ? "a NAPPE note lifted: no click" : "a piano note lifted: no click", click_ratio(b), 25.0);
            continue;
        }
        t.check(tk == kDrums ? "a kick lifted: louder" : "a bass note lifted: louder", rms(b) > rms(a) * 1.8);
        t.below(tk == kDrums ? "a kick lifted: no louder than a firm hit" : "a bass note lifted: no louder than a firm one", rms(b), rms(c) * 1.1);
        // (no click: no worse than the firm note's own shape, which a bass at 110 reads about 26)
        t.below(tk == kDrums ? "a kick lifted: no click" : "a bass note lifted: no click", click_ratio(b), std::fmax(25.0, 1.3 * click_ratio(c)));
    }


    // simon (20 Dec): rather fewer notes than clicks. A pad track (NAPPE, winds) at most 6 notes at once, a piano 8 (TI compiler: +2, simon 21 Dec), the
    // oldest going first, without a click.
    for (int tk : {int(kPad), int(kPiano)})
        for (int model : {0, 4}) {
            enaga::clock::stop();
            static Groove g;
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(tk, tk == kPad ? model : 0);
            Buffer b;
            for (int r = 0; r < kRows; r++) {
                g.hit(tk, r, 100);
                const Buffer one = channel(run(g, 0.15), 0);
                b.insert(b.end(), one.begin(), one.end());
            }
            const int cap = tk == kPad ? kPadVoices : kPianoVoices;
            int on = 0;
            bool newest = true;
            for (int r = 0; r < kRows; r++) {
                on += g.row_sounding(tk, r);
                if (r >= kRows - cap) newest = newest && g.row_sounding(tk, r);
            }
            char what[96];
            std::snprintf(what, sizeof what, "%s model %d: 8 notes held, the newest %d sound, no more", tk == kPad ? "pad" : "piano", model, cap);
            if (!(on == cap && newest)) { std::printf("  %s model %d: %d sounding:", tk == kPad ? "pad" : "piano", model, on); for (int r = 0; r < kRows; r++) std::printf(" %d", int(g.row_sounding(tk, r))); std::printf("\n"); }
            t.check(what, on == cap && newest);
            std::snprintf(what, sizeof what, "%s model %d: the oldest note sent away without a click", tk == kPad ? "pad" : "piano", model);
            t.below(what, click_ratio(b), 25.0);
            for (int r = 0; r < kRows; r++) g.release(tk, r);
            (void)run(g, 3.0);                         // (the tails gone before the next model)
        }


    // CONTREBAS: ARCHET, plucked as made, a bow before (simon): held, it keeps sounding, never louder than plucked.
    {
        auto held = [&](int archet, double *early, double *late) {
            enaga::clock::stop();
            static Groove g;
            static bool ready = false;
            if (!ready) {
                g.init();
                for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
                g.pick_instrument(kBass, kBassUpright);
                t.check("CONTREBAS: plucked as made", g.sound(kBass, 2) == kSoundMax && g.synth_start(kBass, 2) == kSoundMax);
                ready = true;
            }
            g.set_sound(kBass, 2, archet);
            g.hit(kBass, 0, 100);
            *early = rms(channel(run(g, 0.5), 0));
            (void)run(g, 1.5);
            *late = rms(channel(run(g, 0.5), 0));
            g.release(kBass, 0);
            (void)run(g, 1.0);
        };
        double pe, pl, be, bl;
        held(kSoundMax, &pe, &pl);
        held(48, &be, &bl);
        std::printf("  contrebas plucked %.4f -> %.4f, bowed %.4f -> %.4f\n", pe, pl, be, bl);
        t.check("CONTREBAS bowed: still sounding after 2 s", bl > 0.5 * be && bl > pl * 1.5);
        t.below("CONTREBAS bowed: never louder than plucked", std::fmax(be, bl), pe * 1.3);
    }


    // Over the cap, the sequencer's notes go before the ones played live on the pads (simon: the live ones first).
    {
        enaga::clock::stop();
        static Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.hit(kPad, 0, 100);
        g.hit(kPad, 1, 100);
        (void)run(g, 0.05);
        for (int r = 2; r < kRows; r++) g.set_step(kPad, r, 0, true);
        run_clock(120.0f, 0);
        (void)run(g, 0.1);
        enaga::clock::stop();
        int on = 0;
        for (int r = 0; r < kRows; r++) on += g.row_sounding(kPad, r);
        t.check("pad cap: the two live notes kept over 6 sequenced, these with less room while the track is played", g.row_sounding(kPad, 0) && g.row_sounding(kPad, 1) && on == kPadVoices - kBehind);
        // The cap full of live notes: a sequenced one isn't played at all.
        for (int r = 2; r < kPadVoices; r++) g.hit(kPad, r, 100);
        (void)run(g, 0.05);
        g.reset_playhead();
        for (int r = 0; r < kRows; r++) g.set_step(kPad, r, 0, r == kRows - 1);
        run_clock(120.0f, 0);
        (void)run(g, 0.1);
        enaga::clock::stop();
        on = 0;
        for (int r = 0; r < kPadVoices; r++) on += g.row_sounding(kPad, r);
        t.check("pad cap full of live notes: the sequencer's note left out", on == kPadVoices && !g.row_sounding(kPad, kRows - 1));
        for (int r = 0; r < 4; r++) g.release(kPad, r);
    }
    // A track played by hand (simon, 26 Dec): what is recorded on it gives way at once, without a click; not touched, it all sounds.
    {
        enaga::clock::stop();
        static Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        for (int r = 0; r < 6; r++) g.set_step(kPiano, r, 0, true), g.set_param(kPiano, r, kLength, 40);
        run_clock(120.0f, 0);
        (void)run(g, 0.4);
        const auto count = [&](int from) { int n = 0; for (int r = from; r < kRows; r++) n += g.row_sounding(kPiano, r); return n; };
        t.check("a track nobody plays: its six notes sound", count(0) == 6);
        g.hit(kPiano, 6, 100), g.hit(kPiano, 7, 100);
        const Buffer b = channel(run(g, 0.1), 0);
        t.check("played by hand: both notes sound, the recorded ones cut to what room is left", count(6) == 2 && count(0) == kPianoVoices - kBehind);
        t.below("the recorded notes given way: no click", click_ratio(b), 25.0);
        enaga::clock::stop();
        g.release(kPiano, 6), g.release(kPiano, 7);
        (void)run(g, 3.0);
    }
    // The three free tracks full of the sequencer's held notes (their budget together): a pad's still sounds, theirs make room.
    {
        enaga::clock::stop();
        static Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_kind(kBass, kPiano), g.set_kind(kPad, kPiano);
        for (int tr : {kBass, kPad, kPiano})
            for (int r = 0; r < kRows; r++) if (tr != kPiano || r > 0) g.set_step(tr, r, 0, true), g.set_param(tr, r, kLength, 40);
        run_clock(120.0f, 0);
        (void)run(g, 0.2);
        g.hit(kPiano, 0, 100);
        (void)run(g, 0.05);
        t.check("three tracks full: the pad's note sounds", g.row_sounding(kPiano, 0));
        // The same note on a step while the pad holds it: struck again, still held after the step's own length.
        for (int tr : {kBass, kPad, kPiano}) for (int r = 0; r < kRows; r++) g.set_step(tr, r, 0, false);
        g.set_kind(kPad, kPad), g.set_instrument(kPad, kPadPad);
        g.set_step(kPad, 0, 4, true), g.set_param(kPad, 0, kLength, 0);
        g.hit(kPad, 0, 100);
        (void)run(g, 2.0);
        enaga::clock::stop();
        const double held = rms(channel(run(g, 0.3), 0));
        g.release(kPad, 0);
        (void)run(g, 3.0);
        t.check("a note held by a pad, on a step too: it goes on until let go", held > 0.005 && held > 5.0 * rms(channel(run(g, 0.3), 0)));
    }


    // STEP + A-D (simon): a knob's offset on a note, heard from its step until the track's next note; the setting as set.
    {
        enaga::clock::stop();
        Groove g;
        g.init();
        for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
        g.set_step(kBass, 0, 0, true);
        g.set_step(kBass, 0, 8, true);
        const int was = g.mix(kBass, kMixVolume);
        g.aim_knob(kBass, 0, Groove::kKnobMix, kMixVolume);
        g.aim_knob(kBass, 1, Groove::kKnobParam, kVelocity);
        g.set_knob_mod(kBass, 0, 0, -100);
        g.set_knob_mod(kBass, 1, 0, -50);
        run_clock(120.0f, 0);
        run(g, 0.3);                                   // (steps 0 to 2: the first note's)
        t.check("STEP + A-D: the knob's lane moved on the note", g.mix_now(kBass, kMixVolume) == kMixMin[kMixVolume]);
        t.check("STEP + A-D: a note setting too", g.value_at(kBass, 0, kVelocity, 0) < g.param(kBass, 0, kVelocity));
        t.check("STEP + A-D: the setting itself kept", g.mix(kBass, kMixVolume) == was);
        run(g, 0.9);                                   // (past step 8: the next note, no offset)
        t.check("STEP + A-D: gone at the next note", g.mix_now(kBass, kMixVolume) == was);
        g.set_knob_mod(kBass, 0, 8, 50);
        g.clear_knob_mods(kBass);
        t.check("STEP + A-D: CLR twice takes them away", g.knob_mod(kBass, 0, 8) == 0);
        enaga::clock::stop();
    }

    // A sound's own settings change the sound, not its level (simon: "it burns the ears and the effects behind"; ACIDE's
    // RESONANCE brought 17 dB, CHOEUR's DURETE 11, CORPS on the PIANO 14 at the hit). Each one turned all the way up.
    {
        auto level = [](int track, int model, int k) {
            Groove g;
            enaga::clock::stop();
            g.init();
            for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr);
            g.set_instrument(track, model), g.set_volume(26);   // (under the mix's limiter)
            for (int r = 0; r < kRows; r++) g.set_param(track, r, kEcho, 0), g.set_param(track, r, kReverb, 0);
            g.chip_defaults(track);
            if (k >= 0) g.set_synth(track, 0, k, 127);
            g.synth_flush();
            run(g, 0.05);
            for (int r : {0, 2, 4}) if (track != kBass || r == 0) g.hit(track, r, 110);
            const Buffer x = channel(run(g, 0.7), 0);
            double e = 0;
            for (float s : x) e += double(s) * double(s);
            return 10.0 * std::log10(e / double(x.size()) + 1e-12);
        };
        static const int kLoud[10][3] = {{kBass, kBassAcid, 11}, {kBass, kBassUpright, 11}, {kBass, kBassSynth, 5}, {kBass, kBassTuba, 9}, {kBass, kBassChip, 6},   // RESONANCE x2, SUB, FORME, BITS
                                         {kPad, kPadChoir, 9}, {kPad, kPadOrgan, 9}, {kPad, kPadOboe, 7}, {kPiano, kPianoAcoustic, 13}, {kPiano, kPianoGuitar, 10}};   // DURETE x2, RESONANCE, CORPS, SUB
        double worst = 0;
        int at[3] = {};
        for (const int *c : kLoud) {
            const double up = level(c[0], c[1], c[2]) - level(c[0], c[1], -1);
            if (up > worst) worst = up, at[0] = c[0], at[1] = c[1], at[2] = c[2];
        }
        std::printf("  a setting all the way up: %.1f dB at most (track %d, instrument %d, setting %d)\n", worst, at[0], at[1], at[2]);
        t.check("SYNTHESE: no setting brings power with its sound", worst < 5.0);
    }

    // GUITARE as loud as the other pianos, whatever MARTEAU (finger, pick, bow) and CORPS (simon: it clipped hard).
    {
        auto peak = [](int model, float hard, float body) {
            static PianoVoice v;
            v = PianoVoice();
            v.set_shape(hard, body, 0.0f);
            v.start(130.8f, 1.0f, 48000, 0.7f, 0.4f, 1.0f, model);
            double pk = 0;
            for (int b = 0; b < 750; b++) { float x[64] = {}; v.render_add(x, 64); for (float s : x) pk = std::fmax(pk, std::fabs(double(s))); }
            return pk;
        };
        const double piano = peak(kPianoAcoustic, 0.0f, 0.0f);
        double lo = 1e9, hi = 0;
        for (float h : {0.0f, 0.3f, 0.6f, 0.8f, 1.0f})
            for (float bd : {0.0f, 1.0f}) { const double p = peak(kPianoGuitar, h, bd); lo = std::fmin(lo, p), hi = std::fmax(hi, p); if (getenv("GDBG")) std::printf("  g h %.1f b %.0f: %f\n", h, bd, p); }
        std::printf("  GUITARE peaks %f..%f, PIANO %f\n", lo, hi, piano);
        t.check("GUITARE: never much louder than the PIANO", hi < piano * 1.3);
        t.check("GUITARE: never much softer than the PIANO", lo > piano * 0.5);
    }


    // PUNCH (the drums' PISTE C): up, the body after each hit down, the hits kept; down, the hits softened; never louder.
    {
        auto kit = [&](int punch, double *peak, double *body) {
            enaga::clock::stop();
            static Groove g;
            static bool ready = false;
            if (!ready) { g.init(); for (int tr = 0; tr < kTrackCount; tr++) g.clear_track(tr); ready = true; }
            g.set_strip(kDrums, Groove::kDuck, punch);
            (void)run(g, 0.3);
            // (the snare is mostly noise, each hit's peak its own: the mean of 12)
            double pk = 0, late = 0;
            size_t n = 0;
            for (int hit = 0; hit < 12; hit++) {
                g.hit(kDrums, kSnare, 110);
                const Buffer b = channel(run(g, 0.25), 0);
                double top = 0;
                for (size_t i = 0; i < b.size(); i++) { top = std::fmax(top, std::fabs(double(b[i]))); if (i > 2400) late += double(b[i]) * b[i], n++; }
                pk += top / 12.0;
                (void)run(g, 0.3);
            }
            *peak = pk, *body = std::sqrt(late / double(n));
        };
        double p0, b0, pu, bu, pd, bd;
        kit(0, &p0, &b0); kit(64, &pu, &bu); kit(-64, &pd, &bd);
        std::printf("  PUNCH 0: peak %.3f body %.4f; +64: %.3f %.4f; -64: %.3f %.4f\n", p0, b0, pu, bu, pd, bd);
        t.check("PUNCH up: the body much softer, the hit kept", bu < 0.5 * b0 && pu > 0.6 * p0);
        t.check("PUNCH down: the hit softer", pd < 0.8 * p0);
        t.check("PUNCH never louder", pu <= p0 * 1.06 && pd <= p0 * 1.02);
    }

    // The processor near full (lean): a chord held and a melody over it stay whole, only tails go.
    {
        for (int lean = 0; lean < 3; lean++) {
            enaga::clock::stop();
            Groove *g = new Groove;
            g->init();
            for (int tr = 0; tr < kTrackCount; tr++) g->clear_track(tr);
            g->set_lean(lean);
            for (int r = 0; r < 6; r++) { g->hit(kPad, r, 100); (void)run(*g, 0.03); }
            (void)run(*g, 0.3);
            int held = 0;
            for (int r = 0; r < 6; r++) held += g->row_sounding(kPad, r) ? 1 : 0;
            t.check("lean: 6 notes held all stay", held == 6);
            delete g;
        }
    }
    // ENV FILTRE: a note opening the filter by octaves is a sweep, never a burst (the filter ran away: full level,
    // from one frame to the next the other way).
    {
        auto step_of = [&](int env, int freq) {
            enaga::clock::stop();
            Groove *g = new Groove;
            g->init();
            for (int tr = 0; tr < kTrackCount; tr++) g->clear_track(tr);
            g->set_param(kBass, 2, kFilter, freq);
            g->set_strip(kBass, Groove::kFilterEnv, env);
            (void)run(*g, 0.1);
            g->hit(kBass, 2, 100);
            const Buffer b = channel(run(*g, 0.3), 0);
            double worst = 0;
            for (size_t i = 1; i < b.size(); i++) worst = std::fmax(worst, std::fabs(double(b[i]) - b[i - 1]));
            delete g;
            return worst;
        };
        double worst = 0;
        for (int env : {-64, 16, 32, 64})
            for (int freq : {40, 60, 75, 90}) worst = std::fmax(worst, step_of(env, freq));
        std::printf("  ENV FILTRE: the largest step %.3f\n", worst);
        t.check("ENV FILTRE never makes the filter run away", worst < 0.3);
    }
}

// The same song by the unit's long blocks and by one of Enaga's at a time: every note at the same frame, at the same level.
void same_song(Checks &t) {
    Buffer heard[2][2];                                // the drums, the bass; by one block at a time, by two
    for (int two = 0; two < 2; two++)
        for (int part = 0; part < 2; part++) {
            block = two ? kRenderFrames : kHalfFrames;
            Groove groove;
            for (int k = 0; k < kTrackCount; k++) groove.clear_track(k);
            for (int step = 0; step < kSteps; step += part ? 2 : 1) groove.set_step(part ? kBass : kDrums, part ? step % 5 : int(kHatClosed), step, true);
            run_clock(117.0f, 0);                      // (a 16th is 96.2 blocks: its steps fall on both halves)
            heard[two][part] = channel(run(groove, 4.0), 0);
        }
    const std::vector<long> one = onsets(heard[0][0], 0.02f, 3000), both = onsets(heard[1][0], 0.02f, 3000);
    long off = 0;
    for (size_t i = 0; i < one.size() && i < both.size(); i++) off = std::max(off, std::labs(one[i] - both[i]));
    t.check("long blocks: as many hits", one.size() == both.size() && one.size() > 25);
    t.below("long blocks: each at its frame", double(off), 2.0);
    for (int part = 0; part < 2; part++)
        t.near("long blocks: the same level", rms(heard[1][part]) / rms(heard[0][part]), 1.0, 0.01);
}
}  // namespace

int checks() {
    Checks t;
    every_check(t);
    same_song(t);
    // What Song doesn't hold, set aside around a CLR (the undo list): all of it back, in the block it was taken from.
    {
        Groove g;
        g.init();
        auto fill = [&]() {
            g.record_synth(kPiano, 0, 3, 5, 77), g.record_strip(kVoice, Groove::kTremolo, 9, 66), g.set_nudge(kBass, 2, 4, -12);
            g.set_knob_mod(kPad, 1, 7, 33), g.set_step(kDrums, 3, step_id(0, 2, 6), true);
        };
        auto there = [&]() {
            return g.synth_movement(kPiano, 0, 3, 5) == 77 && g.strip_movement(kVoice, Groove::kTremolo, 9) == 66 && g.nudge(kBass, 2, 4) == -12 &&
                   g.knob_mod(kPad, 1, 7) == 33 && g.step(kDrums, 3, step_id(0, 2, 6));
        };
        static Groove::Beside kept;
        fill();
        g.save_beside(&kept, -1);
        g.clear_synth_movements(kPiano, 0, 3), g.clear_strip_movements(kVoice, Groove::kTremolo), g.set_nudge(kBass, 2, 4, 0);
        g.clear_knob_mods(kPad), g.clear_row(kDrums, 3);
        t.check("cleared: gone", !there());
        g.load_beside(kept, g.block());
        t.check("the undo list's: automations, steps 17-64, DECALE and STEP + A-D back", there());
    }
    // ACCELERE: the hits in the same time, closer and closer, or the other way; every hits and rush kept apart in one number.
    {
        bool kept = true;
        for (int h = 1; h <= 8; h++) for (int u = -kRushMax; u <= kRushMax; u++) {
            const int v = roll_value(h, u);
            kept = kept && v >= -kFineMax && v <= kFineMax && roll_hits(v) == h && roll_rush(v) == (h < 2 ? 0 : u);
        }
        t.check("ACCELERE and ROULEMENT kept together", kept);
        Groove g;
        g.init();
        g.set_step(kDrums, 1, 4, true), g.record_movement(kDrums, 1, kShape, 4, kFineMax);
        float gap[3][2];
        for (int u = 0; u < 3; u++) {
            g.record_movement(kDrums, 1, kRoll, 4, roll_value(4, (u - 1) * kRushMax));
            gap[u][0] = g.step_hit_at(kDrums, 1, 4, 1), gap[u][1] = g.step_hit_at(kDrums, 1, 4, 3) - g.step_hit_at(kDrums, 1, 4, 2);
        }
        t.check("ACCELERE: even at 0, tighter to the right, wider to the left", gap[1][0] > 3.99f && gap[1][0] < 4.01f && gap[2][0] > 3.0f * gap[2][1] && gap[0][1] > 3.0f * gap[0][0]);
    }
    // CLR, a TRK held: that track's settings as made, its notes and its instrument kept. A pad held: that pad's own only.
    for (int t2 = 0; t2 < kTrackCount; t2++) {
        Groove g;
        g.init();
        const int kind = g.kind(t2);
        for (int r = 0; r < kRows; r++) for (int p = 0; p < kParamCount; p++) if (!g.kept_setting(t2, p)) g.set_param(t2, r, p, 9 + p);
        for (int q = 0; q < 15; q++) if (q >= kSoundSettings) g.set_synth(t2, 0, q, 11); else g.set_sound(t2, q, 11);
        for (int k = 0; k < Groove::kStripSettings; k++) g.set_strip(t2, k, 3);
        g.set_mix(t2, kMixVolume, 40), g.set_knob_mod(t2, 1, 7, 33);
        g.set_step(t2, 2, 6, true), g.record_movement(t2, 2, kPitch, 6, 3), g.record_strip(t2, Groove::kTremolo, 9, 66), g.set_nudge(t2, 2, 6, -12);
        g.settings_back(t2);
        bool made = g.mix(t2, kMixVolume) == kTrackVolumeStart;
        for (int r = 0; r < kRows; r++) for (int p = 0; p < kParamCount; p++) made = made && (g.kept_setting(t2, p) || g.param(t2, r, p) == g.param_start(t2, p));
        for (int q = 0; q < 15; q++) made = made && (q < kSoundSettings ? g.sound(t2, q) == g.synth_start(t2, q) : melodic_slot(t2) < 0 || g.synth_get(t2, 0, q) == g.synth_start(t2, q));
        for (int k = 0; k < Groove::kStripSettings; k++) made = made && g.strip_get(t2, k) == Groove::strip_start(t2, k);
        t.check("CLR, a TRK held: every setting as made", made && g.knob_mod(t2, 1, 7) == 0 && g.strip_movement(t2, Groove::kTremolo, 9) == kNoMovement);
        t.check("CLR, a TRK held: the notes and the instrument stay", g.kind(t2) == kind && g.step(t2, 2, 6) && g.movement(t2, 2, kPitch, 6) == 3 && g.nudge(t2, 2, 6) == -12);
    }
    {
        Groove g;
        g.init();
        g.set_param(kDrums, 1, kDrumGain, 20), g.set_param(kDrums, 2, kDrumGain, 20), g.set_synth(kDrums, 1, 0, 9), g.set_step(kDrums, 1, 4, true);
        g.pad_back(kDrums, 1);
        t.check("CLR, a pad held: that drum's settings only, its notes stay", g.param(kDrums, 1, kDrumGain) == g.param_start(kDrums, kDrumGain) &&
                g.param(kDrums, 2, kDrumGain) == 20 && g.synth_get(kDrums, 1, 0) == 0 && g.step(kDrums, 1, 4));
    }
    return t.finish();
}

// (on a stack of its own: every_check keeps a hundred Grooves on it, more than the PC's 8 MB)
int main() {
    int result = 1;
    pthread_attr_t large;
    pthread_attr_init(&large);
    pthread_attr_setstacksize(&large, 256u << 20);
    pthread_t thread;
    if (pthread_create(&thread, &large, [](void *out) -> void * { *static_cast<int *>(out) = checks(); return nullptr; }, &result) != 0) return 1;
    pthread_join(thread, nullptr);
    return result;
}
