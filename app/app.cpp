// EasyDAW, a groovebox for children on the SmplTrek (Enaga firmware). First step: the drum track.
//
// How to play (no menus):
//   - The pads TRK 1 to TRK 8 play the eight drums and choose the one the steps show.
//   - STEP 1-16 put the chosen drum on a step, or take it off.
//   - PLAY starts the beat, STOP stops it. REC, while it plays, records the pads onto the steps.
//   - The VALUE knob (or knob A) sets the tempo. CLR empties the chosen drum's steps.
//
// The sound is in groove.cpp; this file is the panel and the screen (the main context) and the audio callback.
#include <enaga/app.hpp>
#include <enaga/clock.hpp>
#include <enaga/dsp.hpp>
#include <enaga/sequencer.hpp>

#include "groove.hpp"

using namespace easydaw;

namespace {

// The pads printed TRK 1 to TRK 8, by sound (docs/hardware.md "LED map" in Enaga: the pad numbers the panel sends).
constexpr int kPadOfSound[kSoundCount] = {1, 3, 5, 7, 9, 11, 13, 0};

// Names to read aloud, in the 5 x 7 font (capitals, no accents).
const char *const kNames[kSoundCount] = {"BOUM", "TCHAK", "CLAP", "TSS", "TCHHH", "DOUM", "TOM", "DING"};

// Each drum's pad colour, red, green, blue (0-10).
constexpr uint8_t kColour[kSoundCount][3] = {
    {10, 0, 0},   // kick: red
    {10, 5, 0},   // snare: orange
    {10, 0, 6},   // clap: pink
    {0, 8, 8},    // closed hat: cyan
    {0, 2, 10},   // open hat: blue
    {0, 10, 0},   // low tom: green
    {6, 10, 0},   // high tom: lime
    {10, 9, 2},   // cowbell: yellow
};

constexpr int kTempoMin = 60, kTempoMax = 180, kTempoStart = 100;
constexpr uint32_t kFlashMs = 90;

int sound_of_pad(int pad) {
    for (int s = 0; s < kSoundCount; s++)
        if (kPadOfSound[s] == pad) return s;
    return -1;
}

// Text at twice or more the font's size. Enaga draws text only on the screen's own canvas, so the small text is
// drawn on its bottom 8 rows (kept aside and put back), read back, and copied in blocks.
void big_text(enaga::Canvas &canvas, int x, int y, const char *s, uint8_t grey, int scale) {
    constexpr int kRows = 8, kTop = ENAGA_SCREEN_H - kRows;
    uint8_t *px = canvas.data() + kTop * ENAGA_SCREEN_W;
    uint8_t saved[kRows * ENAGA_SCREEN_W], glyphs[kRows * ENAGA_SCREEN_W];
    for (int i = 0; i < kRows * ENAGA_SCREEN_W; i++) { saved[i] = px[i]; px[i] = 0; }
    canvas.text(0, kTop, s, 15);
    for (int i = 0; i < kRows * ENAGA_SCREEN_W; i++) { glyphs[i] = px[i]; px[i] = saved[i]; }
    for (int j = 0; j < kRows; j++)
        for (int i = 0; i < ENAGA_SCREEN_W / scale; i++)
            if (glyphs[j * ENAGA_SCREEN_W + i]) canvas.rect(x + i * scale, y + j * scale, scale, scale, grey);
}

// Small integer as text, for the tempo.
void number_text(char *out, int v) {
    char tmp[8];
    int n = 0;
    do { tmp[n++] = char('0' + v % 10); v /= 10; } while (v > 0 && n < 7);
    for (int i = 0; i < n; i++) out[i] = tmp[n - 1 - i];
    out[n] = 0;
}

}  // namespace

class EasyDaw : public enaga::App {
public:
    bool init() override {
        enaga::clock::set_tempo(float(tempo_));
        steps_.set(enaga::clock::sixteenth, kSteps, 0.5f);
        return true;
    }

    void stop() override { enaga::clock::stop(); }

    // ---- main context: the panel ----

    void on_pad_press(int pad, int velocity) override {
        const int s = sound_of_pad(pad);
        if (s < 0) return;
        selected_ = s;
        groove_.hit(s, velocity);
        if (recording_ && enaga::clock::running()) record(s);
    }

    void on_key(int key, bool down) override {
        if (!down) return;
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) {
            const int step = key - ENAGA_KEY_STEP1;
            groove_.toggle_step(selected_, step);
            if (groove_.step(selected_, step) && !enaga::clock::running()) groove_.hit(selected_, 100);
            return;
        }
        switch (key) {
        case ENAGA_KEY_F5:                     // PLAY
            if (!enaga::clock::running()) {
                groove_.reset_playhead();
                enaga::clock::start();
            }
            break;
        case ENAGA_KEY_F6:                     // STOP
            enaga::clock::stop();
            groove_.reset_playhead();
            recording_ = false;
            break;
        case ENAGA_KEY_F2:                     // REC
            recording_ = !recording_;
            break;
        case ENAGA_KEY_CLR:
            groove_.clear_sound(selected_);
            break;
        case ENAGA_KEY_UP:
            selected_ = (selected_ + kSoundCount - 1) % kSoundCount;
            break;
        case ENAGA_KEY_DOWN:
            selected_ = (selected_ + 1) % kSoundCount;
            break;
        default:
            break;
        }
    }

    void on_encoder(int encoder, int delta) override {
        if (encoder != 4 && encoder != 0) return;   // VALUE or knob A: the tempo
        int t = tempo_ + delta;
        if (t < kTempoMin) t = kTempoMin;
        if (t > kTempoMax) t = kTempoMax;
        if (t != tempo_) {
            tempo_ = t;
            enaga::clock::set_tempo(float(tempo_));
        }
    }

    void on_transport(int what, uint32_t) override {
        if (what == ENAGA_TRANSPORT_STOP) groove_.reset_playhead();
    }

    void update(uint32_t ms) override {
        for (int s = 0; s < kSoundCount; s++) {
            const uint32_t f = groove_.fired(s);
            if (f != seen_fired_[s]) {
                seen_fired_[s] = f;
                flash_until_[s] = ms + kFlashMs;
            }
        }
        now_ = ms;
        lights();
    }

    void draw(enaga::Canvas &canvas) override {
        canvas.clear();
        const bool playing = enaga::clock::running();
        const int head = playing ? groove_.playhead() : -1;

        // Top: play or stop, the tempo, REC.
        if (playing) {
            for (int i = 0; i < 7; i++) canvas.rect(2 + i, 2 + i, 1, 13 - 2 * i, 15);   // a triangle
        } else {
            canvas.rect(2, 3, 11, 11, 15);                                              // a square
        }
        char bpm[8];
        number_text(bpm, tempo_);
        big_text(canvas, 20, 1, bpm, 15, 2);
        if (recording_) {
            canvas.rect(100, 3, 11, 11, (now_ / 250) % 2 ? 15 : 6);
            canvas.text(113, 5, "R", 15);
        }

        // The grid: a row per drum, a column per step. The chosen drum is bright.
        constexpr int top = 20, row_h = 10, col_w = 8;
        for (int s = 0; s < kSoundCount; s++) {
            const int y = top + s * row_h;
            const bool chosen = s == selected_;
            if (chosen) canvas.rect(0, y - 1, 128, row_h, 3);
            for (int step = 0; step < kSteps; step++) {
                const int x = step * col_w;
                if (step == head) canvas.rect(x, y - 1, col_w, row_h, chosen ? 6 : 4);
                if (groove_.step(s, step)) {
                    canvas.rect(x + 1, y, col_w - 2, row_h - 2, chosen ? 15 : 9);
                } else {
                    canvas.rect(x + 3, y + 3, 2, 2, step % 4 == 0 ? 7 : 4);
                }
            }
        }

        // Bottom: the chosen drum's name, big, flashing when it plays.
        const uint8_t grey = now_ < flash_until_[selected_] ? 15 : 11;
        big_text(canvas, 2, 104, kNames[selected_], grey, 2);
    }

    // ---- audio context ----

    void audio(const float *, float *out, uint32_t frames) override {
        enaga::clock::Tick ticks[32];
        const uint32_t n = enaga::clock::ticks(ticks, 32);
        float left[ENAGA_BLOCK_FRAMES] = {}, right[ENAGA_BLOCK_FRAMES] = {};
        groove_.render(ticks, n, left, right, frames);
        for (uint32_t i = 0; i < frames; i++) {
            out[2 * i] = enaga::dsp::soft_clip(left[i]);
            out[2 * i + 1] = enaga::dsp::soft_clip(right[i]);
        }
    }

private:
    // A pad hit while recording: onto the nearest step. If that step is still to come, the sequencer leaves it
    // out this time round, since the pad has just played it.
    void record(int sound) {
        const enaga::clock::State st = enaga::clock::state();
        const uint32_t half = enaga::clock::sixteenth / 2;
        const int now_step = int(steps_.step_at(st.position));
        const int step = int(steps_.step_at(st.position + half));
        groove_.set_step(sound, step, true);
        if (step != now_step) groove_.skip_next(sound, step);
    }

    void lights() {
        const bool playing = enaga::clock::running();
        for (int s = 0; s < kSoundCount; s++) {
            const bool lit = now_ < flash_until_[s];
            const unsigned div = lit ? 1 : (s == selected_ ? 2 : 5);
            enaga::pad_led(kPadOfSound[s], kColour[s][0] / div, kColour[s][1] / div, kColour[s][2] / div);
        }
        const int head = playing ? groove_.playhead() : -1;
        for (int step = 0; step < kSteps; step++) {
            const bool on = groove_.step(selected_, step);
            enaga::step_led(step + 1, step == head ? 10 : 0, on ? 8 : 0);
        }
        enaga::button_led(ENAGA_KEY_F5, 0, playing ? 10 : 2);
        enaga::button_led(ENAGA_KEY_F6, playing ? 2 : 6, 0);
        enaga::button_led(ENAGA_KEY_F2, recording_ ? 10 : 1, 0);
    }

    Groove groove_;
    enaga::seq::StepClock steps_;              // the same steps as the groove's, for recording
    int selected_ = kKick;
    int tempo_ = kTempoStart;
    bool recording_ = false;
    uint32_t now_ = 0;
    uint32_t seen_fired_[kSoundCount] = {};
    uint32_t flash_until_[kSoundCount] = {};
};

ENAGA_APP(EasyDaw)
