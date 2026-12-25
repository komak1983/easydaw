// The voice track's sound: a recording played in pieces. In CHOP mode each pad plays a slice of it (cut where the
// sounds start); in MELODY mode each pad plays the whole of it at a note of the scale. Audio context, but for
// find_slices (main context).
#pragma once

#include <cstdint>
#include <enaga/dsp.hpp>
#include "lift.hpp"

namespace easydaw {

// A voice track's SON settings (F7), as the voice uses them.
// The pitch of a recording, once (as it is recorded or loaded): every kPitchHop frames, its period in quarter frames
// (0: no clear pitch, a breath or silence). For ROBOT, which sings at the sound's own pitch.
constexpr uint32_t kPitchHop = 960;    // 20 ms
void find_pitch(const float *x, uint32_t n, uint16_t *out, uint32_t count);

struct VoiceShape {
    float attack = 0.002f;      // seconds of fade in
    float soft = 0.5f;          // 0 to 1: a gentler sound (a low-pass), and the grains' smoothness
    float size = 1.0f;          // the grains' length, times
    float scatter = 1.0f;       // NUAGE: semitones of pitch scatter at its most
    float robot_hz = 1.0f;      // ROBOT: its pitch, times (VOIX ROBOT)
    // ROBOT following the sound's own pitch: its period every kPitchHop frames of the recording (quarter frames, 0 no
    // pitch there), from find_pitch; nullptr: a fixed pitch (110 Hz times robot_hz).
    const uint16_t *pitch = nullptr;
    uint32_t pitch_count = 0;
    // How long the note lasts: `gate` frames, or -1 until release(); 0: the sound plays to its end.
    int32_t gate = 0;
    // LOOPER: from..to played round and round (backwards too) while the note lasts (`gate`, or -1 until release()),
    // with a dip of `seam` seconds where it goes round (FONDU), then a short fade.
    bool loop = false;
    float seam = 0.01f;
    float release = 0.03f;      // RELACHE: seconds of fade once the note ends (let go, or its gate run out)
    int32_t once = 0;           // SPLIT: played once, RELACHE after this many frames whatever the pad does (0: no tail)
};

// What a voice track's settings do to a piece while it plays, worked out once a block (Groove::voice_moves).
struct VoiceMoves {
    float vibrato = 0.0f;       // VIBRATO: semitones either way
    float wait = 0.0f;          // RETARD VIB: frames (24 kHz) before it comes in
    float hand = 0.0f;          // SCRATCH: the hand on the sound, how far it pulled it (its frames, back or on); 0: let go
    bool any = false;
};

// One playing piece of the recording.
class SliceVoice {
public:
    // Plays frames from..to of data (at most *length, read again each block: 0 stops it), `ratio` times as fast
    // (2 an octave up), through a low-pass (filter 1 open to 0 dull).
    // grain (0 off to 1): played as overlapping grains (Hann windows) from a cursor that moves slower the higher it
    // is, so the sound stretches into a texture; the grains get shorter too. cloud (0 to 1): each grain starts a
    // little before or after the cursor and a little off pitch, at random.
    // reverse: played backwards, from `to` down to `from` (not with grains). robot (0 off to 1): a comb tuned to a pitch
    // (VOIX ROBOT), ringing longer as it goes up: a robot that sings.
    void start(const float *data, const volatile uint32_t *length, float from, float to, float ratio, float velocity,
               float filter, float grain = 0.0f, float cloud = 0.0f, bool reverse = false, float robot = 0.0f,
               const VoiceShape &shape = VoiceShape());
    void render_add(float *out, uint32_t frames) {
        if (dip_ != 0) { render_dip(out, frames); return; }
        lift_.render(out, frames, [this](float *o, uint32_t f) { render_body(o, f); });
    }
    // Its sound about to be another (ETIREMENT, TRANSPOSE worked out again): down to silence in 4 ms (dip), then the new one from
    // the same place in it, `scale` times as far on, and back up (wear). Main has the old sound kept until then.
    const float *data() const { return data_; }
    void dip() { if (dip_ != 1) dip_ = 1; }
    bool dipped() const { return !active_ || (dip_ == 1 && dip_gain_ <= 0.0f); }
    void wear(const float *data, float scale, const uint16_t *pitch, uint32_t pitch_count);
    void render_body(float *out, uint32_t frames);
    void render_tail(float *out, uint32_t frames);
    // PITCH (MIDI A D): read faster or slower, times as high (1: as played).
    void render_bent(float *out, uint32_t frames, float ratio) {
        if (ratio == 1.0f) { render_add(out, frames); return; }
        const float was = ratio_;
        ratio_ *= ratio;
        render_add(out, frames);
        ratio_ = was;
    }
    // The same with what moves on this piece alone: its pitch coming from elsewhere (GLISSE, CHUTE HAUT), VIBRATO.
    // The pitch swings evenly around the note, so a loop stays with the tempo.
    void render_moved(float *out, uint32_t frames, float ratio, const VoiceMoves &m);
    bool moved() const { return away_ != 0.0f || hand_ != 0 || hand_want_ != 0.0f; }
    // Just started: `semitones` off its note, back to it in about 3 times `seconds`.
    void come_from(float semitones, float seconds) { away_ = semitones, home_ = 1.0f / (seconds * 24000.0f); }
    // LOOPER: its settings changed while it goes round (heard at once, the filter and pitch glide a little).
    void retune(float from, float to, float ratio, float filter, float robot, bool reverse, float soft, float seam);
    void loop_to(float to) {           // SPLIT's ACCELERE: only where it goes round moved
        if (!looping_ || to == end_) return;
        if (was_to_ < 0.0f) was_from_ = start_, was_to_ = end_;
        end_ = to;
    }
    // ARRET BANDE (0 to 127): let go, a loop slows down to a stop as a tape does (0.1 to 4 s) in place of RELACHE; 0: RELACHE.
    void set_brake(int v) {
        if (v == brake_set_) return;
        brake_set_ = int16_t(v), brake_ = v <= 0 ? 0.0f : 1.0f / (0.1f * enaga::dsp::exp2(float(v) * (5.32f / 127.0f)) * 24000.0f);
    }
    void set_level(float velocity) {   // the LOOPER's VOLUME, turned while it plays: glides (a step in it clicked)
        if (velocity == velocity_) return;
        level_was_ = level_was_ < 0.0f ? velocity_ : level_was_;
        velocity_ = velocity;
    }
    // LOOPER: just started, it goes on as if it had `frames` (48 kHz) ago (they fit in its sound).
    void go_on(float frames) {
        position_ += (reverse_ ? -0.5f : 0.5f) * frames * ratio_;
        age_ += uint32_t(0.5f * frames);
        if (gate_ > 0) gate_ = gate_ > int32_t(0.5f * frames) ? gate_ - int32_t(0.5f * frames) : 1;
    }
    // The LOOPER as a free tape: round and round until let go, from that place (its frames); read at another speed from now on.
    void hold() { if (!released_) gate_ = -1; }
    void go_to(float place) { position_ = reverse_ ? end_ - place : start_ + place; }
    void set_ratio(float ratio) { ratio_ = ratio * 2.0f; }
    float place() const { return position_; }
    float span() const { return end_ - start_; }          // what it goes round (BEGAIE: a piece of the sound)
    float a_frame() const { return reverse_ ? -0.5f * ratio_ : 0.5f * ratio_; }   // (48 kHz)
    void lift(float k) { velocity_ *= k, lift_.start(k); }   // the same note, firmer (a pad's second press merged into it): glides
    void release() { if (gate_ != 0 && !once_) gate_ = 0, released_ = true; }   // a held note let go: RELACHE (not a one-shot)
    void choke() {   // gone in 10 ms (played again), one played once too (as its RELACHE: render_tail)
        gate_ = 0, released_ = true, fall_ = 1.0f / (0.01f * 24000.0f), speed_left_ = -1.0f;
        if (!looping_ && grain_ <= 0.0f) once_ = true;
    }
    // ROBOT (SPLIT), GRAIN and NUAGE (KEY) turned while it sounds (Groove::follow_voices, each job until it is over): heard at once.
    void robot_to(float robot, uint32_t frames);
    void grains_to(float grain, float cloud);
    void silence() { active_ = false; }        // (Groove::rinse)
    bool active() const { return active_; }
    bool going() const { return active_ && !released_; }   // sounding and not let go
    uint32_t age() const { return age_ * 2; }   // (in 48 kHz frames: the voice runs at 24)

private:
    Lift lift_;
    int8_t dip_ = 0;                           // 1 going down (or there), 2 coming back
    float dip_gain_ = 1.0f;
    void render_dip(float *out, uint32_t frames);
    const float *data_ = nullptr;
    const volatile uint32_t *length_ = nullptr;
    float position_ = 0.0f, end_ = 0.0f, ratio_ = 1.0f, velocity_ = 1.0f;
    float lp_g_ = 0.0f, lp1_ = 0.0f, lp2_ = 0.0f;
    float filter_ = 2.0f, soft_set_ = -1.0f;   // as set last (retune works them out again only when they change)
    bool active_ = false, reverse_ = false;
    uint32_t age_ = 0;
    float start_ = 0.0f;                       // reversed: where it ends
    float robot_heard_ = 0.0f;                 // ROBOT as last heard, while it is turned
    float robot_ = 0.0f, ring_phase_ = 0.0f, ring_step_ = 0.0f, robot_hz_ = 1.0f;
    static constexpr uint32_t kComb = 1024;    // ROBOT's comb: down to about 47 Hz
    float comb_[kComb] = {}, comb_fb_ = 0.0f, comb_d_ = 400.0f, comb_target_ = 400.0f;
    uint32_t comb_at_ = 0;
    const uint16_t *pitch_ = nullptr;          // the recording's pitch curve (VoiceShape)
    uint32_t pitch_count_ = 0;
    float pitch_last_ = 0.0f;                  // the last period found (quarter frames), held where none is
    float robotize(float s);
    void set_robot(float robot);
    void robot_pitch();
    void robot_block(float *buf, uint32_t n);
    void robot_glide(float *buf, uint32_t n, float dd);
    // Grains: four, a quarter of a grain apart, so they blend softly.
    static constexpr int kGrains = 4;
    float grain_ = 0.0f, cloud_ = 0.0f, cursor_ = 0.0f, speed_ = 1.0f, grain_frames_ = 4800.0f;
    float grain_at_[kGrains] = {}, grain_from_[kGrains] = {}, grain_rate_[kGrains] = {};
    float scatter_ = 1.0f, grain_dir_ = 1.0f, grain_size_ = 1.0f;
    static float grain_length(float grain, float size);
    float fade_in_ = 1.0f, fade_step_ = 1.0f;   // the attack
    float soft_g_ = 0.0f, soft_ = 0.0f;         // DOUCEUR's low-pass
    float out_fade_ = 1.0f;
    int32_t gate_ = 0;
    bool released_ = false, once_ = false;
    bool looping_ = false;                     // LOOPER
    int16_t brake_set_ = 0;                    // ARRET BANDE: as set,
    float brake_ = 0.0f, speed_left_ = 1.0f;   // how much speed it loses a frame, and what is left of it (-1: cut short, no tape stop)
    float away_ = 0.0f, home_ = 0.0f;          // semitones off the note, and how fast it comes back (come_from)
    float swing_ = 0.0f;                       // VIBRATO's turn
    // SCRATCH: 0 plays alone, 1 the hand on it, 2 let go and on its way back (render_hand).
    uint8_t hand_ = 0;
    float hand_want_ = 0.0f, hand_last_ = 0.0f, hand_at_ = 0.0f, hand_speed_ = 0.0f, hand_from_ = 0.0f, hand_gain_ = 1.0f, hand_mix_ = 0.0f;
    uint32_t hand_still_ = 0;
    void render_hand(float *out, uint32_t frames);
    float turn_grains(uint32_t n, float *level);   // SCRATCH over GRAIN: the cloud turned as the record
    int32_t grain_turn_[kGrains] = {};         // which grain of the cloud each is: its chance goes by it (grain_key_: the note's)
    uint32_t grain_key_ = 1u;
    void start_grains();
    float level_was_ = -1.0f;                  // its VOLUME as last heard, while it changes (-1: it doesn't)
    float was_from_ = 0.0f, was_to_ = -1.0f;   // its DEBUT and FIN as last heard, when just moved (was_to_ -1: not)
    void read_loop(float *buf, uint32_t n, float lo, float hi, float *pos_io, float *fade_io, float fall, float level) const;
    float seam_ = 480.0f;
    float fall_ = 1.0f / 720.0f;               // the fade's step once let go (RELACHE)
    void render_loop(float *out, uint32_t frames);
    void render_grains(float *out, uint32_t frames);
    void finish(float *buf, uint32_t n, float *out);
    uint32_t seed_ = 12345u;
    float random();                            // -1 to 1
    float read(float at) const;
    void new_grain(int g, float cursor);
};

// Where to cut a recording of `frames` into `count` slices: starts[0] is 0, the rest ascending, each where a
// sound starts (a jump in its level), the strongest first; with too few of those, the longest slices are halved.
void find_slices(const float *data, uint32_t frames, uint32_t *starts, int count);

}  // namespace easydaw
