#include "groove.hpp"

#include <initializer_list>

#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

// Where each sound sits, left (0) to right (1), and its level in the mix.
constexpr float kPan[kSoundCount] = {0.5f, 0.5f, 0.45f, 0.62f, 0.62f, 0.35f, 0.65f, 0.4f};
constexpr float kLevel[kSoundCount] = {0.9f, 0.7f, 0.55f, 0.5f, 0.45f, 0.7f, 0.7f, 0.45f};

// A first beat, so PLAY makes music at once: four on the floor, a snare on 2 and 4, eighth-note hats.
constexpr uint16_t bits(std::initializer_list<int> steps) {
    uint16_t r = 0;
    for (int s : steps) r = uint16_t(r | (1u << s));
    return r;
}

}  // namespace

Groove::Groove() {
    for (int s = 0; s < kSoundCount; s++) voices_[s].set_sound(Sound(s));
    steps_.set(enaga::clock::sixteenth, kSteps, 0.5f);
    load_default_beat();
}

void Groove::load_default_beat() {
    for (int s = 0; s < kSoundCount; s++) rows_[s] = 0;
    rows_[kKick] = bits({0, 4, 8, 12});
    rows_[kSnare] = bits({4, 12});
    rows_[kHatClosed] = bits({0, 2, 4, 6, 8, 10, 12, 14});
}

void Groove::set_step(int sound, int step, bool on) {
    const uint16_t bit = uint16_t(1u << step);
    rows_[sound] = on ? uint16_t(rows_[sound] | bit) : uint16_t(rows_[sound] & ~bit);
}

void Groove::hit(int sound, int velocity) {
    request_velocity_[sound] = uint8_t(velocity);
    requests_[sound] = requests_[sound] + 1;   // written last: audio sees the velocity with it
}

void Groove::skip_next(int sound, int step) {
    skip_step_[sound] = uint8_t(step);
    skips_[sound] = skips_[sound] + 1;
}

void Groove::play_step(uint32_t index) {
    playhead_ = int(index);
    for (int s = 0; s < kSoundCount; s++) {
        bool skip = false;
        const uint32_t skips = skips_[s];
        if (skips != skips_heard_[s]) {         // a skip asked for: it is for this step or none
            skips_heard_[s] = skips;
            skip = skip_step_[s] == index;
        }
        if (skip || !((rows_[s] >> index) & 1u)) continue;
        if (s == kHatClosed) voices_[kHatOpen].choke();
        voices_[s].trigger(index % 4 == 0 ? 1.0f : 0.85f);   // a little accent on the beats
        fired_[s] = fired_[s] + 1;
    }
}

void Groove::mix(float *left, float *right, uint32_t from, uint32_t to) {
    if (to <= from) return;
    const uint32_t n = to - from;
    for (int s = 0; s < kSoundCount; s++) {
        if (!voices_[s].active()) continue;
        float mono[ENAGA_BLOCK_FRAMES] = {};
        voices_[s].render_add(mono, n);
        const float l = kLevel[s] * (1.0f - kPan[s]) * 1.4f, r = kLevel[s] * kPan[s] * 1.4f;
        for (uint32_t i = 0; i < n; i++) {
            left[from + i] += mono[i] * l;
            right[from + i] += mono[i] * r;
        }
    }
}

void Groove::render(const enaga::clock::Tick *ticks, uint32_t tick_count, float *left, float *right,
                    uint32_t frames) {
    // Pads first: they start at the top of the block.
    for (int s = 0; s < kSoundCount; s++) {
        const uint32_t asked = requests_[s];
        if (asked == heard_[s]) continue;
        heard_[s] = asked;
        if (s == kHatClosed) voices_[kHatOpen].choke();
        voices_[s].trigger(0.35f + 0.65f * float(request_velocity_[s]) * (1.0f / 127.0f));
        fired_[s] = fired_[s] + 1;
    }

    // Then the steps, each on its own frame: render up to it, start it, carry on.
    enaga::seq::Step due[32];
    const uint32_t count = steps_.steps(ticks, tick_count, due, 32);
    uint32_t done = 0;
    for (uint32_t k = 0; k < count; k++) {
        const uint32_t at = due[k].frame < frames ? due[k].frame : frames - 1;
        mix(left, right, done, at);
        if (at > done) done = at;
        play_step(due[k].index);
    }
    mix(left, right, done, frames);
}

}  // namespace easydaw
