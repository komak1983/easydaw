// The knobs' hand, on simon's own gestures (the unit's journal, 22 Dec): python3 -B <sdk>/tools/host_test.py app knob
#include <enaga/testing.hpp>

#include <cstdio>
#include <initializer_list>

#include "../knob.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {

struct Hand {
    Knob knob;
    uint32_t at = 10000;
    int value, range;
    explicit Hand(int v, int r = 127) : value(v), range(r) {}
    void put(const KnobTurn &t) {
        value += t.delta * knob_step(t.by, t.full, range);
        value = value < 0 ? 0 : value > range ? range : value;
    }
    // Gaps in ms, negative = a detent to the left.
    void spin(std::initializer_list<int> gaps, uint32_t rest = 500) {
        KnobTurn t[Knob::kMost];
        at += rest;
        for (int g : gaps) {
            at += uint32_t(g < 0 ? -g : g);
            const int n = knob.read(g < 0 ? -1 : 1, at, t);
            for (int i = 0; i < n; i++) put(t[i]);
        }
        for (int i = 0, n = knob.late(at + 100, t); i < n; i++) put(t[i]);
    }
};

// Detents counted by Contacts from pins read every 1.33 ms: `per` ms a detent, `rest` of it at rest (both pins high).
int counted(int detents, double per, double rest, double from, int *wrong = nullptr) {
    static constexpr int kOn[4] = {3, 2, 0, 1}, kBack[4] = {3, 1, 0, 2};
    const int n = detents < 0 ? -detents : detents;
    Contacts c;
    int sum = c.read(3);
    for (double at = -4.0 + from; at < n * per + 20.0; at += 64.0 / 48.0) {
        int place = 0;
        if (at >= 0 && at < n * per) {
            const double in = at / per - double(int(at / per)), step = (1.0 - rest) / 3.0;
            place = in < rest / 2 || in >= 1.0 - rest / 2 ? 0 : 1 + int((in - rest / 2) / step);
            if (place > 3) place = 3;
        }
        const int d = c.read(uint32_t(detents < 0 ? kBack[place] : kOn[place]));
        if (wrong && d * detents < 0) ++*wrong;
        sum += d;
    }
    return sum;
}

// simon's B turned for 7 s to the right, then to the left (the unit, 25 Dec 2026): the contacts as a reading every
// 1.33 ms sees them, at each change. They bounce: a detent rarely shows its four positions in order.
constexpr char kRightB[] =
    "32031320313201323032032021323013201320313232323232313201320320132320320320132013203201323013203212320320132132"
    "03203201320323203132013201320132013201320132013201320132013201320132013201320120132320132013201320132013203201"
    "23012013201320132303203201320120132013232013201320132032013201320132013201320132013201320120132013201320132032"
    "03132013201320132032013201201320132032013201320132013201320132013203132013201320132013201320232031320232032032"
    "01320132013201320320132032320132013232013201232321212320320321321320132013201320132323203203201320132323201231"
    "23231203203213203201320132032320320132012013201320132032320120132013201320132013232013201320320320132032032132"
    "132301230132012013201323201320132013203120132";
constexpr char kLeftB[] =
    "23102310231031323123103231302310231231031323123231231031013123130231023103120231023130313102313123131031302310"
    "31231303102313031023130231031012312312310231231023103131031031031031312313030310310312310123130231323102312131"
    "02313031031231231231023130310310310231031023103102310231023103131313231231312313123130231031231023231310231310"
    "31023231023132313131031302323132310231231031310310231231023102310310313102310231232313031031231032310231023132"
    "31303131013103102310312313231302310310310131323102313023130231231031013103132310231231323123102310312313031310"
    "23123123103130310310131013102310313023103131313123102310231031023103131023102313123102310313012313131031231023"
    "10313103103131023102313231302310231031313103103102310232310231031031031310231023103103103131310312312313101310"
    "31323102310231023130231302313231303130310123130231023102310313131310231023130231023103231231303131023101231323"
    "12023102312031031323102310123130312310231213101313012310231202313231202310231023102310310231012310231031023102"
    "310123";

struct Counts { int right = 0, left = 0; };
Counts played(const char *phases) {
    Contacts c;
    Counts n;
    for (; *phases; phases++) {
        const int d = c.read(uint32_t(*phases - '0'));
        n.right += d > 0, n.left += d < 0;
    }
    return n;
}

}  // namespace

int main() {
    Checks t;
    {   // The contacts: every detent counted, both ways, whenever the readings fall.
        bool even = true, longer = true;
        for (int i = 0; i < 40; i++)
            for (int n : {16, -16}) {
                for (double per : {100.0, 25.0, 10.0, 7.0, 6.0}) even = even && counted(n, per, 0.25, i / 30.0) == n;
                for (double per : {100.0, 25.0, 15.0, 11.0}) longer = longer && counted(n, per, 0.6, i / 30.0) == n;
            }
        t.check("contacts: all the detents down to 6 ms", even);
        t.check("contacts: a long rest between detents, all down to 11 ms", longer);
        Contacts c;
        int sum = 0;
        for (uint32_t p : {3u, 2u, 3u, 2u, 3u, 1u, 3u}) sum += c.read(p);
        t.check("contacts: trembling at rest counts nothing", sum == 0);
        for (uint32_t p : {2u, 0u, 2u, 0u, 1u, 0u, 1u, 3u}) sum += c.read(p);
        t.check("contacts: trembling half way counts one", sum == 1);
        for (uint32_t p : {1u, 0u, 2u, 3u}) sum += c.read(p);
        t.check("contacts: and back", sum == 0);
    }
    {   // Real, bouncing contacts (counted by quarters before: 12 and 26 detents the wrong way).
        const Counts right = played(kRightB), left = played(kLeftB);
        std::printf("  B to the right: %d, %d the wrong way; to the left: %d, %d the wrong way\n", right.right, right.left, left.left, left.right);
        t.check("contacts: bouncing, to the right", right.right > 165 && right.left <= 2);
        t.check("contacts: bouncing, to the left", left.left > 215 && left.right <= 4);
    }
    {   // A knob that snaps from one rest to the next in 3 to 6 ms: none the wrong way, all of them from 4 ms.
        int most = 0;
        bool all = true;
        for (int i = 0; i < 40; i++)
            for (double snap : {3.0, 4.0, 6.0})
                for (int n : {16, -16}) {
                    int wrong = 0;
                    const int seen = counted(n, 41.3, 1.0 - snap / 41.3, i / 30.0, &wrong);
                    most = wrong > most ? wrong : most;
                    if (snap > 3.9) all = all && seen == n;
                }
        std::printf("  a quick snap: %d the wrong way at most, of 16\n", most);
        t.check("contacts: a quick snap keeps its way", most == 0 && all);
    }
    {   // The queue: in order, nothing twice, full = the newest left out.
        Detents d;
        Detents::Seen s;
        for (int i = 0; i < 70; i++) d.put(i % 5, i & 1 ? 1 : -1, uint32_t(i));
        int n = 0;
        bool order = true;
        while (d.take(s)) order = order && s.at == uint32_t(n) && s.knob == n % 5, n++;
        t.check("detents: in order, 64 kept", order && n == 64);
    }
    {   // Slow: 1 a detent. Medium: the curve as it was, never the ends.
        Hand h(60);
        h.spin({1, 120, 110, 130, 105});
        t.check("slow: one by one", h.value == 65);
        Hand m(0);
        m.spin({1, 20, 15, 12, 13, 14});   // x1 4 5 7 8 9
        t.check("medium: the same curve", m.value == 34);
        Hand f(0);
        f.spin({1, 12, 12, 10, 11, 10, 12});
        t.check("quick, not flat out: still chosen by the hand", f.value > 40 && f.value < 70);
    }
    {   // Flat out: the shortest flicks of the journal reach the end (they made 46 to 74 of 127 before).
        Hand h(0);
        h.spin({1, 10, 5, 7, 1, 3});
        t.check("6 detents in 26 ms: the end", h.value == 127);
        Hand l(127);
        l.spin({-1, -16, -7, -4, -2, -6, -4});
        t.check("7 detents in 39 ms: the other end", l.value == 0);
    }
    {   // Read backwards in the middle of a spin: no jump back, the end is reached and kept.
        Hand h(127);
        h.spin({-1, -14, -9, -7, -12, 8, 5, -4, -4, -6, -4, -6, -10, -10, -26});
        t.check("two backwards readings in a row: nothing jumps", h.value == 0);
        Hand e(127);
        e.spin({-1, -5, -5, 25, 5, -4, -2, -7, -2, -5});
        t.check("backwards at once: nothing jumps", e.value == 0);
    }
    {   // Left, right, in time: end to end each way, the hand turning back after 117 ms.
        Hand h(0);
        h.spin({1, 9, 8, 8, 7, 5, 6, 5, 15, 5, 8, 12, 18});
        t.check("to the right end", h.value == 127);
        h.spin({-149, -9, -8, -7, -6, -7, -7, -22, -10}, 0);
        t.check("straight back to the left end", h.value == 0);
        h.spin({117, 9, 8, 8, 7, 5, 6}, 0);
        t.check("and right again", h.value == 127);
    }
    {   // Turned back: at once when slow or after 60 ms, later when sooner, and never a detent lost.
        Knob k;
        KnobTurn made[Knob::kMost];
        uint32_t at = 5000;
        const auto go = [&](int delta, uint32_t gap) { return k.read(delta, at += gap, made); };
        go(1, 0), go(1, 120), go(1, 120);
        t.check("slow: back at once", go(-1, 30) == 1 && made[0].delta == -1);
        for (int i = 0; i < 6; i++) go(1, i ? 10 : 300);
        t.check("spinning, back after 62 ms: at once", go(-1, 62) == 1 && made[0].delta == -1);
        for (int i = 0; i < 6; i++) go(1, i ? 10 : 300);
        const int soon = go(-1, 40) + go(-1, 10);
        t.check("back after 40 ms: held, then both", soon == 0 && k.late(at + 5, made) == 0 && k.late(at + 10, made) == 2 && made[1].delta == -1);
        for (int i = 0; i < 6; i++) go(1, i ? 10 : 300);
        int all = 0;
        for (int i = 0; i < 12; i++) all += go(-1, i ? 3 : 12);
        t.check("many at once: none lost", all + k.late(at + 100, made) == 12);
    }
    {   // Small settings never go one by one past a third.
        t.check("steps by range", knob_step(16, false, 24) == 3 && knob_step(16, true, 24) == 8 && knob_step(3, true, 127) == 43 && knob_step(16, false, 127) == 16);
    }
    {   // SCRATCH: a slow hand is low (a detent goes less far), a quick one nearly as high as before (3 units a detent); never a step between.
        bool even = true;
        for (int p = 1; p < 250; p++) even = even && scratch_reach(p) <= scratch_reach(p - 1) && scratch_reach(p - 1) - scratch_reach(p) < 0.03f;
        t.check("SCRATCH by the hand's speed", even && scratch_reach(10) == 2.7f && scratch_reach(60) == 2.0f && scratch_glide(12) == 12.0f && scratch_glide(100) == 60.0f);
        Knob k;
        KnobTurn made[Knob::kMost];
        uint32_t at = 1000;
        for (int i = 0; i < 12; i++) k.read(1, at += 20, made);
        t.check("the pace given", made[0].pace == 20);
        k.read(-1, at += 100, made);
        t.check("turned back: a new gesture", made[0].pace == 250);
    }
    return t.finish();
}
