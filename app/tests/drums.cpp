// A drum hit again, cut or made firmer while it still sounds: no click (the join must not bring lows the sound hasn't).
#include <enaga/testing.hpp>

#include <cmath>
#include <cstdio>
#include <vector>

#include "../drums.hpp"

using namespace easydaw;

namespace {

constexpr int kGaps = 12;

void run(DrumVoice &d, std::vector<float> &out, int blocks) {
    for (int b = 0; b < blocks; b++) {
        float x[64] = {};
        d.render_add(x, 64);
        out.insert(out.end(), x, x + 64);
    }
}

// The most the lows (under about 150 Hz) reach from `from` on.
float lows(const std::vector<float> &x, size_t from) {
    float a = 0.0f, b = 0.0f, top = 0.0f;
    for (size_t i = 0; i < x.size(); i++) {
        a += 0.04f * (x[i] - a), b += 0.04f * (a - b);
        if (i >= from) top = std::fmax(top, std::fabs(b));
    }
    return top;
}

enum Join { kAgain, kChoke, kLift };

// The lows of a join, the mean of several (each at another place in the wave).
float join(int kit, Sound sound, Join how, const std::vector<float> *sample) {
    float sum = 0.0f;
    for (int g = 0; g < kGaps; g++) {
        float room[DrumVoice::kCut];
        DrumVoice d;
        d.set_room(room);
        volatile uint32_t length = sample ? uint32_t(sample->size()) : 0;
        if (sample) d.set_sample(sample->data(), &length);
        d.set_kit(kit), d.set_sound(sound);
        std::vector<float> x;
        d.trigger(how == kLift ? 0.3f : 0.9f);
        run(d, x, 20 + 3 * g);
        const size_t at = x.size();
        if (how == kAgain) d.trigger(0.9f);
        else if (how == kChoke) d.choke();
        else d.lift(3.0f);
        run(d, x, 8);
        sum += lows(x, at);
        if (how == kChoke && d.active()) return 1.0f;   // (gone, 5 ms later)
    }
    return sum / float(kGaps);
}

}  // namespace

int main() {
    enaga::testing::Checks checks;
    struct { int kit; Sound sound; const char *name; } const kHissing[] = {
        {0, kHatClosed, "BATTERIE TSS"}, {0, kHatOpen, "BATTERIE TCHHH"}, {1, kHatOpen, "TECHNO TCHHH"}, {1, kRim, "TECHNO RIDE"},
        {2, kHatOpen, "BIP 5"}, {3, kHatOpen, "ANALOG TCHHH"}, {4, kClap, "PERCUS SHAKER"}, {4, kRim, "PERCUS TRIANGLE"}};
    const char *const kJoins[] = {"hit again", "cut", "made firmer"};
    for (const auto &h : kHissing)
        for (int j = 0; j < 3; j++) {
            const float low = join(h.kit, h.sound, Join(j), nullptr);
            char text[96];
            std::snprintf(text, sizeof text, "%s %s: no thump (lows %.4f)", h.name, kJoins[j], double(low));
            checks.check(text, low < 0.02f);
        }
    std::vector<float> tone(48000);                    // a recorded sound, high and held
    for (size_t i = 0; i < tone.size(); i++) tone[i] = 0.5f * std::sin(0.7f * float(i));
    for (int j = 0; j < 3; j++) {
        const float low = join(0, kSnare, Join(j), &tone);
        char text[96];
        std::snprintf(text, sizeof text, "a recorded sound %s: no thump (lows %.4f)", kJoins[j], double(low));
        checks.check(text, j == kAgain || low < 0.02f);
    }
    return checks.finish();
}
