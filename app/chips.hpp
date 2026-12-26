// The unit's two spare processors (the C6748's PRUs: 186 MHz, whole numbers only, nothing of Enaga's runs on them) as effects:
// the song's reverb on the first; DUB and the voices' FLOU on the second (docs/DEVELOPERS.md, "The two chips").
//
// A chip works beside the sound: what goes in now comes out kLate samples (at 24 kHz) later, FLOU kBlurLate (a voice is computed
// four jobs in a row ahead: groove.cpp, work_ahead), always the same. Each effect
// has 8 slots of 64 samples each way in the main RAM; the chip works through those asked for, and writes nothing it wasn't
// asked to. One that doesn't answer in time is given up for good (ok() false): the groove then uses its own effects.
// On a PC (the tests, the web page) the same sums run in C, in place.
#pragma once
#include <cstdint>

#include "block.hpp"
#include "master.hpp"

namespace easydaw {
namespace chips {

constexpr uint32_t kSlots = 8, kSlot = 64, kLate = 2 * kSlot, kBlurLate = 4 * kSlot, kSets = 2;   // 5.3 and 10.7 ms

// (Once the app is open and silent: app.cpp, wake_chips.) The programs in place and started, then each tried on a click and its answer compared with the same sums done here.
bool start();
void stop();                                             // the app left: both held
bool awake();                                            // started, whoever answers
bool reverb_ok();
bool second_ok();                                        // (DUB and FLOU)
// For the journal: what start() found, the times a job was waited for, the longest wait (cycles), 0 or the effect that didn't answer; failed: 0 or
// where start() stopped (1-2 their clock, 3 and 7 one that never stops, 4-5 the shared RAM, 6 no memory, 9-11 a wrong answer: the reverb's, FLOU's, both).
struct Report { bool reverb, second; uint32_t waits, longest; int silent, failed; };
Report report();
// (measures and tests: the groove's own effects, as if no chip answered)
void give_up();

}  // namespace chips

// What goes to a chip and comes back: kSlots slots each way. client: which of its effects (chips.cpp).
struct ChipQueue {
    int32_t *in = nullptr, *out = nullptr, *ring = nullptr;   // (ring: the effect's own memory, but the reverb's: on the chip)
    void *sums = nullptr;                                // (a PC: the same sums' state)
    uint32_t asked = 0, from = 0;                        // (from: the first slot since it was rinsed)
    int client = 0, set = 0;                             // (set: which song's, chips.cpp)
    bool init(int which);
    bool again(uint32_t *at);
};

// The song's reverb, richer than Enaga's (HalfReverb): 16 lines, left and right apart, half the lines moving slowly.
constexpr int kReverbLines = 16;
struct ReverbSums {                                      // what tools/pru/chip_reverb.S does, in C
    int32_t *ring = nullptr;                             // 16384 words
    int32_t y[kReverbLines] = {};
    uint32_t head = 0, lfo[2] = {}, damp = 0, gain[kReverbLines] = {};
    void set(float decay_s, float damping);
    void run(const int32_t *in, int32_t *out, uint32_t n);
};
class ChipReverb {
public:
    bool init();
    void set(float decay_s, float damping);
    // Adds wet x the reverb of in to out (frames even, up to kRenderFrames).
    void process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames, float wet);
    void rinse();                                        // what it holds, gone (Groove::rinse: nobody hears it)
private:
    ChipQueue queue_;
    uint32_t at_ = 0;
    float was_[2] = {};
};
// The same reverb worked out by the DSP itself: slower, for the export's own (bounce.cpp), several at once.
class SlowReverb {
public:
    ~SlowReverb();
    SlowReverb() = default;
    SlowReverb(const SlowReverb &) = delete;
    SlowReverb &operator=(const SlowReverb &) = delete;
    bool init();
    bool ready() const { return sums_.ring != nullptr; }
    void set(float decay_s, float damping) { sums_.set(decay_s, damping); }
    void process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames, float wet);
private:
    ReverbSums sums_;
    int32_t late_[2 * chips::kLate] = {};
    float was_[2] = {};
};

// DUB (master.hpp: how it is played), its delay and its tape on the second chip.
class ChipDub {
public:
    bool init();
    void process(float *left, float *right, uint32_t frames, int choice, float beat);
    static constexpr int kRinses = 5;
    void rinse(int part);                                // what it holds, gone: kRinses calls, 0 first
    bool asleep() const { return !awake_ && tail_ == 0; }
    float long_repeat() const { return asleep() || steps_ <= 8.0f ? 0.0f : Dub::seconds_of(steps_, beat_); }   // (over a half: its seconds)
private:
    ChipQueue queue_;
    void ask();                                          // a slot is full
    uint32_t at_ = 0, tail_ = 0, since_ = 0, up_ = 0, wow_ = 0, flutter_ = 0;
    int choice_ = -1;
    float steps_ = 3.0f, beat_ = 0.5f, feedback_ = 0.0f, dub_ = 0.0f, low_[2][2] = {}, time_ = -1.0f, lateness_ = 0.0f, was_[2] = {}, held_[2] = {};
    bool awake_ = false, wet_ = false, rinsing_ = false;   // (wet_: something in its ring)
};

// FLOU, the blur of voice `slot` (0-2), on the second chip: put back right behind the voice, before the track's effects.
class ChipBlur {
public:
    bool init(int slot);
    void process(const float *in, float *out, uint32_t n);   // adds; n samples at 24 kHz
    bool ready(uint32_t n) const;                        // those n without waiting for the chip
    void rinse();
private:
    ChipQueue queue_;
    uint32_t at_ = 0;
};

}  // namespace easydaw
