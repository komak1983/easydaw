// ETIREMENT and TRANSPOSE (F8, page 2; simon, 22 Dec): each recorded sound of the song made longer, shorter, higher or lower,
// worked out once when a setting is turned (reshape.hpp), then played from memory as any sound (Groove::wear).
//
// The recording always stays: every result is made from it, and both settings back at their start play it again, bit for bit.
// On the card, beside it, one result at most (FORME<nn>.WAV, written once the music is stopped, as the sounds are) and all the
// settings (FORMES.BIN), with each result's sum: one that doesn't match (the power gone before the STOP) is worked out again.
// Main context only.
#pragma once

#include "groove.hpp"
#include "reshape.hpp"
#include "storage.hpp"

namespace easydaw {

class Shapes {
public:
    static constexpr int kSounds = Groove::kSounds;
    static constexpr int kLongMin = 25, kLongMax = 400, kHighMax = 24;   // ETIREMENT %, TRANSPOSE semitones
    static constexpr uint32_t kMost = kLoopMaxFrames;  // a result's longest: 16 s
    static constexpr uint32_t kBytes = 12u << 20;      // the memory of all of them
    struct Set { uint8_t way; int8_t high; uint16_t percent; uint32_t frames, sum; };   // way (MODE): a Shape::Way twice, 1 more for its dirty twin; frames, sum: the result's
    struct Kept { uint32_t magic; Set set[kSounds]; };

    bool init(Groove &g, SoundKeeper &keeper);         // (the working memory, from the heap)
    static Set first(int i) { return {uint8_t(2 * (i < kRows ? Shape::kHits : Shape::kHeld)), 0, 100, 0, 0}; }

    const Set &at(int i) const { return kept_.set[i]; }
    static constexpr int kWays = 6;
    static Shape shape(const Set &s) { return {s.high, 0.01f * float(s.percent), Shape::Way(s.way >> 1), (s.way & 1) != 0}; }
    static bool plain(const Set &s) { return s.high == 0 && s.percent == 100; }
    int longest(int i) const;                          // ETIREMENT's most for that sound, as long as it is
    void set(int i, int percent, int high, int way);
    void again(int i) { if (!plain(at(i)) && g_->made_length(i) > 1) { if (now_ == i) drop_now(); want_ |= 1u << i; } }   // the recording changed under it
    void reset(int i);                                 // a new recording, or none: as made, its result gone from the card
    void open(uint8_t *scratch);                       // the song's, its recordings just read (scratch: sound_file_bytes())
    void close();                                      // another song comes: silent already
    void adopt(const Kept &k) { kept_ = k; for (int i = 0; i < kSounds; i++) if (!plain(at(i))) want_ |= 1u << i; serial_++; }   // (after a crash)

    // A little of what is left to do (often): at most `ms`, more when the music plays, where a pass comes back later. early: the first of the result is
    // enough to hear it (the music stopped): taken as soon as `from` and a quarter of a second after it are there.
    void step(uint32_t ms, bool early, uint32_t from);
    bool busy() const { return now_ >= 0 || want_ != 0; }
    bool busy(int i) const { return now_ == i || (want_ >> i & 1u); }
    bool working(int i) const { return now_ == i; }
    int percent_done() const { return now_ < 0 || !work_.length() ? 100 : int(uint64_t(work_.ready()) * 100u / work_.length()); }
    int last() const { return last_; }                 // the sound it was
    bool took();                                       // once, when a result asked for has just been taken: time to hear it
    bool refused() { const bool r = refused_; refused_ = false; return r; }   // once: no memory for it
    uint32_t serial() const { return serial_; }        // FORMES.BIN to write
    const Kept &kept() const { return kept_; }
    static constexpr const char *kFile = "FORMES.BIN";
    static const char *file(int i);

private:
    static constexpr uint32_t kMagic = 0x464F524Du;
    struct Made { float *x = nullptr; uint16_t *pitch = nullptr; uint32_t frames = 0; };
    Groove *g_ = nullptr;
    SoundKeeper *keeper_ = nullptr;
    Reshaper work_;
    Kept kept_ = {};
    Made worn_[kSounds] = {}, next_;                   // what each plays, and the one being made
    static constexpr int kOld = 24;                    // (another song: all of them at once)
    Made old_[kOld] = {};                              // given back once nothing plays them
    uint32_t want_ = 0, bytes_ = 0, serial_ = 0;
    int now_ = -1, last_ = 0;
    bool given_ = false, took_ = false, refused_ = false;
    uint32_t summed_ = 0, sum_ = 0;

    bool take(Made &m, uint32_t frames, bool pitch);
    void give_back(Made &m);
    void put_aside(Made &m);
    void sweep();
    void drop_now();
    void look_bared();
    void hand_over();
    static uint32_t sum(const float *x, uint32_t from, uint32_t to, uint32_t was, float scale = 32767.0f);
};

}  // namespace easydaw
