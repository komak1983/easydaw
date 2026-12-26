// The two chains (Groove::mix_track: the track open live, the others two jobs at once) on a PC:
// python3 -B <sdk>/tools/host_test.py app chains
#include <enaga/testing.hpp>

#include <cmath>
#include <vector>

#include "../groove.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
constexpr size_t kJobs = 1500;                          // 4 s
constexpr size_t kLate = Groove::kStepsLate;                // the steps, sequenced ahead
int spare = 99;                                         // the tracks there is time for after each job

// The pattern: every track plays, some off the grid; effects with a memory on.
void song(Groove &g, uint32_t parts, bool effects) {
    g.init();
    for (int t = 0; t < kTrackCount; t++) g.clear_track(t);
    for (int v = 0; v < 2; v++) {
        for (int i = 0; i < 48000; i++) g.voice_frames(v)[i] = 0.4f * std::sin(0.031f * float(i) * (1.0f + 0.3f * float(v)));
        g.set_voice_length(48000, v);
    }
    for (int i = 0; i < 48000; i++) g.loop_frames(0)[i] = 0.4f * std::sin(0.023f * float(i));
    g.set_loop_length(0, 48000);
    for (int t = 0; t < kTrackCount; t++) {
        if (!(parts & (1u << t))) continue;
        for (int st = 0; st < 16; st++) {
            g.set_step(t, 0, st, st % 4 == t % 4);
            if (t == kDrums) g.set_step(t, 1, st, st % 2 == 1);
            if (g.kind(t) == kPad || g.kind(t) == kPiano) g.set_step(t, 2, st, st % 8 == 3);
        }
        if (!effects) continue;
        g.set_strip(t, Groove::kFlanger, 50), g.set_strip(t, Groove::kLofi, 60), g.set_strip(t, Groove::kWidth, 60);
        g.set_strip(t, Groove::kFreq, 70), g.set_strip(t, Groove::kLowReso, 40), g.set_strip(t, Groove::kHache, 40);
        if (t != kDrums) g.set_strip(t, Groove::kDuck, 60);
        for (int r = 0; r < kRows; r++) g.set_param(t, r, kEcho, 20), g.set_param(t, r, kReverb, 20);
    }
}

bool brief = false;                                     // computed now and then as audio() does: the drums in two halves, one job ahead at a time

// Rendered a job at a time, before(job) called ahead of each.
template <class F> std::vector<float> play(Groove &g, size_t jobs, F before) {
    std::vector<float> out;
    for (size_t j = 0; j < jobs; j++) {
        before(j);
        enaga::clock::Tick ticks[32];
        uint32_t count = 0;
        for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) {
            const uint32_t more = enaga::clock::ticks(ticks + count, 16);
            for (uint32_t i = count; i < count + more; i++) ticks[i].frame += at;
            count += more;
        }
        float l[kJobFrames] = {}, r[kJobFrames] = {};
        g.set_brief(brief && j % 2 != 0);
        g.render(ticks, count, l, r, kJobFrames);
        for (int k = 0; k < spare && g.work_ahead(brief && j % 3 != 0);) k++;
        for (uint32_t i = 0; i < kJobFrames; i++) out.push_back(l[i] + r[i]);
    }
    return out;
}

// The second against the first, as much later: 10 log (signal / difference).
double alike(const std::vector<float> &a, const std::vector<float> &b) {
    double s = 0, e = 0;
    for (size_t i = 0; i + kLate < a.size(); i++) s += double(a[i]) * a[i], e += std::pow(double(a[i]) - b[i + kLate], 2);
    return 10.0 * std::log10((s + 1e-12) / (e + 1e-12));
}

template <class F> double compare(uint32_t parts, bool effects, F live) {
    std::vector<float> out[2];
    for (int on = 0; on < 2; on++) {
        enaga::clock::stop();
        static Groove *g;
        g = new Groove();
        song(*g, parts, effects);
        g->set_chains(on == 1);
        enaga::clock::start();
        out[on] = play(*g, kJobs, [&](size_t j) { g->set_live_track(live(j)); });
    }
    return alike(out[0], out[1]);
}
}  // namespace

int main() {
    Checks t;
    // Alone, bare then through its effects: the same sound, later, live, ahead, or going from one to the other.
    for (int track = 0; track < kTrackCount; track++) {
        const int other = track == kDrums ? int(kBass) : int(kDrums);
        const uint32_t parts = 1u << track | 1u << kDrums;   // (the drums too: POMPE follows them)
        for (int fx = 0; fx < 2; fx++) {
            const double live = compare(parts, fx, [&](size_t) { return track; });
            const double ahead = compare(parts, fx, [&](size_t) { return other; });
            const double both = compare(parts, fx, [&](size_t j) { return (j / 7) % 2 ? track : other; });
            std::printf("  track %d%s: live %.1f dB, ahead %.1f, changing every 19 ms %.1f\n", track, fx ? " effects" : "", live, ahead, both);
            t.above("live: the same sound", live, fx ? 35.0 : 60.0);
            t.above("ahead: the same sound", ahead, fx ? 35.0 : 45.0);
            t.above("the track open changing all the time: the same sound", both, fx ? 35.0 : 45.0);
        }
    }
    // Some jobs computed by audio(), in shorter parts: the same sound.
    brief = true;
    for (int fx = 0; fx < 2; fx++)
        for (const int open : {int(kDrums), int(kVoice2)}) {
            const double same = compare(0x7f, fx, [&](size_t) { return open; });
            std::printf("  every track%s, track %d open, in shorter parts: %.1f dB\n", fx ? ", effects" : "", open, same);
            t.above("in shorter parts: the same sound", same, fx ? 30.0 : 45.0);
        }
    brief = false;
    for (int fx = 0; fx < 2; fx++) std::printf("  (in whole ones: %.1f dB)\n", compare(0x7f, fx, [&](size_t) { return int(kDrums); }));
    // A pad: heard in the job it is hit in on the track open, six later at most on another, then at once there too.
    for (int track = 0; track < kTrackCount; track++) {
        Groove g;
        song(g, 0, false);
        g.set_chains(true);
        g.set_live_track(track);
        const auto heard = [&](int phase) {
            const std::vector<float> x = play(g, 60 + size_t(phase), [&](size_t j) { if (j == 20 + size_t(phase)) g.hit(track, 0, 127); });
            for (size_t i = (20 + size_t(phase)) * kJobFrames; i < x.size(); i++)
                if (std::fabs(x[i]) > 1e-5f) return int(i / kJobFrames) - 20 - phase;
            return 99;
        };
        play(g, 200, [](size_t) {});
        t.check("a pad on the track open: heard in its job", heard(0) == 0);
        g.set_live_track(track == kDrums ? int(kBass) : int(kDrums));
        for (int phase = 0; phase < 2; phase++) {
            play(g, 2500, [](size_t) {});               // (its last touch forgotten, its sound over)
            const int late = heard(phase);
            t.check("a pad on another track: six jobs later at most", late <= int(Groove::kLeadJobs) + 1);
        }
        t.check("then as quick", heard(1) == 0);
        g.set_live_track(Groove::kAllAhead);            // (a passage of the song: later under the hand, and no more once it is over)
        play(g, 40, [](size_t) {});
        const int passage = heard(0), again = heard(1);
        std::printf("  track %d, a pad during a passage: %d and %d jobs later (%.1f ms a job)\n", track, passage, again, double(kJobFrames) / 48.0);
        t.check("a pad during a passage: six jobs later at most", passage <= int(Groove::kLeadJobs) + 1 && again <= int(Groove::kLeadJobs) + 1);
        g.set_live_track(track);
        play(g, 40, [](size_t) {});
        t.check("the passage over: in its job again", heard(0) == 0);
    }
    // The tracks' automations on loops of their own that hold what the block has: the very same sound, live and ahead.
    for (int on = 0; on < 2; on++) {
        std::vector<float> out[2];
        for (int own = 0; own < 2; own++) {
            enaga::clock::stop();
            static Groove *g;
            g = new Groove();
            song(*g, 0x7f, true);
            for (int tr = 0; tr < kTrackCount; tr++)
                for (int st = 0; st < 16; st++) {
                    g->record_mix(tr, kMixVolume, st, 40 + 3 * st), g->record_mix(tr, kMixPan, st, 4 * st - 30);
                    g->record_strip(tr, Groove::kFreq, st, 40 + 4 * st), g->record_strip(tr, Groove::kLofi, st, 8 * st);
                    if (st > 3) g->record_strip(tr, Groove::kGhost, st, 60);
                    if (st < 9) g->record_tone(tr, 1, st, 5 * st);
                    if (melodic_slot(tr) >= 0) g->record_synth(tr, 0, 1, st, 7 * st);
                    g->record_movement(tr, 0, kEcho, st, 3 * st), g->record_movement(tr, 0, kFx1, st, 4 * st);
                }
            for (int st = 0; st < 16; st++) g->record_synth(kDrums, 0, 0, st, 6 * st), g->record_strip(kDrums, Groove::kDrumRing, st, 5 * st), g->record_strip(kDrums, Groove::kDrumBody, st, 5 * st);
            if (own) for (int tr = 0; tr < kTrackCount; tr++) g->set_track_halves(tr, 2 + 2 * (tr % 3));
            g->set_chains(on == 1);
            enaga::clock::start();
            out[own] = play(*g, 1600, [&](size_t j) { g->set_live_track(int(j / 300) % kTrackCount); });
        }
        double most = 0;
        size_t first = 0;
        for (size_t i = 0; i < out[0].size(); i++) if (const double d = std::fabs(double(out[0][i]) - out[1][i]); d > most) { if (most == 0) first = i; most = d; }
        std::printf("  own loops with the block's movements: %.6f apart at most (from job %d)\n", most, int(first / kJobFrames));
        t.check(on ? "the tracks' own loops, two chains: the same sound as the block's" : "the tracks' own loops: the same sound as the block's", most == 0);
    }
    // FILTRE's automation: a sweep glides all along the steps, no stairs; a real jump stays one. The block's, then a loop's own.
    for (int on = 0; on < 4; on++) {
        enaga::clock::stop();
        static Groove *g;
        g = new Groove();
        song(*g, 0, false);
        g->set_chains(on & 1);
        if (on & 2) g->set_auto_halves(4);
        const int steps = g->master_steps();
        for (int st = 0; st < steps; st++) g->record_master_movement(kMasterFilter, st, st % 16 * 5 - 60);   // (up by 5 a step, back by 75)
        play(*g, 40, [](size_t) {});                    // (the jobs counted from a little over 0)
        enaga::clock::set_tempo(120.0f);
        enaga::clock::start();
        std::vector<float> seen;
        play(*g, 2200 * 128 / kJobFrames, [&](size_t j) { if (j > 20) seen.push_back(g->filter_played()); });
        float most = 0.0f, low = 99.0f, high = -99.0f;
        int jumps = 0;
        for (size_t i = 1; i < seen.size(); i++) {
            const float by = std::fabs(seen[i] - seen[i - 1]);
            if (by > 32.0f) jumps++; else most = by > most ? by : most;
            low = seen[i] < low ? seen[i] : low, high = seen[i] > high ? seen[i] : high;
        }
        std::printf("  FILTRE's sweep: %.2f a job at most, %d jumps, %.0f to %.0f\n", double(most), jumps, double(low), double(high));
        t.below("FILTRE's automation glides from step to step", double(most), 0.5 * kJobFrames / 128);
        t.check("its real jumps stay jumps", jumps == 2 && low == -60.0f && high == 15.0f);
    }
    enaga::clock::stop();
    // MIDI OUT: a track ahead sends each note in the same job as when it is open.
    std::vector<size_t> sent[2];
    for (int ahead = 0; ahead < 2; ahead++) {
        enaga::clock::stop();
        Groove g;
        song(g, 1u << kPiano, false);
        g.set_strip(kPiano, Groove::kMidiOut, 1);
        g.set_chains(true);
        g.set_live_track(ahead ? int(kDrums) : int(kPiano));
        enaga::clock::start();
        size_t was = midi_sent().size();
        play(g, 750, [&](size_t j) {
            for (; was < midi_sent().size(); was++) if ((midi_sent()[was][0] & 0xf0) == 0x90) sent[ahead].push_back(j);
        });
    }
    t.check("MIDI OUT: as many notes, in the same jobs, ahead or open", sent[0].size() > 5 && sent[0] == sent[1]);
    // A track muted, or in the shadow of a solo: what its steps play on MIDI OUT ends at once, echoes and arpeggio too; a pad held goes on.
    for (int how = 0; how < 4; how++) {                // 0 muted, 1 another in solo, 2 with ECHO MIDI, 3 an arpeggio
        enaga::clock::stop();
        Groove g;
        song(g, 1u << kPiano, false);
        g.set_strip(kPiano, Groove::kMidiOut, 1);
        for (int s = 0; s < 16; s++) for (int row : {0, 2}) if (g.step(kPiano, row, s)) g.record_movement(kPiano, row, kLength, s, 32);   // (long notes: still going when it is cut)
        if (how == 2) g.set_strip(kPiano, Groove::kEchoRepeats, 100), g.set_strip(kPiano, Groove::kEchoSteps, 8);
        if (how == 3) g.set_param(kPiano, 0, kFx2, 1);
        g.set_chains(true);
        g.set_live_track(kDrums);
        size_t was = midi_sent().size();
        int going[128] = {}, on = 0, most = 0, late = 0;
        bool cut = false;
        const auto read = [&](size_t) {
            for (; was < midi_sent().size(); was++) {
                const auto &m = midi_sent()[was];
                const bool down = (m[0] & 0xf0) == 0x90 && m[2] > 0;
                if (!down && (m[0] & 0xf0) != 0x80 && (m[0] & 0xf0) != 0x90) continue;
                if (down) late += cut, going[m[1]]++, on++;
                else if (going[m[1]] > 0) on -= going[m[1]], going[m[1]] = 0;
            }
            most = on > most ? on : most;
        };
        enaga::clock::start();
        play(g, 300, read);
        const int before = on;
        if (how == 1) g.turn_solo(kDrums); else g.set_muted(kPiano, true);
        cut = true;
        play(g, 2, read);
        const int after = on;
        play(g, 400, read);
        t.check(how == 0 ? "MIDI OUT, muted: the notes going on end at once" : how == 1 ? "MIDI OUT, another in solo: the same"
                : how == 2 ? "MIDI OUT, muted with ECHO MIDI: the same, no repeat after" : "MIDI OUT, muted with an arpeggio: the same", most > 0 && after == 0 && on == 0 && late == 0);
        if (how == 0) t.check("(some were going on)", before > 0);
        if (how == 0) {
            cut = false;
            g.hit(kPiano, 3, 100);
            play(g, 200, read);
            t.check("MIDI OUT, muted: a pad held sounds and goes on", on == 1);
        }
    }
    return t.finish();
}
