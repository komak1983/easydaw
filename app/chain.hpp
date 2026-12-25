// EasyDAW, mode song: the songs ("songs" of songs) as they are kept and what they do to the sound at each moment. A song is up to 64
// places, each a morceau (a slot of F4), played some times, with what of it is cut there, and how it passes to the next. No Enaga here: host test `chain`.
//
// There are 16, each with its own 16 morceaux, apart from the 64 of F4 (simon): made there, or copied there. A place says which of them it plays
// (kOwn + 1 to 16). MODE SIMPLE's own song, the one after them, plays its 16 (65 to 80). 1 to 64: a song of the first version, whose
// morceaux are copied into its folder as it opens (chain.inc, bring_old).
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace easydaw {
namespace chain {

constexpr int kPlaces = 64, kPage = 16, kPoints = 32, kTimesMost = 16, kOwn = 80, kOwnMost = 16;
enum Pass : uint8_t { kNet, kTail, kFilter, kDub, kFade, kPasses };
enum Lane : int { kVolume, kFilterLane, kDubLane, kTempo, kLanes };
constexpr int8_t kNone = -128;                         // no automation at that point
constexpr int kLaneMin[kLanes] = {0, -64, 0, -60}, kLaneMax[kLanes] = {100, 64, 127, 60}, kLaneRest[kLanes] = {100, 0, 0, 0};
constexpr int kLengths = 4;                            // LONGUEUR of a passage: half a bar, 1, 2, 4
constexpr uint32_t half_bars(int length) { return 1u << length; }

struct Place {
    uint8_t slot = 0;                                  // the morceau, from 1; 0: nothing there
    uint8_t times = 1;
    uint8_t pass = kTail, length = 1;                  // how it leaves; over how long
    uint8_t vol_out = 100, vol_in = 100;               // the volume it goes down to; the one the next starts from
    uint8_t cut_out = 0, cut_in = 0;                   // (a bit a track) silent over the passage: this one's end, the next one's start
    uint8_t mutes = 0, blocks = 0;                     // cut here (a bit a track, a block): the morceau itself is not touched
};
// The tracks' own automations (simon): over each place, the A-D of each of the 7 tracks. What a knob is assigned to belongs to the morceau
// playing there, so each place says what its line moves (Aim, as Groove::aim_knob names a setting; target: as the app does).
constexpr int kTracks = 7, kKnobs = 4, kTrackLanes = kTracks * kKnobs;
struct Aim {
    enum : uint8_t { kNegated = 1, kFolded = 2, kStairs = 4 };   // shown the other way round (its sign, or 127 less); no glide between two points
    uint8_t kind = 0, what = 0;                        // (kind 0: nothing)
    int8_t target = -1;
    uint8_t how = 0;
    int8_t low = 0, high = 127;                        // as shown
    uint8_t spare[2] = {};
    bool same(const Aim &o) const { return kind == o.kind && what == o.what; }
};
struct Tracks {
    static constexpr uint32_t kMagic = 0x32545341u, kBefore = 0x31545341u;   // "AST2"; "AST1": HACHE and POMPE on their older values (Groove::new_strip)
    uint32_t magic = kMagic;
    Aim aim[kTrackLanes][kPlaces];
    int8_t points[kTrackLanes][kPlaces][kPoints];
    uint32_t used[kPlaces] = {};                       // (a bit a lane: look)
    void look(int place) {
        uint32_t bits = 0;
        for (int l = 0; l < kTrackLanes; l++) {
            if (!aim[l][place].kind) continue;
            for (int8_t v : points[l][place]) if (v != kNone) { bits |= 1u << l; break; }
        }
        used[place] = bits;
    }
    void clear(int lane, int place) {
        for (int8_t &v : points[lane][place]) v = kNone;
        aim[lane][place] = Aim();
        used[place] &= ~(1u << lane);
    }
    void clear(int place) { for (int l = 0; l < kTrackLanes; l++) clear(l, place); }
    bool any() const { for (uint32_t u : used) if (u) return true; return false; }
    void copy(int from, int to) {
        for (int l = 0; l < kTrackLanes; l++) {
            aim[l][to] = aim[l][from];
            for (int k = 0; k < kPoints; k++) points[l][to][k] = points[l][from][k];
        }
        used[to] = used[from];
    }
    // What a track's line moves there: another setting than before, its line starts again; the same one on two knobs, the last one alone.
    void take(int lane, int place, const Aim &to) {
        if (!aim[lane][place].same(to)) clear(lane, place);
        aim[lane][place] = to;
        const int first = lane / kKnobs * kKnobs;
        for (int l = first; l < first + kKnobs; l++) if (l != lane && aim[l][place].same(to)) clear(l, place);
    }
    int line_of(int track, int place, const Aim &a) const {   // the lane that moves this setting there; -1: none
        for (int l = track * kKnobs; l < (track + 1) * kKnobs; l++) if ((used[place] >> l & 1u) && aim[l][place].same(a)) return l;
        return -1;
    }
};
struct Chain {
    static constexpr uint32_t kMagic = 0x31474E53u;    // "SNG1"
    uint32_t magic = kMagic;
    uint8_t loop = 0, spare[3] = {};
    Place places[kPlaces];
    int8_t autos[kLanes][kPlaces][kPoints];
    Tracks tracks;                                     // (a file of its own, only when there are any: up to here, SONG.BIN)
    static constexpr uint32_t bytes() { return uint32_t(offsetof(Chain, tracks)); }
    Chain() { clear(); }
    void clear() {
        magic = kMagic, loop = 0;
        for (Place &p : places) p = Place();
        for (auto &lane : autos) for (auto &place : lane) for (int8_t &v : place) v = kNone;
        clear_tracks();
    }
    void clear_tracks() { tracks.magic = Tracks::kMagic; for (int p = 0; p < kPlaces; p++) tracks.clear(p); }
    bool empty() const { return count() == 0; }
    int count() const { int n = 0; for (const Place &p : places) n += p.slot != 0; return n; }
    // What a file may hold that isn't right: brought back in range.
    void mend() {
        loop = loop ? 1 : 0;
        for (Place &p : places) {
            if (p.slot > kOwn + kOwnMost) p.slot = 0;
            p.times = p.times < 1 ? 1 : p.times > kTimesMost ? uint8_t(kTimesMost) : p.times;
            if (p.pass >= kPasses) p.pass = kTail;
            if (p.length >= kLengths) p.length = 1;
            if (p.vol_out > 100) p.vol_out = 100;
            if (p.vol_in > 100) p.vol_in = 100;
            p.cut_out &= 127, p.cut_in &= 127, p.mutes &= 127, p.blocks &= 15;
        }
        for (int l = 0; l < kLanes; l++)
            for (auto &place : autos[l]) for (int8_t &v : place) if (v != kNone && (v < kLaneMin[l] || v > kLaneMax[l])) v = kNone;
        for (int p = 0; p < kPlaces; p++) tracks.look(p);
    }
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
    bool any_auto(int place) const { for (int l = 0; l < kLanes; l++) if (has_auto(l, place)) return true; return tracks.used[place] != 0; }
    void clear_autos(int place) { for (auto &lane : autos) for (int8_t &v : lane[place]) v = kNone; tracks.clear(place); }
    void clear_lane(int lane) { for (auto &place : autos[lane]) for (int8_t &v : place) v = kNone; }
    // VOLUME and TEMPO are the song's own: they stay as left from a place to the next. The last point before this place.
    int held(int lane, int place) const {
        for (int p = place - 1; p >= 0; p--)
            for (int k = kPoints - 1; k >= 0; k--) if (places[p].slot && autos[lane][p][k] != kNone) return autos[lane][p][k];
        return kLaneRest[lane];
    }
    // A place copied onto another: its settings and its automations.
    void copy(int from, int to) {
        places[to] = places[from];
        for (auto &lane : autos) for (int k = 0; k < kPoints; k++) lane[to][k] = lane[from][k];
        tracks.copy(from, to);
    }
    void put_in(int at) {                              // room for one at `at` (the last falls off)
        for (int p = kPlaces - 1; p > at; p--) copy(p - 1, p);
        take_away_settings(at);
    }
    void take_out(int at) {                            // the others come one nearer
        for (int p = at; p + 1 < kPlaces; p++) copy(p + 1, p);
        take_away_settings(kPlaces - 1);
    }
    void take_away_settings(int at) { places[at] = Place(), clear_autos(at); }
};

// A lane in a place, `x` (0 to 1) along it: a straight line between two points side by side, else the last one (`held`: before the
// first). none: nothing said yet.
inline float lane_at(const int8_t *points, float x, int held, bool glide, bool *none) {
    const float at = (x < 0.0f ? 0.0f : x > 0.9999f ? 0.9999f : x) * float(kPoints);
    const int k = int(at);
    int from = kNone;
    for (int i = k; i >= 0 && from == kNone; i--) from = points[i];
    *none = from == kNone;
    if (from == kNone) return float(held);
    const int to = k + 1 < kPoints ? points[k + 1] : kNone;
    return !glide || to == kNone || points[k] == kNone ? float(from) : float(from) + float(to - from) * (at - float(k));
}

// What the song does to the morceau heard, at one moment.
struct Over {
    float gain = 1.0f;                                 // on its tracks, before its echoes and reverb: they ring on
    float filter = 0.0f, shut = 0.0f;                  // GLOBAL's FILTRE instead of the morceau's own (filtered); then how shut (FILTRE passage)
    bool filtered = false;
    int dub = -1;                                      // GLOBAL's DUB instead of its own
    uint8_t mutes = 0;
};
// A place being played: `ticks` its whole length; `prev`: the one before (-1: none), whose passage says how this one starts.
struct Playing {
    const Chain *chain = nullptr;                      // (none: a morceau on its own)
    int place = 0, prev = -1;
    uint32_t ticks = 0, bar = 384;
    int volume = 100, tempo = 0;                       // VOLUME and TEMPO as the places before left them
    int32_t from = 0;                                  // the tick (of its groove's clock) it is counted from
    bool hold = false;                                 // edited: it goes round, passing to nothing
    bool last = false;                                 // nothing after it: silent once over
    bool operator==(const Playing &o) const {
        return chain == o.chain && place == o.place && prev == o.prev && ticks == o.ticks && volume == o.volume && tempo == o.tempo && from == o.from && hold == o.hold && last == o.last;
    }
};
inline uint32_t place_in(const Playing &p, uint32_t at) {   // where in the place that tick is
    const int32_t in = int32_t(at) - p.from;
    return in < 0 ? 0 : p.hold && p.ticks ? uint32_t(in) % p.ticks : uint32_t(in);
}
// What TEMPO adds to the morceau's own, in BPM.
inline float tempo_at(const Playing &p, uint32_t at) {
    bool none;
    if (!p.chain || p.ticks == 0) return 0.0f;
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
    const float x = float(position) / float(p.ticks);
    bool none;
    o.mutes = here.mutes;
    o.gain = 0.01f * lane_at(c.autos[kVolume][p.place], x, p.volume, true, &none);
    const float f = lane_at(c.autos[kFilterLane][p.place], x, 0, true, &none);
    if (!none) o.filter = f, o.filtered = true;
    const float d = lane_at(c.autos[kDubLane][p.place], x, 0, false, &none);
    if (!none) o.dub = int(d);
    if (p.hold) return o;
    if (p.last && position >= p.ticks) o.mutes = 127;
    // Its start, by the passage of the one before.
    if (p.prev >= 0) {
        const Place &was = c.places[p.prev];
        uint32_t over = half_bars(was.length) * p.bar / 2;
        if (over > p.ticks) over = p.ticks;
        if (position < over) {
            o.mutes |= was.cut_in;
            const float from = 0.01f * float(was.vol_in);
            o.gain *= from + (1.0f - from) * float(position) / float(over);
        }
    }
    // Its end, by its own.
    uint32_t over = half_bars(here.length) * p.bar / 2;
    if (over > p.ticks) over = p.ticks;
    if (position + over >= p.ticks) {
        const uint32_t left = position < p.ticks ? p.ticks - position : 0;
        const float gone = 1.0f - float(left) / float(over);
        o.mutes |= here.cut_out;
        o.gain *= 1.0f + (0.01f * float(here.vol_out) - 1.0f) * gone;
        if (here.pass == kFilter) o.shut = gone;
        if (here.pass == kDub) {                       // thrown two beats before the end, and each bar before that over the length
            const uint32_t two = p.bar / 2;
            const uint32_t throws = left <= two ? 0 : (left - two + p.bar - 1) / p.bar;
            if (left <= two || (throws * p.bar + two <= over)) o.dub = 63 + int(throws & 1);   // (a value that changes throws it again)
        }
    }
    return o;
}

}  // namespace chain
}  // namespace easydaw
