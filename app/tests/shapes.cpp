// ETIREMENT and TRANSPOSE (reshape.hpp, shapes.hpp): python3 -B <sdk>/tools/host_test.py app shapes
#include <enaga/testing.hpp>

#include <cmath>
#include <vector>

#include "../shapes.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {

Buffer shaped(const Buffer &in, int high, float stretch, Shape::Way way, bool dirty) {
    static Reshaper r;
    r.init();
    const Shape s = {high, stretch, way, dirty};
    Buffer out(Reshaper::length(uint32_t(in.size()), s) + 8, 99.0f);
    r.begin(in.data(), uint32_t(in.size()), s, out.data(), uint32_t(out.size()) - 8);
    int turns = 0;
    while (r.step() && ++turns < 200000) {}
    bool whole = turns < 200000 && r.ready() == out.size() - 8;
    for (size_t i = out.size() - 8; i < out.size(); i++) whole = whole && out[i] == 99.0f;   // (nothing written past its end)
    if (!whole) return {};
    out.resize(out.size() - 8);
    return out;
}
double level(const Buffer &b, size_t from, size_t to) {
    double e = 0;
    for (size_t i = from; i < to; i++) e += double(b[i]) * b[i];
    return std::sqrt(e / double(to - from));
}
Buffer middle(const Buffer &b) { return Buffer(b.begin() + long(b.size() / 4), b.begin() + long(3 * b.size() / 4)); }
// A voice, roughly: pulses at 150 Hz through two resonances.
Buffer voice(size_t n) {
    Buffer b(n);
    double p = 0, a1 = 0, a2 = 0, b1 = 0, b2 = 0;
    for (size_t i = 0; i < n; i++) {
        p += 150.0 / 48000.0;
        double x = 0;
        if (p >= 1) p -= 1, x = 1;
        const double y = x + 2 * 0.985 * std::cos(2 * M_PI * 700 / 48000) * a1 - 0.985 * 0.985 * a2;
        a2 = a1, a1 = y;
        const double z = y + 2 * 0.98 * std::cos(2 * M_PI * 1200 / 48000) * b1 - 0.98 * 0.98 * b2;
        b2 = b1, b1 = z;
        b[i] = float(z * 0.001);
    }
    return b;
}
float jump(const Buffer &b, size_t from, size_t to) {   // the sharpest corner of the wave
    float most = 0;
    for (size_t i = from + 2; i < to && i < b.size(); i++) most = std::max(most, std::fabs(b[i] - 2 * b[i - 1] + b[i - 2]));
    return most;
}
void finish(Shapes &s, Groove &g, SoundKeeper &k) {
    for (int i = 0; i < 20000 && (s.busy() || k.pending()); i++) {
        s.step(2, false, 0);
        k.step(true);
        run_files();
        if (i % 4 == 0) render(frames(0.003), [&](float *l, float *r, int n) { g.render(nullptr, 0, l, r, uint32_t(n)); });
    }
}

}  // namespace

int main() {
    Checks t;
    insert_card();
    const Buffer tone = sine(440.0f, 96000, 0.5f), said = voice(96000);
    const char *const names[3] = {"FRAPPE", "TENU", "VOIX"};
    for (int mode = 0; mode < 6; mode++) {
        const int w = mode / 2;
        const bool dirty = mode & 1;
        const Shape::Way way = Shape::Way(w);
        for (const auto &[high, stretch] : {std::pair{0, 0.25f}, {0, 0.7f}, {0, 1.5f}, {0, 4.0f}, {7, 1.0f}, {-7, 1.0f}, {24, 1.0f}, {-24, 1.0f}, {-24, 0.25f}, {24, 4.0f}, {5, 1.3f}}) {
            const Buffer &in = w == 2 ? said : tone;
            const Buffer out = shaped(in, high, stretch, way, dirty);
            const std::string what = std::string(names[w]) + (dirty ? " sale " : " propre ") + std::to_string(high) + " x" + std::to_string(stretch).substr(0, 4);
            t.check((what + ": as long as asked, no more").c_str(), out.size() == size_t(96000 * stretch + 0.5f));
            if (out.size() < 24000) { continue; }
            if (w == 0 && !dirty && stretch * std::pow(2.0, high / 12.0) > 1) continue;   // (one long tone: moved, then silence)
            const double was = level(in, 24000, 72000), now = level(out, out.size() / 4, 3 * out.size() / 4);
            t.below((what + ": about as loud (dB)").c_str(), std::fabs(20 * std::log10(now / was)), w == 2 && std::abs(high) == 24 ? 7.0 : w == 1 && dirty ? 4.0 : 2.5);   // (a random cloud, here half a second of it)
            if (w < 2 && mode != 3) t.near((what + ": its pitch").c_str(), frequency(middle(out)), 440 * std::pow(2.0, high / 12.0), 440 * std::pow(2.0, high / 12.0) * 0.006);
        }
    }
    {   // FRAPPE: hits stay hits, at their places
        Buffer hits(96000, 0.0f);
        for (size_t h = 0; h < 8; h++) for (size_t i = 0; i < 3000; i++) hits[h * 12000 + 500 + i] = 0.8f * std::exp(-float(i) / 500) * std::sin(float(i) * 0.3f);
    for (const bool dirty : {false, true}) {
        const Buffer out = shaped(hits, 0, 1.5f, Shape::kHits, dirty);
        bool there = true;
        int loud = 0;
        for (size_t h = 1; h < 8; h++) {
            const size_t at = size_t((double(h) * 12000 + 500) * 1.5);
            there = there && level(out, at - 900, at - 200) < 0.003 && level(out, at, at + 480) > 0.1;
            for (size_t i = at + 6000; i < at + 15000 && i < out.size(); i += 480) loud += level(out, i, std::min(out.size(), i + 480)) > 0.02;
        }
        t.check(dirty ? "FRAPPE sale: each hit once, on its place" : "FRAPPE propre: each hit once, on its place", there && loud == 0);
        if (dirty) continue;
        // Clean: the recording itself, point for point, moved (the first lap and the end's fade aside).
        for (size_t h = 1; h < 8; h++) {
            size_t moved = 0;
            for (size_t by = 0; by < 300 && !moved; by++) {
                bool all = true;
                for (size_t i = 0; i < 4000 && all; i++) all = out[size_t(h * 12000 * 1.5) + 500 + by + i] == hits[h * 12000 + 500 + i];
                if (all) moved = 1;
            }
            t.check("FRAPPE propre: the hit's own points", moved == 1);
        }
    }
    }

    // In the groove.
    static Groove g;
    static SoundKeeper keeper;
    static Shapes s;
    std::vector<uint8_t> scratch(sound_file_bytes() + 16);
    enaga::clock::stop();
    g.init(), keeper.init();
    t.check("its memory", s.init(g, keeper));
    for (int k = 0; k < kTrackCount; k++) g.clear_track(k);
    constexpr int kSplit = kRows, kKey = kRows + 1, kLoop1 = kRows + kVoiceTracks;
    for (int i : {0, kSplit, kKey, kLoop1}) std::copy(tone.begin(), tone.end(), g.made_frames(i));
    uint32_t starts[kRows];
    for (int r = 0; r < kRows; r++) starts[r] = uint32_t(r) * 12000u;
    g.set_sample_length(0, 96000), g.set_loop_length(0, 96000);
    for (int v = 0; v < 2; v++) g.set_slices(starts, v), g.set_voice_length(96000, v);
    const auto play = [&](double seconds, auto each) {
        Buffer b = render(frames(seconds), [&](float *l, float *r, int n) { each(); g.render(nullptr, 0, l, r, uint32_t(n)); });
        return channel(b, 0);
    };
    const auto nothing = [] {};
    play(0.05, nothing);
    g.hit(kVoice3, 0, 100);
    const Buffer before = play(1.0, nothing);
    s.set(kLoop1, 150, 0, 2 * Shape::kHeld);
    const Buffer during = play(2.0, [&] { s.step(1, false, 0); });
    t.check("LOOPER: the longer one taken while it plays", g.loop_length(0) == 144000 && g.heard_frames(kLoop1) != g.made_frames(kLoop1));
    t.below("LOOPER: no click as it is", jump(during, 0, during.size()), 2.0 * jump(before, 9600, before.size()));
    t.check("LOOPER: still playing", level(during, during.size() - 9600, during.size()) > 0.5 * level(before, 24000, 48000));
    s.set(kLoop1, 100, 0, 2 * Shape::kHeld);
    const Buffer back = play(0.5, [&] { s.step(1, false, 0); });
    t.check("back at 100 %: the recording itself", g.loop_length(0) == 96000 && g.heard_frames(kLoop1) == g.made_frames(kLoop1));
    t.below("no click then either", jump(back, 0, back.size()), 2.0 * jump(before, 9600, before.size()));
    bool same = true;
    for (size_t i = 0; i < 96000; i++) same = same && g.made_frames(kLoop1)[i] == tone[i];
    t.check("the recording untouched", same);

    s.set(kLoop1, 150, 3, 2 * Shape::kVoice);
    play(2.0, [&] { s.step(1, false, 0); });
    t.check("LOOPER: heard longer, its recording's own length known", g.loop_length(0) == 144000 && g.made_length(kLoop1) == 96000);
    g.set_loop_frames(0, 48000);               // (Takes: another take in its place)
    s.reset(kLoop1);
    t.check("LOOPER: a new take is heard as it is", g.loop_length(0) == 48000 && g.made_length(kLoop1) == 48000 && g.heard_frames(kLoop1) == g.made_frames(kLoop1));
    play(0.3, [&] { s.step(1, false, 0); });
    t.check("and stays so", !s.busy() && g.loop_length(0) == 48000);
    g.set_loop_frames(0, 96000);               // (undone: the one before, with its settings)
    s.set(kLoop1, 150, 3, 2 * Shape::kVoice), s.again(kLoop1);
    play(2.0, [&] { s.step(1, false, 0); });
    t.check("LOOPER: undone, longer again", g.loop_length(0) == 144000);
    s.set(kLoop1, 100, 0, 2 * Shape::kHeld);
    play(0.5, [&] { s.step(1, false, 0); });

    // CALAGE: that many frames, not a percent's.
    for (int way = 0; way < Shapes::kWays; way++) {
        s.set(kLoop1, 100, 0, way, 87273, 132.0f);
        t.check("CALAGE: known before it is made", s.length(kLoop1) == 87273 && s.at(kLoop1).percent == 91);
        finish(s, g, keeper);
        t.check("CALAGE: to the frame", g.loop_length(0) == 87273);
    }
    s.set(kLoop1, s.at(kLoop1).percent, 5, 2 * Shape::kHeld, s.at(kLoop1).fit, s.at(kLoop1).tempo);
    finish(s, g, keeper);
    t.check("CALAGE: kept by TRANSPOSE", g.loop_length(0) == 87273);
    s.set(kLoop1, 91, 0, 2 * Shape::kHeld);
    t.check("a percent again: no more CALAGE", s.at(kLoop1).fit == 0 && !(s.at(kLoop1).tempo > 0.0f) && s.length(kLoop1) == 87360);
    s.set(kLoop1, 91, 0, 2 * Shape::kHeld, 96000, 60.0f);
    finish(s, g, keeper);
    t.check("CALAGE to its own length: the recording itself, its tempo known", Shapes::plain(s.at(kLoop1)) && s.at(kLoop1).tempo > 59.0f && g.heard_frames(kLoop1) == g.made_frames(kLoop1));
    s.set(kLoop1, 100, 0, 2 * Shape::kHeld, 96000 * 5, 60.0f);
    t.check("CALAGE too far: refused", Shapes::plain(s.at(kLoop1)));

    s.set(0, 200, -5, 2 * Shape::kHits), s.set(kSplit, 50, 3, 2 * Shape::kVoice), s.set(kKey, 300, 0, 2 * Shape::kHeld), s.set(kLoop1, 120, 0, 2 * Shape::kHeld);
    finish(s, g, keeper);
    t.check("DRUMS, SPLIT, KEY: taken", g.sample_length(0) == 192000 && g.voice_length(0) == 48000 && g.voice_length(1) == 288000);
    t.check("SPLIT: its cuts with it", g.slice_start(4, 0) > 23990 && g.slice_start(4, 0) < 24010);
    t.check("their settings kept", save_bytes("FORMES.BIN", &s.kept(), sizeof s.kept()));
    const Buffer made(g.heard_frames(kKey), g.heard_frames(kKey) + 288000);

    // The song opened again.
    const auto open = [&] {
        g.hush(), s.close();
        g.set_sample_length(0, 96000), g.set_loop_length(0, 96000);
        for (int v = 0; v < 2; v++) g.set_slices(starts, v), g.set_voice_length(96000, v);
        s.open(scratch.data());
        play(0.05, nothing);
    };
    open();
    t.check("opened again: read from the card, nothing to work out", !s.busy() && g.voice_length(1) == 288000 && g.sample_length(0) == 192000);
    double off = 0;
    for (size_t i = 0; i < 288000; i++) off = std::max(off, double(std::fabs(made[i] - g.heard_frames(kKey)[i])));
    t.below("the same sound", off, 0.0002);
    save_bytes(Shapes::file(kKey), tone.data(), 1000);  // (its file spoilt)
    open();
    t.check("a file that isn't it: worked out again", s.busy(kKey) && !s.busy(0));
    finish(s, g, keeper);
    t.check("and taken", g.voice_length(1) == 288000);
    s.reset(kKey), g.set_voice_length(48000, 1);
    t.check("a new recording: plain", Shapes::plain(s.at(kKey)) && g.voice_length(1) == 48000 && g.heard_frames(kKey) == g.made_frames(kKey));
    // Turned without a pause for a while, everything playing.
    uint32_t dice = 7;
    for (int i = 0; i < 400; i++) {
        dice = dice * 1664525u + 1013904223u;
        const int which = (dice >> 8) % 4, i2 = which == 0 ? 0 : which == 1 ? kSplit : which == 2 ? kKey : kLoop1;
        if ((dice >> 12) % 3 == 0) s.set(i2, 25 + int((dice >> 16) % 376), int((dice >> 20) % 49) - 24, int((dice >> 26) % 3));
        if ((dice >> 13) % 8 == 0) g.hit(which == 0 ? kDrums : which == 1 ? kVoice : which == 2 ? kVoice2 : kVoice3, which == 1 ? 3 : 0, 90);
        play(0.004, [&] { s.step(1, (dice & 64u) != 0, 0); });
    }
    finish(s, g, keeper);
    t.check("turned at random, playing: all done", !s.busy());
    return t.finish();
}
