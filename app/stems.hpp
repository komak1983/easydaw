// A bounced song back on the LOOPER (simon, 22 Dec: the seven tracks free again, to go on with the song): each track's WAV
// of its folder (bounce.hpp) on a lower pad, stereo, 48 kHz, as long as the song, played by Groove::mix_stems.
//
// The song keeps only the folder's name and the pads still used (PISTES.BIN): nothing is copied on the card. The files are
// read into memory in the background (16-bit, each at its own loudest: 192 KB a second of a track, half for a track that is the
// same on both sides), a pad playing as soon as its own is there. Seven tracks of 16 bars at 60 BPM (64 s, simon: a whole song at
// the slowest tempo) and 8 s of echoes fit: the pad's own loop, empty then, gives the first 16 s its memory. Main context only.
#pragma once

#include <stdint.h>

#include <enaga/files.hpp>

#include "bounce.hpp"
#include "groove.hpp"

namespace easydaw {

struct StemRef {                                       // PISTES.BIN
    uint32_t magic;
    char folder[24];                                   // in EXPORT
    uint32_t rows;                                     // a bit a pad
};
constexpr uint32_t kStemMagic = 0x53544D31u;

class StemTracks {
public:
    enum State : int { kNone, kLoading, kReady, kMissing, kTooLong };
    static constexpr uint32_t kMostBytes = 74u << 20;  // (beside the pads' loops; 82 MB are free, the rest for an export)
    static constexpr uint32_t kPadBytes = kLoopMaxFrames * 4;
    static constexpr int kWave = 80;

    static bool read_info(const char *folder, BounceInfo &info);
    static uint32_t bytes_of(const BounceInfo &info, uint32_t rows = 0xFF);   // beside the pads' loops
    static bool mono(const BounceInfo &info, int t) { return info.sides[t][0] > 0.0f || info.sides[t][1] > 0.0f; }
    static bool fits(const BounceInfo &info) { return bytes_of(info) <= kMostBytes; }
    static uint32_t rows_of(const BounceInfo &info) { uint32_t m = 0; for (int r = 0; r < kRows; r++) if (track_of(info, r) >= 0) m |= 1u << r; return m; }
    static int track_of(const BounceInfo &info, int row) {   // the track whose file goes on that pad (its number in the name)
        for (int t = 0; t < kTrackCount; t++) if ((info.tracks >> t & 1u) && info.names[t][0] == char('1' + row)) return t;
        return -1;
    }

    // A new song made ready for it: its notes on the LOOPER (step 1 of each pad), GLOBAL as it was in the song bounced.
    static void lay(Groove &g, const BounceInfo &info);
    bool open(Groove &g, const char *folder, uint32_t rows);   // false: none, not there or too long (state())
    void close();                                      // silent, the memory given back
    void step();                                       // often, from update()
    void drop(int row);                                // that pad free again (the file stays in its folder)
    State state() const { return state_; }
    bool holds(int row) const { return (ref_.rows >> row & 1u) != 0; }
    bool any() const { return ref_.rows != 0; }
    int percent() const { return all_ ? int(uint64_t(done_) * 100u / all_) : 100; }
    const StemRef &ref() const { return ref_; }
    const BounceInfo &info() const { return info_; }
    const char *name(int row) const { const int t = track_of(info_, row); return t < 0 ? "" : info_.names[t]; }
    const uint8_t *wave(int row) const { return wave_[row]; }   // its shape, 0 to 255

private:
    static constexpr uint32_t kPiece = 65536;
    bool open_next();
    void got(int32_t result);
    void fail();
    uint32_t split(int t) const { return kPadBytes / (mono(info_, t) ? 2u : 4u); }   // frames in the pad's loop
    Groove *g_ = nullptr;
    State state_ = kNone;
    StemRef ref_ = {};
    BounceInfo info_ = {};
    int16_t *more_[kRows] = {};                        // what the pad's loop can't hold
    uint32_t there_ = 0;                               // the pads whose file is to be read
    uint8_t wave_[kRows][kWave] = {};
    enaga::files::File file_;
    uint8_t *piece_ = nullptr;
    int row_ = -1;                                     // the one being read
    uint32_t at_ = 0, asked_ = 0, all_ = 0, done_ = 0;    // its frames read; bytes under way; frames of all, read
    int stale_ = 0;                                    // answers still to come from files closed before
    bool busy_ = false;
};

}  // namespace easydaw
