// The LOOPER's takes while the music plays (app/takes.hpp), someone singing along to what they hear:
// python3 -B <sdk>/tools/host_test.py app takes
#include <enaga/testing.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../groove.hpp"
#include "../recorder.hpp"
#include "../takes.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {

constexpr double kTempo = 120.0, kBar = 96000.0;        // a bar: 2 s
constexpr uint32_t kHeardLate = Groove::kStepsLate + 2 * kHalfFrames;   // a step sequenced, its loop heard
constexpr uint32_t kAiryLate = 5;             // (a tenth of a ms: the voices' longer filter to 48 kHz, groove.cpp's airy)

struct App : Takes::Host {
    Groove g;
    Recorder rec;
    Takes takes;
    uint32_t frame = 0;                                 // since PLAY, as sequenced
    int laid = 0, done = 0, kept = 0, empty = 0, last_id = 0, bars = 0;
    uint32_t bar = 0, kept_frames = 0;
    std::vector<float> out;
    float (*sung)(double bar) = nullptr;                // what is sung at that place of the song, as heard
    float leak = 0.0f;                                  // how much of what is heard the microphone takes in (headphones not far)

    void take_changes() override {}
    void take_lays(int row, uint32_t b, int n) override {   // (as EasyDaw::take_lays, without the other lines)
        laid++, bar = b, bars = n;
        const int per = g.steps_per_bar(kVoice3, 0);
        int had = g.length(kVoice3, 0) / per, want = had < n ? n : had;
        if (want > had) {
            for (int r = 0; r < kRows; r++)
                for (int st = had * per; st < want * per; st++) {
                    g.set_step(kVoice3, r, st, g.step(kVoice3, r, st % (had * per)));
                    g.record_movement(kVoice3, r, kLength, st, g.movement(kVoice3, r, kLength, st % (had * per)));
                }
            g.set_length(kVoice3, want * per);
        }
        for (int st = 0; st < kMaxSteps; st++) g.set_step(kVoice3, row, st, false);
        for (int b2 = int(b) % n; b2 < want; b2 += n) {
            g.set_step(kVoice3, row, b2 * per, true);
            g.record_movement(kVoice3, row, kLength, b2 * per, note_length_of(n * per));
        }
    }
    void take_done(int, int id, bool) override { done++, last_id = id; }
    void take_kept(int, uint32_t n) override { kept++, kept_frames = n; }
    void take_empty(int) override { empty++; }
    void breathe() override {}

    void start() {
        g.init();
        for (int t = 0; t < kTrackCount; t++) g.clear_track(t);
        g.set_length(kVoice3, 16);
        rec.init();
        takes.init(&g, &rec, this);
        g.set_chains(true);
        g.set_live_track(kVoice3);
        enaga::clock::set_tempo(float(kTempo));
        enaga::clock::start();
    }
    // Up to that bar of the song, as heard.
    void to(double b) {
        while (double(frame) - kHeardLate < b * kBar) {
            float in[2 * kJobFrames], l[kJobFrames] = {}, r[kJobFrames] = {};
            for (uint32_t i = 0; i < kJobFrames; i++) in[2 * i] = in[2 * i + 1] = sung ? sung((double(frame + i) - kHeardLate) / kBar) : 0.0f;
            if (leak > 0.0f && frame >= kJobFrames) for (uint32_t i = 0; i < 2 * kJobFrames; i++) in[i] += leak * out[frame - kJobFrames + i / 2];
            const double per = kTempo * double(ENAGA_CLOCK_PPQN) / 60.0 / 48000.0;
            const enaga::clock::State s = enaga::clock::state();
            rec.process(in, kJobFrames);
            takes.heard(kJobFrames, double(s.position) + double(s.fraction) - double(kHeardLate) * per, per, s.running != 0);
            enaga::clock::Tick ticks[32];
            uint32_t count = 0;
            for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) {
                const uint32_t more = enaga::clock::ticks(ticks + count, 16);
                for (uint32_t i = count; i < count + more; i++) ticks[i].frame += at;
                count += more;
            }
            g.set_clock_view(&s);                       // (the clock as its first block found it: AheadJob::clock)
            g.render(ticks, count, l, r, kJobFrames);
            g.set_clock_view(nullptr);
            for (uint32_t i = 0; i < kJobFrames; i++) out.push_back(l[i] + r[i]);
            frame += kJobFrames;
            takes.update(uint32_t(double(frame) / 48.0));
        }
    }
};

// A tune that is not twice the same within 4 bars: a tone a beat, each its own note.
float tune(double bar) {
    if (bar < 0.0) return 0.0f;
    const double beat = bar * 4.0, in = beat - std::floor(beat);
    const int k = int(std::floor(beat)) % 16;
    const double hz = 200.0 + 40.0 * ((k * 7) % 16);
    const double env = std::sin(M_PI * in);
    return float(0.3 * env * std::sin(2.0 * M_PI * hz * bar * 2.0));
}
float quiet(double) { return 0.0f; }
// The room's hiss, and a word (a tone) on beat 3 of each bar, a tenth of a bar long.
float word(double bar) {
    static uint32_t seed = 1;
    seed = seed * 1664525u + 1013904223u;
    const double in = bar - std::floor(bar);
    return 0.003f * (float(seed >> 16) / 32768.0f - 1.0f) + (bar > 0 && in >= 0.5 && in < 0.6 ? float(0.3 * std::sin(2.0 * M_PI * 400.0 * in * 2.0)) : 0.0f);
}
float drone(double bar) { return float(0.05 * std::sin(2.0 * M_PI * 300.0 * bar * 2.0)); }

// How well what came out from bar a to b (as heard) is what was sung from bar `was` on: the best place within 100 frames, and how
// far it is; 1.0: the same.
double match(const App &x, double a, double b, double was, int *off, float (*sung)(double) = tune) {
    double best = -1.0;
    for (int d = -100; d <= 100; d++) {
        double xy = 0, xx = 0, yy = 0;
        for (double f = a * kBar; f < b * kBar; f += 7.0) {
            const double o = x.out[size_t(f) + kHeardLate + kAiryLate + size_t(200) + size_t(d) - 200], s = sung((f - a * kBar) / kBar + was);
            xy += o * s, xx += o * o, yy += s * s;
        }
        const double c = xy / std::sqrt(xx * yy + 1e-12);
        if (c > best) best = c, *off = d;
    }
    if (std::getenv("SAY")) std::printf("  match %.2f-%.2f: %.3f, %d off\n", a, b, best, *off);
    return best;
}
// How much of a tone is in there.
double tone(const App &x, double a, double b, double hz) {
    double c = 0, d = 0, n = 0;
    for (double f = a * kBar; f < b * kBar; f++, n++) {
        const double o = x.out[size_t(f) + kHeardLate], w = 2.0 * M_PI * hz * f / 48000.0;
        c += o * std::cos(w), d += o * std::sin(w);
    }
    return 2.0 * std::sqrt(c * c + d * d) / n;
}
double loud(const App &x, double a, double b) {
    double e = 0;
    size_t n = 0;
    for (double f = a * kBar; f < b * kBar; f++, n++) e += std::pow(double(x.out[size_t(f) + kHeardLate]), 2);
    if (std::getenv("SAY")) std::printf("  loud %.2f-%.2f: %.4f\n", a, b, std::sqrt(e / double(n)));
    return std::sqrt(e / double(n));
}
// The biggest jump of the wave's slope: a click.
double jump(const App &x, double a, double b) {
    double most = 0;
    size_t where = 0;
    for (size_t i = size_t(a * kBar) + kHeardLate; i < size_t(b * kBar) + kHeardLate; i++)
        if (const double d = std::fabs(double(x.out[i + 1]) - 2.0 * x.out[i] + x.out[i - 1]); d > most) most = d, where = i;
    if (std::getenv("SAY")) std::printf("  jump %.2f-%.2f: %.3f at %.4f\n", a, b, most, (double(where) - kHeardLate) / kBar);
    return most;
}

}  // namespace

int main() {
    Checks t;
    int off = 0;
    t.check("a take stopped in its first bar: one bar", take_bars(0.2, 4, false) == 1 && take_bars(0.9, 4, false) == 1);
    t.check("a little late: the bar before was the last", take_bars(1.2, 4, false) == 1 && take_bars(2.4, 4, false) == 2 && take_bars(1.1, 4, true) == 1);
    t.check("else the bar is finished", take_bars(1.6, 4, false) == 2 && take_bars(2.6, 4, false) == 4 && take_bars(3.2, 4, false) == 4);
    t.check("on 3 bars: 1 or 3", take_bars(1.6, 3, true) == 3 && take_bars(3.3, 3, true) == 3);
    t.check("at 60, 4 bars; at 40, 2", take_most(192000.0, false) == 4 && take_most(288000.0, false) == 2);

    {   // One bar, ended before its end: round and round from the next bar on, exactly where it was sung.
        static App x;
        x.sung = tune;
        x.start();
        x.to(0.5);
        x.takes.listen(true);
        x.takes.start(0, false);
        x.to(0.9);
        t.check("it waits for the bar", x.takes.state() == Takes::kWait && x.takes.at() < 0.0 && x.takes.at() > -0.2);
        x.to(1.7);
        t.check("it records", x.takes.state() == Takes::kTake);
        x.takes.end();
        x.to(2.1);
        t.check("one bar, laid on every bar", x.laid == 1 && x.bars == 1 && x.g.step(kVoice3, 0, 0) && !x.takes.on() && x.kept == 1);
        x.sung = quiet;
        x.to(5.2);
        for (double b : {2.0, 3.0, 4.0}) {
            const double same = match(x, b + 0.01, b + 0.98, 1.01, &off);
            char what[80];
            std::snprintf(what, sizeof what, "heard at bar %.0f as it was sung (%.3f, %d frames off)", b, same, off);
            t.check(what, same > 0.96 && off >= -2 && off <= 2);
        }
        t.check("never a click", jump(x, 1.0, 5.0) < 0.05);

        // Muted, it goes on unheard; heard again, it is in time.
        x.g.set_row_paused(kVoice3, 0, true);
        x.to(6.4);
        t.near("muted: silent", loud(x, 5.5, 6.4), 0.0, 1e-3);
        x.g.set_row_paused(kVoice3, 0, false);
        x.to(7.2);
        t.check("heard again in the middle of the bar, in time", match(x, 6.5, 6.98, 1.5, &off) > 0.96 && off >= -4 && off <= 4);
        t.check("no click", jump(x, 5.0, 7.0) < 0.05);
        x.g.set_muted(kVoice3, true);
        x.to(7.7);
        t.near("the track muted: silent", loud(x, 7.4, 7.6), 0.0, 1e-3);
        x.g.set_muted(kVoice3, false);
        // (what is sung next begins on the bar itself, wherever the job that holds it does)
        x.sung = [](double b) { return b < 8.0 ? 0.0f : float(0.04 * std::sin(2.0 * M_PI * 900.0 * b * 2.0)); };
        x.to(8.0);
        t.check("and back in time", match(x, 7.8, 7.98, 1.8, &off) > 0.96);

        // A layer over it, two rounds, then taken off, and put back.
        x.takes.start(0, true);
        x.to(9.5);
        t.check("a layer goes on", x.takes.state() == Takes::kLayer);
        const double before = loud(x, 4.0, 5.0);
        x.to(10.0);
        x.takes.end();
        x.sung = quiet;
        x.to(12.1);
        t.check("the layer is heard with the loop", tone(x, 11.0, 12.0, 900.0) > 0.1 && tone(x, 9.0, 10.0, 900.0) > 0.05 && x.done == 2);
        const double k = match(x, 11.02, 11.97, 1.02, &off);
        t.check("the loop still there", k > 0.4 && k < 0.95 && off >= -2 && off <= 2);
        t.check("no click", jump(x, 8.0, 12.0) < 0.08);
        double most = 0;                                // (in the loop itself: past it the master's limiter rounds the peaks)
        for (int i = 1; i < 95999; i++) {
            const float *const l = x.g.loop_frames(0);
            most = std::max(most, std::fabs(double(l[i + 1]) - 2.0 * l[i] + l[i - 1]));
        }
        t.check("no click written in it", most < 0.03);
        const int id = x.last_id;
        t.check("it can be taken off", x.takes.can_flip(id, true) && !x.takes.can_flip(id, false));
        x.takes.flip();
        x.to(14.1);
        t.check("taken off: the loop as before", match(x, 13.02, 13.97, 1.02, &off) > 0.96);
        t.near("as loud as before", loud(x, 13.0, 14.0), before, 0.02 * before);
        t.check("and only once", !x.takes.can_flip(id, true) && x.takes.can_flip(id, false));
        x.takes.flip();
        x.to(16.1);
        t.check("put back", tone(x, 15.0, 16.0, 900.0) > 0.1 && tone(x, 13.0, 14.0, 900.0) < 0.01);
        t.check("no click", jump(x, 12.0, 16.0) < 0.08);
    }
    {   // As a cassette: a pad held records over what was there, at its place; barely touched, nothing.
        static App x;
        x.sung = tune;
        x.start();
        x.to(1.25);
        x.takes.tape(0);
        x.to(1.75);
        t.check("the tape runs", x.takes.state() == Takes::kTape && x.done == 0);
        x.takes.tape_end(true);
        x.sung = quiet;
        x.to(4.0);
        int off = 0;
        t.check("one bar, one step", x.bars == 1 && x.g.step(kVoice3, 0, 0) && x.g.loop_length(0) == 96000 && !x.takes.on());
        t.check("heard at its place", match(x, 3.27, 3.73, 1.27, &off) > 0.97 && off >= -3 && off <= 3);
        t.near("nothing before it", loud(x, 3.02, 3.23), 0.0, 1e-3);
        x.to(4.4);
        x.sung = [](double b) { return float(0.2 * std::sin(2.0 * M_PI * 900.0 * b * 2.0)); };
        x.to(4.5);
        x.takes.tape(0);
        x.to(5.0);
        x.takes.tape_end(true);
        x.sung = quiet;
        x.to(8.0);
        t.check("the rest stays", match(x, 7.27, 7.47, 1.27, &off) > 0.97);
        t.check("the new one alone where it was held", tone(x, 7.52, 7.97, 900.0) > 0.3 && match(x, 7.52, 7.73, 1.52, &off) < 0.3);
        t.check("no click", jump(x, 6.0, 8.0) < 0.08);
        const int id = x.last_id, done = x.done;
        x.takes.tape(0);
        x.to(8.05);
        x.takes.tape_end(false);
        x.to(10.0);
        t.check("a touch changes nothing", x.done == done && match(x, 9.27, 9.47, 1.27, &off) > 0.97);
        x.takes.tape(0);
        x.to(10.6);
        x.takes.tape_end(true);
        x.to(12.0);
        t.check("nor does silence", x.empty == 1 && x.done == done && match(x, 11.27, 11.47, 1.27, &off) > 0.97);
        x.takes.flip();
        x.to(14.0);
        t.check("taken off", x.takes.can_flip(id, false) && match(x, 13.27, 13.73, 1.27, &off) > 0.97);
        x.sung = tune;
        x.takes.tape(1);
        x.to(17.3);
        x.takes.tape_end(true);
        x.sung = quiet;
        x.g.set_row_paused(kVoice3, 0, true);
        x.to(20.0);
        t.check("held for rounds: the last one stays", match(x, 19.32, 19.97, 16.32, &off) > 0.95 && match(x, 19.02, 19.27, 17.02, &off) > 0.95);
        // Pad after pad with nothing between: the second is touched while the first is put in place.
        x.g.set_row_paused(kVoice3, 1, true);
        x.sung = tune;
        x.to(21.1);
        x.takes.tape(2);
        x.to(21.6);
        x.takes.tape_end(true);
        x.takes.tape(3);
        t.check("put in place little by little", x.takes.state() == Takes::kPut);
        x.to(21.9);
        x.takes.tape_end(true);
        x.sung = quiet;
        x.to(25.0);
        t.check("one after the other, nothing lost", !x.takes.on() && match(x, 24.12, 24.88, 21.12, &off) > 0.97);
    }
    {   // A cassette of 2 bars, then a pad of 1 made longer: what was there twice under the new one; what stays under it (keep).
        static App x;
        x.sung = tune;
        x.start();
        x.to(3.2);
        x.takes.tape(0, {2});
        x.to(4.4);
        x.takes.tape_end(true);
        x.sung = quiet;
        x.to(8.0);
        int off = 0;
        t.check("two bars", x.bars == 2 && x.g.loop_length(0) == 192000 && x.g.length(kVoice3, 0) == 32);
        t.check("each at its place", match(x, 7.22, 7.97, 3.22, &off) > 0.97 && off >= -3 && off <= 3 && match(x, 6.02, 6.37, 4.02, &off) > 0.94);
        x.g.set_row_paused(kVoice3, 0, true);
        x.sung = tune;
        x.to(8.1);
        x.takes.tape(1, {1});
        x.to(8.5);
        x.takes.tape_end(true);
        x.sung = [](double b) { return float(0.2 * std::sin(2.0 * M_PI * 900.0 * b * 2.0)); };
        x.to(9.2);
        x.takes.tape(1, {2, 1, 0});
        x.to(9.4);
        x.takes.tape_end(true);
        x.sung = quiet;
        x.to(13.0);
        t.check("one bar made two", x.g.loop_length(1) == 192000 && match(x, 12.12, 12.47, 8.12, &off) > 0.95 && tone(x, 11.22, 11.38, 900.0) > 0.3 && match(x, 11.41, 11.47, 8.41, &off) > 0.9);
        x.sung = [](double b) { return float(0.2 * std::sin(2.0 * M_PI * 900.0 * b * 2.0)); };
        x.to(14.2);
        Takes::Tape under = {2, 2};
        under.keep = 0.5f;
        x.takes.tape(1, under);
        x.to(14.4);
        x.takes.tape_end(true);
        x.sung = quiet;
        x.to(17.0);
        const double a = std::fabs(tone(x, 16.22, 16.38, 900.0));
        t.check("kept under it", a > 0.3 && std::pow(loud(x, 16.22, 16.38), 2) > 0.53 * a * a);   // (alone, a sine is 0.5, held at 0.9 a little less)
        t.check("no click", jump(x, 10.0, 17.0) < 0.12);
    }
    {   // A free tape, sung over a loop that stutters (BEGAIE): all of it on the tape, not only over the piece heard.
        static App x;
        static double hz;
        hz = 440.0;
        x.sung = [](double b) { return float(0.2 * std::sin(2.0 * M_PI * hz * b * 2.0)); };
        x.start();
        x.g.set_tape(Groove::kTapeFree, 2);
        Takes::Tape how = {2};
        how.free = true;
        x.to(1.0);
        x.takes.tape(0, how);
        x.to(3.2);
        x.takes.tape_end(true);
        x.to(5.0);
        x.g.set_param(kVoice3, 0, kFx2, kAmountMax);
        hz = 660.0;
        x.to(6.0);
        x.takes.tape(0, how);
        x.to(8.2);
        x.takes.tape_end(true);
        x.to(9.0);
        x.g.set_param(kVoice3, 0, kFx2, 0);
        x.sung = quiet;
        x.to(14.0);
        double least = 1e9, most = 0;
        for (double b = 11.05; b < 12.9; b += 0.1) {
            int ups = 0;
            for (double f = b * kBar; f < (b + 0.1) * kBar; f++) ups += x.out[size_t(f) + kHeardLate] <= 0 && x.out[size_t(f) + kHeardLate + 1] > 0;
            const double heard = ups / (0.1 * kBar / 48000.0);
            least = std::min(least, heard), most = std::max(most, heard);
        }
        std::printf("  over a stutter: %.0f to %.0f Hz\n", least, most);
        t.check("sung over a stutter, all of it", least > 640.0 && most < 680.0);
    }
    {   // A free tape: slowed down while it is written, it comes out as much higher at its usual speed; the speed moved, no click.
        static App x;
        x.sung = [](double b) { return b < 0 ? 0.0f : float(0.2 * std::sin(2.0 * M_PI * 440.0 * b * 2.0)); };
        x.start();
        x.g.set_tape(Groove::kTapeFree, 2);
        Takes::Tape how = {2};
        how.free = true;
        x.g.set_strip(kVoice3, Groove::kTapeSpeed, -12);
        x.to(1.0);
        x.takes.tape(0, how);
        x.to(2.0);
        x.takes.tape_end(true);
        x.sung = quiet;
        x.to(7.0);
        const auto heard = [&](double a, double b) {   // (its pitch, by the times it goes up through 0; how loud)
            int ups = 0;
            double first = 0, last = 0;
            for (double f = a * kBar; f < b * kBar; f++) {
                const double u = x.out[size_t(f) + kHeardLate], v = x.out[size_t(f) + kHeardLate + 1];
                if (u <= 0 && v > 0) { last = f - u / (v - u); if (!ups++) first = last; }
            }
            const double hz = ups > 1 ? (ups - 1) * 48000.0 / (last - first) : 0;
            if (std::getenv("SAY")) std::printf("  %.2f-%.2f: %.2f Hz, %.3f\n", a, b, hz, loud(x, a, b));
            return hz;
        };
        t.check("a loop of 2 bars", x.g.loop_length(0) == 192000 && x.done == 1);
        // (from half a bar in at half speed: a quarter to a half of it. Round in 4 bars: heard again from bar 5 to 6)
        t.near("as it was sung, at the speed it was sung", heard(5.05, 5.95), 440.0, 0.5);
        t.near("nothing before", loud(x, 4.2, 4.95), 0.0, 1e-3);
        t.near("nor after", loud(x, 6.05, 6.9), 0.0, 1e-3);
        x.g.set_strip(kVoice3, Groove::kTapeSpeed, 0);
        x.to(12.0);
        double high = 0, at = 0;
        for (double b = 8.0; b < 10.0; b += 0.05) if (loud(x, b, b + 0.05) > high) high = loud(x, b, b + 0.05), at = b;
        t.near("an octave up at the usual speed", heard(at, at + 0.05), 880.0, 4.0);
        // Sung over it while the speed goes up and down: played back with the same moves, it is as it was sung.
        x.sung = [](double b) { return float(0.2 * std::sin(2.0 * M_PI * 440.0 * b * 2.0)); };
        x.takes.tape(1, how);
        for (int i = 0; i < 24; i++) x.g.set_strip(kVoice3, Groove::kTapeSpeed, i < 12 ? i : 24 - i), x.to(12.0 + (i + 1) * 0.05);
        x.takes.tape_end(true);
        x.sung = quiet;
        x.g.set_strip(kVoice3, Groove::kTapeSpeed, 0);
        x.to(18.0);
        t.check("the moves are on the tape", heard(16.0, 18.0) > 200.0);
        t.check("no click", jump(x, 4.0, 17.9) < 0.12);
        // Backwards, and very slow.
        x.g.set_strip(kVoice3, Groove::kTapeSpeed, -24);
        x.to(18.5);
        x.sung = [](double b) { return float(0.2 * std::sin(2.0 * M_PI * 300.0 * b * 2.0)); };
        x.takes.tape(2, how);
        x.to(19.5);
        x.takes.tape_end(true);
        x.sung = quiet;
        x.g.set_row_paused(kVoice3, 0, true), x.g.set_row_paused(kVoice3, 1, true);
        x.to(20.0);
        // Back on the bars: each loop where its step puts it.
        x.g.set_tape(Groove::kTapeBars, 2);
        x.takes.regroup();
        x.to(24.0);
        t.check("four times as high at the usual speed", [&] {
            for (double b = 21.0; b < 23.0; b += 0.02) if (loud(x, b, b + 0.02) > 0.2) return std::fabs(heard(b + 0.02, b + 0.08) - 1200.0) < 12.0;
            return false;
        }());
        x.to(26.0);
        double same = 0, all = 0;
        for (double f = 22.0 * kBar; f < 24.0 * kBar; f++) { const double p = x.out[size_t(f) + kHeardLate], q = x.out[size_t(f + 2 * kBar) + kHeardLate]; same += (p - q) * (p - q), all += p * p; }
        t.check("on the bars again", all > 1.0 && same < 0.01 * all);
    }
    {   // Pad after pad, the first ended late: nothing lost, no bar in between.
        static App x;
        x.sung = tune;
        x.start();
        x.takes.listen(true);
        x.to(1.05);
        x.takes.start(1, false);                        // (just after the bar: that bar)
        t.check("a pad touched just after the bar takes it", x.takes.at() > 0.0);
        x.to(3.2);
        x.takes.start(2, false);                        // (late: bars 1, 2 were the first; this one began at 3)
        x.to(3.5);
        t.check("the next one began on the bar", x.takes.row() == 2 && x.takes.state() == Takes::kTake && x.takes.at() < 0.6);
        t.check("the first has 2 bars, on a track of 2", x.bars == 2 && x.g.length(kVoice3, 0) == 32 && x.g.step(kVoice3, 1, 16) && !x.g.step(kVoice3, 1, 0));
        x.to(3.8);
        t.check("it joins in where it would be", match(x, 3.4, 3.78, 1.4, &off) > 0.94 && off >= -40 && off <= 40);
        x.to(4.3);
        x.g.set_row_paused(kVoice3, 1, true);
        x.to(5.9);
        x.takes.end();                                  // (nearly 3 bars: it goes on to 4)
        x.to(7.3);
        x.sung = quiet;
        t.check("the second: 4 bars, the track too", x.bars == 4 && x.g.length(kVoice3, 0) == 64);
        t.check("the first still twice in it", x.g.step(kVoice3, 1, 16) && x.g.step(kVoice3, 1, 48));
        x.to(11.1);
        t.check("the second as it was sung", match(x, 7.02, 10.95, 3.02, &off) > 0.96 && off >= -2 && off <= 2);
        t.check("no click", jump(x, 1.0, 11.0) < 0.05);
        const float a = x.g.loop_frames(2)[1000];
        x.takes.flip();
        x.to(11.5);
        t.check("undone: the pad empty again", x.g.loop_length(2) == 0);
        x.takes.listen(false);                          // (REC no longer lit)
        x.takes.flip();
        x.to(12.0);
        t.check("redone", x.g.loop_length(2) == 384000 && x.g.loop_frames(2)[1000] == a);
        x.to(12.6);
        t.check("the microphone closed, it is heard at once, where it would be", !x.rec.rolling() && match(x, 12.1, 12.55, 4.1, &off) > 0.9);
        x.takes.keep_aside(2);                          // (emptied, the music playing: it can come back)
        x.g.stop_loop(2);
        x.g.set_loop_length(2, 0);
        const int gone = x.takes.changed(2, 0.0f);
        x.to(13.0);
        t.check("emptied: silent", loud(x, 12.7, 12.95) < 1e-3 && x.takes.can_flip(gone, true));
        x.takes.flip();
        x.to(13.6);
        t.check("back, where it would be", x.g.loop_length(2) == 384000 && x.g.loop_frames(2)[1000] == a && match(x, 13.1, 13.55, 5.1, &off) > 0.9);
    }
    {   // Nothing sung: nothing changed. The music stopped in the middle: kept, whole bars.
        static App x;
        x.sung = tune;
        x.start();
        x.takes.start(0, false);
        x.to(1.7);
        x.takes.end();
        x.to(3.1);
        const uint32_t had = x.g.loop_length(0);
        t.check("from PLAY: its first bar on, two bars", had == 192000 && x.done == 1 && x.bar == 0);
        x.sung = quiet;
        x.takes.start(0, false);
        x.to(4.5);
        t.near("recorded over: not heard", loud(x, 4.2, 4.5), 0.0, 1e-3);
        x.takes.end();
        x.to(6.0);
        t.check("nothing heard: as it was", x.empty == 1 && x.g.loop_length(0) == had && loud(x, 5.3, 5.8) > 0.01);
        x.sung = tune;
        x.to(6.3);                                     // (well past the bar: right on it, a rounding chose which bar)
        x.takes.start(3, false);
        x.to(8.4);
        x.takes.finish();
        t.check("stopped in its second bar: two bars, silent to the end", !x.takes.on() && x.kept_frames == 192000 && x.g.loop_frames(3)[50000] != 0.0f &&
                x.g.loop_frames(3)[150000] == 0.0f);

    }
    {   // The longest: 4 bars by itself.
        static App x;
        x.sung = tune;
        x.start();
        x.takes.start(5, false);
        x.to(6.0);
        t.check("it ends by itself after 4 bars", !x.takes.on() && x.kept_frames == 384000);
        t.check("and is heard at once", match(x, 5.02, 5.9, 1.02, &off) > 0.96);
    }
    {   // ETIREMENT on a loop just taken (another sound in its place), then recorded over, undone: the recording itself comes back.
        static App x;
        static std::vector<float> longer(300000);
        constexpr int kSound = kRows + kVoiceTracks;
        x.sung = tune;
        x.start();
        x.takes.start(0, false);
        x.to(1.7);
        x.takes.end();
        x.to(3.0);
        t.check("a take: the recording stretching starts from", x.g.made_length(kSound) == 192000 && x.g.bared(kSound) && x.g.loop_plain(0));
        const float was = x.g.loop_frames(0)[50000];
        for (size_t i = 0; i < longer.size(); i++) longer[i] = 0.1f * float(std::sin(double(i) * 0.05));
        x.g.wear(kSound, longer.data(), 300000, 0.0f, nullptr);
        t.check("no layer on it from then on", !x.g.loop_plain(0));
        x.to(3.5);
        t.check("stretched: heard longer, its recording whole", !x.g.wearing(kSound) && x.g.loop_length(0) == 300000 && x.g.made_length(kSound) == 192000 && !x.g.loop_plain(0));
        x.takes.start(0, false);
        x.to(4.7);
        x.takes.end();
        x.to(5.6);
        t.check("recorded over: the new one, as it is", x.g.loop_length(0) == 96000 && x.g.made_length(kSound) == 96000 && !x.g.plays(longer.data()));
        x.takes.flip();
        x.to(6.0);
        t.check("undone: the first recording, whole", x.g.loop_length(0) == 192000 && x.g.made_length(kSound) == 192000 && x.g.loop_frames(0)[50000] == was &&
                x.g.bared(kSound));
    }
    {   // The gate, on a take and on a layer: a word on beat 3 and the room's hiss around it, which must not pile up.
        static App x;
        x.sung = word;
        x.start();
        x.takes.listen(true);
        x.to(0.8);
        x.takes.start(0, false);
        x.to(1.7);
        x.takes.end();
        x.to(2.2);
        const float *const l = x.g.loop_frames(0);
        auto level = [&](uint32_t from, uint32_t to) { double e = 0; for (uint32_t i = from; i < to; i++) e += double(l[i]) * l[i]; return std::sqrt(e / (to - from)); };
        const double raw = 0.003 / std::sqrt(3.0) * 3.0;   // (the hiss, brought up as the word is: 0.9 / 0.3)
        t.check("the bar whole", x.g.loop_length(0) == 96000);
        t.near("the hiss before the word, -14 dB", level(5000, 40000) / raw, 0.2, 0.03);
        t.near("the hiss after it, to the end", level(75000, 95000) / raw, 0.2, 0.03);
        t.near("the word as loud as sung, on its beat", level(48000, 57600), 0.9 / std::sqrt(2.0), 0.02);
        t.check("its first wave whole", level(48000, 48480) > 0.6 && level(47000, 47900) < 0.02);
        x.takes.start(0, true);
        x.to(4.45);
        x.takes.end();
        x.to(4.6);
        t.check("a layer went on", x.done == 2);
        t.check("a layer's hiss adds little", level(5000, 40000) / raw < 0.45 && level(75000, 95000) / raw < 0.36);
        t.check("the loop's length as it was", x.g.loop_length(0) == 96000);
    }
    {   // A steady soft sound all along is no room: left alone.
        static App x;
        x.sung = drone;
        x.start();
        x.takes.listen(true);
        x.to(0.8);
        x.takes.start(0, false);
        x.to(1.7);
        x.takes.end();
        x.to(2.2);
        const float *const l = x.g.loop_frames(0);
        double least = 9.0;
        for (uint32_t i = 960; i + 960 < 95000; i += 960) {
            double e = 0;
            for (uint32_t k = 0; k < 960; k++) e += double(l[i + k]) * l[i + k];
            least = std::min(least, std::sqrt(e / 960));
        }
        t.near("a held note untouched", least, 0.9 / std::sqrt(2.0), 0.03);
    }
    std::vector<float> a(100, 0.8f), b(100, 0.8f);
    Blend blend;
    add_layer(a.data(), b.data(), 100, 1.0f, 1.0f, 1.0f, &blend);
    t.near("two as loud as each other: as loud as one", a[99], 0.8, 0.01);
    // Take after take over the same loop, it doesn't get louder (simon): nothing sung, the microphone hearing a little of the
    // headphones; and the same phrase sung each time. The cassette on the bars, free, and the usual LOOPER's layers.
    for (int kind = 0; kind < 6; kind++) {
        static App apps[6];
        App &x = apps[kind];
        const bool sings = kind % 2 != 0, free = kind / 2 == 1, layers = kind / 2 == 2;
        x.sung = tune;
        x.leak = sings ? 0.0f : 0.05f;
        x.start();
        x.takes.listen(true);
        if (!layers) x.g.set_tape(free ? Groove::kTapeFree : Groove::kTapeBars, 1);
        Takes::Tape how = {1};
        how.free = free, how.keep = 1.0f;
        const auto take = [&](double from, bool over) {
            x.to(from + 0.01);
            if (layers) x.takes.start(0, over);
            else x.takes.tape(0, how);
            x.to(from + (layers && !over ? 0.9 : 0.99));
            if (layers) x.takes.end();
            else x.takes.tape_end(true);
        };
        const auto level = [&](double *top) {
            const float *const l = x.g.loop_frames(0);
            double e = 0;
            *top = 0;
            for (uint32_t i = 0; i < 96000; i++) e += double(l[i]) * l[i], *top = std::max(*top, std::fabs(double(l[i])));
            return std::sqrt(e / 96000);
        };
        take(1.0, false);
        x.sung = sings ? [](double b) { return tune(b - std::floor(b) + 1.0); } : quiet;
        x.to(3.0);
        double top, last;
        const double first = level(&top);
        for (int n = 0; n < 8; n++) take(3.0 + 2.0 * n, true), x.to(5.0 + 2.0 * n);
        const double now = level(&last);
        char what[100];
        std::snprintf(what, sizeof what, "8 takes over it, %s, %s: %.3f to %.3f, top %.3f", layers ? "layers" : free ? "free" : "on the bars", sings ? "sung" : "nothing sung", first, now, last);
        t.check(what, now < 1.06 * first && now > 0.7 * first && last < 0.92);
        t.check("no click", jump(x, 2.0, 18.9) < 0.1);
    }
    {   // Three notes laid one over the other: all three there, as loud as each other or nearly.
        static App x;
        static double hz;
        x.sung = [](double b) { return float(0.3 * std::sin(2.0 * M_PI * hz * b * 2.0)); };
        x.start();
        x.takes.listen(true);
        x.g.set_tape(Groove::kTapeBars, 1);
        Takes::Tape how = {1};
        how.keep = 1.0f;
        const double notes[3] = {262.0, 330.0, 392.0};
        for (int n = 0; n < 3; n++) {
            hz = notes[n];
            x.to(1.01 + 2.0 * n);
            x.takes.tape(0, how);
            x.to(1.99 + 2.0 * n);
            x.takes.tape_end(true);
        }
        x.sung = quiet;
        x.to(9.0);
        const double a1 = tone(x, 7.1, 7.9, 262.0), a2 = tone(x, 7.1, 7.9, 330.0), a3 = tone(x, 7.1, 7.9, 392.0);
        std::printf("  a chord: %.3f %.3f %.3f\n", a1, a2, a3);
        t.check("a chord, laid note by note", a1 > 0.45 * a3 && a2 > 0.45 * a3 && a1 > 0.1);
    }
    return t.finish();
}
