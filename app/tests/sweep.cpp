// MODE SIMPLE's FILTRE, one knob both ways (Groove::set_filter_sweep), on a PC:
// python3 -B <sdk>/tools/host_test.py app sweep
#include <enaga/testing.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
std::unique_ptr<Groove> made() {
    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    for (int t = 0; t < kTrackCount; t++) g->clear_track(t);
    g->set_filter_sweep(true);
    return g;
}
// As the app's filter_put: under 0 the highs cut, over it the lows; at 0 the side it comes from.
void put(Groove &g, int at) {
    const bool lows = at > 0 || (at == 0 && g.strip_get(kBass, Groove::kLowCut) != 0);
    g.set_strip(kBass, Groove::kLowCut, lows ? 127 : 0);
    g.set_strip(kBass, Groove::kLowReso, at < 0 ? 60 : at > 0 ? 20 : 0);
    for (int r = 0; r < kRows; r++) g.set_param(kBass, r, kFilter, lows ? at : at + 100);
}
// A bass note held, 0.3 s in, 0.6 s of it; `each` before every job.
std::vector<double> held(Groove &g, const std::function<void(int)> &each) {
    g.hit(kBass, 0, 100);
    std::vector<double> out;
    const int skip = int(0.3 * 48000) / int(kJobFrames), most = int(0.9 * 48000) / int(kJobFrames);
    for (int i = 0; i < most; i++) {
        if (i >= skip) each(i - skip);
        float l[kJobFrames] = {}, r[kJobFrames] = {};
        g.render(nullptr, 0, l, r, kJobFrames);
        if (i >= skip) out.insert(out.end(), l, l + kJobFrames);
    }
    return out;
}
double loud(const std::vector<double> &x) {
    double e = 0.0;
    for (double v : x) e += v * v;
    return std::sqrt(e / double(x.size()));
}
// The sharpest corner of the wave: a click is one the note alone never has.
double corner(const std::vector<double> &x) {
    double most = 0.0;
    for (size_t i = 2; i < x.size(); i++) if (const double c = std::fabs(x[i] - 2.0 * x[i - 1] + x[i - 2]); c > most) most = c;
    return most;
}
}  // namespace

int main() {
    Checks t;
    const auto with = [](int type, int freq) {
        auto g = made();
        g->set_strip(kBass, Groove::kLowCut, type);
        for (int r = 0; r < kRows; r++) g->set_param(kBass, r, kFilter, freq);
        return held(*g, [](int) {});
    };
    const std::vector<double> open = with(0, 100);
    t.check("a high-pass at 0 changes nothing", open == with(127, 0));
    t.below("further up, it takes the bass away", loud(with(127, 42)) / loud(open), 0.6);
    const auto turned = [](int from, int to, int by = 3, int every = 4) {         // there and back, `by` a notch every `every` jobs of 2.7 ms
        auto g = made();
        put(*g, from);
        const int notches = (to - from) / by;
        return held(*g, [&, notches, by, every, from](int i) { if (i % every == 0) { const int k = i / every % (2 * notches); put(*g, from + by * (k < notches ? k : 2 * notches - k)); } });
    };
    const double still = corner(open), left = corner(turned(-30, 0)), across = corner(turned(-15, 15)), right = corner(turned(0, 30));
    std::printf("  corners: still %.5f, turned on the left %.5f, across %.5f, on the right %.5f; loud %.3f\n", still, left, across, right, loud(open));
    double fast = 0.0;                                 // (a hand's flick, and faster than one)
    for (int every : {1, 2, 3, 4, 8}) for (int by : {3, 15}) fast = std::max(fast, corner(turned(-30, 30, by, every)));
    t.below("however fast, no click", fast, 8.0 * still);
    t.below("the highs brought back to the middle, no click", left, 8.0 * still);
    t.below("over the middle, no click", across, 8.0 * still);
    t.below("the lows brought back to the middle, no click", right, 8.0 * still);
    return t.finish();
}
