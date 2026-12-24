// What a crash leaves behind. Enaga drops an app that hangs without calling it again, so nothing can be saved then; but
// starting an app only zeroes its .bss, and the heap keeps its bytes while the unit stays on. The Box is the app's first
// allocation, so at the same address at each start (of the same build): it says where the song's pieces were. It costs the
// sound nothing: the song is the undo list's last state (written already), the live pattern and the sounds are where they
// play from; only a few small tables are copied, now and then. Main context only.
#pragma once

#include <cstdint>

#include "groove.hpp"
#include "recorder.hpp"

namespace easydaw::rescue {

// A sum of whole words, in order (a part's number first: parts can be added up in any order).
inline uint32_t sum(uint32_t part, const void *data, uint32_t bytes) {
    const uint32_t *w = static_cast<const uint32_t *>(data);
    uint32_t h = 0x9E3779B9u + part;
    for (uint32_t i = 0; i < bytes / 4; i++) h = h * 33u + w[i];
    return h ^ (h >> 15);
}
constexpr uint32_t kMoves = __builtin_offsetof(Song, movements), kMovesEnd = kMoves + sizeof(Song::movements);
static_assert(kMoves % 4 == 0 && kMovesEnd % 4 == 0 && sizeof(Song) % 4 == 0 && sizeof(Song::movements[0]) % 4 == 0);
constexpr uint32_t kPages = __builtin_offsetof(Song, pages);
static_assert(kPages % 4 == 0 && kPages + sizeof(Song::pages) == sizeof(Song) && sizeof(Song::pages[0]) % 4 == 0);
// The song's parts, as the undo list writes them: 0 all but the movements, 1 + t a track's movements, then each free
// track's octave pages.
constexpr int kParts = 1 + kTrackCount + kMelodicCount;
inline uint32_t song_part(const Song &s, int part) {
    const uint8_t *b = reinterpret_cast<const uint8_t *>(&s);
    if (part == 0) return sum(0, b, kMoves) + sum(100, b + kMovesEnd, kPages - kMovesEnd);
    if (part > kTrackCount) return sum(uint32_t(part), s.pages[part - 1 - kTrackCount], sizeof s.pages[0]);
    return sum(uint32_t(part), s.movements[part - 1], sizeof s.movements[0]);
}
inline uint32_t song_sum(const Song &s) {
    uint32_t h = 0;
    for (int p = 0; p < kParts; p++) h += song_part(s, p);
    return h;
}

constexpr uint32_t kAssignBytes = 4 + 8 * (kTrackCount + 1);   // the app's A-D (EasyDaw::Assigned)
constexpr int kSounds = kRows + kVoiceTracks + kRows;        // the drums' sounds, the voices, the loops
struct Head {
    uint32_t magic, build;                             // build: another EasyDAW keeps its things elsewhere
    uint32_t box, end;                                 // this box's address; the end of all it points to
    const Song *song;
    uint32_t song_sum;
    const Groove::Loops *loops;                        // the tracks' own loops, as that state had them (null: none)
    const uint8_t *store;                              // the 4 blocks (Groove::block_memory), the live pattern in its place
    int32_t slot;
    uint32_t blocks_used;
    const float *sounds[kSounds];
    uint32_t lengths[kSounds];
    int8_t synth[(Groove::kSynthLanes + 3) & ~3], strip[(Groove::kStripLanes + 3) & ~3];   // the lanes' values (their movements are the pattern's)
    int8_t pads[Groove::pads_bytes()];                 // GAMME PERSO, each block's
    float loop_tempo[kRows];                           // the loops' own tempo, less than 0: they don't follow the song's
    int8_t assigned[kAssignBytes];                     // what FUNC + A-D put on the knobs
    uint32_t shapes[1 + 5 * kSounds];                  // ETIREMENT, TRANSPOSE, MODE, CALAGE (Shapes::Kept)
};
struct Box {
    Head head;
    uint32_t head_sum;
    int8_t nudges[Groove::nudge_bytes()], knobs[Groove::knob_bytes()];
    Groove::Autos autos;                               // GLOBAL's automations on their own loop
};
constexpr uint32_t kMagic = 0x53454342u;
// The box fills one way of L2 with the 1,920 bytes the heap leaves in front of it and its 8 of header: what comes after
// keeps the cache sets it had without a box.
constexpr uint32_t kWay = 65536, kHeapAdds = 1920 + 8;
constexpr uint32_t kBoxBytes = kWay - kHeapAdds;
static_assert(sizeof(Box) <= kBoxBytes);

inline void seal(Box &b) { b.head_sum = sum(7, &b.head, sizeof b.head); }

// Left by a crash, whole, and by this very build?
inline bool found(const Box &b, uint32_t build, uint32_t limit) {
    const uint32_t at = uint32_t(uintptr_t(&b));
    const auto inside = [&](const void *p, uint32_t bytes) {
        const uint32_t a = uint32_t(uintptr_t(p));
        return a % 4 == 0 && a > at && a < b.head.end && b.head.end - a >= bytes;
    };
    if (b.head.magic != kMagic || b.head.build != build || b.head.box != at || b.head_sum != sum(7, &b.head, sizeof b.head)) return false;
    if (b.head.end <= at || b.head.end >= limit || !inside(b.head.song, sizeof(Song)) || !inside(b.head.store, 16) || (b.head.loops && !inside(b.head.loops, sizeof(Groove::Loops)))) return false;
    for (int i = 0; i < kSounds; i++) {
        const uint32_t most = i < kRows ? kRecordMaxFrames : i < kRows + kVoiceTracks ? kVoiceMaxFrames : kLoopMaxFrames;
        if (b.head.lengths[i] > most || !inside(b.head.sounds[i], b.head.lengths[i] * 4)) return false;
    }
    return b.head.song_sum == song_sum(*b.head.song);
}

}  // namespace easydaw::rescue
