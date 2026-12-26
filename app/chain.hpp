// EasyDAW, mode song: the songs ("songs" of songs) as they are kept and what they do to the sound at each moment. A song is up to 64
// places, each a morceau (a slot of F4), played some times, with what of it is cut there, and how it passes to the next. No Enaga here: host test `chain`.
//
// There are 16, then MODE SIMPLE's 4. A place never plays one of F4's morceaux itself: it plays a copy, the song's own, up to 64 of them (simon: the
// same morceau at four places, four copies to vary). Places not yet set apart share one: the first change made at one of them gives it its own (chain.inc, split).
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace easydaw {
namespace chain {

constexpr int kPlaces = 64, kPage = 16, kPoints = 32, kTimesMost = 16, kCopies = 64;
enum Pass : uint8_t { kNet, kTail, kFilter, kDub, kFade, kPasses };          // how a place ends (SORTIE)
enum Enter : uint8_t { kEnterNet, kEnterFilter, kEnterFade, kEnters };       // how it begins (ENTREE): the filter opens, the volume comes up
enum Lane : int { kTempo, kLanes };                    // the song's own, in SONG.BIN (the rest: Tracks' lines)
constexpr int8_t kNone = -128;                         // no automation at that point
constexpr int kLaneMin[kLanes] = {-60}, kLaneMax[kLanes] = {60}, kLaneRest[kLanes] = {0};
constexpr int kLengths = 6, kWhole = kLengths - 1;     // LONGUEUR of an entry or an exit: half a bar, 1, 2, 4, 8, the whole place (its FOIS rounds included)
constexpr uint32_t over_of(int length, uint32_t ticks, uint32_t bar) {   // in ticks, never more than the place
    const uint32_t over = length >= kWhole ? ticks : (1u << length) * bar / 2;
    return over > ticks ? ticks : over;
}

struct Place {
    uint8_t slot = 0;                                  // the copy it plays, from 1; 0: nothing there
    uint8_t times = 1;
    uint8_t pass : 4 = kTail, enter : 4 = kEnterNet;   // how it ends, how it begins
    uint8_t length : 4 = 1, enter_over : 4 = 1;        // over how long, each
    uint8_t vol_out = 100, vol_in = 100;               // the volume it goes down to; the one it starts from
    uint8_t cut_out = 0, cut_in = 0;                   // (a bit a track) silent over its exit, over its entry
    uint8_t mutes = 0, blocks = 0;                     // cut here (a bit a track, a block): the morceau itself is not touched
};
static_assert(sizeof(Place) == 10);
// What the song does to the settings of the morceaux (simon, 25 Dec): never a value, a difference. The morceau's own setting, its
// automation too, lives on under it; 0, the middle: the morceau as it is. Over each place, the A-D and the VALUE (the volume, a percentage) of each of the
// 7 tracks and of GLOBAL. What a knob is assigned to belongs to the morceau playing there, so each line says what it moves (Aim,
// as Groove::aim_knob names a setting; target: as the app does). A place's lines are its own: the same morceau elsewhere has others.
constexpr int kTracks = 7, kGlobal = 7, kOwners = 8, kKnobs = 5, kLoud = 4, kTrackLanes = kOwners * kKnobs;
constexpr int kLinePoints = 128, kLines = 512, kCuts = 512;
constexpr uint32_t kCutTicks = 6;                      // (a cut's place in its place, in 64ths: 16 rounds of 16 bars fit)
struct Aim {
    enum : uint8_t { kNegated = 1, kFolded = 2, kStairs = 4,   // shown the other way round (its sign, or 127 less); no glide between two points
                     kFixed = 8, kPercent = 16,        // a value in place of the morceau's (a choice); a percentage, 0 is 100 %
                     kFar = 32 };                      // DUB up to a bar: 127 is its whole way (one kept without it: a half at most, as made)
    uint8_t kind = 0, what = 0;                        // (kind 0: nothing)
    int8_t target = -1;
    uint8_t how = 0;
    int8_t low = 0, high = 127;                        // as shown
    uint8_t spare[2] = {};
    bool same(const Aim &o) const { return kind == o.kind && what == o.what; }
    bool fixed() const { return how & kFixed; }
    static constexpr int kFarMost = 159;               // (Dub::kMost)
    int by(int v) const { return how & kFar ? (v * kFarMost + (v < 0 ? -63 : 63)) / 127 : v; }   // what a point adds
};
struct Line {
    uint8_t place = 0, lane = 0;
    Aim aim;
    int8_t points[kLinePoints];
};
// A track cut or given back while REC was on: from there to the end of the place, or to the next one of that track.
struct Cut {
    uint8_t place = 0, what = 0;                       // (the track; 128: cut)
    uint16_t at = 0;
};
// What the hand does over the song without REC: heard, not kept. The settings go as another morceau begins; a track cut stays cut (simon, 26 Dec:
// what the hand did comes first), until it is given back (Decks).
struct Live {
    uint64_t on = 0;                                   // (a bit a lane)
    uint8_t cut = 0, given = 0;                        // (a bit a track)
    int8_t value[kTrackLanes] = {};
    Aim aim[kTrackLanes];
};
struct Tracks {
    static constexpr uint32_t kMagic = 0x33545341u;    // "AST3"
    uint32_t magic = kMagic;
    uint16_t count = 0, cut_count = 0;
    Cut cuts[kCuts];
    Line lines[kLines];
    // (up to there the file, no further than its last line: file_bytes; the rest is found again: look)
    uint64_t used[kPlaces] = {};                       // (a bit a lane)
    uint16_t index[kPlaces][kTrackLanes] = {};
    uint32_t file_bytes() const { return uint32_t(offsetof(Tracks, lines)) + count * uint32_t(sizeof(Line)); }
    static constexpr uint32_t most_bytes() { return uint32_t(offsetof(Tracks, used)); }
    Tracks() = default;
    const Line *line(int lane, int place) const { return used[place] >> lane & 1u ? &lines[index[place][lane]] : nullptr; }
    Line *line(int lane, int place) { return used[place] >> lane & 1u ? &lines[index[place][lane]] : nullptr; }
    static void fence() { __asm__ __volatile__("" ::: "memory"); }   // (the sound reads them meanwhile)
    void look() {
        for (uint64_t &u : used) u = 0;
        if (count > kLines) count = 0;
        if (cut_count > kCuts) cut_count = 0;
        for (int i = 0; i < count; i++) {
            const Line &n = lines[i];
            if (n.place >= kPlaces || n.lane >= kTrackLanes || !n.aim.kind || (used[n.place] >> n.lane & 1u)) { drop(i--); continue; }
            index[n.place][n.lane] = uint16_t(i), used[n.place] |= uint64_t(1) << n.lane;
        }
        for (int i = 0; i < cut_count; i++) if (cuts[i].place >= kPlaces || (cuts[i].what & 127) >= kTracks) cuts[i--] = cuts[--cut_count];
    }
    void clear() { for (uint64_t &u : used) u = 0; fence(); count = cut_count = 0; }
    void clear(int lane, int place) {
        if (!(used[place] >> lane & 1u)) return;
        used[place] &= ~(uint64_t(1) << lane);
        fence();
        drop(index[place][lane]);
    }
    void clear(int place) {
        for (int l = 0; l < kTrackLanes; l++) clear(l, place);
        clear_cuts(place, 127);
    }
    void clear_cuts(int place, uint8_t tracks) { for (int i = 0; i < cut_count; i++) if (cuts[i].place == place && (tracks >> (cuts[i].what & 127) & 1u)) cuts[i--] = cuts[--cut_count]; }
    // One track's from `from` to `to` (in kCutTicks) into the place, taken away: the hand holds it as they pass. The last of them: 1 cut, 0 heard; -1: none.
    int take_cuts(int place, int track, int from, int to) {
        int said = -1, when = -1;
        for (int i = 0; i < cut_count; i++) {
            const Cut c = cuts[i];
            if (c.place != place || (c.what & 127) != track || c.at < from || c.at > to) continue;
            if (int(c.at) >= when) when = c.at, said = c.what >> 7;
            cuts[i--] = cuts[--cut_count];
        }
        return said;
    }
    bool has_cuts(int place, uint8_t tracks = 127) const { for (int i = 0; i < cut_count; i++) if (cuts[i].place == place && (tracks >> (cuts[i].what & 127) & 1u)) return true; return false; }
    bool any() const { return count || cut_count; }
    bool any(int place) const { return used[place] || has_cuts(place); }
    // The line of that lane there, moving `to`: another setting than before, it starts again; the same one on two of the track's knobs, the last one alone.
    // nullptr: no room left.
    Line *take(int lane, int place, const Aim &to) {
        const int first = lane / kKnobs * kKnobs;
        for (int l = first; l < first + kKnobs; l++) if (const Line *n = line(l, place); n && n->aim.same(to) != (l == lane)) clear(l, place);
        if (Line *n = line(lane, place)) { if (n->aim.fixed() != to.fixed()) clear(lane, place); else { n->aim = to; return n; } }
        if (count >= kLines) return nullptr;
        Line &n = lines[count];
        n.place = uint8_t(place), n.lane = uint8_t(lane), n.aim = to;
        for (int8_t &v : n.points) v = kNone;
        index[place][lane] = count;
        fence();
        used[place] |= uint64_t(1) << lane;
        count++;
        return &n;
    }
    bool cut(int track, bool off, int place, uint32_t ticks) {   // false: no room left
        if (cut_count >= kCuts) return false;
        cuts[cut_count] = {uint8_t(place), uint8_t(track | (off ? 128 : 0)), uint16_t(ticks / kCutTicks)};
        fence();
        cut_count++;
        return true;
    }
    // Which tracks were cut or given back last, `ticks` into the place.
    void cuts_at(int place, uint32_t ticks, uint8_t *off, uint8_t *on) const {
        *off = *on = 0;
        int32_t last[kTracks] = {-1, -1, -1, -1, -1, -1, -1};
        for (int i = 0; i < cut_count; i++) {
            const Cut &c = cuts[i];
            const int t = c.what & 127;
            if (c.place != place || c.at * kCutTicks > ticks || int32_t(c.at) < last[t]) continue;
            last[t] = c.at;
            const uint8_t bit = uint8_t(1u << t);
            if (c.what & 128) *off |= bit, *on &= uint8_t(~bit); else *on |= bit, *off &= uint8_t(~bit);
        }
    }
    void move(int from, int by) {                      // the places from there on go one further, or one nearer (over the one before: cleared first)
        for (int i = 0; i < count; i++) if (lines[i].place >= from) { if (lines[i].place + by >= kPlaces) { clear(lines[i].lane, lines[i].place); i--; } }
        for (int i = 0; i < cut_count; i++) if (cuts[i].place >= from) { if (cuts[i].place + by >= kPlaces) cuts[i--] = cuts[--cut_count]; else cuts[i].place = uint8_t(cuts[i].place + by); }
        for (int i = 0; i < count; i++) if (lines[i].place >= from) lines[i].place = uint8_t(lines[i].place + by);
        look();
    }

private:
    void drop(int i) {                                 // (its bit is off already; the last one takes its room)
        const int last = count - 1;
        if (i != last) {
            lines[i] = lines[last];
            fence();
            index[lines[i].place][lines[i].lane] = uint16_t(i);
        }
        fence();
        count = uint16_t(last);
    }
};
// One of the song's copies: what it was made from (its number in F4; 0: made here), its name and icon, its tempo and bars as last heard.
struct Copy {
    uint8_t from = 0, icon = 0, tempo = 0, rounds = 0;
    char title[8] = {};
    uint8_t there = 0, spare[3] = {};                  // (its folder is on the card)
    bool operator==(const Copy &o) const = default;
};
struct Chain {
    static constexpr uint32_t kMagic = 0x32474E53u;    // "SNG2"
    uint32_t magic = kMagic;
    uint8_t loop = 0, spare[3] = {};
    Place places[kPlaces];
    Copy copies[kCopies];
    int8_t autos[kLanes][kPlaces][kPoints];
    Tracks tracks;                                     // (a file of its own, only when there are any: up to here, SONG.BIN)
    static constexpr uint32_t bytes() { return uint32_t(offsetof(Chain, tracks)); }
    Chain() { clear(); }
    void clear() {
        magic = kMagic, loop = 0;
        for (Place &p : places) p = Place();
        for (Copy &c : copies) c = Copy();
        for (auto &lane : autos) for (auto &place : lane) for (int8_t &v : place) v = kNone;
        clear_tracks();
    }
    void clear_tracks() { tracks.magic = Tracks::kMagic, tracks.clear(); }
    bool empty() const { return count() == 0; }
    int count() const { int n = 0; for (const Place &p : places) n += p.slot != 0; return n; }
    // What a file may hold that isn't right: brought back in range.
    void mend() {
        loop = loop ? 1 : 0;
        for (Place &p : places) {
            if (p.slot > kCopies) p.slot = 0;
            p.times = p.times < 1 ? 1 : p.times > kTimesMost ? uint8_t(kTimesMost) : p.times;
            if (p.pass >= kPasses) p.pass = kTail;
            if (p.length >= kLengths) p.length = 1;
            if (p.enter >= kEnters) p.enter = kEnterNet;
            if (p.enter_over >= kLengths) p.enter_over = 1;
            if (p.vol_out > 100) p.vol_out = 100;
            if (p.vol_in > 100) p.vol_in = 100;
            p.cut_out &= 127, p.cut_in &= 127, p.mutes &= 127, p.blocks &= 15;
        }
        for (Copy &c : copies) c.title[sizeof c.title - 1] = 0;
        for (int l = 0; l < kLanes; l++)
            for (auto &place : autos[l]) for (int8_t &v : place) if (v != kNone && (v < kLaneMin[l] || v > kLaneMax[l])) v = kNone;
        tracks.look();
    }
    int plays(int copy) const { int n = 0; for (const Place &p : places) n += p.slot == copy; return n; }   // (how many places)
    // The end: the free place right after the last one, where the LOOP card is laid (loop).
    bool is_end(int at) const { return at > 0 && at < kPlaces && !places[at].slot && places[at - 1].slot && next(at - 1, false) < 0; }
    // The place played after `from` (-1: the first one), the empty ones left out; -1: the end. Round: from the end to the start.
    int next(int from, bool round) const {
        for (int k = 1; k <= kPlaces; k++) {
            const int p = from + k;
            if (p >= kPlaces && !round) return -1;
            if (places[p % kPlaces].slot) return p % kPlaces;
        }
        return -1;
    }
    int before(int at, bool round) const {
        for (int k = 1; k <= kPlaces; k++) {
            const int p = at - k;
            if (p < 0 && !round) return -1;
            if (places[(p + kPlaces) % kPlaces].slot) return (p + kPlaces) % kPlaces;
        }
        return -1;
    }
    bool has_auto(int lane, int place) const { for (int8_t v : autos[lane][place]) if (v != kNone) return true; return false; }
    bool any_auto(int place) const { for (int l = 0; l < kLanes; l++) if (has_auto(l, place)) return true; return tracks.any(place); }
    void clear_autos(int place) { for (auto &lane : autos) for (int8_t &v : lane[place]) v = kNone; tracks.clear(place); }
    void clear_lane(int lane) { for (auto &place : autos[lane]) for (int8_t &v : place) v = kNone; }
    // TEMPO is the song's own: it stays as left from a place to the next. The last point before this place.
    int held(int lane, int place) const {
        for (int p = place - 1; p >= 0; p--)
            for (int k = kPoints - 1; k >= 0; k--) if (places[p].slot && autos[lane][p][k] != kNone) return autos[lane][p][k];
        return kLaneRest[lane];
    }
    // A place copied onto another: its morceau and FOIS alone (simon: how it begins and ends, what is cut and the automations are the place's).
    void copy(int from, int to) {
        const Place was = places[from];
        take_away_settings(to);
        places[to].slot = was.slot, places[to].times = was.times;
    }
    void put_in(int at) {                              // room for one at `at` (the last falls off)
        for (int p = kPlaces - 1; p > at; p--) carry(p - 1, p);
        tracks.move(at, 1);
        places[at] = Place();
        for (auto &lane : autos) for (int8_t &v : lane[at]) v = kNone;
    }
    void take_out(int at) {                            // the others come one nearer
        tracks.clear(at);
        for (int p = at; p + 1 < kPlaces; p++) carry(p + 1, p);
        tracks.move(at + 1, -1);
        places[kPlaces - 1] = Place();
        for (auto &lane : autos) for (int8_t &v : lane[kPlaces - 1]) v = kNone;
    }
    void carry(int from, int to) {
        places[to] = places[from];
        for (auto &lane : autos) for (int k = 0; k < kPoints; k++) lane[to][k] = lane[from][k];
    }
    void take_away_settings(int at) { places[at] = Place(), clear_autos(at); }
};

// A lane in a place, `x` (0 to 1) along it: a straight line between two points side by side, else the last one (`held`: before the
// first). none: nothing said yet.
inline float lane_at(const int8_t *points, float x, int held, bool glide, bool *none, int most = kPoints) {
    const float at = (x < 0.0f ? 0.0f : x > 0.9999f ? 0.9999f : x) * float(most);
    const int k = int(at);
    int from = kNone;
    for (int i = k; i >= 0 && from == kNone; i--) from = points[i];
    *none = from == kNone;
    if (from == kNone) return float(held);
    const int to = k + 1 < most ? points[k + 1] : kNone;
    return !glide || to == kNone || points[k] == kNone ? float(from) : float(from) + float(to - from) * (at - float(k));
}
inline float line_at(const Line &n, float x, bool *none) { return lane_at(n.points, x, 0, !(n.aim.how & Aim::kStairs), none, kLinePoints); }

// What the song does to the morceau heard, at one moment.
struct Over {
    float gain = 1.0f;                                 // on its tracks, before its echoes and reverb: they ring on
    float shut = 0.0f;                                 // how shut GLOBAL's FILTRE is, from where the morceau has it (ENTREE, SORTIE: FILTRE)
    int dub = -1;                                      // GLOBAL's DUB instead of its own
    uint8_t mutes = 0, given = 0;                      // cut; heard even if the morceau has it muted
};
// A place being played: `ticks` its whole length; `prev`: the one before (-1: none), whose passage says how this one starts.
struct Playing {
    const Chain *chain = nullptr;                      // (none: a morceau on its own)
    int place = 0, prev = -1;
    uint32_t ticks = 0, bar = 384;
    int tempo = 0;                                     // TEMPO as the places before left it
    int32_t from = 0;                                  // the tick (of its groove's clock) it is counted from
    bool hold = false;                                 // gone down into: it goes round, passing to nothing, with nothing of the song's over it
    bool last = false;                                 // nothing after it: silent once over
    bool operator==(const Playing &o) const {
        return chain == o.chain && place == o.place && prev == o.prev && ticks == o.ticks && tempo == o.tempo && from == o.from && hold == o.hold && last == o.last;
    }
};
inline uint32_t place_in(const Playing &p, uint32_t at) {   // where in the place that tick is
    const int32_t in = int32_t(at) - p.from;
    return in < 0 ? 0 : p.hold && p.ticks ? uint32_t(in) % p.ticks : uint32_t(in);
}
// What TEMPO adds to the morceau's own, in BPM.
inline float tempo_at(const Playing &p, uint32_t at) {
    bool none;
    if (!p.chain || p.ticks == 0 || p.hold) return 0.0f;
    return lane_at(p.chain->autos[kTempo][p.place], float(place_in(p, at)) / float(p.ticks), p.tempo, true, &none);
}
// How far along its place that tick is, 0 to 1 (the tracks' lines: Groove::song_lines).
inline float along(const Playing &p, uint32_t at) { return p.chain && p.ticks ? float(place_in(p, at)) / float(p.ticks) : 0.0f; }
inline Over over_at(const Playing &p, uint32_t at) {
    Over o;
    if (!p.chain || p.ticks == 0) return o;
    const uint32_t position = place_in(p, at);
    const Chain &c = *p.chain;
    const Place &here = c.places[p.place];
    if (p.hold) return o;
    uint8_t off, on;
    c.tracks.cuts_at(p.place, position, &off, &on);
    o.mutes = uint8_t((here.mutes | off) & ~on), o.given = on;
    // Its start.
    if (const uint32_t over = over_of(here.enter_over, p.ticks, p.bar); position < over) {
        const float in = float(position) / float(over), from = 0.01f * float(here.vol_in);
        o.mutes |= uint8_t(here.cut_in & ~on);
        o.gain *= from + (1.0f - from) * in;
        if (here.enter == kEnterFilter) o.shut = 1.0f - in;
    }
    // Its end, by its own.
    const uint32_t over = over_of(here.length, p.ticks, p.bar);
    if (position + over >= p.ticks) {
        const uint32_t left = position < p.ticks ? p.ticks - position : 0;
        const float gone = 1.0f - float(left) / float(over);
        o.mutes |= uint8_t(here.cut_out & ~on);
        o.gain *= 1.0f + (0.01f * float(here.vol_out) - 1.0f) * gone;
        if (here.pass == kFilter) {                    // shut to the end, and nothing left there: the lows go over its last quarter, a bar at most
            uint32_t quiet = over / 4;
            if (quiet > p.bar) quiet = p.bar;
            if (gone > o.shut) o.shut = gone;
            if (left < quiet) o.gain *= float(left) / float(quiet);
        }
        if (here.pass == kDub) {                       // thrown two beats before the end, and each bar before that over the length
            const uint32_t two = p.bar / 2;
            const uint32_t throws = left <= two ? 0 : (left - two + p.bar - 1) / p.bar;
            if (left <= two || (throws * p.bar + two <= over)) o.dub = 63 + int(throws & 1);   // (a value that changes throws it again)
        }
    }
    if (p.last && position >= p.ticks) o.mutes = 127;
    return o;
}

}  // namespace chain
}  // namespace easydaw
