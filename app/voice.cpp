#include "voice.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

constexpr float kRate = float(ENAGA_SAMPLE_RATE);
constexpr uint32_t kHop = 240;             // the level is measured every 5 ms
constexpr uint32_t kMaxHops = 6u * 48000u / kHop + 1;
constexpr uint32_t kMinGap = 20;           // slices at least 100 ms apart

float magnitude(float x) { return x < 0.0f ? -x : x; }

}  // namespace

void SliceVoice::start(const float *data, const volatile uint32_t *length, float from, float to, float ratio,
                       float velocity, float filter, float grain, float cloud, bool reverse, float robot,
                       const VoiceShape &shape) {
    data_ = data;
    length_ = length;
    position_ = from;
    end_ = to;
    start_ = from;
    reverse_ = reverse && grain <= 0.0f;
    if (reverse_) position_ = to;
    robot_ = enaga::dsp::clamp(robot, 0.0f, 1.0f);
    ring_phase_ = 0.0f;
    ring_step_ = (30.0f + 120.0f * robot_) * shape.robot_hz / kRate;   // 30 Hz (a growl) to 150 Hz (a robot)
    fade_in_ = 0.0f;
    fade_step_ = 1.0f / (enaga::dsp::clamp(shape.attack, 0.001f, 2.0f) * kRate);
    // DOUCEUR: a gentle low-pass, from none (0) to about 2 kHz (1).
    const float soft = enaga::dsp::clamp(shape.soft, 0.0f, 1.0f);
    soft_g_ = soft <= 0.0f ? 0.0f : 1.0f - enaga::dsp::exp(-2.0f * enaga::dsp::pi * (16000.0f * enaga::dsp::exp2(-3.0f * soft)) / kRate);
    soft_ = 0.0f;
    scatter_ = shape.scatter;
    gate_ = shape.gate;
    released_ = false;
    sweeping_ = false;
    out_fade_ = 1.0f;
    looping_ = shape.loop && grain <= 0.0f;
    seam_ = enaga::dsp::clamp(shape.seam, 0.001f, 0.5f) * kRate;
    loop_from_ = shape.loop_at < 0.0f || shape.gate == 0 ? -1.0f
                                                         : from + (to - from) * enaga::dsp::clamp(shape.loop_at, 0.0f, 0.95f);
    hold_ = 1 + int(robot_ * 6.0f);                                 // and coarser, up to 7 samples held
    held_for_ = 0;
    held_ = 0.0f;
    ratio_ = ratio;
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
    if (grain_ > 0.0f) {
        // The cursor starts at DEBUT (backwards: at the end) and moves on slower the more GRAIN, standing still at
        // 10: the cloud stays on that spot. It waits at the end until the note is let go.
        grain_dir_ = reverse ? -1.0f : 1.0f;
        const float still = 1.0f - grain_;
        speed_ = ratio * 0.5f * still * still;
        cursor_ = reverse ? to : from;
        grain_frames_ = kRate * (0.2f - 0.12f * grain_) * enaga::dsp::clamp(shape.size, 0.25f, 4.0f);   // 200 to 80 ms
        for (int g = 0; g < kGrains; g++) {
            new_grain(g);
            grain_at_[g] = float(g) * grain_frames_ / float(kGrains);
        }
    }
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
    if (held_for_ <= 0) { held_ = s; held_for_ = hold_; }
    held_for_--;
    const float ring = enaga::dsp::sin_turns(ring_phase_);
    ring_phase_ += ring_step_;
    if (ring_phase_ >= 1.0f) ring_phase_ -= 1.0f;
    const float wet = held_ * ring * 1.6f;
    const float mix = robot_ < 0.5f ? robot_ * 2.0f : 1.0f;
    return s + (wet - s) * mix;
}

// BOUCLE: the end reached with the note still on: grains from a cursor going back and forth over the loop.
void SliceVoice::begin_sweep() {
    sweeping_ = true;
    // Forwards: from the loop point to the end; backwards: from the start to the loop point (where it ended).
    sweep_lo_ = reverse_ ? start_ : loop_from_;
    sweep_hi_ = reverse_ ? end_ - (loop_from_ - start_) : end_;
    if (sweep_hi_ - sweep_lo_ < 2400.0f) {                        // 50 ms at least
        if (reverse_) sweep_hi_ = sweep_lo_ + 2400.0f < end_ ? sweep_lo_ + 2400.0f : end_;
        else sweep_lo_ = sweep_hi_ - 2400.0f > start_ ? sweep_hi_ - 2400.0f : start_;
    }
    grain_ = 0.5f;
    grain_dir_ = 1.0f;
    cursor_ = reverse_ ? sweep_lo_ : sweep_hi_;
    sweep_dir_ = reverse_ ? 1.0f : -1.0f;
    speed_ = ratio_ * 0.35f;
    grain_frames_ = kRate * 0.09f;
    cloud_ = cloud_ > 0.15f ? cloud_ : 0.15f;     // a little movement, so it never buzzes
    for (int g = 0; g < kGrains; g++) {
        new_grain(g);
        grain_at_[g] = float(g) * grain_frames_ / float(kGrains);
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

void SliceVoice::new_grain(int g) {
    grain_at_[g] = 0.0f;
    grain_from_[g] = cursor_ + cloud_ * 0.12f * kRate * random();   // up to 120 ms either way
    grain_rate_[g] = grain_dir_ * ratio_ * enaga::dsp::semitones(cloud_ * scatter_ * random());   // up to `scatter` semitones off
}

void SliceVoice::render_add(float *out, uint32_t frames) {
    if (!active_) return;
    if (gate_ > 0) {
        gate_ -= int32_t(frames);
        if (gate_ <= 0) { gate_ = 0; released_ = true; }
    }
    if (looping_) { render_loop(out, frames); return; }
    if (sweeping_) {                       // BOUCLE: back and forth until let go, then a 60 ms fade
        const float inv = 1.0f / grain_frames_, top = float(*length_) - 2.0f;
        const float hi = sweep_hi_ < top ? sweep_hi_ : top, lo = sweep_lo_;
        for (uint32_t i = 0; i < frames; i++) {
            if (released_) {
                out_fade_ -= 1.0f / (0.06f * kRate);
                if (out_fade_ <= 0.0f) { active_ = false; return; }
            }
            float s = 0.0f;
            for (int g = 0; g < kGrains; g++) {
                if (grain_at_[g] >= grain_frames_) new_grain(g);
                const float w = 0.5f - 0.5f * enaga::dsp::cos_turns(grain_at_[g] * inv);
                s += w * read(grain_from_[g] + grain_at_[g] * grain_rate_[g]);
                grain_at_[g] += 1.0f;
            }
            cursor_ += speed_ * sweep_dir_;
            if (cursor_ >= hi) { cursor_ = hi; sweep_dir_ = -1.0f; }
            if (cursor_ <= lo) { cursor_ = lo; sweep_dir_ = 1.0f; }
            s *= 0.5f * velocity_ * out_fade_;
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
    if (grain_ > 0.0f) {
        const float top = float(*length_) - 1.0f, end = end_ < top ? end_ : top;
        const float inv = 1.0f / grain_frames_;
        const bool held = gate_ != 0 || released_;       // a gate: it lasts as the note does, the cursor waiting
        const float reach = grain_frames_ * ratio_;      // a grain's span of the sound
        for (uint32_t i = 0; i < frames; i++) {
            if (released_) {
                out_fade_ -= 1.0f / (0.06f * kRate);
                if (out_fade_ <= 0.0f) { active_ = false; return; }
            }
            float s = 0.0f;
            for (int g = 0; g < kGrains; g++) {
                if (grain_at_[g] >= grain_frames_) new_grain(g);
                const float w = 0.5f - 0.5f * enaga::dsp::cos_turns(grain_at_[g] * inv);   // Hann: the four sum to 2
                s += w * read(grain_from_[g] + grain_at_[g] * grain_rate_[g]);
                grain_at_[g] += 1.0f;
            }
            s *= 0.5f * out_fade_;
            if (grain_dir_ > 0.0f) {
                const float last = held ? (end - reach > start_ ? end - reach : start_) : end;
                if (cursor_ < last) cursor_ += speed_;
                else if (!held) { active_ = false; return; }
            } else {
                const float first = held ? (start_ + reach < end ? start_ + reach : end) : start_;
                if (cursor_ > first) cursor_ -= speed_;
                else if (!held) { active_ = false; return; }
            }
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
    if (reverse_) {                        // backwards: from the end down to the start
        const float fade = 480.0f * ratio_;
        for (uint32_t i = 0; i < frames; i++) {
            const float top = float(*length_) - 2.0f;
            if (position_ <= start_ || top < 1.0f) {
                if (loop_from_ >= 0.0f && !released_ && top >= 1.0f) { begin_sweep(); render_add(out + i, frames - i); return; }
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
    const float fade = 480.0f * ratio_, inv_fade = 1.0f / fade;   // 10 ms of output before the end
    const float *const d = data_;
    const float step = ratio_, level = velocity_;
    float pos = position_, buf[ENAGA_BLOCK_FRAMES];
    uint32_t done = 0;
    while (done < frames) {
        if (pos >= end) {
            if (loop_from_ >= 0.0f && !released_) {
                position_ = pos;
                begin_sweep();
                render_add(out + done, frames - done);
                return;
            }
            active_ = false;
            break;
        }
        // As many frames as there are before the end (each read below it), a block at most.
        const float room = (end - pos) / step;
        uint32_t n = frames - done < ENAGA_BLOCK_FRAMES ? frames - done : ENAGA_BLOCK_FRAMES;
        if (room < float(n)) n = uint32_t(room) + 1;
        for (uint32_t i = 0; i < n; i++) {
            const float at = pos < end - 1.0f ? pos : end - 1.0f, gone = end - pos;   // past the end: silent
            const uint32_t k = uint32_t(at > 0.0f ? at : 0.0f);
            const float t = at - float(k), a = d[k], left = (gone > 0.0f ? gone : 0.0f) * inv_fade;
            buf[i] = (a + (d[k + 1] - a) * t) * (left < 1.0f ? left : 1.0f) * level;
            pos += step;
        }
        finish(buf, n, out + done);
        done += n;
    }
    position_ = pos;
    age_ += frames;
}

void SliceVoice::retune(float from, float to, float ratio, float filter, float robot, bool reverse, float soft,
                        float seam) {
    if (!looping_) return;
    start_ = from;
    end_ = to;
    ratio_ = ratio;
    reverse_ = reverse;
    seam_ = enaga::dsp::clamp(seam, 0.001f, 0.5f) * kRate;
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
    robot = enaga::dsp::clamp(robot, 0.0f, 1.0f);
    if (robot != robot_) {
        robot_ = robot;
        hold_ = 1 + int(robot_ * 6.0f);
        ring_step_ = (30.0f + 120.0f * robot_) / kRate;
    }
}

// What every piece goes through once read, a block (at most ENAGA_BLOCK_FRAMES) at a time, then added to out:
// FILTRE, the attack, DOUCEUR, ROBOT. Each its own short loop, its state in locals (cheap on the unit).
void SliceVoice::finish(float *buf, uint32_t n, float *out) {
    if (lp_g_ > 0.0f) {                    // FILTRE
        const float g = lp_g_;
        float l1 = lp1_, l2 = lp2_;
        for (uint32_t i = 0; i < n; i++) {
            l1 += g * (buf[i] - l1);
            l2 += g * (l1 - l2);
            buf[i] = l2;
        }
        lp1_ = l1, lp2_ = l2;
    }
    if (fade_in_ < 1.0f) {                 // the attack
        float f = fade_in_;
        const float rise = fade_step_;
        for (uint32_t i = 0; i < n; i++) {
            buf[i] *= f < 1.0f ? f : 1.0f;
            f += rise;
        }
        fade_in_ = f < 1.0f ? f : 1.0f;
    }
    if (soft_g_ > 0.0f) {                  // DOUCEUR
        const float g = soft_g_;
        float y = soft_;
        for (uint32_t i = 0; i < n; i++) buf[i] = y += g * (buf[i] - y);
        soft_ = y;
    }
    if (robot_ > 0.0f) {                   // ROBOT: held samples through a ring modulator
        const float rs = ring_step_, mix = robot_ < 0.5f ? robot_ * 2.0f : 1.0f;
        float ph = ring_phase_, held = held_;
        int left = held_for_;
        for (uint32_t i = 0; i < n; i++) {
            if (left <= 0) held = buf[i], left = hold_;
            left--;
            const float wet = held * enaga::dsp::sin_turns(ph) * 1.6f;
            ph += rs;
            ph = ph >= 1.0f ? ph - 1.0f : ph;
            buf[i] += (wet - buf[i]) * mix;
        }
        ring_phase_ = ph, held_ = held, held_for_ = left;
    }
    for (uint32_t i = 0; i < n; i++) out[i] += buf[i];
}

// LOOPER: round and round from start_ to end_ (backwards when reversed) until let go, then a 30 ms fade.
// Written for the unit's processor: the state in locals (so it isn't read and written back on every sample), no
// branches in the read loop, and each stage (read, filter, attack/DOUCEUR/ROBOT) as its own short loop.
void SliceVoice::render_loop(float *out, uint32_t frames) {
    const uint32_t length = *length_;
    const float top = float(length) - 2.0f, lo = start_, hi = end_ < top ? end_ : top, span = hi - lo;
    if (length < 2 || span < 64.0f) { active_ = false; return; }
    const float seam = seam_ < 0.5f * span ? seam_ : 0.5f * span, inv_seam = 1.0f / (seam > 1.0f ? seam : 1.0f);
    const float step = reverse_ ? -ratio_ : ratio_;
    float pos = position_;
    if (reverse_) {                            // backwards: from the end, round to it again past the start
        while (pos < lo) pos += span;
        if (pos > hi) pos = hi;
    } else {
        if (pos < lo) pos = lo;                // DEBUT moved past it
        while (pos >= hi) pos -= span;
    }
    const float *const d = data_;
    const float level = velocity_, fall = released_ ? 1.0f / (0.03f * kRate) : 0.0f;
    float fade = out_fade_;
    float buf[ENAGA_BLOCK_FRAMES];
    uint32_t done = 0;
    while (done < frames) {
        const uint32_t n = frames - done < ENAGA_BLOCK_FRAMES ? frames - done : ENAGA_BLOCK_FRAMES;
        for (uint32_t i = 0; i < n; i++) {
            pos = pos >= hi ? pos - span : pos;    // round (a step is always shorter than the loop)
            pos = pos < lo ? pos + span : pos;
            const uint32_t k = uint32_t(pos);
            const float t = pos - float(k), a = d[k], s = a + (d[k + 1] - a) * t;
            const float e1 = pos - lo, e2 = hi - pos, edge = e1 < e2 ? e1 : e2, dip = edge * inv_seam;
            pos += step;
            fade -= fall;
            fade = fade > 0.0f ? fade : 0.0f;
            buf[i] = s * (dip < 1.0f ? dip : 1.0f) * fade * level;   // a dip where it goes round: never a click
        }
        finish(buf, n, out + done);
        done += n;
    }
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
