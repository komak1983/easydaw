// A song's copies and their sounds, once each (storage.hpp): python3 -B <sdk>/tools/host_test.py app copies
#include <enaga/testing.hpp>

#include <string>
#include <vector>

#include "../recorder.hpp"
#include "../storage.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
std::string root() { return std::string(enaga::files::data_folder()) + "/"; }
bool there(const std::string &p) { return card_contents(root() + p).has_value(); }
std::string text(const std::string &p) { const auto c = card_contents(root() + p); return c ? std::string(c->begin(), c->end()) : std::string(); }
constexpr const char *kNames[] = {"MUSIQUE.BIN", "PADS.BIN", "PISTES.BIN", "VOIX.WAV", "VOIX2.WAV", "BOUCLE1.WAV"};
constexpr int kCount = 6;
std::vector<uint8_t> scratch;
bool shelve(int slot) {
    for (const char *n : kNames) if (!shelve_file(slot, n)) return false;
    if (slot >= kChainFirst && !shelve_file(slot, "SONS.TXT")) return false;
    shelve_done(slot);
    return true;
}
bool write_all() { for (int i = 0; i < 300 && shelf_waits(); i++) if (!shelf_write()) return false; return !shelf_waits(); }
std::string wav_of(const std::string &copy, const char *name) {   // the file its list gives for that sound
    const std::string t = text(copy + "/SONS.TXT"), key = std::string(name) + "=";
    const size_t at = t.find(key);
    return at == std::string::npos ? "" : t.substr(at + key.size(), t.find("\r\n", at) - at - key.size());
}
void tidy(int which) { tidy_sons(which); for (int i = 0; i < 2000; i++) { run_files(); if (tidy_some()) return; } }
int hooks = 0;
}  // namespace

int main() {
    Checks t;
    insert_card();
    scratch.resize(sound_file_bytes() + 16);
    std::vector<float> a(30001), b(48000), back(kLoopMaxFrames);
    for (size_t i = 0; i < a.size(); i++) a[i] = float(int(i % 700) - 350) / 512.0f;
    for (size_t i = 0; i < b.size(); i++) b[i] = float(int(i % 900) - 450) / 512.0f;
    const auto is = [&](const std::vector<float> &x, uint32_t n) { if (n != x.size()) return false; for (uint32_t i = 0; i < n; i++) if (back[i] - x[i] > 1e-4f || x[i] - back[i] > 1e-4f) return false; return true; };
    const auto load = [&](const char *name) { return load_wav(name, back.data(), kLoopMaxFrames, scratch.data()); };
    // One of the 64: its files as ever.
    set_slot(4);
    save_bytes("MUSIQUE.BIN", "one", 3), save_bytes("PADS.BIN", "pads", 4);
    save_wav("VOIX.WAV", a.data(), uint32_t(a.size()), scratch.data()), save_wav("BOUCLE1.WAV", b.data(), uint32_t(b.size()), scratch.data());
    const int c1 = kChainFirst, c2 = c1 + 1, c3 = c1 + 2;
    t.check("the 64 keep their WAVs", there("M05/VOIX.WAV") && there("M05/MUSIQUE.BIN"));
    // Brought into song 1.
    t.check("a copy", shelve(4) && copy_slot(4, c1, kNames, kCount, scratch.data(), uint32_t(scratch.size())) && shelved(c1) && shelf_waits() && !there("SONGS/SONG01/M01/MUSIQUE.BIN"));
    const uint32_t ram = shelf_bytes();
    t.check("written", write_all() && text("SONGS/SONG01/M01/MUSIQUE.BIN") == "one" && !there("SONGS/SONG01/M01/VOIX.WAV"));
    const std::string voice = wav_of("SONGS/SONG01/M01", "VOIX.WAV"), loop = wav_of("SONGS/SONG01/M01", "BOUCLE1.WAV");
    t.check("its sounds, once, in the song's folder", voice.size() == 17 && there("SONGS/SONG01/SONS/" + voice) && there("SONGS/SONG01/SONS/" + loop));
    // The same again: nothing more in RAM but its lists.
    t.check("again: the same sounds", copy_slot(c1, c2, kNames, kCount, scratch.data(), uint32_t(scratch.size())) && shelf_bytes() < ram + 400 && write_all() && wav_of("SONGS/SONG01/M02", "VOIX.WAV") == voice);
    // The original changed, then gone: the copies stay.
    unshelve(4);
    const char *const names[] = {"MUSIQUE.BIN", "PADS.BIN", "VOIX.WAV", "BOUCLE1.WAV"};
    forget_slot(4, names, 4);
    set_slot(c1);
    t.check("the original deleted: still there", !there("M05/VOIX.WAV") && is(a, load("VOIX.WAV")) && is(b, load("BOUCLE1.WAV")));
    // A take in the second one, while the music plays (on the shelf alone), then written.
    set_slot(c2);
    shelf_holds(true);
    save_wav("VOIX.WAV", b.data(), uint32_t(b.size()), scratch.data()), save_bytes("PADS.BIN", "PADS", 4);
    shelf_holds(false);
    t.check("a take: heard there, nothing on the card yet", is(b, load("VOIX.WAV")) && wav_of("SONGS/SONG01/M02", "VOIX.WAV") == voice && text("SONGS/SONG01/M02/PADS.BIN") == "pads");
    set_slot(c1);
    t.check("not in the other", is(a, load("VOIX.WAV")));
    t.check("then on the card, the old one still for the first", write_all() && wav_of("SONGS/SONG01/M02", "VOIX.WAV") != voice && wav_of("SONGS/SONG01/M01", "VOIX.WAV") == voice && there("SONGS/SONG01/SONS/" + voice) && text("SONGS/SONG01/M01/PADS.BIN") == "pads" && text("SONGS/SONG01/M02/PADS.BIN") == "PADS");
    clear_shelf();
    t.check("the shelf empty", shelf_bytes() == 0 && !shelf_waits());
    set_slot(c2);
    t.check("read back from the card", is(b, load("VOIX.WAV")) && is(b, load("BOUCLE1.WAV")));
    // Off the shelf: a copy made on the card, without reading a sound.
    t.check("a copy on the card", copy_slot(c2, c3, kNames, kCount, scratch.data(), uint32_t(scratch.size())) && text("SONGS/SONG01/M03/PADS.BIN") == "PADS" && wav_of("SONGS/SONG01/M03", "VOIX.WAV") == wav_of("SONGS/SONG01/M02", "VOIX.WAV"));
    // By the keeper, 8 KB at a time.
    {
        SoundKeeper k;
        k.init();
        set_slot(c3);
        before_write([](void *) { hooks++; }, nullptr);
        k.mark("VOIX2.WAV", a.data(), uint32_t(a.size())), k.mark("BOUCLE1.WAV", nullptr, 0);
        for (int i = 0; i < 2000 && k.pending() && !k.failed(); i++) { k.step(true); run_files(); }
        t.check("the keeper: its file, the same sound found", !k.pending() && is(a, load("VOIX2.WAV")) && load("BOUCLE1.WAV") == 0 && wav_of("SONGS/SONG01/M03", "VOIX2.WAV").substr(6) == voice.substr(5) && !there("SONGS/SONG01/SONS/PRISE.NEW"));
        t.check("the app told before each", hooks >= 2);
        before_write(nullptr, nullptr);
    }
    // What nobody plays goes, what somebody plays stays.
    const std::string own2 = wav_of("SONGS/SONG01/M03", "VOIX2.WAV");
    tidy(0);
    t.check("tidied: all in use, all there", there("SONGS/SONG01/SONS/" + voice) && there("SONGS/SONG01/SONS/" + loop) && there("SONGS/SONG01/SONS/" + own2));
    const char *const all[] = {"MUSIQUE.BIN", "PADS.BIN", "PISTES.BIN", "VOIX.WAV"};
    forget_slot(c1, all, 4);
    t.check("a copy deleted: its sounds wait", !there("SONGS/SONG01/M01/MUSIQUE.BIN") && there("SONGS/SONG01/SONS/" + voice));
    tidy(0);
    t.check("then only what nobody plays goes", !there("SONGS/SONG01/SONS/" + voice) && there("SONGS/SONG01/SONS/" + loop) && there("SONGS/SONG01/SONS/" + own2));
    // MODE SIMPLE's, and the last copy open.
    const int kid = kChainFirst + kChains * kChainSlots + 5;
    set_slot(kid), save_bytes("MUSIQUE.BIN", "kid", 3), save_last_slot(kid);
    t.check("a child's song", text("SONGS/ENFANT1/M06/MUSIQUE.BIN") == "kid" && load_last_slot() == kid && slot_number(kid) == 6 && slot_number(kSlots + 2) == 3);
    return t.finish();
}
