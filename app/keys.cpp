#include "keys.hpp"
#include "temp.hpp"

#include "fast.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

constexpr float kRate = float(ENAGA_SAMPLE_RATE);

float keep(float seconds) { return exp(-1.0f / (seconds * kRate)); }
float max_of(float a, float b) { return a > b ? a : b; }

}  // namespace

// ---- pad ----

EASYDAW_STEP_CODE void PadVoice::start(float hz, float velocity, int32_t gate, float filter, float length, float attack,
                     float release, bool chip) {
    chip_ = chip;
    dt_ = hz / kRate;
    velocity_ = velocity;
    gate_ = gate;
    length = clamp(length, 0.2f, 2.0f);
    attack_step_ = 1.0f / (max_of(0.25f * length * clamp(attack, 0.02f, 16.0f), 0.004f) * kRate);   // (4 ms at least: no click when played again)
    release_keep_ = keep(max_of(0.5f * length * clamp(release, 0.1f, 16.0f), 0.008f));
    cutoff_ = 200.0f * exp2(6.0f * clamp(filter, 0.0f, 1.0f));   // 200 Hz to 12.8 kHz
    breath_ = breath_next_;
    if (stage_ == kIdle) phase_a_ = 0.0f, phase_b_ = 0.37f;
    stage_ = kAttack;
}

void PadVoice::note_off() {
    if (stage_ != kIdle) stage_ = kRelease;
}

void PadVoice::hurry() {
    if (stage_ != kIdle) stage_ = kRelease, release_keep_ = keep(0.003f);
}

void WindVoice::hurry() {
    if (stage_ != kIdle) stage_ = kRelease, release_keep_ = keep(0.003f);
}

// A block at a time through Enaga's oscillators and filter: two sines a little apart, the octave above and a soft
// twelfth (the strings are the saws), a low-pass, then the envelope.
void PadVoice::render_body(float *out, uint32_t frames) {
    if (stage_ == kIdle) return;
    const float g = tan_pi(clamp(cutoff_, 20.0f, 18000.0f) / kRate), k = 2.0f - 2.0f * 0.2f;
    enaga_svf_coefficients coef;
    coef.a1 = 1.0f / (1.0f + g * (g + k)), coef.a2 = g * coef.a1, coef.a3 = g * coef.a2, coef.k = k;
    // VAGUE: both saws' pitch swing (up to a third of a semitone, 3 to 6 Hz), and the level a little with it.
    lfo_ = wrap(lfo_ + float(frames) * (3.0f + 3.0f * wobble_) * wobble_rate_ / kRate);
    const float swing = wobble_ * sin_turns(lfo_), bend = 1.0f + 0.02f * swing;
    const float da = clamp(dt_ * 1.004f * bend, 0.0f, 0.16f), db = clamp(dt_ * 0.996f * bend, 0.0f, 0.16f);   // about 7 cents apart
    // The level glides across the block to this one: played again harder or softer while it sounds (played fast),
    // or VAGUE's swing, it jumped at the block's start, a click each time (simon: NAPPE played fast).
    const float level = 0.16f * velocity_ * (1.0f + 0.25f * swing);
    float lv = level_ >= 0.0f ? level_ : level;
    const float dl = (level - lv) / float(frames);
    enaga_svf filter = {ic1_, ic2_};
    float amp = amp_;
    uint32_t done = 0;
    while (done < frames && stage_ != kIdle) {
        uint32_t n = frames - done;
        if (n > ENAGA_BLOCK_FRAMES) n = ENAGA_BLOCK_FRAMES;
        bool closing = false;
        if (gate_ > 0) {                       // its time held ends in this block: up to there, then let go
            if (uint32_t(gate_) <= n) n = uint32_t(gate_), closing = true;
            gate_ -= int32_t(n);
        }
        float x[ENAGA_BLOCK_FRAMES] = {};
        const float pa = wrap(phase_a_ + float(done) * da), pb = wrap(phase_b_ + float(done) * db);
        enaga_oscillator o;
        if (chip_) {                           // 8 BITS: a quarter pulse and an eighth one, a little apart, plain (no band
            float qa = pa, qb = pb;            // limiting), in 16 steps; no filter after: the converter below is the sound
            for (uint32_t i = 0; i < n; i++) {
                x[i] = chip_step16(0.55f * chip_pulse(qa, 0.25f) + 0.4f * chip_pulse(qb, 0.125f));
                qa += da, qa -= qa >= 1.0f ? 1.0f : 0.0f;
                qb += db, qb -= qb >= 1.0f ? 1.0f : 0.0f;
            }
        } else {
        enaga_oscillator_reset(&o, pa);
        enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SINE, da, reciprocal(da > 1e-6f ? da : 1e-6f), 1.4f, 0.5f);
        enaga_oscillator_reset(&o, pb);
        enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SINE, db, reciprocal(db > 1e-6f ? db : 1e-6f), 1.4f, 0.5f);
        enaga_oscillator_reset(&o, wrap(2.0f * pb));
        enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SINE, 2.0f * db, reciprocal(2.0f * db > 1e-6f ? 2.0f * db : 1e-6f), 0.84f, 0.5f);
        enaga_oscillator_reset(&o, wrap(3.0f * pa));
        enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SINE, 3.0f * da, reciprocal(3.0f * da > 1e-6f ? 3.0f * da : 1e-6f), 0.35f, 0.5f);
        }
        if (breath_ > 0.0f) {                  // SOUFFLE: air (noise less its lows), shaped by the filter below
            const float air = 0.45f * breath_ * (1.0f / float(1 << 23));
            uint32_t seed = air_seed_;
            float lp = air_lp_;
            for (uint32_t i = 0; i < n; i++) {
                seed = seed * 1664525u + 1013904223u;
                const float w = air * float(int32_t(seed >> 8) - (1 << 23));
                lp += 0.05f * (w - lp);
                x[i] += w - lp;
            }
            air_seed_ = seed, air_lp_ = lp;
        }
        if (!chip_) enaga_svf_process(&filter, &coef, ENAGA_SVF_LOW, x, x, int(n));
        // The envelope, the same all through this part: rising (to 1), held, or falling.
        const float mul = stage_ == kRelease ? release_keep_ : 1.0f, add = stage_ == kAttack ? attack_step_ : 0.0f;
        float *const o_out = out + done;
        for (uint32_t i = 0; i < n; i++) {
            amp = amp * mul + add;
            amp = amp < 1.0f ? amp : 1.0f;
            lv += dl;
            x[i] *= amp * lv;
        }
        if (chip_) dac_.run(x, n);             // 8 BITS: the voice through its own 8-bit converter (volume included)
        enaga_add(o_out, x, int(n));
        done += n;
        if (stage_ == kAttack && amp >= 1.0f) stage_ = kHold;
        if (closing && stage_ != kRelease) stage_ = kRelease;
        if (stage_ == kRelease && amp < 1e-4f) amp = 0.0f, stage_ = kIdle;
    }
    ic1_ = filter.s1, ic2_ = filter.s2, amp_ = amp;
    level_ = stage_ == kIdle ? -1.0f : lv;
    phase_a_ = wrap(phase_a_ + float(done) * da);
    phase_b_ = wrap(phase_b_ + float(done) * db);
}

// ---- piano ----

EASYDAW_STEP_CODE void PianoVoice::start(float hz, float velocity, int32_t gate, float filter, float length, float bright, int model) {
    // Each: the modulator's ratio, the tine's, how long it rings (times), the bark (times), how fast they fade.
    // kind 1: an acoustic piano (partials, two strings, the hammer); 2: a clavinet (FM, hard, driven).
    struct Model { float ratio, tine_ratio, length, bark, index_s, floor, tine, tine_s; int kind; };
    static constexpr Model kModels[9] = {
        {1.0f, 14.0f, 1.0f, 1.0f, 0.35f, 0.25f, 0.0f, 0.025f, 1},     // an acoustic piano
        {1.0f, 14.0f, 1.0f, 1.0f, 0.35f, 0.25f, 0.35f, 0.025f, 0},    // the Rhodes
        {1.0f, 3.0f, 0.55f, 3.2f, 0.18f, 0.9f, 0.25f, 0.01f, 2},      // a clavinet: biting, nasal, driven
        {1.0f, 1.0f, 1.8f, 1.0f, 0.35f, 0.25f, 0.0f, 0.025f, 6},      // bells: struck modes (resonators), long
        {1.0f, 1.0f, 0.5f, 0.5f, 0.05f, 0.0f, 0.0f, 0.05f, 6},        // a marimba: a wooden bar's modes, short
        {1.0f, 1.0f, 0.9f, 0.15f, 0.2f, 0.0f, 0.0f, 0.12f, 6},        // a kalimba: a steel tine's modes
        {1.0f, 1.0f, 1.0f, 1.0f, 0.1f, 0.0f, 0.0f, 0.01f, 5},         // a guitar: a plucked string in a wooden body
        {1.0f, 1.0f, 0.45f, 1.0f, 0.1f, 0.0f, 0.0f, 0.01f, 3},        // 8B PIANO: a quarter pulse, short
        {1.0f, 1.0f, 0.9f, 1.0f, 0.1f, 0.0f, 0.0f, 0.01f, 4},         // 8B CLOCHE: a stepped triangle, an octave up first
    };
    const Model &m = kModels[model >= 0 && model < 9 ? model : 0];
    kind_ = m.kind;
    ratio_ = m.ratio * (1.0f + 0.35f * inharmonic_);   // (BRUIT's FM: deeper, on the note's own ratio: harmonic)
    attack_step_ = 1.0f / ((0.002f + 0.2f * onset_ * onset_) * kRate);
    tine_ratio_ = m.tine_ratio;
    length = clamp(length, 0.2f, 8.0f) * m.length;   // (DECLIN reaches every model: the clamp before the model's own)
    index_s_ = m.index_s * (1.0f - 0.7f * damp_);     // AMORTI: the bark and the tine gone sooner
    index_floor_ = m.floor + 2.5f * fm_;              // BRUIT's FM: it stays, not only in the hit
    tine_s_ = m.tine_s * (1.0f - 0.7f * damp_);
    index_keep_ = keep(index_s_);
    tine_keep_ = keep(tine_s_);
    release_keep_ = keep(0.12f);
    dt_ = hz / kRate;
    velocity_ = velocity;
    gate_ = gate;
    released_ = false;
    attack_ = true;
    offset_ = amp_ > 1e-4f ? last_ : 0.0f;   // still sounding: from where it was, not from a jump
    dac_ = ChipDac();                        // (8 BITS: the converter afresh, the old sound carried by offset_)
    amp_ = 0.0f;
    lp_ = 0.0f;
    // Low notes ring longer, as on the real thing.
    decay_keep_ = keep(clamp(length, 0.05f, 16.0f) * 2.2f * clamp(220.0f / hz, 0.4f, 2.0f));
    index_ = (0.4f + 1.6f * velocity * velocity) * clamp(bright, 0.1f, 4.0f) * m.bark * (1.0f + 2.0f * hard_) + 6.0f * fm_;   // the bark (MARTEAU: harder)
    tine_ = m.tine * velocity * (1.0f + 2.0f * hard_);
    lp_coef_ = 1.0f - exp(-6.2831853f * 300.0f * exp2(6.0f * clamp(filter, 0.0f, 1.0f)) / kRate);
    phase_ = mod_phase_ = tine_phase_ = 0.0f;
    blip_ = kind_ == 4 ? uint32_t(0.035f * kRate) : 0;
    chip_bright_ = clamp(bright, 0.1f, 4.0f) * (1.0f + hard_);
    // CORPS: a wooden body under the sound (the guitar's own box made bigger; the others a soundboard, around 180 Hz).
    body_mix_ = body_;
    if (kind_ != 5 && body_ > 0.0f) {
        const float r = exp(-3.14159f * 90.0f / kRate), w = 180.0f / kRate;
        body_a1_ = 2.0f * r * cos_turns(w), body_a2_ = r * r;
        body_in_ = 1.0f - r;
    }
    bow_ = kind_ == 5 && hard_ > 0.6f ? (hard_ - 0.6f) * 2.5f : 0.0f;   // GUITARE: the bow, past 0.6
    if (kind_ == 1) {                                  // the partials: higher ones softer, brighter hit harder, shorter
        const float ring = clamp(length, 0.05f, 16.0f) * 7.0f * clamp(220.0f / hz, 0.5f, 2.5f);
        decay_keep_ = keep(30.0f);                     // the partials fade on their own
        for (int n = 0; n < kResonators; n++) {
            const int p = n < kPartials ? n : n - kPartials;       // its partial (the second strings: 0 and 1)
            const float k = float(p + 1);
            const float turns = dt_ * k * sqrt(1.0f + (0.0004f + 0.006f * inharmonic_ + 0.04f * fm_) * k * k) * (n < kPartials ? 1.0f : 1.0009f);   // stretch
            float level = exp2(-1.1f * float(p)) * (p == 0 ? 1.0f : (0.35f + 0.9f * velocity * clamp(bright, 0.1f, 3.0f)) * (1.0f + 1.5f * hard_));
            if (p < kStrings2) level *= 0.5f;                      // the lowest two: two strings, a hair apart (beats)
            const float r = turns < 0.45f ? keep(ring / ((1.0f + 0.7f * float(p)) * (1.0f + 3.0f * damp_ * float(p)))) : 0.0f;   // above Nyquist: none; AMORTI
            res_a_[n] = 2.0f * r * sin_turns(turns + 0.25f);       // 2 r cos w
            res_b_[n] = r * r;
            res_y2_[n] = 0.0f;                                     // y(-1)... then y(0) = level r sin w
            res_y1_[n] = level * r * sin_turns(turns);
            res_level_[n] = r > 0.0f ? level : 0.0f;
            float fall = r;                                        // r to the 64th: a block's fall
            for (int s = 0; s < 6; s++) fall *= fall;
            res_block_[n] = fall;
        }
        hammer_ = 0.25f * velocity * (1.0f + 3.0f * hard_);
        hammer_lp_ = 0.0f;
    }
    if (kind_ == 6) {                                  // struck modes (a bar, a tine, a bell): the piano's resonators
        // Each model's modes (times the note) and levels; INHARMONIE: wood (the upper ones die at once) to metal (they
        // ring, a little further apart); BRUIT's FM: further still (a clang). The mallet: a short knock (BRILLANT).
        static constexpr float kModes[3][kPartials] = {{1.0f, 2.0f, 2.4f, 3.0f, 4.1f}, {1.0f, 3.93f, 9.2f, 0.0f, 0.0f},
                                                      {1.0f, 5.4f, 13.0f, 0.0f, 0.0f}};
        static constexpr float kLevels[3][kPartials] = {{1.0f, 0.6f, 0.45f, 0.3f, 0.2f}, {1.0f, 0.35f, 0.12f, 0.0f, 0.0f},
                                                       {1.0f, 0.25f, 0.08f, 0.0f, 0.0f}};
        const int w = model == 3 ? 0 : model == 4 ? 1 : 2;
        const float b = clamp(bright, 0.1f, 3.0f);
        const float ring = clamp(length, 0.05f, 16.0f) * 2.5f * clamp(220.0f / hz, 0.5f, 2.0f);
        const float damp = 0.3f + 3.0f * (1.0f - inharmonic_);
        decay_keep_ = keep(30.0f);
        for (int n = 0; n < kResonators; n++) {
            const float ratio = n < kPartials ? kModes[w][n] : 0.0f;
            const float spread = 1.0f + (0.04f * inharmonic_ + 0.25f * fm_) * float(n);
            const float turns = dt_ * ratio * spread;
            // DURETE (the mallet): soft, the upper modes hardly there; hard, they ring out as loud as the first (KALIMBA too).
            const float level = n < kPartials ? kLevels[w][n] * (n ? (0.15f + 1.3f * velocity * b) * (1.0f + 1.5f * hard_) : 1.0f) : 0.0f;
            const float r = ratio > 0.0f && turns < 0.45f ? keep(ring / ((1.0f + damp * float(n)) * (1.0f + 3.0f * damp_ * float(n)))) : 0.0f;
            res_a_[n] = 2.0f * r * sin_turns(turns + 0.25f);
            res_b_[n] = r * r;
            res_y2_[n] = 0.0f;
            res_y1_[n] = level * r * sin_turns(turns);
            res_level_[n] = r > 0.0f ? level : 0.0f;
            float fall = r;
            for (int q = 0; q < 6; q++) fall *= fall;
            res_block_[n] = fall;
        }
        hammer_ = 0.12f * velocity * b * (m.bark > 0.6f ? m.bark : 0.6f) * (1.0f + 3.0f * hard_);   // (a hard mallet's knock heard on each)
        hammer_lp_ = 0.0f;
    }
    if (kind_ == 5) {                                  // the string: plucked (filtered noise), then it rings on its own
        decay_keep_ = keep(30.0f);
        const float b = clamp(bright, 0.1f, 4.0f);
        // Its tone each turn (BRILLANT, DURETE): darker loses the highs sooner. The one pole delays (1-c)/c of a sample.
        const float c = clamp((0.32f + 0.22f * b) * (1.0f - 0.5f * damp_), 0.15f, 0.97f);   // (AMORTI: darker each turn)
        const float period = clamp(kRate / hz, 8.0f, float(kString - 4)) - (1.0f - c) / c;
        string_len_ = int(period);
        string_frac_ = period - float(string_len_);
        string_tone_ = c;
        // How long it rings (DECLIN, RELACHE): low strings longer; to a thousandth in that time.
        const float ring = clamp(length, 0.05f, 16.0f) * 10.0f * clamp(220.0f / hz, 0.5f, 2.0f);
        string_gain_ = exp(-6.9f * period / (ring * kRate));
        // The pluck: noise, softer when played soft; INHARMONIE plucks nearer the bridge (twangier: the pick's
        // place takes out the harmonics that have a node there). BRUIT's FM half: the amp driven (overdrive).
        // MARTEAU: the finger (as made), to a pick at 0.6 (brighter, nearer the bridge).
        const float pick_h = hard_ < 0.6f ? hard_ * (1.0f / 0.6f) : 1.0f;
        const float soft = clamp(0.25f + 0.6f * velocity * b + 0.7f * pick_h, 0.1f, 1.0f);
        const int pick = int(float(string_len_) * (0.3f - 0.24f * inharmonic_ - 0.04f * pick_h)) + 1;
        bow_now_ = 0.0f;
        uint32_t seed = seed_;
        float lp = 0.0f, prev[kString / 4];
        const int keep_back = pick < kString / 4 ? pick : kString / 4 - 1;
        for (int j = 0; j < string_len_; j++) {
            seed = seed * 1664525u + 1013904223u;
            lp += soft * (float(int32_t(seed)) * (1.0f / 2147483648.0f) - lp);
            const float back = j >= keep_back ? prev[(j - keep_back) % (kString / 4)] : 0.0f;
            prev[j % (kString / 4)] = lp;
            string_[(string_at_ + j) & (kString - 1)] = lp - back;
        }
        string_[(string_at_ - 1) & (kString - 1)] = 0.0f;
        string_at_ = (string_at_ + string_len_) & (kString - 1);
        seed_ = seed;
        string_lp_ = 0.0f;
        // The body: a wooden box ringing around 110 Hz (two poles).
        const float r = exp(-3.14159f * 60.0f / kRate), w = 110.0f / kRate;
        body_a1_ = 2.0f * r * cos_turns(w), body_a2_ = r * r;
        body_in_ = 1.0f - r;
        drive_ = fm_;
    }
}

void PianoVoice::note_off() {
    released_ = true;
}

void PianoVoice::hurry() {
    released_ = true;
    release_keep_ = keep(0.003f);
}

// Written for the unit's processor, in stages of short loops with the state in locals: the level, the sound
// (the partials, or the FM: its modulator and tine turned by rotation, one sine a sample), then the tone.
void PianoVoice::render_add(float *out, uint32_t frames) {
    for (; frames > ENAGA_BLOCK_FRAMES; frames -= ENAGA_BLOCK_FRAMES, out += ENAGA_BLOCK_FRAMES)
        render_add(out, ENAGA_BLOCK_FRAMES);           // (more than a block: a block at a time)
    if (!active()) return;
    float amp[ENAGA_BLOCK_FRAMES], x[ENAGA_BLOCK_FRAMES];
    // The level: 2 ms up, then fading (faster once let go).
    float a = amp_;
    bool attack = attack_, released = released_;
    for (uint32_t done = 0; done < frames;) {
        uint32_t n = frames - done;
        bool closing = false;
        if (gate_ > 0) {                               // its time held ends in this block: let go from there
            if (uint32_t(gate_) <= n) n = uint32_t(gate_) - 1, closing = true;
            gate_ = closing ? 0 : gate_ - int32_t(n);
        }
        float *const o = amp + done;
        if (attack) {
            const float step = attack_step_;
            for (uint32_t i = 0; i < n; i++) {
                a += step;
                a = a < 1.0f ? a : 1.0f;
                o[i] = a;
            }
            attack = a < 1.0f;
        } else {
            const float mul = released ? release_keep_ : decay_keep_;
            for (uint32_t i = 0; i < n; i++) {
                a *= mul;
                o[i] = a;
            }
        }
        done += n;
        if (closing) released = true;
    }
    amp_ = a, attack_ = attack, released_ = released;
    if (kind_ == 1 || kind_ == 6) {                    // two strings a hair apart (or a bar's modes), and the hammer's knock
        enaga_clear(x, int(frames));
        // y(n+1) = a y(n) - b y(n-1), only those still heard, all in one loop (the processor works on them at once:
        // each waits only on its own last value; the missing ones ring at 0).
        static_assert(kResonators <= 8, "one pass of eight");
        float ra[8], rb[8], y1[8], y2[8];
        int count = 0;
        for (int k = 0; k < kResonators; k++) {
            if (res_level_[k] < 1e-4f) { ra[k] = rb[k] = y1[k] = y2[k] = 0.0f; continue; }
            res_level_[k] *= res_block_[k];
            ra[k] = res_a_[k], rb[k] = res_b_[k], y1[k] = res_y1_[k], y2[k] = res_y2_[k];
            count++;
        }
        for (int k = kResonators; k < 8; k++) ra[k] = rb[k] = y1[k] = y2[k] = 0.0f;
        // Two samples a turn, both from the two before (y(n+2) = (a a - b) y(n+1) - a b y(n)): half the wait on the
        // unit, whose multiplier takes these one after the other. What is heard is the two samples already there
        // (summed while the next are worked out): the same sound, 0.04 ms later.
        if (count > 4) {
            float a1 = y1[0], a2 = y2[0], b1 = y1[1], b2 = y2[1], c1 = y1[2], c2 = y2[2], d1 = y1[3], d2 = y2[3];
            float e1 = y1[4], e2 = y2[4], f1 = y1[5], f2 = y2[5], g1 = y1[6], g2 = y2[6], h1 = y1[7], h2 = y2[7];
            const float aa = ra[0], ab = rb[0], ba = ra[1], bb = rb[1], ca = ra[2], cb = rb[2], da = ra[3], db = rb[3];
            const float ea = ra[4], eb = rb[4], fa = ra[5], fb = rb[5], ga = ra[6], gb = rb[6], ha = ra[7], hb = rb[7];
            const float aA = aa * aa - ab, aB = aa * ab, bA = ba * ba - bb, bB = ba * bb, cA = ca * ca - cb, cB = ca * cb, dA = da * da - db, dB = da * db;
            const float eA = ea * ea - eb, eB = ea * eb, fA = fa * fa - fb, fB = fa * fb, gA = ga * ga - gb, gB = ga * gb, hA = ha * ha - hb, hB = ha * hb;
            uint32_t i = 0;
            for (; i + 1 < frames; i += 2) {
                x[i] += ((a2 + b2) + (c2 + d2)) + ((e2 + f2) + (g2 + h2));
                x[i + 1] += ((a1 + b1) + (c1 + d1)) + ((e1 + f1) + (g1 + h1));
                const float a = aa * a1 - ab * a2, b = ba * b1 - bb * b2, c = ca * c1 - cb * c2, d = da * d1 - db * d2;
                const float e = ea * e1 - eb * e2, f = fa * f1 - fb * f2, g = ga * g1 - gb * g2, h = ha * h1 - hb * h2;
                a1 = aA * a1 - aB * a2, b1 = bA * b1 - bB * b2, c1 = cA * c1 - cB * c2, d1 = dA * d1 - dB * d2;
                e1 = eA * e1 - eB * e2, f1 = fA * f1 - fB * f2, g1 = gA * g1 - gB * g2, h1 = hA * h1 - hB * h2;
                a2 = a, b2 = b, c2 = c, d2 = d, e2 = e, f2 = f, g2 = g, h2 = h;
            }
            if (i < frames) {                          // (an odd one left)
                x[i] += ((a2 + b2) + (c2 + d2)) + ((e2 + f2) + (g2 + h2));
                const float a = aa * a1 - ab * a2, b = ba * b1 - bb * b2, c = ca * c1 - cb * c2, d = da * d1 - db * d2;
                const float e = ea * e1 - eb * e2, f = fa * f1 - fb * f2, g = ga * g1 - gb * g2, h = ha * h1 - hb * h2;
                a2 = a1, a1 = a, b2 = b1, b1 = b, c2 = c1, c1 = c, d2 = d1, d1 = d;
                e2 = e1, e1 = e, f2 = f1, f1 = f, g2 = g1, g1 = g, h2 = h1, h1 = h;
            }
            y1[0] = a1, y2[0] = a2, y1[1] = b1, y2[1] = b2, y1[2] = c1, y2[2] = c2, y1[3] = d1, y2[3] = d2;
            y1[4] = e1, y2[4] = e2, y1[5] = f1, y2[5] = f2, y1[6] = g1, y2[6] = g2, y1[7] = h1, y2[7] = h2;
        } else if (count > 0) {                        // (four or fewer: those packed into one loop of four)
            int live[4], m = 0;
            for (int k = 0; k < kResonators && m < 4; k++) if (res_level_[k] >= 1e-4f || ra[k] != 0.0f) live[m++] = k;
            for (int q = m; q < 4; q++) live[q] = 7;   // (a zero one)
            const int p = live[0], q = live[1], r = live[2], t = live[3];
            float a1 = y1[p], a2 = y2[p], b1 = y1[q], b2 = y2[q], c1 = y1[r], c2 = y2[r], d1 = y1[t], d2 = y2[t];
            const float aa = ra[p], ab = rb[p], ba = ra[q], bb = rb[q], ca = ra[r], cb = rb[r], da = ra[t], db = rb[t];
            const float aA = aa * aa - ab, aB = aa * ab, bA = ba * ba - bb, bB = ba * bb, cA = ca * ca - cb, cB = ca * cb, dA = da * da - db, dB = da * db;
            uint32_t i = 0;
            for (; i + 1 < frames; i += 2) {
                x[i] += (a2 + b2) + (c2 + d2);
                x[i + 1] += (a1 + b1) + (c1 + d1);
                const float a = aa * a1 - ab * a2, b = ba * b1 - bb * b2, c = ca * c1 - cb * c2, d = da * d1 - db * d2;
                a1 = aA * a1 - aB * a2, b1 = bA * b1 - bB * b2, c1 = cA * c1 - cB * c2, d1 = dA * d1 - dB * d2;
                a2 = a, b2 = b, c2 = c, d2 = d;
            }
            if (i < frames) {
                x[i] += (a2 + b2) + (c2 + d2);
                const float a = aa * a1 - ab * a2, b = ba * b1 - bb * b2, c = ca * c1 - cb * c2, d = da * d1 - db * d2;
                a2 = a1, a1 = a, b2 = b1, b1 = b, c2 = c1, c1 = c, d2 = d1, d1 = d;
            }
            y1[p] = a1, y2[p] = a2, y1[q] = b1, y2[q] = b2, y1[r] = c1, y2[r] = c2, y1[t] = d1, y2[t] = d2;
        }
        for (int k = 0; k < kResonators; k++)
            if (res_level_[k] >= 1e-4f) res_y1_[k] = y1[k], res_y2_[k] = y2[k];
        // Every partial rung out and the knock gone: the note is over, even held (a struck note doesn't sustain: no
        // silent voice left working, and its pad's light goes out with the sound).
        if (count == 0 && hammer_ <= 1e-5f && !attack_) amp_ = 0.0f;
        if (hammer_ > 1e-5f) {                         // (the knock gone, after a twentieth of a second: no more noise)
            uint32_t seed = seed_;
            float hl = hammer_lp_, h = hammer_;
            for (uint32_t i = 0; i < frames; i++) {
                seed = seed * 1664525u + 1013904223u;
                hl += 0.15f * (float(int32_t(seed)) * (1.0f / 2147483648.0f) - hl);
                x[i] += hl * h;
                h *= 0.995f;
            }
            seed_ = seed, hammer_lp_ = hl, hammer_ = h;
        }
        enaga_scale(x, int(frames), 1.1f);
    } else if (kind_ == 5) {                           // the guitar: the string turns, then its body
        float *const d = string_;
        constexpr int mask = kString - 1;
        int at = string_at_;
        const int len = string_len_;
        const float f = string_frac_, c = string_tone_;
        float lp = string_lp_;
        // MARTEAU past 0.6: a bow. While held it keeps pushing a sawtooth (a bowed string's own shape) into the string,
        // coming in over about a tenth of a second; the string loses little meanwhile (as loud as plucked, never louder).
        const float bow_to = released_ ? 0.0f : bow_;
        const float bow_from = bow_now_, bow_step = (bow_to - bow_from) * 0.2f / float(frames);
        bow_now_ = bow_from + (bow_to - bow_from) * 0.2f;
        const float g = bow_from > 0.0f || bow_to > 0.0f ? string_gain_ + (0.995f - string_gain_) * (bow_to > 0.0f && string_gain_ < 0.995f ? 1.0f : 0.0f) : string_gain_;
        float bw = bow_from, bp = bow_phase_;
        const float bdt = dt_;
        for (uint32_t i = 0; i < frames; i++) {
            const float a0 = d[(at - len) & mask], a1 = d[(at - len - 1) & mask];
            lp += c * (a0 + f * (a1 - a0) - lp);
            bp += bdt;
            bp -= float(int(bp));
            bw += bow_step;
            const float y = lp * g + 0.003f * bw * (2.0f * bp - 1.0f);
            d[at] = y;
            x[i] = y;
            at = (at + 1) & mask;
        }
        string_at_ = at, string_lp_ = lp, bow_phase_ = bp;
        float heard = 0.0f;                            // rung out: the voice stops (no work for a silent string)
        for (uint32_t i = 0; i < frames; i++) heard += x[i] * x[i];
        if (heard < 1e-9f * float(frames) && !attack_ && bow_now_ < 1e-3f) amp_ = 0.0f;
        float y1 = body_y1_, y2 = body_y2_;
        const float ba1 = body_a1_, ba2 = body_a2_, bin = body_in_, bm = 6.0f * (1.0f + 2.0f * body_mix_);   // CORPS: the box louder
        // As loud as the other pianos whatever MARTEAU and CORPS (simon: it clipped hard): it came out about 4 times
        // louder as made, up to 40 times with the body and the bow.
        const float level = 0.22f / ((1.0f + 2.0f * body_mix_) * (1.0f + 2.2f * bow_));
        const float dry = 1.4f * level, box = bm * level;
        for (uint32_t i = 0; i < frames; i++) {
            const float y = bin * x[i] + ba1 * y1 - ba2 * y2;
            y2 = y1, y1 = y;
            x[i] = dry * x[i] + box * y;
        }
        body_y1_ = y1, body_y2_ = y2;
        if (drive_ > 0.0f) {                           // BRUIT's second half: the amp, driven
            const float in = 1.0f + 10.0f * drive_, outg = 1.0f / (1.0f + 1.5f * drive_);
            enaga_soft_clip_buffer(x, int(frames), in);
            enaga_scale(x, int(frames), outg);
        }
    } else if (kind_ >= 3) {                           // 8 BITS: plain waves in 16 steps (kinds 3, 4; 5 and 6 above)
        const float dt = blip_ > 0 ? 2.0f * dt_ : dt_;
        blip_ = blip_ > frames ? blip_ - frames : 0;
        // Plain waves (no band limiting), in 16 steps. BRILLANT, DURETE: the pulse thinner (8B PIANO), the triangle
        // towards a square (8B CLOCHE). INHARMONIE (and BRUIT's FM): a second chip voice, an odd partial above.
        const float b = chip_bright_, width = clamp(0.25f / sqrt(b), 0.06f, 0.5f), sq = clamp((b - 1.0f) * 0.3f, 0.0f, 0.7f);
        const float odd = inharmonic_ + fm_, odd_g = 0.4f * (odd > 1.0f ? 1.0f : odd);
        const float d2 = clamp(dt * (2.0f + 0.8f * inharmonic_ + 0.41f * fm_), 0.0f, 0.45f);
        float p = phase_, p2 = phase2_chip_;
        for (uint32_t i = 0; i < frames; i++) {
            const float w = kind_ == 3 ? 0.9f * chip_pulse(p, width)
                                       : 0.9f * ((1.0f - sq) * chip_triangle(p) + sq * chip_pulse(p, 0.5f));
            x[i] = chip_step16(w + odd_g * chip_pulse(p2, 0.5f));
            p += dt, p -= p >= 1.0f ? 1.0f : 0.0f;
            p2 += d2, p2 -= p2 >= 1.0f ? 1.0f : 0.0f;
        }
        phase_ = p;
        if (odd > 0.0f) phase2_chip_ = p2;
    } else {
        const float dt = dt_, md = ratio_ * dt, td = tine_ratio_ * dt;
        float p = phase_, index = 0.16f * index_, tine = tine_;
        const float floor = 0.16f * index_floor_, ik = index_keep_, tk = tine_keep_;
        // In stages: the modulator's and the tine's sines by Enaga's oscillator; then what each sample takes from the
        // one before (phase, levels: short sums); then the carrier's sines, four side by side, which wait on nothing
        // (all in one loop with its own sines: 76 cycles a sample on the unit).
        float turn[ENAGA_BLOCK_FRAMES];
        if (md > 0.0f && md < 0.49f && td > 0.0f && td < 0.49f) {
            enaga_oscillator mo, to;
            enaga_oscillator_reset(&mo, mod_phase_);
            enaga_oscillator_reset(&to, tine_phase_);
            enaga_clear(turn, int(frames));
            enaga_clear(x, int(frames));
            enaga_oscillator_add(&mo, turn, int(frames), ENAGA_WAVE_SINE, md, 1.0f / md, 1.0f, 0.5f);
            enaga_oscillator_add(&to, x, int(frames), ENAGA_WAVE_SINE, td, 1.0f / td, 1.0f, 0.5f);
            for (uint32_t i = 0; i < frames; i++) {
                turn[i] = p + index * turn[i];
                x[i] *= tine;
                p += dt;
                p -= p >= 1.0f ? 1.0f : 0.0f;
                index = floor + (index - floor) * ik;
                tine *= tk;
            }
        } else {                                       // (a partial past half the sample rate: as it was)
            const float mr = cos_turns(md), mq = sin_turns(md), tr = cos_turns(td), tq = sin_turns(td);
            float ms = sin_turns(mod_phase_), mc = cos_turns(mod_phase_), ts = sin_turns(tine_phase_), tc = cos_turns(tine_phase_);
            for (uint32_t i = 0; i < frames; i++) {
                turn[i] = p + index * ms;
                x[i] = tine * ts;
                p += dt;
                p -= p >= 1.0f ? 1.0f : 0.0f;
                index = floor + (index - floor) * ik;
                tine *= tk;
                const float nm = mc * mr - ms * mq, nt = tc * tr - ts * tq;
                ms = ms * mr + mc * mq, ts = ts * tr + tc * tq;
                mc = nm, tc = nt;
            }
        }
        uint32_t i = 0;
        for (; i + 3 < frames; i += 4) {
            const float t0 = turn[i], t1 = turn[i + 1], t2 = turn[i + 2], t3 = turn[i + 3];
            const float s0 = sin_flat(t0), s1 = sin_flat(t1), s2 = sin_flat(t2), s3 = sin_flat(t3);
            x[i] += s0, x[i + 1] += s1, x[i + 2] += s2, x[i + 3] += s3;
        }
        for (; i < frames; i++) x[i] += sin_flat(turn[i]);
        phase_ = p, index_ = index * (1.0f / 0.16f), tine_ = tine;
        mod_phase_ = wrap(mod_phase_ + float(frames) * md);
        tine_phase_ = wrap(tine_phase_ + float(frames) * td);
        if (kind_ == 2) {                              // the clavinet, driven
            enaga_soft_clip_buffer(x, int(frames), 2.2f);
            enaga_scale(x, int(frames), 0.8f);
        }
    }
    if (body_mix_ > 0.0f && kind_ != 5) {              // CORPS: a soundboard ringing under it (the guitar has its own box)
        float y1 = body_y1_, y2 = body_y2_;
        const float ba1 = body_a1_, ba2 = body_a2_, bin = body_in_, bm = 8.0f * body_mix_;
        for (uint32_t i = 0; i < frames; i++) {
            const float y = bin * x[i] + ba1 * y1 - ba2 * y2;
            y2 = y1, y1 = y;
            x[i] += bm * y;
        }
        body_y1_ = y1 - y1 == 0.0f ? y1 : 0.0f, body_y2_ = y2 - y2 == 0.0f ? y2 : 0.0f;
    }
    const bool chip = kind_ == 3 || kind_ == 4;
    const float c = chip ? 1.0f : lp_coef_, level = 0.3f * velocity_;   // (8 BITS: no low-pass)
    float lp = lp_, offset = offset_, last = last_;
    if (chip) {                                  // 8 BITS: the volume, then the voice's own 8-bit converter
        for (uint32_t i = 0; i < frames; i++) x[i] *= amp[i] * level;
        dac_.run(x, frames);
        for (uint32_t i = 0; i < frames; i++) {
            offset *= 0.985f;
            last = x[i] + offset;
            out[i] += last;
        }
        lp_ = 0.0f, offset_ = offset, last_ = last;
        if (amp_ < 1e-4f && !attack_ && offset_ < 1e-4f && offset_ > -1e-4f) amp_ = 0.0f, last_ = 0.0f;
        return;
    }
    if (offset == 0.0f && frames > 0) {                // (as below, by Enaga's block functions: quicker on the unit)
        enaga_one_pole p = {lp};
        enaga_one_pole_process(&p, c, x, x, int(frames));
        enaga_mix_product(out, x, amp, int(frames), level);
        lp = p.y, last = x[frames - 1] * amp[frames - 1] * level;
    } else {
        for (uint32_t i = 0; i < frames; i++) {
            lp += c * (x[i] - lp);
            offset *= 0.985f;                          // the note before, gone in about 3 ms
            last = lp * amp[i] * level + offset;
            out[i] += last;
        }
        if (offset < 1e-6f && offset > -1e-6f) offset = 0.0f;
    }
    lp_ = lp, offset_ = offset, last_ = last;
    if (amp_ < 1e-4f && !attack_ && offset_ < 1e-4f && offset_ > -1e-4f) amp_ = 0.0f, last_ = 0.0f;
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

EASYDAW_STEP_CODE void WindVoice::start(int model, float hz, float velocity, int32_t gate, float filter, float bright, float release,
                      float attack) {
    instrument_ = model >= 0 && model < kModelCount ? model : kFlute;
    const WindShape &w = kWinds[instrument_];
    dt_ = hz / kRate;
    velocity_ = velocity;
    gate_ = gate;
    attack_step_ = 1.0f / (max_of(w.attack * clamp(attack, 0.05f, 16.0f), 0.004f) * kRate);
    const float tail = instrument_ >= kStrings ? 0.3f : instrument_ == kOrgan ? 0.03f : 0.09f;
    release_keep_ = keep(max_of(tail * clamp(release, 0.1f, 16.0f), 0.008f));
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
    breath_ = breath_next_;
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

// The level, sample by sample, in parts the same all through: rising (to 1), held (settling to 0.85), falling.
// The frames it sounds for (fewer once it has died away).
uint32_t WindVoice::envelope(float *amp, uint32_t frames) {
    float a = amp_;
    uint32_t done = 0;
    while (done < frames && stage_ != kIdle) {
        uint32_t n = frames - done;
        bool closing = false;
        if (gate_ > 0) {                               // its time held ends in this block: falling from there
            if (uint32_t(gate_) <= n) n = uint32_t(gate_) - 1, closing = true;
            gate_ = closing ? 0 : gate_ - int32_t(n);
        }
        const float mul = stage_ == kRelease ? release_keep_ : stage_ == kHold ? 0.9999f : 1.0f;
        const float add = stage_ == kAttack ? attack_step_ : stage_ == kHold ? 0.85f * 0.0001f : 0.0f;
        float *const o = amp + done;
        for (uint32_t i = 0; i < n; i++) {
            a = a * mul + add;
            a = a < 1.0f ? a : 1.0f;
            o[i] = a;
        }
        done += n;
        if (stage_ == kAttack && a >= 1.0f) stage_ = kHold;
        if (closing) stage_ = kRelease;
        if (stage_ == kRelease && a < 1e-4f) a = 0.0f, stage_ = kIdle;
    }
    amp_ = a;
    return done;
}

// The tubes' limits on the float's bits (GCC turned float selects into a branch per sample): within_one(v) is v held
// within -1..1, below_one(v) is v held under 1 (v not negative, as a level).
union FloatBits { float f; uint32_t u; };
inline float within_one(float v) {
    FloatBits b{v};
    uint32_t over = 0u - uint32_t((b.u & 0x7fffffffu) > 0x3f800000u);
    __asm__("" : "+r"(over));                          // (else GCC sees a choice and makes it a branch again)
    b.u = (b.u & ~over) | (((b.u & 0x80000000u) | 0x3f800000u) & over);
    return b.f;
}
inline float below_one(float v) { return within_one(v); }

// The blown tubes (after Cook's STK Flute, Clarinet, Saxofony): the breath, with its noise, goes through a jet or a
// reed that answers the pressure coming back, so the noise is shaped by the note and melts in. The delay lines are
// read between two frames, the same distance all the block (the vibrato moves once a block).
void WindVoice::blow(const float *amp, float *x, uint32_t n, float dt) {
    tune(dt);
    float *const bore = bore_, *const side = side_;
    constexpr uint32_t bm = kBore - 1, sm = kSide - 1;
    const uint32_t bi = uint32_t(bore_len_), si = uint32_t(side_len_);
    const float bf = 1.0f - (bore_len_ - float(bi)), sf = 1.0f - (side_len_ - float(si));
    const float v = velocity_;
    // (each needs enough to sound: a reed about 0.6, the flute's jet about 1)
    const float push = instrument_ == kFlute ? 1.1f + 0.2f * v : instrument_ == kOboe ? 0.68f + 0.1f * v : 0.7f + 0.18f * v;
    const float airy = (instrument_ == kFlute ? 0.15f : 0.05f) * (1.0f + 4.0f * breath_) * (1.0f / float(1 << 23));
    uint32_t seed = seed_, at = at_, sat = side_at_;
    float refl = reflect_lp_, dci = dc_in_, dco = dc_out_;
    switch (instrument_) {
    case kFlute: {
        // Four samples a turn when the tube and the jet are long enough (more than 4 and 5 samples: every note but the
        // very highest): each sample then reads only what was written before the turn, so the reads, the noise and
        // the jet's curve of the four overlap (GCC overlaps nothing across turns: ~3 x quicker on the unit). Only the
        // open end's filter stays one after the other. The same sums in the same order: the same sound, bit for bit.
        uint32_t i = 0;
        if (bi >= 4 && si >= 5) {
            for (; i + 4 <= n; i += 4) {
                float br[4], bk[4], jr[4], d[4];
                for (uint32_t k = 0; k < 4; k++) {
                    seed = seed * 1664525u + 1013904223u;
                    const float env = below_one(amp[i + k] * (1.0f / 0.85f));
                    br[k] = env * push * (1.0f + airy * float(int32_t(seed >> 8) - (1 << 23)));
                    const float b0 = bore[(at + k - bi - 1) & bm], b1 = bore[(at + k - bi) & bm];
                    bk[k] = b0 + (b1 - b0) * bf;
                    const float j0 = side[(sat + k - si) & sm], j1 = side[(sat + k + 1 - si) & sm];
                    jr[k] = j0 + (j1 - j0) * sf;
                }
                for (uint32_t k = 0; k < 4; k++) {
                    refl = -0.3f * bk[k] + 0.7f * refl;
                    dco = refl - dci + 0.995f * dco;
                    dci = refl;
                    d[k] = dco;
                }
                for (uint32_t k = 0; k < 4; k++) {
                    side[(sat + k) & sm] = br[k] - 0.5f * d[k];
                    bore[(at + k) & bm] = within_one(jr[k] * (jr[k] * jr[k] - 1.0f)) + 0.5f * d[k];
                    x[i + k] = 0.6f * bk[k];
                }
                at = (at + 4) & bm;
                sat = (sat + 4) & sm;
            }
        }
        for (; i < n; i++) {
            seed = seed * 1664525u + 1013904223u;
            const float env = below_one(amp[i] * (1.0f / 0.85f));
            const float breath = env * push * (1.0f + airy * float(int32_t(seed >> 8) - (1 << 23)));
            const float b0 = bore[(at - bi - 1) & bm], b1 = bore[(at - bi) & bm], back = b0 + (b1 - b0) * bf;
            refl = -0.3f * back + 0.7f * refl;         // the open end: inverted, the highs lost
            dco = refl - dci + 0.995f * dco;           // no DC round the loop
            dci = refl;
            side[sat] = breath - 0.5f * dco;           // into the jet...
            sat = (sat + 1) & sm;
            const float j0 = side[(sat - si - 1) & sm], j1 = side[(sat - si) & sm];
            const float jet = j0 + (j1 - j0) * sf;     // ...which reaches the edge later
            bore[at] = within_one(jet * (jet * jet - 1.0f)) + 0.5f * dco;   // and is split there
            at = (at + 1) & bm;
            x[i] = 0.6f * back;
        }
        break;
    }
    case kClarinet:
        for (uint32_t i = 0; i < n; i++) {
            seed = seed * 1664525u + 1013904223u;
            const float e = amp[i] * (1.0f / 0.85f), env = e < 1.0f ? e : 1.0f;
            const float breath = env * push * (1.0f + airy * float(int32_t(seed >> 8) - (1 << 23)));
            const float b0 = bore[(at - bi - 1) & bm], b1 = bore[(at - bi) & bm], back = b0 + (b1 - b0) * bf;
            const float diff = -0.95f * 0.5f * (back + refl) - breath;   // the bell: a gentle low-pass
            refl = back;
            float reed = 0.7f - 0.3f * diff;
            reed = reed < -1.0f ? -1.0f : reed > 1.0f ? 1.0f : reed;
            bore[at] = breath + diff * reed;
            at = (at + 1) & bm;
            x[i] = back;
        }
        break;
    default:                                           // oboe, sax
        for (uint32_t i = 0; i < n; i++) {
            seed = seed * 1664525u + 1013904223u;
            const float e = amp[i] * (1.0f / 0.85f), env = e < 1.0f ? e : 1.0f;
            const float breath = env * push * (1.0f + airy * float(int32_t(seed >> 8) - (1 << 23)));
            const float b0 = bore[(at - bi - 1) & bm], b1 = bore[(at - bi) & bm], back = b0 + (b1 - b0) * bf;
            const float s0 = side[(sat - si - 1) & sm], s1 = side[(sat - si) & sm], short_back = s0 + (s1 - s0) * sf;
            const float t = -0.95f * 0.5f * (back + refl);
            refl = back;
            const float out = t - short_back, diff = breath - out;
            float reed = 0.7f + 0.3f * diff;
            reed = reed < -1.0f ? -1.0f : reed > 1.0f ? 1.0f : reed;
            side[sat] = t;
            sat = (sat + 1) & sm;
            bore[at] = breath - diff * reed - t;
            at = (at + 1) & bm;
            x[i] = out;
        }
        break;
    }
    seed_ = seed, at_ = at, side_at_ = sat;
    reflect_lp_ = refl, dc_in_ = dci, dc_out_ = dco;
}

// The others, made of oscillators: the organ (four sines, turned by rotation: no sine per sample), the strings (two
// saws a little apart), the choir (a saw sung through "ah"), a wind without its tube (a saw).
void WindVoice::play(float *x, uint32_t n, float dt) {
    float p = phase_;
    switch (instrument_) {
    case kOrgan: {
        const float r = cos_turns(dt), q = sin_turns(dt);
        float s = sin_turns(p), c = cos_turns(p);
        for (uint32_t i = 0; i < n; i++) {
            const float s2 = 2.0f * s * c, c2 = 1.0f - 2.0f * s * s, s3 = s * (3.0f - 4.0f * s * s);
            x[i] = 0.5f * (s + 0.6f * s2 + 0.4f * s3 + 0.25f * 2.0f * s2 * c2);
            const float nc = c * r - s * q;
            s = s * r + c * q;
            c = nc;
        }
        p = wrap(p + float(n) * dt);
        break;
    }
    case kStrings: {                                   // (Enaga's band-limited saws: the same wave, quicker on the unit)
        const float d1 = clamp(dt, 1e-6f, 0.45f), d2 = clamp(dt * 1.006f, 1e-6f, 0.45f);
        enaga_oscillator o;
        enaga_clear(x, int(n));
        enaga_oscillator_reset(&o, p);
        enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SAW, d1, 1.0f / d1, 0.45f, 0.5f);
        enaga_oscillator_reset(&o, phase2_);
        enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SAW, d2, 1.0f / d2, 0.45f, 0.5f);
        p = wrap(p + float(n) * d1);
        phase2_ = wrap(phase2_ + float(n) * d2);
        break;
    }
    case kChoir: {                                     // formants near 750 Hz and 1200 Hz, a little breath
        constexpr float f1 = 0.0981353f, f2 = 0.156918f;   // 2 sin(pi f / 48000)
        const float d1 = clamp(dt, 1e-6f, 0.45f);
        enaga_oscillator o;
        enaga_clear(x, int(n));
        enaga_oscillator_reset(&o, p);
        enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SAW, d1, 1.0f / d1, 1.0f, 0.5f);
        p = wrap(p + float(n) * d1);
        float l1 = f1_low_, b1 = f1_band_, l2 = f2_low_, b2 = f2_band_, br = breath_lp_;
        uint32_t seed = seed_;
        for (uint32_t i = 0; i < n; i++) {
            const float saw = x[i];
            l1 += f1 * b1;
            b1 += f1 * (saw - l1 - 0.25f * b1);
            l2 += f2 * b2;
            b2 += f2 * (saw - l2 - 0.3f * b2);
            seed = seed * 1664525u + 1013904223u;
            br += 0.2f * (float(int32_t(seed >> 8) - (1 << 23)) * (1.0f / float(1 << 23)) - br);
            x[i] = 0.35f * (b1 + 0.6f * b2) + 0.15f * saw + 0.03f * br;
        }
        f1_low_ = l1, f1_band_ = b1, f2_low_ = l2, f2_band_ = b2, breath_lp_ = br, seed_ = seed;
        break;
    }
    default: {
        const float d1 = clamp(dt, 1e-6f, 0.45f);
        enaga_oscillator o;
        enaga_clear(x, int(n));
        enaga_oscillator_reset(&o, p);
        enaga_oscillator_add(&o, x, int(n), ENAGA_WAVE_SAW, d1, 1.0f / d1, 0.7f, 0.5f);
        p = wrap(p + float(n) * d1);
        break;
    }
    }
    phase_ = p;
}

// A block: the level, the sound, then the tone (two low-passes, the sax opening with its level; a little drive; the
// lows trimmed), each a short loop of its own.
void WindVoice::render_body(float *out, uint32_t frames) {
    for (; frames > ENAGA_BLOCK_FRAMES; frames -= ENAGA_BLOCK_FRAMES, out += ENAGA_BLOCK_FRAMES)
        render_add(out, ENAGA_BLOCK_FRAMES);           // (more than a block: a block at a time)
    if (stage_ == kIdle) return;
    float amp[ENAGA_BLOCK_FRAMES], x[ENAGA_BLOCK_FRAMES];
    const uint32_t n = envelope(amp, frames);
    if (n == 0) return;
    const WindShape &w = kWinds[instrument_];
    // Vibrato, coming in after a quarter second (moved once a block).
    const float depth = w.vibrato * clamp((age_ - 0.25f) * 2.0f, 0.0f, 1.0f);
    float swing = 0.0f;                                // VAGUE: as the pad's (3 to 6 Hz, up to a third of a semitone)
    if (wobble_ > 0.0f) {
        wobble_lfo_ = wrap(wobble_lfo_ + float(n) * (3.0f + 3.0f * wobble_) * wobble_rate_ / kRate);
        swing = wobble_ * sin_turns(wobble_lfo_);
    }
    const float dt = dt_ * (1.0f + depth * sin_turns(vibrato_)) * (1.0f + 0.02f * swing);
    age_ += float(n) * (1.0f / kRate);
    vibrato_ = wrap(vibrato_ + float(n) * w.rate / kRate);
    const bool blown = bore_ && instrument_ <= kSax;
    if (blown) {
        blow(amp, x, n, dt);
        phase_ = wrap(phase_ + float(n) * dt);
    } else {
        play(x, n, dt);
        if (breath_ > 0.0f) {                          // SOUFFLE: a breath following the level, shaped by the filter below
            const float air = 0.25f * breath_ * (1.0f / float(1 << 23));
            uint32_t seed = seed_;
            float lp = air_lp_;
            for (uint32_t i = 0; i < n; i++) {
                seed = seed * 1664525u + 1013904223u;
                const float wn = air * float(int32_t(seed >> 8) - (1 << 23));
                lp += 0.05f * (wn - lp);
                x[i] += (wn - lp) * (amp[i] < 1.0f ? amp[i] : 1.0f);
            }
            seed_ = seed, air_lp_ = lp;
        }
    }
    const float g = 1.0f - exp(-6.2831853f * cutoff_ / kRate);
    const float open0 = instrument_ == kSax ? 0.5f * g : g, open1 = instrument_ == kSax ? 0.5f * g * velocity_ : 0.0f;
    if (open1 == 0.0f) {                               // (the same two low-passes, by Enaga's block function)
        enaga_one_pole p1 = {lp1_}, p2 = {lp2_};
        enaga_one_pole_process(&p1, open0, x, x, int(n));
        enaga_one_pole_process(&p2, open0, x, x, int(n));
        lp1_ = p1.y, lp2_ = p2.y;
    } else {
        float l1 = lp1_, l2 = lp2_;
        for (uint32_t i = 0; i < n; i++) {
            const float gg = open0 + open1 * amp[i];
            l1 += gg * (x[i] - l1);
            l2 += gg * (l1 - l2);
            x[i] = l2;
        }
        lp1_ = l1, lp2_ = l2;
    }
    if (w.drive > 0.0f) {
        enaga_soft_clip_buffer(x, int(n), 1.0f + 2.0f * w.drive);
        enaga_scale(x, int(n), 1.0f / (1.0f + 0.6f * w.drive));
    }
    // (a blown tube makes its own swell: the envelope only fades its very end)
    // (the level glides across the block: played again at another force while it sounds, it jumped: a click)
    const float level = 0.2f * velocity_ * (1.0f + 0.25f * swing), swell = blown ? 4.0f : 1.0f, top = blown ? 1.0f : 2.0f;
    float lv = level_ >= 0.0f ? level_ : level;
    const float dl = (level - lv) / float(n > 0 ? n : 1);
    float hp = hp_;
    for (uint32_t i = 0; i < n; i++) {
        hp += 0.004f * (x[i] - hp);
        const float a = swell * amp[i], gain = a < top ? a : top;
        lv += dl;
        out[i] += (x[i] - hp) * gain * lv;
    }
    hp_ = hp;
    level_ = stage_ == kIdle ? -1.0f : lv;
}

}  // namespace easydaw
