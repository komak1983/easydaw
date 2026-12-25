// VARIATION MIDI (FANTOMES, TROUS, HASARD, HUMAIN) and ECHO MIDI on the drums, SPLIT and KEY, on a PC:
// python3 -B <sdk>/tools/host_test.py app variation
#include <enaga/testing.hpp>

#include <cmath>
#include <memory>
#include <vector>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
struct Heard {
    int notes[kRows] = {};
    int total = 0;
    std::vector<float> sound;
};

std::unique_ptr<Groove> made() {
    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    for (int t = 0; t < kTrackCount; t++) g->clear_track(t);
    for (int v = 0; v < 2; v++) {
        for (int i = 0; i < 48000; i++) g->voice_frames(v)[i] = 0.4f * std::sin(0.031f * float(i));
        g->set_voice_length(48000, v);
    }
    const uint32_t cuts[kRows] = {0, 6000, 12000, 18000, 24000, 30000, 36000, 42000};
    g->set_slices(cuts, 0);
    for (int r = 0; r < 3; r++) {
        for (int i = 0; i < 4800; i++) g->loop_frames(r)[i] = 0.4f * std::sin(0.023f * float(i));
        g->set_loop_length(r, 4800);
    }
    return g;
}

// The song played for some bars at 120 (2 s each).
Heard played(Groove &g, int track, double seconds) {
    uint32_t from[kRows];
    for (int r = 0; r < kRows; r++) from[r] = g.fired(track, r);
    enaga::clock::set_tempo(120.0f);
    enaga::clock::start();
    Heard h;
    for (int i = 0; i < int(seconds * 48000.0 / kJobFrames); i++) {
        enaga::clock::Tick ticks[32];
        uint32_t count = 0;
        for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) {
            const uint32_t more = enaga::clock::ticks(ticks + count, 16);
            for (uint32_t k = count; k < count + more; k++) ticks[k].frame += at;
            count += more;
        }
        float l[kJobFrames] = {}, r[kJobFrames] = {};
        g.render(ticks, count, l, r, kJobFrames);
        for (uint32_t k = 0; k < kJobFrames; k++) h.sound.push_back(l[k] + r[k]);
    }
    enaga::clock::stop();
    for (int r = 0; r < kRows; r++) h.notes[r] = int(g.fired(track, r) - from[r]), h.total += h.notes[r];
    return h;
}

// A line's notes on steps 4 and 12: as written, then with one setting.
Heard two_beats(int track, int row, int setting, int v, bool mute = false) {
    auto g = made();
    g->set_step(track, row, 4, true), g->set_step(track, row, 12, true);
    if (setting >= 0) g->set_strip(track, setting, v);
    if (mute) g->set_muted(track, true);
    return played(*g, track, 31.9);                      // (16 bars)
}

// How much the loudest part of each beat differs from one bar to the next.
double spread(const std::vector<float> &x) {
    std::vector<double> peaks;
    const size_t bar = 96000;
    for (size_t b = 0; b + 1 < x.size() / bar; b++) {
        double most = 0.0;
        for (size_t i = b * bar + 23000; i < b * bar + 40000; i++) most = std::fmax(most, std::fabs(double(x[i])));
        peaks.push_back(most);
    }
    double lo = 1e9, hi = 0.0;
    for (double p : peaks) lo = std::fmin(lo, p), hi = std::fmax(hi, p);
    return hi / lo;
}
}  // namespace

int main() {
    Checks t;
    const char *const kNames[kTrackCount] = {"drums", "bass", "SPLIT", "pad", "piano", "KEY", "LOOPER"};
    for (int track : {int(kDrums), int(kBass), int(kVoice), int(kVoice2), int(kVoice3)}) {
        const Heard as_made = two_beats(track, 1, -1, 0);
        t.check("as written: 32 notes in 16 bars", as_made.total == 32);
        if (track == kVoice3) {                             // the LOOPER (simon): the same notes, a turn backwards or stuttering
            const Heard back = two_beats(track, 1, Groove::kGhost, 127), stutter = two_beats(track, 1, Groove::kHuman, 127), left = two_beats(track, 1, Groove::kHoles, 127);
            const auto apart = [&](const Heard &h) { double off = 0; for (size_t i = 0; i < h.sound.size(); i++) off = std::fmax(off, std::fabs(double(h.sound[i]) - as_made.sound[i])); return off; };
            std::printf("LOOPER: TOUR ENVERS off by %.3f, TOUR BEGAIE %.3f, TROUS: %d\n", apart(back), apart(stutter), left.total);
            t.check("TOUR ENVERS, TOUR BEGAIE: the same notes", back.total == 32 && stutter.total == 32);
            t.check("TOUR ENVERS, TOUR BEGAIE: heard", apart(back) > 0.02 && apart(stutter) > 0.02);
            t.check("the LOOPER's TROUS: some turns left out, not all", left.total >= 5 && left.total <= 24);
            continue;
        }
        const Heard ghosts = two_beats(track, 1, Groove::kGhost, 127), few = two_beats(track, 1, Groove::kGhost, 40);
        std::printf("%s: FANTOMES 40: %d, 127: %d", kNames[track], few.total, ghosts.total);
        t.check("FANTOMES: more notes, on the same line", ghosts.notes[1] == ghosts.total && ghosts.total >= 56 && ghosts.total <= 160);
        t.check("FANTOMES a little: fewer of them", few.total > 34 && few.total < ghosts.total);
        t.check("FANTOMES, muted: silent", two_beats(track, 1, Groove::kGhost, 127, true).total == 0);
        const Heard holes = two_beats(track, 1, Groove::kHoles, 127);
        std::printf(", TROUS: %d", holes.total);
        t.check("TROUS: some notes left out, not all", holes.total >= 5 && holes.total <= 24);
        if (track != kVoice) {
            const Heard other = two_beats(track, 1, Groove::kOther, 90);
            std::printf(", HASARD: %d %d %d %d %d %d %d %d", other.notes[0], other.notes[1], other.notes[2], other.notes[3], other.notes[4], other.notes[5], other.notes[6], other.notes[7]);
            if (track == kDrums) t.check("HASARD, one drum in use: never another (simon)", other.total == 32 && other.notes[1] == 32);
            else t.check("HASARD: as many notes, some on other pads", other.total == 32 && other.notes[1] >= 3 && other.notes[1] <= 24);
        }
        const Heard human = two_beats(track, 1, Groove::kHuman, 127);
        std::printf(", HUMAIN: spread %.2f, as written %.2f\n", spread(human.sound), spread(as_made.sound));
        t.check("HUMAIN: the same notes", human.total == 32);
        t.above("HUMAIN: their forces differ", spread(human.sound), 1.15 * spread(as_made.sound));
    }
    // The drums (simon, 23 Dec): the kit's HASARD swaps among those with notes only; a pad's own settings stay on it.
    {
        const auto beat = [&](int setting, int v, bool open, bool mute = false) {   // kick, snare, closed hat; the open hat too?
            auto g = made();
            for (int st = 0; st < 16; st += 8) g->set_step(kDrums, 0, st, true), g->set_step(kDrums, 1, st + 4, true);
            for (int st = 2; st < 16; st += 4) g->set_step(kDrums, 3, st, true);
            if (open) g->set_step(kDrums, 4, 15, true);
            if (mute) g->set_row_paused(kDrums, 4, true);
            if (setting >= 0) g->set_strip(kDrums, setting, v);
            return played(*g, kDrums, 31.9);
        };
        const auto show = [&](const char *name, const Heard &h) {
            std::printf("%s:", name);
            for (int r = 0; r < kRows; r++) std::printf(" %d", h.notes[r]);
            std::printf("\n");
        };
        const auto same_but = [&](const Heard &h, const Heard &as, int row) {
            for (int r = 0; r < kRows; r++) if (r != row && h.notes[r] != as.notes[r]) return false;
            return true;
        };
        const Heard as = beat(-1, 0, false), kit = beat(Groove::kOther, 127, false), with = beat(Groove::kOther, 127, true), off = beat(Groove::kOther, 127, true, true);
        show("kit's HASARD, no open hat", kit), show("with one", with), show("with one, muted", off);
        t.check("the kit's HASARD: only among the drums in use", kit.notes[0] == 32 && kit.notes[2] + kit.notes[4] + kit.notes[5] + kit.notes[6] + kit.notes[7] == 0 && kit.total == as.total);
        t.check("the kit's HASARD: a hat for a hat when both are in use", with.notes[4] > 16 && with.notes[3] < 64);
        t.check("the kit's HASARD: never a muted drum", off.notes[4] == 0);
        const int hat = Groove::kDrumVary + 3 * 4;
        const Heard g1 = beat(hat, 127, false), h1 = beat(hat + 1, 127, false), o1 = beat(hat + 2, 127, true), m1 = beat(hat + 3, 127, true), was = beat(-1, 0, true);
        show("the hat's own FANTOMES", g1), show("its TROUS", h1), show("its HASARD", o1), show("its HUMAIN", m1);
        t.check("a pad's FANTOMES: more of its own notes, no other's", g1.notes[3] > as.notes[3] + 10 && same_but(g1, as, 3));
        t.check("a pad's TROUS: fewer of its own notes only", h1.notes[3] < as.notes[3] - 10 && same_but(h1, as, 3));
        t.check("a pad's HASARD and HUMAIN: every drum as written", o1.total == was.total && same_but(o1, was, -1) && m1.total == was.total && same_but(m1, was, -1));
        // Its HASARD is heard: the same hat, not twice the same.
        const auto alone = [&](int v) {
            auto g = made();
            for (int st = 2; st < 16; st += 4) g->set_step(kDrums, 5, st, true);   // (a tom: its pitch is plain)
            if (v) g->set_strip(kDrums, Groove::kDrumVary + 5 * 4 + 2, v);
            return played(*g, kDrums, 15.9).sound;
        };
        const auto differ = [&](const std::vector<float> &x) {   // from one bar to the next, against its own force
            double d = 0.0, e = 0.0;
            for (size_t i = 96000; i < x.size(); i++) d += (x[i] - x[i - 96000]) * double(x[i] - x[i - 96000]), e += double(x[i]) * x[i];
            return d / e;
        };
        const double still = differ(alone(0)), moved = differ(alone(127));
        std::printf("a tom's own HASARD: bars differ by %.3f, as written %.3f\n", moved, still);
        t.above("a pad's HASARD: its hits change", moved, still + 0.5);
        // The kit's and the pad's together, and a step's own.
        auto g = made();
        g->set_step(kDrums, 3, 2, true), g->set_step(kDrums, 1, 4, true);
        g->record_strip(kDrums, hat + 1, 2, 127);
        t.check("a step's own, read back", g->strip_movement(kDrums, hat + 1, 2) == 127 && g->strip_moving(kDrums, hat + 1) && g->strip_get(kDrums, hat + 1) == 0);
        const Heard one = played(*g, kDrums, 31.9);
        t.check("a pad's TROUS on one step: that drum only", one.notes[3] < 14 && one.notes[1] == 16);
        g->clear_strip_movements(kDrums, hat + 1);
        t.check("taken away: every note again", played(*g, kDrums, 31.9).notes[3] == 16);
    }
    // HASARD never takes a kick's place.
    t.check("HASARD: the kick stays", two_beats(kDrums, 0, Groove::kOther, 127).notes[0] == 32);

    // An arpeggio: HUMAIN to its middle keeps every note, past it plays them differently.
    for (int track : {int(kPad), int(kPiano)}) {
        int count[3];
        for (int k = 0; k < 3; k++) {
            auto g = made();
            for (int r = 0; r < 5; r += 2) g->set_step(track, r, 0, true), g->record_movement(track, r, kLength, 0, 64);
            g->set_param(track, 0, kFx2, 20);            // HAUT
            g->set_strip(track, Groove::kArpSpeed, Groove::kArpMarkAt[5]);   // a 16th
            g->set_strip(track, Groove::kHuman, k == 0 ? 0 : k == 1 ? 60 : 127);
            count[k] = played(*g, track, 31.9).total;
        }
        std::printf("%s: arpeggio %d, HUMAIN 60: %d, 127: %d\n", kNames[track], count[0], count[1], count[2]);
        t.check("HUMAIN on an arpeggio, up to half way: every note plays", count[0] > 100 && count[1] >= count[0] - 2 && count[1] <= count[0] + 2);
        t.check("HUMAIN on an arpeggio, full: neither empty nor crowded", count[2] > count[0] * 3 / 4 && count[2] < count[0] * 5 / 4 && count[2] != count[0]);
    }

    // ECHO MIDI on the drums, SPLIT, KEY: from a step and from a pad; the LOOPER: none.
    for (int track : {int(kDrums), int(kVoice), int(kVoice2), int(kVoice3)}) {
        const int want = track == kVoice3 ? 1 : 4;
        for (int pad = 0; pad < 2; pad++) {
            auto g = made();
            g->set_strip(track, Groove::kEchoRepeats, 40);   // 3 times
            g->set_strip(track, Groove::kEchoSteps, 8);      // every 2 steps
            if (pad) g->hit(track, 1, 100);
            else g->set_step(track, 1, 0, true);
            const Heard h = played(*g, track, 1.9);
            t.check(pad ? "ECHO MIDI from a pad" : "ECHO MIDI from a step", h.total == want);
            if (pad && track == kVoice2) {
                g->release(track, 1);
                enaga::clock::stop();
                double rest = 0.0;
                const Heard after = played(*g, track, 1.5);
                for (size_t i = after.sound.size() - 4800; i < after.sound.size(); i++) rest = std::fmax(rest, std::fabs(double(after.sound[i])));
                t.below("KEY: the echoes let go", rest, 0.01);
            }
        }
    }

    // Two voices a note at most (simon), other notes as many as before; a repeat of another note finds no room when all play.
    for (int track : {int(kVoice), int(kVoice2)}) {
        auto g = made();
        const int slot = voice_slot(track);
        for (int i = 0; i < 5; i++) g->hit(track, 2, 100), g->release(track, 2), (void)played(*g, track, 0.03);
        t.check("the same note five times: two voices at most", g->voices_sounding(slot) <= 2);
        auto o = made();
        for (int r = 0; r < 5; r++) o->hit(track, r, 100);
        (void)played(*o, track, 0.03);
        t.check("five notes: five voices", o->voices_sounding(slot) == 5);
        auto e = made();
        e->set_strip(track, Groove::kEchoRepeats, 40), e->set_strip(track, Groove::kEchoSteps, 8);
        e->hit(track, 7, 100), e->release(track, 7);
        (void)played(*e, track, 0.2);
        e->set_strip(track, Groove::kEchoRepeats, 0);
        for (int r = 0; r < 6; r++) e->hit(track, r, 100);
        const Heard full = played(*e, track, track == kVoice ? 0.1 : 0.7);
        t.check("ECHO MIDI, no room: the repeat left out, the notes stay", full.notes[7] == 0 && (track == kVoice || e->voices_sounding(slot) == 6));
    }

    // TOUS LES under a step: the drum's 8 repeats within one step; the choices there and back.
    {
        auto g = made();
        g->set_strip(kDrums, Groove::kEchoRepeats, 127), g->set_strip(kDrums, Groove::kEchoSteps, -1000);
        g->set_step(kDrums, 1, 0, true);
        t.check("the shortest: a 16th of a step", g->strip_get(kDrums, Groove::kEchoSteps) == -48 && Groove::echo_every(-48) == 1.0f / 16.0f && Groove::echo_every(-1) == 0.5f && Groove::echo_every(0) == 1.0f);
        t.check("ECHO MIDI, very short: 8 repeats within a step", played(*g, kDrums, 0.13).total == 9);
        bool same = true;
        for (int c = -5; c <= 16; c++) same = same && Groove::echo_choice(Groove::echo_middle(c)) == c;
        t.check("TOUS LES: each notch its own", same);
    }

    // A STRIP.BIN and a BLOCS.BIN kept before VARIATION MIDI: everything where it was.
    {
        auto g = made();
        g->set_strip(kVoice3, Groove::kFreq, 77), g->record_strip(kPiano, Groove::kLofi, 9, 55), g->record_strip(kDrums, Groove::kDrumFlange + 15, 63, 33);
        g->strip_flush();
        std::vector<int8_t> old(Groove::strip_bytes());
        const int8_t *now = g->strip_memory();
        for (int before = 0; before <= Groove::kStripOlder; before++) {
            const int lanes = Groove::old_strip_lanes(before);
            for (int l = 0; l < lanes; l++) {
                old[size_t(l)] = now[l];
                for (int st = 0; st < kMaxSteps; st++) old[size_t(lanes + l * kMaxSteps + st)] = now[Groove::kStripLanes + l * kMaxSteps + st];
            }
            Groove::widen_strip(old.data(), before);
            bool same = true;
            for (size_t i = 0; i < old.size(); i++) same = same && old[i] == now[i];
            t.check("an older STRIP.BIN: the same settings and movements", same);
        }
    }
    for (int before = 0; before <= Groove::kStripOlder; before++) {
        auto g = made();
        g->copy_block(0, 2);
        g->select_block(2);
        g->set_step(kPiano, 3, 7, true), g->record_strip(kPiano, Groove::kLofi, 9, 55);
        g->flush_block();
        const uint32_t now = (g->block_bytes() - 16) / 4, was = (g->old_block_bytes(before) - 16) / 4;
        std::vector<uint8_t> kept(g->block_memory(), g->block_memory() + g->block_bytes()), old(g->old_block_bytes(before));
        // (a pattern: ..., the strips' movements, the octave pages: the new lanes just before the pages)
        const uint32_t pages = uint32_t(sizeof(Song::pages)), gap = now - was;
        for (int i = 0; i < 16; i++) old[size_t(i)] = kept[size_t(i)];
        for (uint32_t b = 0; b < 4; b++)
            for (uint32_t i = 0; i < was; i++) old[16 + b * was + i] = kept[16 + b * now + i + (i >= was - pages ? gap : 0)];
        uint8_t *mem = g->park_blocks();
        for (size_t i = 0; i < old.size(); i++) mem[i] = old[i];
        g->widen_blocks(before);
        bool same = true;
        for (size_t i = 0; i < kept.size(); i++) same = same && mem[i] == kept[i];
        t.check("an older BLOCS.BIN: the same blocks", same && g->adopt_blocks() && g->step(kPiano, 3, 7) && g->strip_movement(kPiano, Groove::kLofi, 9) == 55);
    }
    // One kept before HACHE's triplets and POMPE's two halves (simon, 25 Dec): the same lengths, the same depth, on the steps too.
    {
        constexpr int kWas[6] = {0, 1, 2, 4, 6, 8};
        bool chop = true, pump = true;
        for (int v = -127; v <= 127; v++) {
            const int c = v == 0 ? 0 : 1 + ((v < 0 ? -v : v) - 1) * 5 / 127, now = Groove::new_strip(kBass, Groove::kHache, v);
            chop = chop && Groove::chop_choice(now) == kWas[c] && (now < 0) == (v < 0);
            const float was = v > 0 ? 0.95f * float(v) / 127.0f : 0.0f, a = float(Groove::new_strip(kPad, Groove::kDuck, v)) / 127.0f;
            pump = pump && std::fabs(Groove::pump_same(a) - was) < 0.012f && Groove::pump_deep(a) == 0.0f && (v > 0 || Groove::new_strip(kPad, Groove::kDuck, v) == v);
        }
        t.check("HACHE kept before: the same lengths", chop && Groove::new_strip(kPad, Groove::kHache, kNoMovement) == kNoMovement);
        t.check("POMPE kept before: as deep; the drums' PUNCH as it was", pump && Groove::new_strip(kDrums, Groove::kDuck, 60) == 60);
        auto g = made();
        g->set_strip(kBass, Groove::kDuck, 100), g->record_strip(kBass, Groove::kHache, 9, 60), g->record_strip(kPad, Groove::kDuck, 3, -90);
        g->strip_flush();
        std::vector<int8_t> old(Groove::strip_bytes());
        const int8_t *now = g->strip_memory();
        const int lanes = Groove::old_strip_lanes(0);
        for (int l = 0; l < lanes; l++) {
            old[size_t(l)] = now[l];
            for (int st = 0; st < kMaxSteps; st++) old[size_t(lanes + l * kMaxSteps + st)] = now[Groove::kStripLanes + l * kMaxSteps + st];
        }
        Groove::widen_strip(old.data(), 0);
        for (size_t i = 0; i < old.size(); i++) g->strip_memory()[i] = old[i];
        g->strip_adopt();
        t.check("a STRIP.BIN kept before: read so", g->strip_get(kBass, Groove::kDuck) == 50 && Groove::chop_choice(g->strip_movement(kBass, Groove::kHache, 9)) == 4 && g->strip_movement(kPad, Groove::kDuck, 3) == -90);
        bool apart = true;
        for (int a = 0; a <= Groove::kStripOlder + 2; a++) for (int b = 0; b < a; b++) apart = apart && g->old_block_bytes(a) != g->old_block_bytes(b) && g->old_block_bytes(a) != g->block_bytes();
        t.check("each older BLOCS.BIN told by its size", apart);
        auto h = made();
        auto kept = std::make_unique<Groove::Loops>();
        kept->mark = 'P';
        g->set_track_halves(kBass, 2), *kept = g->loops(), kept->mark = 'P';
        for (int s = 0; s < 1; s++) h->adopt_loops(kept.get());
        t.check("a track's own loop kept before: taken", h->loops().mark == 'R' && h->track_halves(kBass) == 2);
    }
    return t.finish();
}
