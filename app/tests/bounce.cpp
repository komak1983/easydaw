// The export of a song, a file a track (bounce.hpp): python3 -B <sdk>/tools/host_test.py app bounce
#include <enaga/testing.hpp>

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include <enaga/wav.hpp>

#include "../bounce.hpp"
#include "../stems.hpp"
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
void run(Bounce &b, StemTracks *s = nullptr) { for (int i = 0; i < 400000 && b.working(); i++) { b.step(no_time); if (s) s->step(0); run_files(); } }
void look(StemFolder &f, const char *name) { f.open(name); for (int i = 0; i < 1000 && !f.ready(); i++) f.step(), run_files(); }
void load(StemTracks &s) { for (int i = 0; i < 200000 && s.loading(); i++) s.step(0), run_files(); }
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
        const uint32_t most = n > 40 ? 40 : n, k = most < left ? most : left;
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
        g.set_auto_halves(8);
        t.check("plan: no movement, no longer for it", Bounce::plan(g, 120.0f).bars == 1);
        g.record_master_movement(kMasterHigh, 0, 0);
        t.check("plan: on to the end of GLOBAL's own loop", Bounce::plan(g, 120.0f).bars == 4);
        g.set_auto_halves(3);
        t.check("plan: a bar and a half over a bar: 3, where both end", Bounce::plan(g, 120.0f).bars == 3);
        g.set_track_halves(kPiano, 4);
        t.check("plan: a track's own loop too: 6 bars, where all end", Bounce::plan(g, 120.0f).bars == 6);
        g.set_track_halves(kPiano, 0);
        g.clear_master_movements(kMasterHigh);
        g.set_auto_halves(0);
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
    {   // back on the LOOPER of a new song: the same sound, round after round, what rings after it under the next
        static Groove g;
        g.init();
        g.set_chains(true);
        for (int k = 0; k < kTrackCount; k++) g.clear_track(k), g.set_mix(k, kMixVolume, kTrackVolumeStart);
        for (int r = 0; r < kRows; r++) for (int p = 0; p < kParamCount; p++) g.set_param(kVoice3, r, p, kParamStart[kVoice3][p]);
        static StemTracks s;
        static StemFolder folder_a;
        StemRef ref = {};
        look(folder_a, "RIEN");
        t.check("a folder not there", folder_a.ready() && folder_a.pads() == 0 && !folder_a.bounced());
        look(folder_a, "A");
        t.check("its info", folder_a.bounced() && folder_a.together() && folder_a.pads() == 4 && folder_a.files() == 4 && folder_a.bad() == 0 && folder_a.has_mix() && folder_a.tempo() == 120.0f);
        folder_a.refer(ref, 97.0f);
        t.check("its tempo, followed", ref.pads[0].tempo == 120.0f && ref.pads[0].follows && !ref.pads[4].name[0]);
        s.open(g, ref);
        load(s);
        t.check("read", s.percent() == 100 && g.stem(0) && g.stem(3) && !g.stem(4) && !s.from_card(0));
        StemTracks::lay(g, folder_a, 120.0f);
        t.check("one bar", g.length(kVoice3, 0) == 16);
        enaga::clock::set_tempo(120.0f);
        struct Rounds : Bounce::Guest {
            int jobs = 0;
            void job(bool) override { jobs++; }
            uint32_t add(float *, float *, uint32_t n) override { return n; }
            bool going() override { return jobs < 1700 * 128 / int(kJobFrames); }       // into the third bar
        } rounds;
        const Bounce::Plan plan = Bounce::plan(g, 120.0f);
        const std::string folder = root + "/EXPORT/E";
        enaga::files::make_folder(folder.c_str());
        t.check("bounced again", b.begin(g, 120.0f, plan, folder.c_str(), kNames, "0-MIX", &rounds));
        run(b);
        Wav now, was[kTrackCount];
        t.check("read", b.state() == Bounce::kDone && read(folder + "/7-LOOPER.WAV", now));
        std::vector<float> l(now.l.size(), 0.0f), r = l;
        for (int k : {int(kDrums), int(kBass), int(kPiano), int(kPad)}) {
            read(root + "/EXPORT/A/" + kNames[k] + ".WAV", was[k]);
            for (int round = 0; round < 3; round++)
                for (size_t i = 0; i < was[k].l.size() && i + round * 96000 < l.size(); i++) l[i + round * 96000] += was[k].l[i], r[i + round * 96000] += was[k].r[i];
        }
        char text[120];
        double worst = -200;
        for (int round = 0; round < 3; round++) {
            int lag = 0;
            double best = 1e9, whole = 0;
            for (int d = -300; d <= 300; d++) {
                double e = 0;
                whole = 0;
                for (size_t i = 400; i < 95000; i++) {
                    const size_t at = i + size_t(round) * 96000;
                    const double x = now.l[at + size_t(d + 300) - 300] - l[at];
                    e += x * x, whole += double(l[at]) * l[at];
                }
                if (e < best) best = e, lag = d;
            }
            std::snprintf(text, sizeof text, "round %d: %d frames late, the difference %.0f dB", round + 1, lag, db(best, whole));
            t.check(text, lag >= -64 && lag <= 128 && db(best, whole) < -60.0);
            worst = std::fmax(worst, db(best, whole));
        }
        double jump = 0, usual = 0;                         // no step where a round ends
        for (size_t i = 95000; i < 97500; i++) jump = std::fmax(jump, std::fabs(now.r[i] - now.r[i - 1]));
        for (size_t i = 400; i < 90000; i++) usual = std::fmax(usual, std::fabs(now.r[i] - now.r[i - 1]));
        std::snprintf(text, sizeof text, "no click at the seam (%.3f, elsewhere %.3f)", jump, usual);
        t.check(text, jump <= usual * 1.05);
        b.forget();
        // Muted, then heard again: still in its place. Its note taken away: it ends at the next round.
        struct Hands : Bounce::Guest {
            Groove *g = nullptr;
            int jobs = 0;
            void job(bool) override {
                jobs++;
                if (jobs == 300 * 128 / int(kJobFrames)) g->set_muted(kVoice3, true);
                if (jobs == 1000 * 128 / int(kJobFrames)) g->set_muted(kVoice3, false);
                if (jobs == 1300 * 128 / int(kJobFrames)) for (int r = 0; r < kRows; r++) g->set_step(kVoice3, r, 0, false);
            }
            uint32_t add(float *, float *, uint32_t n) override { return n; }
            bool going() override { return jobs < 1700 * 128 / int(kJobFrames); }
        } hands;
        hands.g = &g;
        const std::string folder2 = root + "/EXPORT/F";
        enaga::files::make_folder(folder2.c_str());
        b.begin(g, 120.0f, plan, folder2.c_str(), kNames, "0-MIX", &hands);
        run(b);
        Wav cut;
        t.check("read", b.state() == Bounce::kDone && read(folder2 + "/7-LOOPER.WAV", cut));
        t.check("muted: silent", energy(cut.l, 302 * 128 + kJobFrames * 2, 990 * 128) < 1e-6 * energy(cut.l, 0, 300 * 128));
        double e = 0, whole = 0;
        for (size_t i = 1010 * 128; i < 2 * 96000 - 100; i++) e += std::pow(cut.l[i] - now.l[i], 2), whole += std::pow(now.l[i], 2);
        std::snprintf(text, sizeof text, "heard again in its place (%.0f dB)", db(e, whole));
        t.check(text, db(e, whole) < -60.0);
        t.check("its note taken away: it ends", energy(cut.l, 2 * 96000 + 1000, 3 * 96000) < 0.1 * energy(now.l, 2 * 96000 + 1000, 3 * 96000));
        b.forget();
        s.drop(0);
        for (int i = 0; i < 10; i++) s.step(uint32_t(i) * 100);
        t.check("a pad dropped", !g.stem(0) && !s.holds(0) && s.holds(1));
        s.close();
        t.check("all given back", !g.stem(1) && !s.any());
        StemTracks fresh, again;                           // a loop's SUIT TEMPO, in a song that had nothing of all this: kept, read again
        fresh.set_loop(g, 2, 97.0f, true);
        t.check("a loop's tempo is kept", fresh.kept() && !fresh.any() && fresh.ref().magic == kStemMagic && fresh.follows(2));
        again.open(g, fresh.ref());
        t.check("and read again", again.follows(2) && again.ref().pads[2].tempo == 97.0f && !again.holds(2) && !again.loading());
        fresh.set_loop(g, 2, 97.0f, false);
        t.check("turned off, its tempo stays", fresh.kept() && !fresh.follows(2) && fresh.ref().pads[2].tempo == 97.0f);
    }
    {   // the longest song (simon: 4 blocks of 4 bars at 60 BPM), seven tracks, echoes of 8 s: it fits, and sounds as it was
        const uint32_t frames = 64 * 48000, length = 72 * 48000;
        BounceInfo info = {};
        info.magic = kBounceMagic, info.version = kBounceVersion, info.tempo = 60.0f, info.frames = frames, info.bars = 16, info.length = length, info.tracks = 0x7F;
        info.volume = 100, info.swing = 57;
        info.masters[kMasterFilter] = -20, info.masters[kMasterDub] = 33, info.masters[kMasterComp] = 41, info.masters[kMasterVinyl] = 12;
        const std::string folder = root + "/EXPORT/LONG";
        enaga::files::make_folder(folder.c_str());
        std::vector<float> l(length), r(length);
        uint32_t dice = 1;
        for (int k = 0; k < kTrackCount; k++) {
            std::strcpy(info.names[k], kNames[k]);
            const bool one = k == kBass || k == kDrums;
            info.peaks[k] = 0.1f, info.ends[k] = length;
            if (one) info.sides[k][0] = 1.0f, info.sides[k][1] = 0.5f;
            std::vector<uint8_t> bytes(44 + 8 * size_t(length));
            enaga::wav::Format format;
            format.encoding = enaga::wav::floating, format.bits = 32;
            enaga::wav::header(bytes.data(), format, 8 * length);
            float *const out = reinterpret_cast<float *>(bytes.data() + 44);
            float x = 0.0f, y = 0.0f;
            for (uint32_t i = 0; i < length; i++) {
                dice = dice * 1664525u + 1013904223u, x += 0.1f * (0.1f * (float(dice >> 16) / 32768.0f - 1.0f) - x);
                dice = dice * 1664525u + 1013904223u, y += 0.1f * (0.1f * (float(dice >> 16) / 32768.0f - 1.0f) - y);
                const float fade = i < frames ? 1.0f : float(length - i) / float(length - frames);
                out[2 * i] = x * fade, out[2 * i + 1] = (one ? 0.5f * x : y) * fade;
                l[i] += out[2 * i], r[i] += out[2 * i + 1];
            }
            enaga::files::save((folder + "/" + kNames[k] + ".WAV").c_str(), bytes.data(), uint32_t(bytes.size()));
        }
        enaga::files::save((folder + "/LOOPER.BIN").c_str(), &info, sizeof info);
        char text[120];
        static Groove g;
        g.init();
        g.set_chains(true);
        for (int k = 0; k < kTrackCount; k++) g.clear_track(k), g.set_mix(k, kMixVolume, kTrackVolumeStart);
        for (int row = 0; row < kRows; row++) for (int p = 0; p < kParamCount; p++) g.set_param(kVoice3, row, p, kParamStart[kVoice3][p]);
        static StemTracks s;
        static StemFolder f;
        look(f, "LONG");
        StemTracks::lay(g, f, 60.0f);
        bool kept = g.volume() == info.volume && g.swing() == info.swing;
        for (int p = 0; p < kMasterAll; p++) kept = kept && g.master(p) == info.masters[p];
        t.check("GLOBAL as in the song bounced", kept);
        g.set_swing(50);
        for (int p = 0; p < kMasterAll; p++) g.set_master(p, 0);
        StemRef ref = {};
        f.refer(ref, 60.0f);
        s.open(g, ref);
        load(s);
        bool all = true, memory = true;
        for (int row = 0; row < 7; row++) all = all && s.pad(row) == StemTracks::kPlays, memory = memory && !s.from_card(row);
        if (!all) { std::printf("  pads:"); for (int row = 0; row < 8; row++) std::printf(" %d", int(s.pad(row))); std::printf("  length %d, folder %d pads %d bad\n", g.length(kVoice3, 0), f.pads(), f.bad()); }
        t.check("read", all && g.length(kVoice3, 0) == 64);
        s.close();
        s.limit(74u << 20);                                // (the test's own: all of it, with 8 s of echoes)
        s.open(g, ref);
        load(s);
        memory = true;
        for (int row = 0; row < 7; row++) memory = memory && s.pad(row) == StemTracks::kPlays && !s.from_card(row);
        t.check("it all fits in memory", memory);
        enaga::clock::set_tempo(60.0f);
        struct Twice : Bounce::Guest {
            int jobs = 0;
            void job(bool) override { jobs++; }
            uint32_t add(float *, float *, uint32_t n) override { return n; }
            bool going() override { return jobs < 25500; }      // into the second round (at bar 18: a third would be more of the same)
        } twice;
        const std::string back = root + "/EXPORT/LONG2";
        enaga::files::make_folder(back.c_str());
        t.check("bounced", b.begin(g, 60.0f, Bounce::plan(g, 60.0f), back.c_str(), kNames, "0-MIX", &twice));
        run(b);
        Wav now;
        t.check("read", b.state() == Bounce::kDone && read(back + "/7-LOOPER.WAV", now));
        double worst = -200;
        for (uint32_t from = 48000; from + 48000 < 68 * 48000; from += 48000) {
            double e = 0, whole = 0;
            for (uint32_t i = from; i < from + 48000; i++) {
                const double want = i < frames ? r[i] : r[i - frames] + r[i];
                e += std::pow(now.r[i] - want, 2), whole += want * want;
            }
            worst = std::fmax(worst, db(e, whole));
        }
        std::snprintf(text, sizeof text, "every second as it was, the second round too (at worst %.0f dB off)", worst);
        t.check(text, worst < -60.0);
        std::puts(text);
        b.forget();
        // The same, no room for it: the longest ones read from the card while they play, and nothing else changes.
        s.close();
        s.limit(30u << 20);
        s.open(g, ref);
        load(s);
        int streamed = 0;
        for (int row = 0; row < 7; row++) streamed += s.pad(row) == StemTracks::kPlays && s.from_card(row);
        twice.jobs = 0;
        const std::string card = root + "/EXPORT/LONG3";
        enaga::files::make_folder(card.c_str());
        t.check("bounced from the card", b.begin(g, 60.0f, Bounce::plan(g, 60.0f), card.c_str(), kNames, "0-MIX", &twice));
        run(b, &s);
        Wav same;
        t.check("read", b.state() == Bounce::kDone && read(card + "/7-LOOPER.WAV", same));
        double off = 0;
        for (size_t i = 0; i < 68 * 48000 && i < same.l.size(); i++) off = std::fmax(off, std::fabs(same.l[i] - now.l[i]) + std::fabs(same.r[i] - now.r[i]));
        std::snprintf(text, sizeof text, "%d of 7 from the card: the same sound to %.6f, %u silences", streamed, off, unsigned(g.stems_late()));
        std::puts(text);
        t.check(text, streamed >= 5 && off < 1e-6 && same.l.size() >= 68 * 48000 && g.stems_late() == 0);
        b.forget();
        s.close();
    }
    {   // a folder made by hand: rates, depths, one side, lengths; too many files, one that isn't a sound
        const std::string folder = root + "/EXPORT/Mes sons";
        enaga::files::make_folder(folder.c_str());
        const auto sine = [&](const char *name, uint32_t rate, int bits, int channels, double seconds, double hz) {
            enaga::wav::Format format;
            format.encoding = bits == 33 ? enaga::wav::floating : enaga::wav::pcm, format.bits = uint16_t(bits == 33 ? 32 : bits), format.rate = rate, format.channels = uint16_t(channels);
            const uint32_t n = uint32_t(seconds * rate);
            std::vector<float> x(size_t(n) * channels);
            for (uint32_t i = 0; i < n; i++) for (int c = 0; c < channels; c++) x[i * channels + c] = float(0.25 * std::sin(6.283185307179586 * hz * (c + 1) * i / rate));
            std::vector<uint8_t> bytes(44 + size_t(n) * format.frame_bytes());
            enaga::wav::header(bytes.data(), format, uint32_t(bytes.size() - 44));
            enaga_float_to_pcm(x.data(), bytes.data() + 44, enaga_pcm_format(format.encoding, format.bits), int(x.size()));
            enaga::files::save((folder + "/" + name).c_str(), bytes.data(), uint32_t(bytes.size()));
        };
        sine("10 long.wav", 44100, 24, 2, 60.0, 440);
        sine("2 court.wav", 48000, 16, 1, 1.0, 300);
        sine("1 Mono.WAV", 22050, 16, 1, 3.0, 200);
        sine("3.wav", 96000, 33, 2, 2.0, 500);
        sine("4.wav", 48000, 8, 1, 2.0, 500);
        sine("5.wav", 48000, 32, 2, 2.0, 500);
        sine("7.wav", 48000, 16, 6, 2.0, 100);
        sine("8.wav", 48000, 16, 2, 2.0, 100);
        enaga::files::save((folder + "/6.wav").c_str(), "RIFFhello", 9);
        enaga::files::save((folder + "/._1 Mono.WAV").c_str(), "mac", 3);
        enaga::files::save((folder + "/lisez-moi.txt").c_str(), "txt", 3);
        static StemFolder f;
        look(f, "Mes sons");
        char text[160];
        std::snprintf(text, sizeof text, "by hand: %d files, %d pads, %d not read; %s %s %s", f.files(), f.pads(), f.bad(), f.name(0), f.name(1), f.name(6));
        std::puts(text);
        t.check(text, f.files() == 9 && f.pads() == 7 && f.bad() == 1 && !f.together() && !f.bounced() && !f.has_mix() && f.tempo() == 0.0f &&
                          std::string(f.name(0)) == "1 Mono.WAV" && std::string(f.name(1)) == "2 court.wav" && std::string(f.name(6)) == "8.wav");
        static Groove g;
        g.init();
        g.set_chains(true);
        for (int k = 0; k < kTrackCount; k++) g.clear_track(k), g.set_mix(k, kMixVolume, kTrackVolumeStart);
        for (int row = 0; row < kRows; row++) for (int p = 0; p < kParamCount; p++) g.set_param(kVoice3, row, p, kParamStart[kVoice3][p]);
        static StemTracks s;
        StemRef ref = {};
        f.refer(ref, 90.0f);
        // the long one alone, at 44.1 kHz and 24 bits, from the card
        std::strcpy(ref.pads[0].name, "10 long.wav");
        for (int row = 1; row < kRows; row++) ref.pads[row] = StemRef::Pad();
        s.limit(26u << 20);
        s.open(g, ref);
        load(s);
        t.check("the long one plays, from the card", s.pad(0) == StemTracks::kPlays && s.from_card(0) && s.round(0) == 60u * 48000u && !s.follows(0));
        g.set_length(kVoice3, 64);
        g.lay_stem(0);
        enaga::clock::set_tempo(120.0f);
        const Bounce::Plan plan = Bounce::plan(g, 120.0f);
        t.check("exported to its end", plan.frames >= 60u * 48000u - 4800u);
        const std::string back = root + "/EXPORT/H";
        enaga::files::make_folder(back.c_str());
        static Bounce b;
        b.begin(g, 120.0f, plan, back.c_str(), kNames, "0-MIX", nullptr);
        run(b, &s);
        Wav w;
        t.check("read", b.state() == Bounce::kDone && read(back + "/7-LOOPER.WAV", w));
        double worst = 0;                                  // a pure 440 Hz all along, over the seams too
        const auto fit = [&](const std::vector<float> &x, double hz, size_t from, size_t n) {
            double a = 0, c = 0, all = 0;
            for (size_t i = from; i < from + n; i++) { const double p = 6.283185307179586 * hz * double(i) / 48000; a += x[i] * std::sin(p), c += x[i] * std::cos(p), all += double(x[i]) * x[i]; }
            return db(std::fmax(all - 2.0 * (a * a + c * c) / double(n), 0.0), all);
        };
        worst = -300;
        for (size_t from = 4800; from + 9600 < 59 * 48000; from += 9600) { const double e = fit(w.l, 440, from, 9600); if (e > -60) std::printf("  %.1f s: %.0f dB\n", double(from) / 48000, e); worst = std::fmax(worst, e); }
        std::snprintf(text, sizeof text, "44.1 kHz from the card: what isn't the note at worst %.0f dB; right %.0f dB; %u silences", worst, fit(w.r, 880, 48000 * 20, 9600), unsigned(g.stems_late()));
        std::puts(text);
        t.check(text, worst < -60.0 && fit(w.r, 880, 48000 * 20, 9600) < -60.0 && g.stems_late() == 0);
        b.forget();
        // It follows the tempo: made at 120, heard at 150: a quarter higher, and it stays on the beat.
        s.limit(StemTracks::kMostBytes);
        f.refer(ref, 90.0f);
        s.put(g, ref);
        for (int i = 0; i < 10; i++) s.step(uint32_t(i) * 100);
        load(s);
        bool all = true;
        for (int row = 0; row < 7; row++) all = all && s.pad(row) == StemTracks::kPlays;
        t.check("every kind read", all && s.round(2) == 96000 && s.round(0) == 144000 && s.round(1) == 48000 && s.round(3) == 96000);
        for (int row = 0; row < 7; row++) s.set_follows(row, true, 120.0f);
        for (int row = 0; row < 7; row++) g.set_step(kVoice3, row, 0, row == 2);
        g.set_length(kVoice3, 16);
        enaga::clock::set_tempo(150.0f);
        const std::string fast = root + "/EXPORT/I";
        enaga::files::make_folder(fast.c_str());
        struct Rounds : Bounce::Guest {
            int jobs = 0;
            void job(bool) override { jobs++; }
            uint32_t add(float *, float *, uint32_t n) override { return n; }
            bool going() override { return jobs < 2000; }
        } rounds;
        b.begin(g, 150.0f, Bounce::plan(g, 150.0f), fast.c_str(), kNames, "0-MIX", &rounds);
        run(b, &s);
        w = Wav();
        t.check("read", b.state() == Bounce::kDone && read(fast + "/7-LOOPER.WAV", w));
        const double pitch = fit(w.l, 625, 9600, 9600), again = fit(w.l, 625, 76800 * 2 + 9600, 9600);
        double jump = 0;
        for (size_t i = 1000; i < 76800 * 3; i++) jump = std::fmax(jump, std::fabs(w.l[i] - w.l[i - 1]));
        std::snprintf(text, sizeof text, "at 150: 500 Hz heard at 625 (%.0f dB, third round %.0f dB), steps of %.4f", pitch, again, jump);
        std::puts(text);
        t.check(text, pitch < -50.0 && again < -50.0 && jump < 0.05);
        b.forget();
        // The folder gone: said, and the pad keeps its name.
        ref.pads[0].name[0] = 'X';
        s.put(g, ref);
        for (int i = 0; i < 10; i++) s.step(uint32_t(i) * 100), run_files();
        load(s);
        t.check("a file gone", s.missing(0) && s.holds(0) && !g.stem(0) && g.stem(2));
        s.close();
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
