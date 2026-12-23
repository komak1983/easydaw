// The sounds waiting for the card (storage.hpp, SoundKeeper): python3 -B <sdk>/tools/host_test.py app keeper
#include <enaga/testing.hpp>

#include <string>
#include <vector>

#include "../aside.hpp"
#include "../recorder.hpp"
#include "../storage.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {

std::string path(const char *name) { return std::string(enaga::files::data_folder()) + "/" + name; }
bool there(const std::string &p) { return card_contents(p).has_value(); }
void finish(SoundKeeper &k) { for (int i = 0; i < 2000 && k.pending() && !k.failed(); i++) { k.step(true); run_files(); } }

}  // namespace

int main() {
    Checks t;
    set_slot(0);
    insert_card();
    std::vector<float> loop(kLoopMaxFrames), back(kLoopMaxFrames);
    std::vector<uint8_t> scratch(sound_file_bytes() + 16);
    for (uint32_t i = 0; i < loop.size(); i++) loop[i] = float(int(i % 2000) - 1000) / 1024.0f;
    const auto same = [&](uint32_t n) {
        for (uint32_t i = 0; i < n; i++) if (back[i] - loop[i] > 0.0001f || loop[i] - back[i] > 0.0001f) return false;
        return true;
    };

    {   // a whole 16 s loop comes back whole, by both ways of writing it
        t.check("saved at once", save_wav("A.WAV", loop.data(), kLoopMaxFrames, scratch.data()));
        t.check("16 s back", load_wav("A.WAV", back.data(), kLoopMaxFrames, scratch.data()) == kLoopMaxFrames && same(kLoopMaxFrames));
        SoundKeeper k;
        t.check("init", k.init());
        k.mark("B.WAV", loop.data(), kLoopMaxFrames);
        for (int i = 0; i < 50; i++) { k.step(false); run_files(); }
        t.check("playing: nothing touches the card", k.pending() && !there(path("B.WAV")) && !there(path("B.WAV.NEW")));
        finish(k);
        t.check("stopped: the same file", !k.pending() && *card_contents(path("A.WAV")) == *card_contents(path("B.WAV")));
        t.check("nothing left beside it", !there(path("B.WAV.NEW")) && !there(path("B.WAV.TMP")));
    }
    {   // PLAY in the middle: it waits, the old file still whole; then goes on
        SoundKeeper k;
        k.init();
        const auto old = *card_contents(path("B.WAV"));
        k.mark("B.WAV", loop.data(), 48000);
        for (int i = 0; i < 5; i++) { k.step(true); run_files(); }
        const auto half = card_contents(path("B.WAV.NEW"));
        for (int i = 0; i < 50; i++) { k.step(false); run_files(); }
        t.check("waits where it was", k.pending() && *card_contents(path("B.WAV")) == old && half && *card_contents(path("B.WAV.NEW")) == *half);
        finish(k);
        t.check("then the new one", load_wav("B.WAV", back.data(), kLoopMaxFrames, scratch.data()) == 48000 && same(48000));
    }
    {   // recorded again, or emptied, in the middle of a piece
        SoundKeeper k;
        k.init();
        k.mark("C.WAV", loop.data(), 48000);
        k.step(true); k.step(true);
        t.check("a piece under way", pending_files() == 1);
        k.mark("C.WAV", loop.data(), 24000);
        finish(k);
        t.check("the last recording wins", !k.failed() && load_wav("C.WAV", back.data(), kLoopMaxFrames, scratch.data()) == 24000 && same(24000));
        k.mark("C.WAV", loop.data(), 48000);
        k.step(true); k.step(true);
        k.mark("C.WAV", nullptr, 0);
        finish(k);
        t.check("emptied: no file", !k.pending() && !there(path("C.WAV")) && !there(path("C.WAV.NEW")));
    }
    {   // the card refuses: kept waiting, said once, tried again when asked
        SoundKeeper k;
        k.init();
        k.mark("D.WAV", loop.data(), 24000);
        k.step(true); k.step(true);
        fail_card(ENAGA_FILE_FULL);
        run_files();
        t.check("refused", k.failed() && k.pending() && k.fresh_failure() && !k.fresh_failure());
        fail_card(0);
        k.step(true);
        t.check("not tried again alone", k.failed());
        k.retry();
        finish(k);
        t.check("kept at the next try", !k.pending() && load_wav("D.WAV", back.data(), kLoopMaxFrames, scratch.data()) == 24000);
    }
    {   // leaving the app in the middle of one: all of them at once
        SoundKeeper k;
        k.init();
        k.mark("E.WAV", loop.data(), 48000);
        k.mark("F.WAV", loop.data(), 24000);
        k.mark("D.WAV", nullptr, 0);
        k.step(true); k.step(true);
        k.all(scratch.data(), 2000);
        run_files();
        t.check("all kept", !k.pending() && !k.failed() && load_wav("E.WAV", back.data(), kLoopMaxFrames, scratch.data()) == 48000 &&
              load_wav("F.WAV", back.data(), kLoopMaxFrames, scratch.data()) == 24000 && !there(path("D.WAV")));
        k.mark("G.WAV", loop.data(), 24000);
        k.step(true);
        k.forget();
        t.check("forgotten", !k.pending() && !there(path("G.WAV")) && !there(path("G.WAV.NEW")));
    }
    {   // a paste asked while playing (aside.hpp): the sounds that wait, as they are then
        SoundKeeper k;
        k.init();
        k.mark("E.WAV", loop.data(), 48000);
        k.mark("F.WAV", nullptr, 0);
        Aside a;
        const char song[5] = "abcd";
        t.check("room", a.begin(64));
        __builtin_memcpy(a.put("S.BIN", 5), song, 5);
        t.check("no such file in the song", a.put("N.BIN", 0) == nullptr && a.find("N.BIN") && a.find("N.BIN")->bytes == 0 && !a.find("X.BIN"));
        t.check("sounds taken", a.take_sounds(k) && a.sounds());
        int turns = 0;
        while (!a.fill()) turns++;
        t.check("a little at a time", turns > 5);
        t.check("not spoiled", !a.spoiled(k));
        const Aside::Piece *const e = a.find("E.WAV"), *const s = a.find("S.BIN"), *const f = a.find("F.WAV");
        t.check("the others kept", s && s->bytes == 5 && s->data[3] == 'd' && f && f->bytes == 0);
        t.check("into another song", e && save_slot_bytes(3, "E.WAV", e->data, e->bytes));
        finish(k);
        std::vector<uint8_t> other(e->bytes);
        t.check("the same WAV as at STOP", read_slot_bytes(3, "E.WAV", other.data(), e->bytes) && other.size() == card_contents(path("E.WAV"))->size() &&
                                               __builtin_memcmp(other.data(), card_contents(path("E.WAV"))->data(), other.size()) == 0);
        k.mark("G.WAV", loop.data(), 100);
        t.check("another sound: not spoiled", !a.spoiled(k));
        k.mark("E.WAV", loop.data(), 100);
        t.check("recorded again: spoiled", a.spoiled(k));
        a.drop();
        t.check("dropped", !a.on() && !a.find("S.BIN"));
        t.check("deleted there", save_slot_bytes(3, "E.WAV", nullptr, 0) && !read_slot_bytes(3, "E.WAV", other.data(), uint32_t(other.size())));
    }
    return t.finish();
}
