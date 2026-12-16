// The voice track's sound: a recording played in pieces. In CHOP mode each pad plays a slice of it (cut where the
// sounds start); in MELODY mode each pad plays the whole of it at a note of the scale. Audio context, but for
// find_slices (main context).
#pragma once

#include <cstdint>

namespace easydaw {

// One playing piece of the recording.
class SliceVoice {
public:
    // Plays frames from..to of data (at most *length, read again each block: 0 stops it), `ratio` times as fast
    // (2 an octave up), through a low-pass (filter 1 open to 0 dull).
    void start(const float *data, const volatile uint32_t *length, float from, float to, float ratio, float velocity,
               float filter);
    void render_add(float *out, uint32_t frames);
    bool active() const { return active_; }
    uint32_t age() const { return age_; }

private:
    const float *data_ = nullptr;
    const volatile uint32_t *length_ = nullptr;
    float position_ = 0.0f, end_ = 0.0f, ratio_ = 1.0f, velocity_ = 1.0f;
    float lp_g_ = 0.0f, lp1_ = 0.0f, lp2_ = 0.0f;
    bool active_ = false;
    uint32_t age_ = 0;
};

// Where to cut a recording of `frames` into `count` slices: starts[0] is 0, the rest ascending, each where a
// sound starts (a jump in its level), the strongest first; with too few of those, the longest slices are halved.
void find_slices(const float *data, uint32_t frames, uint32_t *starts, int count);

}  // namespace easydaw
