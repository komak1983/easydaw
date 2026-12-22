// PITCH SHIFT and TIME STRETCH of a recorded sound (simon, 22 Dec): the sound worked out once, when a setting is turned, into
// another buffer that is then played as any sound. Always from the recording itself, never from a result. Main context only.
//
//   Reshaper r;  r.init();                         // its working memory, from the heap
//   r.begin(x, n, {semitones, stretch, way}, out, max);
//   while (r.step()) {}                            // a little each time; out[0, r.ready()) can be played already
#pragma once

#include <cstdint>

#include <enaga/dsp.hpp>

namespace easydaw {

struct Shape {
    enum Way : uint8_t {
        kHits,                                         // each hit kept as it is, moved: silence put in after it, or its end left out
        kHeld,                                         // the notes themselves made longer (a phase vocoder, peaks kept together)
        kVoice,                                        // one voice, its own periods: its vowels stay where they are
    };
    int semitones = 0;                                 // -24 to 24, the length unchanged
    float stretch = 1.0f;                              // 0.25 to 4 times as long, the pitch unchanged
    Way way = kHeld;
    // Each way's dirty twin (simon: a clean and a dirty one of the three). Hits: what rings between them made longer too, by
    // pieces. Held: a pad of the same notes, no wave of it ever twice, soft grains of the recording over it. Voice: held on the
    // nearest note of the scale of twelve, another throat, hoarse, tripping, the more so the further it is pushed.
    bool dirty = false;
    uint32_t frames = 0;                               // the result's exact length (stretch goes with it), 0: from stretch
    bool plain() const { return semitones == 0 && stretch == 1.0f; }
};

class Reshaper {
public:
    static constexpr uint32_t kMostHits = 256;
    bool init();
    static uint32_t length(uint32_t n, const Shape &s) { return s.frames ? s.frames : uint32_t(float(n) * s.stretch + 0.5f); }
    // periods: find_pitch's, if it is known already (VOIX).
    void begin(const float *in, uint32_t n, const Shape &shape, float *out, uint32_t max, const uint16_t *periods = nullptr);
    // Called about every half millisecond inside a long step (TENU's), if set: the sound's own jobs go on meanwhile.
    void (*rest_with)(void *) = nullptr;
    void *rest_of = nullptr;
    bool step();                                       // false once all is there
    bool working() const { return busy_; }
    uint32_t ready() const { return made_; }
    uint32_t length() const { return want_; }
    uint32_t hits() const { return hits_; }

private:
    static constexpr int kSize = 4096, kHop = kSize / 4;   // TENU's frames
    static constexpr uint32_t kSplice = 1440, kLap = 480, kReach = 480;   // FRAPPE: 30 ms pieces, 10 ms laps, 10 ms searched each way
    static constexpr uint32_t kBlock = 64;
    static constexpr uint32_t kMid = 8192;

    const float *in_ = nullptr;
    float *out_ = nullptr;
    uint32_t n_ = 0, want_ = 0, made_ = 0, mid_want_ = 0;
    Shape shape_;
    float pitch_ = 1.0f, rate_ = 1.0f, read_by_ = 1.0f;               // rate_: how much longer before the pitch is put back
    bool busy_ = false;

    static constexpr int kHalfBand = 31;
    enaga::dsp::Fft fft_;
    float *wide_ = nullptr, half_band_[(kHalfBand + 1) / 2] = {};   // the dirty TENU: brought down to 24 kHz
    bool cloud_half_ = false;
    float *window_ = nullptr, *now_ = nullptr, *was_ = nullptr, *spec_ = nullptr, *turn_ = nullptr, *power_ = nullptr, *add_ = nullptr;
    float *mid_ = nullptr, *table_ = nullptr, *lap_ = nullptr, *own_ = nullptr;
    uint32_t mid_n_ = 0;                               // points waiting in mid_, kept from mid_from_ (its first one's place)
    double read_ = 0.0;                                // where the next point out is read, in mid_'s own count
    int frame_ = 0;

    uint32_t hit_[kMostHits + 1] = {}, hits_ = 0, hit_at_ = 0;
    uint32_t body_ = 0, fade_ = 0;                     // the hit's own length; its last points, going out
    double from_ = 0.0;                                // FRAPPE: the place read next
    uint32_t mid_out_ = 0;

    double trip_end_ = 0.0, trip_out_ = 0.0;           // the dirty VOIX: tripped
    float trip_in_ = 0.0f, pushed_ = 0.0f;             // pushed_: how far the settings are, 0 to 1
    int trip_ = 0;
    double voice_out_ = 0.0;                           // where the next grain goes
    struct Grain { uint32_t first = 0, n = 0; double in = 0.0; float level = 0.0f; } grain_[8];   // TENU, dirty: lay_grains
    uint32_t grain_at_ = 0, grain_hit_ = 0;
    uint32_t laid_ = 0;                                // TENU: the attack being laid
    float note_ = 0.0f;                                // the note the voice is held on, in semitones
    bool note_on_ = false;
    float period_ = 480.0f;
    uint32_t marks_ = 0, mark_at_ = 0, most_marks_ = 0;
    uint32_t *mark_ = nullptr;
    uint32_t dice_ = 1, mark_was_ = 0, high_was_[2] = {};

    // begin()'s work, in this order (prepare).
    enum Stage : uint8_t { kTable, kLoudest, kFindHits, kPeriods, kMarks, kReady };
    static constexpr uint32_t kSomeBlocks = 64;        // looked at in one go
    Stage stage_ = kReady;
    uint32_t stage_at_ = 0, quiet_ = 0;
    const uint16_t *given_ = nullptr;
    float cut_ = 1.0f, top_ = 0.0f, past_[16] = {}, sharp_ = 0.0f, last_ = 0.0f, mark_next_ = 0.0f;
    bool mark_voiced_ = false;
    void rest() const { if (rest_with) rest_with(rest_of); }
    void prepare();
    void make_table(int from, int to);
    void find_loudest();
    void find_hits();
    void start_marks();
    double where(double out, double longer);           // the place in the sound heard at that place of the result, each attack as fast as it was
    double kept(uint32_t hit, double longer) const;    // how long that attack goes at its own speed
    void lay_attacks(float *x, uint32_t at, uint32_t n);
    void find_marks();
    float period_at(float at, bool *voiced) const;
    float piece(int64_t from, uint32_t n, float *to) const;   // the sound from there on, silence round it
    void soften(uint32_t from);
    void emit(const float *x, uint32_t n);
    void step_held();
    void step_hits();
    void step_moved(uint32_t a, uint32_t b, uint32_t first, uint32_t end);
    void step_cloud();
    void lay_grains(uint32_t from);
    void lay_over(uint32_t from);
    void step_voice();
    void lay_grain();
    float dice() { dice_ = dice_ * 1664525u + 1013904223u; return float(dice_ >> 16) * (1.0f / 65536.0f); }
    float tripped(double out, float in_at);
    uint32_t throat(uint32_t half);
    float drive(uint32_t n, float by);
    uint16_t *period_tab_ = nullptr;
    uint32_t periods_ = 0;
};

}  // namespace easydaw
