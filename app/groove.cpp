#include "groove.hpp"

#include <initializer_list>

#include <enaga/dsp.hpp>

namespace easydaw {

namespace {

// Where each drum sits, left (0) to right (1), and its level in the mix.
constexpr float kPan[kSoundCount] = {0.5f, 0.5f, 0.45f, 0.62f, 0.62f, 0.35f, 0.65f, 0.4f};
constexpr float kLevel[kSoundCount] = {0.9f, 0.7f, 0.55f, 0.5f, 0.45f, 0.7f, 0.7f, 0.6f};
constexpr float kBassLevel = 0.8f, kVoiceLevel = 0.85f;

constexpr uint16_t bits(std::initializer_list<int> steps) {
    uint16_t r = 0;
    for (int s : steps) r = uint16_t(r | (1u << s));
    return r;
}

float note_hz(int note) { return 440.0f * enaga::dsp::semitones(float(note - 69)); }

}  // namespace

Groove::Groove() {
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++)
            for (int p = 0; p < kParamCount; p++) {
                param_[t][r][p] = int8_t(kParamStart[t][p]);
                for (int st = 0; st < kSteps; st++) movement_[t][r][p][st] = int8_t(kNoMovement);
            }
    for (int s = 0; s < kSoundCount; s++) drums_[s].set_sound(Sound(s));
    steps_.set(enaga::clock::sixteenth, kSteps, 0.5f);
    load_default_beat();
}

// A first groove, so PLAY makes music at once: four on the floor, a snare on 2 and 4, eighth-note hats, and a
// bass line on C.
void Groove::load_default_beat() {
    for (int t = 0; t < kTrackCount; t++) clear_track(t);
    rows_[kDrums][kKick] = bits({0, 4, 8, 12});
    rows_[kDrums][kSnare] = bits({4, 12});
    rows_[kDrums][kHatClosed] = bits({0, 2, 4, 6, 8, 10, 12, 14});
    rows_[kBass][0] = bits({0, 3, 8, 11});
    rows_[kBass][3] = bits({6});
    rows_[kBass][4] = bits({14});
}

bool Groove::init() {
    for (int r = 0; r < kRows; r++) {
        samples_[r] = new float[kRecordMaxFrames];
        if (!samples_[r]) return false;
        drums_[r].set_sample(samples_[r], &sample_length_[r]);
    }
    voice_ = new float[kVoiceMaxFrames];
    if (!voice_) return false;
    echo_fx_.init(1.0f, float(ENAGA_SAMPLE_RATE));
    reverb_fx_.init(float(ENAGA_SAMPLE_RATE));
    reverb_fx_.set(2.2f, 0.45f);
    echo_ready_ = true;
    return true;
}

void Groove::set_swing(int percent) {
    swing_ = uint8_t(percent < kSwingMin ? kSwingMin : percent > kSwingMax ? kSwingMax : percent);
}

static int8_t clamp_param(int p, int value) {
    return int8_t(value < kParamMin[p] ? kParamMin[p] : value > kParamMax[p] ? kParamMax[p] : value);
}

void Groove::set_param(int track, int row, int p, int value) {
    param_[track][settings_row(track, row)][p] = clamp_param(p, value);
}

void Groove::record_movement(int track, int row, int p, int step, int value) {
    if (step >= 0 && step < kSteps) movement_[track][settings_row(track, row)][p][step] = clamp_param(p, value);
}

void Groove::clear_movements(int track, int row) {
    for (int p = 0; p < kParamCount; p++)
        for (int st = 0; st < kSteps; st++) movement_[track][settings_row(track, row)][p][st] = int8_t(kNoMovement);
}

bool Groove::has_movements(int track, int row) const {
    for (int p = 0; p < kParamCount; p++)
        for (int st = 0; st < kSteps; st++)
            if (movement(track, row, p, st) != kNoMovement) return true;
    return false;
}

int Groove::value(int track, int row, int p, int step) const {
    if (step >= 0) {
        const int m = movement(track, row, p, step);
        if (m != kNoMovement) return m;
    }
    return param(track, row, p);
}

void Groove::save_to(Song &song, int tempo) const {
    song = Song{};
    song.magic = kSongMagic;
    song.version = kSongVersion;
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            song.rows[t][r] = rows_[t][r];
            for (int p = 0; p < kParamCount; p++) {
                song.params[t][r][p] = param_[t][r][p];
                for (int st = 0; st < kSteps; st++) song.movements[t][r][p][st] = movement_[t][r][p][st];
            }
        }
    song.swing = swing_;
    song.tempo = uint8_t(tempo);
    song.voice_mode = voice_mode_;
}

namespace {

template <int Params>
bool upgrade_from(const OldSong<Params> &old, uint32_t version, Song &song) {
    if (old.magic != kSongMagic || old.version != version) return false;
    song = Song{};
    song.magic = kSongMagic;
    song.version = kSongVersion;
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            song.rows[t][r] = old.rows[t][r];
            for (int p = 0; p < kParamCount; p++) {
                song.params[t][r][p] = p < Params ? old.params[t][r][p] : int8_t(kParamStart[t][p]);
                for (int st = 0; st < kSteps; st++)
                    song.movements[t][r][p][st] = p < Params ? old.movements[t][r][p][st] : int8_t(kNoMovement);
            }
        }
    // The sends were per row; the bass and the voice now have one setting: their strongest row's.
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            int8_t *mine = song.params[t][settings_row(t, r)];
            if (old.echo[t][r] > mine[kEcho]) mine[kEcho] = int8_t(old.echo[t][r]);       // the start is 0
            if (old.reverb[t][r] > mine[kReverb]) mine[kReverb] = int8_t(old.reverb[t][r]);
        }
    song.swing = old.swing;
    song.tempo = old.tempo;
    song.voice_mode = old.voice_mode;
    return true;
}

}  // namespace

bool upgrade(const SongV2 &old, Song &song) { return upgrade_from(old, 2, song); }
bool upgrade(const SongV3 &old, Song &song) { return upgrade_from(old, 3, song); }

bool Groove::load_from(const Song &song, int *tempo) {
    if (song.magic != kSongMagic || song.version != kSongVersion) return false;
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            rows_[t][r] = song.rows[t][r];
            for (int p = 0; p < kParamCount; p++) {
                param_[t][r][p] = clamp_param(p, song.params[t][r][p]);
                for (int st = 0; st < kSteps; st++) {
                    const int m = song.movements[t][r][p][st];
                    movement_[t][r][p][st] = m == kNoMovement ? int8_t(kNoMovement) : clamp_param(p, m);
                }
            }
        }
    set_swing(song.swing);
    set_voice_mode(song.voice_mode);
    if (tempo) *tempo = song.tempo;
    return true;
}

void Groove::clear_track(int track) {
    for (int r = 0; r < kRows; r++) rows_[track][r] = 0;
}

void Groove::reset_track(int track) {
    clear_track(track);
    for (int r = 0; r < kRows; r++) {
        for (int p = 0; p < kParamCount; p++) {
            param_[track][r][p] = int8_t(kParamStart[track][p]);
            for (int st = 0; st < kSteps; st++) movement_[track][r][p][st] = int8_t(kNoMovement);
        }
    }
}

void Groove::set_step(int track, int row, int step, bool on) {
    const uint16_t bit = uint16_t(1u << step);
    if (on && track == kBass)                           // one bass note on a step
        for (int r = 0; r < kRows; r++)
            if (r != row) rows_[track][r] = uint16_t(rows_[track][r] & ~bit);
    rows_[track][row] = on ? uint16_t(rows_[track][row] | bit) : uint16_t(rows_[track][row] & ~bit);
}

void Groove::hit(int track, int row, int velocity) {
    request_velocity_[track][row] = uint8_t(velocity);
    requests_[track][row] = requests_[track][row] + 1;   // written last: audio sees the velocity with it
}

void Groove::release(int track, int row) {
    if (track == kBass) releases_[row] = releases_[row] + 1;
}

void Groove::skip_next(int track, int row, int step) {
    skip_step_[track][row] = uint8_t(step);
    skips_[track][row] = skips_[track][row] + 1;
}

// Audio context: a skip asked for is for the next step played, this one, or none.
bool Groove::skipped(int track, int row, uint32_t index) {
    const uint32_t skips = skips_[track][row];
    if (skips == skips_heard_[track][row]) return false;
    skips_heard_[track][row] = skips;
    return skip_step_[track][row] == index;
}

void Groove::start(int track, int row, float velocity, int step) {
    velocity *= float(value(track, row, kVelocity, step)) * 0.1f;
    played_step_[track][settings_row(track, row)] = int8_t(step);
    if (track == kDrums) {
        if (row == kHatClosed) drums_[kHatOpen].choke();
        drums_[row].trigger(velocity, enaga::dsp::semitones(float(value(kDrums, row, kPitch, step))),
                            float(value(kDrums, row, kLength, step)) * 0.2f,
                            float(value(kDrums, row, kFilter, step)) * 0.01f);
    } else if (track == kVoice) {
        start_voice(row, velocity, step);
    } else {
        bass_.note_on(note_hz(kBassNotes[row] + value(kBass, row, kPitch, step)), velocity);
        bass_row_ = row;
        bass_gate_left_ = -1;
    }
    fired_[track][row] = fired_[track][row] + 1;
}

// A piece of the voice's recording: the row's slice (CHOP), or the whole of it at the row's note (MELODY). The
// length plays less of it (5 and up: all).
void Groove::start_voice(int row, float velocity, int step) {
    const uint32_t length = voice_length_;
    if (length < 2) return;
    float from = 0.0f, to = float(length - 1);
    int semitones = value(kVoice, row, kPitch, step);
    if (voice_mode_ == kChop) {
        from = float(slices_[row]);
        to = row + 1 < kRows ? float(slices_[row + 1]) : float(length - 1);
    } else {
        semitones += kVoiceNotes[row];
    }
    const float keep = enaga::dsp::clamp(float(value(kVoice, row, kLength, step)) * 0.2f, 0.0f, 1.0f);
    to = from + (to - from) * keep;
    // A free voice, or else the one playing longest.
    int pick = 0;
    for (int v = 0; v < kVoicePolyphony; v++) {
        if (!voices_[v].active()) { pick = v; break; }
        if (voices_[v].age() > voices_[pick].age()) pick = v;
    }
    voices_[pick].start(voice_, &voice_length_, from, to, enaga::dsp::semitones(float(semitones)), velocity,
                        float(value(kVoice, row, kFilter, step)) * 0.01f);
    voice_row_ = row;
}

void Groove::play_step(uint32_t index) {
    playhead_ = int(index);
    const float accent = index % 4 == 0 ? 1.0f : 0.85f;
    for (int r = 0; r < kRows; r++) {
        const bool skip = skipped(kDrums, r, index);
        if (!skip && ((rows_[kDrums][r] >> index) & 1u)) start(kDrums, r, accent, int(index));
    }

    for (int r = 0; r < kRows; r++) {
        const bool skip = skipped(kVoice, r, index);
        if (!skip && ((rows_[kVoice][r] >> index) & 1u)) start(kVoice, r, accent, int(index));
    }

    // The bass: the step's note, or the note before ends. A note held on a pad wins.
    int note_row = -1;
    for (int r = 0; r < kRows; r++) {
        const bool skip = skipped(kBass, r, index);
        if (!skip && ((rows_[kBass][r] >> index) & 1u)) note_row = r;
    }
    bass_step_ = int(index);                            // this step's movements, for the note sounding now
    if (bass_from_pad_) return;
    if (note_row >= 0) {
        start(kBass, note_row, accent, int(index));
        // Its length, in quarter steps, at the tempo (swing aside).
        const float step_frames = 15.0f * float(ENAGA_SAMPLE_RATE) / enaga::dsp::clamp(enaga::clock::tempo(), 20.0f, 300.0f);
        bass_gate_left_ = int32_t(float(value(kBass, 0, kLength, int(index))) * 0.25f * step_frames);
    }
}

void Groove::mix(float *left, float *right, uint32_t from, uint32_t to) {
    if (to <= from) return;
    const uint32_t n = to - from;
    for (int s = 0; s < kSoundCount; s++) {
        if (!drums_[s].active()) continue;
        float mono[ENAGA_BLOCK_FRAMES] = {};
        drums_[s].render_add(mono, n);
        const float l = kLevel[s] * (1.0f - kPan[s]) * 1.4f, r = kLevel[s] * kPan[s] * 1.4f;
        const float send = float(value(kDrums, s, kEcho, played_step_[kDrums][s])) * (1.0f / float(kEchoMax));
        const float verb = float(value(kDrums, s, kReverb, played_step_[kDrums][s])) * (1.0f / float(kEchoMax));
        for (uint32_t i = 0; i < n; i++) {
            left[from + i] += mono[i] * l;
            right[from + i] += mono[i] * r;
            send_l_[from + i] += mono[i] * l * send;
            send_r_[from + i] += mono[i] * r * send;
            verb_l_[from + i] += mono[i] * l * verb;
            verb_r_[from + i] += mono[i] * r * verb;
        }
    }
    mix_voice(left, right, from, n);
    if (bass_.active()) {
        float mono[ENAGA_BLOCK_FRAMES] = {};
        render_bass(mono, n);
        const float send = float(value(kBass, 0, kEcho, played_step_[kBass][0])) * (1.0f / float(kEchoMax));
        const float verb = float(value(kBass, 0, kReverb, played_step_[kBass][0])) * (1.0f / float(kEchoMax));
        for (uint32_t i = 0; i < n; i++) {
            left[from + i] += mono[i] * kBassLevel;
            right[from + i] += mono[i] * kBassLevel;
            send_l_[from + i] += mono[i] * kBassLevel * send;
            send_r_[from + i] += mono[i] * kBassLevel * send;
            verb_l_[from + i] += mono[i] * kBassLevel * verb;
            verb_r_[from + i] += mono[i] * kBassLevel * verb;
        }
    }
}

// The bass for n frames, ending a step's note where its length runs out.
void Groove::render_bass(float *mono, uint32_t n) {
    bass_.set_cutoff(float(value(kBass, 0, kFilter, bass_step_)) * 0.01f);
    uint32_t done = 0;
    if (bass_gate_left_ >= 0 && uint32_t(bass_gate_left_) < n) {
        bass_.render_add(mono, uint32_t(bass_gate_left_));
        done = uint32_t(bass_gate_left_);
        bass_.note_off();
        bass_gate_left_ = -1;
    } else if (bass_gate_left_ >= 0) {
        bass_gate_left_ -= int32_t(n);
    }
    bass_.render_add(mono + done, n - done);
}

// The voice's pieces, with its sends (taken from the row played last).
void Groove::mix_voice(float *left, float *right, uint32_t from, uint32_t n) {
    float mono[ENAGA_BLOCK_FRAMES] = {};
    bool any = false;
    for (SliceVoice &v : voices_) {
        if (!v.active()) continue;
        v.render_add(mono, n);
        any = true;
    }
    if (!any) return;
    const float send = float(value(kVoice, 0, kEcho, played_step_[kVoice][0])) * (1.0f / float(kEchoMax));
    const float verb = float(value(kVoice, 0, kReverb, played_step_[kVoice][0])) * (1.0f / float(kEchoMax));
    for (uint32_t i = 0; i < n; i++) {
        const float x = mono[i] * kVoiceLevel;
        left[from + i] += x;
        right[from + i] += x;
        send_l_[from + i] += x * send;
        send_r_[from + i] += x * send;
        verb_l_[from + i] += x * verb;
        verb_r_[from + i] += x * verb;
    }
}

void Groove::render(const enaga::clock::Tick *ticks, uint32_t tick_count, float *left, float *right,
                    uint32_t frames) {
    // Pads first: they start at the top of the block.
    for (int t = 0; t < kTrackCount; t++)
        for (int r = 0; r < kRows; r++) {
            const uint32_t asked = requests_[t][r];
            if (asked == heard_[t][r]) continue;
            heard_[t][r] = asked;
            start(t, r, 0.35f + 0.65f * float(request_velocity_[t][r]) * (1.0f / 127.0f), -1);
            if (t == kBass) {
                bass_from_pad_ = true;
                bass_step_ = -1;                        // a pad plays with the settings, not a step's movements
            }
        }
    for (int r = 0; r < kRows; r++) {
        const uint32_t released = releases_[r];
        if (released == released_heard_[r]) continue;
        released_heard_[r] = released;
        if (bass_from_pad_ && bass_row_ == r) {
            bass_.note_off();
            bass_from_pad_ = false;
        }
    }

    // The swing, if it changed.
    if (swing_ != steps_swing_) {
        steps_swing_ = swing_;
        steps_.set(enaga::clock::sixteenth, kSteps, float(steps_swing_) * 0.01f);
    }
    for (uint32_t i = 0; i < frames; i++) send_l_[i] = send_r_[i] = verb_l_[i] = verb_r_[i] = 0.0f;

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

    // The echo: a dotted eighth at the tempo, ping-pong between the sides.
    if (echo_ready_) {
        const float beat = 60.0f / enaga::dsp::clamp(enaga::clock::tempo(), 40.0f, 300.0f);
        echo_fx_.set(enaga::dsp::clamp(0.75f * beat, 0.05f, 0.95f), 0.45f, 0.55f, true);
        echo_fx_.process(send_l_, send_r_, left, right, int(frames), 1.0f);
        reverb_fx_.process(verb_l_, verb_r_, left, right, int(frames), 0.6f);
    }
}

}  // namespace easydaw
