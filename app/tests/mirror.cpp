// The effects with a second way of working on the knob's left (simon, 25 Dec), 0 in the middle, on a PC:
// python3 -B <sdk>/tools/host_test.py app mirror
#include <enaga/testing.hpp>

#include <cmath>
#include <memory>
#include <vector>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
// How much of a frequency there is in a sound, from a frame on.
double tone_at(const std::vector<float> &x, double hz, size_t from) {
    double c = 0, s = 0;
    for (size_t i = from; i < x.size(); i++) c += x[i] * std::cos(6.283185307 * hz * double(i) / 48000.0), s += x[i] * std::sin(6.283185307 * hz * double(i) / 48000.0);
    return 2.0 * std::sqrt(c * c + s * s) / double(x.size() - from);
}
// The hardest corner of a sound: a jump shows there, whatever the sound's level.
double corner(const std::vector<float> &x, size_t from) {
    double most = 0;
    for (size_t i = from + 3; i < x.size(); i++) most = std::fmax(most, std::fabs(double(x[i]) - 3.0 * x[i - 1] + 3.0 * x[i - 2] - x[i - 3]));
    return most;
}

void comb(Checks &t) {
    auto through = [](double hz, auto amount) {        // (a sine, PEIGNE's note 440 Hz)
        Comb c;
        std::vector<float> out;
        for (int b = 0; b < 600; b++) {
            float l[64], r[64];
            for (int i = 0; i < 64; i++) l[i] = r[i] = 0.2f * float(std::sin(6.283185307 * hz * double(b * 64 + i) / 48000.0));
            c.process(l, r, 64, amount(b), 440.0f);
            out.insert(out.end(), l, l + 64);
        }
        return out;
    };
    auto level = [&](double hz, int amount) { return tone_at(through(hz, [=](int) { return amount; }), hz, 19200) / 0.2; };
    const double r1 = level(440, 110), r2 = level(880, 110), l1 = level(440, -110), l2 = level(880, -110), l3 = level(1320, -110);
    std::printf("  PEIGNE at 440 Hz: right x%.2f x%.2f; left x%.2f x%.2f x%.2f\n", r1, r2, l1, l2, l3);
    t.check("PEIGNE right: every harmonic rings", r1 > 1.5 && r2 > 1.5);
    t.check("PEIGNE left: the same note, its odd harmonics alone", l1 > 1.5 && l3 > 1.5 && l2 < 0.7);
    const double still = corner(through(500, [](int) { return 0; }), 0);
    const double across = corner(through(500, [](int b) { return b < 200 ? 127 : b < 400 ? -127 : 127; }), 6400);
    std::printf("  PEIGNE thrown from one end to the other: corner %.5f (the sine %.5f)\n", across, still);
    t.below("PEIGNE from one side to the other: no jump", across, 0.02);
}

std::unique_ptr<Groove> made() {
    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    for (int t = 0; t < kTrackCount; t++) g->clear_track(t);
    return g;
}
// The song's left side for so many seconds at 120; `each` is called before every job (2.7 ms).
template <class F> std::vector<float> played(Groove &g, double seconds, F each) {
    enaga::clock::set_tempo(120.0f);
    enaga::clock::start();
    std::vector<float> out;
    for (int i = 0; i < int(seconds * 48000.0 / kJobFrames); i++) {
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
        out.insert(out.end(), l, l + kJobFrames);
    }
    enaga::clock::stop();
    return out;
}
double rms(const std::vector<float> &x, double from, double to) {   // (seconds)
    double e = 0;
    const size_t a = size_t(from * 48000), b = std::min(x.size(), size_t(to * 48000));
    for (size_t i = a; i < b; i++) e += double(x[i]) * x[i];
    return std::sqrt(e / double(b - a));
}
double apart(const std::vector<float> &a, const std::vector<float> &b) {   // how different, against the first's own level
    double e = 0, d = 0;
    for (size_t i = 0; i < a.size() && i < b.size(); i++) e += double(a[i]) * a[i], d += (double(a[i]) - b[i]) * (double(a[i]) - b[i]);
    return std::sqrt(d / e);
}
void held(Groove &g) {                                 // a pad's long chord
    for (int r : {0, 2, 4}) g.set_step(kPad, r, 0, true), g.set_param(kPad, r, kLength, 16);
}

void flanger(Checks &t) {
    auto pad = [](auto v) {
        auto g = made();
        held(*g);
        return played(*g, 4.0, [&](int i) { g->set_strip(kPad, Groove::kFlanger, v(i)); });
    };
    const auto dry = pad([](int) { return 0; }), right = pad([](int) { return 80; }), left = pad([](int) { return -80; });
    const double d = rms(dry, 0.5, 4), r = rms(right, 0.5, 4), l = rms(left, 0.5, 4);
    std::printf("  FLANGER: right %+.1f dB, left %+.1f dB; left from right %.2f\n", 20 * std::log10(r / d), 20 * std::log10(l / d), apart(right, left));
    t.check("FLANGER left: another sound than right", apart(right, left) > 0.2 && apart(dry, left) > 0.2);
    t.check("FLANGER left: about as loud", std::fabs(20 * std::log10(l / d)) < 4.0);
    const auto across = pad([](int i) { return i / 94 % 2 ? 127 : -127; });
    std::printf("  FLANGER thrown from one end to the other: corner %.4f (without %.4f)\n", corner(across, 24000), corner(dry, 24000));
    t.below("FLANGER from one side to the other: no jump", corner(across, 24000), 0.06);
    auto drums = [](int own, int kit) {                // each drum's own, and the kit's over it
        auto g = made();
        for (int s = 0; s < 16; s += 4) g->set_step(kDrums, 1, s, true);
        g->set_strip(kDrums, Groove::kDrumFlange + 2, own), g->set_strip(kDrums, Groove::kKitFlange, kit);
        return played(*g, 2.0, [](int) {});
    };
    const auto none = drums(0, 0), minus = drums(-90, 0), plus = drums(90, 0);
    t.check("a drum's FLANGER to the left too", apart(none, minus) > 0.1 && apart(plus, minus) > 0.1);
    t.check("the kit's over it: the same as its own", apart(minus, drums(0, -90)) < 0.05);
    auto g = made();
    g->set_strip(kPad, Groove::kFlanger, -200), g->record_strip(kPad, Groove::kFlanger, 3, -100), g->set_strip(kPad, Groove::kWidth, -20);
    t.check("FLANGER's range, kept and recorded; the others' as before", g->strip_get(kPad, Groove::kFlanger) == -127 && g->strip_movement(kPad, Groove::kFlanger, 3) == -100 && g->strip_get(kPad, Groove::kWidth) == 0);
}
}  // namespace

int main() {
    Checks t;
    comb(t);
    flanger(t);
    return t.finish();
}
