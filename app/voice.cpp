#include "voice.hpp"
#include "block.hpp"
#include "fast.hpp"
#include "temp.hpp"
#include "loops.h"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

// The voices are worked out at half the rate (24 kHz, simon: optimised to the most; brought to 48 kHz by Groove::mix_voice).
// kRate: the voice's own frames (times, filters, the comb); the recordings stay at 48 kHz (kSoundRate: places in them).
constexpr float kRate = 0.5f * float(ENAGA_SAMPLE_RATE);
constexpr float kSoundRate = float(ENAGA_SAMPLE_RATE);
constexpr float kSoundPerFrame = kSoundRate / kRate;   // (a ratio of 1, the sound as recorded: 2 of its frames a voice's frame)
constexpr uint32_t kHop = 240;             // the level is measured every 5 ms
constexpr uint32_t kMaxHops = 6u * 48000u / kHop + 1;
constexpr uint32_t kMinGap = 20;           // slices at least 100 ms apart

float magnitude(float x) { return x < 0.0f ? -x : x; }

}  // namespace

EASYDAW_STEP_CODE void SliceVoice::start(const float *data, const volatile uint32_t *length, float from, float to, float ratio,
                       float velocity, float filter, float grain, float cloud, bool reverse, float robot,
                       const VoiceShape &shape) {
    data_ = data;
    length_ = length;
    position_ = from;
    end_ = to;
    start_ = from;
    reverse_ = reverse && grain <= 0.0f;
    if (reverse_) position_ = to;
    ring_phase_ = 0.0f;
    robot_hz_ = shape.robot_hz;
    pitch_ = shape.pitch, pitch_count_ = shape.pitch_count, pitch_last_ = 0.0f;
    fade_in_ = 0.0f;
    fade_step_ = 1.0f / (enaga::dsp::clamp(shape.attack, 0.0005f, 2.0f) * kRate);   // (never a click: 4 ms at least, voice_attack; less for a loop that begins at 0)
    fall_ = 1.0f / (enaga::dsp::clamp(shape.release, 0.005f, 4.0f) * kRate);
    // DOUCEUR: a gentle low-pass, from none (0) to about 2 kHz (1).
    const float soft = enaga::dsp::clamp(shape.soft, 0.0f, 1.0f);
    soft_g_ = soft <= 0.0f ? 0.0f : 1.0f - enaga::dsp::exp(-2.0f * enaga::dsp::pi * (16000.0f * enaga::dsp::exp2(-3.0f * soft)) / kRate);
    soft_ = 0.0f;
    scatter_ = shape.scatter;
    const int32_t gate = shape.once > 0 ? shape.once : shape.gate;
    once_ = shape.once > 0;
    gate_ = gate > 0 ? (gate + 1) / 2 : gate;          // (given at 48 kHz)
    released_ = false;
    out_fade_ = 1.0f;
    brake_set_ = 0, brake_ = 0.0f, speed_left_ = 1.0f;
    looping_ = shape.loop && grain <= 0.0f;
    away_ = swing_ = 0.0f;
    hand_ = 0, hand_want_ = 0.0f;
    level_was_ = was_to_ = -1.0f;
    dip_ = 0, dip_gain_ = 1.0f;
    seam_ = enaga::dsp::clamp(shape.seam, 0.001f, 0.5f) * kSoundRate;   // (in the sound's frames)
    ratio_ = ratio * kSoundPerFrame;
    robot_ = -1.0f;                    // (ROBOT: once the pitch and where it starts are known)
    set_robot(robot);
    robot_heard_ = robot_;
    comb_d_ = comb_target_;
    velocity_ = velocity;
    filter_ = filter;
    soft_set_ = soft;
    if (filter >= 0.999f) {
        lp_g_ = 0.0f;
    } else {
        const float hz = 150.0f * enaga::dsp::exp2(7.0f * enaga::dsp::clamp(filter, 0.0f, 1.0f));
        lp_g_ = 1.0f - enaga::dsp::exp(-2.0f * enaga::dsp::pi * hz / kRate);
    }
    lp1_ = lp2_ = 0.0f;
    age_ = 0;
    active_ = data && *length > 1 && to > from;
    grain_ = enaga::dsp::clamp(grain, 0.0f, 1.0f);
    grain_dir_ = 1.0f;
    cloud_ = enaga::dsp::clamp(cloud, 0.0f, 1.0f);
    grain_size_ = enaga::dsp::clamp(shape.size, 0.25f, 4.0f);
    if (grain_ > 0.0f) {
        // The cursor starts at DEBUT (backwards: at the end) and moves on slower the more GRAIN, standing still at
        // 10: the cloud stays on that spot. It waits at the end until the note is let go.
        grain_dir_ = reverse ? -1.0f : 1.0f;
        const float still = 1.0f - grain_;
        speed_ = ratio_ * 0.5f * still * still;
        cursor_ = reverse ? to : from;
        grain_frames_ = grain_length(grain_, grain_size_);
        start_grains();
    }
}

float SliceVoice::grain_length(float grain, float size) { return kRate * (0.2f - 0.12f * grain) * size; }   // 200 to 80 ms

// Turned while it sounds. In small steps: 0 to full in 50 ms.
EASYDAW_SMALL_CODE void SliceVoice::robot_to(float robot, uint32_t frames) {
    const float most = float(frames) * (1.0f / 1200.0f), off = robot - robot_;
    set_robot(off > most ? robot_ + most : off < -most ? robot_ - most : robot);
}

EASYDAW_SMALL_CODE void SliceVoice::grains_to(float grain, float cloud) {
    cloud_ = cloud;                            // (each grain as it is drawn)
    if ((grain > 0.0f) != (grain_ > 0.0f)) {   // from the sound going round to its grains, or back: from the same place, over a dip of 4 ms
        if (dip_ != 1) dip_ = 1;
        if (dip_gain_ > 0.0f) return;
        hand_ = 0, was_to_ = -1.0f;
        if (grain > 0.0f) {
            cursor_ = position_ < start_ ? start_ : position_ > end_ ? end_ : position_;
            grain_dir_ = reverse_ ? -1.0f : 1.0f;
            reverse_ = looping_ = false;
            grain_frames_ = grain_length(grain, grain_size_);
        } else {
            position_ = cursor_ < start_ ? start_ : cursor_ > end_ ? end_ : cursor_;
            reverse_ = grain_dir_ < 0.0f;
            looping_ = true;
        }
        grain_ = grain;
        if (grain > 0.0f) start_grains();
        dip_ = 2;
    }
    if (grain <= 0.0f) return;
    grain_ = grain;
    speed_ = ratio_ * 0.5f * (1.0f - grain) * (1.0f - grain);
    const float to = grain_length(grain, grain_size_), k = to / grain_frames_;
    if (k == 1.0f) return;
    // The grains' length: each where it is in its window and in the sound (the wave goes on). One that would leave the sound: later, at the next ones.
    const float top = float(*length_) - 2.0f;
    float from[kGrains];
    for (int g = 0; g < kGrains; g++) {
        from[g] = grain_from_[g] + grain_at_[g] * (1.0f - k) * grain_rate_[g];
        const float last = from[g] + to * grain_rate_[g];
        if (from[g] < 0.0f || from[g] > top || last < 0.0f || last > top) return;
    }
    for (int g = 0; g < kGrains; g++) grain_from_[g] = from[g], grain_at_[g] *= k;
    grain_frames_ = to;
}

// The four grains anew, a quarter of a grain apart.
void SliceVoice::start_grains() {
    grain_key_ = uint32_t(int32_t(random() * 2.0e9f)) | 1u;
    for (int g = 0; g < kGrains; g++) {
        grain_at_[g] = float(g) * grain_frames_ / float(kGrains), grain_turn_[g] = 0;
        new_grain(g, cursor_);
    }
}

// A place in a sound, in frames, as the sample player counts it (32.32 fixed point); never negative here.
static inline int64_t fixed_frames(float p) {
    const uint32_t whole = uint32_t(p);
    return (int64_t(whole) << 32) | int64_t(uint32_t((p - float(whole)) * 4294967296.0f));
}

// n frames of a sound from `pos` on, `step` frames apart (below 0: backwards), read by Enaga's sample player
// (pipelined on the unit; a loop of ours with its guards cost about 45 cycles a frame). Every frame it reads must
// lie inside the sound: the callers take this way only away from the ends and from where a loop goes round.
static void read_run(const float *data, uint32_t length, float pos, float step, float *buf, uint32_t n) {
    enaga_sample sound = {const_cast<float *>(data), length, 1, uint32_t(ENAGA_SAMPLE_RATE), nullptr};
    enaga_sample_player reader;
    enaga_sample_player_start(&reader, &sound, 0, 0, step < 0.0f);
    reader.position = fixed_frames(pos);
    enaga_sample_player_render(&reader, buf, nullptr, int(n), step < 0.0f ? -step : step);
}

float SliceVoice::robotize(float s) {
    if (fade_in_ < 1.0f) {                     // the attack
        s *= fade_in_;
        fade_in_ += fade_step_;
    }
    if (soft_g_ > 0.0f) {
        soft_ += soft_g_ * (s - soft_);
        s = soft_;
    }
    if (robot_ <= 0.0f) return s;
    robot_block(&s, 1);
    return s;
}

// ROBOT (0 off to 1): the voice through a comb tuned to a pitch (VOIX ROBOT: about 40 to 300 Hz), its echoes
// ringing longer as it goes up, and a gentle wobble of its level at half that pitch: a robot that sings, smooth
// (no more held samples: they chopped it).
void SliceVoice::set_robot(float robot) {
    robot = enaga::dsp::clamp(robot, 0.0f, 1.0f);
    if (robot == robot_) return;
    if (robot_ <= 0.0f && robot > 0.0f) {      // (turned on: the comb starts empty)
        for (float &x : comb_) x = 0.0f;
        comb_at_ = 0;
    }
    robot_ = robot;
    comb_fb_ = 0.55f + 0.4f * robot_;
    robot_pitch();
}

// The comb's length: the sound's own pitch where it is playing (as played: HAUTEUR), or 110 Hz; times VOIX ROBOT.
void SliceVoice::robot_pitch() {
    float hz = 110.0f;
    if (pitch_ != nullptr && pitch_count_ > 0) {
        const float at = grain_ > 0.0f ? cursor_ : position_;
        uint32_t i = uint32_t((at > 0.0f ? at : 0.0f) * (1.0f / float(kPitchHop)));
        i = i < pitch_count_ ? i : pitch_count_ - 1;
        if (pitch_[i] > 0) pitch_last_ = float(pitch_[i]);
        if (pitch_last_ > 0.0f) hz = 4.0f * kRate / pitch_last_ * (ratio_ > 0.01f ? ratio_ : 0.01f);
    }
    hz *= robot_hz_;
    const float d = kRate / (hz > 20.0f ? hz : 20.0f);
    comb_target_ = d < 16.0f ? 16.0f : d > float(kComb - 4) ? float(kComb - 4) : d;
    ring_step_ = 0.5f * hz / kRate;
}

void SliceVoice::robot_block(float *buf, uint32_t n) {
    if (n > 1) robot_pitch();                  // (each block; robotize()'s one sample at a time: as it was)
    const float fb = comb_fb_, gain = (1.0f - fb) * 1.6f, mix = robot_ < 0.5f ? robot_ * 2.0f : 1.0f, rs = ring_step_;
    const float d0 = comb_d_, d1 = d0 + (comb_target_ - d0) * eased(0.3f, 2 * n), dd = (d1 - d0) / float(n);   // the length glides
    if (robot_heard_ != robot_) {
        if (n > 1) { robot_glide(buf, n, dd); return; }
        robot_heard_ = robot_;
    }
    uint32_t at = comb_at_;
    float state[2] = {d0, ring_phase_};        // (the voice kept under its ringing; reads >= 16 back: loops.ti.c)
    easydaw_robot(buf, n, comb_, kComb - 1, &at, state, dd, fb, gain, mix, rs);
    comb_d_ = d1, comb_at_ = at, ring_phase_ = state[1];
}

// ROBOT being turned: each frame a little further, from what was heard to where it is now (a step a block ticked).
EASYDAW_SMALL_CODE void SliceVoice::robot_glide(float *buf, uint32_t n, float dd) {
    float state[2] = {comb_d_, ring_phase_}, robot = robot_heard_;
    const float by = (robot_ - robot) / float(n);
    uint32_t at = comb_at_;
    for (uint32_t i = 0; i < n; i++) {
        robot += by;
        const float fb = 0.55f + 0.4f * robot;
        easydaw_robot(buf + i, 1, comb_, kComb - 1, &at, state, dd, fb, (1.0f - fb) * 1.6f, robot < 0.5f ? robot * 2.0f : 1.0f, ring_step_);
    }
    comb_d_ = state[0], comb_at_ = at, ring_phase_ = state[1], robot_heard_ = robot_;
}

// YIN, light: the sound a quarter as fast (four frames averaged), a 16 ms window, periods 1.3 to 16 ms (60 to 750 Hz).
void find_pitch(const float *x, uint32_t n, uint16_t *out, uint32_t count) {
    constexpr uint32_t kWin = 192, kMin = 16, kMax = 200;   // (in quarter-rate frames: 12 kHz)
    float lo[kWin + kMax + 1], diff[kMax + 1], dist[kMax];
    for (uint32_t h = 0; h < count; h++) {
        out[h] = 0;
        const uint32_t start = h * kPitchHop;
        if (start + 4 * (kWin + kMax + 1) >= n) continue;
        float energy = 0.0f;
        for (uint32_t j = 0; j < kWin + kMax + 1; j++) {
            const float *p = x + start + 4 * j;
            lo[j] = 0.25f * (p[0] + p[1] + p[2] + p[3]);
            energy += j < kWin ? lo[j] * lo[j] : 0.0f;
        }
        if (energy < float(kWin) * 1e-5f) continue;          // silence: no pitch
        float sum = 0.0f;
        uint32_t best = 0;
        easydaw_pitch_diffs(lo, kWin, dist, kMax);
        for (uint32_t tau = 1; tau <= kMax; tau++) {
            const float d = dist[tau - 1];
            sum += d;
            diff[tau] = sum > 0.0f ? d * float(tau) / sum : 1.0f;   // the cumulative mean normalised difference
            if (tau > kMin + 1 && best == 0 && diff[tau - 1] < 0.2f && diff[tau - 1] <= diff[tau] && diff[tau - 1] <= diff[tau - 2])
                best = tau - 1;
        }
        if (best == 0) continue;                              // a breath, a noise: none
        const float a = diff[best - 1], b = diff[best], c = diff[best + 1], den = a - 2.0f * b + c;
        const float exact = float(best) + (den > 1e-6f ? 0.5f * (a - c) / den : 0.0f);   // between two lags
        const float quarter = exact * 16.0f;                  // quarter-rate frames to quarters of a frame (x4, x4)
        out[h] = uint16_t(quarter > 65535.0f ? 65535.0f : quarter);
    }
}

float SliceVoice::random() {
    seed_ = seed_ * 1664525u + 1013904223u;
    return float(int32_t(seed_ >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
}

float SliceVoice::read(float at) const {
    const uint32_t length = *length_;
    if (length < 2) return 0.0f;
    if (at < 0.0f) at = 0.0f;
    if (at > float(length - 2)) at = float(length - 2);
    const uint32_t i = uint32_t(at);
    const float t = at - float(i);
    return data_[i] + (data_[i + 1] - data_[i]) * t;
}

// A grain drawn: from where in the sound, how fast. Its chance goes by its place in the cloud (its slot and turn), not by when it is
// asked for: turned back by SCRATCH, the cloud is the one just heard, and forward the one to come.
void SliceVoice::new_grain(int g, float cursor) {
    uint32_t h = (uint32_t(grain_turn_[g]) * uint32_t(kGrains) + uint32_t(g)) * 2654435761u ^ grain_key_;
    auto chance = [&h]() { h ^= h >> 15, h *= 2246822519u, h ^= h >> 13, h *= 3266489917u, h ^= h >> 16; return float(int32_t(h)) * (1.0f / 2147483648.0f); };   // -1 to 1
    const float from = cursor + cloud_ * 0.12f * kSoundRate * chance();   // up to 120 ms either way
    const float rate = grain_dir_ * ratio_ * enaga::dsp::semitones(cloud_ * scatter_ * chance());   // up to `scatter` semitones off
    // Whole within the sound: past an end, it read the same few frames again block after block, a crackle at each.
    const float top = float(*length_) - 2.0f, span = grain_frames_ * rate, low = span < 0.0f ? -span : 0.0f, high = span > 0.0f ? top - span : top;
    const float in = from > high ? high : from;
    grain_from_[g] = in < low ? low : in, grain_rate_[g] = rate;
}

// SCRATCH on a sound in grains (simon: the hand on the sound he hears, its cloud with it): the whole cloud is the record. How
// fast it turns over the next n frames (1 as it plays, below 0 backwards); its level at their end in *level (still: silent).
EASYDAW_SMALL_CODE float SliceVoice::turn_grains(uint32_t n, float *level) {
    constexpr float kFollow = 1.0f / 900.0f, kMost = 4.0f, kStill = 0.02f;   // (as render_hand, a little softer: its speed is even over a block)
    const float want = hand_want_ * (kRate / kSoundRate);
    if (!hand_) hand_ = 1, hand_speed_ = 1.0f, hand_gain_ = 1.0f, hand_at_ = 0.0f, hand_from_ = 1.0f / kFollow - want, hand_still_ = 0;
    if (want != 0.0f) {
        if (hand_ == 2) hand_ = 1, hand_from_ = hand_at_ + hand_speed_ / kFollow - want;
        hand_last_ = want, hand_still_ = 0;
    } else {
        hand_still_ += n;                      // (going through 0 is no letting go: 60 ms there is)
        if (hand_still_ > 1440) hand_ = 2;
    }
    float turned;
    if (hand_ == 1) {
        float at[ENAGA_BLOCK_FRAMES], state[2] = {hand_at_, hand_speed_};
        easydaw_hand_pull(at, n, state, hand_from_ + hand_last_, kFollow, kMost);
        turned = (state[0] - hand_at_) / float(n), hand_at_ = state[0], hand_speed_ = state[1];
    } else {                                   // let go: back to its own speed, from there
        const float now = 1.0f + (hand_speed_ - 1.0f) * enaga::dsp::exp2(-float(n) * (1.4427f / 480.0f));
        turned = 0.5f * (hand_speed_ + now), hand_at_ += turned * float(n), hand_speed_ = now;
        if (now > 0.996f && now < 1.004f) hand_ = 0;
    }
    const float power = hand_speed_ * hand_speed_;
    *level = hand_ ? power / (power + kStill) : 1.0f;
    return turned;
}

// Grains (NUAGE): a block at a time, each grain its own short loop with its state in locals (no window computed per
// sample: straight pieces of it; the sound's length read once a block), then the cursor, the release, and finish() as the others.
// Was the heaviest part of KEY (about a third of the unit's time with a few notes): per sample, per grain, a cosine,
// a guarded read through a volatile length, and the members reloaded around each write to out.
void SliceVoice::render_grains(float *out, uint32_t frames) {
    const uint32_t length = *length_;
    if (length < 2) { active_ = false; return; }
    const float top = float(length) - 2.0f, end = end_ < float(length) - 1.0f ? end_ : float(length) - 1.0f;
    const float gf = grain_frames_, inv_gf = 1.0f / gf;
    const bool held = gate_ != 0 || released_;           // a gate: it lasts as the note does, the cursor waiting
    const float reach = gf * ratio_;                     // a grain's span of the sound
    enaga_sample sound = {const_cast<float *>(data_), length, 1, uint32_t(ENAGA_SAMPLE_RATE), nullptr};
    uint32_t done = 0;
    while (done < frames && active_) {
        const uint32_t n = frames - done < ENAGA_BLOCK_FRAMES ? frames - done : ENAGA_BLOCK_FRAMES;
        float buf[ENAGA_BLOCK_FRAMES] = {}, spare[ENAGA_BLOCK_FRAMES];   // (spare: the player's other side, unused)
        const bool hand = hand_ || hand_want_ != 0.0f;
        const float level_was = hand_ ? hand_gain_ : 1.0f;
        float level_now = 1.0f;
        const float turn = hand ? turn_grains(n, &level_now) : 1.0f;   // (SCRATCH: the cloud's own speed)
        for (int g = 0; g < kGrains; g++) {
            uint32_t i = 0;
            while (i < n) {
                if (grain_at_[g] >= gf) {
                    grain_at_[g] -= gf, grain_turn_[g]++;
                    new_grain(g, cursor_);
                } else if (grain_at_[g] < 0.0f) {          // (turned back: the one before it)
                    grain_at_[g] += gf, grain_turn_[g]--;
                    const float back = cursor_ - grain_dir_ * speed_ * gf;
                    new_grain(g, back < start_ ? start_ : back > end ? end : back);
                }
                float at = grain_at_[g];
                const float from = grain_from_[g], rate = grain_rate_[g] * turn, room = turn > 0.0f ? gf - at : at, pace = turn < 0.0f ? -turn : turn;
                uint32_t m = n - i;
                if (room < float(m) * pace) m = uint32_t(room / pace) + 1;
                m = m > n - i ? n - i : m;
                // A stretch of one grain, in one call of Enaga's sample player (pipelined on the unit: a loop of ours
                // cost 55 cycles a frame, four grains a voice): the sound read at the grain's rate and added with its
                // level going in a straight line from the window's height here to its height at the stretch's end
                // (a block at most: the Hann window in 15 straight pieces or more).
                float p0 = from + at * grain_rate_[g];
                p0 = p0 < 0.0f ? 0.0f : p0 > top ? top : p0;
                const float to = at + float(m) * turn, x0 = at * inv_gf, x1 = to * inv_gf;
                const float s0 = sin01_flat(0.5f * (x0 < 1.0f ? x0 : 1.0f)), s1 = sin01_flat(0.5f * (x1 < 0.0f ? 0.0f : x1 < 1.0f ? x1 : 1.0f));
                enaga_sample_player reader;
                enaga_sample_player_start(&reader, &sound, 0, 0, rate < 0.0f);
                reader.position = fixed_frames(p0);
                reader.fresh = 0;
                reader.gain_l = reader.gain_r = s0 * s0;
                enaga_sample_player_render_add(&reader, buf + i, spare + i, int(m), rate < 0.0f ? -rate : rate, s1 * s1, s1 * s1);
                grain_at_[g] = to;
                i += m;
            }
        }
        if (hand) {
            const float by = (level_now - level_was) / float(n);
            for (uint32_t i = 0; i < n; i++) buf[i] *= level_was + by * float(int32_t(i));
            hand_gain_ = level_now;
        }
        // The cursor: on through the sound (it waits near the end while the note is held).
        if (grain_dir_ > 0.0f) {
            const float last = held ? (end - reach > start_ ? end - reach : start_) : end;
            if (cursor_ < last || turn < 0.0f) cursor_ += speed_ * turn * float(n);
            else if (!held) active_ = false;
            if (turn < 0.0f && cursor_ < start_) cursor_ = start_;        // (turned back: no further than where it began)
        } else {
            const float first = held ? (start_ + reach < end ? start_ + reach : end) : start_;
            if (cursor_ > first || turn < 0.0f) cursor_ -= speed_ * turn * float(n);
            else if (!held) active_ = false;
            if (turn < 0.0f && cursor_ > end) cursor_ = end;
        }
        // The level (the four windows sum to 2) and the release.
        const float level = 0.5f * velocity_;
        const float f = easydaw_fade_out(buf, n, out_fade_, released_ ? fall_ : 0.0f, level);
        out_fade_ = f;
        if (f <= 0.0f) active_ = false;
        finish(buf, n, out + done);
        done += n;
    }
    age_ += frames;
}

// SPLIT's RELACHE: past its end the sound goes on, fading.
void SliceVoice::render_tail(float *out, uint32_t frames) {
    while (frames > 0 && active_) {
        const uint32_t n = frames < ENAGA_BLOCK_FRAMES ? frames : ENAGA_BLOCK_FRAMES;
        float own[ENAGA_BLOCK_FRAMES];
        for (uint32_t i = 0; i < n; i++) own[i] = 0.0f;
        once_ = false;
        render_body(own, n);
        once_ = true;
        out_fade_ = easydaw_fade_out(own, n, out_fade_, fall_, 1.0f);
        enaga_add(out, own, int(n));
        if (out_fade_ <= 0.0f) active_ = false;
        out += n, frames -= n;
    }
}

void SliceVoice::render_body(float *out, uint32_t frames) {
    if (!active_) return;
    if (gate_ > 0) {
        gate_ -= int32_t(frames);
        if (gate_ <= 0) { gate_ = 0; released_ = true; }
    }
    if ((hand_ || hand_want_ != 0.0f) && grain_ <= 0.0f) {
        if (end_ - start_ >= 1024.0f) { render_hand(out, frames); return; }
        hand_ = 0;                             // (too short to be scratched)
    }
    if (looping_) { render_loop(out, frames); return; }
    if (once_ && released_) { render_tail(out, frames); return; }
    if (grain_ > 0.0f) { render_grains(out, frames); return; }
    if (reverse_) {                        // backwards: from the end down to the start
        const float fade = 240.0f * ratio_;   // (10 ms, in the sound's frames)
        const float top_now = float(*length_) - 2.0f, low = position_ - ratio_ * float(frames);
        if (frames <= ENAGA_BLOCK_FRAMES && position_ < top_now && low > start_ + fade && low > 2.0f) {
            float buf[ENAGA_BLOCK_FRAMES];             // (away from both ends: a block at once)
            read_run(data_, *length_, position_, -ratio_, buf, frames);
            enaga_scale(buf, int(frames), velocity_);
            position_ = low;
            finish(buf, frames, out);
            age_ += frames;
            return;
        }
        for (uint32_t i = 0; i < frames; i++) {
            const float top = float(*length_) - 2.0f;
            if (position_ <= start_ || top < 1.0f) {
                active_ = false;
                return;
            }
            const float at_f = position_ < top ? position_ : top;
            const uint32_t at = uint32_t(at_f);
            const float t = at_f - float(at);
            float s = data_[at] + (data_[at + 1] - data_[at]) * t;
            if (position_ - start_ < fade) s *= (position_ - start_) / fade;
            position_ -= ratio_;
            s *= velocity_;
            if (lp_g_ > 0.0f) {
                lp1_ += lp_g_ * (s - lp1_);
                lp2_ += lp_g_ * (lp1_ - lp2_);
                s = lp2_;
            }
            out[i] += robotize(s);
        }
        age_ += frames;
        return;
    }
    const uint32_t length = *length_;
    const float end = end_ < float(length) - 1.0f ? end_ : float(length) - 1.0f;
    const float fade = 240.0f * ratio_, inv_fade = 1.0f / fade;   // 10 ms of output before the end (in the sound's frames)
    const float *const d = data_;
    const float step = ratio_, level = velocity_;
    float pos = position_, buf[ENAGA_BLOCK_FRAMES];
    uint32_t done = 0;
    while (done < frames) {
        if (pos >= end) {
            active_ = false;
            break;
        }
        // As many frames as there are before the end (each read below it), a block at most.
        const float room = (end - pos) / step;
        uint32_t n = frames - done < ENAGA_BLOCK_FRAMES ? frames - done : ENAGA_BLOCK_FRAMES;
        if (room < float(n)) n = uint32_t(room) + 1;
        if (pos >= 2.0f && pos + step * float(n) < end - fade - 2.0f) {   // away from the end: the read at once
            read_run(d, length, pos, step, buf, n);
            enaga_scale(buf, int(n), level);
            pos += step * float(n);
            finish(buf, n, out + done);
            done += n;
            continue;
        }
        pos = easydaw_end_read(buf, d, n, pos, step, end, inv_fade, level);   // past the end: silent
        finish(buf, n, out + done);
        done += n;
    }
    position_ = pos;
    age_ += frames;
}

EASYDAW_SMALL_CODE void SliceVoice::render_dip(float *out, uint32_t frames) {
    constexpr float kStep = 1.0f / 96.0f;
    while (frames > 0) {
        const uint32_t n = frames < 128 ? frames : 128;
        float own[128] = {}, g = dip_gain_;
        lift_.render(own, n, [this](float *o, uint32_t f) { render_body(o, f); });
        const float step = dip_ == 1 ? -kStep : kStep;
        for (uint32_t i = 0; i < n; i++) {
            g += step;
            g = g < 0.0f ? 0.0f : g > 1.0f ? 1.0f : g;
            out[i] += own[i] * g;
        }
        dip_gain_ = g;
        if (dip_ == 2 && g >= 1.0f) dip_ = 0;
        out += n, frames -= n;
    }
}

EASYDAW_SMALL_CODE void SliceVoice::wear(const float *data, float scale, const uint16_t *pitch, uint32_t pitch_count) {
    data_ = data;
    position_ *= scale, end_ *= scale, start_ *= scale, cursor_ *= scale;
    for (float &from : grain_from_) from *= scale;
    if (grain_ <= 0.0f) hand_at_ *= scale, hand_from_ *= scale;   // (grains: counted in the cloud's own time)
    was_to_ = -1.0f;                           // (its DEBUT and FIN as they were: of the old one)
    pitch_ = pitch, pitch_count_ = pitch_count;
    dip_ = 2, dip_gain_ = 0.0f;
}

EASYDAW_SMALL_CODE void SliceVoice::render_moved(float *out, uint32_t frames, float ratio, const VoiceMoves &m) {
    while (frames > 0 && active_) {
        const uint32_t most = away_ != 0.0f ? 32 : 128, n = frames < most ? frames : most;   // (a fall is quick: in small steps)
        const float off = away_;
        float swing = 1.0f;
        if (away_ != 0.0f) {
            away_ *= enaga::dsp::exp(-float(n) * home_);
            if (away_ < 0.01f && away_ > -0.01f) away_ = 0.0f;
        }
        if (m.vibrato > 0.0f) {
            const float up = enaga::dsp::clamp((float(age_) - m.wait) * (1.0f / 10800.0f), 0.0f, 1.0f), in = up * up * (3.0f - 2.0f * up);   // (it swells in over 0.45 s)
            swing = 1.0f + 0.0595f * m.vibrato * in * enaga::dsp::sin_turns(swing_);   // (even in speed, not in semitones: no drift)
            swing_ += float(n) * (5.5f / 24000.0f);
            swing_ = swing_ >= 1.0f ? swing_ - 1.0f : swing_;
        }
        const float r = off == 0.0f ? ratio * swing : ratio * swing * enaga::dsp::semitones(off);
        hand_want_ = m.hand;
        render_bent(out, n, r);
        out += n, frames -= n;
    }
}

void SliceVoice::retune(float from, float to, float ratio, float filter, float robot, bool reverse, float soft,
                        float seam) {
    if (!looping_) return;
    if ((from != start_ || to != end_) && was_to_ < 0.0f) was_from_ = start_, was_to_ = end_;   // (faded from there: render_loop)
    start_ = from;
    end_ = to;
    ratio_ = ratio * kSoundPerFrame;
    reverse_ = reverse;
    seam_ = enaga::dsp::clamp(seam, 0.001f, 0.5f) * kSoundRate;
    if (filter != filter_) {
        filter_ = filter;
        if (filter >= 0.999f) {
            lp_g_ = 0.0f;
        } else {
            const float hz = 150.0f * enaga::dsp::exp2(7.0f * enaga::dsp::clamp(filter, 0.0f, 1.0f));
            lp_g_ = 1.0f - enaga::dsp::exp(-2.0f * enaga::dsp::pi * hz / kRate);
        }
    }
    soft = enaga::dsp::clamp(soft, 0.0f, 1.0f);
    if (soft != soft_set_) {
        soft_set_ = soft;
        soft_g_ = soft <= 0.0f ? 0.0f
                : 1.0f - enaga::dsp::exp(-2.0f * enaga::dsp::pi * (16000.0f * enaga::dsp::exp2(-3.0f * soft)) / kRate);
    }
    set_robot(robot);
}

// What every piece goes through once read, a block (at most ENAGA_BLOCK_FRAMES) at a time, then added to out:
// FILTRE, the attack, DOUCEUR, ROBOT. Each its own short loop, its state in locals (cheap on the unit).
void SliceVoice::finish(float *buf, uint32_t n, float *out) {
    if (lp_g_ > 0.0f) {                    // FILTRE
        enaga_one_pole p1 = {lp1_}, p2 = {lp2_};   // (two one-poles, by Enaga's block function)
        easydaw_one_pole(buf, uint32_t(n), &p1.y, lp_g_);
        easydaw_one_pole(buf, uint32_t(n), &p2.y, lp_g_);
        lp1_ = p1.y, lp2_ = p2.y;
    }
    if (fade_in_ < 1.0f) {                 // the attack
        const float f = easydaw_fade_in(buf, n, fade_in_, fade_step_);
        fade_in_ = f < 1.0f ? f : 1.0f;
    }
    if (soft_g_ > 0.0f) {                  // DOUCEUR
        enaga_one_pole p = {soft_};
        easydaw_one_pole(buf, uint32_t(n), &p.y, soft_g_);
        soft_ = p.y;
    }
    if (robot_ > 0.0f || robot_heard_ > 0.0f) robot_block(buf, n);   // ROBOT: a singing comb
    enaga_add(out, buf, int(n));
}

// SCRATCH (simon): the hand on the record. The place read follows the hand, back and on, softly (its speed never jumps,
// so neither does the wave); no sound where it stands still. Let go: a loop is again where it would have been without the
// hand, on the beat; a sound that plays once goes on from there, back to its own speed.
EASYDAW_SMALL_CODE void SliceVoice::render_hand(float *out, uint32_t frames) {
    constexpr float kFollow = 1.0f / 600.0f, kMost = 8.0f, kStill = 0.02f;   // (25 ms; 4 times its speed at most)
    const float top = float(*length_) - 2.0f, lo = looping_ ? start_ : 0.0f, hi = end_ < top ? end_ : top, span = hi - lo;
    if (span < 512.0f) { active_ = false; return; }
    const float dir = reverse_ ? -1.0f : 1.0f, own = dir * ratio_;
    if (!hand_) {                              // the hand comes down: it brakes to a stop from the speed it had
        hand_ = 1, hand_at_ = position_, hand_speed_ = own, hand_gain_ = 1.0f, hand_mix_ = 0.0f, hand_still_ = 0;
        hand_from_ = position_ + own / kFollow - dir * hand_want_;
    }
    if (hand_want_ != 0.0f) hand_last_ = hand_want_, hand_still_ = 0;
    else hand_still_ += frames;                // (going through 0 is no letting go: 60 ms there is)
    if (hand_ == 1 && hand_still_ > 1440) hand_ = 2;
    else if (hand_ == 2 && hand_want_ != 0.0f && (!looping_ || hand_mix_ == 0.0f))   // (a loop halfway back in, 5 ms: that first, then the hand anew; it clicked)
        hand_ = 1, hand_from_ = hand_at_ + hand_speed_ / kFollow - dir * hand_want_, hand_mix_ = 0.0f;
    const float *const d = data_;
    while (frames > 0 && active_) {
        const uint32_t n = frames < 64 ? frames : 64;
        float at[64], buf[64], speed = hand_speed_, pos = hand_at_;
        if (hand_ == 1 || looping_) {
            float to = hand_from_ + dir * hand_last_;
            if (!looping_) to = to < lo ? lo : to > hi ? hi : to;
            float state[2] = {pos, speed};
            easydaw_hand_pull(at, n, state, to, kFollow, kMost);
            pos = state[0], speed = state[1];
        } else {
            for (uint32_t i = 0; i < n; i++) speed += (own - speed) * (1.0f / 480.0f), pos += speed, at[i] = pos;
        }
        const float power = speed * speed, gain = power / (power + kStill), step = (gain - hand_gain_) / float(n);
        easydaw_hand_read(buf, d, at, n, lo, hi, looping_ ? span : 0.0f, top, hand_gain_ * velocity_, step * velocity_);
        if (looping_) {                        // (round: the hand's own place with it)
            const float round = pos >= hi ? -span : pos < lo ? span : 0.0f;
            pos += round, hand_from_ += round;
        }
        hand_at_ = pos, hand_speed_ = speed, hand_gain_ = gain;
        if (looping_) {
            // Meanwhile the loop goes on by itself, unheard; let go, it comes back in over 5 ms.
            const float fall = released_ ? fall_ : 0.0f, was = out_fade_;
            if (hand_ == 1) {
                float base = position_ + own * float(n);
                base = base >= hi ? base - span : base < lo ? base + span : base;
                position_ = base;
                out_fade_ = easydaw_fade_out(buf, n, was, fall, 1.0f);
            } else {
                float alone[64], base = position_, fade = was;
                read_loop(alone, n, lo, hi, &base, &fade, fall, velocity_);
                const float had = hand_mix_;
                for (uint32_t i = 0; i < n; i++) {
                    const float m0 = had + (1.0f / 120.0f) * float(i), mix = m0 > 1.0f ? 1.0f : m0;
                    buf[i] = buf[i] * (1.0f - mix) * was + alone[i] * mix;
                }
                hand_mix_ = had + (1.0f / 120.0f) * float(n), position_ = base, out_fade_ = fade;
            }
            if (out_fade_ <= 0.0f) active_ = false;
            if (hand_mix_ >= 1.0f) hand_ = 0;
        } else if (hand_ == 2) {
            if (pos >= hi - 2.0f || (reverse_ && pos <= lo + 2.0f)) active_ = false;
            const float off = speed - own;
            if (off < 0.004f && off > -0.004f) hand_ = 0, position_ = pos;
        }
        finish(buf, n, out);
        out += n, frames -= n, age_ += n;
        if (hand_ == 0) break;
    }
    if (hand_ == 0 && frames > 0 && active_) hand_want_ = 0.0f, render_body(out, frames);
}

// LOOPER: round and round from start_ to end_ (backwards when reversed) until let go, then a 30 ms fade.
// Written for the unit's processor: the state in locals (so it isn't read and written back on every sample), no
// branches in the read loop, and each stage (read, filter, attack/DOUCEUR/ROBOT) as its own short loop.

// A block of the loop from lo to hi, read and levelled, its place and fade moved on.
void SliceVoice::read_loop(float *buf, uint32_t n, float lo, float hi, float *pos_io, float *fade_io, float fall, float level) const {
    const float span = hi - lo, seam = seam_ < 0.5f * span ? seam_ : 0.5f * span, inv_seam = 1.0f / (seam > 1.0f ? seam : 1.0f);
    const float step = reverse_ ? -ratio_ : ratio_, clear = seam > 1.0f ? seam : 1.0f;
    float pos = *pos_io, fade = *fade_io;
    pos = pos >= hi ? pos - span : pos;
    pos = pos < lo ? pos + span : pos;
    const float last = pos + step * float(n), first_at = step > 0.0f ? pos : last, last_at = step > 0.0f ? last : pos;
    if (first_at - lo >= clear && hi - last_at >= clear + 2.0f && first_at >= 2.0f) {
        // Away from where it goes round (no dip there, no turn): the read at once, then the level.
        read_run(data_, *length_, pos, step, buf, n);
        pos = last;
        if (fall == 0.0f) enaga_scale(buf, int(n), fade * level);
        else fade = easydaw_fade_out(buf, n, fade, fall, level);
    } else {
        float state[2] = {pos, fade};          // round (a step is always shorter than the loop), a dip there: never a click
        easydaw_loop_seam(buf, data_, n, state, lo, hi, step, inv_seam, fall, level);
        pos = state[0], fade = state[1];
    }
    *pos_io = pos, *fade_io = fade;
}

void SliceVoice::render_loop(float *out, uint32_t frames) {
    const uint32_t length = *length_;
    const float top = float(length) - 2.0f, lo = start_, hi = end_ < top ? end_ : top, span = hi - lo;
    if (length < 2 || span < 64.0f) { active_ = false; return; }
    float pos = position_;
    if (reverse_) {                            // backwards: from the end, round to it again past the start
        while (pos < lo) pos += span;
        if (pos > hi) pos = hi;
    } else {
        if (pos < lo) pos = lo;                // DEBUT moved past it
        while (pos >= hi) pos -= span;
    }
    const bool braking = released_ && brake_ > 0.0f && speed_left_ >= 0.0f;   // ARRET BANDE
    const float level = velocity_, fall = released_ && !braking ? fall_ : 0.0f;   // let go: RELACHE
    const float full = ratio_;
    float fade = out_fade_;
    float buf[ENAGA_BLOCK_FRAMES];
    uint32_t done = 0;
    while (done < frames) {
        const uint32_t n = frames - done < ENAGA_BLOCK_FRAMES ? frames - done : ENAGA_BLOCK_FRAMES;
        float old_pos = position_, old_fade = fade;
        if (braking) ratio_ = full * speed_left_;
        read_loop(buf, n, lo, hi, &pos, &fade, fall, level);
        if (braking) {                         // slower and slower; its last tenth of speed (under what is heard) fades away
            const auto gain = [](float s) { return s <= 0.0f ? 0.0f : s >= 0.1f ? 1.0f : 10.0f * s; };
            const float left = speed_left_ - brake_ * float(n), g = gain(speed_left_);
            if (left < 0.1f) easydaw_ramp(buf, n, g, (gain(left) - g) / float(n));
            speed_left_ = left > 0.0f ? left : 0.0f;
            if (speed_left_ == 0.0f) fade = 0.0f;
        }
        if (was_to_ >= 0.0f) {                 // DEBUT or FIN just moved: faded from where it was, over a block (a jump clicked)
            const float was_hi = was_to_ < top ? was_to_ : top;
            if (was_hi - was_from_ >= 64.0f && old_pos >= was_from_ && old_pos <= was_hi) {
                float old[ENAGA_BLOCK_FRAMES];
                read_loop(old, n, was_from_, was_hi, &old_pos, &old_fade, fall, level);
                cross_in(buf, old, n, true);
            }
            was_to_ = -1.0f;
        }
        if (level_was_ >= 0.0f) {              // VOLUME: about 3 ms to the new one
            const float gain = level > 1e-6f ? level_was_ / level : 0.0f, to = gain + (1.0f - gain) * 0.5f;
            const bool there = to > 0.99f && to < 1.01f;
            if (level > 1e-6f) easydaw_ramp(buf, n, gain, ((there ? 1.0f : to) - gain) / float(n));
            level_was_ = there || level <= 1e-6f ? -1.0f : to * level;
        }
        finish(buf, n, out + done);
        done += n;
    }
    ratio_ = full;
    position_ = pos;
    out_fade_ = fade;
    if (fade <= 0.0f) active_ = false;
    age_ += frames;
}

void find_slices(const float *data, uint32_t frames, uint32_t *starts, int count) {
    for (int i = 0; i < count; i++) starts[i] = 0;
    if (frames < uint32_t(count) * kHop * 2) {           // too short to cut by sound: equal parts
        for (int i = 0; i < count; i++) starts[i] = uint32_t(uint64_t(frames) * uint32_t(i) / uint32_t(count));
        return;
    }
    // The level every 5 ms, and how much it jumps.
    static float level[kMaxHops];
    const uint32_t hops = frames / kHop < kMaxHops ? frames / kHop : kMaxHops;
    float top = 0.0f;
    for (uint32_t h = 0; h < hops; h++) {
        float sum = 0.0f;
        for (uint32_t i = 0; i < kHop; i++) sum += magnitude(data[h * kHop + i]);
        level[h] = sum / float(kHop);
        if (level[h] > top) top = level[h];
    }
    // The strongest jumps, kMinGap apart, not at the very start.
    int found = 1;
    uint32_t chosen[16] = {0};
    bool taken[kMaxHops] = {};
    while (found < count) {
        float best = 0.0f;
        uint32_t at = 0;
        for (uint32_t h = 2; h < hops; h++) {
            const float jump = level[h] - 0.5f * (level[h - 1] + level[h - 2]);
            if (jump <= best || level[h] < 0.1f * top) continue;
            bool near = h < kMinGap;
            for (int k = 1; k < found && !near; k++) {
                const uint32_t c = chosen[k];
                near = (h > c ? h - c : c - h) < kMinGap;
            }
            if (near || taken[h]) continue;
            best = jump;
            at = h;
        }
        if (at == 0 || best < 0.05f * top) break;
        taken[at] = true;
        chosen[found++] = at;
    }
    for (int k = 0; k < found; k++) starts[k] = chosen[k] > 0 ? (chosen[k] - 1) * kHop : 0;   // 5 ms before
    // Too few: halve the longest slice until there are enough.
    while (found < count) {
        // sort what is there
        for (int a = 1; a < found; a++)
            for (int b = a; b > 0 && starts[b] < starts[b - 1]; b--) {
                const uint32_t tmp = starts[b];
                starts[b] = starts[b - 1];
                starts[b - 1] = tmp;
            }
        int longest = 0;
        uint32_t span = 0;
        for (int k = 0; k < found; k++) {
            const uint32_t end = k + 1 < found ? starts[k + 1] : frames;
            if (end - starts[k] > span) { span = end - starts[k]; longest = k; }
        }
        starts[found++] = starts[longest] + span / 2;
    }
    for (int a = 1; a < count; a++)
        for (int b = a; b > 0 && starts[b] < starts[b - 1]; b--) {
            const uint32_t tmp = starts[b];
            starts[b] = starts[b - 1];
            starts[b - 1] = tmp;
        }
}

}  // namespace easydaw
