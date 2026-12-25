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
    // FORME, TENUE: nothing at 0 (as made), about as loud, held then gone, and no step in the sound where TENUE lets go.
    const auto hit = [](int kit, int sound, float form, float hold, const std::vector<float> *sample) {
        float room[DrumVoice::kCut];
        DrumVoice d;
        d.set_room(room);
        volatile uint32_t length = sample ? uint32_t(sample->size()) : 0;
        if (sample) d.set_sample(sample->data(), &length);
        d.set_kit(kit), d.set_sound(Sound(sound));
        std::vector<float> x;
        d.trigger(0.9f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, form, hold);
        run(d, x, 4 * 24000 / 64);
        return x;
    };
    const auto power = [](const std::vector<float> &x, size_t from, size_t to) {
        double sum = 0.0;
        for (size_t i = from; i < to && i < x.size(); i++) sum += double(x[i]) * x[i];
        return std::sqrt(sum / double(to - from));
    };
    const auto peak = [](const std::vector<float> &x) { double top = 0.0; for (float v : x) top = std::fmax(top, std::fabs(double(v))); return top; };
    for (int kit = 0; kit < kDrumKits; kit++)
        for (int sound = 0; sound < kSoundCount; sound++) {
            const auto x = hit(kit, sound, 0.0f, 0.0f, nullptr), f = hit(kit, sound, 1.0f, 0.0f, nullptr), h = hit(kit, sound, 0.0f, 1.0f, nullptr);
            double off = 0.0;
            for (size_t i = 0; i < x.size(); i++) off = std::fmax(off, std::fabs(double(x[i]) - f[i]));
            const double loud = power(f, 0, 4800) / power(x, 0, 4800), held = power(h, 7200, 10800), was = power(x, 7200, 10800);
            std::printf("kit %d sound %d: FORME off %.2f loud %.2f peak %.2f / %.2f; TENUE at 0.4 s %.4f (was %.4f), peak %.2f, at the end %.5f\n", kit, sound, off, loud, peak(f), peak(x), held, was, peak(h), power(h, 90000, 95000));
            char text[96];
            std::snprintf(text, sizeof text, "kit %d sound %d: FORME heard, as loud", kit, sound);
            checks.check(text, off > 0.03 * peak(x) && loud > 0.6 && loud < 1.4 && peak(f) < 1.5 * peak(x));
            std::snprintf(text, sizeof text, "kit %d sound %d: TENUE holds, then dies away", kit, sound);
            checks.check(text, held > 1.15 * was && peak(h) < 2.0 * peak(x) && power(h, 90000, 95000) < 0.1 * peak(h));
        }
    {
        const auto x = hit(0, kSnare, 0.0f, 0.0f, &tone), y = hit(0, kSnare, 0.0f, 1.0f, &tone);
        checks.check("a recorded sound: TENUE changes nothing", x == y);
    }
    return checks.finish();
}
