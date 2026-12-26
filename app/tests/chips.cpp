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
    {   // (simon, 26 Dec) up to a bar: a click comes back on time, a phrase of a bar goes in whole, nothing old comes back, and it ends
        t.check("dub: its times", Dub::steps_of(127) == 8.0f && Dub::steps_of(143) == 12.0f && Dub::steps_of(Dub::kMost) == 16.0f && Dub::steps_of(127, Dub::kMarks) == 8.0f);
        bool bytes = true;
        for (int v = 0; v <= Dub::kMost; v++) bytes = bytes && Dub::from_byte(Dub::byte_of(v)) == v && Dub::byte_of(v) >= -127 && (v > 127 || Dub::byte_of(v) == v);
        t.check("dub: a byte holds it, up to a half as before", bytes && Dub::from_byte(-128) == -128);
        for (int w = 0; w < 2; w++) for (float beat : {0.6f, 1.0f}) {
            chips::start();
            auto chip = std::make_unique<ChipDub>();
            auto own = std::make_unique<Dub>();
            chip->init(), own->init();
            const auto run = [&](double seconds, int knob, auto in) {
                std::vector<float> out;
                for (int j = 0; j < int(seconds * 48000.0) / int(kN); j++) {
                    float l[kN], r[kN];
                    for (uint32_t i = 0; i < kN; i++) l[i] = r[i] = in((double(j) * kN + i) / 48000.0);
                    if (w) own->process(l, r, kN, knob, beat);
                    else chip->process(l, r, kN, knob, beat);
                    for (uint32_t i = 0; i < kN; i++) out.push_back(l[i] - in((double(j) * kN + i) / 48000.0));
                }
                return out;
            };
            const auto most = [](const std::vector<float> &x, double from, double to) { float m = 0.0f; for (size_t i = size_t(from * 48000.0); i < size_t(to * 48000.0) && i < x.size(); i++) m = std::fabs(x[i]) > m ? std::fabs(x[i]) : m; return m; };
            const auto nothing = [](double) { return 0.0f; };
            const auto tone = [](double at) { return 0.4f * float(std::sin(6283.0 * at)); };
            const double bar = 4.0 * double(beat);
            run(0.1, 0, nothing);
            run(3.0, 72, tone);                          // (played on a short time, loud, and left until it sleeps)
            run(14.0 * double(beat) + 4.0, 72, nothing);
            t.check("dub: asleep once over", w ? own->asleep() : chip->asleep());
            // Woken on a bar: a sound at the start of the bar, another just before its end; both a bar later.
            const auto two = [&](double at) { return at < 0.05 || (at > bar - 0.15 && at < bar - 0.10) ? tone(at) : 0.0f; };
            const std::vector<float> x = run(5.6 * bar, Dub::kMost, two);
            t.below("dub: on a bar, nothing before the first repeat", most(x, 0.0, bar - 0.02), 1e-3);
            t.above("dub: on a bar, its start again a bar later", most(x, bar, bar + 0.06), 0.02);
            t.below("dub: on a bar, silent between the two", most(x, bar + 0.3, 2.0 * bar - 0.17), 1e-3);
            t.above("dub: on a bar, its end again too", most(x, 2.0 * bar - 0.15, 2.0 * bar - 0.08), 0.02);
            const float second = most(x, 2.0 * bar, 2.0 * bar + 0.06), third = most(x, 3.0 * bar, 3.0 * bar + 0.06);
            t.check("dub: on a bar, softer and softer", second > 0.01f && third < second && third > 0.0f);
            t.below("dub: on a bar, over after its last repeat", most(run(1.0, Dub::kMost, nothing), 0.0, 1.0), 1e-4);
            t.check("dub: asleep once over", w ? own->asleep() : chip->asleep());
            // The song's way out (simon, 26 Dec): a quarter, right on the beat, thrown again at the same time by its other value; gone 5 beats
            // after the place's end (thrown 2 beats before).
            const double q = double(beat);
            const auto click = [&](double at) { return at < 0.03 ? tone(at) : 0.0f; };
            t.check("dub thrown: a quarter", Dub::steps_of(Dub::kQuarter) == 4.0f && Dub::knob_of(Dub::kQuarter + Dub::kAgain) == Dub::kQuarter);
            run(14.0 * q + 8.0, 0, nothing);
            for (int again : {0, Dub::kAgain}) {
                const std::vector<float> y = run(8.0 * q, Dub::kQuarter + again, click);
                t.below("dub thrown: nothing off the beat", std::fmax(most(y, 0.0, q - 0.01), most(y, 1.2 * q, 1.99 * q)), 1e-3);
                t.above("dub thrown: on the beat", std::fmin(most(y, q, q + 0.02), most(y, 2.0 * q, 2.0 * q + 0.03)), 0.02);
                t.below("dub thrown: gone after 5 beats", most(y, 7.2 * q, 8.0 * q) / most(y, q, 1.2 * q), 0.05);
                run(q * 0.5 + 0.1, Dub::kQuarter + again, nothing);
            }
            run(14.0 * q + 8.0, 0, nothing);
            // From end to end while it sounds: it glides, never runs away.
            float loud = 0.0f;
            for (int k = 0; k < 12; k++) loud = std::fmax(loud, most(run(0.4, k % 2 ? 1 : Dub::kMost, tone), 0.0, 0.4));
            t.below("dub: thrown from end to end, never runs away", loud, 1.0);
        }
        auto chip = std::make_unique<ChipDub>();         // what it held, taken out in pieces
        chip->init();
        float l[kN] = {}, r[kN] = {}, after = 0.0f;
        for (int j = 0; j < 1200; j++) {
            for (uint32_t i = 0; i < kN; i++) l[i] = r[i] = float(i % 7) * 0.05f;
            chip->process(l, r, kN, j < 2 ? 0 : Dub::kMost, 1.0f);
        }
        for (int k = 0; k < ChipDub::kRinses; k++) chip->rinse(k);
        for (int j = 0; j < 5000; j++) {
            for (uint32_t i = 0; i < kN; i++) l[i] = r[i] = 0.0f;
            chip->process(l, r, kN, j < 2 ? 0 : Dub::kMost, 1.0f);
            for (float x : l) after = std::fmax(after, std::fabs(x));
        }
        t.below("dub: rinsed, nothing comes back", after, 1e-6);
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
