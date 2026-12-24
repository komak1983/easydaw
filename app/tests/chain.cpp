// Mode song: the song of songs (what it keeps, what it does at each moment) and the change from a groove to the other, on a PC:
// python3 -B <sdk>/tools/host_test.py app chain
#include <enaga/testing.hpp>

#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include "../decks.hpp"

using namespace enaga::testing;
using namespace easydaw;

namespace {
chain::Playing playing(const chain::Chain &c, int place, int prev, uint32_t ticks) {
    chain::Playing p;
    p.chain = &c, p.place = place, p.prev = prev, p.ticks = ticks;
    p.volume = c.held(chain::kVolume, place), p.tempo = c.held(chain::kTempo, place);
    return p;
}
void logic(Checks &t) {
    using namespace chain;
    auto kept = std::make_unique<Chain>();
    Chain &c = *kept;
    t.check("empty: nothing to play", c.empty() && c.next(-1, false) < 0 && c.next(3, true) < 0);
    c.places[0].slot = 4, c.places[2].slot = 5, c.places[3].slot = 8;
    t.check("the empty places are left out", c.next(-1, false) == 0 && c.next(0, false) == 2 && c.next(3, false) < 0 && c.next(3, true) == 0);
    t.check("and going back", c.before(2, false) == 0 && c.before(0, false) < 0 && c.before(0, true) == 3);
    c.autos[kVolume][0][31] = 40, c.autos[kTempo][2][0] = -10, c.autos[kFilterLane][2][16] = -64;
    t.check("VOLUME and TEMPO stay as left", c.held(kVolume, 3) == 40 && c.held(kTempo, 3) == -10 && c.held(kTempo, 2) == 0);
    c.put_in(2);
    t.check("room for one: the others go one further, automations too", !c.places[2].slot && c.places[3].slot == 5 && c.autos[kTempo][3][0] == -10 && !c.any_auto(2));
    c.take_out(2);
    t.check("taken out: back as before", c.places[2].slot == 5 && c.places[3].slot == 8 && c.autos[kTempo][2][0] == -10 && !c.any_auto(3));
    c.places[5].slot = 200, c.places[5].times = 0, c.places[5].pass = 9, c.autos[kVolume][1][1] = 120;
    c.mend();
    t.check("a bad file is brought back in range", !c.places[5].slot && c.places[5].times == 1 && c.places[5].pass == kTail && !c.has_auto(kVolume, 1));

    const uint32_t bar = 384, all = 8 * bar;
    c.clear();
    c.places[0].slot = 1, c.places[1].slot = 2;
    c.places[0].cut_out = 2, c.places[0].cut_in = 4, c.places[0].vol_out = 0, c.places[0].vol_in = 50, c.places[0].length = 2;   // over 2 bars
    c.places[1].mutes = 64;
    const Playing one = playing(c, 0, -1, all), two = playing(c, 1, 0, all);
    t.check("before the passage: nothing", over_at(one, all - 2 * bar - 1).mutes == 0 && over_at(one, 0).gain == 1.0f);
    t.check("over it: its tracks cut, the volume down to what was asked", over_at(one, all - 2 * bar + 1).mutes == 2 && std::fabs(over_at(one, all - bar).gain - 0.5f) < 0.01f && over_at(one, all - 1).gain < 0.01f);
    t.check("the next one's start: its own cuts, the volume up from there", over_at(two, 0).mutes == (4 | 64) && std::fabs(over_at(two, 0).gain - 0.5f) < 0.01f && over_at(two, 2 * bar).gain == 1.0f && over_at(two, 2 * bar).mutes == 64);
    c.places[0].pass = chain::kFilter;
    t.check("FILTRE shuts to the end", over_at(one, 0).shut == 0.0f && over_at(one, all - bar).shut > 0.45f && over_at(one, all - 1).shut > 0.99f);
    c.places[0].pass = kDub;
    t.check("DUB is thrown at the end only", over_at(one, 0).dub == -1 && over_at(one, all - 1).dub > 0);
    Playing held = one;
    held.hold = true;
    t.check("held (being edited): no passage, round and round", over_at(held, all - 1).gain == 1.0f && over_at(held, all - 1).mutes == 0 && place_in(held, all + 5) == 5);
    Playing last = one;
    last.last = true;
    t.check("the last one, over: silent", over_at(last, all).mutes == 127);
    c.autos[kVolume][0][0] = 100, c.autos[kVolume][0][1] = 0;
    t.check("two points side by side: a line", std::fabs(over_at(one, all / 64).gain - 0.5f) < 0.02f && over_at(one, all / 16).gain == 0.0f);
    c.autos[kTempo][0][0] = 20;
    t.check("TEMPO: what it adds, kept by the next", tempo_at(one, 10) == 20.0f && tempo_at(playing(c, 1, 0, all), 10) == 20.0f);
}

// Two grooves, a kick on the beats in one, a bass on 8ths in the other, changing after a bar.
struct Heard { std::vector<float> mono; size_t change = 0; int left_on = 0; };
Heard change(float a, float b, bool clean, bool tail) {
    enaga::clock::stop();
    auto d = std::make_unique<Decks>();
    for (Groove &g : d->groove) { g.init(); for (int t = 0; t < kTrackCount; t++) g.clear_track(t); g.set_chains(true); }
    for (int s = 0; s < 16; s += 4) d->groove[0].set_step(kDrums, 0, s, true), d->groove[1].set_step(kDrums, 0, s, true);
    if (tail) for (int s = 0; s < 16; s += 2) d->groove[0].set_step(kPad, 0, s, true), d->groove[0].set_param(kPad, 0, kReverb, 127), d->groove[0].set_param(kPad, 0, kEcho, 127);
    enaga::clock::set_tempo(a);
    d->begin_with(chain::Playing(), 0);
    d->arm(384, clean, a, b, chain::Playing(), 0);
    enaga::clock::start();
    Heard h;
    auto job = std::make_unique<AheadJob>();
    for (int i = 0; i < int(48000 * 6 / kJobFrames); i++) {
        job->tick_count = 0, job->skipped = false;
        job->clock = enaga::clock::state();
        for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) {
            const uint32_t more = enaga::clock::ticks(job->ticks + job->tick_count, 16);
            for (uint32_t k = 0; k < more; k++) job->ticks[job->tick_count + k].frame += at;
            job->tick_count += more;
        }
        float l[kJobFrames] = {}, r[kJobFrames] = {};
        const int was = d->on_air();
        for (int p = 0; p < kJobParts; p++) d->render_part(p, *job, l, r);
        if (d->on_air() != was) h.change = h.mono.size();
        if (const float tempo = d->take_tempo(); tempo > 0.0f) enaga::clock::set_tempo(tempo);
        d->rinse_some();
        h.left_on += d->leaving();
        for (float x : l) h.mono.push_back(x);
    }
    enaga::clock::stop();
    return h;
}
// Where a kick begins: the first one's own shape, looked for in what is heard.
size_t onset(const std::vector<float> &x, size_t first, size_t from, size_t to) {
    size_t best = 0;
    float most = -1e9f;
    for (size_t i = from; i < to && i + 3000 < x.size(); i += 8) {
        float same = 0.0f;
        for (size_t k = 0; k < 3000; k += 4) same += x[i + k] * x[first + k];
        if (same > most) most = same, best = i;
    }
    return best;
}
void decks(Checks &t) {
    for (const auto &[a, b] : {std::pair{120.0f, 120.0f}, std::pair{100.0f, 140.0f}, std::pair{174.0f, 84.0f}, std::pair{90.0f, 91.0f}}) {
        const Heard h = change(a, b, true, false);
        const double bar = 4 * 60.0 / double(a) * 48000.0, beat = 60.0 / double(b) * 48000.0;
        size_t first = 0;                              // (what a kick takes to be heard)
        while (std::fabs(h.mono[first]) < 0.02f) first++;
        for (int k = 0; k < 4; k++) {                  // the next song's kicks, each at its own tempo from the bar on
            const double want = bar + k * beat + double(first);
            const size_t at = onset(h.mono, first, size_t(want - 2500.0), size_t(want + 4000.0));
            if (std::fabs(double(at) - want) > beat / 96.0 + kJobFrames) std::printf("%.0f to %.0f, beat %d: %.1f ms off\n", double(a), double(b), k + 1, (double(at) - want) / 48.0);
            t.check("the next song starts on the bar, at its own tempo (a tick)", std::fabs(double(at) - want) <= beat / 96.0 + kJobFrames);
        }
        t.check("it changed once, the other one gone", h.change > 0 && h.left_on > 0 && h.left_on < 400);
    }
    const Heard tail = change(120.0f, 120.0f, false, true), clean = change(120.0f, 120.0f, true, true);
    t.check("QUEUE: what left rings on", tail.left_on > 200);
    t.check("NET: gone in 30 ms", clean.left_on <= 32);
    for (const Heard *h : {&tail, &clean}) {           // no step in the sound around the change (the kick itself apart)
        float most = 0.0f, usual = 0.0f;
        for (size_t i = 2; i + 1 < h->mono.size(); i++) {
            const float bend = std::fabs(h->mono[i + 1] - 2.0f * h->mono[i] + h->mono[i - 1]);
            if (i > h->change && i < h->change + 4800) most = bend > most ? bend : most;
            else if (i < h->change) usual = bend > usual ? bend : usual;
        }
        if (most > usual * 1.2f) std::printf("bend %.4f, usual %.4f\n", double(most), double(usual));
        t.check("no click at the change", most <= usual * 1.2f);
    }
}
// A song that left with its echoes and notes going, rinsed, then heard again with nothing to play: silent.
void rinsed(Checks &t) {
    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    for (int k = 0; k < kTrackCount; k++) g->clear_track(k);
    for (int s = 0; s < 16; s += 2) g->set_step(kPad, 0, s, true), g->set_step(kPiano, 2, s, true), g->set_step(kDrums, 1, s, true), g->set_step(kBass, 0, s, true);
    for (int k : {int(kPad), int(kPiano), int(kBass)}) g->set_param(k, 0, kReverb, 127), g->set_param(k, 0, kEcho, 127);
    enaga::clock::set_tempo(120.0f);
    enaga::clock::start();
    float before = 0.0f, after = 0.0f;
    const auto run = [&](int jobs, float *most) {
        for (int i = 0; i < jobs; i++) {
            enaga::clock::Tick ticks[32];
            uint32_t count = 0;
            for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) count += enaga::clock::ticks(ticks + count, 16);
            float l[kJobFrames] = {}, r[kJobFrames] = {};
            g->render(ticks, count, l, r, kJobFrames);
            for (float x : l) *most = std::fabs(x) > *most ? std::fabs(x) : *most;
        }
    };
    run(700, &before);
    enaga::clock::stop();
    int steps = 0;
    while (g->rinse(steps)) steps++;
    run(300, &after);
    if (after > 1e-4f) std::printf("before %.4f, after %.6f\n", double(before), double(after));
    t.check("rinsed: nothing comes back", before > 0.05f && after <= 1e-4f);
}
// The tracks' own lines (two levels): the song's value over the morceau's setting, which is as it was once the line has gone.
void lines(Checks &t) {
    auto c = std::make_unique<chain::Chain>();
    c->places[0].slot = c->places[1].slot = c->places[2].slot = chain::kOwn + 1;
    const auto aim = [](int kind, int what) { chain::Aim a; a.kind = uint8_t(kind), a.what = uint8_t(what); return a; };
    const auto line = [&](int l, int place, const chain::Aim &a, int from, int to) {
        c->tracks.take(l, place, a);
        c->tracks.points[l][place][0] = int8_t(from), c->tracks.points[l][place][1] = int8_t(to);
        c->tracks.look(place);
    };
    const int bass = kBass * chain::kKnobs, drums = kDrums * chain::kKnobs, key = kVoice2 * chain::kKnobs, pad = kPad * chain::kKnobs;
    line(bass, 1, aim(Groove::kKnobParam, kFilter), 20, 40);
    line(bass + 1, 1, aim(Groove::kKnobMix, kMixVolume), 50, 50);
    line(drums, 1, aim(Groove::kKnobStrip, Groove::kFreq), 33, 33);
    line(drums + 1, 1, aim(Groove::kKnobParam, kDrumLow), -5, -5);
    line(key, 1, aim(Groove::kKnobVoice, 0), 90, 90);
    line(pad, 1, aim(Groove::kKnobSynth, 1), 11, 11);
    t.check("lines: there", c->any_auto(1) && !c->any_auto(0) && c->tracks.line_of(kBass, 1, aim(Groove::kKnobMix, kMixVolume)) == bass + 1);
    line(bass + 2, 1, aim(Groove::kKnobMix, kMixVolume), 60, 60);
    t.check("lines: one a setting, the last", !(c->tracks.used[1] >> (bass + 1) & 1u) && c->tracks.line_of(kBass, 1, aim(Groove::kKnobMix, kMixVolume)) == bass + 2);
    c->put_in(1);
    t.check("lines: they go with their place", c->tracks.used[1] == 0 && c->tracks.used[2] != 0 && c->tracks.points[bass][2][1] == 40);
    c->take_out(1);
    t.check("lines: and back", c->tracks.used[1] != 0 && c->tracks.used[2] == 0);

    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    for (int k = 0; k < kTrackCount; k++) g->clear_track(k);
    g->set_step(kBass, 0, 0, true);
    g->set_param(kBass, 0, kFilter, 77);
    g->set_mix(kBass, kMixVolume, 88);
    g->set_strip(kDrums, Groove::kFreq, 99);
    for (int s = 0; s < 16; s++) g->record_strip(kDrums, Groove::kFreq, s, 100);
    g->set_synth(kPad, 0, 1, 66);
    const int attack = g->sound(kVoice2, 0);
    enaga::clock::set_tempo(120.0f);
    enaga::clock::start();
    const auto run = [&](int jobs, const chain::Tracks *lines, float along) {
        for (int i = 0; i < jobs; i++) {
            enaga::clock::Tick ticks[32];
            uint32_t count = 0;
            for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) count += enaga::clock::ticks(ticks + count, 16);
            float l[kJobFrames] = {}, r[kJobFrames] = {};
            g->song_lines(lines, 1, along);
            g->render(ticks, count, l, r, kJobFrames);
        }
    };
    const auto as_made = [&] {
        return g->song_param(kBass, kFilter) == kNoMovement && g->mix_now(kBass, kMixVolume) == 88 && g->strip_now(kDrums, Groove::kFreq) == 100 &&
               g->kit_now(kDrumLow) == 0 && g->voice_son(kVoice2, 0) == attack && g->synth_now(kPad, 0, 1) == 66;
    };
    run(60, nullptr, 0.0f);
    t.check("lines: none, as made", as_made());
    run(200, &c->tracks, 0.5f / float(chain::kPoints));
    t.check("lines: over the settings", g->song_param(kBass, kFilter) == 30 && g->step_value(kBass, 0, kFilter, 0) == 30 && g->mix_now(kBass, kMixVolume) == 60 && g->strip_now(kDrums, Groove::kFreq) == 33 &&
                                            g->kit_now(kDrumLow) == -5 && g->voice_son(kVoice2, 0) == 90 && g->synth_now(kPad, 0, 1) == 11);
    t.check("lines: what is set stays", g->param(kBass, 0, kFilter) == 77 && g->mix(kBass, kMixVolume) == 88 && g->strip_get(kDrums, Groove::kFreq) == 99);
    t.check("lines: on any step", g->synth_at(kPad, 0, 1, 5) == 11 && g->strip_at(kDrums, Groove::kFreq, 9) == 33);
    g->drop_line(drums);
    t.check("lines: one dropped, at once", g->strip_now(kDrums, Groove::kFreq) == 100);
    run(3, nullptr, 0.0f);
    t.check("lines: gone, as made", as_made());
    run(60, nullptr, 0.0f);
    t.check("lines: gone, still as made", as_made());
    enaga::clock::stop();
}
}  // namespace

int main() {
    Checks t;
    logic(t);
    lines(t);
    decks(t);
    rinsed(t);
    return t.finish();
}
