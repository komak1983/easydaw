// The global effects on the whole mix (F7, EFFETS): FILTRE (a DJ filter: low-pass one way, high-pass the other),
// TRITURE (crushed and driven), BEGAIE (a stutter: a short piece repeated). Audio context, but for init().
#pragma once

#include <cstdint>

namespace easydaw {

class MasterFx {
public:
    bool init();                 // the stutter's memory, from the heap: from the app's init()
    // filter -10 (dark) to 10 (thin), 0 off; crush and stutter 0 off to 10. sixteenth: a 16th note, in frames.
    void process(float *left, float *right, uint32_t frames, int filter, int crush, int stutter, float sixteenth);

private:
    static constexpr uint32_t kMemory = 2u * 48000u;   // 2 s kept, for the stutter
    float *memory_l_ = nullptr, *memory_r_ = nullptr;
    uint32_t write_ = 0;
    // BEGAIE
    int stutter_was_ = 0;
    uint32_t loop_start_ = 0, loop_length_ = 0, loop_at_ = 0;
    // FILTRE: a state-variable filter per side
    float ic1_[2] = {}, ic2_[2] = {};
    // TRITURE
    float held_[2] = {};
    int hold_count_ = 0;
};

// FLOU, the voices' blur: what is sent smeared by long all-passes into a dark, washing tail, as through frosted
// glass. Audio context, but for init().
class Blur {
public:
    bool init();                 // its memory, from the heap: from the app's init()
    // Adds the blur of in (the sends) to out.
    void process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t frames);

private:
    static constexpr int kStages = 4;
    struct Side {
        float *line[kStages] = {};
        uint32_t size[kStages] = {}, at[kStages] = {};
        float *tail = nullptr;
        uint32_t tail_size = 0, tail_at = 0;
        float low = 0.0f, drift = 0.0f;
    };
    Side side_[2];
    float process(Side &s, float x);
};

}  // namespace easydaw
