// The groove engine on a PC: python3 -B <sdk>/tools/host_test.py app
// Renders the engine as audio() does, with the clock running, and checks when and how loud the drums play.
// groove.wav (in app/build/host-test/) is there to listen to.
#include <enaga/testing.hpp>

#include <cstdio>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {

// Renders `seconds` of the groove with the test clock, as audio() would: interleaved stereo.
Buffer run(Groove &groove, double seconds) {
    return render(frames(seconds), [&](float *left, float *right, int n) {
        enaga::clock::Tick ticks[32];
        const uint32_t count = enaga::clock::ticks(ticks, 32);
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

int main() {
    Checks t;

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
        t.check("a pad starts at once", first_above(out, 0.01) < 64);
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
            t.near("on the beat (frame)", double(hits[i]), double(i) * 24000.0, 64);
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
        if (!hits.empty()) t.near("next time round (frame)", double(hits[0]), 96000.0, 64);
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
        t.check("the pitch is kept within an octave", b.param(kDrums, kTomLow, kPitch) == 12);
    }

    // The echo repeats a hit a dotted eighth later (0.375 s at 120 BPM).
    {
        Groove groove;
        groove.init();
        for (int tr = 0; tr < kTrackCount; tr++) groove.clear_track(tr);
        groove.set_step(kDrums, kHatClosed, 0, true);
        groove.set_echo(kDrums, kHatClosed, 10);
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
        wet.set_reverb(kDrums, kHatClosed, 10);
        dry.hit(kDrums, kHatClosed, 127);
        wet.hit(kDrums, kHatClosed, 127);
        const Buffer d = channel(run(dry, 1.0), 0), w = channel(run(wet, 1.0), 0);
        t.above("the reverb's tail", rms(slice(w, 24000, 36000)), 20.0 * rms(slice(d, 24000, 36000)) + 1e-4);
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
        t.near("the swung step (frame)", double(first_above(out, 0.01)), 7875.0, 130);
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
            groove.set_param(kBass, 0, kLength, lengths[k]);
            run_clock(120.0f, 0);
            const Buffer out = channel(run(groove, 0.5), 0);
            level[k] = rms(slice(out, 4000, 5900));    // after a quarter step (1,500 frames), before the next step
        }
        t.below("a short note is over before a long one", level[0], 0.3 * level[1]);
        Groove g;
        g.set_param(kBass, 5, kLength, 50);
        t.check("the length stays in range, for the whole bass", g.param(kBass, 0, kLength) == kParamMax[kLength]);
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
            groove.set_param(kBass, 0, kLength, 8);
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
            g.set_param(kBass, 0, kLength, lengths[k]);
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
        short_tom.set_param(kDrums, kTomLow, kLength, 1);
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

    return t.finish();
}
