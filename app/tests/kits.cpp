// Recorded and imported drum sounds: the folders of WAV files (kits.hpp), SYNTHESE's settings, DEBUT and FIN on them, on a PC:
// python3 -B <sdk>/tools/host_test.py app kits
#include <enaga/testing.hpp>

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "../kits.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
const std::string kRoot = "/ENAGA/DATA/TEST/KITS";

// A WAV as a computer makes them: a sine of that pitch dying away, after some silence, the right side `right` times the left.
std::vector<uint8_t> wav(double seconds, int rate, int channels, int bits, bool floats, double hz, double level, double silence = 0.0, double right = 1.0, uint32_t junk = 0) {
    enaga::wav::Format f;
    f.channels = uint16_t(channels), f.rate = uint32_t(rate), f.bits = uint16_t(bits), f.encoding = floats ? enaga::wav::floating : enaga::wav::pcm;
    const uint32_t frames = uint32_t(seconds * rate);
    std::vector<uint8_t> out(44 + (junk ? 8 + junk : 0));
    enaga::wav::header(out.data(), f, frames * f.frame_bytes());
    if (junk) {                                        // (a chunk before the sound, as some programs leave)
        for (int i = 0; i < 8; i++) out[size_t(36 + 8 + junk + uint32_t(i))] = out[size_t(36 + i)];
        const char *name = "JUNK";
        for (int i = 0; i < 4; i++) out[size_t(36 + i)] = uint8_t(name[i]), out[size_t(40 + i)] = uint8_t(junk >> (8 * i));
    }
    std::vector<float> x(size_t(frames) * size_t(channels));
    for (uint32_t i = 0; i < frames; i++) {
        const double t = double(i) / rate - silence, v = t < 0 ? 0.0 : level * std::exp(-t * 1.2) * std::sin(2 * M_PI * hz * t);
        for (int c = 0; c < channels; c++) x[i * uint32_t(channels) + uint32_t(c)] = float(c == 1 ? v * right : c == 0 ? v : 0.9);
    }
    const size_t at = out.size();
    out.resize(at + x.size() * size_t(bits / 8));
    enaga_float_to_pcm(x.data(), out.data() + at, enaga_pcm_format(f.encoding, bits), int(x.size()));
    return out;
}
void wait(Kits &k) { for (int i = 0; i < 20000 && (!k.there() || k.loading()); i++) k.step(), run_files(); }
void count(Kits &k) { for (int i = 0; i < 200; i++) k.step(), run_files(); }
double level(const float *x, size_t from, size_t n) { double e = 0; for (size_t i = from; i < from + n; i++) e += double(x[i]) * x[i]; return std::sqrt(e / double(n)); }
// Its pitch: rises through zero, over a stretch.
double pitch(const float *x, size_t from, size_t n) {
    double first = -1, last = -1;
    int turns = 0;
    for (size_t i = from + 1; i < from + n; i++)
        if (x[i - 1] < 0 && x[i] >= 0) { const double at = double(i) - double(x[i]) / (double(x[i]) - double(x[i - 1])); if (first < 0) first = at; else turns++; last = at; }
    return turns > 0 ? turns * 48000.0 / (last - first) : 0;
}

std::unique_ptr<Groove> made() {
    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    for (int t = 0; t < kTrackCount; t++) g->clear_track(t);
    return g;
}
// A sound on pad 1: a kick (a sine that falls and dies), or a hiss.
void put(Groove &g, bool hiss, uint32_t n = 24000) {
    uint32_t seed = 1;
    double p = 0;
    for (uint32_t i = 0; i < n; i++) {
        const double t = double(i) / 48000.0;
        seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
        p += (60.0 + 120.0 * std::exp(-t * 40.0)) / 48000.0;
        g.sample_frames(0)[i] = float(0.7 * std::exp(-t * 6.0) * (hiss ? double(int32_t(seed)) / 2147483648.0 : std::sin(2 * M_PI * p)));
    }
    g.set_sample_length(0, n);
}
std::vector<float> hit(Groove &g, double seconds) {
    g.settle_holds();
    for (int i = 0; i < kRows; i++) g.settle_holds();
    g.hit(kDrums, 0, 110);
    std::vector<float> x;
    for (int i = 0; i < int(seconds * 48000.0 / kJobFrames); i++) {
        float l[kJobFrames] = {}, r[kJobFrames] = {};
        g.render(nullptr, 0, l, r, kJobFrames);
        for (uint32_t k = 0; k < kJobFrames; k++) x.push_back(l[k]);
    }
    return x;
}
double jump(const std::vector<float> &x, size_t from = 0) { double most = 0; for (size_t i = from + 2; i < x.size(); i++) most = std::max(most, std::fabs(double(x[i]) - 2.0 * x[i - 1] + x[i - 2])); return most; }
double off(const std::vector<float> &a, const std::vector<float> &b) { double most = 0; for (size_t i = 0; i < a.size(); i++) most = std::max(most, std::fabs(double(a[i]) - b[i])); return most; }
}  // namespace

int main() {
    Checks t;
    insert_card();
    static Kits k;

    // Nothing on the card: the folder is made, ready to be filled.
    k.open(), wait(k);
    t.check("no kit yet: KITS made, empty", k.there() && k.folders() == 0);
    enaga::files::make_folder((kRoot + "/VIDE").c_str());

    const std::string a = kRoot + "/Kit 2/";
    card_file(a + "10 crash.wav", wav(20.0, 48000, 2, 16, false, 330, 0.5));
    card_file(a + "2 snare.WAV", wav(0.5, 44100, 1, 16, false, 440, 0.5));
    card_file(a + "1 kick.wav", wav(0.5, 48000, 1, 16, false, 220, 0.8));
    card_file(a + "3 hat.wav", wav(0.4, 44100, 2, 24, false, 1000, 0.25, 0.2, 0.0));
    card_file(a + "4 tom.wav", wav(0.6, 96000, 2, 32, true, 150, 0.4, 0.0, 1.0, 1000));
    card_file(a + "5 more.wav", wav(0.3, 48000, 4, 16, false, 500, 0.4));
    card_file(a + "6 bad.wav", std::vector<uint8_t>(5000, 7));
    card_file(a + "7 silent.wav", wav(0.3, 48000, 1, 16, false, 500, 0.0));
    card_file(a + "._1 kick.wav", std::vector<uint8_t>(100, 0));
    card_file(a + "notes.txt", std::vector<uint8_t>(100, 0));
    card_file(kRoot + "/Kit 10/a.wav", wav(0.1, 48000, 1, 8, false, 500, 0.5));

    k.open(), wait(k), count(k);
    t.check("the folders, by name", k.folders() == 3 && std::string(k.folder(0)) == "KIT 2" && std::string(k.folder(1)) == "KIT 10" && std::string(k.folder(2)) == "VIDE");
    t.check("how many files in each", k.inside(0) == 8 && k.inside(1) == 1 && k.inside(2) == 0);
    k.open(2), wait(k);
    t.check("an empty folder", k.there() && k.files() == 0);
    k.open(0), wait(k);
    t.check("its files, by name and number", k.files() == 8 && std::string(k.file(0).name) == "1 kick.wav" && std::string(k.file(7).name) == "10 crash.wav");
    t.check("their lengths, at 48 kHz", k.file(0).frames == 24000 && std::abs(int(k.file(1).frames) - 24000) < 3 && k.file(5).frames == 0 && k.file(7).frames == 960000);
    t.check("20 s: to be cut", Kits::cut(k.file(7)) && !Kits::cut(k.file(0)));

    k.load(0, 8), wait(k);
    t.check("8 at once", k.ready() && k.count() == 8 && k.sound(0) && k.sound(1) && k.sound(2) && k.sound(3) && k.sound(4) && k.sound(7));
    t.check("what is no WAV, or silent, is left out", !k.sound(5) && !k.sound(6) && !k.full());
    t.check("0.5 s stays 0.5 s", k.length(0) == 24000 && std::abs(int(k.length(1)) - 24000) < 3);
    t.near("44.1 kHz: its pitch", pitch(k.sound(1), 2000, 12000), 440.0, 0.5);
    t.near("96 kHz, float: its pitch", pitch(k.sound(3), 2000, 20000), 150.0, 0.3);
    t.near("24 bits, 44.1 kHz: its pitch", pitch(k.sound(2), 1000, 6000), 1000.0, 1.0);
    t.near("stereo: both sides, half and half", level(k.sound(2), 480, 960) / level(k.sound(1), 480, 960), 0.25, 0.02);
    t.near("4 channels: the first two", level(k.sound(4), 0, 4800) / level(k.sound(0), 0, 4800), 0.5, 0.02);
    t.check("0.2 s of silence before: passed", k.length(2) < 0.21 * 48000 && k.length(2) > 0.19 * 48000);
    t.check("20 s: 2.5 s kept, faded out", k.length(7) == kRecordMaxFrames && std::fabs(k.sound(7)[kRecordMaxFrames - 1]) < 1e-6f && level(k.sound(7), kRecordMaxFrames - 4800, 2000) > 0.005);
    t.near("the kit's gain: its loudest at 0.9", k.gain() * 0.8, 0.9, 0.02);
    k.load(1, 1), wait(k);
    t.check("one alone", k.ready() && k.count() == 1 && k.sound(0) && !k.sound(1));
    t.near("one alone: at 0.9", k.gain() * 0.5, 0.9, 0.02);
    k.load(7, 1), k.step(), k.step(), k.drop();        // (left while it is read)
    for (int i = 0; i < 20; i++) run_files(), k.step();
    k.open(1), wait(k), k.load(0, 1), wait(k);
    t.check("left in the middle, then another folder", k.ready() && k.sound(0) && k.length(0) == 4800);
    remove_card();
    k.open(), wait(k);
    t.check("no card: nothing, not stuck", k.there() && k.folders() == 0);
    k.close();

    // On a recorded sound: each knob is heard, none clicks; DEBUT and FIN play the part between.
    for (bool hiss : {false, true}) {
        auto g = made();
        put(*g, hiss);
        const auto plain = hit(*g, 0.7);
        const std::string what = hiss ? "a hiss: " : "a kick: ";
        const char *const names[8] = {"TIMBRE SON", "DOSE BRUIT", "VARIATION", "DISTO SON", "ATTAQUE CLIC", "CHUTE HAUTEUR", "FORME", "TENUE"};
        for (int q = 0; q < 8; q++)
            for (int v : {64, -64}) {
                if (v < 0 && (q == 0 || q == 2 || q == 3 || q > 5)) continue;
                auto h = made();
                put(*h, hiss);
                if (q < 6) h->set_synth(kDrums, 0, q, v); else h->set_strip(kDrums, Groove::kDrumBody + q - 6, v);
                const auto x = hit(*h, 0.7);
                t.check((what + names[q] + (v < 0 ? " to the left" : "") + " is heard").c_str(), off(x, plain) > 0.01);
                if (q == 7) t.above((what + "TENUE holds it").c_str(), level(x.data(), 7200, 2400) / level(plain.data(), 7200, 2400), 1.3);
            }
    }
    {
        auto g = made();
        put(*g, false);
        const auto plain = hit(*g, 0.7);
        g->set_strip(kDrums, Groove::kDrumCut, 0);     // DEBUT in the middle: 0.25 s left
        const auto late = hit(*g, 0.7);
        t.check("DEBUT: from its middle", level(late.data(), 13000, 9000) < 1e-4 && level(late.data(), 0, 9600) > 0.001);
        t.below("DEBUT: begun without a click", jump(late), jump(plain) + 0.002);
        g->set_strip(kDrums, Groove::kDrumCut, -127), g->set_strip(kDrums, Groove::kDrumCut + 1, 0);
        const auto cut = hit(*g, 0.7);
        t.check("FIN: to its middle", level(cut.data(), 13000, 9000) < 1e-4);
        t.below("FIN: ended without a click", jump(cut), jump(plain) + 0.002);
        t.check("DEBUT, FIN back as made", (g->pad_back(kDrums, 0), g->strip_get(kDrums, Groove::kDrumCut)) == -127 && g->strip_get(kDrums, Groove::kDrumCut + 1) == 127);
        g->set_strip(kDrums, Groove::kDrumCut + 1, 40), g->settings_back(kDrums);
        t.check("the whole track too", g->strip_get(kDrums, Groove::kDrumCut) == -127 && g->strip_get(kDrums, Groove::kDrumCut + 1) == 127);
        g->record_strip(kDrums, Groove::kDrumCut, 4, 30);
        t.check("on a step", g->strip_movement(kDrums, Groove::kDrumCut, 4) == 30);
    }
    return t.finish();
}
