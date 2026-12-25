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
}  // namespace

int main() {
    Checks t;
    comb(t);
    return t.finish();
}
