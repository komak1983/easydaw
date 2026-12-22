// The export of a song, a file a track (bounce.hpp): python3 -B <sdk>/tools/host_test.py app bounce
#include <enaga/testing.hpp>

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include <enaga/wav.hpp>

#include "../bounce.hpp"
#include "../storage.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
uint32_t no_time() { return 0; }
const char kNames[kTrackCount][16] = {"1-BATTERIE", "2-BASSE", "5-SPLIT", "4-NAPPE", "3-PIANO", "6-KEY", "7-LOOPER"};

struct Wav {
    enaga::wav::Format format;
    std::vector<float> l, r;
};
bool read(const std::string &path, Wav &w) {
    const auto bytes = card_contents(path);
    if (!bytes || !enaga::wav::parse(bytes->data(), uint32_t(bytes->size()), w.format)) return false;
    const uint8_t *p = reinterpret_cast<const uint8_t *>(bytes->data()) + w.format.data_offset;
    if (w.format.data_offset + w.format.data_bytes != bytes->size()) return false;
    const uint32_t n = w.format.data_bytes / w.format.frame_bytes();
    for (uint32_t i = 0; i < 2 * n; i++) {
        float x;
        if (w.format.bits == 32) std::memcpy(&x, p + 4 * i, 4);
        else x = float(int32_t(uint32_t(p[3 * i]) << 8 | uint32_t(p[3 * i + 1]) << 16 | uint32_t(p[3 * i + 2]) << 24)) / 2147483648.0f;
        (i & 1 ? w.r : w.l).push_back(x);
    }
    return true;
}
void run(Bounce &b) { for (int i = 0; i < 200000 && b.working(); i++) { b.step(no_time); run_files(); } }
double energy(const std::vector<float> &x, size_t from, size_t to) {
    double e = 0;
    for (size_t i = from; i < to && i < x.size(); i++) e += double(x[i]) * x[i];
    return e;
}
double db(double a, double b) { return 10.0 * std::log10((a + 1e-15) / (b + 1e-15)); }

void song(Groove &g) {
    g.init();
    g.set_chains(true);
    for (int t = 0; t < kTrackCount; t++) g.clear_track(t);
    for (int st = 0; st < 16; st++) {
        g.set_step(kDrums, 0, st, st % 4 == 0);
        g.set_step(kDrums, 2, st, st % 4 == 2);
        g.set_step(kBass, 1, st, st % 8 == 3);
        g.set_step(kPiano, 2, st, st == 4 || st == 12);
        g.set_step(kPad, 1, st, st == 0);
    }
}

struct Echo : Bounce::Guest {                           // CHANSON: 5 s of a steady level, the card late now and then
    uint32_t left = 0, jobs = 0, calls = 0;
    bool started = false;
    void job(bool first) override { if (first && !started && ++jobs == 10) started = true, left = 5 * 48000; }
    uint32_t add(float *l, float *r, uint32_t n) override {
        if (++calls % 3 == 0) return 0;
        const uint32_t k = n > 40 ? 40 : n < left ? n : left;
        for (uint32_t i = 0; i < k; i++) l[i] += 0.25f, r[i] += 0.25f;
        left -= k;
        return k;
    }
    bool going() override { return left > 0; }
};
}  // namespace

int main() {
    Checks t;
    insert_card();
    const std::string root = enaga::files::data_folder();
    static Bounce b;
    {   // four tracks, no global effect: the files start together, as long as each other, and add up to the mix
        static Groove g;
        song(g);
        enaga::clock::set_tempo(120.0f);
        for (int r = 0; r < kRows; r++) g.set_param(kPiano, r, kEcho, 60), g.set_param(kPiano, r, kReverb, 60);
        const Bounce::Plan plan = Bounce::plan(g, 120.0f);
        t.check("plan: 4 tracks", plan.count() == 4);
        t.check("plan: a bar of 2 s", plan.bars == 1 && plan.frames == 96000);
        const std::string folder = root + "/EXPORT/A";
        enaga::files::make_folder(folder.c_str());
        t.check("begins", b.begin(g, 120.0f, plan, folder.c_str(), kNames, "0-MIX", nullptr));
        run(b);
        t.check("done", b.state() == Bounce::kDone && b.files() == 5);
        Wav mix, w[kTrackCount];
        t.check("mix read, 24 bits", read(folder + "/0-MIX.WAV", mix) && mix.format.bits == 24);
        const int on[4] = {kDrums, kBass, kPiano, kPad};
        bool all = true, same = true, starts = true;
        for (int k : on) {
            all = all && read(folder + "/" + kNames[k] + ".WAV", w[k]) && w[k].format.encoding == enaga::wav::floating;
            same = same && w[k].l.size() == mix.l.size();
        }
        t.check("each track's file read, float", all);
        t.check("all as long", same && mix.l.size() > 96000);
        t.check("no file for the others", !card_contents(folder + "/7-LOOPER.WAV"));
        size_t first = 0;
        while (first < w[kDrums].l.size() && std::fabs(w[kDrums].l[first]) < 0.003f) first++;
        char text[120];
        std::snprintf(text, sizeof text, "the kick at the very start (frame %d)", int(first));
        t.check(text, first < 300);
        for (int k : on) starts = starts && energy(w[k].l, 0, w[k].l.size()) > 1.0;
        t.check("none silent", starts);
        // The mix against the sum (the master's compressor and limiter aside): the lag at which they are most alike is 0.
        double best = -1e9;
        int lag = 0;
        for (int d = -200; d <= 200; d++) {
            double c = 0;
            for (size_t i = 300; i < 90000; i++) {
                double s = 0;
                for (int k : on) s += w[k].l[i] - 2.0f * w[k].l[i - 1] + w[k].l[i - 2];   // (the highs: the master turns the lows' phase)
                c += s * (mix.l[i + d] - 2.0f * mix.l[i + d - 1] + mix.l[i + d - 2]);
            }
            if (c > best) best = c, lag = d;
        }
        std::snprintf(text, sizeof text, "the tracks and the mix together (%d frames apart)", lag);
        t.check(text, lag >= -1 && lag <= 1);
        std::snprintf(text, sizeof text, "the piano's echoes ring after the song (%.1f s in all)", double(mix.l.size()) / 48000.0);
        t.check(text, energy(w[kPiano].l, 100000, 200000) > 1e-4);
        double most = 0;
        for (int k : on) for (float x : w[k].l) most = std::fmax(most, std::fabs(x));
        std::printf("loudest sample of a track: %.2f\n", most);
        t.check("the end is silence", db(energy(mix.l, mix.l.size() - 2000, mix.l.size()), 2000) < -55.0);
        const auto info = card_contents(folder + "/LOOPER.BIN");
        BounceInfo i = {};
        if (info && info->size() == sizeof i) std::memcpy(&i, info->data(), sizeof i);
        t.check("LOOPER.BIN", i.magic == kBounceMagic && i.frames == 96000 && i.bars == 1 && i.length == mix.l.size() && !std::strcmp(i.names[kPiano], "3-PIANO"));
        b.forget();
    }
    {   // a muted track, an uneven tempo, two blocks one after the other
        static Groove g;
        song(g);
        enaga::clock::set_tempo(97.0f);
        g.set_muted(kBass, true);
        g.copy_block(0, 1);
        if (!g.block_enabled(1)) g.toggle_block(1);
        const Bounce::Plan plan = Bounce::plan(g, 97.0f);
        t.check("a muted track left out", plan.count() == 3 && !(plan.tracks >> kBass & 1u));
        t.check("two blocks, two bars", plan.bars == 2 && plan.frames == uint32_t(480.0 / 97.0 * 48000.0 + 0.5));
        const std::string folder = root + "/EXPORT/B";
        enaga::files::make_folder(folder.c_str());
        b.begin(g, 97.0f, plan, folder.c_str(), kNames, "0-MIX", nullptr);
        run(b);
        Wav d;
        t.check("read", b.state() == Bounce::kDone && read(folder + "/1-BATTERIE.WAV", d));
        // each kick a beat after the last, to the end of the second block
        bool on_beat = true;
        for (int k = 0; k < 8; k++) {
            const size_t at = size_t(k * 60.0 / 97.0 * 48000.0);
            on_beat = on_beat && energy(d.l, at, at + 2400) > 4.0 * energy(d.l, at > 2400 ? at - 2400 : 0, at > 0 ? at : 1);
        }
        t.check("a kick on each beat of both blocks", on_beat);
        t.check("no ninth", energy(d.l, plan.frames + 200, plan.frames + 2600) < 0.2 * energy(d.l, 0, 2400));
        b.forget();
    }
    {   // CHANSON goes on past the bar: the song goes round until its end, and nothing of it is lost
        static Groove g;
        song(g);
        enaga::clock::set_tempo(120.0f);
        g.set_step(kVoice3, 7, 0, true);
        Echo guest;
        const Bounce::Plan plan = Bounce::plan(g, 120.0f);
        const std::string folder = root + "/EXPORT/C";
        enaga::files::make_folder(folder.c_str());
        b.begin(g, 120.0f, plan, folder.c_str(), kNames, "0-MIX", &guest);
        run(b);
        Wav w;
        t.check("read", b.state() == Bounce::kDone && read(folder + "/7-LOOPER.WAV", w));
        size_t loud = 0;
        for (float x : w.l) loud += x > 0.2f;
        t.check("CHANSON whole, 5 s", loud == 5 * 48000);
        t.check("three bars", b.song_frames() == 3 * 96000);
        b.forget();
    }
    {   // stopped in the middle, then the card out: nothing half made left
        static Groove g;
        song(g);
        const Bounce::Plan plan = Bounce::plan(g, 120.0f);
        const std::string folder = root + "/EXPORT/D";
        enaga::files::make_folder(folder.c_str());
        b.begin(g, 120.0f, plan, folder.c_str(), kNames, "0-MIX", nullptr);
        for (int i = 0; i < 2000 && b.state() < Bounce::kTail; i++) b.step(no_time), run_files(1);
        b.cancel();
        run_files();
        t.check("cancelled", b.state() == Bounce::kOff && !card_contents(folder + "/0-MIX.WAV") && !card_contents(folder + "/1-BATTERIE.WAV"));
        enaga::files::make_folder(folder.c_str());
        t.check("again after that", b.begin(g, 120.0f, plan, folder.c_str(), kNames, "0-MIX", nullptr));
        for (int i = 0; i < 5; i++) b.step(no_time), run_files();
        remove_card();
        run(b);
        t.check("the card taken out: said", b.state() == Bounce::kFailed);
    }
    return t.finish();
}
