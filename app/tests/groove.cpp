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
        groove.hit(s, 127);
        const Buffer out = run(groove, 3.0);
        const Buffer start = slice(out, 0, size_t(frames(0.3)) * 2), end = slice(out, size_t(frames(2.5)) * 2, out.size());
        t.above("drum sounds", peak(start), 0.05);
        t.below("drum stays under full scale", peak(start), 1.0);
        t.below("drum dies away", peak(end), 0.001);
        t.check("the hit is counted", groove.fired(s) == 1);
    }

    // A pad plays at the top of the next block.
    {
        Groove groove;
        groove.hit(kKick, 127);
        const Buffer out = channel(run(groove, 0.1), 0);
        t.check("a pad starts at once", first_above(out, 0.01) < 64);
    }

    // A short drum on every beat at 120 BPM: once every 24,000 frames, on the frame.
    {
        Groove groove;
        for (int s = 0; s < kSoundCount; s++) groove.clear_sound(s);
        for (int step : {0, 4, 8, 12}) groove.set_step(kHatClosed, step, true);
        run_clock(120.0f, 0);
        const Buffer out = channel(run(groove, 2.2), 0);
        const std::vector<long> hits = onsets(out, 0.02f, 6000);
        if (!t.check("five hits in 2.2 s at 120 BPM", hits.size() == 5))
            for (long h : hits) std::printf("  hit at %ld\n", h);
        for (size_t i = 0; i < hits.size(); i++)
            t.near("on the beat (frame)", double(hits[i]), double(i) * 24000.0, 64);
        t.check("each counted", groove.fired(kHatClosed) == 5);
        t.check("the playhead is on a step", groove.playhead() >= 0 && groove.playhead() < kSteps);
    }

    // Steps can be put on and taken off: one snare on step 3 (the 4th sixteenth), 0.375 s in at 120 BPM.
    {
        Groove groove;
        for (int s = 0; s < kSoundCount; s++) groove.clear_sound(s);
        groove.toggle_step(kSnare, 3);
        t.check("step on", groove.step(kSnare, 3));
        run_clock(120.0f, 0);
        const Buffer out = channel(run(groove, 1.0), 0);
        t.near("snare on step 4", double(first_above(out, 0.01)), 18000.0, 64);
        groove.toggle_step(kSnare, 3);
        t.check("step off", !groove.step(kSnare, 3));
    }

    // A skip leaves out the next step's hit once (live recording, where the pad already played it).
    {
        Groove groove;
        for (int s = 0; s < kSoundCount; s++) groove.clear_sound(s);
        groove.set_step(kHatClosed, 0, true);
        groove.skip_next(kHatClosed, 0);
        run_clock(120.0f, 0);
        const Buffer out = channel(run(groove, 2.2), 0);
        const std::vector<long> hits = onsets(out, 0.02f, 6000);
        t.check("the skipped step is silent once, then plays", hits.size() == 1);
        if (!hits.empty()) t.near("next time round (frame)", double(hits[0]), 96000.0, 64);
    }

    // The whole default beat, loud, for listening: stays in a sane range.
    {
        Groove groove;
        groove.set_step(kClap, 12, true);
        groove.set_step(kTomLow, 14, true);
        groove.set_step(kTomHigh, 15, true);
        groove.set_step(kCowbell, 6, true);
        groove.set_step(kHatOpen, 10, true);
        run_clock(100.0f, 0);
        const Buffer out = run(groove, 6.0);
        t.below("the beat stays under 1.5 before the soft clip", peak(out), 1.5);
        t.above("and is loud enough", rms(out), 0.03);
        write_wav(output("groove.wav"), out);
    }

    return t.finish();
}
