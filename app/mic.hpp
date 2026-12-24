// EasyDAW: the input read without a hole while the processor is busy (simon, 23 Dec: a loop recorded with every track on is
// dirty, with none it is clean).
//
// The DMA fills two buffers of 64 frames in turn. Enaga 1.0 gives audio() the one the DMA isn't in when its interrupt runs.
// The input's last word comes just after the output's, whose end calls the interrupt: on time, the DMA is still at the end of
// the newest buffer and audio() gets the one before; a few thousand cycles late (a loop that can't be interrupted, another
// interrupt), it has gone on and audio() gets the newest. So each change from one to the other left a block out or gave one
// twice: about 80 breaks a second in a take, and no lost block counted anywhere.
//
// Here the two are read as one ring, 64 frames on at each call, always about kBehind frames behind the DMA: when the call
// comes no longer matters, up to 40 frames late. Enaga's own block tells which channels it takes (in: one of the two buffers,
// both its channels or one for both); when it is neither (the computer's sound by USB, the silence as the input changes, a
// PC), it is used as it is.
#pragma once

#include <stdint.h>

#include "block.hpp"
#include "loops.h"

namespace easydaw {

// The reading alone (host test: app/tests/mic.cpp): where in the ring, in frames.
class MicRing {
public:
    static constexpr uint32_t kFrames = 2 * kHalfFrames;
    static constexpr uint32_t kBehind = 20;    // frames between the end of what is read and the DMA
    // The first of the 64 frames to read now, dma being the next frame the DMA writes: 64 after the last ones, unless they
    // aren't all there yet or the DMA is about to write over them (audio() most of a block late: begun again).
    uint32_t next(uint32_t dma) {
        const uint32_t there = (dma + kFrames - from_) % kFrames;
        if (!going_ || there < kHalfFrames + 2 || there > kFrames - 4) {
            from_ = (dma + 2 * kFrames - kHalfFrames - kBehind) % kFrames;
            going_ = true;
            begun_++;
        }
        const uint32_t from = from_;
        from_ = (from_ + kHalfFrames) % kFrames;
        return from;
    }
    void stop() { going_ = false; }
    uint32_t begun() const { return begun_; }

private:
    uint32_t from_ = 0, begun_ = 0;
    bool going_ = false;
};

// audio(): Enaga's block in, the same or the ring's out.
class Mic {
public:
    const float *read(const float *in) {
#ifdef __TMS320C6X__
        const uint32_t kBytes = 2 * kHalfFrames * 4;
        // Enaga's DMA: channel 0 is the input's; its sets 64 and 65, linked in turn, keep where the two buffers are.
        const uint32_t a = set(64), b = set(65), at = set(0);
        const bool in_a = at - a < kBytes, in_b = at - b < kBytes;
        if ((!in_a && !in_b) || ((a | b) & 127u)) { ring_.stop(); return in; }   // (not the Enaga this was written for)
        drop(a, kBytes), drop(b, kBytes);
        const int32_t *const ring[2] = {reinterpret_cast<const int32_t *>(a), reinterpret_cast<const int32_t *>(b)};
        if (!same(in, ring[0], ring[1])) { ring_.stop(); return in; }
        uint32_t from = ring_.next((in_a ? at - a : at - b + kBytes) / 8);
        for (uint32_t i = 0; i < kHalfFrames;) {       // (the end of one buffer, then the start of the other)
            const uint32_t at = from % kHalfFrames, n = kHalfFrames - at < kHalfFrames - i ? kHalfFrames - at : kHalfFrames - i;
            easydaw_mic_words(ring[from / kHalfFrames] + 2 * at, out_ + 2 * i, n, left_, right_, kScale);
            i += n, from = (from + n) % MicRing::kFrames;
        }
        return out_;
#else
        return in;
#endif
    }

private:
#ifdef __TMS320C6X__
    static constexpr float kScale = 1.0f / 2147483648.0f;
    static uint32_t set(uint32_t n) { return *reinterpret_cast<const volatile uint32_t *>(0x01C04000u + 0x20u * n + 0x0Cu); }
    // The cache's copy of a buffer let go, so the DMA's words are read (as Enaga does for the one it gives). Not to be cut
    // in two by another interrupt's.
    static void drop(uint32_t from, uint32_t bytes) {
        volatile uint32_t *const bar = reinterpret_cast<volatile uint32_t *>(0x01844018u), *const count = bar + 1;
        __asm__ __volatile__("dint" ::: "memory");
        *bar = from;
        *count = bytes / 4;
        while (*count) {}
        __asm__ __volatile__("rint" ::: "memory");
    }
    // Is in one of the two buffers? Looked at on 4 frames in the middle, where the DMA is not now. The channels found last
    // first; silence says nothing (they stay).
    bool same(const float *in, const int32_t *a, const int32_t *b) {
        for (int turn = 0; turn < 4; turn++) {
            const int l = turn == 0 ? left_ : turn == 3 ? 1 : 0, r = turn == 0 ? right_ : turn == 1 ? 1 : l;
            bool as_a = true, as_b = true;
            for (int i = 2 * 30; i < 2 * 34; i += 2) {
                as_a = as_a && in[i] == float(a[i + l]) * kScale && in[i + 1] == float(a[i + r]) * kScale;
                as_b = as_b && in[i] == float(b[i + l]) * kScale && in[i + 1] == float(b[i + r]) * kScale;
            }
            if (as_a || as_b) { left_ = l, right_ = r; return true; }
        }
        return false;
    }
    float out_[2 * kHalfFrames];
    int left_ = 0, right_ = 1;
#endif
    MicRing ring_;
};

}  // namespace easydaw
