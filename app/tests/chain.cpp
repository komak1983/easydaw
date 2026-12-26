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
    p.tempo = c.held(chain::kTempo, place);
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
    c.autos[kTempo][0][31] = 40, c.autos[kTempo][2][0] = -10;
    t.check("TEMPO stays as left", c.held(kTempo, 3) == -10 && c.held(kTempo, 2) == 40);
    c.put_in(2);
    t.check("room for one: the others go one further, automations too", !c.places[2].slot && c.places[3].slot == 5 && c.autos[kTempo][3][0] == -10 && !c.any_auto(2));
    c.take_out(2);
    t.check("taken out: back as before", c.places[2].slot == 5 && c.places[3].slot == 8 && c.autos[kTempo][2][0] == -10 && !c.any_auto(3));
    c.places[5].slot = 200, c.places[5].times = 0, c.places[5].pass = 9, c.autos[kTempo][1][1] = 120;
    c.mend();
    t.check("a bad file is brought back in range", !c.places[5].slot && c.places[5].times == 1 && c.places[5].pass == kTail && !c.has_auto(kTempo, 1));

    const uint32_t bar = 384, all = 8 * bar;
    c.clear();
    c.places[0].slot = 1, c.places[1].slot = 2;
    c.places[0].cut_out = 2, c.places[1].cut_in = 4, c.places[0].vol_out = 0, c.places[1].vol_in = 50, c.places[0].length = 2, c.places[1].enter_over = 2;   // over 2 bars
    c.places[1].mutes = 64;
    const Playing one = playing(c, 0, -1, all), two = playing(c, 1, 0, all);
    t.check("before the exit: nothing", over_at(one, all - 2 * bar - 1).mutes == 0 && over_at(one, 0).gain == 1.0f);
    t.check("over it: its tracks cut, the volume down to what was asked", over_at(one, all - 2 * bar + 1).mutes == 2 && std::fabs(over_at(one, all - bar).gain - 0.5f) < 0.01f && over_at(one, all - 1).gain < 0.01f);
    t.check("the entry: its own cuts, the volume up from there", over_at(two, 0).mutes == (4 | 64) && std::fabs(over_at(two, 0).gain - 0.5f) < 0.01f && over_at(two, 2 * bar).gain == 1.0f && over_at(two, 2 * bar).mutes == 64);
    c.places[1].vol_in = 100, c.places[1].enter = kEnterFilter, c.places[1].enter_over = kWhole;
    t.check("an entry over the whole place: opens to its very end", over_at(two, 0).shut == 1.0f && std::fabs(over_at(two, all / 2).shut - 0.5f) < 0.01f && over_at(two, all - 1).shut < 0.01f && over_at(two, 0).gain == 1.0f);
    c.places[0].pass = chain::kFilter, c.places[0].vol_out = 100;
    t.check("FILTRE shuts to the end, and is silent there", over_at(one, 0).shut == 0.0f && over_at(one, all - bar).shut > 0.45f && over_at(one, all - bar).gain == 1.0f && over_at(one, all - 1).shut > 0.99f && over_at(one, all - 1).gain < 0.02f);
    c.places[0].pass = kDub;
    t.check("DUB is thrown at the end only", over_at(one, 0).dub == -1 && over_at(one, all - 1).dub > 0);
    c.places[0].length = 4;
    t.check("8 bars, never more than the place", over_of(4, all, bar) == all && over_of(4, 2 * all, bar) == all && over_of(kWhole, 5 * all, bar) == 5 * all && over_of(0, all, bar) == bar / 2);
    c.places[0].length = 2;
    c.tracks.cut(3, true, 0, bar), c.tracks.cut(3, false, 0, 3 * bar), c.tracks.cut(6, false, 1, 0);
    t.check("cut and given back while REC: from there on", over_at(one, bar - 1).mutes == 0 && over_at(one, bar).mutes == 8 && over_at(one, 2 * bar).mutes == 8 && over_at(one, 3 * bar).mutes == 0);
    t.check("given back: over what the place cuts", !(over_at(two, 2 * bar).mutes & 64));
    Playing held = one;
    held.hold = true;
    t.check("held (gone down into): nothing of the song's, round and round", over_at(held, all - 1).gain == 1.0f && over_at(held, bar).mutes == 0 && place_in(held, all + 5) == 5);
    Playing last = one;
    last.last = true;
    t.check("the last one, over: silent", over_at(last, all).mutes == 127);
    c.autos[kTempo][0][0] = 20;
    t.check("TEMPO: what it adds, kept by the next", tempo_at(one, 10) == 20.0f && tempo_at(playing(c, 1, 0, all), 10) == 20.0f && tempo_at(held, 10) == 0.0f);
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
    {   // a track's cuts: what is to come gone, what was before stays; and where the LOOP card goes
        auto k = std::make_unique<chain::Tracks>();
        k->cut(1, true, 3, 0), k->cut(1, false, 3, 600), k->cut(1, true, 3, 1200), k->cut(2, true, 3, 1200), k->cut(1, true, 4, 1200);
        uint8_t off, on;
        k->cuts_at(3, 5000, &off, &on);
        t.check("cuts: the last one of each", off == 6 && on == 0);
        const int said = k->take_cuts(3, 1, 1, 100), none = k->take_cuts(3, 1, 1, 100);
        k->cuts_at(3, 600, &off, &on);
        t.check("cuts: one track's, taken as they pass", said == 0 && none == -1 && k->cut_count == 4 && off == 2 && on == 0 && k->has_cuts(4, 2));
        auto s = std::make_unique<chain::Chain>();
        t.check("the end: none in an empty song", !s->is_end(0) && !s->is_end(1));
        s->places[0].slot = s->places[1].slot = s->places[4].slot = 1;
        t.check("the end: right after the last one", s->is_end(5) && !s->is_end(2) && !s->is_end(6) && !s->is_end(4));
        t.check("round: from the last one to the first", s->next(4, true) == 0 && s->next(4, false) == -1);
        s->places[1].slot = s->places[4].slot = 0;
        t.check("round: one alone", s->next(0, true) == 0 && s->is_end(1));
    }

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
// The song's lines: a difference over the morceau's setting, which is as it was once the line has gone.
void lines(Checks &t) {
    using chain::Aim;
    auto c = std::make_unique<chain::Chain>();
    c->places[0].slot = c->places[1].slot = c->places[2].slot = 1;
    const auto aim = [](int kind, int what, int low = 0, int high = 127, int how = 0) { Aim a; a.kind = uint8_t(kind), a.what = uint8_t(what), a.low = int8_t(low), a.high = int8_t(high), a.how = uint8_t(how); return a; };
    const auto line = [&](int l, int place, const Aim &a, int from, int to) {
        chain::Line *const n = c->tracks.take(l, place, a);
        for (int k = 0; k < chain::kLinePoints; k++) n->points[k] = int8_t(k < chain::kLinePoints / 2 ? from : to);
    };
    const int bass = kBass * chain::kKnobs, drums = kDrums * chain::kKnobs, key = kVoice2 * chain::kKnobs, pad = kPad * chain::kKnobs, global = chain::kGlobal * chain::kKnobs;
    line(bass, 1, aim(Groove::kKnobParam, kFilter), 20, 60);
    line(bass + 1, 1, aim(Groove::kKnobMix, kMixPan, -64, 64), 50, 50);
    line(bass + chain::kLoud, 1, aim(Groove::kKnobMix, kMixVolume, -100, 100, Aim::kPercent), -50, -50);
    line(drums, 1, aim(Groove::kKnobStrip, Groove::kFreq), -33, -33);
    line(drums + 1, 1, aim(Groove::kKnobParam, kDrumLow, -64, 64), -5, -5);
    line(key, 1, aim(Groove::kKnobVoice, 0), 9, 9);
    line(pad, 1, aim(Groove::kKnobSynth, 1), 11, 11);
    line(pad + 1, 1, aim(Groove::kKnobStrip, Groove::kLofi, 0, 127, Aim::kFixed), 44, 44);
    line(global + 1, 1, aim(Groove::kKnobMaster, kMasterDub), 30, 30);
    t.check("lines: there", c->any_auto(1) && !c->any_auto(0) && c->tracks.count == 9);
    line(bass + 2, 1, aim(Groove::kKnobMix, kMixPan, -64, 64), 60, 60);
    t.check("lines: one a setting, the last", !c->tracks.line(bass + 1, 1) && c->tracks.line(bass + 2, 1) && c->tracks.count == 9);
    c->tracks.cut(2, true, 1, 60);
    c->put_in(1);
    t.check("lines: they go with their place", !c->tracks.any(1) && c->tracks.used[2] && c->tracks.has_cuts(2) && c->tracks.line(bass, 2)->points[127] == 60);
    c->take_out(1);
    t.check("lines: and back", c->tracks.used[1] && c->tracks.has_cuts(1) && !c->tracks.any(2) && c->tracks.count == 9);
    c->places[1].pass = chain::kDub, c->places[1].times = 3;
    c->copy(1, 2);
    t.check("copied: its morceau and FOIS alone", c->places[2].slot == c->places[1].slot && c->places[2].times == 3 && c->places[2].pass == chain::kTail && !c->tracks.any(2) && c->tracks.any(1));
    {   // full: no more, nothing lost; emptied one by one
        auto many = std::make_unique<chain::Tracks>();
        int made = 0;
        for (int p = 0; p < chain::kPlaces; p++) for (int l = 0; l < chain::kTrackLanes; l++) if (chain::Line *n = many->take(l, p, aim(1, l))) n->points[0] = int8_t(p), made++;
        bool right = made == chain::kLines;
        for (int p = 0; p < chain::kPlaces; p += 2) many->clear(p);
        for (int p = 0; p < chain::kPlaces; p++) for (int l = 0; l < chain::kTrackLanes; l++) if (const chain::Line *n = many->line(l, p)) right = right && n->place == p && n->lane == l && n->points[0] == p && p % 2;
        many->look();
        t.check("lines: as many as there is room for, each found again", right && many->count > 0 && many->count < chain::kLines && !many->line(0, 0) && many->line(0, 1));
    }

    enaga::clock::stop();
    auto g = std::make_unique<Groove>();
    g->init();
    for (int k = 0; k < kTrackCount; k++) g->clear_track(k);
    g->set_step(kBass, 0, 0, true);
    g->set_param(kBass, 0, kFilter, 77);
    g->set_mix(kBass, kMixPan, -20);
    g->set_strip(kDrums, Groove::kFreq, 99);
    for (int s = 0; s < 16; s++) g->record_strip(kDrums, Groove::kFreq, s, s < 8 ? 100 : 90);
    g->set_synth(kPad, 0, 1, 66);
    const int attack = g->sound(kVoice2, 0), lofi = g->strip_get(kPad, Groove::kLofi);
    enaga::clock::set_tempo(120.0f);
    enaga::clock::start();
    int step = 0;
    bool follows = true;
    const auto run = [&](int jobs, const chain::Tracks *lines, float along, const chain::Live *live = nullptr) {
        for (int i = 0; i < jobs; i++) {
            enaga::clock::Tick ticks[32];
            uint32_t count = 0;
            for (uint32_t at = 0; at < kJobFrames; at += kHalfFrames) count += enaga::clock::ticks(ticks + count, 16);
            float l[kJobFrames] = {}, r[kJobFrames] = {};
            g->song_lines(lines, 1, along, live);
            g->render(ticks, count, l, r, kJobFrames);
            step = g->master_playhead();
            if (step >= 0 && lines) follows = follows && g->strip_at(kDrums, Groove::kFreq, step) == (step % 16 < 8 ? 100 : 90) - 33;
        }
    };
    const auto own = [&] { return g->master_playhead() % 16 < 8 ? 100 : 90; };
    const auto as_made = [&] {
        return g->step_value(kBass, 0, kFilter, 0) == 77 && g->mix_now(kBass, kMixPan) == -20 && g->strip_now(kDrums, Groove::kFreq) == own() && g->strip_now(kPad, Groove::kLofi) == lofi &&
               g->kit_now(kDrumLow) == 0 && g->voice_son(kVoice2, 0) == attack && g->synth_now(kPad, 0, 1) == 66 && g->master_played(kMasterDub) == 0;
    };
    run(60, nullptr, 0.0f);
    t.check("lines: none, as made", as_made());
    run(200, &c->tracks, 0.1f);
    t.check("lines: over the settings", g->step_value(kBass, 0, kFilter, 0) == 97 && g->step_value(kBass, 0, kFilter, 0) == 97 && g->mix_now(kBass, kMixPan) == 40 && g->strip_now(kDrums, Groove::kFreq) == own() - 33 &&
                                            g->kit_now(kDrumLow) == -5 && g->voice_son(kVoice2, 0) == attack + 9 && g->synth_now(kPad, 0, 1) == 77 && g->master_played(kMasterDub) == 30);
    t.check("lines: over the morceau's automation, step after step", follows);
    t.check("lines: a fixed one in place of it", g->strip_now(kPad, Groove::kLofi) == 44);
    t.check("lines: what is set stays", g->param(kBass, 0, kFilter) == 77 && g->mix(kBass, kMixPan) == -20 && g->strip_get(kDrums, Groove::kFreq) == 99);
    t.check("lines: on any step", g->synth_at(kPad, 0, 1, 5) == 77 && g->strip_at(kDrums, Groove::kFreq, 9) == 57 && g->strip_at(kDrums, Groove::kFreq, 2) == 67);
    g->set_master(kMasterDub, 120);                    // DUB: a line from before its bar stops at the half, as it did; one made now goes on to the bar
    run(3, &c->tracks, 0.1f);
    const int before = g->master_played(kMasterDub);
    c->tracks.line(global + 1, 1)->aim.how = Aim::kFar;
    run(3, &c->tracks, 0.1f);
    const int now = g->master_played(kMasterDub);
    for (int8_t &v : c->tracks.line(global + 1, 1)->points) v = 127;
    run(3, &c->tracks, 0.1f);
    const int end = g->master_played(kMasterDub);
    g->set_master(kMasterDub, 0);
    run(3, &c->tracks, 0.1f);
    t.check("lines: DUB up to a bar", before == 127 && now == 158 && end == Dub::kMost && g->master_played(kMasterDub) == Dub::kMost && g->master(kMasterDub) == 0);
    c->tracks.line(global + 1, 1)->aim.how = 0;
    for (int8_t &v : c->tracks.line(global + 1, 1)->points) v = 30;
    run(3, &c->tracks, 0.9f);
    t.check("lines: never past the setting's end", g->step_value(kBass, 0, kFilter, 0) == 100);
    chain::Live live;
    live.on = uint64_t(1) << bass | uint64_t(1) << (pad + 2), live.value[bass] = -7, live.aim[bass] = aim(Groove::kKnobParam, kFilter), live.value[pad + 2] = 5, live.aim[pad + 2] = aim(Groove::kKnobParam, kEcho);
    const int echo = g->param(kPad, 0, kEcho);
    run(3, &c->tracks, 0.9f, &live);
    t.check("lines: the hand in place of the line, and where there is none", g->step_value(kBass, 0, kFilter, 0) == 70 && g->step_value(kPad, 0, kEcho, 0) == echo + 5);
    run(3, nullptr, 0.0f);
    t.check("lines: gone, as made", as_made() && g->step_value(kPad, 0, kEcho, 0) == echo);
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
