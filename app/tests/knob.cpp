// The knobs' hand, on simon's own gestures (the unit's journal, 22 Dec): python3 -B <sdk>/tools/host_test.py app knob
#include <enaga/testing.hpp>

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
        KnobTurn t[2];
        at += rest;
        for (int g : gaps) {
            at += uint32_t(g < 0 ? -g : g);
            const int n = knob.read(g < 0 ? -1 : 1, at, t);
            for (int i = 0; i < n; i++) put(t[i]);
        }
        if (knob.late(at + 100, t[0])) put(t[0]);
    }
};

// Detents counted by Contacts from pins read every 1.33 ms: `per` ms a detent, `rest` of it at rest (both pins high).
int counted(int detents, double per, double rest, double from) {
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
        sum += c.read(uint32_t(detents < 0 ? kBack[place] : kOn[place]));
    }
    return sum;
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
    {   // Small settings never go one by one past a third.
        t.check("steps by range", knob_step(16, false, 24) == 3 && knob_step(16, true, 24) == 8 && knob_step(3, true, 127) == 43 && knob_step(16, false, 127) == 16);
    }
    return t.finish();
}
