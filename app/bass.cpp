#include "bass.hpp"
#include "temp.hpp"

#include "fast.hpp"

#include <enaga/abi.h>
#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

using namespace enaga::dsp;

// The basses, CONTREBAS too, are worked out at half the rate (24 kHz, simon: optimised to the most, a bass lives in
// the lows), brought to 48 kHz by Groove::mix_bass. rate(): that rate. The constants made at 48 kHz are turned for it.
// A one-pole's coefficient made at 48 kHz, for 24 (the same cutoff): two steps in one.
constexpr float half_pole(float c) { return 1.0f - (1.0f - c) * (1.0f - c); }

// Each bass: its saw's, its sine's (same pitch) and its sub's (an octave down) levels, the filter's resonance
// (0 smooth to 1 squealing) and how far its envelope opens it (times), where the level settles while held,
// and how fast it falls there (s).
struct Model {
    float saw, sine, sub, resonance, sweep, sustain, decay;
};
constexpr Model kModels[9] = {
    {0.55f, 0.0f, 0.65f, 0.45f, 1.0f, 0.75f, 0.12f},    // BASSE
    {0.9f, 0.0f, 0.15f, 0.85f, 2.2f, 0.7f, 0.12f},      // ACIDE
    {0.0f, 0.85f, 0.45f, 0.1f, 0.2f, 0.9f, 0.3f},       // DOUCE
    {0.3f, 0.8f, 0.2f, 0.2f, 0.8f, 0.0f, 0.45f},        // CONTRE
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f},         // CONTREBAS: the string (its own way, below)
    {0.6f, 0.3f, 0.25f, 0.15f, 0.0f, 0.9f, 0.4f},       // TUBA: its filter follows its level (below)
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.8f, 0.25f},        // 8 BITS: CARRE, ONDE, ESCALIER (the old consoles' own way, below)
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.1f},
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.9f, 0.2f},
};

float min_f(float a, float b) { return a < b ? a : b; }

float keep(float seconds, float rate) { return exp(-1.0f / (seconds * rate)); }

}  // namespace

EASYDAW_STEP_CODE void BassVoice::note_on(float hz, float velocity) {
    target_dt_ = hz / rate();
    const bool legato = gate();
    if (legato && model_ != 3 && model_ != 4) return;   // legato: glide to it, the envelopes carry on (not plucked)
    // Plucked (CONTRE, CONTREBAS): plucked again, and with GLISSE turned up past its start the pitch slides there
    // from the note still held (as made and below: straight to it, as before).
    if (!(legato && glide_s_ > 0.05f)) dt_ = target_dt_;
    velocity_ = velocity;
    filter_env_ = 1.0f;
    stage_ = kAttack;
    scoop_ = 1.0f;
    blat_ = model_ == 5 ? snap_ : 1.0f;            // TUBA: CLAQUE, its blat (0 none, 1 as made, 2 more)
    blip_ = blip_len_ = model_ >= 6 ? uint32_t(0.03f * snap_ * rate()) : 0;   // 8 BITS: CLAQUE, a chip's "pew" (up to 60 ms)
    { const float steps = dac_.steps; dac_ = ChipDac(); dac_.set_steps(steps); }   // (8 BITS: the converter afresh, its levels kept; the old sound carried by offset_)
    if (model_ == 4) {                             // plucked by a finger: the string pulled aside (a round shape, a
        float len = 1.0f / (target_dt_ > 1e-5f ? target_dt_ : 1e-5f);   // breath of noise), softened twice
        while (len > float(kString - 4)) len *= 0.5f;
        // FORME: plucked nearer the bridge (nasal); CLAQUE: a harder finger (brighter).
        const uint32_t n = uint32_t(len), at0 = uint32_t(float(n) * (0.25f - 0.2f * clamp(shape_, 0.0f, 1.0f))), at = at0 > 0 ? at0 : 1;
        const float soft = half_pole(clamp(0.15f + 0.2f * snap_, 0.1f, 0.6f));   // (made at 48 kHz)
        float lp1 = 0.0f, lp2 = 0.0f;
        enaga_scale(string_, int(kString), 0.15f);     // (what still rings fades into the new pluck)
        static_assert((kString & (kString - 1)) == 0, "kString: a power of two (masks, no division)");
        // One pass (the shape starts and ends at 0: nothing to wrap), slopes by multiplication: it took twice round with a
        // division a sample, up to 3,200 turns at the note's start (a CPU spike on every note, simon).
        const float bowed = snap_ > 1.2f ? (snap_ > 2.0f ? 1.0f : (snap_ - 1.2f) * 1.25f) : 0.0f;   // (bowed: a softer start)
        const float up = 1.0f / float(at), down = 1.0f / float(n - at), gain = (0.6f + 0.4f * velocity) * (1.0f - 0.8f * bowed);
        const uint32_t from = string_at_ + kString - n;
        uint32_t seed = seed_;
        for (uint32_t i = 0; i < n; i++) {
            float shape = i < at ? float(i) * up : float(n - i) * down;
            seed = seed * 1664525u + 1013904223u;
            shape += 0.04f * float(int32_t(seed >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
            lp1 += soft * (shape - lp1);
            lp2 += soft * (lp1 - lp2);
            string_[(from + i) & (kString - 1)] += (lp2 - 0.5f) * gain;
        }
        seed_ = seed;
        touch_ = 0.0f;
        bow_phase_ = 0.0f;
        damp_ = exp(-1.2f / (1.8f * (hz > 20.0f ? hz : 20.0f)));   // each pass: rings about 2 s, low or high
    }
    // A new note (not legato) starts from silence, cleanly; what was sounding is carried on as an offset that fades
    // in about 3 ms, so the wave never jumps (no click).
    offset_ = last_;
    amp_ = 0.0f;
    phase_ = sub_phase_ = 0.0f;
    enaga_oscillator_reset(&osc_, 0.0f), enaga_oscillator_reset(&sub_osc_, 0.0f);
    ic1_ = ic2_ = 0.0f;
    tone1_ = tone2_ = 0.0f;
}

void BassVoice::set_cutoff(float amount) {
    cutoff_base_ = 60.0f * exp2(5.0f * clamp(amount, 0.0f, 1.0f));   // 60 Hz to 1.9 kHz
}

void BassVoice::note_off() {
    if (stage_ != kIdle) stage_ = kRelease;
}

// The synthesized basses (all but CONTREBAS and the 8 BITS): a block at a time, through Enaga's band-limited
// oscillators, state-variable filter and soft clip (prebuilt for the unit), the envelopes per sample in short loops.
void BassVoice::render_synth(float *out, uint32_t frames) {
    const Model &m = kModels[model_];
    const float sustain = m.sustain;
    const float kAttackStep = 1.0f / ((0.004f + 0.25f * attack_ * attack_) * rate());   // 4 ms up (ATTAQUE: up to 254 ms)
    const float decay_keep = keep(m.decay, rate()), release_keep = keep(0.05f * (1.0f + 30.0f * release_ * release_), rate()), filter_keep = keep(clamp(sweep_s_, 0.02f, 2.0f), rate());
    const float k = 2.0f - 2.0f * clamp(m.resonance + 0.5f * clamp(wah_, 0.0f, 1.0f) + 0.5f * reson_, 0.0f, 0.98f);
    const float sweep = (m.sweep + 2.5f * wah_) * snap_ * snap_;
    const float drive_all = drive_ + disto_ > 1.0f ? 1.0f : drive_ + disto_, drive = 1.0f + 8.0f * drive_all, makeup = 1.0f / (1.0f + 1.5f * drive_all);
    const float sub_gain = 1.0f + 2.0f * sub_, square = shape_;
    const float glide = 1.0f - keep(clamp(glide_s_, 0.002f, 1.0f), rate());   // 45 ms as made, to get most of the way
    float amp[ENAGA_BLOCK_FRAMES], x[ENAGA_BLOCK_FRAMES] = {};
    const uint32_t n = frames > ENAGA_BLOCK_FRAMES ? ENAGA_BLOCK_FRAMES : frames;
    const bool tuba = model_ == 5;
    float dt_now = dt_;
    const float env_start = filter_env_;
    {   // The level, the glide, the filter envelope: members in locals (see CLAUDE.md), written back after.
        float amp_now = amp_, dt_live = dt_, env_live = filter_env_, scoop = scoop_, blat = blat_;
        const float target = target_dt_;
        constexpr float scoop_keep = 0.9975f * 0.9975f, blat_keep = 0.9993f * 0.9993f;   // (0.9975 and 0.9993 a frame at 48 kHz)
        uint32_t seed = seed_;
        int stage = stage_;
        bool ended = false;
        for (uint32_t i = 0; i < n; i++) {
            if (stage == kAttack) {
                amp_now += kAttackStep;
                if (amp_now >= 1.0f) amp_now = 1.0f, stage = kHold;
            } else if (stage == kHold) {
                amp_now = sustain + (amp_now - sustain) * decay_keep;
            } else if (stage == kRelease) {
                amp_now *= release_keep;
                if (amp_now < 1e-4f) amp_now = 0.0f, stage = kIdle, ended = true;
            }
            dt_live += (target - dt_live) * glide;
            if (tuba) {                                // a quick blat (bright, a breath, a pitch kick), then round
                if (stage == kAttack) amp_now -= kAttackStep * 0.5f;   // (about 8 ms up)
                scoop *= scoop_keep;                   // the kick: from a little under, in about 10 ms
                blat *= blat_keep;                     // about 30 ms
                seed = seed * 1664525u + 1013904223u;
                x[i] = 0.35f * blat * float(int32_t(seed >> 8) - (1 << 23)) * (1.0f / float(1 << 23));
            }
            env_live *= filter_keep;
            amp[i] = amp_now;
        }
        amp_ = amp_now, dt_ = dt_live, filter_env_ = env_live, scoop_ = scoop, blat_ = blat, seed_ = seed;
        stage_ = Stage(stage);
        if (ended) last_ = offset_ = 0.0f;
    }
    dt_now = dt_ * (tuba ? 1.0f - 0.04f * scoop_ : 1.0f);
    const float dt = clamp(dt_now, 0.0f, 0.49f), inv_dt = dt > 1e-6f ? reciprocal(dt) : 0.0f;
    const int count = int(n);
    // The oscillators all start from the block's phase (a saw, a square towards it, a sine, the sub), then it moves on.
    const enaga_oscillator start = osc_;
    // LARGEUR ONDE: the square brought in and thinner, swaying about 0.7 Hz.
    pwm_ = wrap(pwm_ + 0.7f * float(n) / rate());
    const float sq = square + (1.0f - square) * 0.6f * width_;
    const float pw = clamp(0.5f - 0.4f * width_ + 0.06f * width_ * sin_turns(pwm_), 0.06f, 0.5f);
    // SYNC: the saw (DOUCE: a sine laid over) from a second oscillator restarted at each turn of the first.
    const float sdt = clamp(dt * (1.0f + 3.0f * sync_), 0.0f, 0.45f), sinv = sdt > 1e-6f ? reciprocal(sdt) : 0.0f;
    if (m.saw > 0.0f) {
        enaga_oscillator o = start;
        if (sync_ > 0.0f) enaga_oscillator_sync_add(&sync_osc_, &sync_carry_, &start, dt, inv_dt, x, count, ENAGA_WAVE_SAW, sdt, sinv, m.saw * (1.0f - sq), 0.5f);
        else enaga_oscillator_add(&o, x, count, ENAGA_WAVE_SAW, dt, inv_dt, m.saw * (1.0f - sq), 0.5f);
        if (sq > 0.0f) {
            o = start;
            enaga_oscillator_add(&o, x, count, ENAGA_WAVE_PULSE, dt, inv_dt, m.saw * sq, pw);
        }
    } else if (sync_ > 0.0f) {
        enaga_oscillator_sync_add(&sync_osc_, &sync_carry_, &start, dt, inv_dt, x, count, ENAGA_WAVE_SAW, sdt, sinv, 0.5f * m.sine * sync_, 0.5f);
    }
    if (m.saw == 0.0f && width_ > 0.0f && m.sine > 0.0f) {   // DOUCE: LARGEUR ONDE brings a thin pulse in
        enaga_oscillator o = start;
        enaga_oscillator_add(&o, x, count, ENAGA_WAVE_PULSE, dt, inv_dt, 0.4f * m.sine * width_, pw);
    }
    if (m.sine > 0.0f) {                               // (FORME: the sine towards a square too)
        enaga_oscillator o = start;
        enaga_oscillator_add(&o, x, count, ENAGA_WAVE_SINE, dt, inv_dt, m.sine * (1.0f - square), 0.5f);
        if (square > 0.0f) {
            o = start;
            enaga_oscillator_add(&o, x, count, ENAGA_WAVE_PULSE, dt, inv_dt, 0.7f * m.sine * square, 0.5f);
        }
    }
    enaga_oscillator_advance(&osc_, count, dt);
    // Very low (two octaves down), the sub would only rumble: it fades out under 30 Hz.
    const float sub_hz = 0.5f * dt_now * rate(), sub_level = m.sub * sub_gain * clamp((sub_hz - 20.0f) * 0.1f, 0.0f, 1.0f);
    if (sub_level > 0.0f) enaga_oscillator_add(&sub_osc_, x, count, ENAGA_WAVE_SINE, 0.5f * dt, 2.0f * inv_dt, sub_level, 0.5f);
    else enaga_oscillator_advance(&sub_osc_, count, 0.5f * dt);
    // The low-pass, its cutoff following the filter envelope: new coefficients every 8 frames (a sixth of a
    // millisecond), so a resonant sweep never steps (a coarser stair clicks at the note's start).
    const float follow = clamp(__builtin_sqrtf(dt_now * rate() * (1.0f / 98.0f)), 0.5f, 2.0f);   // following the note a little
    const float keep8 = filter_keep * filter_keep * filter_keep * filter_keep, keep_8 = keep8 * keep8;
    enaga_svf s = {ic1_, ic2_};
    float env = env_start;
    for (uint32_t at = 0; at < n; at += 8) {
        const uint32_t m = n - at < 8 ? n - at : 8;
        float cutoff = (cutoff_base_ + (300.0f + 3.0f * cutoff_base_) * sweep * velocity_ * env * env) * follow;
        if (tuba)                                      // louder: brassier; the blat brighter still
            cutoff = dt_now * rate() * (1.5f + 6.0f * amp[at] * velocity_ + 8.0f * blat_ * velocity_) * (0.5f + cutoff_base_ * (1.0f / 400.0f));
        const float g = tan_pi(min_f(cutoff, 0.45f * rate()) / rate());
        enaga_svf_coefficients c;
        c.a1 = 1.0f / (1.0f + g * (g + k)), c.a2 = g * c.a1, c.a3 = g * c.a2, c.k = k;
        enaga_svf_process(&s, &c, ENAGA_SVF_LOW, x + at, x + at, int(m));
        env *= keep_8;
    }
    ic1_ = s.s1, ic2_ = s.s2;
    if (drive_all > 0.0f) {
        enaga_soft_clip_buffer(x, count, drive);
        enaga_scale(x, count, makeup);
    }
    if (tuba) {                                        // the buzz of the lips
        enaga_soft_clip_buffer(x, count, 1.8f);
        enaga_scale(x, count, 0.7f);
    }
    float offset = offset_, last = last_;
    if (offset == 0.0f && n > 0) {                     // (Enaga's block functions: quicker on the unit)
        enaga_mix_product(out, x, amp, count, velocity_);
        last = x[n - 1] * amp[n - 1] * velocity_;
    } else {
        constexpr float fade = 0.993f * 0.993f;        // (0.993 a frame at 48 kHz)
        for (uint32_t i = 0; i < n; i++) {
            last = x[i] * amp[i] * velocity_ + offset;
            offset *= fade;
            out[i] += last;
        }
        if (offset < 1e-6f && offset > -1e-6f) offset = 0.0f;
    }
    offset_ = offset, last_ = last;
}

// One frame of the string: a delay as long as the note (too low for it: an octave up), each pass a little darker
// and quieter (let go: much quicker, a hand on it).
void BassVoice::render_string(float *out, uint32_t frames) {
    if (frames > ENAGA_BLOCK_FRAMES) {                 // (more than a block: a block at a time)
        render_string(out, ENAGA_BLOCK_FRAMES);
        if (stage_ != kIdle) render_string(out + ENAGA_BLOCK_FRAMES, frames - ENAGA_BLOCK_FRAMES);
        return;
    }
    // In stages, each a short loop with its state in locals (simon: it cost twice the other basses): the level, the
    // string, then what is added only when asked (SUB, the wave, DISTO). The pitch glides by blocks.
    const float kAttackStep = 1.0f / ((0.004f + 0.25f * attack_ * attack_) * rate());   // 4 ms up (ATTAQUE: up to 254 ms)
    const float release_keep = keep(0.05f * (1.0f + 30.0f * release_ * release_), rate());
    const float glide = 1.0f - keep(clamp(glide_s_, 0.002f, 1.0f), rate());   // 45 ms as made, to get most of the way
    const float touch_rate = half_pole(0.004f / (1.0f + 40.0f * attack_ * attack_));   // (made at 48 kHz)
    constexpr float kBody = 0.026178f;                 // 2 sin(pi 100 / 24000): a low, wide resonance under the string
    constexpr float kLoop = half_pole(0.4f);           // the loop's darkening each pass (0.4 at 48 kHz)
    constexpr uint32_t mask = kString - 1;
    static_assert((kString & mask) == 0, "kString: a power of two");
    float *const string = string_;
    const float target = target_dt_, more_body = 0.6f + 3.0f * reson_;
    const float sub_amount = sub_, sync = sync_, width = width_, level = 0.91f * velocity_;   // (1.1 at 48 kHz: a little louder at 24, levelled)
    const float disto = drive_ + disto_ > 1.0f ? 1.0f : drive_ + disto_;   // DISTO OSC and the track's GRAS, as the other basses
    // The level, sample by sample (and where it ends, faded out).
    float amp = amp_, gate[ENAGA_BLOCK_FRAMES];
    int stage = stage_;
    const bool released = stage == kRelease;
    uint32_t n = 0;
    for (; n < frames; n++) {
        if (stage == kAttack) {
            amp += kAttackStep;
            if (amp >= 1.0f) amp = 1.0f, stage = kHold;
        } else if (stage == kRelease) {
            amp *= release_keep;
            if (amp < 1e-4f) { amp = 0.0f, stage = kIdle; break; }   // (the string itself still rings: not heard)
        }
        gate[n] = stage == kRelease ? amp : 1.0f;
    }
    // The pitch: where the glide is at the middle of the block, the string's length and tone for it.
    float dt = dt_;
    const float stay = enaga::dsp::exp2(float(frames) * enaga::dsp::log2(1.0f - glide));
    const float mid = target + (dt - target) * enaga::dsp::sqrt(stay);
    dt = target + (dt - target) * stay;
    float len = 1.0f / (mid > 1e-5f ? mid : 1e-5f) - (1.0f - kLoop) / kLoop;   // (less the loop's filter's delay)
    while (len > float(kString - 4)) len *= 0.5f;
    len = len < 2.0f ? 2.0f : len;
    const uint32_t whole = uint32_t(len);
    const float f = 1.0f - (len - float(whole));       // between whole + 1 and whole frames back
    const float c = half_pole(clamp(6.0f * (0.5f * mid) * 6.2832f, 0.01f, 0.5f));   // (as at 48 kHz: mid there is half)
    const float damp = released ? 0.985f : damp_;
    // CLAQUE past 0.6 of its way (simon: from pizzicato to the bow, as the GUITARE's MARTEAU): while held a bow keeps
    // pushing a sawtooth (a bowed string's own shape) into the string, coming in over about a tenth of a second.
    const float bow_to = released || stage == kIdle ? 0.0f : snap_ > 1.2f ? (snap_ > 2.0f ? 1.0f : (snap_ - 1.2f) * 1.25f) : 0.0f;
    const float bow_from = bow_now_, bow_step = (bow_to - bow_from) * 0.05f / float(frames > 0 ? frames : 1);
    bow_now_ = bow_from + (bow_to - bow_from) * 0.05f;
    if (bow_now_ < 1e-4f && bow_to == 0.0f) bow_now_ = 0.0f;
    // The string: read a turn back, each pass darker (a gut string, a thumb) and quieter (let go: much quicker); a low
    // body under it; then darker still, as much for every note (about its 6th harmonic); the finger's soft start.
    float prev = string_prev_, body_low = body_low_, body_band = body_band_, tone1 = tone1_, tone2 = tone2_, touch = touch_;
    uint32_t at = string_at_;
    float z[ENAGA_BLOCK_FRAMES], push[ENAGA_BLOCK_FRAMES];
    if (bow_from > 0.0f || bow_to > 0.0f) {           // (the bow's saw first, its own short loop)
        float bw = bow_from, bp = bow_phase_;
        for (uint32_t i = 0; i < n; i++) {
            bp += mid;
            bp -= bp >= 1.0f ? 1.0f : 0.0f;
            bw += bow_step;
            push[i] = kBowPush * bw * (2.0f * bp - 1.0f);
        }
        bow_phase_ = bp;
    } else {
        for (uint32_t i = 0; i < n; i++) push[i] = 0.0f;
    }
    for (uint32_t i = 0; i < n; i++) {
        const float a = string[(at - whole - 1) & mask], b = string[(at - whole) & mask];
        const float y = a + (b - a) * f;
        prev += kLoop * (y - prev);
        string[at] = damp * prev + push[i];
        at = (at + 1) & mask;
        body_low += kBody * body_band;
        body_band += kBody * (y - body_low - 0.7f * body_band);
        tone1 += c * (y + more_body * body_band - tone1);   // RESONANCE: more of the body
        tone2 += c * (tone1 - tone2);
        touch += (1.0f - touch) * touch_rate;
        z[i] = tone2 * touch;
    }
    string_prev_ = prev, body_low_ = body_low, body_band_ = body_band, tone1_ = tone1, tone2_ = tone2, touch_ = touch;
    string_at_ = at;
    if (sub_amount > 0.0f) {                           // SUB: a sine an octave down, following the string
        float p = sub_phase_;
        const float k = 0.5f * sub_amount, step = 0.5f * mid;
        for (uint32_t i = 0; i < n; i++) {
            z[i] += k * sin01(p);
            p += step;
            p -= p >= 1.0f ? 1.0f : 0.0f;
        }
        sub_phase_ = p;
    }
    if (sync > 0.0f || width > 0.0f) {                 // SYNC, LARGEUR ONDE: a synth's wave over the string, fading with it
        float phase = phase_, sync_phase = sync_phase_;
        for (uint32_t i = 0; i < n; i++) {
            phase += mid;
            sync_phase = phase >= 1.0f ? 0.0f : wrap(sync_phase + mid * (1.0f + 3.0f * sync));
            phase -= phase >= 1.0f ? 1.0f : 0.0f;
            const float sw = sync * (2.0f * sync_phase - 1.0f) + width * (phase < 0.5f - 0.4f * width ? 0.5f : -0.5f);
            z[i] += sw * enaga::dsp::abs(z[i]);
        }
        phase_ = phase, sync_phase_ = sync_phase;
    }
    if (disto > 0.0f) {
        enaga_soft_clip_buffer(z, int(n), 1.0f + 8.0f * disto);
        enaga_scale(z, int(n), 1.0f / (1.0f + 1.5f * disto));
    }
    // Out, with the gate and the level; the old note's last value fading (no click).
    float offset = offset_, last = last_;
    for (uint32_t i = 0; i < n; i++) {
        last = z[i] * gate[i] * level + offset;
        offset *= 0.993f * 0.993f;                     // (0.993 a frame at 48 kHz)
        out[i] += last;
    }
    if (stage == kIdle) last = offset = 0.0f;
    amp_ = amp, dt_ = dt, stage_ = Stage(stage);
    offset_ = offset < 1e-6f && offset > -1e-6f ? 0.0f : offset, last_ = last;
}

void BassVoice::render_add(float *out, uint32_t frames) {
    if (stage_ == kIdle) return;
    if (model_ == 4) { render_string(out, frames); return; }   // CONTREBAS
    if (model_ < 6) {
        for (uint32_t done = 0; done < frames; done += ENAGA_BLOCK_FRAMES) {
            render_synth(out + done, frames - done);
            if (stage_ == kIdle) break;
        }
        return;
    }
    // 8 BITS: no filter, no smoothing: 16 levels, as a handheld's chip.
    const Model &m = kModels[model_];
    const float sustain = m.sustain;
    const float kAttackStep = 1.0f / ((0.004f + 0.25f * attack_ * attack_) * rate());   // 4 ms up (ATTAQUE: up to 254 ms)
    const float decay_keep = keep(m.decay, rate()), release_keep = keep(0.05f * (1.0f + 30.0f * release_ * release_), rate());
    const float square = shape_;
    const float glide = 1.0f - keep(clamp(glide_s_, 0.002f, 1.0f), rate());   // 45 ms as made, to get most of the way
    // (In stages, the state in locals: it read and wrote a dozen members a sample, ~350 cycles on the unit. The same
    // sums in the same order: the same sound.)
    if (frames > ENAGA_BLOCK_FRAMES) {                // (more than a block: a block at a time)
        render_add(out, ENAGA_BLOCK_FRAMES);
        render_add(out + ENAGA_BLOCK_FRAMES, frames - ENAGA_BLOCK_FRAMES);
        return;
    }
    const uint32_t n = frames;
    const int model = model_;
    const float duty = clamp(0.125f + 0.375f * square - 0.1f * width_, 0.06f, 0.5f);           // (LARGEUR ONDE: thinner)
    const float form = square > width_ ? square : width_, sync = sync_, sub = sub_, reson = reson_;
    const float steps = 7.5f * (1.0f - 0.85f * disto_);                                       // DISTO OSC: fewer bits (down to 2)
    const float target = target_dt_;
    const uint32_t blip_len = blip_len_;
    float amp = amp_, dt = dt_, phase = phase_, sync_phase = sync_phase_, sub_phase = sub_phase_, offset = offset_;
    int stage = stage_;
    uint32_t blip = blip_;
    float x[ENAGA_BLOCK_FRAMES], off[ENAGA_BLOCK_FRAMES];
    for (uint32_t i = 0; i < n; i++) {
        // Level.
        switch (stage) {
        case kAttack:
            amp += kAttackStep;
            if (amp >= 1.0f) { amp = 1.0f; stage = kHold; }
            break;
        case kHold: amp = sustain + (amp - sustain) * decay_keep; break;
        case kRelease:
            amp *= release_keep;
            if (amp < 1e-4f) { amp = 0.0f; stage = kIdle; offset = 0.0f; }
            break;
        default: break;
        }
        dt += (target - dt) * glide;
        float wave;
        if (model == 6) wave = phase < duty ? 0.8f : -0.8f;                                        // CARRE: FORME 12 % to 50 %
        else if (model == 7) wave = 0.9f * (phase < 0.5f ? 4.0f * phase - 1.0f : 3.0f - 4.0f * phase);   // ONDE: a triangle
        else wave = 0.8f * (2.0f * phase - 1.0f);                                                  // ESCALIER: a saw
        if (model != 6) wave += ((phase < duty ? 0.8f : -0.8f) - wave) * form;                   // FORME, LARGEUR ONDE
        if (sync > 0.0f) wave += 0.6f * sync * (0.8f * (2.0f * sync_phase - 1.0f) - wave);       // SYNC: a saw restarted each turn
        if (sub > 0.0f) wave += 0.5f * sub * (sub_phase < 0.5f ? 0.8f : -0.8f);                 // SUB: a square an octave down
        if (reson > 0.0f) wave += 0.5f * reson * (wrap(2.0f * phase) < 0.25f ? 0.8f : -0.8f);   // RESONANCE: a thin ring an octave up
        wave = clamp(wave, -1.0f, 1.0f);
        wave = float(int(wave * steps + steps + 0.5f)) * (1.0f / steps) - 1.0f;                     // 4 bits
        const float sweep = blip > 0 ? float(blip) / float(blip_len) : 0.0f;                        // CLAQUE: from 2 octaves up,
        const float step_dt = dt * (1.0f + 3.0f * sweep * sweep);                                   // sliding down to the note
        if (blip > 0) blip--;
        phase += step_dt;
        sync_phase = phase >= 1.0f ? 0.0f : wrap(sync_phase + step_dt * (1.0f + 3.0f * sync));
        phase -= phase >= 1.0f ? 1.0f : 0.0f;
        sub_phase = wrap(sub_phase + 0.5f * step_dt);
        x[i] = wave * amp * velocity_ * 0.5f * (1.0f + 2.0f * drive_);   // (its own 8-bit converter, next; GRAS: pushed into it)
        off[i] = offset;
        offset *= 0.993f * 0.993f;                     // (0.993 a frame at 48 kHz; the 8 BITS at 24)
    }
    dac_.run(x, n);                                    // (never past its top: fat and flat-topped)
    float last = last_;
    for (uint32_t i = 0; i < n; i++) {
        last = x[i] + off[i];
        out[i] += last;
    }
    amp_ = amp, dt_ = dt, phase_ = phase, sync_phase_ = sync_phase, sub_phase_ = sub_phase, offset_ = offset;
    stage_ = Stage(stage), blip_ = blip, last_ = last;
}

}  // namespace easydaw
