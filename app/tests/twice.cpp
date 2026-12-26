// A child's morceau opened by the adult (Groove::twice_as_many_steps): 16 steps at half the tempo, then 32 at the tempo
// itself, sound the same, on a PC: python3 -B <sdk>/tools/host_test.py app twice
#include <enaga/testing.hpp>

#include <cmath>
#include <memory>
#include <vector>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
constexpr int kSeconds = 8;                             // the child's 16 steps, twice
std::vector<float> play(Groove &g, float tempo) {
    enaga::clock::set_tempo(tempo);
    enaga::clock::start();
    std::vector<float> out;
    for (int j = 0; j < kSeconds * 48000 / int(kJobFrames); j++) {
        enaga::clock::Tick ticks[32];
        uint32_t count = 0;
        for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) {
            const uint32_t more = enaga::clock::ticks(ticks + count, 16);
            for (uint32_t k = count; k < count + more; k++) ticks[k].frame += at;
            count += more;
        }
        float l[kJobFrames] = {}, r[kJobFrames] = {};
        g.render(ticks, count, l, r, kJobFrames);
        for (uint32_t i = 0; i < kJobFrames; i++) out.push_back(l[i] + r[i]);
    }
    enaga::clock::stop();
    return out;
}
// How far the two levels are, in dB, on average over windows of 50 ms.
double apart(const std::vector<float> &a, const std::vector<float> &b) {
    double sum = 0;
    int n = 0;
    for (size_t at = 0; at + 2400 < a.size() && at + 2400 < b.size(); at += 2400, n++) {
        double x = 1e-8, y = 1e-8;
        for (size_t i = at; i < at + 2400; i++) x += double(a[i]) * a[i] / 2400, y += double(b[i]) * b[i] / 2400;
        sum += std::fabs(10.0 * std::log10(x / y));
    }
    return n ? sum / n : 99.0;
}
double loud(const std::vector<float> &a) { double s = 0; for (float x : a) s += double(x) * x; return 10.0 * std::log10(s / double(a.size()) + 1e-12); }

template <class F> std::vector<float> made(int track, bool twice, F with) {
    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    for (int t = 0; t < kTrackCount; t++) g->clear_track(t);
    for (const int st : {0, 3, 5, 10}) g->set_step(track, st % 3, st, true);
    g->set_quick(2.0f);
    with(*g);
    if (twice) g->twice_as_many_steps(), g->set_quick(1.0f);
    return play(*g, twice ? 120.0f : 60.0f);
}
}  // namespace

int main() {
    Checks t;
    static const char *const kNames[] = {"as made", "lengths", "DUREE short", "DUREE long", "movements", "HACHE"};
    for (const int track : {int(kDrums), int(kBass), int(kPiano), int(kPad)})
        for (int what = 0; what < 6; what++) {
            const auto with = [&](Groove &g) {
                if (what == 1) g.record_movement(track, 0, kLength, 0, 2), g.record_movement(track, 2, kLength, 5, 7);
                if (what == 2 || what == 3) for (int r = 0; r < kRows; r++) g.set_param(track, r, kLength, what == 2 ? -5 : 11);
                if (what == 4) for (int st = 0; st < kSteps; st++) g.record_mix(track, kMixVolume, st, 40 + 5 * st), g.record_strip(track, Groove::kFreq, st, 127 - 5 * st);
                if (what == 5) g.set_strip(track, Groove::kHache, 40);
            };
            const std::vector<float> child = made(track, false, with), adult = made(track, true, with);
            const double d = apart(child, adult);
            std::printf("  track %d %s: %.1f dB, %.2f dB apart\n", track, kNames[what], loud(child), d);
            t.check("heard", loud(child) > -60.0);
            t.check("the same to the ear", d < 2.0);
        }
    // Where the notes go: every other step, the row twice as long.
    auto g = std::make_unique<Groove>();
    g->init();
    g->clear_track(kPiano);
    for (const int st : {0, 7, 15}) g->set_step(kPiano, 2, st, true);
    g->twice_as_many_steps();
    bool right = g->length(kPiano, 2) == 32;
    for (int st = 0; st < 32; st++) right = right && g->step(kPiano, 2, st) == (st == 0 || st == 14 || st == 30);
    t.check("a note every other step", right);
    return t.finish();
}
