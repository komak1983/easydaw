// The notes played over a song (chain::Notes, Groove::song_tick) on a PC: python3 -B <sdk>/tools/host_test.py app notes
#include <enaga/testing.hpp>

#include <cmath>
#include <memory>
#include <vector>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;
using chain::Note;
using chain::Notes;

namespace {
Note note(int place, uint32_t at, int track, int row, uint32_t length = 24, int shift = 0, int frac = 0) {
    Note n;
    n.key = Note::key_of(place, at, frac, track, row), n.length = uint16_t(length), n.shift = int8_t(shift), n.velocity = 100;
    return n;
}
bool sorted(const Notes &n) { for (int i = 1; i < n.count(); i++) if (n.all()[i - 1].key >= n.all()[i].key) return false; return true; }

void kept(Checks &t) {
    auto made = std::make_unique<Notes>(), other = std::make_unique<Notes>();
    Notes &n = *made;
    for (int i = 0; i < 200; i++) n.add(note(i * 7 % 5, uint32_t(i * 131 % 3000), i % 7, i % 8));
    t.check("laid in any order, kept in theirs", n.count() == 200 && sorted(n));
    const Note x = note(63, 98303, 6, 7, 65535, -60, 7);
    n.add(x);
    t.check("the last place, 256 bars in: nothing lost", n.all()[200] == x && x.place() == 63 && x.at() == 98303 && x.frac() == 7 && x.track() == 6 && x.row() == 7);
    n.add(x);
    t.check("the same line at the same moment: one note", n.count() == 201);
    const int was = n.end(2) - n.first(2);
    n.move(2, 1);
    t.check("a place put in: its notes and the others' follow (the last place's fall off)", !n.any(2) && n.end(3) - n.first(3) == was && n.count() == 200 && sorted(n));
    n.move(3, -1);
    t.check("and taken out", n.end(2) - n.first(2) == was && sorted(n));
    std::vector<uint8_t> file(Notes::most_bytes());
    const uint32_t bytes = n.write(file.data());
    t.check("written and read again", other->read(file.data(), bytes) && other->count() == n.count() && other->all()[77] == n.all()[77]);
    t.check("a file cut short: none", !other->read(file.data(), bytes - 3) && other->count() == 0);
    other->copy(n), n.clear();
    t.check("the copy kept (FUNC + CLR)", n.count() == 0 && other->count() == 200);
    n.swap(*other);
    t.check("and given back", n.count() == 200 && other->count() == 0);
    int room = 0;
    for (int i = 0; i < 3000; i++) room += n.add(note(10 + i / 300, uint32_t(i % 300), 1, 1)) >= 0;
    t.check("full: said, nothing broken", n.count() == Notes::kMost && room == Notes::kMost - 200 && sorted(n));

    auto song = std::make_unique<chain::Chain>();
    n.clear(), song->notes = &n;
    n.add(note(0, 5, 1, 1)), n.add(note(1, 6, 1, 1)), n.add(note(2, 7, 1, 1));
    song->put_in(1);
    t.check("the song's places carry them", !n.any(1) && n.any(2) && n.any(3));
    song->copy(0, 1);
    t.check("a copy has none of them", !n.any(1) && n.any(0));
    song->take_out(0);
    t.check("a place gone takes its own", n.count() == 2 && n.any(1) && n.any(2));
    song->clear();
    t.check("the song emptied: none", n.count() == 0);
}

// Where the sound starts in what a groove plays, in frames; before(j) ahead of each job.
std::vector<float> loud;
template <class F> void play(Groove &g, int jobs, F before) {
    loud.clear();
    for (int j = 0; j < jobs; j++) {
        before(j);
        enaga::clock::Tick ticks[32];
        uint32_t count = 0;
        for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) {
            const uint32_t more = enaga::clock::ticks(ticks + count, 16);
            for (uint32_t i = count; i < count + more; i++) ticks[i].frame += at;
            count += more;
        }
        float l[kJobFrames] = {}, r[kJobFrames] = {};
        g.render(ticks, count, l, r, kJobFrames);
        while (g.work_ahead()) {}
        for (uint32_t i = 0; i < kJobFrames; i++) loud.push_back(std::fabs(l[i]) + std::fabs(r[i]));
    }
}
int first_sound(int from = 0) { for (size_t i = size_t(from); i < loud.size(); i++) if (loud[i] > 1e-3f) return int(i); return -1; }
float loudest(int from, int to) { float m = 0.0f; for (int i = from; i < to && i < int(loud.size()); i++) m = loud[size_t(i)] > m ? loud[size_t(i)] : m; return m; }
std::unique_ptr<Groove> empty() {
    auto g = std::make_unique<Groove>();
    g->init();
    for (int t = 0; t < kTrackCount; t++) g->clear_track(t);
    for (int v = 0; v < 2; v++) {
        for (int i = 0; i < 48000; i++) g->voice_frames(v)[i] = 0.4f * std::sin(0.031f * float(i));
        g->set_voice_length(48000, v);
    }
    for (int i = 0; i < 48000; i++) g->loop_frames(0)[i] = 0.4f * std::sin(0.023f * float(i));
    g->set_loop_length(0, 48000);
    g->set_chains(true);
    return g;
}

void heard(Checks &t) {
    auto made = std::make_unique<Notes>();
    Notes &n = *made;
    enaga::clock::stop();
    enaga::clock::set_tempo(120.0f);
    const float tick = 48000.0f * 0.5f / 96.0f;            // (frames)
    const char *const names[kTrackCount] = {"drums", "bass", "SPLIT", "pad", "piano", "KEY", "LOOPER"};
    for (int track = 0; track < kTrackCount; track++) {
        for (int muted = 0; muted < 2; muted++) {
            auto g = empty();
            g->set_muted(track, muted != 0);
            n.clear();
            n.add(note(3, 101, track, 0, 48, 0, 4));
            g->set_song_notes(&n, 3, 0);
            enaga::clock::start();
            play(*g, 200, [](int) {});
            enaga::clock::stop();
            const int at = first_sound(), due = int(101.5f * tick) + int(Groove::kStepsLate);
            char text[96];
            std::snprintf(text, sizeof text, "%s, %s: at its moment (%.1f ms off)", names[track], muted ? "the track cut, all the same" : "heard", double(at - due) / 48.0);
            t.check(text, at >= 0 && at > due - 48 && at < due + 48 * 6);
        }
    }
    {   // its length
        float ends[2];
        for (int k = 0; k < 2; k++) {
            auto g = empty();
            n.clear();
            n.add(note(0, 0, kVoice2, 0, k ? 384 : 48));
            g->set_song_notes(&n, 0, 0);
            enaga::clock::start();
            play(*g, 300, [](int) {});
            enaga::clock::stop();
            ends[k] = loudest(48000, 60000);
        }
        t.check("KEY: two STEPs long it is over at 1 s, a bar long it goes on", ends[0] < 1e-3f && ends[1] > 0.01f);
    }
    {   // the octave: not what OCTAVE says now
        std::vector<float> out[2];
        for (int k = 0; k < 2; k++) {
            auto g = empty();
            n.clear();
            for (int x : {kVoice2, kPiano, kBass}) n.add(note(0, 24, x, 2, 96, 12));
            g->set_song_notes(&n, 0, 0);
            if (k) for (int x : {kVoice2, kPiano, kBass}) g->set_octave(x, -1);
            enaga::clock::start();
            play(*g, 200, [](int) {});
            enaga::clock::stop();
            out[k] = loud;
        }
        double off = 0;
        for (size_t i = 0; i < out[0].size(); i++) off += std::fabs(out[0][i] - out[1][i]);
        t.check("as it was played, whatever OCTAVE says now", off < 1e-3);
    }
    {   // a bass: the song's note before the morceau's
        auto g = empty();
        for (int s = 0; s < 16; s++) g->set_step(kBass, 5, s, true);
        n.clear();
        n.add(note(0, 96, kBass, 0, 192));
        g->set_song_notes(&n, 0, 0);
        uint32_t starts = 0, inside = 0, before = 0;
        enaga::clock::start();
        play(*g, 380, [&](int j) {
            const uint32_t now = g->hits(kBass);
            const int at = int(float(j) * float(kJobFrames) / tick);    // (heard five jobs later)
            if (now != starts) (at > 96 + 22 && at < 288 ? inside : before)++, starts = now;
        });
        enaga::clock::stop();
        t.check("a bass: the morceau's notes wait for its end, and come back", inside <= 1 && before >= 8);
    }
    {   // a place begins in the middle of a job; STOP
        auto g = empty();
        n.clear();
        n.add(note(0, 191, kDrums, 0)), n.add(note(1, 0, kDrums, 0)), n.add(note(1, 192, kDrums, 0));
        g->set_song_notes(&n, 0, 0);
        uint32_t was = 0;
        int hits = 0;
        enaga::clock::start();
        const auto count = [&] { const uint32_t now = g->hits(kDrums); hits += int(now - was), was = now; };
        play(*g, 260, [&](int j) { if (float(j + 1) * float(kJobFrames) > 192.0f * tick && float(j) * float(kJobFrames) <= 192.0f * tick) g->set_song_notes(&n, 1, 192); count(); });
        t.check("the last tick of a place and the first of the next: both", hits == 2);
        enaga::clock::stop();
        n.add(note(1, 300, kDrums, 0));
        play(*g, 100, [&](int) { count(); });
        t.check("STOP: no more of them", hits == 2);
    }
    {   // ARPEGE, STRUM: as from the pads
        for (int strum = 0; strum < 2; strum++) {
            auto g = empty();
            g->set_param(kPiano, 0, kFx2, 1);
            g->set_strip(kPiano, Groove::kArpSpeed, strum ? 127 : 70);
            n.clear();
            for (int r : {0, 2, 4}) n.add(note(0, 96, kPiano, r, 192, 12));
            g->set_song_notes(&n, 0, 0);
            uint32_t was = g->hits(kPiano);
            enaga::clock::start();
            play(*g, 380, [](int) {});
            enaga::clock::stop();
            const uint32_t many = g->hits(kPiano) - was;
            char text[64];
            std::snprintf(text, sizeof text, "%s: its notes one after the other (%u), then over", strum ? "STRUM" : "ARPEGE", unsigned(many));
            const uint32_t after = g->hits(kPiano);
            play(*g, 100, [](int) {});
            t.check(text, (strum ? many == 3 : many > 3) && g->hits(kPiano) == after);
        }
    }
}
}  // namespace

int main() {
    Checks t;
    kept(t);
    heard(t);
    return t.finish();
}
