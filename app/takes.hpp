// EasyDAW: the LOOPER's takes while the music plays (simon, 22 Dec: play it as a professional looper).
//
// A take starts on a bar and lasts 1, 2 or 4 of them: the microphone rolls on and on in the recorder's ring, a take is only a
// piece of it, so the next one starts on the very bar the last one ends on, and a key pressed a little late loses nothing.
//   - Ended before its bar is over (the second half of it, or its first bar): it goes on to the bar's end, and its loop starts
//     right there. It is ready before that: what was played so far is put in place kReadyMs ahead, the rest as it comes.
//   - Ended in the first half of a bar: the bar before was the last one. The loop joins in, where it would be.
//   - A layer: what is played is added to the loop, a little behind the playhead, heard from its next round on.
//   - The sound as it was before the last take or layer is kept aside: flip() puts it back, or the new one again.
//
// Main context only, but for heard() (audio, where the block recorded is known). The app does what isn't sound (Host).
#pragma once

#include <cstdint>

#include "groove.hpp"
#include "recorder.hpp"

namespace easydaw {

// How many bars a take lasts, ended `done` bars after its start (1.0: a whole one). most: 4 at most, less when slow; three:
// the track has 3 bars (then 1 or 3, never 2 or 4: they would not go round with it).
int take_bars(double done, int most, bool three);
// The most a take can last.
int take_most(double bar_frames, bool three);
// The bars kept when the music stops there: all of them, but one barely begun.
int take_whole(double done, int most, bool three);

// Laid over a loop, take after take, it stays as loud as the louder of the two (simon: the loop went up at each round, until it was
// all signal), its peaks under kTop. By its energy over about 30 ms, so that what is laid where nothing was is as it was played.
struct Blend {
    static constexpr float kTop = 0.9f;
    static constexpr uint32_t kMost = 64;      // the frames of a step of it
    float was = -1.0f, more = 0.0f, sum = 0.0f, peak = 1.0f, k = 1.0f;
    void begin() { *this = Blend(); }
    // `mix` (n frames, kMost at most) what is there and what is laid over it (`in`, over `had`), brought to its level; `w`: how much
    // of that at its first frame and at its last (a take's fades).
    void hold(float *mix, const float *had, const float *in, uint32_t n, float w0, float w1);
};

// frames of `in` (gain times) laid over `loop`, their level going from `from` to `to`: the loop no louder for it (Blend).
void add_layer(float *loop, const float *in, uint32_t frames, float gain, float from, float to, Blend *blend);

class Takes {
public:
    struct Host {
        virtual void take_changes() = 0;                                       // the song is about to change (the undo list)
        virtual void take_lays(int row, uint32_t bar, int bars) = 0;           // that loop's notes: on that bar of the song, every `bars`
        virtual void take_done(int row, int id, bool layer) = 0;               // changed: one more thing to undo (id: flip)
        virtual void take_kept(int row, uint32_t frames) = 0;                  // its sound is whole: the card, the drawing
        virtual void take_empty(int row) = 0;                                  // nothing was heard: nothing changed
        virtual void breathe() = 0;                                            // a long copy: the sound's jobs meanwhile
    };
    enum State : int { kOff, kWait, kTake, kLayer, kTape, kPut };

    bool init(Groove *groove, Recorder *recorder, Host *host);
    void follow(Groove *groove);               // (mode song: the groove open, no take under way; another one: its loops are not the last take's)

    // ---- audio ----
    // The recorder has just taken `frames`; the first of them was played at `tick` of the song as it was heard, `late` frames after it
    // was sequenced.
    void heard(uint32_t frames, double tick, double ticks_a_frame, bool running, uint32_t late = Groove::kStepsLate + 2 * kHalfFrames);

    // ---- main context ----
    void listen(bool on);                      // the microphone rolls (REC lit on the LOOPER): a take can start on the bar just begun
    void start(int row, bool layer);           // from the next bar (or the one just begun); under way: the next one, seamless
    void replace() { if (state_ == kWait) layer_ = false; }
    void end();                                // no more (a take: at its bar; a layer: now)
    void unchain();                            // the next one not wanted after all (nor this one's end, if it was for it)
    bool ready() const { return made_ && state_ == kTake; }   // its loop is in place already
    void drop();                               // forgotten, nothing changed (once in place, or a layer: as end())
    // As a cassette (MODE SIMPLE; the LOOPER's K7): from now until let go, over what the loop had there, a loop of `bars` going round. It isn't heard
    // meanwhile; nothing is written before the end, so that keep false (barely touched) leaves all as it was. Put in place a little an
    // update (kPut: a whole loop at once held the main context too long under a loaded song); a pad held meanwhile waits, nothing lost.
    // Free: written where the tape was, frame by frame, at the speed it had (Groove::tape_place).
    struct Tape {
        int bars = 1, had = 1, first = 0;      // how long; how long its loop is now, and the bar it begins on
        bool free = false;
        float keep = 0.0f;                     // how much of what was there stays under the new sound (0: replaced, 1: added to)
    };
    void tape(int row, const Tape &how);
    void tape(int row) { tape(row, Tape()); }
    void regroup();                            // each loop back in its place on the bars (the tape no longer free)
    void tape_end(bool keep);
    void finish();                             // the music stops: what is there is kept, whole bars
    void update(uint32_t now_ms);

    State state() const { return state_; }
    bool on() const { return state_ != kOff; }
    bool working() const { return on() || fill_ || pitch_at_ < Groove::loop_pitches() || flip_; }
    int row() const { return row_; }
    int next_row() const { return next_; }
    bool ending() const { return end_ != kNever; }
    int most() const { return most_; }
    bool layer() const { return layer_; }      // (waiting: what is to come)
    float level() const { return recorder_->level(); }
    // Bars since it started (below 0: to wait), as heard now.
    double at() const {
        const Mark m = read();
        return m.running && start_ != kNever ? m.tick / kBarTicks - double(start_) : -1.0;
    }

    // The last take's sound: before it (undo), or it again. false: no longer there.
    bool can_flip(int id, bool back) const { return id != 0 && id == spare_id_ && back != spare_new_; }
    void flip();
    int spare_row() const { return spare_row_; }
    void forget(int row) { if (row == spare_row_) spare_id_ = 0; }   // that sound changed otherwise
    void forget_all();                         // another song: nothing under way any more
    // A take made another way (the music stopped): its pad's sound before, then that it changed (its id).
    void keep_aside(int row);
    int changed(int row, float gain);

private:
    static constexpr double kBarTicks = double(enaga::clock::sixteenth_ticks) * 16.0;
    static constexpr uint32_t kMask = Recorder::kRing - 1, kPiece = 8192, kHeldBack = Gate::kSees, kLayerFade = 480;
    static constexpr int kLoopSound = kRows + kVoiceTracks;   // (Groove::kSounds: the loops' first)
    static constexpr double kReadyMs = 450.0;  // the loop put in place that long before its bar
    static constexpr float kHeard = 0.02f;     // -34 dB: something was played (Recorder's)
    struct Mark { uint32_t frame = 0; double tick = 0.0, per = 0.0; bool running = false, playing = false; uint32_t half = 0, late = 0; };   // (playing: the microphone open or not; half: the job sequenced then)
    Mark read() const;
    static double frame_of(const Mark &m, double tick) { return double(m.frame) + (tick - m.tick) / m.per; }
    double bar_frames(const Mark &m) const { return kBarTicks / m.per; }
    void begin();
    void listen_to(uint32_t to);               // the loudest so far
    void make(const Mark &m, int bars);
    void fill(bool now = false);               // (now: without waiting for what the gate looks ahead at)
    void set_aside();
    bool aside() const { return aside_at_ >= spare_length_; }
    void lay_over(const Mark &m, uint32_t to, bool last);
    void close_layer(const Mark &m, uint32_t to);
    void turn_over();
    bool put_begin(uint32_t to);
    void put_some();
    bool put_free();
    void tape_over();
    void unhush(int row, uint32_t ms);
    void hush_mic() { if (recorder_->rolling()) recorder_->cancel(); }
    void measure();                            // how long a take can be now
    void rejoin(int row, double tick);
    void over();                               // this one is over: the next, or none
    bool last_note(int row, double tick, int *step, int32_t *at) const;
    void copy(float *to, uint32_t from, uint32_t count, uint32_t at, uint32_t whole, float gain);

    Groove *groove_ = nullptr;
    Recorder *recorder_ = nullptr;
    Host *host_ = nullptr;
    float *spare_ = nullptr;
    uint32_t now_ = 0;

    volatile uint32_t turn_ = 0;               // (audio writes the mark)
    Mark mark_;

    State state_ = kOff;
    bool listening_ = false, layer_ = false, made_ = false;
    int row_ = 0, next_ = -1, most_ = 4;
    bool three_ = false, next_layer_ = false, tape_ = false;
    int put_ = 0, later_row_ = -1;             // the tape: the step to do; the pad held since
    uint32_t put_at_ = 0, put_to_ = 0, put_whole_ = 0, put_round_ = 0, put_first_ = 0, put_count_ = 0, later_from_ = 0, later_to_ = 0;
    double put_bars_ = 0.0;
    Tape tape_how_, put_how_;
    double put_head_ = 0.0;                    // (free) where the tape is, in frames of the loop
    float put_last_[3] = {}, put_low_[4] = {};
    bool put_lay_ = false, put_aside_ = false, later_ended_ = false, later_keep_ = false;
    static constexpr int32_t kNever = 0x7fffffff;
    int32_t start_ = kNever, end_ = kNever;    // bars of the song
    uint32_t from_ = 0, seen_ = 0;             // frames: the first one, how far it was listened to
    Blend blend_;                              // (the cassette, or the layer)
    float peak_ = 0.0f, gain_[kRows] = {}, last_gain_ = 3.0f;

    Gate gate_, over_gate_;                    // a take's, a layer's (one may begin before the other is whole)
    bool fill_ = false;                        // a loop whose end is still to come
    int fill_row_ = 0;
    uint32_t fill_from_ = 0, fill_at_ = 0, fill_to_ = 0, fill_whole_ = 0;
    int unhush_ = -1;
    uint32_t unhush_at_ = 0;
    int pitch_row_ = 0;
    uint32_t pitch_at_ = 0xffffffffu;

    uint32_t over_ = 0, over_at_ = 0, over_was_ = 0;   // a layer: the next frame to add, its place in the loop, where it began
    int32_t over_round_ = kNever;

    int spare_row_ = -1, spare_id_ = 0, ids_ = 0;
    uint32_t spare_length_ = 0, aside_at_ = 0;
    float spare_gain_ = 0.0f;
    bool spare_new_ = false;                   // it holds the new sound (undone): to do again

    bool flip_ = false;
    uint32_t flip_ms_ = 0;
};

}  // namespace easydaw
