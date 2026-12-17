#include "keys.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

constexpr float kRate = float(ENAGA_SAMPLE_RATE);

float keep(float seconds) { return exp(-1.0f / (seconds * kRate)); }

float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

}  // namespace

// ---- pad ----

void PadVoice::start(float hz, float velocity, int32_t gate, float filter, float length, float attack,
                     float release) {
    dt_ = hz / kRate;
    velocity_ = velocity;
    gate_ = gate;
    length = clamp(length, 0.2f, 2.0f);
    attack_step_ = 1.0f / (0.25f * length * clamp(attack, 0.02f, 16.0f) * kRate);
    release_keep_ = keep(0.5f * length * clamp(release, 0.1f, 16.0f));
    cutoff_ = 200.0f * exp2(6.0f * clamp(filter, 0.0f, 1.0f));   // 200 Hz to 12.8 kHz
    if (stage_ == kIdle) phase_a_ = 0.0f, phase_b_ = 0.37f;
    stage_ = kAttack;
}

void PadVoice::note_off() {
    if (stage_ != kIdle) stage_ = kRelease;
}

// Written for the unit's processor: the state in locals, no branches inside the sample loop. The two sines turn by
// rotation (a few multiplies a sample) from where their phases are at the block's start, and the twelfth and the
// octave come from them (double and triple angles), so no sine is worked out per sample.
void PadVoice::render_add(float *out, uint32_t frames) {
    if (stage_ == kIdle) return;
    const float g = tan_pi(clamp(cutoff_, 20.0f, 18000.0f) / kRate), k = 2.0f - 2.0f * 0.2f;
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    // VAGUE: both saws' pitch swing (up to a third of a semitone, 3 to 6 Hz), and the level a little with it.
    lfo_ = wrap(lfo_ + float(frames) * (3.0f + 3.0f * wobble_) * wobble_rate_ / kRate);
    const float swing = wobble_ * sin_turns(lfo_), bend = 1.0f + 0.02f * swing;
    const float da = dt_ * 1.004f * bend, db = dt_ * 0.996f * bend;   // about 7 cents apart
    const float level = 0.16f * (0.4f + 0.6f * velocity_) * (1.0f + 0.25f * swing);
    const float ra = cos_turns(da), ia = sin_turns(da), rb = cos_turns(db), ib = sin_turns(db);
    float ca = cos_turns(phase_a_), sa = sin_turns(phase_a_), cb = cos_turns(phase_b_), sb = sin_turns(phase_b_);
    float c1 = ic1_, c2 = ic2_, amp = amp_;
    uint32_t done = 0;
    while (done < frames && stage_ != kIdle) {
        uint32_t n = frames - done;
        bool closing = false;
        if (gate_ > 0) {                       // its time held ends in this block: up to there, then let go
            if (uint32_t(gate_) <= n) n = uint32_t(gate_), closing = true;
            gate_ -= int32_t(n);
        }
        // The envelope, the same all through this part: rising (to 1), held, or falling.
        const float mul = stage_ == kRelease ? release_keep_ : 1.0f, add = stage_ == kAttack ? attack_step_ : 0.0f;
        float *const o = out + done;
        for (uint32_t i = 0; i < n; i++) {
            amp = amp * mul + add;
            amp = amp < 1.0f ? amp : 1.0f;
            // Airy: two sines a little apart, the octave above and a soft twelfth (the strings are the saws).
            const float x = 1.4f * (sa + sb + 1.2f * sb * cb + 0.25f * sa * (3.0f - 4.0f * sa * sa));
            const float na = ca * ra - sa * ia, nb = cb * rb - sb * ib;
            sa = sa * ra + ca * ia, sb = sb * rb + cb * ib;
            ca = na, cb = nb;
            const float v3 = x - c2, v1 = a1 * c1 + a2 * v3, v2 = c2 + a2 * c1 + a3 * v3;
            c1 = 2.0f * v1 - c1;
            c2 = 2.0f * v2 - c2;
            o[i] += v2 * amp * level;
        }
        done += n;
        if (stage_ == kAttack && amp >= 1.0f) stage_ = kHold;
        if (closing && stage_ != kRelease) stage_ = kRelease;
        if (stage_ == kRelease && amp < 1e-4f) amp = 0.0f, stage_ = kIdle;
    }
    ic1_ = c1, ic2_ = c2, amp_ = amp;
    phase_a_ = wrap(phase_a_ + float(done) * da);
    phase_b_ = wrap(phase_b_ + float(done) * db);
}

// ---- piano ----

void PianoVoice::start(float hz, float velocity, int32_t gate, float filter, float length, float bright, int model) {
    // Each: the modulator's ratio, the tine's, how long it rings (times), the bark (times), how fast they fade.
    // kind 1: an acoustic piano (partials, two strings, the hammer); 2: a clavinet (FM, hard, driven).
    struct Model { float ratio, tine_ratio, length, bark, index_s, floor, tine, tine_s; int kind; };
    static constexpr Model kModels[6] = {
        {1.0f, 14.0f, 1.0f, 1.0f, 0.35f, 0.25f, 0.0f, 0.025f, 1},     // an acoustic piano
        {1.0f, 14.0f, 1.0f, 1.0f, 0.35f, 0.25f, 0.35f, 0.025f, 0},    // the Rhodes
        {1.0f, 3.0f, 0.55f, 3.2f, 0.18f, 0.9f, 0.25f, 0.01f, 2},      // a clavinet: biting, nasal, driven
        {3.5f, 7.1f, 1.8f, 1.0f, 0.35f, 0.25f, 0.35f, 0.025f, 0},     // a music box: inharmonic, bell-like, longer
        {4.0f, 3.93f, 0.28f, 0.5f, 0.05f, 0.0f, 0.6f, 0.05f, 0},      // a marimba: a woody knock, the 4th partial, short
        {1.0f, 5.4f, 0.8f, 0.15f, 0.2f, 0.0f, 0.5f, 0.12f, 0},        // a kalimba: nearly a sine, a buzzing tine on top
    };
    const Model &m = kModels[model >= 0 && model < 6 ? model : 0];
    kind_ = m.kind;
    ratio_ = m.ratio;
    tine_ratio_ = m.tine_ratio;
    length *= m.length;
    index_s_ = m.index_s;
    index_floor_ = m.floor;
    tine_s_ = m.tine_s;
    index_keep_ = keep(index_s_);
    tine_keep_ = keep(tine_s_);
    release_keep_ = keep(0.12f);
    dt_ = hz / kRate;
    velocity_ = velocity;
    gate_ = gate;
    released_ = false;
    attack_ = true;
    offset_ = amp_ > 1e-4f ? last_ : 0.0f;   // still sounding: from where it was, not from a jump
    amp_ = 0.0f;
    lp_ = 0.0f;
    // Low notes ring longer, as on the real thing.
    decay_keep_ = keep(clamp(length, 0.2f, 2.0f) * 2.2f * clamp(220.0f / hz, 0.4f, 2.0f));
    index_ = (0.4f + 1.6f * velocity * velocity) * clamp(bright, 0.1f, 4.0f) * m.bark;   // the bark
    tine_ = m.tine * velocity;
    lp_coef_ = 1.0f - exp(-6.2831853f * 300.0f * exp2(6.0f * clamp(filter, 0.0f, 1.0f)) / kRate);
    phase_ = mod_phase_ = tine_phase_ = 0.0f;
    if (kind_ == 1) {                                  // the partials: higher ones softer, brighter hit harder, shorter
        const float ring = clamp(length, 0.2f, 2.0f) * 7.0f * clamp(220.0f / hz, 0.5f, 2.5f);
        decay_keep_ = keep(30.0f);                     // the partials fade on their own
        for (int n = 0; n < kResonators; n++) {
            const int p = n < kPartials ? n : n - kPartials;       // its partial (the second strings: 0 and 1)
            const float k = float(p + 1);
            const float turns = dt_ * k * sqrt(1.0f + 0.0004f * k * k) * (n < kPartials ? 1.0f : 1.0009f);   // stretch
            float level = exp2(-1.1f * float(p)) * (p == 0 ? 1.0f : 0.35f + 0.9f * velocity * clamp(bright, 0.1f, 3.0f));
            if (p < kStrings2) level *= 0.5f;                      // the lowest two: two strings, a hair apart (beats)
            const float r = turns < 0.45f ? keep(ring / (1.0f + 0.7f * float(p))) : 0.0f;   // above Nyquist: none
            res_a_[n] = 2.0f * r * sin_turns(turns + 0.25f);       // 2 r cos w
            res_b_[n] = r * r;
            res_y2_[n] = 0.0f;                                     // y(-1)... then y(0) = level r sin w
            res_y1_[n] = level * r * sin_turns(turns);
            res_level_[n] = r > 0.0f ? level : 0.0f;
            float fall = r;                                        // r to the 64th: a block's fall
            for (int s = 0; s < 6; s++) fall *= fall;
            res_block_[n] = fall;
        }
        hammer_ = 0.25f * velocity;
        hammer_lp_ = 0.0f;
    }
}

void PianoVoice::note_off() {
    released_ = true;
}

void PianoVoice::render_add(float *out, uint32_t frames) {
    if (!active()) return;
    const float index_keep = index_keep_, tine_keep = tine_keep_, release_keep = release_keep_;
    const float level = 0.3f * (0.15f + 0.85f * velocity_);
    // The acoustic piano: only the partials still heard, this block.
    int live[kResonators], active_res = 0;
    if (kind_ == 1)
        for (int n = 0; n < kResonators; n++) {
            if (res_level_[n] < 1e-4f) continue;
            live[active_res++] = n;
            res_level_[n] *= res_block_[n];
        }
    for (uint32_t i = 0; i < frames; i++) {
        if (gate_ > 0 && --gate_ == 0) released_ = true;
        if (attack_) {                                    // 2 ms up
            amp_ += 1.0f / (0.002f * kRate);
            if (amp_ >= 1.0f) { amp_ = 1.0f; attack_ = false; }
        } else {
            amp_ *= released_ ? release_keep : decay_keep_;
        }
        float x;
        if (kind_ == 1) {                                 // two strings a hair apart, and the hammer's knock
            x = 0.0f;
            for (int n = 0; n < active_res; n++) {                // y(n+1) = a y(n) - b y(n-1)
                const int k = live[n];
                const float y = res_a_[k] * res_y1_[k] - res_b_[k] * res_y2_[k];
                res_y2_[k] = res_y1_[k];
                res_y1_[k] = y;
                x += y;
            }
            seed_ = seed_ * 1664525u + 1013904223u;
            hammer_lp_ += 0.15f * (float(int32_t(seed_)) * (1.0f / 2147483648.0f) - hammer_lp_);
            x += hammer_lp_ * hammer_;
            hammer_ *= 0.995f;
            x *= 1.1f;
        } else {
            const float mod = sin_turns(mod_phase_);
            const float tine = sin_turns(tine_phase_);
            x = sin_turns(wrap(phase_ + 0.16f * index_ * mod)) + tine_ * tine;
            if (kind_ == 2) x = soft_clip(x * 2.2f) * 0.8f;   // the clavinet, driven
        }
        phase_ = wrap(phase_ + dt_);
        mod_phase_ = wrap(mod_phase_ + ratio_ * dt_);
        tine_phase_ = wrap(tine_phase_ + tine_ratio_ * dt_);
        index_ = index_floor_ + (index_ - index_floor_) * index_keep;
        tine_ *= tine_keep;
        lp_ += lp_coef_ * (x - lp_);
        offset_ *= 0.985f;                                // the note before, gone in about 3 ms
        last_ = lp_ * amp_ * level + offset_;
        out[i] += last_;
        if (amp_ < 1e-4f && !attack_ && offset_ < 1e-4f && offset_ > -1e-4f) { amp_ = 0.0f; last_ = 0.0f; return; }
    }
}


// ---- winds ----

namespace {
// Each instrument: attack (s), vibrato depth (of the pitch) and rate (Hz), breath noise, the filter's base
// (times the note's frequency), its drive.
struct WindShape {
    float attack, vibrato, rate, breath, cutoff, drive;
};
constexpr WindShape kWinds[kModelCount] = {
    {0.07f, 0.005f, 5.0f, 0.10f, 3.0f, 0.0f},      // flute: nearly a sine, breathy
    {0.035f, 0.002f, 5.0f, 0.02f, 7.0f, 0.0f},     // clarinet: odd harmonics (a square), woody
    {0.03f, 0.004f, 5.5f, 0.02f, 12.0f, 0.3f},     // oboe: a narrow pulse, nasal and bright
    {0.045f, 0.007f, 5.5f, 0.05f, 9.0f, 1.0f},     // saxophone: a saw, opened by the breath, a little growl
    {0.006f, 0.0015f, 6.5f, 0.0f, 20.0f, 0.15f},   // organ: four sines (drawbars), straight away
    {0.25f, 0.004f, 5.0f, 0.0f, 10.0f, 0.0f},      // strings: two saws apart, slow to rise
    {0.2f, 0.005f, 5.0f, 0.01f, 30.0f, 0.0f},      // choir: a saw sung through "ah"
};
}  // namespace

void WindVoice::start(int model, float hz, float velocity, int32_t gate, float filter, float bright, float release,
                      float attack) {
    instrument_ = model >= 0 && model < kModelCount ? model : kFlute;
    const WindShape &w = kWinds[instrument_];
    dt_ = hz / kRate;
    velocity_ = velocity;
    gate_ = gate;
    attack_step_ = 1.0f / (w.attack * clamp(attack, 0.05f, 16.0f) * kRate);
    const float tail = instrument_ >= kStrings ? 0.3f : instrument_ == kOrgan ? 0.03f : 0.09f;
    release_keep_ = keep(tail * clamp(release, 0.1f, 16.0f));
    cutoff_ = clamp(hz * w.cutoff * exp2(4.0f * (clamp(filter, 0.0f, 1.0f) - 0.7f)) * clamp(bright, 0.1f, 4.0f), 200.0f,
                    16000.0f);
    if (stage_ == kIdle) {
        phase_ = 0.0f;
        lp1_ = lp2_ = hp_ = 0.0f;
        if (bore_) {                                   // the tube empty
            for (uint32_t i = 0; i < kBore; i++) bore_[i] = 0.0f;
            for (uint32_t i = 0; i < kSide; i++) side_[i] = 0.0f;
            reflect_lp_ = dc_in_ = dc_out_ = 0.0f;
        }
    }
    age_ = 0.0f;
    stage_ = kAttack;
}

bool WindVoice::init() {
    bore_ = new float[kBore];
    side_ = new float[kSide];
    if (!bore_ || !side_) return false;
    for (uint32_t i = 0; i < kBore; i++) bore_[i] = 0.0f;
    for (uint32_t i = 0; i < kSide; i++) side_[i] = 0.0f;
    return true;
}

namespace {
// A delay line's output `delay` frames back from `at` (the next to write), between two frames.
inline float tap(const float *line, uint32_t size, uint32_t at, float delay) {
    float pos = float(at) - delay;
    while (pos < 0.0f) pos += float(size);
    const uint32_t i = uint32_t(pos);
    const float f = pos - float(i);
    const float a = line[i % size], b = line[(i + 1) % size];
    return a + (b - a) * f;
}
}  // namespace

// The tube's lengths for the note (vibrato included): too low a note for it plays an octave up.
void WindVoice::tune(float dt) {
    const float period = 1.0f / (dt > 1e-5f ? dt : 1e-5f);
    float bore, side = 2.0f;
    switch (instrument_) {
    case kFlute:                                       // overblown: the bore a period and a half; the jet a third
        bore = 1.5f * (period > 400.0f ? 0.5f * period : period);   // (a flute goes no lower than 120 Hz: an octave up)
        while (bore > float(kBore - 2) || 0.32f * bore > float(kSide - 2)) bore *= 0.5f;
        side = 0.32f * bore;
        break;
    case kClarinet:                                    // closed at the reed: half the period (odd harmonics)
        bore = 0.5f * period - 0.75f;
        while (bore > float(kBore - 2)) bore *= 0.5f;
        break;
    default: {                                         // oboe, sax: a cone, the reed partway along (all harmonics)
        const float where = instrument_ == kOboe ? 0.4f : 0.2f, whole = period - 0.5f;
        bore = (1.0f - where) * whole;
        side = where * whole;
        while (bore > float(kBore - 2) || side > float(kSide - 2)) { bore *= 0.5f; side *= 0.5f; }
        break;
    }
    }
    bore_len_ = bore < 2.0f ? 2.0f : bore;
    side_len_ = side < 2.0f ? 2.0f : side;
}

// One frame of the blown tube (after Cook's STK Flute, Clarinet, Saxofony): the breath, with its noise, goes
// through a jet or a reed that answers the pressure coming back, so the noise is shaped by the note and melts in.
float WindVoice::tube(float breath, float dt) {
    tune(dt);
    const float back = tap(bore_, kBore, at_, bore_len_);
    float out;
    switch (instrument_) {
    case kFlute: {
        reflect_lp_ = -0.3f * back + 0.7f * reflect_lp_;   // the open end: inverted, the highs lost
        dc_out_ = reflect_lp_ - dc_in_ + 0.995f * dc_out_;  // no DC round the loop
        dc_in_ = reflect_lp_;
        const float t = dc_out_;
        side_[side_at_] = breath - 0.5f * t;           // into the jet...
        side_at_ = side_at_ + 1 < kSide ? side_at_ + 1 : 0;
        float jet = tap(side_, kSide, side_at_, side_len_);   // ...which reaches the edge later
        jet = clamp(jet * (jet * jet - 1.0f), -1.0f, 1.0f);   // and is split there
        bore_[at_] = jet + 0.5f * t;
        out = 0.3f * back;
        break;
    }
    case kClarinet: {
        const float filtered = 0.5f * (back + reflect_lp_);   // the bell: a gentle low-pass
        reflect_lp_ = back;
        const float diff = -0.95f * filtered - breath;
        const float reed = clamp(0.7f - 0.3f * diff, -1.0f, 1.0f);
        bore_[at_] = breath + diff * reed;
        out = back;
        break;
    }
    default: {                                         // oboe, sax
        const float short_back = tap(side_, kSide, side_at_, side_len_);
        const float t = -0.95f * 0.5f * (back + reflect_lp_);
        reflect_lp_ = back;
        out = t - short_back;
        const float diff = breath - out;
        const float reed = clamp(0.7f + 0.3f * diff, -1.0f, 1.0f);
        side_[side_at_] = t;
        side_at_ = side_at_ + 1 < kSide ? side_at_ + 1 : 0;
        bore_[at_] = breath - diff * reed - t;
        break;
    }
    }
    at_ = at_ + 1 < kBore ? at_ + 1 : 0;
    return out;
}

void WindVoice::render_add(float *out, uint32_t frames) {
    if (stage_ == kIdle) return;
    const WindShape &w = kWinds[instrument_];
    const float g = 1.0f - exp(-6.2831853f * cutoff_ / kRate);
    const float level = 0.2f * (0.45f + 0.55f * velocity_);
    for (uint32_t i = 0; i < frames; i++) {
        if (gate_ > 0 && --gate_ == 0) stage_ = kRelease;
        switch (stage_) {
        case kAttack:
            amp_ += attack_step_;
            if (amp_ >= 1.0f) { amp_ = 1.0f; stage_ = kHold; }
            break;
        case kHold: amp_ = 0.85f + (amp_ - 0.85f) * 0.9999f; break;
        case kRelease:
            amp_ *= release_keep_;
            if (amp_ < 1e-4f) { amp_ = 0.0f; stage_ = kIdle; return; }
            break;
        case kIdle: return;
        }
        // Vibrato, coming in after a quarter second.
        age_ += 1.0f / kRate;
        vibrato_ = wrap(vibrato_ + w.rate / kRate);
        const float depth = w.vibrato * clamp((age_ - 0.25f) * 2.0f, 0.0f, 1.0f);
        const float dt = dt_ * (1.0f + depth * sin_turns(vibrato_));
        float x;
        const bool blown = bore_ && instrument_ <= kSax;
        if (blown) {
            // The breath: pressure following the envelope, a little noise in it (more on the flute), and the tube.
            seed_ = seed_ * 1664525u + 1013904223u;
            const float noise = float(int32_t(seed_ >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
            // (each needs enough to sound: a reed about 0.6, the flute's jet about 1)
            const float push = instrument_ == kFlute ? 1.1f + 0.2f * velocity_ : instrument_ == kOboe ? 0.68f + 0.1f * velocity_
                                                                                    : 0.7f + 0.18f * velocity_;
            const float airy = instrument_ == kFlute ? 0.15f : 0.05f;
            const float env = amp_ > 0.85f ? 1.0f : amp_ * (1.0f / 0.85f);
            x = tube(env * push * (1.0f + airy * noise), dt) * (instrument_ == kFlute ? 2.0f : 1.0f);
            phase_ = wrap(phase_ + dt);
        } else switch (instrument_) {
        case kFlute: x = sin_turns(phase_) + 0.12f * sin_turns(wrap(2.0f * phase_)); break;
        case kClarinet: {                                      // a square: two saws half a turn apart
            const float p2 = wrap(phase_ + 0.5f);
            x = 0.6f * ((2.0f * phase_ - 1.0f - blep(phase_, dt)) - (2.0f * p2 - 1.0f - blep(p2, dt)));
            break;
        }
        case kOboe: {                                          // a narrow pulse
            const float p2 = wrap(phase_ + 0.82f);
            x = 0.7f * ((2.0f * phase_ - 1.0f - blep(phase_, dt)) - (2.0f * p2 - 1.0f - blep(p2, dt)));
            break;
        }
        case kOrgan:
            x = 0.5f * (sin_turns(phase_) + 0.6f * sin_turns(wrap(2.0f * phase_)) + 0.4f * sin_turns(wrap(3.0f * phase_)) +
                        0.25f * sin_turns(wrap(4.0f * phase_)));
            break;
        case kStrings: {
            const float dt2 = dt * 1.006f;
            x = 0.45f * ((2.0f * phase_ - 1.0f - blep(phase_, dt)) + (2.0f * phase2_ - 1.0f - blep(phase2_, dt2)));
            phase2_ = wrap(phase2_ + dt2);
            break;
        }
        case kChoir: {                                         // "ah": formants near 750 Hz and 1200 Hz
            const float saw = 2.0f * phase_ - 1.0f - blep(phase_, dt);
            const float f1 = 2.0f * sin_turns(0.5f * 750.0f / kRate), f2 = 2.0f * sin_turns(0.5f * 1200.0f / kRate);
            f1_low_ += f1 * f1_band_;
            f1_band_ += f1 * (saw - f1_low_ - 0.25f * f1_band_);
            f2_low_ += f2 * f2_band_;
            f2_band_ += f2 * (saw - f2_low_ - 0.3f * f2_band_);
            x = 0.35f * (f1_band_ + 0.6f * f2_band_) + 0.15f * saw;
            break;
        }
        default: x = 0.7f * (2.0f * phase_ - 1.0f - blep(phase_, dt)); break;   // the saxophone's saw
        }
        if (!blown) {
            phase_ = wrap(phase_ + dt);
            // Breath: noise, low-passed, following the level.
            seed_ = seed_ * 1664525u + 1013904223u;
            const float noise = float(int32_t(seed_ >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
            breath_lp_ += 0.2f * (noise - breath_lp_);
            x += w.breath * breath_lp_ * 3.0f;
        }
        // The tone: two low-passes (the sax opens with its level), a little drive, the lows trimmed.
        const float open = instrument_ == kSax ? 0.5f + 0.5f * amp_ * velocity_ : 1.0f;
        const float gg = g * open;
        lp1_ += gg * (x - lp1_);
        lp2_ += gg * (lp1_ - lp2_);
        float y = lp2_;
        if (w.drive > 0.0f) y = soft_clip(y * (1.0f + 2.0f * w.drive)) / (1.0f + 0.6f * w.drive);
        hp_ += 0.004f * (y - hp_);
        // (a blown tube makes its own swell: the envelope only fades its very end)
        out[i] += (y - hp_) * (blown ? (amp_ < 0.25f ? 4.0f * amp_ : 1.0f) : amp_) * level;
    }
}

}  // namespace easydaw
