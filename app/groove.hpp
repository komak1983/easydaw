// The groovebox's sound engine: the drum track's eight sounds, its 16-step pattern and the sequencer that plays it
// on the unit's clock.
//
// Two contexts use it (docs/api.md, "The two contexts"). The main context (keys, pads, drawing) changes the pattern
// and asks for hits; the audio context runs render(). They share only single words, each written by one side:
// the pattern rows and the hit requests by the main context, the playhead and the "fired" counters by audio.
#pragma once

#include <cstdint>

#include <enaga/clock.hpp>
#include <enaga/sequencer.hpp>

#include "drums.hpp"

namespace easydaw {

constexpr int kSteps = 16;

class Groove {
public:
    Groove();

    // ---- main context ----

    // The pattern: one 16-bit row per sound, bit n for step n.
    bool step(int sound, int step) const { return (rows_[sound] >> step) & 1u; }
    void set_step(int sound, int step, bool on);
    void toggle_step(int sound, int step) { set_step(sound, step, !this->step(sound, step)); }
    void clear_sound(int sound) { rows_[sound] = 0; }
    void load_default_beat();

    // Plays a sound now (a pad), velocity 1-127. render() starts it at its next block.
    void hit(int sound, int velocity);
    // Live recording put a hit on `step` just before it plays: the sequencer leaves that one out, since the pad
    // already played it. Applies to the next step the sequencer plays only.
    void skip_next(int sound, int step);

    // Times each sound has played (pad or sequencer), for the screen and LEDs to flash.
    uint32_t fired(int sound) const { return fired_[sound]; }
    // The step the sequencer played last, or -1 before the first after a start.
    int playhead() const { return playhead_; }
    void reset_playhead() { playhead_ = -1; }

    // ---- audio context ----

    // Adds the drums to left and right (frames <= ENAGA_BLOCK_FRAMES), starting the steps that fall in `ticks`
    // (from enaga::clock::ticks) on their own frame.
    void render(const enaga::clock::Tick *ticks, uint32_t tick_count, float *left, float *right, uint32_t frames);

private:
    void play_step(uint32_t index);
    void mix(float *left, float *right, uint32_t from, uint32_t to);

    // Main context writes:
    volatile uint16_t rows_[kSoundCount] = {};
    volatile uint32_t requests_[kSoundCount] = {};
    volatile uint8_t request_velocity_[kSoundCount] = {};
    volatile uint32_t skips_[kSoundCount] = {};
    volatile uint8_t skip_step_[kSoundCount] = {};
    // Audio context writes:
    volatile uint32_t fired_[kSoundCount] = {};
    volatile int playhead_ = -1;
    // Audio context only:
    uint32_t heard_[kSoundCount] = {}, skips_heard_[kSoundCount] = {};
    DrumVoice voices_[kSoundCount];
    enaga::seq::StepClock steps_;
};

}  // namespace easydaw
