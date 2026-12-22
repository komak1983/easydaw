// EasyDAW: the block the sound is computed by, two of Enaga's (128 frames, 2.67 ms).
//
// Enaga plays 64 frames at a time. Computed 64 at a time, a full song (every track at its full polyphony, every
// effect on) reads 319 KB of code and data a block, more than the unit's cache holds (L2, 256 KB): it was read again from
// the slow memory each block, as long as half the block's time. Twice the frames for the same reading, and the settings
// read half as often (docs/DEVELOPERS.md, "Long blocks"). The notes keep their place to 64 frames (Groove::play_second).
#pragma once

#include <stdint.h>

#include <enaga/app.hpp>

namespace easydaw {

constexpr uint32_t kHalfFrames = ENAGA_BLOCK_FRAMES;          // one of Enaga's blocks: the notes' grid
constexpr uint32_t kJobFrames = 2 * kHalfFrames;              // a job of the sound (app/ahead.hpp)
constexpr uint32_t kRenderFrames = 2 * kJobFrames;            // the most a track computes at once: a track ahead, two jobs (Groove::mix_track)

// A setting's glide, k of the way there every 64 frames: over a block of n frames (at 48 kHz), the same speed.
inline float eased(float k, uint32_t n) {
    if (n <= kHalfFrames) return k;
    const float k2 = k * (2.0f - k);
    return n <= kJobFrames ? k2 : n <= kJobFrames + kHalfFrames ? k + k2 - k * k2 : k2 * (2.0f - k2);
}

}  // namespace easydaw
