// Long sounds on the LOOPER's pads (simon, 22 Dec): a bounced song back, each track on its pad (the seven tracks free again, to go
// on with the song), or any folder of WAV files put on the card by hand. Stereo, 48 kHz, played by Groove::mix_stems.
//
// The song keeps only where the files are (PISTES.BIN): nothing is copied on the card. They are read into memory in the
// background, 16-bit (192 KB a second, half for a mono one or a track that is the same on both sides), a pad playing as soon as
// its own is there. Seven tracks of 16 bars at 60 BPM (64 s: a whole song at the slowest tempo) fit: the
// pad's own loop, empty then, gives the first 16 s its memory.
//
// Longer (simon: "streamed, with a buffer in RAM"): its first 16 s stay there, so it starts and goes round at once, and the rest
// is read from the card while it plays, into a ring of 21 s. The pad with the least ahead of its playhead is read first. A card that
// can't keep up is a fade to silence and back, never a click (Groove::stems_late counts them, the journal keeps them).
// Main context only.
#pragma once

#include <stdint.h>

#include <enaga/dsp.h>
#include <enaga/files.hpp>
#include <enaga/wav.hpp>

#include "bounce.hpp"
#include "groove.hpp"

namespace easydaw {

constexpr int kStemPads = kRows - 1;                   // (the last pad is CHANSON's)
constexpr uint32_t kStemText = 64;

struct StemRef {                                       // PISTES.BIN
    struct Pad {
        char folder[kStemText], name[kStemText];       // in EXPORT; the file, as on the card
        float tempo;                                   // it was made at (0: not known)
        uint32_t follows;                              // it follows the song's (faster and higher, as a record)
    };
    uint32_t magic;
    Pad pads[kRows];
};
constexpr uint32_t kStemMagic = 0x324D5453u;           // "STM2"

// What a file's first bytes say, and how it is played.
struct StemSource {
    uint32_t offset = 0, frames = 0, rate = 48000;     // its sound in the file: where, how many frames of its own
    uint8_t channels = 2, format = ENAGA_PCM_S16, side = 0;
    bool mono = false;
    uint32_t round = 0, ends = 0;                      // at 48 kHz: until it goes round again, until its last sound
    float peak = 1.0f, l = 1.0f, r = 1.0f;
    float speed = 1.0f;                                // not 1: kept at its own rate (round and ends too), bent while it plays
    uint32_t bytes() const { return uint32_t(channels) * uint32_t(enaga_pcm_bytes(format)); }
};
// false: no sound that can be read. info: the bounce the file is of, if it is.
bool stem_source(const uint8_t *head, uint32_t got, uint32_t file_bytes, const BounceInfo *info, const char *name, StemSource &out);

// What a folder holds for the LOOPER: read in the background once opened, step() until ready().
class StemFolder {
public:
    ~StemFolder() { delete[] buffer_; }
    void open(const char *folder);
    void close();
    void step();
    bool ready() const { return state_ == kThere; }
    const char *folder() const { return folder_; }
    bool bounced() const { return bounced_; }          // an export, with its LOOPER.BIN
    const BounceInfo &info() const { return info_; }
    int files() const { return count_; }               // its WAV files (the mix left out)
    int bad() const { return bad_; }                   // those that couldn't be read
    int pads() const { int n = 0; for (const char *p : names_) n += p[0] != 0; return n; }
    const char *name(int row) const { return names_[row]; }
    uint32_t frames() const { return frames_; }        // the longest's
    bool has_mix() const { return mix_[0]; }
    const char *mix() const { return mix_; }           // its file: "0-MIX.WAV", "0-MIX DEPART.WAV"
    bool together() const { return together_; }        // all as long as each other: tracks of one song
    float tempo() const { return tempo_; }             // the bounce's, or the "120BPM" in the folder's name; 0: not known
    void refer(StemRef &ref, float song_tempo) const;  // its pads into ref, the others left as they are

private:
    enum State : int { kNothing, kListing, kHeads, kThere };
    static constexpr int kMost = 40;                   // (of more, the first ones by name)
    static constexpr uint32_t kHead = 65536;
    void entry(const enaga::files::Info &e);
    void listed(int32_t);
    void head(int32_t result);
    void next();
    void settle();
    enaga::files::File file_;
    uint8_t *buffer_ = nullptr;
    State state_ = kNothing;
    char mix_[kStemText] = {};
    char folder_[kStemText] = {}, names_[kRows][kStemText] = {}, found_[kMost][kStemText] = {};
    uint32_t rounds_[kRows] = {};
    BounceInfo info_ = {};
    bool bounced_ = false, together_ = false, busy_ = false, again_ = false, listing_ = false;
    int count_ = 0, kept_ = 0, at_ = 0, bad_ = 0, stale_ = 0;
    uint32_t frames_ = 0;
    float tempo_ = 0.0f;
};

class StemTracks {
public:
    enum Pad : uint8_t { kFree, kAsked, kRead, kLoading, kPlays, kMissing, kUnreadable, kNoRoom };
    static constexpr uint32_t kMostBytes = 62u << 20;  // (beside the pads' loops; 82 MB are free, the rest for an export and the sounds stretched)
    static constexpr uint32_t kPadFrames = kLoopMaxFrames;       // stereo in a pad's loop; mono, twice that
    static constexpr uint32_t kRingFrames = 1u << 20;  // of one read from the card
    static constexpr int kWave = 80;

    static bool read_info(const char *folder, BounceInfo &info);
    // A new song made ready for a folder: a note on step 1 of each pad; GLOBAL as it was in the song bounced.
    static void lay(Groove &g, const StemFolder &folder, float tempo);
    void open(Groove &g, const StemRef &ref);          // all the pads (a song opened)
    void put(Groove &g, const StemRef &ref);           // the pads that differ: what is there fades first, the others go on
    void close();                                      // silent, the memory given back
    void step(uint32_t ms);                            // often, from update()
    void drop(int row);                                // that pad free again (the file stays in its folder)
    void limit(uint32_t bytes) { most_ = bytes; }      // (the tests; the mode song: two morceaux share the memory)
    uint32_t held() const;                             // the memory they take beside the pads' loops
    // What plays from the card has 8 s ahead of it at least: another's files can be read meanwhile.
    bool fed() { uint32_t ahead = 0xFFFFFFFFu; return next_from_card(&ahead) < 0 || ahead >= 8u * 48000u; }
    bool holds(int row) const { return ref_.pads[row].name[0] != 0; }
    bool kept() const { for (int r = 0; r < kRows; r++) if (holds(r) || ref_.pads[r].tempo > 0.0f) return true; return false; }   // something for PISTES.BIN
    bool any() const { for (int r = 0; r < kRows; r++) if (holds(r)) return true; return false; }
    Pad pad(int row) const { return Pad(state_[row]); }
    bool loading() const { for (int r = 0; r < kRows; r++) if (state_[r] >= kAsked && state_[r] <= kLoading) return true; return false; }
    bool missing(int row) const { return state_[row] >= kMissing; }
    bool from_card(int row) const { return ring_[row]; }
    int percent() const;
    const StemRef &ref() const { return ref_; }
    uint32_t round(int row) const { return state_[row] >= kRead && state_[row] <= kPlays ? uint32_t(float(sources_[row].round) / sources_[row].speed) : 0; }
    bool follows(int row) const { return ref_.pads[row].follows != 0; }
    void set_follows(int row, bool on, float song_tempo);
    // A loop recorded or loaded on the pad (no name: the pad's own file): the tempo it was made at, whether it follows the song's.
    void set_loop(Groove &g, int row, float tempo, bool follows);
    const uint8_t *wave(int row) const { return wave_[row]; }   // its shape, 0 to 255
    // The card, since the last take: the least any of them had ahead (in 48 kHz frames), the longest read (ms).
    uint32_t least_ahead() const { return least_; }
    uint32_t longest_read() const { return longest_; }
    void forget_worst() { least_ = 0xFFFFFFFFu, longest_ = 0; }

private:
    static constexpr uint32_t kPiece = 262144, kSlice = 1024;
    struct Bend { enaga_resampler side[2]; float table[(ENAGA_RESAMPLE_PHASES + 1) * ENAGA_RESAMPLE_TAPS]; };   // to 48 kHz
    uint32_t wide(int r) const { return sources_[r].mono ? 1u : 2u; }
    uint32_t split(int r) const { return sources_[r].mono ? 2u * kPadFrames : kPadFrames; }
    uint32_t rest(int r) const { return sources_[r].ends > split(r) ? (sources_[r].ends - split(r)) * wide(r) * 2u : 0u; }
    uint32_t bytes(int r) const { return ring_[r] ? kRingFrames * wide(r) * 2u : rest(r); }
    void free_pad(int r);
    bool ask_heads();
    void plan();
    void stop_reading(int r);
    void lost(int r, Pad how);
    bool read(int r);
    void go_to(int r, uint32_t frame);
    void got(int32_t result);
    void go_on();
    void slice();
    void write(int r, const float *left, const float *right, uint32_t n, uint32_t by = 1);
    int next_from_card(uint32_t *ahead);
    void hand_over(int r);
    Groove *g_ = nullptr;
    StemRef ref_ = {};
    StemSource sources_[kRows] = {};
    uint8_t state_[kRows] = {};
    bool ring_[kRows] = {}, leaving_[kRows] = {};
    uint32_t left_at_[kRows] = {};
    int16_t *more_[kRows] = {};                        // what the pad's loop can't hold: all of it, or the ring
    Bend *bend_[kRows] = {};
    uint8_t wave_[kRows][kWave] = {};
    enaga::files::File files_[kRows];
    uint32_t in_at_[kRows] = {}, out_at_[kRows] = {}, skip_[kRows] = {}, lo_[kRows] = {};   // the next frame read, the next at 48 kHz
    BounceInfo info_ = {};                             // the last folder's
    char info_of_[kStemText] = {};
    bool info_there_ = false;
    uint8_t *piece_ = nullptr;
    float *work_ = nullptr;
    int row_ = -1, stale_ = 0;                         // the pad being read; answers still to come from files closed before
    bool busy_ = false, head_ = false;
    uint32_t asked_ = 0, there_ = 0, used_ = 0;        // bytes under way; frames of the piece, converted
    uint32_t most_ = kMostBytes, ms_ = 0, asked_at_ = 0, least_ = 0xFFFFFFFFu, longest_ = 0;
};

}  // namespace easydaw
