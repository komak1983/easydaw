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
    float level() const { return level_; }            // the input's peak in the last block, 0-1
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

    void set_no_rumble(bool on) { no_rumble_ = on; }   // the built-in microphone: its lowest sounds left out

    // ---- audio context ----
    void process(const float *in, uint32_t frames);   // in: interleaved stereo, as audio() gets it

private:
    __attribute__((always_inline)) inline void take_in(const float *in, uint32_t frames);   // (mono; both inside process(): the sound's code)
    __attribute__((always_inline)) inline void cut_rumble(float *x, uint32_t frames);
    static constexpr uint32_t kPreroll = 480;         // 10 ms kept from before the sound started
    float *buffer_ = nullptr;
    float preroll_[kPreroll] = {};
    uint32_t preroll_at_ = 0;
    // Main context writes:
    volatile uint32_t arms_ = 0, stops_ = 0, cancels_ = 0;
    volatile uint32_t limit_ = kRecordMaxFrames, quiet_end_ = 24000;
    volatile bool at_once_ = false, rolls_ = false, no_rumble_ = false;
    // Audio context writes:
    volatile int state_ = kIdle;
    volatile uint32_t length_ = 0;
    volatile float level_ = 0.0f;
    volatile bool heard_ = false;                     // a sound has come since recording began
    volatile uint32_t arms_seen_ = 0;                 // the arms audio has acted on (written after the rest)
    // Audio context only:
    float rumble_[2] = {};
    uint32_t arms_heard_ = 0, stops_heard_ = 0, cancels_heard_ = 0, quiet_ = 0;

};

// Cuts a recording's silence off both ends and evens its level, into out (at most max frames): the frames kept.
// The start is where it first rises above a sixteenth of its peak (less 2 ms), the end where it last does (plus
// 30 ms); it is then scaled to a peak of 0.9, with a 2 ms fade in and a 20 ms fade out. 0 if it was silent.
// What comes before the sound (the hand, the time to begin: simon) is left out too when it is surely not of it; `head`: kept.
uint32_t trim(const float *in, uint32_t frames, float *out, uint32_t max, bool head = false);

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
