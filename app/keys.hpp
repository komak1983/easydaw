// The PAD and PIANO tracks' sounds: one voice per row (per note), so chords play. Each note holds for `gate`
// frames (-1: until note_off, a pad held down), then fades. Audio context only.
//   - PadVoice: an airy pad, sines a little apart with their octave, through a gentle low-pass, slow to rise and fall.
//   - PianoVoice: an electric piano in the Rhodes way, FM: a sine bent by a sine at the same pitch (the bark, harder
//     when hit harder, fading fast) and a short bright "tine" at the attack, ringing down over a few seconds.
#pragma once

#include <cstdint>
#include <enaga/dsp.hpp>
#include "chip.hpp"
#include "lift.hpp"
#include "level.hpp"

namespace easydaw {

// A pad's or a wind's attack ahead of the sound it holds: its level, over then under, a step a block (keys.cpp).
class Punch {
  public:
    void start(float attack_s, float more = 1.0f);
    float run(uint32_t n);
    void stop() { now_ = -1.0f; }
    void ease() { top_ = held_, rise_ = 0; if (now_ < 0.0f) now_ = held_; }   // (slurred: no push)

  private:
    float top_ = 1.0f, held_ = 1.0f, now_ = -1.0f;
    uint32_t rise_ = 0;
};

// PARTIELS: a note's own harmonics, 2 to 5, made from its lowest one and brought up while that one steps back (a flute
// blown harder jumps its octave). Each note apart, before its envelope's end: a chord stays clean.
struct Partials {
    float want = 0.0f, now = 0.0f;
    float at[6] = {}, gain = 1.0f;            // two low-passes, the level (squared), what is left at 0 Hz, the power before and after
    void run(float *x, uint32_t n, float dt);  // dt: turns a frame
};

class PadVoice {
public:
    // filter: 0 dark to 1 bright. length (0.2 short to 2 long) scales how slowly it rises and falls.
    // attack and release: times as long as usual (its SON settings).
    // chip: the 8 BITS pad (two narrow pulses, in 16 steps) in place of the sines.
    void start(float hz, float velocity, int32_t gate, float filter, float length, float attack = 1.0f,
               float release = 1.0f, bool chip = false);
    void note_off();
    void lift(float k) { if (chip_) chip_v_.lift(k); else velocity_ *= k, lift_.start(k); }   // the same note, firmer (a pad's second press merged into it): glides
    void hurry();                                     // let go, gone in about 10 ms (its place wanted for a new note)
    // 8B NAPPE: the 8 BITS voice with its track's settings (Groove::chip_settings), in place of start().
    void start_chip(const ChipSet *set, float hz, float velocity, int32_t gate) { chip_ = true, stage_ = kIdle, level_ = -1.0f; chip_v_.start(set, hz, velocity, gate); }
    // VAGUE: 0 still to 1, the level and the brightness swell and sink (the pitch is VIBRATO's); rate: times as fast.
    void set_wobble(float amount, float rate = 1.0f) { wobble_ = amount; wobble_rate_ = rate; }
    void set_pitch(float ratio) { pitch_ = ratio; }   // PITCH (MIDI A D): the note bent, times as high (1: as played)
    void set_partials(float amount) { partials_.want = amount; }   // PARTIELS
    // SOUFFLE (SYNTHESE D1, 0 to 1, 0 as made): air in the sound, through its own filter, for the notes started after.
    void set_breath(float amount) { breath_next_ = amount < 0.0f ? 0.0f : amount > 1.0f ? 1.0f : amount; }
    void render_add(float *out, uint32_t frames) {
        if (chip_) { chip_v_.render48(out, frames, pitch_); return; }
        lift_.render(out, frames, [this](float *o, uint32_t f) { render_body(o, f); });
    }
    void render_body(float *out, uint32_t frames);
    void silence() { stage_ = kIdle, chip_v_.silence(); }
    bool active() const { return chip_ ? chip_v_.active() : stage_ != kIdle; }
    bool held() const { return chip_ ? chip_v_.held() : stage_ == kAttack || stage_ == kHold; }   // sounding, not let go (the pad's LED)

private:
    Lift lift_;
    Partials partials_;
    ChipVoice chip_v_;                        // 8B NAPPE: the 8 BITS voice
    enum Stage { kIdle, kAttack, kHold, kRelease };
    Stage stage_ = kIdle;
    float breath_next_ = 0.0f, breath_ = 0.0f, air_lp_ = 0.0f;
    uint32_t air_seed_ = 31337u;
    int32_t gate_ = -1;
    float dt_ = 0.0f, phase_a_ = 0.0f, phase_b_ = 0.37f, phase_c_ = 0.71f;
    float amp_ = 0.0f, velocity_ = 1.0f, attack_step_ = 0.0f, release_keep_ = 0.0f;
    float cutoff_ = 2000.0f, ic1_ = 0.0f, ic2_ = 0.0f;
    float wobble_ = 0.0f, lfo_ = 0.0f, wobble_rate_ = 1.0f, pitch_ = 1.0f;
    Punch punch_;
    float level_ = -1.0f;                     // the level the last block ended on (-1: none yet, idle)
    bool chip_ = false;
    ChipDac dac_;                             // 8 BITS: its own 8-bit converter
};

class PianoVoice {
public:
    // filter: 0 dark to 1 bright. length (0.2 short to 2 long) scales how long it rings; bright: times the bark.
    // model: 0 an acoustic PIANO, 1 the RHODES, 2 a CYMBALUM (strings struck), 3 a struck metal (METAL: a bar, a tube, a bell, a plate), 4 a MARIMBA (wood,
    // short), 5 a KALIMBA (a thumb piano's tine); 7 the 8B PIANO: a pulse in 16 steps through a resonant low-pass
    // that each note sweeps down (percussive). GUITARE (model 6, before the 8 BITS):
    // a plucked string (a delay line as long as the note, losing its highs each turn) in a small wooden body.
    void start(float hz, float velocity, int32_t gate, float filter, float length, float bright = 1.0f,
               int model = 0);
    void note_off();
    void lift(float k) { if (kind_ == 7) chip_v_.lift(k); else offset_ += (last_ - offset_) * (1.0f - k), velocity_ *= k; }   // the same note, firmer (a pad's second press merged into it)
    void hurry();                                     // let go, gone in about 10 ms (its place wanted for a new note)
    void set_chip(const ChipSet *set) { chip_set_ = set; }   // 8B PIANO: its track's 8 BITS settings (Groove::chip_settings)
    // ATTAQUE (0 to 1: up to a fifth of a second to come in) and INHARMONIE (0 to 1: the partials further apart, bell-like),
    // for the notes started after.
    // fm: BRUIT past half way, 0 to 1: frequency modulation at an odd ratio, harder and harder (clangs, growls).
    void set_touch(float onset, float inharmonic, float fm = 0.0f) { onset_ = onset; inharmonic_ = inharmonic; fm_ = fm; }
    // SYNTHESE D1-D3 (0 to 1, 0 as made), for the notes started after. MARTEAU: a harder strike (the hammer, the FM's bark,
    // the mallet; GUITARE: the finger, then a pick, past 0.6 a bow that keeps the string going while held); CORPS: a
    // wooden body ringing under it; AMORTI: the highs die sooner than the lows.
    void set_shape(float hammer, float body, float damp) { hard_ = hammer; body_ = body; damp_ = damp; }
    void set_mallet(float hard) { mallet_ = hard; }    // CYMBALUM's DURETE (0 cotton to 1 bare wood)
    void render_add(float *out, uint32_t frames);
    // PITCH (MIDI A D): the note bent, times as high. Every kind follows (simon): the struck partials (PIANO, MARIMBA,
    // KALIMBA, METAL' modes) have their resonators retuned each block while it is bent.
    void render_bent(float *out, uint32_t frames, float ratio) {
        if (ratio == 1.0f) { render_add(out, frames); return; }
        const float was = dt_;
        dt_ *= ratio, pitch_ = ratio;
        render_add(out, frames);
        dt_ = was, pitch_ = 1.0f;
    }
    void silence() { amp_ = offset_ = last_ = 0.0f, attack_ = false, chip_v_.silence(); }
    bool active() const {
        return kind_ == 7 ? chip_v_.active() : amp_ > 1e-4f || attack_ || offset_ > 1e-4f || offset_ < -1e-4f || last_ > 1e-4f || last_ < -1e-4f;
    }
    bool held() const { return kind_ == 7 ? chip_v_.held() : !released_ && (amp_ > 1e-4f || attack_); }   // sounding, not let go (the pad's LED)

private:
    int32_t gate_ = -1;
    float onset_ = 0.0f, inharmonic_ = 0.0f, fm_ = 0.0f, attack_step_ = 0.0f;
    float hard_ = 0.0f, body_ = 0.0f, damp_ = 0.0f;   // MARTEAU CORPS AMORTI
    float bow_ = 0.0f, bow_now_ = 0.0f, bow_phase_ = 0.0f, body_mix_ = 0.0f;   // GUITARE's bow; CORPS heard
    bool attack_ = false, released_ = false;
    float dt_ = 0.0f, phase_ = 0.0f, mod_phase_ = 0.0f, tine_phase_ = 0.0f;
    float amp_ = 0.0f, velocity_ = 1.0f, decay_keep_ = 0.0f;
    float index_ = 0.0f, tine_ = 0.0f;
    float lp_coef_ = 1.0f, lp_ = 0.0f;
    float last_ = 0.0f, offset_ = 0.0f;   // struck again while sounding: the old note's last value, faded out (no click)
    float ratio_ = 1.0f, tine_ratio_ = 14.0f, pitch_ = 1.0f;
    ChipDac dac_;                                      // 8 BITS: its own 8-bit converter
    float chip_bright_ = 1.0f, phase2_chip_ = 0.0f;   // 8 BITS: BRILLANT's width, INHARMONIE's second voice
    float index_s_ = 0.35f, index_floor_ = 0.25f, tine_s_ = 0.025f;   // how the bark and the tine fade
    // CYMBALUM: its two strings (each half of string_), 24 kHz: length, all-pass, loss a turn, their states; how dark; DURETE.
    void course(float hz, float velocity, float length, float bright);
    int course_len_[2] = {100, 100}, course_at_ = 0, course_still_ = 0;
    float course_ap_[2] = {}, course_gain_[2] = {}, course_x_[2] = {}, course_y_[2] = {}, course_d_[2] = {}, course_dark_ = 0.05f, mallet_ = 0.0f;
    float gain_ = 1.0f;                                // each model's level (simon: GUITARE up, KALIMBA MARIMBA down)
    int kind_ = 0;                                     // 0 FM, 1 an acoustic piano's partials, 3 pulse, 4 triangle (8 BITS), 5 a string, 6 struck modes, 8 a course of strings
    uint32_t blip_ = 0;                                // (kind 4: frames left an octave up)
    float chip_s1_ = 0.0f, chip_s2_ = 0.0f, chip_env_ = 0.0f, chip_cut_ = 1000.0f;   // 8B PIANO: its resonant low-pass, its sweep
    ChipVoice chip_v_;                                 // 8B PIANO (kind 7): the 8 BITS voice
    const ChipSet *chip_set_ = nullptr;
    bool half_ = false, half_owed_ = false;            // RHODES, CYMBALUM: at 24 kHz (render_add brings them to 48)
    float half_last_ = 0.0f;
    void metal(float hz, float velocity, float length, float bright);   // METAL: its modes, struck
    void render_core(float *out, uint32_t frames);     // at the voice's own rate
    // The acoustic piano's partials, each a decaying resonator (two multiplies a sample, no sine): the 5 partials,
    // then the second string of the lowest two, then its wooden case (a dull thump). y1 the last value, y2 the one before; a = 2 r cos w, b = r * r.
    static constexpr int kPartials = 5, kStrings2 = 2, kResonators = kPartials + kStrings2 + 1;
    float res_y1_[kResonators] = {}, res_y2_[kResonators] = {}, res_a_[kResonators] = {}, res_b_[kResonators] = {};
    float res_level_[kResonators] = {}, res_block_[kResonators] = {};   // its level now, and its fall in a block
    float res_turns_[kResonators] = {}, res_r_[kResonators] = {};   // each one's pitch and ring as struck (PITCH bends them)
    // PIANO: twenty-four more, in three groups of eight (start()), each worked out while its loudest is heard.
    static constexpr int kHighs = 24;
    float high_left_[kHighs / 8] = {}, high_block_[kHighs / 8] = {}, high_y1_[kHighs] = {}, high_y2_[kHighs] = {};
    float high_a_[kHighs] = {}, high_b_[kHighs] = {}, high_turns_[kHighs] = {}, high_r_[kHighs] = {};
    void highs(float *x, uint32_t frames);
    float index_keep_ = 0.0f, tine_keep_ = 0.0f, release_keep_ = 0.0f;
    float hammer_ = 0.0f, hammer_lp_ = 0.0f;
    uint32_t seed_ = 0x1234567u;
    // GUITARE: the string's delay line (a power of two: the read wraps with a mask), where it writes, its length
    // (whole and the fraction), the loss each turn, its tone (one pole), the body's resonance.
    static constexpr int kString = 2048;
    float string_[kString] = {};
    int string_at_ = 0, string_len_ = 100;
    float string_frac_ = 0.0f, string_gain_ = 0.99f, string_tone_ = 0.6f, string_lp_ = 0.0f;
    SameLevel board_;                          // CORPS (the piano): as loud with it as without
    float room_ = 1.0f;
    float body_y1_ = 0.0f, body_y2_ = 0.0f, body_a1_ = 0.0f, body_a2_ = 0.0f, body_in_ = 0.0f, drive_ = 0.0f;
};

// The sustained instruments, made by synthesis, that the pad and piano tracks can choose (OK) besides their own:
// winds, an organ, strings, a choir.
enum Model : int { kFlute, kClarinet, kOboe, kSax, kOrgan, kStrings, kChoir, kCello, kShaku, kModelCount };

class WindVoice {
public:
    // gate: frames, or -1 until note_off(). filter: 0 dark to 1 bright (0.7 as made); bright: times as bright;
    // attack, release: times as long.
    void start(int model, float hz, float velocity, int32_t gate, float filter, float bright, float release,
               float attack = 1.0f);
    void note_off() { if (stage_ != kIdle) stage_ = kRelease; }
    void lift(float k) { velocity_ *= k, lift_.start(k); }
    void hurry();                                     // let go, gone in about 10 ms (its place wanted for a new note)
    // VAGUE, as the pad's: 0 still to 1, the level and the brightness swell and sink; rate: times as fast.
    void set_wobble(float amount, float rate = 1.0f) { wobble_ = amount; wobble_rate_ = rate; }
    void set_pitch(float ratio) { pitch_ = ratio; }   // PITCH (MIDI A D): the note bent, times as high (1: as played)
    // VIBRATO: the instrument's own, wider (0 to 1), and how much later it comes (RETARD VIB, 0 to 1).
    void set_vibrato(float amount, float late) { vib_more_ = amount, vib_late_ = late; }
    void set_partials(float amount) { partials_.want = amount; }   // PARTIELS
    // SOUFFLE (SYNTHESE D1, 0 to 1, 0 as made): more breath (the tubes' own noise; the others a breath added).
    void set_breath(float amount) { breath_next_ = amount < 0.0f ? 0.0f : amount > 1.0f ? 1.0f : amount; }
    void set_tied(bool on) { tied_ = on; }                                             // (before start)
    // One breath, one tube, from note to note (simon, by ear): a blown instrument's note that is over, or nearly, and still sings can
    // go on into the next one. link: before start(), kSlur (another pitch: it moves there, the breath sinking a little) or
    // kAgain (the same one: a light tongue), kNew otherwise.
    enum Link { kNew, kSlur, kAgain };
    bool can_link() const { return bore_ && (instrument_ <= kSax || instrument_ == kCello || instrument_ == kShaku) && singing(); }
    bool ending() const { return can_link() && (stage_ == kRelease || (gate_ > 0 && float(gate_) < 0.06f * rate_)); }
    int model() const { return instrument_; }
    void set_link(Link link) { link_ = link; }
    // ARCHET (0 to 1), the cello, before start(): from a slow bow, its long rub hiding the way between two notes, to a quick
    // one (0.5) and to the finger alone, at once and clean.
    void set_stroke(float s) { stroke_ = s; }
    bool singing() const { return stage_ != kIdle && amp_ > 0.25f && age_ > 0.06f; }   // (the next note is slurred to it)
    bool sings() const { return instrument_ == kChoir; }   // (its notes are bare saws: Mouth)
    float loud() const { return stage_ == kIdle ? 0.0f : amp_ * velocity_; }
    // All but the flute and the strings are made at 24 kHz (nothing of them above 10 kHz): frames of 24 kHz then, the caller's
    // to bring to 48 (Groove::raise).
    bool half() const { return rate_ < 48000.0f; }
    void render_add(float *out, uint32_t frames) { lift_.render(out, frames, [this](float *o, uint32_t f) { render_body(o, f); }); }
    void render_body(float *out, uint32_t frames);
    void silence() { stage_ = kIdle, level_ = -1.0f; }
    bool active() const { return stage_ != kIdle; }
    bool held() const { return stage_ == kAttack || stage_ == kHold; }   // sounding, not let go (the pad's LED)
    // The flute, clarinet, oboe and sax are blown tubes (waveguides): their memory, from the heap (the app's init).
    // Without it they play the simple way.
    bool init();

private:
    Lift lift_;
    enum Stage { kIdle, kAttack, kHold, kRelease };
    Stage stage_ = kIdle;
    int instrument_ = kFlute;
    float breath_next_ = 0.0f, breath_ = 0.0f, air_lp_ = 0.0f;
    float phase2_ = 0.37f, phase3_ = 0.71f;    // the choir's second and third voices
    float f1_low_ = 0.0f, f1_band_ = 0.0f, f2_low_ = 0.0f, f2_band_ = 0.0f;   // the strings' body (two hills)
    float sing_[7] = {};                       // the reeds' bell, the organ's rows
    float lfo_[3] = {0.0f, 0.31f, 0.67f}, pace_[3] = {5.3f, 5.3f, 5.3f};   // the choir: each singer's vibrato, how fast (Hz)
    float rate_ = 48000.0f;
    int32_t gate_ = -1;
    float dt_ = 0.0f, phase_ = 0.0f, amp_ = 0.0f, velocity_ = 1.0f;
    float attack_step_ = 0.0f, release_keep_ = 0.0f, cutoff_ = 2000.0f;
    float lp1_ = 0.0f, lp2_ = 0.0f, hp_ = 0.0f, breath_lp_ = 0.0f;
    float vibrato_ = 0.0f, age_ = 0.0f, vib_more_ = 0.0f, vib_late_ = 0.0f;
    Partials partials_;
    float wobble_ = 0.0f, wobble_rate_ = 1.0f, wobble_lfo_ = 0.0f, pitch_ = 1.0f;
    Punch punch_;
    float level_ = -1.0f;                      // the level the last block ended on (-1: none yet, idle)
    uint32_t seed_ = 22222u;
    // The tube: a delay line as long as the note (bore), a second one (the flute's jet; the reeds' short side).
    static constexpr uint32_t kBore = 2048, kSide = 512;
    float *bore_ = nullptr, *side_ = nullptr;
    uint32_t at_ = 0, side_at_ = 0, ring_ = kBore;   // (ring_: what the reeds use of the bore)
    float bore_len_ = 100.0f, side_len_ = 30.0f, reflect_lp_ = 0.0f, dc_in_ = 0.0f, dc_out_ = 0.0f;
    void tune(float dt);                       // the tube's lengths for the note (once a block)
    // The stages of a block, each a short loop with its state in locals (the unit's processor): the envelope, the
    // sound (blown, or the organ, the strings, the choir), then the tone.
    uint32_t envelope(float *amp, uint32_t frames);
    void blow(const float *amp, float *x, uint32_t n, float dt);
    void play(float *x, uint32_t n, float dt);
    // The clarinet, the oboe, the sax: a reed that beats inside its tube (loops.ti.c). Each note has its own breath, reed and
    // tongue, drawn when it starts, and the breath is never quite still.
    void beat(const float *amp, float *x, uint32_t n, float dt);
    void bow(float *x, uint32_t n, float dt);  // the cello
    // The shaku: its waves, soft, loud and hollow, from one to another by its force, a breath in time with them (loops.ti.c).
    void whisper(const float *amp, float *x, uint32_t n, float dt);
    float since_ = 0.0f, under_ = 0.0f, over_ = 0.0f;   // since the note or the slur (s), how far under it starts, over it goes (octaves)
    float walks_[5] = {}, mix_[5] = {};        // its breath's wanderings; the waves' shares, the breath's, the level, at the last block's end
    float flutter_ = 0.0f;
    void age_curves(uint32_t n);
    float curve_[3] = {}, curve_keep_[3] = {}, filter_late_ = 0.0f;
    float tone_ = 0.2f, swing_ = 0.0f;         // the tone's low-pass, the vibrato's sine now
    float evened(const float *db, int count, float dt, float per);
    float even_dt_ = 0.0f, even_ = 1.0f;       // as loud all along the keys: for which pitch, how much
    __attribute__((always_inline)) bool beats() const { return bore_ && instrument_ >= kClarinet && instrument_ <= kSax; }
    bool tied_ = false;
    Link link_ = kNew;
    // The cello between two notes (bow): the string gives way under the bow, and a rough noise covers the pitch moving.
    float stroke_ = 0.5f, turn_ = 1.0f, turn_step_ = 0.0f, turn_give_ = 0.0f, turn_rub_ = 0.0f, turn_shake_ = 0.0f;
    float string_was_ = -1.0f, rub_was_ = 0.0f, rub_at_[3] = {};
    float slide_ = 0.0f, slide_left_ = 0.0f, slide_step_ = 0.0f;   // from the pitch before (octaves), what is left of the way, a second's
    float dip_ = 0.0f, dip_at_ = 1.0f, dip_step_ = 0.0f, dip_was_ = 1.0f;   // the breath between two notes: how deep, where in it, a second's
    float own_[4] = {};                        // this note's: breath, reed, tongue, tuning (-1 to 1)
    float wander_ = 0.0f, inv_ = 0.0f, dci_ = 0.0f, dco_ = 0.0f, wind_ = 0.0f, last_ = 0.0f, growl_ = 0.0f;
    float body_[13] = {};                      // the cello's body: its bow's low-pass, its six hills (low, band)
};

// The CHOEUR's one mouth, over all its track's notes together (24 kHz; simon's own script, made light): each note three singers, an
// ensemble that makes them nine, then four formants, A E I O U by VOYELLE.
class Mouth {
public:
    // x: the notes' saws, in place. vowel: 0 to 1 (0: A), below 0 as it was. loud: how strong they sing now, all together (their breath follows).
    void render(float *x, uint32_t n, float vowel, float loud);
    bool ringing() const { return rings_; }
    void silence() { *this = Mouth(); }

private:
    static constexpr uint32_t kRing = 512;
    float ring_[kRing] = {}, state_[8] = {}, late_[2] = {0.25f, 0.6f}, vowel_ = -1.0f, air_ = 0.0f;
    uint32_t at_ = 0, seed_ = 777u;
    bool rings_ = false;
};

// The PIANO's wooden board, one for all the track's notes: wide, dark, about a second.
class Board {
public:
    // The board added to mono (its middle); side: what goes more to the left, less to the right. feed: how much of the sound reaches it.
    void render(float *mono, float *side, uint32_t n, float feed);
    bool rings() const { return rings_; }
    void hush() { rings_ = false; }
    void clear();

private:
    static constexpr uint32_t kRing = 2048, kSmears = 512, kChunk = 64;
    static void read(const float *ring, uint32_t size, uint32_t from, float *out, uint32_t n);
    void write(float *ring, uint32_t size, const float *x, uint32_t n) const;
    float dark_[8] = {}, tone_[3] = {}, feed_ = 0.0f;
    uint32_t at_ = 0, quiet_ = 0;
    bool rings_ = false;
    float smear_[3][kSmears] = {}, ring_[8][kRing] = {};
};

}  // namespace easydaw
