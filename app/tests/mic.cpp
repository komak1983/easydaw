// The input's ring, read behind the DMA whatever the moment of the call, on a PC:
// python3 -B <sdk>/tools/host_test.py app mic
#include <enaga/testing.hpp>

#include <cstdlib>

#include "../mic.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
// Calls every 64 frames, each late by late(call) frames. How many breaks in what is read, the first call's aside.
template <typename Late> int breaks(Late late) {
    static long ring[MicRing::kFrames];
    MicRing mic;
    long written = 0, last = -1;
    int n = 0;
    for (int call = 0; call < 20000; call++) {
        const long now = 300 + long(call) * kHalfFrames + late(call);
        for (; written < now; written++) ring[written % MicRing::kFrames] = written;
        uint32_t from = mic.next(uint32_t(written % MicRing::kFrames));
        for (uint32_t i = 0; i < kHalfFrames; i++, from = (from + 1) % MicRing::kFrames) {
            if (last >= 0 && ring[from] != last + 1) n++;
            last = ring[from];
        }
    }
    return n;
}
}  // namespace

int main() {
    Checks t;
    t.check("on time: no hole", breaks([](int) { return 0; }) == 0);
    t.check("late by a frame or two now and then (what broke the takes): no hole", breaks([](int) { return std::rand() % 3; }) == 0);
    t.check("late by up to 38 frames: no hole", breaks([](int) { return std::rand() % 39; }) == 0);
    t.check("begun late, then on time: once at most", breaks([](int c) { return c < 5 ? 30 : 0; }) <= 1);
    t.check("a whole block late once: a break, then none", breaks([](int c) { return c == 1000 ? 60 : 0; }) <= 3);
    return t.finish();
}
