// The effects the unit's two spare chips do (chips.hpp), against the groove's own, taken when a chip doesn't answer: as loud,
// ringing as long, and DUB never touching the mix itself. On a PC: python3 -B <sdk>/tools/host_test.py app chips
// (The chips' programs against these same sums: chips::start() tries them on the unit.)
#include <enaga/testing.hpp>

#include <cmath>
#include <memory>
#include <vector>

#include "../chips.hpp"
#include "../master.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
constexpr uint32_t kN = 128;
struct Noise {
    uint32_t r = 1;
    float next() { return r = r * 1664525u + 1013904223u, float(int32_t(r)) * (1.0f / 2147483648.0f); }
};
double level(double a, double b) { return 10.0 * std::log10((a + 1e-20) / (b + 1e-20)); }
// Noise for a quarter of a second, then nothing: the energy heard in the first half second and in the one a second later.
template <class F> void heard(F job, double out[2]) {
    Noise noise;
    out[0] = out[1] = 0.0;
    for (uint32_t j = 0; j < 48000 * 2 / kN; j++) {
        float in[2][kN], o[2][kN] = {};
        for (uint32_t i = 0; i < kN; i++) for (auto &side : in) side[i] = j * kN < 12000 ? 0.3f * noise.next() : 0.0f;
        job(in[0], in[1], o[0], o[1]);
        double e = 0.0;
        for (uint32_t i = 0; i < kN; i++) e += double(o[0][i]) * o[0][i] + double(o[1][i]) * o[1][i];
        if (j * kN < 24000) out[0] += e;
        else if (j * kN >= 48000 && j * kN < 72000) out[1] += e;
    }
}
}  // namespace

int main() {
    Checks t;
    {
        chips::start();
        auto rich = std::make_unique<ChipReverb>();
        auto slow = std::make_unique<SlowReverb>();
        auto plain = std::make_unique<HalfReverb>();
        t.check("the rich reverb is as loud and as long as the plain one", rich->init() && slow->init());
        plain->init();
        rich->set(2.2f, 0.45f), slow->set(2.2f, 0.45f), plain->set(2.2f, 0.45f);
        double a[2], b[2], c[2];
        heard([&](float *l, float *r, float *ol, float *orr) { rich->process(l, r, ol, orr, kN, 0.6f); }, a);
        heard([&](float *l, float *r, float *ol, float *orr) { plain->process(l, r, ol, orr, kN, 0.6f); }, b);
        heard([&](float *l, float *r, float *ol, float *orr) { slow->process(l, r, ol, orr, kN, 0.6f); }, c);
        t.near("the rich reverb is as loud and as long as the plain one", level(a[0], b[0]), 0.0, 2.0);
        t.near("the rich reverb is as loud and as long as the plain one", level(a[1], b[1]), 0.0, 3.0);
        t.near("the rich reverb is as loud and as long as the plain one", level(c[0], a[0]), 0.0, 0.001);              // (the export's: the same)
        t.near("the rich reverb is as loud and as long as the plain one", level(c[1], a[1]), 0.0, 0.001);
    }
    {
        chips::start();
        auto chip = std::make_unique<ChipBlur>();
        auto own = std::make_unique<Blur>();
        t.check("the blur is as loud on a chip", chip->init(0) && own->init());
        double a[2], b[2];
        heard([&](float *l, float *, float *ol, float *) { chip->process(l, ol, 64), chip->process(l + 64, ol + 64, 64); }, a);
        heard([&](float *l, float *, float *ol, float *) { own->process(l, ol, 64), own->process(l + 64, ol + 64, 64); }, b);
        t.near("the blur is as loud on a chip", level(a[0], b[0]), 0.0, 1.5);
    }
    {
        chips::start();
        auto chip = std::make_unique<ChipDub>();
        auto own = std::make_unique<Dub>();
        t.check("dub is as loud on a chip and only adds", chip->init() && own->init());
        double wet[2] = {}, dry = 0.0, along[2] = {};
        int job = 0;
        Noise noise;
        for (; job < 48000 * 3 / int(kN); job++) {
            float x[2][kN], y[2][2][kN];
            for (auto &side : x) for (float &v : side) v = 0.2f * noise.next();
            const int knob = job < 4 ? 0 : 72;               // (woken by a turn)
            for (int w = 0; w < 2; w++) {
                for (int s = 0; s < 2; s++) for (uint32_t i = 0; i < kN; i++) y[w][s][i] = x[s][i];
                if (w) own->process(y[1][0], y[1][1], kN, knob, 0.5f);
                else chip->process(y[0][0], y[0][1], kN, knob, 0.5f);
                for (int s = 0; s < 2; s++) for (uint32_t i = 0; i < kN; i++) {
                    const double d = double(y[w][s][i]) - x[s][i];
                    wet[w] += d * d, along[w] += d * x[s][i], dry += w ? 0.0 : double(x[s][i]) * x[s][i];
                }
            }
        }
        t.check("dub is as loud on a chip and only adds", wet[0] > 0.001 * dry);
        t.near("dub is as loud on a chip and only adds", level(wet[0], wet[1]), 0.0, 2.0);            // (noise: the chip's loses some over 6 kHz)
        t.near("dub is as loud on a chip and only adds", along[0] / dry, 0.0, 0.03);               // the mix neither raised nor lowered
        t.near("dub is as loud on a chip and only adds", along[1] / dry, 0.0, 0.03);
    }
    {
        chips::start();
        t.check("given up the groove uses its own", chips::reverb_ok() && chips::second_ok());
        chips::give_up();
        t.check("given up the groove uses its own", !chips::reverb_ok() && !chips::second_ok());
        chips::start();
    }
    return t.finish();
}
