// Recording a sound from the input for a drum pad. The recorder waits for a sound, records it, and stops by itself
// after it ends (or when asked); trim() then cuts the silence off both ends and evens the level.
//
// Two contexts: the main context arms, stops and cancels (counters it alone writes) and reads the result once the
// state is kDone; audio() runs process() and alone writes the state, the length and the level.
#pragma once

#include <cstdint>

namespace easydaw {

constexpr uint32_t kRecordMaxFrames = 2u * 48000u + 24000u;   // a drum's sound: 2.5 s at 48 kHz
constexpr uint32_t kVoiceMaxFrames = 6u * 48000u;              // the voice track's: 6 s
constexpr uint32_t kLoopMaxFrames = 16u * 48000u;              // a LOOPER loop: 4 bars at the slowest tempo (60), 16 s

// The room's hiss lowered where nothing is played (simon: loops piled up, each brings its own): to a fifth (-14 dB), not cut. Decided 10 ms
// at a time and ahead: open 10 ms before a sound, held 0.1 s, closed over 0.2 s, so neither an attack nor an end is touched.
class Gate {
public:
    static constexpr uint32_t kSees = 1440;            // frames past the one worked on that it needs, to open in time
    // The sound (x[i & mask], from `from`), and the room's energy a frame (Recorder::room; 0: not known, nothing is done).
    void begin(const float *x, uint32_t mask, uint32_t from, float room) {
        x_ = x, mask_ = mask, from_ = from, loud_ = over_ = room * kOver;
        known_ = 0, heard_ = -kHold - 2, node_ = 0, was_ = next_ = kLow;
    }
    void trust(bool on) { loud_ = on ? over_ : 0.0f; }   // (off: open from here on)
    // n frames in `buf`, `at` after `from` (in order, none again); `there`: how many the sound has so far.
    void apply(float *buf, uint32_t at, uint32_t n, uint32_t there);

    // Is a sound that loud far enough over the room (30 dB, its peak) for what is under it to be surely the room?
    static bool clear(float peak, float room) { return room > 0.0f && peak * peak > 1000.0f * room; }

private:
    static constexpr int kPiece = 480, kHold = 10;
    static constexpr float kLow = 0.2f, kFall = 0.923f, kOver = 8.0f;   // (9 dB over the room: a sound)
    void step(uint32_t there);
    const float *x_ = nullptr;
    uint32_t mask_ = 0, from_ = 0;
    float loud_ = 0.0f, over_ = 0.0f, was_ = 1.0f, next_ = 1.0f;     // (the level where piece node_ - 1 begins and ends)
    int known_ = 0, heard_ = 0, node_ = 0;
};

// Called every 0.1 s of sound gone through by what follows a take (Recorder::hush, trim, sound_start...): the app computes its sound there.
void set_breath(void (*with)(void *), void *of);
void breathe_now();

class Recorder {
public:
    enum State : int { kIdle, kWaiting, kRecording, kDone, kRolling };

    bool init();                          // the buffer, from the heap: call from the app's init()

    // ---- main context ----
    // Wait for a sound, then record it: at most `limit` frames (kLoopMaxFrames at most), ending once it has been
    // quiet for `quiet_end` frames. at_once: recording from now (the pad touched), ending once a sound has come and
    // gone quiet (or at the limit).
    void arm(uint32_t limit = kRecordMaxFrames, uint32_t quiet_end = 24000, bool at_once = false) {
        limit_ = limit < kLoopMaxFrames ? limit : kLoopMaxFrames;
        quiet_end_ = quiet_end;
        at_once_ = at_once;
        rolls_ = false;
        arms_ = arms_ + 1;                // written last: audio sees the limits with it
    }
    void stop() { stops_ = stops_ + 1; }  // end the recording now (kDone), or give up waiting (kIdle)
    void cancel() { cancels_ = cancels_ + 1; }
    // Armed but not yet seen by audio: waiting (not the last recording's kDone, still there until it is).
    State state() const { return arms_ != arms_seen_ ? kWaiting : State(state_); }
    float level() const { return level_; }            // the input's peak, 0-1, falling 20 dB in half a second
    float top() const { return arms_ == arms_seen_ ? top_ : 0.0f; }   // the strongest since it was armed (rolling: of the last seconds)
    static constexpr float kFull = 0.93f;             // as good as clipped (the built-in's low cut takes a little off a clipped peak)
    bool heard() const { return arms_ == arms_seen_ && heard_; }   // a sound came while recording (else: only noise)
    float progress() const { return float(length_) / float(limit_); }
    const float *data() const { return buffer_; }     // the recording, mono, once kDone
    uint32_t length() const { return length_; }

    // The LOOPER while the music plays (takes.hpp): recording on and on, the last kRing frames kept (21 s), until
    // cancel(). Frame n since roll() is ring()[n & (kRing - 1)] for the last kRing before rolled().
    static constexpr uint32_t kRing = 1u << 20;
    void roll() {
        limit_ = kLoopMaxFrames;
        rolls_ = true;
        arms_ = arms_ + 1;
    }
    bool rolling() const { return arms_ == arms_seen_ && state_ == kRolling; }
    const float *ring() const { return buffer_; }
    uint32_t rolled() const { return length_; }

    // How strong the room is, a frame (its energy): the quietest 0.1 s of the last minute or so, a take under way or not. 0: not known.
    float room() const { return room_; }
    void hush();                              // kDone: the hiss lowered between the sounds of the recording (Gate)
    void set_no_rumble(bool on) { no_rumble_ = on; rooms_ = rooms_ + 1; }   // the built-in microphone: its lowest sounds left out

    // ---- audio context ----
    void process(const float *in, uint32_t frames);   // in: interleaved stereo, as audio() gets it

private:
    __attribute__((always_inline)) inline void take_in(const float *in, uint32_t frames);   // (mono; both inside process(): the sound's code)
    __attribute__((always_inline)) inline void cut_rumble(float *x, uint32_t frames);
    __attribute__((always_inline)) inline void hear_room(const float *x, uint32_t frames);
    static constexpr uint32_t kPreroll = 480;         // 10 ms kept from before the sound started
    float *buffer_ = nullptr;
    float preroll_[kPreroll] = {};
    uint32_t preroll_at_ = 0;
    // Main context writes:
    volatile uint32_t arms_ = 0, stops_ = 0, cancels_ = 0;
    volatile uint32_t limit_ = kRecordMaxFrames, quiet_end_ = 24000;
    volatile bool at_once_ = false, rolls_ = false, no_rumble_ = false;
    volatile uint32_t rooms_ = 0;                     // (another input: the room is another)
    // Audio context writes:
    volatile int state_ = kIdle;
    volatile uint32_t length_ = 0;
    volatile float level_ = 0.0f, top_ = 0.0f;
    __attribute__((always_inline)) inline void meter(float peak, float top_keep) {
        const float was = level_ * 0.988f, top = top_ * top_keep;
        level_ = peak > was ? peak : was;
        top_ = peak > top ? peak : top;
    }
    volatile bool heard_ = false;                     // a sound has come since recording began
    volatile uint32_t arms_seen_ = 0;                 // the arms audio has acted on (written after the rest)
    // Audio context only:
    volatile float room_ = 0.0f;
    float rumble_[2] = {}, room_sum_ = 0.0f;
    uint32_t room_count_ = 0, rooms_heard_ = 0;
    uint32_t arms_heard_ = 0, stops_heard_ = 0, cancels_heard_ = 0, quiet_ = 0;

};

// Cuts a recording's silence off both ends and evens its level, into out (at most max frames): the frames kept.
// The start is where it first rises above a sixteenth of its peak (less 2 ms), the end where it last does (plus
// 30 ms); it is then scaled to a peak of 0.9, with a 2 ms fade in and a 20 ms fade out. 0 if it was silent.
// What comes before the sound (the hand, the time to begin: simon) is left out too when it is surely not of it; `head`: kept.
uint32_t trim(const float *in, uint32_t frames, float *out, uint32_t max, bool head = false);
// The same in four steps (step() until it is false), the app's main loop between them: a long take under a loaded song.
class Trim {
public:
    Trim() = default;
    Trim(const float *in, uint32_t frames, float *out, uint32_t max, bool head) : in_(in), out_(out), frames_(frames), max_(max), head_(head) {}
    bool step();
    uint32_t kept() const { return kept_; }
private:
    const float *in_ = nullptr;
    float *out_ = nullptr;
    uint32_t frames_ = 0, max_ = 0, from_ = 0, end_ = 0, kept_ = 0;
    int step_ = 0;
    bool head_ = false;
};

// Where the sound begins in a recording: past what was heard while getting ready (a noise as it starts, knocks), 5 ms before
// its first wave. 0: at once, or not sure. easy: a soft first sound well before the rest is passed too (KEY: DEBUT is put
// there, nothing is cut, the knob goes back to it).
uint32_t sound_start(const float *in, uint32_t frames, bool easy);
// Where it has died away, what comes after being knocks or a hand on its way to REC (easy: short noises, however strong): frames
// from the start. `frames`: at the end, or not sure.
uint32_t sound_end(const float *in, uint32_t frames, bool easy);
// That place on a notch of a knob of `notches` over the whole sound: the frames to take off its start (less than a notch)
// for `*notch` to fall exactly there.
uint32_t onto_notch(uint32_t start, uint32_t frames, uint32_t notches, int *notch);

// A LOOPER loop as played: from the moment recording began (its silence kept, so it stays in time), shifted by
// `shift` frames (more: silence put first; less: that much cut off the start), its quiet end cut (30 ms kept), evened
// to a peak of 0.9 with short fades. Into out (at most max frames): the frames kept, 0 if it was silent.
uint32_t keep_in_time(const float *in, uint32_t frames, float *out, uint32_t max, int32_t shift, float *gain = nullptr);   // (gain: the one it was given)

// A LOOPER loop: from where the sound starts (less 2 ms), as many whole beats (`beat` frames each, at least one)
// as come nearest to what was recorded from there, the rest silence; evened to a peak of 0.9, with short fades.
// Into out (at most max frames, then fewer beats): the frames kept, 0 if it was silent.
uint32_t fit_loop(const float *in, uint32_t frames, float *out, uint32_t max, uint32_t beat);

}  // namespace easydaw
