// The export of a song (REC on the songs' screen): each track apart and the mix, WAV files in one folder, all starting
// together and as long as each other, ready to be laid side by side in a DAW (simon, 22 Dec: "take it into Ableton").
//
// Not played: computed in the main context as fast as the processor and the card go, audio() silent meanwhile. The same
// engine plays the song once from its start (Groove::render_stems, the steps' own clock given to it), so the tracks are
// those of the mix, note for note, and nothing can click: a late block is only waited for.
//
//   - The length: every block that is on, once (one block: that block once; longer while CHANSON plays), then what the
//     delays and reverbs still say, 8 s at most. The song's own frames are in LOOPER.BIN beside the WAVs.
//   - A track: its instrument, SYNTHESE and PISTE, its volume, its pan, its share of DELAI and REVERB (each track its own
//     copy of the two), without GLOBAL's effects. 32-bit float: a track pushed far is never clipped.
//   - The mix: what REC would have recorded, 24-bit. Muted tracks are in neither.
//
// The card: several recordings through Enaga's streams at once go down to a tenth of what it can do (8 KB of a file, then of
// another). Here each file has 1 MB of slow memory, and one at a time is written, 128 KB in a row.
#pragma once

#include <stdint.h>

#include <enaga/files.hpp>

#include "groove.hpp"
#include "master.hpp"

namespace easydaw {

// Each track's last job, and its own delay and reverb.
struct Stems {
    bool init(uint32_t tracks);                        // (a bit a track that will sound)
    ~Stems() { for (WideEcho &e : echo) e.release(); }
    float left[kTrackCount][kJobFrames] = {}, right[kTrackCount][kJobFrames] = {};
    WideEcho echo[kTrackCount];
    HalfReverb verb[kTrackCount];
    SlowReverb rich[kTrackCount];                      // (the chip's, when it does the song's)
    uint32_t echo_tail[kTrackCount] = {}, verb_tail[kTrackCount] = {};
    int verb_set = -1;
};

// LOOPER.BIN: what a bounced folder is.
struct BounceInfo {
    uint32_t magic, version;
    float tempo;
    uint32_t frames, bars;                             // the song without what rings after it
    uint32_t length;                                   // the files' frames
    uint32_t tracks;                                   // a bit a track with a file
    char names[kTrackCount][16];                       // their files, without .WAV
    float peaks[kTrackCount];                          // the loudest of each
    uint32_t ends[kTrackCount];                        // each one's frames until nothing is heard any more (80 dB down)
    float sides[kTrackCount][2];                       // left and right the same but for their level (a track without stereo): the two, the louder 1; else 0 0
    int8_t masters[kMasterAll];                        // GLOBAL as it was: its effects aren't in the tracks, the song goes on with them
    uint8_t volume, swing;
};
constexpr uint32_t kBounceVersion = 1;
constexpr uint32_t kBounceMagic = 0x4E554F42u;         // "BOUN"

class Bounce {
public:
    enum State : int { kOff, kQuiet, kSong, kTail, kClosing, kDone, kFailed };
    static constexpr uint32_t kMostFrames = 600u * 48000u, kTailMost = 8u * 48000u;

    // What a song would give, before anything is made (the main context, the music stopped or not).
    struct Plan {
        uint32_t tracks = 0, bars = 0, frames = 0;     // (tracks: a bit each)
        int count() const { int n = 0; for (uint32_t m = tracks; m; m &= m - 1) n++; return n; }
    };
    static Plan plan(const Groove &g, float tempo);

    // Something played along on the LOOPER's track (CHANSON, streamed from the card).
    struct Guest {
        virtual void job(bool first_round) = 0;        // a job was sequenced and computed
        virtual uint32_t add(float *left, float *right, uint32_t n) = 0;   // up to n frames added; fewer: the card is late, asked again
        virtual bool going() = 0;                      // still playing: the song goes round again
    };

    // folder: made already; names: each track's file (a bit a track of the plan), mix: the mix's; without .WAV.
    // The music is stopped and audio() leaves the groove alone from here until the state is kOff, kDone or kFailed.
    bool begin(Groove &g, float tempo, const Plan &plan, const char *folder, const char (*names)[16], const char *mix, Guest *guest);
    void step(uint32_t (*ms)());                       // a few ms of work, once each update()
    void cancel();                                     // everything made so far is taken away
    void forget() { state_ = kOff; }                   // the end was seen
    State state() const { return state_; }
    bool working() const { return state_ > kOff && state_ < kDone; }
    uint32_t done_frames() const { return made_; }
    uint32_t song_frames() const { return end_frame_; }
    int files() const { return files_; }

private:
    static constexpr int kFiles = kTrackCount + 1, kMixFile = kTrackCount;
    static constexpr uint32_t kRingMost = 1u << 20, kRingLeast = 1u << 18, kChunk = 1u << 17, kHead = 44, kLook = Limiter::kLook;
    struct Out {
        enaga::files::File file;
        uint8_t *ring = nullptr;
        uint32_t in = 0, out = 0;                      // bytes given, bytes on the card
        bool on = false, headed = false;
        float peak = 0.0f;
        uint32_t heard = 0;                            // frames until its last sound
        double ll = 0.0, rr = 0.0, lr = 0.0;           // (is it the same on both sides?)
    };
    void path_of(int i, char *out, uint32_t max) const;
    bool room() const;                                 // a job more in every file's memory
    bool render_job();                                 // false: CHANSON waits for the card
    void keep_job();
    void put(int i, const float *left, const float *right, uint32_t n, float gain, float gain_step);
    void pump(bool all);
    void written(int32_t result);
    void close_files();
    void fail();
    void release();
    void keep_shape(int t);
    uint32_t frame_of(uint32_t tick) const { return uint32_t(double(tick) * per_tick_); }

    Groove *g_ = nullptr;
    Guest *guest_ = nullptr;
    Stems *stems_ = nullptr;
    Out outs_[kFiles];
    char folder_[128] = {}, names_[kFiles][16] = {};
    volatile State state_ = kOff;
    float tempo_ = 120.0f;
    double per_tick_ = 250.0;
    uint32_t round_ticks_ = 0, end_tick_ = 0, end_frame_ = 0, next_tick_ = 0;
    uint32_t seq_ = 0;                                 // frames sequenced since the song's start (kQuiet: since begin)
    uint32_t made_ = 0, quiet_ = 0, quiet_most_ = 0;   // frames written; frames below hearing; how long that must last
    uint32_t guest_at_ = 0;                            // what CHANSON gave of the job in hand
    bool in_hand_ = false;
    float mix_l_[2 * kJobFrames] = {}, mix_r_[2 * kJobFrames] = {};    // the job before and this one (the limiter comes out late)
    float was_l_[kTrackCount][kJobFrames] = {}, was_r_[kTrackCount][kJobFrames] = {};
    uint32_t bars_ = 0, tracks_ = 0, asked_ = 0;
    int busy_ = -1, files_ = 0, stale_ = 0;                        // the file a write is under way for
    bool cancelled_ = false;
    uint32_t ring_ = kRingMost;                        // each file's memory (less when the LOOPER holds a long song)
    uint8_t head_[kHead] = {};
    BounceInfo info_ = {};
};

}  // namespace easydaw
