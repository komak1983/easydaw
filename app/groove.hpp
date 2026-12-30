// The groovebox's sound engine: its tracks, each with eight rows and a 16-step pattern, and the sequencer that plays
// them on the unit's clock.
//   - Drums: a row per drum; any number of drums on a step.
//   - Bass: a row per note (8 notes of a scale that always sounds right); one note on a step at most.
//   - Voice: a recording, a row per slice of it (CHOP) or per note it is played at (MELODY).
//
// Two contexts use it (docs/api.md in Enaga, "The two contexts"). The main context (keys, pads, drawing) changes
// the patterns and asks for notes; the audio context runs render(). They share only single words, each written by
// one side: the pattern rows and the note requests by the main context, the playhead and the "fired" counters by
// audio.
#pragma once

#include <cstdint>

#include <enaga/clock.hpp>
#include <enaga/dsp.hpp>
#include <enaga/sequencer.hpp>

#include "swing.hpp"
#include "block.hpp"
#include "bass.hpp"
#include "chain.hpp"
#include "drums.hpp"
#include "keys.hpp"
#include "chips.hpp"
#include "master.hpp"
#include "mods.hpp"
#include "recorder.hpp"
#include "voice.hpp"

namespace easydaw {

enum Track : int { kDrums, kBass, kVoice, kPad, kPiano, kVoice2, kVoice3, kTrackCount };
constexpr int kOldTracks = 3;              // songs kept before version 8 had drums, bass and voice
constexpr int kFiveTracks = 5;             // versions 8 and 9: no second and third voice
// The three voice tracks, each with its own recording, slices and mode.
constexpr int kVoiceTracks = 3;
constexpr int kVoiceTrack[kVoiceTracks] = {kVoice, kVoice2, kVoice3};
constexpr bool is_voice(int track) { return track == kVoice || track == kVoice2 || track == kVoice3; }
constexpr int voice_slot(int track) { return track == kVoice2 ? 1 : track == kVoice3 ? 2 : 0; }
// How each voice plays its recording, fixed by the track: VOIX 1 SPLIT (cut in 8 slices), VOIX 2 KEY (a melody, as
// a keyboard), VOIX 3 LOOPER (round and round).
enum VoiceMode : int { kChop, kMelody, kLoop };

constexpr int kSteps = 16;                 // a bar, as the 16 STEP keys show it
constexpr int kBars = 4;                   // a track is 1 to 4 bars long (as far as its notes go)
constexpr int kMaxSteps = kSteps * kBars;
// The drums only: a bar can hold up to 64 steps (4 pages of 16). The first page of each bar is stored as for every
// track (step bar * 16 + n); the other three, kept apart, have the ids after those: kMaxSteps + (bar * 3 + sub - 1) * 16 + n.
constexpr int kPadVoices = 6;              // notes at once on a pad track (NAPPE, winds...), tails included (simon)
constexpr int kPianoVoices = 8;            // on a piano track
constexpr int kBehind = 3;                 // that many fewer for the notes recorded on it, while it is played by hand
constexpr int kKeyVoices = 10;             // each free track's voices: the most notes of one, and two more for the notes hurried away (they fade in 3 to 10 ms)
constexpr int kVoicePlayers = 6;            // SPLIT's and KEY's sounds at once (grains cost)
constexpr int kRepeatVoices = 20;          // ECHO MIDI's repeats: only while fewer than this sound on all the tracks (simon: what is played comes first)
constexpr int kMelodicBudget = 22;         // notes sounding at once on the three free tracks together, at most (the CPU's envelope)
constexpr int kExtPages = kBars * 3, kExtSteps = kExtPages * kSteps, kStepIds = kMaxSteps + kExtSteps;
constexpr int step_id(int bar, int sub, int idx) { return sub == 0 ? bar * kSteps + idx : kMaxSteps + (bar * 3 + sub - 1) * kSteps + idx; }
constexpr int id_bar(int id) { return id < kMaxSteps ? id / kSteps : (id - kMaxSteps) / (3 * kSteps); }
constexpr int id_sub(int id) { return id < kMaxSteps ? 0 : 1 + ((id - kMaxSteps) / kSteps) % 3; }
constexpr int kMinPerBar = 2, kMaxPerBar = 32;   // steps in a bar, for rows that don't go in 16ths
constexpr int kRows = 8;                  // rows of each track's grid (drums: one per drum; bass: one per note)
static_assert(kSoundCount == kRows, "a drum per row");

// The bass's notes, row 0 the lowest, as MIDI notes: C minor pentatonic from C2.
constexpr int kBassNotes[kRows] = {36, 39, 41, 43, 46, 48, 51, 53};

constexpr int kEchoMax = 127;            // a row's echo send, 0 (none) to 127 (version 26: 0-127, was 0-32)
// Version 26: most settings 0-127 (the knobs accelerate): FORCE, sends, effects, SON, tones, volumes, the global effects;
// the ones that go both ways (pans, the voices' HAUTEUR, FILTRE) -64 to 64 with 0 in the middle. to_v26() converts.
constexpr int scale26(int v) { return (v * 127 + 16) / 32; }   // a 0-32 setting as 0-127
constexpr int kSwingMin = 25, kSwingStraight = 50, kSwingMax = 75;   // (swing.hpp: 50 straight, up to 75 tight, down to 25 wide)

// The settings each drum, and the bass, has. Any step can also record a value of its own ("a movement"), which the
// step plays instead.
//   - Pitch: semitones, an octave either way.
//   - Length: drums, how long they ring (5 as made); bass, how long notes last in quarter steps (4 = one step).
//   - Filter: a low-pass, 100 open.
//   - Velocity: how hard it plays, 0 silent to 10 as hit.
//   - Echo and reverb: how much goes to them, 0 none to 10; a step's value holds while what it played rings.
//   - FX 1 and 2 (FUNC + C, FUNC + D): each track's own effect, 0 off to 10. Voices 1 and 2: GRAIN (played as
//     grains, stretched) and NUAGE (the grains scattered); voice 3: ENVERS (backwards, from 1) and ROBOT.
//   - Drums' ROULE: each hit repeated, 2 to 6 times in its step. Pad's and piano's ARPEGE: a chord's notes one after
//     the other upwards, from slow to fast; a single note becomes a three-note chord to play so.
//   - ENVERS (the voices: knob C pushed): backwards, 0 off or 1 on. On the voices, kReverb is FLOU (a blur).
//   - The drums' own mix, a drum pad held on the base screen (knobs A-D): GAIN (its volume, 0 to 32, 26 as made), PAN
//     (-16 left to 16 right, from its place), GRAVE and AIGU (dB). Only the drums use them.
// kStart, kEnd (version 20): where the LOOPER's loop begins and ends (0-32 of it), each loop its own.
enum Param : int { kPitch, kLength, kFilter, kVelocity, kEcho, kReverb, kFx1, kFx2, kReverse, kDrumGain, kDrumPan, kDrumLow, kDrumHigh,
                   kStart, kEnd, kParamCount };
constexpr int kParamsV19 = 13;             // songs kept in versions 18 and 19 had no kStart, kEnd
constexpr int kParamsV13 = 9;              // songs kept from version 13 to 17 had no drum mix
constexpr int kOldParams = 6;              // songs kept before version 9 had no FX
constexpr int kParamsV12 = 8;              // nor before version 13 ENVERS
// kStart, kEnd (version 25): fine, -127 to 127 (254 steps). KEY and LOOPER: where in the whole sound (-127 its start,
// 127 its end); SPLIT: how far the slice's start and end are moved (0 as cut), a 254th of the sound a step.
constexpr int kFineMax = 127;
// On the drums, the bass, the pad and the piano the same two settings are a note's ROULE (1 to 8 hits)
// and its DUREE (0: within the step, 127: over a whole bar): a STEP held shows them.
constexpr int kRoll = kStart, kShape = kEnd;
// ROULE and ACCELERE (simon) in one: from 0 up the hits alone, evenly spaced (as songs always kept them); below 0, 2 to 8 hits
// that tighten (1 to 9) or spread (-1 to -9), as a ball that bounces.
constexpr int kRushMax = 9;
constexpr int roll_hits(int v) { return v >= 0 ? 1 + v * 8 / (kFineMax + 1) : v < -126 ? 8 : 2 + (-v - 1) / (2 * kRushMax); }
constexpr int roll_rush(int v) { return v >= 0 || v < -126 ? 0 : (-v - 1) % (2 * kRushMax) - kRushMax + ((-v - 1) % (2 * kRushMax) >= kRushMax ? 1 : 0); }
constexpr int roll_value(int hits, int rush) { return rush == 0 || hits < 2 ? (hits - 1) * 16 : -1 - (hits - 2) * 2 * kRushMax - (rush + kRushMax - (rush > 0 ? 1 : 0)); }
static_assert(roll_hits(roll_value(8, 9)) == 8 && roll_rush(roll_value(8, 9)) == 9 && roll_hits(roll_value(2, -9)) == 2 && roll_rush(roll_value(2, -9)) == -9);
// DUREE ROUL in whole steps (simon): 1 (within the step) to 16 (a bar).
constexpr int roll_steps(int span) { return 1 + ((span < 0 ? 0 : span) * 15 + kFineMax / 2) / kFineMax; }
// kReverse: the voices' ENVERS, 0 or 1; the drums' PENTE (each drum its own): -64 each roll hit softer than
// the one before, 0 all alike, 64 each louder (as songs kept 0 there).
constexpr int kSlopeMax = 64;
constexpr int kParamMin[kParamCount] = {-24, -32, 0, 0, 0, 0, 0, 0, -kSlopeMax, 0, -64, -12, -12, -kFineMax, -kFineMax};   // velocity 0: silent; PAN / HAUTEUR -64 (= -kDrumPanMax)
constexpr int kAmountMax = 127;            // FORCE, ECHO, REVERB / FLOU and the effects: 0 (off) to 127 (0-32 before version 26)
// Version 19: DUREE 1 to 32 (drums and voices: 16 as made, as 5 was; the bass in quarter steps up to 16, then by
// 3 to a whole bar at 32; the pad in steps, the piano in half steps); the drums' GAIN 0-32 (26 as made), PAN +-16.
constexpr int kLengthMax = 112, kLengthMaxV28 = 32, kDrumGainMax = 127, kDrumPanMax = 64, kDrumGainStart = 103;   // (0-32, 26; +-16 before version 26)
static_assert(kParamMin[kDrumPan] == -kDrumPanMax, "two-way: as far left as right");
constexpr int kParamMax[kParamCount] = {24, kLengthMax, 100, kAmountMax, kEchoMax, kEchoMax, kAmountMax, kAmountMax, kSlopeMax,
                                        kDrumGainMax, kDrumPanMax, 12, 12, kFineMax, kFineMax};
// As the songs of version 25 and before started (0-32, pans +-16): the upgrades' own.
constexpr int kParamStartV25[kTrackCount][kParamCount] = {
    {0, 16, 100, 32, 0, 0, 0, 0, 0, 26, 0, 0, 0, 0, 0}, {0, 3, 40, 32, 0, 0, 0, 0, 0, 26, 0, 0, 0, 0, 0}, {0, 16, 100, 32, 0, 0, 0, 0, 0, 26, 0, 0, 0, 0, 0},
    {0, 8, 55, 26, 6, 16, 0, 0, 0, 26, 0, 0, 0, 0, 0}, {0, 2, 70, 29, 6, 10, 0, 0, 0, 26, 0, 0, 0, 0, 0},     // pad (length in steps), piano
    {0, 8, 100, 32, 0, 0, 0, 0, 0, 26, 0, 0, 0, -kFineMax, kFineMax}, {0, 16, 100, 32, 0, 0, 0, 0, 0, 26, 0, 0, 0, -kFineMax, kFineMax}};  // KEY, LOOPER: steps
// Version 36: DUREE, the track's and the song's, adds steps to every note's own length or takes some off (simon): 0 as
// they are; a notch a quarter of a step up to 2, then a whole one up to 16 (length_quarters). The track's is never
// recorded. A note's length is a kLength movement on its step (note_quarters); a
// step without one lasts as made (kNoteLengthStart).
constexpr int kParamStart[kTrackCount][kParamCount] = {
    {0, 0, 100, 127, 0, 0, 0, 0, 0, 103, 0, 0, 0, 0, 0}, {0, 0, 100, 127, 0, 0, 0, 0, 0, 103, 0, 0, 0, 0, 0},
    {0, 0, 100, 127, 0, 0, 0, 0, 0, 103, 0, 0, 0, 0, 0},
    {0, 0, 100, 103, 0, 20, 0, 0, 0, 103, 0, 0, 0, 0, 0}, {0, 0, 100, 115, 0, 20, 0, 0, 0, 103, 0, 0, 0, 0, 0},     // pad, piano (no echo, a little reverb: simon)
    {0, 0, 100, 127, 0, 0, 0, 0, 0, 103, 0, 0, 0, -kFineMax, kFineMax}, {0, 0, 100, 127, 0, 0, 0, 0, 0, 103, 0, 0, 0, -kFineMax, kFineMax}};
// A note's length as made (the old DUREE start): drums 16 (the whole sound), bass 3 quarter steps, pad 8 steps,
// piano 2 half steps, KEY 8 steps, LOOPER 16 steps.
constexpr int kNoteLengthStart[kTrackCount] = {16, 3, 16, 8, 2, 8, 16};
constexpr int kLengthAddMax = 22;    // DUREE over the notes, either way: 16 steps
constexpr int length_quarters(int v) { return v > 8 ? 8 + 4 * (v - 8) : v < -8 ? -8 + 4 * (v + 8) : v; }   // in quarters of a step
static_assert(length_quarters(kLengthAddMax) == 64 && length_quarters(-kLengthAddMax) == -64, "DUREE: 16 steps at most");
// The drums' and SPLIT's sounds play their own length, drawn as one step: a step more or less is all they can take.
constexpr int length_add_most(int kind) { return kind == kDrums || kind == kVoice ? 4 : kLengthAddMax; }
// TRK 2-4 (1.1.1): FILTRE is the track's analog filter (PISTE A, with TYPE FILTRE and RESO FILTRE), after the
// instrument; the instruments' own filters stay as they were made, at these (bass, pad, piano).
constexpr float kMadeFilter[kTrackCount] = {1.0f, 0.40f, 1.0f, 0.55f, 0.70f, 1.0f, 1.0f};
// TYPE FILTRE (the strip's 0-127): COUPE HAUT (a low-pass), BANDE (a band-pass), COUPE BAS (a high-pass).
// TYPE FILTRE (PISTE A, strip kLowCut 0..127): 3 choices (simon, 21 Dec): LP24 BP12 HP24, set at 0 64 127.
constexpr int filter_type(int v) { return v <= 0 ? 0 : v >= 127 ? 2 : v * 3 / 128; }
constexpr int filter_family(int v) { return filter_type(v); }        // 0 low-pass, 1 band-pass, 2 high-pass
constexpr bool filter_steep(int v) { return filter_type(v) != 1; }    // 24 dB (two stages): the low and high-pass
// A note's DUREE as kept, a byte: 1 to 32 as songs always kept it, each instrument its own way (the bass quarters of a step, 1 to 16 then
// 3 more each; KEY and the LOOPER steps, the same way; the pad steps; the piano half steps), then what those left out, up to 4 bars
// (simon): the kept numbers don't grow with the length, so work in quarters of a step (note_quarters, note_code) and never on them.
constexpr int length_most(int kind) { return kind == kBass ? 112 : kind == kPiano ? 80 : kind == kPad || kind == kVoice2 || kind == kVoice3 ? 64 : 32; }
constexpr int by_thirds(int v) { return v <= 16 ? v : v <= 32 ? 16 + (v - 16) * 3 : 17 + (v - 33) / 2 * 3 + (v - 33) % 2; }          // 1 to 64, all of them
constexpr int thirds_of(int n) { return n <= 16 ? n : (n - 16) % 3 == 0 ? 16 + (n - 16) / 3 : 33 + (n - 17) / 3 * 2 + (n - 17) % 3; }   // (the other way)
constexpr int kNoteQuarters = 256;   // 64 steps
constexpr int note_quarters(int kind, int v) {
    v = v < 1 ? 1 : v > length_most(kind) ? length_most(kind) : v;
    return kind == kBass ? (v <= 64 ? by_thirds(v) : 64 + (v - 64) * 4) : kind == kPiano ? (v <= 32 ? v * 2 : 64 + (v - 32) * 4)
         : kind == kVoice2 || kind == kVoice3 ? by_thirds(v) * 4 : v * 4;
}
constexpr int note_code(int kind, int q) {             // the nearest it can keep
    q = q < 1 ? 1 : q > kNoteQuarters ? kNoteQuarters : q;
    const int steps = q < 6 ? 1 : (q + 2) / 4;
    if (kind == kBass) return q <= 64 ? thirds_of(q) : q < 66 ? thirds_of(64) : 64 + steps - 16;
    if (kind == kPiano) return q <= 64 ? (q < 3 ? 1 : (q + 1) / 2) : q < 66 ? 32 : 32 + steps - 16;
    return kind == kVoice2 || kind == kVoice3 ? thirds_of(steps) : steps;
}
constexpr bool steps_long(int kind) { return kind != kDrums && kind != kVoice; }   // (those two: a sound's own length, not steps)
constexpr int note_length_of(int steps) { return note_code(kVoice3, steps * 4); }
constexpr int note_length_v25(int steps) { return steps <= 16 ? (steps < 1 ? 1 : steps) : 16 + (steps - 16 + 2) / 3 > 32 ? 32 : 16 + (steps - 16 + 2) / 3; }
// The voices' envelope (SON A ATTAQUE, B RELACHE, 0-10): 5 ms to half a second up; 10 ms to 2 s down.
constexpr float voice_attack(float a) { return 0.004f + 2.0f * a * a; }    // a 0 to 1 (SON A): 4 ms to 2 s
constexpr float voice_release(float r) { return 0.01f + 4.0f * r * r; }   // r 0 to 1 (SON B): 10 ms to 4 s (a quarter: 0.26 s)
// As they started before version 19 (DUREE 1-10, GAIN 0-10, PAN +-5).
constexpr int kParamStartV18[kTrackCount][kParamCount] = {
    {0, 5, 100, 32, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 32}, {0, 3, 40, 32, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 32}, {0, 5, 100, 32, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 32},
    {0, 8, 55, 26, 6, 16, 0, 0, 0, 8, 0, 0, 0, 0, 32}, {0, 2, 70, 29, 6, 10, 0, 0, 0, 8, 0, 0, 0, 0, 32},
    {0, 5, 100, 32, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 32}, {0, 10, 100, 32, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 32}};
// Before version 15 those went 0 to 10, and the settings started so.
constexpr int kAmountMaxV14 = 10;
constexpr int kParamStartV14[kTrackCount][kParamsV13] = {
    {0, 5, 100, 10, 0, 0, 0, 0, 0}, {0, 3, 40, 10, 0, 0, 0, 0, 0}, {0, 5, 100, 10, 0, 0, 0, 0, 0},
    {0, 8, 55, 8, 2, 5, 0, 0, 0}, {0, 2, 70, 9, 2, 3, 0, 0, 0},
    {0, 5, 100, 10, 0, 0, 0, 0, 0}, {0, 10, 100, 10, 0, 0, 0, 0, 0}};
constexpr bool is_amount(int p) { return p == 3 || p == 4 || p == 5 || p == 6 || p == 7; }   // those
constexpr int kNoMovement = -128;
// Version 29 (simon: notes, track, master apart): what a note carries is on its step, the track's knob acts over it.
// HAUTEUR: a note's own pitch, in semitones over the track's HAUTEUR (an octave played: 12 a notch), never an
// automation; the track's HAUTEUR transposes every note. (Version 28 kept octaves as marks, kOctaveMarkV28 + octaves.)
constexpr int kOctaveMarkV28 = 100;
constexpr bool is_octave_mark_v28(int m) { return m >= kOctaveMarkV28 - 3 && m <= kOctaveMarkV28 + 3; }
// Versions 29 to 33 kept a note's octave doubled in its HAUTEUR movement, outside +-24: its pitch + 50 = the octave above
// too, - 50 the octave below, - 100 both. Bits: 1 above, 2 below. (Since: the octave pages, to_v34.)
constexpr int pitch_bits(int m) {
    return m >= 26 && m <= 74 ? 1 : m <= -26 && m >= -74 ? 2 : m <= -76 && m >= -124 ? 3 : 0;
}
constexpr int pitch_plain(int m) {   // its pitch (kNoMovement stays)
    return pitch_bits(m) == 1 ? m - 50 : pitch_bits(m) == 2 ? m + 50 : pitch_bits(m) == 3 ? m + 100 : m;
}
// What a note carries on its step (its pitch over HAUTEUR, length, force): never an automation, the track's knob acts over it.
constexpr bool note_param(int p) { return p == 0 || p == 1 || p == 3; }   // kPitch, kLength, kVelocity
// The octave pages (simon 22 Dec: OCTAVE shows the grid an octave at a time): on a pad or piano track a step of a line
// holds up to 5 notes, one a page, -2 to 2 octaves from the line's own, each with its own HAUTEUR, DUREE and FORCE. Page 0's
// are the note movements of always; the others' have lanes of their own, after a mask of the pages with a note (bit 0: -2;
// kNoMovement: page 0 alone). The other tracks: one note a step, its octave in its HAUTEUR.
constexpr int kPageMax = 2, kNotePages = 2 * kPageMax + 1, kPageLanes = 1 + (kNotePages - 1) * 3;
constexpr int kAnyPage = 99;                       // the note there is (page 0's first)
constexpr int kNoteLane[4] = {0, 1, -1, 2};        // kPitch, kLength, kVelocity among a page's three
constexpr int page_lane(int page, int p) { return 1 + 3 * (page < 0 ? page + kPageMax : page + kPageMax - 1) + kNoteLane[p]; }   // (page not 0)
// How loud a pad hit sounds, from its velocity (1 to 127): a wide curve, so a soft touch is really soft (6 %) and
// a hard one full; FORCE 10 on its step is the same as a hit at 127.
inline float pad_level(int velocity) {
    // Full force from a firm hit already (velocity 96), straight up from a light touch (simon: had to hit hard).
    const float x = float(velocity < 0 ? 0 : velocity > 96 ? 96 : velocity) * (1.0f / 96.0f);
    return 0.1f + 0.9f * x;
}

// The bass and the voice have one set of settings each, kept on row 0; each drum has its own.
constexpr int settings_row(int track, int row) { return track == kDrums ? row : 0; }
// TRK 2, 3 and 4 (the bass's, the pad's and the piano's slots) are free: each plays the bass, the pad or the piano
// engine (its kind), with its own voices and settings. The others are always their own kind.
constexpr int kMelodicCount = 3;
constexpr int kMelodic[kMelodicCount] = {kBass, kPad, kPiano};
constexpr int melodic_slot(int t) { return t == kBass ? 0 : t == kPad ? 1 : t == kPiano ? 2 : -1; }
// The voices' pads share the track's settings but for these, each pad its own: VOLUME (kDrumGain), DEBUT, FIN (of
// what it plays: SPLIT its slice, KEY the sound, LOOPER its loop), ENVERS, HAUTEUR (kDrumPan: a correction, +-4 semitones,
// own_tune, on top of the track's). A setting's row: the drum's, the pad's for those, else row 0.
//
// Two lanes only the drums' mix used (GRAVE, AIGU) are, on a voice, what one of its notes has of its own (a STEP held, page B, simon):
// never a setting of the track, nothing there without a movement.
//   SPLIT, REPETE: kOwnA ROULE and ACCELERE (as kRoll keeps them), kOwnB DUREE ROUL and PENTE together (own_roll).
//   KEY, MATIERE: kOwnA GRAIN, kOwnB NUAGE. LOOPER, LECTURE: kOwnA BEGAIE (0 to 5: off, a half to a 32nd), kOwnB ROBOT.
constexpr int kOwnA = kDrumLow, kOwnB = kDrumHigh;
constexpr bool voice_own(int track, int p) { return is_voice(track) && (p == kOwnA || p == kOwnB); }
constexpr int kOwnSlopes = 7;              // PENTE: 7 either way
constexpr int own_roll(int steps, int slope) { return (steps - 1) * (2 * kOwnSlopes + 1) + slope + kOwnSlopes - 120; }
constexpr int own_steps(int v) { return v == kNoMovement ? 1 : (v + 120) / (2 * kOwnSlopes + 1) + 1; }
constexpr int own_slope(int v) { return v == kNoMovement ? 0 : (v + 120) % (2 * kOwnSlopes + 1) - kOwnSlopes; }
static_assert(own_roll(1, -7) == -120 && own_roll(16, 7) == 119 && own_steps(own_roll(16, -7)) == 16 && own_slope(own_roll(5, -3)) == -3);
constexpr bool loop_own(int p) { return p == kDrumGain || p == kDrumPan || p == kReverse || p == kStart || p == kEnd || p == kOwnA || p == kOwnB; }
constexpr int param_row(int track, int row, int p) { return track == kDrums || (is_voice(track) && loop_own(p)) ? row : 0; }
// Where a step's movement is kept (version 31): a note's own HAUTEUR, DUREE, FORCE on its line on every track, so each
// note of a chord keeps its own (simon); the other settings as param_row.
constexpr int move_row(int track, int row, int p) { return note_param(p) ? row : param_row(track, row, p); }

// The voice's notes in MELODY mode, in semitones from the recording's own pitch (row 5): the bass's scale.
constexpr int kVoiceNotes[kRows] = {-12, -9, -7, -5, -2, 0, 3, 5};
constexpr int kVoicePolyphony = 8;   // the LOOPER: its 8 loops at once

// The pad's and the piano's notes: the bass's scale, an octave and two higher.
constexpr int kPadNotes[kRows] = {48, 51, 53, 55, 58, 60, 63, 65};
constexpr int kPianoNotes[kRows] = {60, 63, 65, 67, 70, 72, 75, 77};

// Each track's SON settings (F8, its own page): four, 0 to 32 (0 to 10 before version 19), for the whole song (not
// per step). 16 is as made.
//   - Drums: TON (the kit's pitch), LONGUEUR (how long they ring), ABIME (how broken CRUNCH gets), MONTEE (ROULE dying away or swelling).
//   - Bass: TON, GLISSE (glide time), DUR (GRAS's strength), WAH (how long its sweep lasts).
//   - Pad: ATTAQUE, RELACHE, VITESSE (VAGUE's), SENS (ARPEGE: below 5 downwards).
//   - Piano: BRILLANT, RELACHE, VITESSE (TREMOLO's), SENS (ARPEGE).
//   - Voices 1, 2: ATTAQUE, DOUCEUR, TAILLE (the grains'), HAUTEUR (NUAGE's pitch scatter).
//   - Voice 3: DEBUT (where in its sound notes start), BOUCLE (0 off; else where the held note sweeps back and
//     forth), DOUCEUR, VOIX (ROBOT's tone).
constexpr int kSoundSettings = 4;
// SON's second block (DOWN): COMPRESSE, DISTO, ECRASE, RADIO, 0 (off) to 32, on the drums and TRK 2-4 (by tone_slot).
constexpr int kToneSettings = 4, kToneTracks = 4;
constexpr int kToneSlots = kTrackCount;    // (version 24: the voices too, slots 4 to 6)
enum Tone : int { kToneComp, kToneDrive, kToneCrush, kToneRadio };
constexpr int tone_slot(int t) { return t == 0 ? 0 : t == 1 ? 1 : t == 3 ? 2 : t == 4 ? 3 : t == 2 ? 4 : t == 5 ? 5 : t == 6 ? 6 : -1; }
constexpr int kSoundMax = 127;
constexpr int kSoundStartV25[kTrackCount][kSoundSettings] = {
    {16, 16, 16, 16}, {16, 16, 16, 16}, {0, 4, 16, 0}, {16, 16, 16, 16}, {16, 16, 16, 16}, {0, 8, 16, 16}, {0, 4, 16, 0}};
constexpr int kSoundStart[kTrackCount][kSoundSettings] = {
    {64, 64, 64, 64}, {0, 64, 64, 127}, {0, 0, 64, 0}, {64, 40, 64, 0}, {64, 64, 64, 0}, {0, 32, 64, 64}, {0, 16, 64, 0}};   // (pad, piano: SON 4 = OCTAVE ARP, 0 = 1 octave; SPLIT: RELACHE 0, no tail; pad: RELACHE 40, chords apart, simon; bass: BALAYE in its middle)
constexpr int kSoundStartV18[kTrackCount][kSoundSettings] = {
    {5, 5, 5, 5}, {5, 5, 5, 5}, {5, 5, 5, 0}, {5, 5, 5, 5}, {5, 5, 5, 5}, {0, 0, 5, 5}, {0, 10, 3, 3}};

// The global effects (F7, EFFETS), on the whole mix, recordable per step as the rest: FILTRE (-10 dark to 10 thin),
// TRITURE (a grinder in time: bits of the song again, backwards, slowed; right in the song's place, left added to it, quietly), BEGAIE (a stutter), DUB (the whole mix into the echo, which keeps repeating).
// Also the scale (GAMME) and its key (NOTE), which the bass, pad, piano and the voices' MELODY play in: recorded per
// step, they change chords. The rows are the scale's degrees, so notes already written follow it.
// Version 19: four more, to master the whole mix: COMPRESSEUR (0 off to 32: the loud and the soft closer, louder),
// LIMITEUR (0 to 32: pushed harder into the limiter, louder still), GRAVE and AIGU (-12 to 12 dB, shelves).
enum Master : int { kMasterFilter, kMasterCrush, kMasterStutter, kMasterDub, kMasterScale, kMasterKey,
                    kMasterComp, kMasterLimit, kMasterLow, kMasterHigh, kMasterCount,
                    // Version 23 (kept apart in the song): ARPEGE (28-31: REPETE; free since 32, the name kMasterArp
                    // kept); DUREE, every note's length
                    // (0 as written, else steps added or taken off: length_quarters).
                    kMasterArp = kMasterCount, kMasterLength,
                    // Version 24: VOYELLE (a talking filter, A E I O U), HAUTEUR (every note, -12 to 12 semitones),
                    // RADIO (the mix through a small speaker), VINYLE (crackles and hiss), ROBOT (a ring modulator).
                    kMasterVowel, kMasterTranspose, kMasterRadio, kMasterVinyl, kMasterCombNote, kMasterVerbSize, kMasterVerbTone,   // (kMasterStutter is PEIGNE; version 32: NOTE PEIGNE, POMPE's old place)
                    // (VIT POMPE's old place: free since version 32)
                    kMasterSpare,
                    kMasterAll };
// NOTE PEIGNE: the note of the song's GAMME the comb rings on, from its NOTE (0) an octave down to an octave up (simon): 5 to 8
// notes an octave (Groove::comb_octave).
constexpr int kCombOctave = 8;
constexpr int kMoreMasters = 16;          // room kept in the song for the settings after kMasterCount
constexpr int kMasterLengthStartV35 = 16;   // (DUREE before version 36: 16 as written)
constexpr int kOldMasters = 4;            // version 11: no scale or key
constexpr int kMastersV18 = 6;            // versions 12 to 18: no mastering
constexpr int kMasterMin[kMasterAll] = {-64, -127, 0, 0, 0, 0, 0, 0, -12, -12, 0, -kLengthAddMax, 0, -12, 0, 0, -kCombOctave, 0, 0, 0};   // (before version 19: -10 to 10, 0 to 10)
constexpr int kMasterMax[kMasterAll] = {64, 127, 127, Dub::kMost, 10, 11, 127, 127, 12, 12, 127, kLengthAddMax, 127, 12, 127, 127, kCombOctave, 127, 127, 0};   // (0-32, FILTRE +-16 before version 26)
// The master settings that went 0-32 (FILTRE +-16) before version 26, and now go further.
constexpr bool master_scaled(int p) { return p != kMasterScale && p != kMasterKey && p != kMasterLow && p != kMasterHigh && p != kMasterLength && p != kMasterTranspose; }
// A song setting as a new song has it (the song's reverb: its TAILLE and TON half way).
constexpr int master_start(int p) { return p == kMasterVerbSize || p == kMasterVerbTone ? 64 : 0; }
constexpr int master_start_v25(int p) { return p == kMasterLength ? kMasterLengthStartV35 : p == kMasterVerbSize || p == kMasterVerbTone ? 16 : 0; }
// The scales, as semitones above the key, a row each (row 0 the lowest): PENTA MINEUR (as made), PENTA MAJEUR,
// MAJEUR, MINEUR, BLUES, DORIEN, JAPON (in sen); then (simon 21 Dec) MINEUR HARMONIQUE, MIXOLYDIEN, ORIENT (double harmonic).
constexpr int kScaleCount = 10;
// GAMME's last value, PERSO: the player's own 8 notes (Groove::perso_), each block's. A pad moved on a track makes it
// from the scale heard, so the other tracks play on as they were; a scale chosen again: every pad is on it.
constexpr int kScalePerso = kScaleCount, kScaleAll = kScaleCount + 1;
static_assert(kMasterMax[kMasterScale] == kScalePerso, "GAMME: one value a scale, then PERSO");
constexpr int kPersoFrom = 2;             // PERSO is kept as what each pad is moved from MAJEUR (all 0: MAJEUR)
constexpr int kPadMoveMax = 24;           // two octaves either way
constexpr int kScales[kScaleCount][8] = {
    {0, 3, 5, 7, 10, 12, 15, 17}, {0, 2, 4, 7, 9, 12, 14, 16}, {0, 2, 4, 5, 7, 9, 11, 12}, {0, 2, 3, 5, 7, 8, 10, 12},
    {0, 3, 5, 6, 7, 10, 12, 15}, {0, 2, 3, 5, 7, 9, 10, 12}, {0, 1, 5, 7, 10, 12, 13, 17},
    {0, 2, 3, 5, 7, 8, 11, 12}, {0, 2, 4, 5, 7, 9, 10, 12}, {0, 1, 4, 5, 7, 8, 11, 12}};
// The key as semitones from C: DO to FA# up, SOL to SI down (so the notes stay near where they were).
constexpr int key_shift(int key) { return key <= 6 ? key : key - 12; }
// Each track's instruments, in the order OK goes through them (the voices have one: OK is CHOP / MELODY there).
enum DrumKit : int { kKitElectro, kKitTechno, kKitBip, kKitAnalog, kKitPercussion, kKitNature, kKitAcoustic, kKitCount };
enum BassModel : int { kBassSynth, kBassAcid, kBassSoft, kBassPluck, kBassUpright, kBassTuba, kBassChip, kBassModelCount };   // (8B BASSE: last in the lists)
// The piano track (TRK 3): what is struck, a short attack; the pad track (TRK 4): what is held, a long one.
enum PadModel : int { kPadPad, kPadStrings, kPadCello, kPadOrgan, kPadChoir, kPadFlute, kPadShaku, kPadClarinet, kPadOboe, kPadSax, kPadChip, kPadModelCount };   // (8 BITS last)
enum PianoModel : int { kPianoAcoustic, kPianoRhodes, kPianoCymbalum, kPianoBells, kPianoMarimba, kPianoKalimba, kPianoGuitar, kPianoChip, kPianoModelCount };   // (8B PIANO last)
// Before version 14 the piano's were RHODES, CLOCHES, MARIMBA, KALIMBA: where they are now.
constexpr int kPianoBefore14[4] = {kPianoRhodes, kPianoBells, kPianoMarimba, kPianoKalimba};
constexpr int kInstrumentCount[kTrackCount] = {kKitCount, kBassModelCount, 1, kPadModelCount, kPianoModelCount, 1, 1};
constexpr int kVolumeStart = 103, kVolumeMax = 127, kVolumeStartV25 = 26, kEchoTimeStart = 72;   // volume 0-32; TPS DELAI 1-127, DUB's times (72: a dotted eighth)
// TPS DELAI over 127: whole sixteenths of a song from before version 35 that DUB's times don't name (128 + 5, 7, 9-12),
// kept as they sounded until the knob is turned.
constexpr int kEchoWhole = 128, kEchoWholeMax = 12;
constexpr int kVolumeStartV18 = 8;   // (0-10 before version 19)

// Everything a groove is, as kept on the card (Groove::save_to, load_from).
struct Song {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamCount];
    int8_t movements[kTrackCount][kRows][kParamCount][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];         // voices 2 and 3 (voice_mode is the first's)
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMasterCount];
    int8_t master_movements[kMasterCount][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];              // each track's instrument (0, the first, before)
    uint8_t mutes;                                 // a bit per track muted (FX + TRK)
    int8_t track_volume[kTrackCount], track_pan[kTrackCount];
    int8_t volume_movements[kTrackCount][kMaxSteps], pan_movements[kTrackCount][kMaxSteps];
    int8_t octaves[kTrackCount];                   // each track's octave (the black buttons), 0 as made
    int8_t track_eq[2][kTrackCount];               // GRAVE and AIGU (dB), 0 flat
    int8_t eq_movements[2][kTrackCount][kMaxSteps];
    uint8_t mute_set[kMaxSteps], mute_on[kMaxSteps];   // ON / OFF recorded on the song's steps: a bit per track
    uint8_t kinds[kTrackCount];                    // each track's engine + 1 (0: its own, as before)
    uint8_t drum_kits[kRows], drum_sounds[kRows];  // each drum pad's own kit and drum, + 1 (0: as the kit makes it)
    int8_t tones[kToneTracks][kToneSettings];      // SON's second block (drums, TRK 2-4), 0 off as before
    uint8_t split_cuts[kRows];                     // SPLIT's cuts moved by hand: where, 1-255 of its length (0: found)
    uint8_t spare[48 - kTrackCount - 3 * kRows - kToneTracks * kToneSettings];   // zeros: room for what comes next
    int8_t tone_movements[kToneTracks][kToneSettings][kMaxSteps];   // (version 21) SON's 4 below on the song's steps
    // (version 22) Each row, in each bar: how many steps it goes round (1-16) and how many a bar holds (1-16: 12,
    // triplets). 0: an older song, worked out from lengths and steps_per_bar on loading.
    uint8_t counts[kTrackCount][kRows][kBars], stretches[kTrackCount][kRows][kBars];
    // (version 23) the song's ARPEGE and DUREE, less their start (0: as made), and on the song's steps (+1, 0: none)
    int8_t more_master[kMoreMasters];
    int8_t more_master_movements[kMoreMasters - 1][kMaxSteps];
    // GAMME PERSO of this block (Groove::perso_), in the last of those rows, never used: 0 in every song before, which
    // is no pad moved. Same size and same version: an EasyDAW without it still opens the song (PERSO is ORIENT there).
    int8_t pads[1 + kTrackCount][kRows];
    // (version 24) COMPRESSE, DISTO, ECRASE, RADIO on the three voices, as on the other tracks
    int8_t voice_tones[kTrackCount - kToneTracks][kToneSettings];
    int8_t voice_tone_movements[kTrackCount - kToneTracks][kToneSettings][kMaxSteps];
    // (version 30) the kit's knobs (no drum held): over each drum's own setting (added), never erasing it
    int8_t drum_kit[kParamCount];
    // (version 34) the octave pages of TRK 2-4 (Groove::Pattern::page_mv_). Last: an older file is all that comes before (its size: a multiple of 4).
    alignas(4) int8_t pages[3][kRows][kPageLanes][kMaxSteps];
};
constexpr uint32_t kSongBytesV33 = __builtin_offsetof(Song, pages);
// Version 23: the song's ARPEGE and DUREE only after kMasterCount, no COMPRESSE... on the voices.
struct SongV23 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamCount];
    int8_t movements[kTrackCount][kRows][kParamCount][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];         // voices 2 and 3 (voice_mode is the first's)
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMasterCount];
    int8_t master_movements[kMasterCount][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];              // each track's instrument (0, the first, before)
    uint8_t mutes;                                 // a bit per track muted (FX + TRK)
    int8_t track_volume[kTrackCount], track_pan[kTrackCount];
    int8_t volume_movements[kTrackCount][kMaxSteps], pan_movements[kTrackCount][kMaxSteps];
    int8_t octaves[kTrackCount];                   // each track's octave (the black buttons), 0 as made
    int8_t track_eq[2][kTrackCount];               // GRAVE and AIGU (dB), 0 flat
    int8_t eq_movements[2][kTrackCount][kMaxSteps];
    uint8_t mute_set[kMaxSteps], mute_on[kMaxSteps];   // ON / OFF recorded on the song's steps: a bit per track
    uint8_t kinds[kTrackCount];                    // each track's engine + 1 (0: its own, as before)
    uint8_t drum_kits[kRows], drum_sounds[kRows];  // each drum pad's own kit and drum, + 1 (0: as the kit makes it)
    int8_t tones[kToneTracks][kToneSettings];      // SON's second block (drums, TRK 2-4), 0 off as before
    uint8_t spare[48 - kTrackCount - 2 * kRows - kToneTracks * kToneSettings];   // zeros: room for what comes next
    int8_t tone_movements[kToneTracks][kToneSettings][kMaxSteps];   // (version 21) SON's 4 below on the song's steps
    // (version 22) Each row, in each bar: how many steps it goes round (1-16) and how many a bar holds (1-16: 12,
    // triplets). 0: an older song, worked out from lengths and steps_per_bar on loading.
    uint8_t counts[kTrackCount][kRows][kBars], stretches[kTrackCount][kRows][kBars];
    // (version 23) the song's ARPEGE and DUREE, less their start (0: as made), and on the song's steps (+1, 0: none)
    int8_t more_master[2];
    int8_t more_master_movements[2][kMaxSteps];
};
// Version 22: shortcuts (unused since), no ARPEGE nor DUREE for the whole song.
struct SongV22 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamCount];
    int8_t movements[kTrackCount][kRows][kParamCount][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];         // voices 2 and 3 (voice_mode is the first's)
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMasterCount];
    int8_t master_movements[kMasterCount][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];              // each track's instrument (0, the first, before)
    uint8_t mutes;                                 // a bit per track muted (FX + TRK)
    int8_t track_volume[kTrackCount], track_pan[kTrackCount];
    int8_t volume_movements[kTrackCount][kMaxSteps], pan_movements[kTrackCount][kMaxSteps];
    int8_t octaves[kTrackCount];                   // each track's octave (the black buttons), 0 as made
    int8_t track_eq[2][kTrackCount];               // GRAVE and AIGU (dB), 0 flat
    int8_t eq_movements[2][kTrackCount][kMaxSteps];
    uint8_t mute_set[kMaxSteps], mute_on[kMaxSteps];   // ON / OFF recorded on the song's steps: a bit per track
    uint8_t kinds[kTrackCount];                    // each track's engine + 1 (0: its own, as before)
    uint8_t drum_kits[kRows], drum_sounds[kRows];  // each drum pad's own kit and drum, + 1 (0: as the kit makes it)
    int8_t tones[kToneTracks][kToneSettings];      // SON's second block (drums, TRK 2-4), 0 off as before
    uint8_t spare[48 - kTrackCount - 2 * kRows - kToneTracks * kToneSettings];   // zeros: room for what comes next
    int8_t tone_movements[kToneTracks][kToneSettings][kMaxSteps];   // (version 21) SON's 4 below on the song's steps
    // (version 22) Each row, in each bar: how many steps it goes round (1-16) and how many a bar holds (1-16: 12,
    // triplets). 0: an older song, worked out from lengths and steps_per_bar on loading.
    uint8_t counts[kTrackCount][kRows][kBars], stretches[kTrackCount][kRows][kBars];
    int8_t macros[kTrackCount + 1][4];             // unused (the old shortcuts): kept so the file keeps its layout
};
// Version 21: each row's steps by its length and steps per bar (no counts per bar), no macros.
struct SongV21 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamCount];
    int8_t movements[kTrackCount][kRows][kParamCount][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];         // voices 2 and 3 (voice_mode is the first's)
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMasterCount];
    int8_t master_movements[kMasterCount][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];              // each track's instrument (0, the first, before)
    uint8_t mutes;                                 // a bit per track muted (FX + TRK)
    int8_t track_volume[kTrackCount], track_pan[kTrackCount];
    int8_t volume_movements[kTrackCount][kMaxSteps], pan_movements[kTrackCount][kMaxSteps];
    int8_t octaves[kTrackCount];                   // each track's octave (the black buttons), 0 as made
    int8_t track_eq[2][kTrackCount];               // GRAVE and AIGU (dB), 0 flat
    int8_t eq_movements[2][kTrackCount][kMaxSteps];
    uint8_t mute_set[kMaxSteps], mute_on[kMaxSteps];   // ON / OFF recorded on the song's steps: a bit per track
    uint8_t kinds[kTrackCount];                    // each track's engine + 1 (0: its own, as before)
    uint8_t drum_kits[kRows], drum_sounds[kRows];  // each drum pad's own kit and drum, + 1 (0: as the kit makes it)
    int8_t tones[kToneTracks][kToneSettings];      // SON's second block (drums, TRK 2-4), 0 off as before
    uint8_t spare[48 - kTrackCount - 2 * kRows - kToneTracks * kToneSettings];   // zeros: room for what comes next
    int8_t tone_movements[kToneTracks][kToneSettings][kMaxSteps];   // (version 21) SON's 4 below on the song's steps
};
// Version 20: SON's second block not recordable on the steps.
struct SongV20 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamCount];
    int8_t movements[kTrackCount][kRows][kParamCount][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];         // voices 2 and 3 (voice_mode is the first's)
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMasterCount];
    int8_t master_movements[kMasterCount][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];              // each track's instrument (0, the first, before)
    uint8_t mutes;                                 // a bit per track muted (FX + TRK)
    int8_t track_volume[kTrackCount], track_pan[kTrackCount];
    int8_t volume_movements[kTrackCount][kMaxSteps], pan_movements[kTrackCount][kMaxSteps];
    int8_t octaves[kTrackCount];                   // each track's octave (the black buttons), 0 as made
    int8_t track_eq[2][kTrackCount];               // GRAVE and AIGU (dB), 0 flat
    int8_t eq_movements[2][kTrackCount][kMaxSteps];
    uint8_t mute_set[kMaxSteps], mute_on[kMaxSteps];   // ON / OFF recorded on the song's steps: a bit per track
    uint8_t kinds[kTrackCount];                    // each track's engine + 1 (0: its own, as before)
    uint8_t drum_kits[kRows], drum_sounds[kRows];  // each drum pad's own kit and drum, + 1 (0: as the kit makes it)
    int8_t tones[kToneTracks][kToneSettings];      // SON's second block (drums, TRK 2-4), 0 off as before
    uint8_t spare[48 - kTrackCount - 2 * kRows - kToneTracks * kToneSettings];   // zeros: room for what comes next
};
// Version 19: no DEBUT, FIN (kStart, kEnd) for the LOOPER's loops.
struct SongV19 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamsV19];
    int8_t movements[kTrackCount][kRows][kParamsV19][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];         // voices 2 and 3 (voice_mode is the first's)
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMasterCount];
    int8_t master_movements[kMasterCount][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];              // each track's instrument (0, the first, before)
    uint8_t mutes;                                 // a bit per track muted (FX + TRK)
    int8_t track_volume[kTrackCount], track_pan[kTrackCount];
    int8_t volume_movements[kTrackCount][kMaxSteps], pan_movements[kTrackCount][kMaxSteps];
    int8_t octaves[kTrackCount];                   // each track's octave (the black buttons), 0 as made
    int8_t track_eq[2][kTrackCount];               // GRAVE and AIGU (dB), 0 flat
    int8_t eq_movements[2][kTrackCount][kMaxSteps];
    uint8_t mute_set[kMaxSteps], mute_on[kMaxSteps];   // ON / OFF recorded on the song's steps: a bit per track
    uint8_t spare[48];                             // zeros: room for what comes next without a new version
};
// Version 18: no mastering (the four global effects after GAMME), every setting 0-10 (but the amounts).
struct SongV18 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamsV19];
    int8_t movements[kTrackCount][kRows][kParamsV19][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];         // voices 2 and 3 (voice_mode is the first's)
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMastersV18];
    int8_t master_movements[kMastersV18][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];              // each track's instrument (0, the first, before)
    uint8_t mutes;                                 // a bit per track muted (FX + TRK)
    int8_t track_volume[kTrackCount], track_pan[kTrackCount];
    int8_t volume_movements[kTrackCount][kMaxSteps], pan_movements[kTrackCount][kMaxSteps];
    int8_t octaves[kTrackCount];                   // each track's octave (the black buttons), 0 as made
    int8_t track_eq[2][kTrackCount];               // GRAVE and AIGU (dB), 0 flat
    int8_t eq_movements[2][kTrackCount][kMaxSteps];
    uint8_t mute_set[kMaxSteps], mute_on[kMaxSteps];   // ON / OFF recorded on the song's steps: a bit per track
    uint8_t spare[48];                             // zeros: room for what comes next without a new version
};
// Version 17: no drum mix (GAIN, PAN, GRAVE, AIGU per drum).
struct SongV17 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamsV13];
    int8_t movements[kTrackCount][kRows][kParamsV13][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];       
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMastersV18];
    int8_t master_movements[kMastersV18][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];            
    uint8_t mutes;                               
    int8_t track_volume[kTrackCount], track_pan[kTrackCount];
    int8_t volume_movements[kTrackCount][kMaxSteps], pan_movements[kTrackCount][kMaxSteps];
    int8_t octaves[kTrackCount];                 
    int8_t track_eq[2][kTrackCount];             
    int8_t eq_movements[2][kTrackCount][kMaxSteps];
    uint8_t mute_set[kMaxSteps], mute_on[kMaxSteps]; 
    uint8_t spare[48];                           
};
// Version 16: no ON / OFF on the steps (all else as now).
struct SongV16 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamsV13];
    int8_t movements[kTrackCount][kRows][kParamsV13][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMastersV18];
    int8_t master_movements[kMastersV18][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];
    uint8_t mutes;
    int8_t track_volume[kTrackCount], track_pan[kTrackCount];
    int8_t volume_movements[kTrackCount][kMaxSteps], pan_movements[kTrackCount][kMaxSteps];
    int8_t octaves[kTrackCount];
    int8_t track_eq[2][kTrackCount];
    int8_t eq_movements[2][kTrackCount][kMaxSteps];
    uint8_t spare[48];
};
// Version 14 and 15: no GRAVE or AIGU (15: the same as 14, its amounts 0 to 32).
struct SongV15 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamsV13];
    int8_t movements[kTrackCount][kRows][kParamsV13][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMastersV18];
    int8_t master_movements[kMastersV18][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];
    uint8_t mutes;
    int8_t track_volume[kTrackCount], track_pan[kTrackCount];
    int8_t volume_movements[kTrackCount][kMaxSteps], pan_movements[kTrackCount][kMaxSteps];
    int8_t octaves[kTrackCount];
    uint8_t spare[48];
};
constexpr int kOctaveMax = 2;                      // two octaves down or up
constexpr uint32_t kSongMagic = 0x45445731u;   // "EDW1"
constexpr uint32_t kSongVersion = 39;   // 39: SHAKU after FLUTE (to_v39)
constexpr uint32_t kSongVersionV38 = 38;   // 38: CONTREBAS' CLAQUE is ARCHET, from a slow bow to plucked (to_v38)
constexpr uint32_t kSongVersionV37 = 37;   // 37: VIOLONCELLE after CORDES (to_v37)
constexpr uint32_t kSongVersionV36 = 36;   // 36: DUREE in steps added or taken off, NOTE PEIGNE an octave each way (to_v36)
constexpr uint32_t kSongVersionV35 = 35;   // 35: TPS DELAI free, on DUB's times (to_v35)
constexpr uint32_t kSongVersionV34 = 34;   // 34: the octave pages (to_v34)
constexpr uint32_t kSongVersionV33 = 33;   // 33: DUB a time (0 off, the beat's times named on the way: to_v33)
constexpr uint32_t kSongVersionV32 = 32;   // 32: POMPE and REPETE gone, NOTE PEIGNE in POMPE's place (to_v32)
constexpr uint32_t kSongVersionV31 = 31;   // 31: a note's HAUTEUR DUREE FORCE on its own line, each note of a chord its own (to_v31)
constexpr uint32_t kSongVersionV30 = 30;   // 30: the drum kit's knobs over each drum's (to_v30)
constexpr uint32_t kSongVersionV29 = 29;   // 29: DUREE a multiplier over the notes' (to_v29)
constexpr uint32_t kSongVersionV28 = 28;   // 28: a voice pad's HAUTEUR +-1 semitone, fine; GLOBAL ARPEGE -> REPETE (to_v28)
constexpr uint32_t kSongVersionV27 = 27;   // 27: TRK 2-4 FILTRE is the track's analog filter (open at 100: to_v27)
constexpr uint32_t kSongVersionV26 = 26;   // 26: most settings 0-127, pans and HAUTEUR -64..64 (to_v26); 25: the voices' DEBUT, FIN fine, DUREE in steps (KEY, LOOPER), SON A-B envelope
constexpr uint32_t kSongVersionV25 = 25;   // what to_v25() gives, made 26 by to_v26()
constexpr uint32_t kSongVersionV24 = 24;   // what the older songs' upgrades give, made version 25 by to_v25()   // 15: amounts 0-32; 16: GRAVE, AIGU; 17: ON / OFF on the steps; 18: drum mix;
                                        // 19: every setting 0-32 (pans +-16); 20: the LOOPER's DEBUT, FIN
// Each track's VOLUME (0-32, 26 as made) and PAN (-16 left to 16 right), on the song's steps as the global effects.
constexpr int kTrackVolumeStart = 80, kTrackVolumeMax = 127, kTrackVolumeStartV25 = 26, kPanMax = 64;
constexpr int kTrackVolumeStartV18 = 8;   // (0-10 and +-5 before version 19)
// The base screen's knobs: VOLUME, PAN, GRAVE and AIGU (decibels of a low and a high shelf).
enum Mix : int { kMixVolume, kMixPan, kMixLow, kMixHigh, kMixCount };
constexpr int kEqMax = 12;
constexpr int kMixMin[kMixCount] = {0, -kPanMax, -kEqMax, -kEqMax};
constexpr int kMixMax[kMixCount] = {kTrackVolumeMax, kPanMax, kEqMax, kEqMax};

// Version 13: no track volume or pan.
struct SongV13 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamsV13];
    int8_t movements[kTrackCount][kRows][kParamsV13][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMastersV18];
    int8_t master_movements[kMastersV18][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];
    uint8_t mutes;
    uint8_t spare[55];
};

// Version 12: no ENVERS.
struct SongV12 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamsV12];
    int8_t movements[kTrackCount][kRows][kParamsV12][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kMastersV18];
    int8_t master_movements[kMastersV18][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t instruments[kTrackCount];
    uint8_t mutes;
    uint8_t spare[55];
};

// Version 11: no scale or key.
struct SongV11 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamsV12];
    int8_t movements[kTrackCount][kRows][kParamsV12][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];
    int8_t sounds[kTrackCount][kSoundSettings];
    int8_t master[kOldMasters];
    int8_t master_movements[kOldMasters][kMaxSteps];
    uint8_t volume, echo_time;
    uint8_t spare[64];
};

// Version 10: no SON settings, global effects, volume or echo time.
struct SongV10 {
    uint32_t magic, version;
    uint16_t rows[kTrackCount][kRows][kBars];
    int8_t params[kTrackCount][kRows][kParamsV12];
    int8_t movements[kTrackCount][kRows][kParamsV12][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kTrackCount][kRows];
    uint8_t steps_per_bar[kTrackCount][kRows];
    uint8_t voice_modes[kVoiceTracks - 1];
    uint8_t spare[63];
};

// Version 9: five tracks (one voice).
struct SongV9 {
    uint32_t magic, version;
    uint16_t rows[kFiveTracks][kRows][kBars];
    int8_t params[kFiveTracks][kRows][kParamsV12];
    int8_t movements[kFiveTracks][kRows][kParamsV12][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kFiveTracks][kRows];
    uint8_t steps_per_bar[kFiveTracks][kRows];
    uint8_t spare[65];
};

// Version 8: no FX settings.
struct SongV8 {
    uint32_t magic, version;
    uint16_t rows[kFiveTracks][kRows][kBars];
    int8_t params[kFiveTracks][kRows][kOldParams];
    int8_t movements[kFiveTracks][kRows][kOldParams][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kFiveTracks][kRows];
    uint8_t steps_per_bar[kFiveTracks][kRows];
    uint8_t spare[65];
};

// Version 7: three tracks (drums, bass, voice).
struct SongV7 {
    uint32_t magic, version;
    uint16_t rows[kOldTracks][kRows][kBars];
    int8_t params[kOldTracks][kRows][kOldParams];
    int8_t movements[kOldTracks][kRows][kOldParams][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kOldTracks][kRows];
    uint8_t steps_per_bar[kOldTracks][kRows];
    uint8_t spare[65];
};

// Version 6: no steps per bar (all 16).
struct SongV6 {
    uint32_t magic, version;
    uint16_t rows[kOldTracks][kRows][kBars];
    int8_t params[kOldTracks][kRows][kOldParams];
    int8_t movements[kOldTracks][kRows][kOldParams][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kOldTracks][kRows];
    uint8_t pad[1];
};

// Version 5: one length per track.
struct SongV5 {
    uint32_t magic, version;
    uint16_t rows[kOldTracks][kRows][kBars];
    int8_t params[kOldTracks][kRows][kOldParams];
    int8_t movements[kOldTracks][kRows][kOldParams][kMaxSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t lengths[kOldTracks];
    uint8_t pad[2];
};

// Version 4: one bar of 16 steps per track.
struct SongV4 {
    uint32_t magic, version;
    uint16_t rows[kOldTracks][kRows];
    int8_t params[kOldTracks][kRows][kOldParams];
    int8_t movements[kOldTracks][kRows][kOldParams][kSteps];
    uint8_t swing, tempo, voice_mode;
    uint8_t pad[1];
};

// A Song as an older EasyDAW kept it, read and upgraded so the music kept before is not lost: version 2 had pitch,
// length and filter; version 3 velocity too; both kept the echo and reverb apart, without movements.
template <int Params>
struct OldSong {
    uint32_t magic, version;
    uint16_t rows[kOldTracks][kRows];
    int8_t params[kOldTracks][kRows][Params];
    int8_t movements[kOldTracks][kRows][Params][kSteps];
    uint8_t echo[kOldTracks][kRows], reverb[kOldTracks][kRows];
    uint8_t swing, tempo, voice_mode;
    uint8_t pad[1];
};
using SongV2 = OldSong<3>;
using SongV3 = OldSong<4>;
// False for something that is not a Song of that version.
bool upgrade(const SongV2 &old, Song &song);
bool upgrade(const SongV3 &old, Song &song);
bool upgrade(const SongV4 &old, Song &song);
bool upgrade(const SongV5 &old, Song &song);
bool upgrade(const SongV6 &old, Song &song);
bool upgrade(const SongV7 &old, Song &song);
bool upgrade(const SongV8 &old, Song &song);
bool upgrade(const SongV9 &old, Song &song);
bool upgrade(const SongV10 &old, Song &song);
bool upgrade(const SongV11 &old, Song &song);
bool upgrade(const SongV12 &old, Song &song);
bool upgrade(const SongV13 &old, Song &song);
// An empty Song: no notes, every setting at its start, 100 BPM.
void blank(Song &song, bool v14 = false, bool v18 = false);   // v18: as before version 19 (to upgrade)
bool upgrade(const SongV18 &old, Song &song);
bool upgrade(const SongV21 &old, Song &song);
bool upgrade(const SongV22 &old, Song &song);
bool upgrade(const SongV23 &old, Song &song);
bool upgrade(const SongV20 &old, Song &song);
bool upgrade(const SongV19 &old, Song &song);
void to_v19(Song &song);
void to_v20(Song &song);
void fit_steps(Song &song);   // counts and stretches from lengths and steps per bar (before version 22)   // a song upgraded as far as 19: each loop its ENVERS   // a song upgraded as far as 18: every setting 0-32
bool upgrade(const SongV15 &old, Song &song);   // a version 14 or 15 song
bool upgrade(const SongV16 &old, Song &song);
bool upgrade(const SongV17 &old, Song &song);

// A source's gains into the mix and its two sends, as the last block left them (they glide to the next block's).
struct MixGain {
    float now[6] = {};
    bool set = false;
};

struct Stems;                              // bounce.hpp: each track apart, for the export

struct Airy { float in[7], owed; };                   // the frames from before, on the way from 24 kHz to 48 (groove.cpp)

class Groove {
public:
    Groove();
    bool init();                         // the echo's and the recorded sounds' memory: from the app's init()
    // ---- Blocks: the song is up to 4 blocks of 4 bars, each its own steps and movements (the settings are shared).
    // The live arrays hold one block (block()); the others wait in a store. While playing, the audio context swaps
    // at each 4 bars to the next enabled block; stopped, select_block() puts one there to edit.
    static constexpr int kBlocks = 4;
    int block() const { return live_; }
    bool block_enabled(int b) const { return (mask_ >> b) & 1; }
    int blocks_enabled() const { return (mask_ & 1) + ((mask_ >> 1) & 1) + ((mask_ >> 2) & 1) + ((mask_ >> 3) & 1); }
    // Mode song: the blocks the place leaves out (never the last one left), over the morceau's own ON / OFF.
    void set_place_blocks(uint8_t off) { place_off_ = off; }
    uint32_t playing_mask() const { const uint32_t m = mask_ & ~uint32_t(place_off_); return m ? m : mask_; }
    bool block_plays(int b) const { return (playing_mask() >> b) & 1; }
    // Stopped, or not heard: PLAY will start `bar` bars into the round of its blocks (0: as ever).
    void start_at(int bar);
    int bars_left(int bar) const;                      // playing, at that bar since its start: how many more before the round of its blocks ends
    uint32_t bar_picture(int track, bool last) const;  // the 16 steps with a note, any line: its first bar as it plays, or its last
    uint32_t blocks_serial() const { return serial_; }         // changes with every swap, on / off, copy
    // The blocks that are on play one after the other, each its own length (its longest line's bars); one on: it goes round.
    int song_bars() const;
    int round_bars() const;                            // all of them, once each
    // Mode song (decks.hpp): the tempo this groove plays at while another one plays another song; 0: Enaga's.
    void set_own_tempo(float tempo) { own_tempo_ = tempo; }
    float song_tempo() const { const float t = own_tempo_; return t > 0.0f ? t : enaga::clock::tempo(); }
    // Playing: the block shown is the one to play from the next bar (and the ones on go on from there); stopped: at once.
    void request_block(int b) { if (enaga::clock::running()) pending_ = uint8_t(b); else select_block(b); }
    bool block_requested() const { return pending_ < kBlocks; }
    bool blocks_used() const { return used_; }
    // The sound's own synthesis, on the song's steps like VOLUME and PAN (a value a step: the movements). Each drum's own (row
    // 0-7): TIMBRE (0-127: the sine towards a square), BRUIT (-64..64: the noise darker or brighter), VARIATION (each hit
    // a little different), DISTO. TRK 2-4 (any engine): k 0-3 are SON's four (kept as SON), k 4-11 the engine's own
    // new settings, 0-127, 0 = the sound as it was: bass COULEUR BRILLANCE SUB DETUNE / ATTAQUE RELACHE FORME DISTO RESONANCE,
    // piano DURETE DETUNE TON ATTAQUE DECLIN INHARMONIE BRUIT OCTAVE, pad and the rest BRILLANT DETUNE BRUIT RESONANCE
    // VIBRATO HARMONIQUES PARTIELS OCTAVE (see mod_mix). Their values and the live block's movements: a small file.
    static constexpr int kDrumSynth = 6, kMelodicSynth = 15, kSynthLanes = kRows * kDrumSynth + kMelodicCount * kMelodicSynth;
    // TENSION in 24 notches each way (kept -64 to 64), a kick's or a tom's semitones: what is shown and heard; and the way back, for a knob.
    static constexpr int tension_notch(int v) { return (v * 24 + (v < 0 ? -32 : 32)) / 64; }
    static constexpr int tension_kept(int n) { return (n * 64 + (n < 0 ? -12 : 12)) / 24; }
    static constexpr int kSynthMin[kDrumSynth] = {0, -64, 0, 0, -64, -64}, kSynthMax[kDrumSynth] = {127, 64, 127, 127, 64, 64};   // + ATTAQUE CLIC, TENSION
    static constexpr int synth_lane(int track, int row, int k) {
        return track == kDrums ? (k >= 0 && k < kDrumSynth ? (row & (kRows - 1)) * kDrumSynth + k : -1)
             : melodic_slot(track) >= 0 && k >= 0 && k < kMelodicSynth ? kRows * kDrumSynth + melodic_slot(track) * kMelodicSynth + k : -1;
    }
    // The bass's WAH goes both ways (its param from -127), and its BALAYE (simon). BALAYE to the right is kept as it always was, how much
    // shorter: 127 the middle, 0 the longest; to the left -1 to -127, longer and longer. unfold: as the knob has it, or back.
    bool wah_sweep(int track, int k) const { return k == 3 && melodic_slot(track) >= 0 && kind(track) == kBass && !chip(track); }
    static constexpr int unfold(int v) { return v < 0 ? v : kSoundMax - v; }
    static float sweep_seconds(int sweep);              // BALAYE, as unfold gives it: the time WAH falls by e
    int param_min(int track, int p) const { return p == kFx2 && melodic_slot(track) >= 0 && kind(track) == kBass ? -kAmountMax : p == kDrumPan && is_voice(track) ? -kFineMax : kParamMin[p]; }
    static constexpr int param_max(int track, int p) { return p == kDrumPan && is_voice(track) ? kFineMax : kParamMax[p]; }
    // A voice pad's HAUTEUR (kDrumPan) in semitones: a 64th a notch up to 1, as in every song made so far, then a 21st up to 4 (simon: two tones).
    static constexpr float own_tune(int v) {
        const int by = v < 0 ? -v : v;
        const float to = by <= 64 ? float(by) * (1.0f / 64.0f) : 1.0f + float(by - 64) * (1.0f / 21.0f);
        return v < 0 ? -to : to;
    }
    int synth_min(int track, int k) const { return track == kDrums && k >= 0 && k < kDrumSynth ? kSynthMin[k] : wah_sweep(track, k) ? -kSoundMax : 0; }
    int synth_max(int track, int k) const { return track == kDrums && k >= 0 && k < kDrumSynth ? kSynthMax[k] : kSoundMax; }
    // The setting, as set.
    int synth_get(int track, int row, int k) const {
        const int lane = synth_lane(track, row, k);
        if (lane < 0) return 0;
        return track != kDrums && k < kSoundSettings ? int(sound_[track][k]) : int(synth_val_[lane]);
    }
    void set_synth(int track, int row, int k, int v) {
        const int lane = synth_lane(track, row, k);
        if (lane < 0) return;
        v = v < synth_min(track, k) ? synth_min(track, k) : v > synth_max(track, k) ? synth_max(track, k) : v;
        if (track != kDrums && k < kSoundSettings) sound_[track][k] = int8_t(v);
        else synth_val_[lane] = int8_t(v);
        synth_serial_ = synth_serial_ + 1;
    }
    int synth_movement(int track, int row, int k, int step) const {
        const int lane = synth_lane(track, row, k);
        if (step >= kExact) return lane < 0 ? kNoMovement : loop_read(track, kColSynth + lane, step);
        return lane < 0 || step < 0 || step >= kMaxSteps ? kNoMovement : moved(kColSynth + lane, step);
    }
    // At a step (-1: as set), and at the song's playhead.
    int synth_at(int track, int row, int k, int step) const {
        const int m = special_ && step >= 0 ? special(track, synth_lane(track, row, k) < 0 ? -1 : kColSynth + synth_lane(track, row, k), step) : synth_movement(track, row, k, step);
        const int v = m != kNoMovement ? m : synth_get(track, row, k);
        return song_on_ && step >= 0 && synth_lane(track, row, k) >= 0 ? line_over(kColSynth + synth_lane(track, row, k), v) : v;
    }
    int synth_now(int track, int row, int k) const {
        const int lane = synth_lane(track, row, k), m = lane < 0 ? kNoMovement : moved_now(kColSynth + lane);
        return m != kNoMovement ? m : synth_get(track, row, k);
    }
    void record_synth(int track, int row, int k, int step, int v) {
        const int lane = synth_lane(track, row, k);
        if (step >= kExact && lane >= 0) {
            loop_write(track, kColSynth + lane, step, v < synth_min(track, k) ? synth_min(track, k) : v > synth_max(track, k) ? synth_max(track, k) : v);
            return;
        }
        if (lane < 0 || step < 0 || step >= kMaxSteps) return;
        blocks_moved(track);
        pat_->synth_mv_[lane][step] = int8_t(v < synth_min(track, k) ? synth_min(track, k) : v > synth_max(track, k) ? synth_max(track, k) : v);
        col_put(kColSynth + lane, step, pat_->synth_mv_[lane][step]);
        synth_serial_ = synth_serial_ + 1;
    }
    void clear_synth_movement(int track, int row, int k, int step) {
        const int lane = synth_lane(track, row, k);
        if (step >= kExact && lane >= 0) { loop_write(track, kColSynth + lane, step, kNoMovement); return; }
        if (lane < 0 || step < 0 || step >= kMaxSteps || pat_->synth_mv_[lane][step] == kNoMovement) return;
        blocks_moved(track);
        pat_->synth_mv_[lane][step] = int8_t(kNoMovement);
        col_put(kColSynth + lane, step, kNoMovement);
        synth_serial_ = synth_serial_ + 1;
    }
    void clear_synth_movements(int track, int row, int k) { if (synth_lane(track, row, k) >= 0) loop_clear(track, kColSynth + synth_lane(track, row, k)); for (int st = 0; st < kMaxSteps; st++) clear_synth_movement(track, row, k, st); }
    bool synth_moving(int track, int row, int k) const {
        const int lane = synth_lane(track, row, k);
        return lane >= 0 && (lane_own(kColSynth + lane) ? loop_has(kColSynth + lane) : any_moved(col_lane(pat_, kColSynth + lane), kMaxSteps));
    }
    // DECALE (simon): a note's own moment, -64 (half a step early) to 64 (half a step late), 0 on time; each block its
    // own (kept in their own file, not the song's). The drums' pages past 16 steps: on time.
    static constexpr int kNudgeMax = 64;
    int nudge(int track, int row, int step) const {
        return step >= 0 && step < kMaxSteps ? nudge_store_[live_][track][row & (kRows - 1)][step] : 0;
    }
    void set_nudge(int track, int row, int step, int v) {
        if (step < 0 || step >= kMaxSteps || track < 0 || track >= kTrackCount) return;
        v = v < -kNudgeMax ? -kNudgeMax : v > kNudgeMax ? kNudgeMax : v;
        nudge_store_[live_][track][row & (kRows - 1)][step] = int8_t(v);
        if (v) nudges_any_ = true;
        nudge_serial_ = nudge_serial_ + 1;
    }
    int8_t *nudge_memory() { return &nudge_store_[0][0][0][0]; }
    static constexpr uint32_t nudge_bytes() { return uint32_t(kBlocks * kTrackCount * kRows * kMaxSteps); }
    uint32_t nudge_serial() const { return nudge_serial_; }
    void reset_nudges() {
        __builtin_memset(&nudge_store_[0][0][0][0], 0, nudge_bytes());
        nudges_any_ = false;
        nudge_serial_ = nudge_serial_ + 1;
    }
    void nudge_adopt() {                               // (read from the card: any at all?)
        const int8_t *n = &nudge_store_[0][0][0][0];
        bool any = false;
        for (uint32_t i = 0; i < nudge_bytes(); i++) any = any || n[i] != 0;
        nudges_any_ = any;
    }
    // STEP held + A-D turned (simon): each step's offset of what each track's A-D is assigned to, -100 to 100 % of its
    // range, from that step's note until the track's next note; tied to the knob (assigned again: it moves the new
    // setting); the setting itself never changed. Each block its own, kept in their own file (as DECALE).
    static constexpr int kKnobMax = 100;
    int knob_mod(int track, int k, int step) const {
        return track >= 0 && track < kTrackCount && step >= 0 && step < kMaxSteps ? knob_store_[live_][track][k & 3][step] : 0;
    }
    void set_knob_mod(int track, int k, int step, int v) {
        if (step < 0 || step >= kMaxSteps || track < 0 || track >= kTrackCount) return;
        v = v < -kKnobMax ? -kKnobMax : v > kKnobMax ? kKnobMax : v;
        knob_store_[live_][track][k & 3][step] = int8_t(v);
        if (v) knobs_any_ = true;
        knob_serial_ = knob_serial_ + 1;
    }
    void clear_knob_mods(int track) {                  // (CLR twice: the track's automations, these too)
        if (track < 0 || track >= kTrackCount) return;
        __builtin_memset(&knob_store_[live_][track][0][0], 0, 4 * kMaxSteps);
        for (int k = 0; k < 4; k++) knob_now_[track][k] = 0;
        knob_serial_ = knob_serial_ + 1;
    }
    bool has_knob_mods(int track) const {
        for (int k = 0; k < 4; k++) for (int st = 0; st < kMaxSteps; st++) if (knob_mod(track, k, st) != 0) return true;
        return false;
    }
    int8_t *knob_memory() { return &knob_store_[0][0][0][0]; }
    static constexpr uint32_t knob_bytes() { return uint32_t(kBlocks * kTrackCount * 4 * kMaxSteps); }
    uint32_t knob_serial() const { return knob_serial_; }
    bool knobs_any() const { return knobs_any_; }
    void reset_knobs() {
        __builtin_memset(&knob_store_[0][0][0][0], 0, knob_bytes());
        __builtin_memset(&knob_now_[0][0], 0, sizeof knob_now_);
        knobs_any_ = false;
        knob_live_ = false;
        knob_serial_ = knob_serial_ + 1;
    }
    void knob_adopt() {                                // (read from the card: any at all?)
        const int8_t *n = &knob_store_[0][0][0][0];
        bool any = false;
        for (uint32_t i = 0; i < knob_bytes(); i++) any = any || n[i] != 0;
        knobs_any_ = any;
    }
    // What a track's knob moves (the app's assignment, every frame): a movement lane (lane >= 0) or a note's setting
    // (param >= 0), its range and its value as set; lane and param -1: nothing.
    enum KnobKind : int { kKnobNone, kKnobParam, kKnobSynth, kKnobStrip, kKnobTone, kKnobMix, kKnobVoice, kKnobMaster, kKnobGain };   // (the last three, the song's lines only: a voice's own four, sound(); a setting of GLOBAL's; how loud it all is)
    void aim_knob(int track, int k, int kind, int a, int row = 0) {
        if (track < 0 || track >= kTrackCount) return;
        KnobTarget &g = knob_target_[track][k & 3];
        if (track == kDrums && kind == kKnobStrip && a == kKitSwing) swing_knob_ = int8_t(k & 3);   // (SWING moves the note itself: drum_swing)
        else if (track == kDrums && swing_knob_ == (k & 3)) swing_knob_ = -1;
        if (track == kDrums) body_knob_[k & 3] = int8_t(kind == kKnobStrip && a >= kKitBody && a < kKitBody + 2 ? a - kKitBody : -1);   // (FORME, TENUE: drum_body)
        int lane = -1, param = -1, lo = 0, hi = 0, base = 0;
        if (kind == kKnobParam && a >= 0 && a < kParamCount) param = a, hi = a == kLength ? length_add_most(Groove::kind(track)) : param_max(track, a), lo = a == kLength ? -hi : param_min(track, a);
        else if (kind == kKnobSynth && synth_lane(track, row, a) >= 0)
            lane = kColSynth + synth_lane(track, row, a), lo = synth_min(track, a), hi = synth_max(track, a), base = synth_get(track, row, a);
        else if (kind == kKnobStrip && strip_lane(track, a) >= 0 && strip_lane(track, a) < kVaryLane) {
            const int l = strip_lane(track, a);
            lane = kColStrip + l, lo = strip_clamp(l, -1000), hi = strip_clamp(l, 1000), base = strip_get(track, a);
        } else if (kind == kKnobTone && tone_slot(track) >= 0 && a >= 0 && a < kToneSettings)
            lane = kColTone + tone_slot(track) * kToneSettings + a, lo = clamp_tone(a, -kSoundMax), hi = kSoundMax, base = tone(track, a);
        else if (kind == kKnobMix && a >= 0 && a < kMixCount) lane = mix_col(track, a), lo = kMixMin[a], hi = kMixMax[a], base = mix(track, a);
        g.lane = int16_t(lane), g.param = int8_t(param), g.lo = int16_t(lo), g.hi = int16_t(hi), g.base = int16_t(base);
        g.fold = kind == kKnobSynth && track != kDrums && wah_sweep(track, a);
        g.span = int16_t(g.fold || (kind == kKnobParam && a == kFx2) || (kind == kKnobStrip && a != kHache && strip_far(strip_lane(track, a))) || kind == kKnobTone ? hi : hi - lo);   // (WAH, BALAYE, FLANGER, COMPRESSE...: a step's offset goes as far as before they went both ways)
    }
    int8_t *synth_memory() { return synth_buf_; }
    static constexpr uint32_t synth_bytes() { return kSynthLanes * (1 + kMaxSteps); }
    uint32_t synth_serial() const { return synth_serial_; }
    void synth_flush() {
        for (int l = 0; l < kSynthLanes; l++) {
            synth_buf_[l] = synth_val_[l];
            for (int st = 0; st < kMaxSteps; st++) synth_buf_[kSynthLanes + l * kMaxSteps + st] = pat_->synth_mv_[l][st];
        }
    }
    void synth_adopt() {
        for (int l = 0; l < kSynthLanes; l++) {
            synth_val_[l] = synth_buf_[l];
            { for (int st = 0; st < kMaxSteps; st++) pat_->synth_mv_[l][st] = synth_buf_[kSynthLanes + l * kMaxSteps + st]; col_changed(); }
        }
        for (int r = 0; r < kRows; r++)                // (the drums' ranges kept)
            for (int k = 0; k < kDrumSynth; k++) {
                const int l = synth_lane(kDrums, r, k);
                const int v = synth_val_[l];
                synth_val_[l] = int8_t(v < kSynthMin[k] ? kSynthMin[k] : v > kSynthMax[k] ? kSynthMax[k] : v);
            }
        for (int l = 0; l < kSynthLanes; l++) if (synth_val_[l] < 0 && l >= kRows * kDrumSynth) synth_val_[l] = 0;
        synth_serial_ = synth_serial_ + 1;
    }
    // The strip: every track's settings 0-127 (0: off), on the song's steps too, kept in a file of their own (STRIP.BIN),
    // the same on the 7 tracks (PISTE is the same everywhere, simon): the MIDI echo (REPETITIONS, TEMPS in steps, BAISSE
    // of force each time), TYPE and RESO of the filter, LARGEUR, LOFI; (SYNTHESE) RYTHME ARP, the bass's VIBRATO and OCTAVE;
    // FLANGER (one knob: turned, it sweeps); RETARD VIB; LARGEUR ONDE; ENV FILTRE; CRUNCH; BAISSE (under the kick), HACHE
    // (cut in time), AUTOPAN; FREQUENCE (the drums' and voices' filter: TRK 2-4 keep their FILTRE param).
    // The drums then have each drum's FLANGER and TEMPS FLANG (k = kDrumFlange + row * 2 + 0 or 1), then its ANNEAU and
    // NOTE ANNEAU (kDrumRing, the same).
    enum StripSetting : int { kEchoRepeats, kEchoSteps, kEchoFall, kLowCut, kLowReso, kWidth, kLofi, kArpSpeed, kBassVibrato, kBassOctave, kFlanger,
                              kVibDelay, kBassWidth, kFilterEnv, kCrunch, kDuck, kHache, kAutoPan, kFreq, kBend, kMidiOut, kMidiIn,
                              kTremolo, kTremRate, kUnison, kUnisonGap, kRobotVoice };   // the voices' SYNTHESE: TREMOLO RYTHME TREMOLO (C3-C4), UNISSON ECART (KEY A1-A2), VOIX ROBOT (LOOPER A2, -64..64)
                                 // kMidiOut / kMidiIn: CANAL OUT / IN (MIDI D), 0 off or 1-16   // kBend: PITCH (MIDI A D), -64..64 = -2..+2 semitones   // (kBassWidth: LARGEUR ONDE, the bass's)   // RETARD VIB (pad, winds): the vibrato comes in later, on the notes held
    static constexpr int kStripSettings = 27, kDrumFlange = kStripSettings, kDrumRing = kDrumFlange + kRows * 2, kDrumStrip = kDrumRing + kRows * 2;
    // VARIATION MIDI (B of MIDI, simon 23 Dec: notes made and unmade by chance, "de la variete"), after the others on every track:
    // FANTOMES (soft short notes beside those played), TROUS (a note left out), HASARD (another pad's; SPLIT's is its SON's),
    // HUMAIN (forces and lengths never twice the same; an arpeggio, past half way: notes left out, doubled, an octave off).
    static constexpr int kGhost = kDrumStrip, kHoles = kGhost + 1, kOther = kGhost + 2, kHuman = kGhost + 3;
    // The drum kit's knobs over each drum's own (no pad held, simon 23 Dec), added to them on the song's steps: a drum's 6 of SYNTHESE
    // (kKit + k), FLANGER, TEMPS FLANG, ANNEAU (-127 to 127), NOTE ANNEAU (in notes of the GAMME); then only the movements of
    // those set by kit(): DELAI REVERB FILTRE CRUNCH ENVELOPPE (kit_move).
    static constexpr int kKit = kGhost + 4, kKitFlange = kKit + kDrumSynth, kKitRing = kKitFlange + 2, kKitNote = kKitRing + 1, kKitMoves = kKitNote + 1,
                         kKitSettings = kDrumSynth + 9, kKitNotes = 35;
    // Each drum's own VARIATION (a pad held, simon 23 Dec), the kit's over it: k = kDrumVary + row * 4 + 0 to 3, FANTOMES TROUS HASARD HUMAIN.
    static constexpr int kDrumVary = kKit + kKitSettings,
    // Their SWING (MIDI, NOTES D, simon), over the song's, -64 to 64: each drum's (kDrumSwing + row) and the kit's added to it.
                         kDrumSwing = kDrumVary + kRows * 4, kKitSwing = kDrumSwing + kRows,
    // Their FORME and TENUE (SYNTHESE, simon 23 Dec): each drum's (kDrumBody + row * 2 + 0 or 1), 0 to 127, and the kit's over it, either way.
                         kDrumBody = kKitSwing + 1, kKitBody = kDrumBody + kRows * 2,
    // The voices' pads (simon, 23 Dec: a pad held, that sound only; nothing held, the track): what each moves over the track's setting,
    // -127 to 127, k = kPadOwn + row * 8 + one of these. Only what is read as a sound starts: no more work for the processor.
                         kPadOwn = kKitBody + 2,
    // DEBUT and FIN of a drum's recorded sound (simon, 25 Dec), as a voice's pad's: k = kDrumCut + row * 2 + 0 or 1, -127 to 127 over the whole of it.
                         kDrumCut = kPadOwn + kRows * 8, kStripAll = kDrumCut + kRows * 2;
    enum PadOwn : int { kPadAttack, kPadRelease, kPadVary, kPadFrom, kPadVoice, kPadRobot, kPadStutter, kPadSlow,   // SPLIT, LOOPER (2: VARIATION, the LOOPER's ENVEL BEGAIE)
                        kPadGrain = kPadVoice, kPadSize = kPadRobot, kPadCloud = kPadStutter, kPadTune = kPadSlow };   // KEY's granular four
    static constexpr int kit_move(int p) {
        return p == kEcho ? kKitMoves : p == kReverb ? kKitMoves + 1 : p == kFilter ? kKitMoves + 2 : p == kFx1 ? kKitMoves + 3 : p == kFx2 ? kKitMoves + 4 : -1;
    }
    static constexpr int kVarySettings = 4, kStripOldLanes = kTrackCount * kStripSettings + kRows * 2;   // (the lanes before them)
    static constexpr int kRingLane = kStripOldLanes + kTrackCount * kVarySettings, kKitLane = kRingLane + kRows * 2,   // (each drum's ANNEAU, NOTE ANNEAU; then the kit's)
                         kVaryLane = kKitLane + kKitSettings,   // (each drum's VARIATION, their SWING: read at a note only, so not in col_)
                         kBodyLane = kVaryLane + (kDrumBody - kDrumVary),   // (each drum's FORME, TENUE: the same)
                         kPadLane = kVaryLane + (kPadOwn - kDrumVary), kCutLane = kPadLane + kVoiceTracks * kRows * 8,   // (each voice's pads: the same)
                         kStripLanes = kCutLane + kRows * 2 + 1;   // (each drum's DEBUT, FIN: the same; the last: nothing, a file with it has HACHE's triplets and POMPE in two halves)
    static constexpr int strip_count(int track) { return track >= 0 && track < kTrackCount ? kStripAll : 0; }   // (a gap for all but the drums: no lane, nothing there)
    static constexpr int strip_lane(int track, int k) {
        return track < 0 || track >= kTrackCount || k < 0 || k >= kStripAll ? -1 : k < kStripSettings ? track * kStripSettings + k
             : k >= kDrumCut ? (track == kDrums ? kCutLane + (k - kDrumCut) : -1)
             : k >= kPadOwn ? (is_voice(track) ? kPadLane + voice_slot(track) * kRows * 8 + (k - kPadOwn) : -1)
             : k >= kKit ? (track == kDrums ? kKitLane + (k - kKit) : -1)
             : k >= kGhost ? kStripOldLanes + track * kVarySettings + (k - kGhost)
             : track != kDrums ? -1 : k >= kDrumRing ? kRingLane + (k - kDrumRing) : kTrackCount * kStripSettings + (k - kDrumFlange);
    }
    // As made: 0 (off), FREQUENCE 127 (wide open).
    // The voices' lanes of settings they have no use for hold their own: VIBRATO and RETARD VIB as the others', and
    static constexpr int kScratch = kArpSpeed;         // the voices' SCRATCH (C3, -64..64): the hand on the sound, 12 ms a unit; 0: let go
    static constexpr int kVoiceFrom = kBassOctave;      // SPLIT: CHUTE HAUTEUR (C4, -64..64); KEY: GLISSE (C4); LOOPER: ARRET BANDE (C4)
    static constexpr int kVoiceVary = kBassWidth;       // SPLIT, KEY: VARIATION (D2)
    static constexpr int kSplitSlow = kUnison;          // SPLIT: ACCELERE (D4), as the LOOPER's (kept the other way round: over 0 it slows down); its UNISSON is KEY's only
    // ANNEAU's note (NOTE ANNEAU, 0-127): the GAMME's notes over 5 octaves, as MIDI. As made, near the middle.
    static constexpr int kRingNoteStart = 64;
    static constexpr bool ring_note_lane(int l) { return l >= kRingLane && l < kKitLane && (l - kRingLane) % 2 == 1; }
    static constexpr bool ring_note(int k) { return k >= kDrumRing && k < kDrumStrip && (k - kDrumRing) % 2 == 1; }
    int ring_midi(int v, int over = 0) const;          // (over: so many notes of the GAMME higher)
    static constexpr int strip_start(int l) {
        if (l == kStripLanes - 1) return 0;
        if (l >= kCutLane) return (l - kCutLane) % 2 ? kSoundMax : -kSoundMax;
        if (l >= kTrackCount * kStripSettings) return ring_note_lane(l) ? kRingNoteStart : 0;
        const int t = l / kStripSettings, k = l % kStripSettings;
        return k == kFreq ? kSoundMax : k == kArpSpeed && melodic_slot(t) >= 0 ? kArpStart : k == kTremRate && is_voice(t) ? kTremStart : l == kStripMark ? 1 : 0;
    }
    // As made before simon's starts of 23 Dec (a song that kept no strip was made with those).
    static constexpr int strip_before(int l) {
        return l < kTrackCount * kStripSettings && l % kStripSettings == kArpSpeed && melodic_slot(l / kStripSettings) >= 0 ? kArpBefore : strip_start(l);
    }
    void strip_as_before() {
        for (int t = 0; t < kTrackCount; t++) if (melodic_slot(t) >= 0) set_strip(t, kArpSpeed, kArpBefore);
    }
    static constexpr int strip_start(int track, int k) { return strip_start(strip_lane(track, k)); }
    // The drums have no arpeggio: their lane says what the kept file holds (0: before RYTHME ARP was a time, strip_adopt).
    static constexpr int kStripMark = kDrums * kStripSettings + kArpSpeed;
    // RYTHME ARP (simon: the real speed, as DUB): a note's time in 16ths, slower to faster, the beat's times named on the way
    // and played exactly; between them it glides evenly. Past the last one, faster than any time named: down to a strum.
    static constexpr int kArpMarks = 7, kArpStart = 28, kArpBefore = 70;   // (a track as made: on the beat, simon; before, a 16th)
    static constexpr int kTremStart = 64;              // RYTHME TREMOLO of the voices: the middle, a slow wave
    static constexpr int kArpMarkAt[kArpMarks] = {0, 14, 28, 42, 56, 70, 84};
    static constexpr float kArpMarkSteps[kArpMarks] = {8.0f, 6.0f, 4.0f, 3.0f, 2.0f, 1.0f, 0.5f};
    // Its last third, STRUM (simon: room to set it well): each chord swept once, its own notes only.
    static bool strumming(int v) { return v > kArpMarkAt[kArpMarks - 1]; }
    static int strum_ms(int v) {                       // from one note to the next: 80 ms, picked out, to 10, tight
        const int k = v >= kSoundMax ? 0 : kSoundMax - v;
        return 10 + k + k * k * 28 / 1764;
    }
    static float arp_steps(int v) {                    // (0 to the last mark)
        if (v <= 0) return kArpMarkSteps[0];
        int i = 1;
        while (i < kArpMarks - 1 && v > kArpMarkAt[i]) i++;
        if (v >= kArpMarkAt[i]) return kArpMarkSteps[i];
        const float f = float(v - kArpMarkAt[i - 1]) / float(kArpMarkAt[i] - kArpMarkAt[i - 1]);
        return kArpMarkSteps[i - 1] + (kArpMarkSteps[i] - kArpMarkSteps[i - 1]) * f;
    }
    // BEGAIE (SPLIT, LOOPER): OFF and 5 cuts, a half to a 32nd of the sound. ARP CONSOLE (8 BITS): OFF and 4 chords. One notch each.
    static constexpr int kStutterChoices = 6, kConsoleChoices = 5;
    static constexpr int choice_of(int v, int choices) { return v <= 0 ? 0 : 1 + (v - 1) * (choices - 1) / kSoundMax; }
    static constexpr int choice_middle(int c, int choices) { return c <= 0 ? 0 : 1 + ((c - 1) * kSoundMax + kSoundMax / 2) / (choices - 1); }
    // HACHE: OFF in the middle and 8 lengths each way (one notch each): BLANCHE NOIRE CROCHE DOUBLE 1/32 and, between them, the triplets
    // of the three in the middle (simon, 25 Dec); right on the beat, left off it, half a length late (simon, 23 Dec).
    static constexpr int kChopChoices = 9;
    static constexpr int chop_choice(int v) { return v == 0 ? 0 : 1 + ((v < 0 ? -v : v) - 1) * (kChopChoices - 1) / kSoundMax; }
    static constexpr int chop_middle(int c) { return c < 0 ? -chop_middle(-c) : c == 0 ? 0 : 1 + ((c - 1) * kSoundMax + kSoundMax / 2) / (kChopChoices - 1); }
    // ENV FILTRE is two-way, -64 (each note closes the filter) to 64 (opens it); the others 0-127.
    // Both ways whole, -127 to 127: HACHE (left, off the beat), and the effects that work another way on the left (simon,
    // 25 Dec): FLANGER (a track's, each drum's), POMPE (the drums' lane is PUNCH, -64 to 64),
    // SPLIT's ACCELERE.
    static constexpr bool strip_far(int l) {
        if (l < 0 || l >= kTrackCount * kStripSettings) return l >= kTrackCount * kStripSettings && l < kTrackCount * kStripSettings + kRows * 2 && (l - kTrackCount * kStripSettings) % 2 == 0;
        const int k = l % kStripSettings;
        return k == kHache || k == kFlanger || (k == kDuck && l / kStripSettings != kDrums) || l == kVoice * kStripSettings + kSplitSlow;
    }
    static constexpr bool strip_two_way(int l) {   // (and the drums' PUNCH, on their POMPE's lane)
        return l < kTrackCount * kStripSettings && (l % kStripSettings == kFilterEnv || l % kStripSettings == kBend || l % kStripSettings == kEchoFall || l % kStripSettings == kRobotVoice || l == kDrums * kStripSettings + kDuck ||
                                                       l == kVoice * kStripSettings + kVoiceFrom || (is_voice(l / kStripSettings) && l % kStripSettings == kScratch));
    }
    // FAIBLIT (simon): 0, the fall as made; left, less of it, down to none at -64 (every echo as strong as the note); right, more,
    // twice as fast in dB at 64.
    static constexpr float echo_fall(int v) { return v <= -64 ? 0.0f : 1.0f + float(v > 64 ? 64 : v) * (1.0f / 64.0f); }
    // TOUS LES (ECHO MIDI): 0 up, 1 to 16 steps, 8 values each; under 0 (simon: very short, for the drums), a part of a step: a half,
    // a 3rd, a 4th, a 6th, an 8th, a 16th (8 ms at 120: a buzz).
    static constexpr int kEchoShorts = 6, kEchoShort[kEchoShorts] = {2, 3, 4, 6, 8, 16};
    static constexpr int echo_choice(int v) {          // 1 to 16 steps; 0, -1...: the parts, longest first
        return v >= 0 ? 1 + v * 16 / (kSoundMax + 1) : v <= -8 * kEchoShorts ? 1 - kEchoShorts : 1 - (7 - v) / 8;
    }
    static constexpr int echo_middle(int c) { return c < 1 - kEchoShorts ? echo_middle(1 - kEchoShorts) : (c > 16 ? 16 : c) * 8 - 4; }
    static constexpr float echo_every(int v) {
        const int c = echo_choice(v);
        return c > 0 ? float(c) : 1.0f / float(kEchoShort[-c]);
    }
    static constexpr bool strip_channel(int l) {
        return l < kTrackCount * kStripSettings && (l % kStripSettings == kMidiOut || l % kStripSettings == kMidiIn);
    }
    static constexpr int strip_clamp(int l, int v) {
        if (l >= kPadLane) return v < -kSoundMax ? -kSoundMax : v > kSoundMax ? kSoundMax : v;
        if (l >= kKitLane && l < kVaryLane) { const int most = l == kKitLane + (kKitNote - kKit) ? kKitNotes : kSoundMax; return v < -most ? -most : v > most ? most : v; }
        if (l >= kBodyLane) { const int least = l >= kBodyLane + (kKitBody - kDrumBody) ? -kSoundMax : 0; return v < least ? least : v > kSoundMax ? kSoundMax : v; }
        if (l >= kVaryLane + (kDrumSwing - kDrumVary)) return v < -64 ? -64 : v > 64 ? 64 : v;
        return strip_channel(l) ? (v < 0 ? 0 : v > 16 ? 16 : v) : l < kTrackCount * kStripSettings && l % kStripSettings == kEchoSteps && v < 0 ? (v < -8 * kEchoShorts ? -8 * kEchoShorts : v) : strip_two_way(l) ? (v < -64 ? -64 : v > 64 ? 64 : v)  : v < 0 && strip_far(l) ? (v < -kSoundMax ? -kSoundMax : v) : (v < 0 ? 0 : v > kSoundMax ? kSoundMax : v);
    }
    int strip_get(int track, int k) const { const int l = strip_lane(track, k); return l < 0 ? 0 : int(strip_val_[l]); }
    void set_strip(int track, int k, int v) {
        const int l = strip_lane(track, k);
        if (l < 0) return;
        strip_val_[l] = int8_t(strip_clamp(l, v));
        if (l >= kVaryLane) own_changed();
        strip_serial_ = strip_serial_ + 1;
    }
    int strip_movement(int track, int k, int step) const {
        const int l = strip_lane(track, k);
        if (step >= kExact) return l < 0 ? kNoMovement : loop_read(track, strip_auto(l), step);
        return l < 0 || step < 0 || step >= kMaxSteps ? kNoMovement : l >= kVaryLane ? int(pat_->strip_mv_[l][step]) : moved(kColStrip + l, step);
    }
    int strip_at(int track, int k, int step) const {
        const int l = strip_lane(track, k);
        if (l >= kVaryLane && at_rest(l)) return 0;
        const int m = special_ && step >= 0 ? special(track, l < 0 ? -1 : strip_auto(l), step) : strip_movement(track, k, step);
        const int v = m != kNoMovement ? m : strip_get(track, k);
        return song_on_ && step >= 0 && l >= 0 ? line_over(kColStrip + l, v) : v;
    }
    // SCRATCH under the hand now, on this track (-1: none), where the hand is: heard in place of what its steps hold (simon: once
    // recorded, the knob did nothing more). PITCH the same (hold_bend).
    // ms: how long the hand takes to get there.
    void set_hand(int track, float place = 0.0f, float ms = 0.0f) { hand_glide_ = ms; hand_value_ = place; hand_live_ = track; }
    void hold_bend(int track) { bend_live_ = track; }
    int strip_heard(int track, int k) const { return k == kScratch && track == hand_live_ ? int(hand_value_ + (hand_value_ < 0.0f ? -0.5f : 0.5f)) : k == kBend && track == bend_live_ ? strip_get(track, k) : strip_now(track, k); }
    int strip_now(int track, int k) const {
        const int l = strip_lane(track, k);
        if (l < 0) return 0;
        const int head = l >= kVaryLane ? int(col_head_) : 0;
        const int m = l < kVaryLane ? moved_now(kColStrip + l) : head < 0 ? kNoMovement : special_ ? special(track, strip_auto(l), head) : int(pat_->strip_mv_[l][head]);
        return m != kNoMovement ? m : int(strip_val_[l]);
    }
    void record_strip(int track, int k, int step, int v) {
        const int l = strip_lane(track, k);
        if (step >= kExact && l >= 0) { loop_write(track, strip_auto(l), step, strip_clamp(l, v)); return; }
        if (l < 0 || step < 0 || step >= kMaxSteps) return;
        blocks_moved(track);
        moved_lane(strip_auto(l));
        pat_->strip_mv_[l][step] = int8_t(strip_clamp(l, v));
        if (l < kVaryLane) col_put(kColStrip + l, step, pat_->strip_mv_[l][step]);
        else own_changed();
        strip_serial_ = strip_serial_ + 1;
    }
    void clear_strip_movement(int track, int k, int step) {
        const int l = strip_lane(track, k);
        if (step >= kExact && l >= 0) { loop_write(track, strip_auto(l), step, kNoMovement); return; }
        if (l < 0 || step < 0 || step >= kMaxSteps || pat_->strip_mv_[l][step] == kNoMovement) return;
        blocks_moved(track);
        moved_lane(strip_auto(l));
        pat_->strip_mv_[l][step] = int8_t(kNoMovement);
        if (l < kVaryLane) col_put(kColStrip + l, step, kNoMovement);
        strip_serial_ = strip_serial_ + 1;
    }
    void clear_strip_movements(int track, int k) { if (strip_lane(track, k) >= 0) loop_clear(track, strip_auto(strip_lane(track, k))); for (int st = 0; st < kMaxSteps; st++) clear_strip_movement(track, k, st); }
    bool strip_moving(int track, int k) const {
        const int l = strip_lane(track, k);
        return l >= 0 && (lane_own(strip_auto(l)) ? loop_has(strip_auto(l)) : any_moved(col_lane(pat_, kColStrip + l), kMaxSteps));
    }
    // What a block holds that Song doesn't (each has its own file): the movements of SYNTHESE and PISTE, the drums' steps 17-64,
    // DECALE and STEP + A-D's offsets. The undo list keeps it around each CLR, so FUNC + CLR brings all of it back.
    struct Beside {
        int8_t synth[kSynthLanes][kMaxSteps], strip[kStripLanes][kMaxSteps];
        uint16_t ext_rows[kRows][kExtPages];
        uint8_t ext_count[kRows][kExtPages];
        int8_t ext_move[kRows][kParamCount][kExtSteps];
        int8_t nudge[kTrackCount][kRows][kMaxSteps], knob[kTrackCount][4][kMaxSteps];
    };
    void save_beside(Beside *to, int block) const;
    void load_beside(const Beside &from, int block);
    int8_t *strip_memory() { return strip_buf_; }
    static constexpr uint32_t strip_bytes() { return kStripLanes * (1 + kMaxSteps); }
    uint32_t strip_serial() const { return strip_serial_; }
    // An older STRIP.BIN, read into the first bytes: its movements to their places now, the new lanes as made (before: 0, before
    // HACHE's triplets and POMPE in two halves, new_strip; 1, before the drums' DEBUT and FIN; 2, before the voices' pads; 3, before each drum's FORME
    // and TENUE; 4, before its VARIATION and SWING; 5, before the drum kit's lanes; 6, before VARIATION MIDI and ANNEAU too).
    static constexpr int kStripOlder = 6;
    static constexpr int old_strip_lanes(int before) {
        return before == 0 ? kStripLanes - 1 : before == 1 ? kCutLane : before == 2 ? kPadLane : before == 3 ? kBodyLane : before == 4 ? kVaryLane : before == 5 ? kKitLane : kStripOldLanes;
    }
    static constexpr uint32_t old_strip_bytes(int before) { return uint32_t(old_strip_lanes(before)) * (1 + kMaxSteps); }
    static void widen_strip(int8_t *strip, int before);
    // POMPE to the right, 0 to 1 (Groove::pump).
    static constexpr float pump_same(float a) { return a <= 0.0f ? 0.0f : a >= 64.0f / float(kSoundMax) ? 0.95f : a * (0.95f * float(kSoundMax) / 64.0f); }   // its first half: the kick's own shape
    static constexpr float pump_deep(float a) { return a <= 64.0f / float(kSoundMax) ? 0.0f : (a * float(kSoundMax) - 64.0f) * (1.0f / float(kSoundMax - 64)); }   // its second: 0 to 1, the deep wave in its place
    // A value of a track's setting as kept before (simon, 25 Dec), as it sounds the same now: HACHE's five lengths among the eight, POMPE's right in its
    // first half.
    static int new_strip(int track, int k, int v) {
        constexpr int kWas[6] = {0, 1, 2, 4, 6, 8};
        if (v == kNoMovement || v == 0) return v;
        if (k == kDuck && track != kDrums) return v > 0 ? (v + 1) / 2 : v;
        if (k != kHache) return v;
        const int c = kWas[1 + ((v < 0 ? -v : v) - 1) * 5 / kSoundMax];
        return v < 0 ? -chop_middle(c) : chop_middle(c);
    }
    void old_strip();                                  // (strip_buf_ from before RYTHME ARP was a time)
    void strip_flush() {
        for (int l = 0; l < kStripLanes; l++) {
            strip_buf_[l] = strip_val_[l];
            for (int st = 0; st < kMaxSteps; st++) strip_buf_[kStripLanes + l * kMaxSteps + st] = pat_->strip_mv_[l][st];
        }
    }
    void strip_adopt() {
        if (strip_buf_[kStripMark] == 0) old_strip();
        for (int l = 0; l < kStripLanes; l++) {
            strip_val_[l] = int8_t(strip_clamp(l, strip_buf_[l]));
            { for (int st = 0; st < kMaxSteps; st++) pat_->strip_mv_[l][st] = strip_buf_[kStripLanes + l * kMaxSteps + st]; col_changed(); }
        }
        strip_serial_ = strip_serial_ + 1;
    }
    void reset_strip() {
        for (int l = 0; l < kStripLanes; l++) {
            strip_val_[l] = int8_t(strip_start(l));
            { for (int st = 0; st < kMaxSteps; st++) pat_->strip_mv_[l][st] = int8_t(kNoMovement); col_changed(); }
        }
        strip_serial_ = strip_serial_ + 1;
    }
    // The knobs kept beside the song (each drum's synthesis, the engines', PISTE), as set: for the undo list. Put back,
    // only what differs is touched (nothing does: nothing to keep on the card).
    static constexpr int kSideKnobs = kSynthLanes + kStripLanes;
    void side_knobs(int8_t *out) const {
        for (int l = 0; l < kSynthLanes; l++) out[l] = synth_val_[l];
        for (int l = 0; l < kStripLanes; l++) out[kSynthLanes + l] = strip_val_[l];
    }
    void set_side_knobs(const int8_t *in) {
        bool synth = false, strip = false;
        for (int l = 0; l < kSynthLanes; l++) if (synth_val_[l] != in[l]) synth_val_[l] = in[l], synth = true;
        for (int l = 0; l < kStripLanes; l++) if (strip_val_[l] != in[kSynthLanes + l]) strip_val_[l] = in[kSynthLanes + l], strip = true;
        if (synth) synth_serial_ = synth_serial_ + 1;
        if (strip) strip_serial_ = strip_serial_ + 1, own_changed();
    }
    // A BLOCS.BIN kept before the PISTE settings: its size, and its blocks moved to their places now (no movements).
    // (before: 0 to 6, as old_strip_lanes; 7, before the octave pages too; 8, before PISTE too.)
    static constexpr uint32_t new_bytes(int before) { return uint32_t(kStripLanes - old_strip_lanes(before)) * kMaxSteps; }
    uint32_t old_pattern_bytes(int before) const {
        return pattern_bytes_ - (before <= kStripOlder ? new_bytes(before) : uint32_t(sizeof pat_->page_mv_) + (before > kStripOlder + 1 ? uint32_t(sizeof pat_->strip_mv_) : new_bytes(kStripOlder)));
    }
    uint32_t old_block_bytes(int before = 1) const { return block_bytes() - 4 * (pattern_bytes_ - old_pattern_bytes(before)); }
    void widen_blocks(int before = 1);
    void reset_synth() {
        for (int l = 0; l < kSynthLanes; l++) {
            synth_val_[l] = 0;
            { for (int st = 0; st < kMaxSteps; st++) pat_->synth_mv_[l][st] = int8_t(kNoMovement); col_changed(); }
        }
        synth_serial_ = synth_serial_ + 1;
    }
    // The drums' extra pages in a file of their own, kept with the song (main context): the bytes to write, or read
    // into then adopt; an empty one when none was kept.
    uint8_t *ext_memory() { return ext_buf_; }
    uint32_t ext_file_bytes() { return 16 + ext_copy(nullptr, true); }
    uint32_t ext_serial() const { return ext_serial_; }
    void ext_flush();
    bool ext_adopt();
    void reset_ext();                 // any block work done in this song (kept on the card then)
    void select_block(int b);                                  // main context, stopped
    bool toggle_block(int b);                                  // on / off (never the last one on); true if done
    bool copy_block(int from, int to);                         // to enabled; false if to is the one playing
    uint8_t *block_memory();                                   // the blocks as kept: 16 bytes of header, then 4 patterns
    uint32_t block_bytes() const;
    void flush_block();                                        // the live block into the store (before keeping)
    bool adopt_blocks();                                       // the memory just read from the card: use it
    uint8_t *park_blocks();                                    // the store to read the card's into (the live pattern set aside)
    void reset_blocks();                                       // a song with one block
    void restore_store(const uint8_t *old, bool blocks);       // stopped: the store of a run that crashed (rescue.hpp), over the song just loaded
    // The lanes' values alone (their movements are in the pattern): SYNTHESE's, PISTE's.
    void lane_values(int8_t *synth, int8_t *strip) const {
        for (int l = 0; l < kSynthLanes; l++) synth[l] = synth_val_[l];
        for (int l = 0; l < kStripLanes; l++) strip[l] = strip_val_[l];
    }
    void set_lane_values(const int8_t *synth, const int8_t *strip) {
        for (int l = 0; l < kSynthLanes; l++) synth_val_[l] = synth[l];
        for (int l = 0; l < kStripLanes; l++) strip_val_[l] = int8_t(strip_clamp(l, strip[l]));
        synth_serial_ = synth_serial_ + 1;
        strip_serial_ = strip_serial_ + 1;
        col_changed();
    }

    // Recorded sounds, one per drum, kRecordMaxFrames long at most. Main context: set the length to 0, change the
    // frames, then set the length; 0 plays the synthesized drum.
    float *sample_frames(int row) { return samples_[row]; }
    uint32_t sample_length(int row) const { return sample_length_[row]; }
    void set_sample_length(int row, uint32_t frames) {
        bare(row, frames);
        sample_length_[row] = frames;
    }

    // ETIREMENT and TRANSPOSE (shapes.hpp): a sound as worked out, played in place of the recording, which stays as it is. The
    // sounds in a row: the drums' 0-7, the voices' 8-10, the loops 11-18. The recording set anew (the three setters): plain again.
    // wear(): x (frames long, `semitones` higher than the recording), or the recording itself (x null); taken by the audio at its
    // next job, what plays it dipped for a few ms; until wearing() is false, both sounds must stay. pitch: the periods' memory, kept too.
    static constexpr int kSounds = kRows + kVoiceTracks + kRows;
    float *made_frames(int i) { return i < kRows ? samples_[i] : i < kRows + kVoiceTracks ? voice_[i - kRows] : loops_[i - kRows - kVoiceTracks]; }
    uint32_t made_length(int i) const { return made_[i]; }
    // The recording's periods (find_pitch), for a voice or a loop; a drum's: null.
    const uint16_t *made_pitch(int i) const { return i < kRows ? nullptr : i < kRows + kVoiceTracks ? voice_pitch_[i - kRows] : loop_pitch_[i - kRows - kVoiceTracks]; }
    const float *heard_frames(int i) const { return worn_[i]; }
    uint32_t heard_length(int i) const { return i < kRows ? sample_length_[i] : i < kRows + kVoiceTracks ? voice_length_[i - kRows] : loop_length_[i - kRows - kVoiceTracks]; }
    void wear(int i, const float *x, uint32_t frames, float semitones, uint16_t *pitch);
    static uint32_t wear_pitches(uint32_t frames) { return frames / kPitchHop + 1; }
    bool wearing(int i) const { return wear_on_[i] != 0; }
    bool plays(const float *x) const;                  // something still reads that sound
    bool bared(int i) { const bool b = bared_[i]; bared_[i] = false; return b; }   // set anew since last asked (its result, if any, is out)

    // A voice's recording (kVoiceMaxFrames at most), as the drums' sounds: set the length to 0 first. Its slices'
    // starts (kRows, ascending, from find_slices), and its mode. slot: 0 to kVoiceTracks - 1 (voice_slot()).
    float *voice_frames(int slot = 0) { return voice_[slot]; }
    uint32_t voice_length(int slot = 0) const { return voice_length_[slot]; }
    // known: its pitches (find_pitch), if they are already.
    static void take_pitch(const float *x, uint32_t frames, uint16_t *to, uint32_t count, const uint16_t *known) {
        if (!known) { find_pitch(x, frames, to, count); return; }
        for (uint32_t i = 0; i < count; i++) to[i] = i < frames / kPitchHop + 1 ? known[i] : uint16_t(0);
    }
    void set_voice_length(uint32_t frames, int slot = 0, const uint16_t *known = nullptr) {
        bare(kRows + slot, frames);
        voice_length_[slot] = frames;
        if (frames > 1) take_pitch(voice_[slot], frames, voice_pitch_[slot], kVoicePitches, known);   // (ROBOT follows it)
        if (slot == 0) apply_cuts();
    }
    void set_slices(const uint32_t *starts, int slot = 0) {
        for (int r = 0; r < kRows; r++) slices_[slot][r] = starts[r];
        if (slot == 0) { for (int r = 0; r < kRows; r++) found_[r] = found_made_[r] = starts[r]; apply_cuts(); }
    }
    // SPLIT's cuts moved by hand (kept in the song): 0 found by itself, else 1-255 of the recording's length.
    int split_cut(int row) const { return split_cuts_[row & (kRows - 1)]; }
    void set_split_cut(int row, int v) { split_cuts_[row & (kRows - 1)] = uint8_t(v < 0 ? 0 : v > 255 ? 255 : v); apply_cuts(); }
    void apply_cuts();   // SPLIT's slices: those found, or where moved by hand
    uint32_t slice_start(int row, int slot = 0) const { return slices_[slot][row]; }
    // A voice's mode: its track's (the mode kept in songs of before is left aside).
    // The LOOPER's 8 loops, one per lower pad (row), each kLoopMaxFrames at most (16 s), as the voices' recordings.
    float *loop_frames(int row) { return loops_[row]; }
    uint32_t loop_length(int row) const { return loop_length_[row]; }
    bool loop_playing(int row) const;
    bool loop_plain(int row) const;            // heard as it is kept, from its first frame to its last (a layer can go on it)
    bool loop_turning(int row) const;          // by its steps (heard or not), not by a pad held
    void set_loop_length(int row, uint32_t frames, const uint16_t *known = nullptr) {
        bare(kRows + kVoiceTracks + row, frames);
        loop_length_[row] = frames;
        if (frames > 1) take_pitch(loops_[row], frames, loop_pitch_[row], kLoopPitches, known);
    }
    // The same while the music plays: its length at once, then its pitch (ROBOT's) a few places at a time, from 0 up to
    // kLoopPitches (half a millisecond each on the unit).
    void set_loop_frames(int row, uint32_t frames) {
        const int i = kRows + kVoiceTracks + row;
        if (loop_worn(row) || wear_on_[i]) bare(i, frames);   // (the recording itself again: not heard just now)
        else bared_[i] = true, made_[i] = frames;
        loop_length_[row] = frames;
    }
    bool loop_worn(int row) const { return worn_[kRows + kVoiceTracks + row] != loops_[row]; }   // ETIREMENT, TRANSPOSE: another sound in its place
    void loop_pitch_some(int row, uint32_t from, uint32_t count) {
        const uint32_t at = from * kPitchHop, frames = loop_length_[row];
        count = from + count > kLoopPitches ? kLoopPitches - from : count;
        if (at < frames) find_pitch(loops_[row] + at, frames - at, loop_pitch_[row] + from, count);
        else for (uint32_t i = 0; i < count; i++) loop_pitch_[row][from + i] = 0;
    }
    static constexpr uint32_t loop_pitches() { return kLoopPitches; }
    // ---- the LOOPER as a cassette (simon, 24 Dec): 1, 2 or 4 bars that go round, a pad held records over them (takes.hpp). On the
    // bars (kTapeBars) its loops play from their steps as ever. Free (kTapeFree): a tape machine, one speed for its 8 pads, read and
    // written at that speed (VITESSE, in semitones, on the steps too); its loops go round by themselves, away from the bars.
    // Kept in the strip, on lanes the LOOPER has no other use for (no ECHO MIDI, no UNISSON there).
    enum TapeMode : int { kTapeOff, kTapeBars, kTapeFree };
    static constexpr int kTapeLane = kEchoRepeats, kTapeSpeed = kEchoFall, kTapeKeep = kUnisonGap, kTapeMark = 100, kTapeFar = 24;
    int tape_mode() const { const int v = strip_get(kVoice3, kTapeLane) - kTapeMark; return v < 1 || v > 6 ? kTapeOff : v <= 3 ? kTapeBars : kTapeFree; }
    int tape_bars() const { const int v = strip_get(kVoice3, kTapeLane) - kTapeMark; return v < 1 || v > 6 ? 1 : 1 << ((v - 1) % 3); }
    void set_tape(int mode, int bars) { set_strip(kVoice3, kTapeLane, mode == kTapeOff ? 0 : kTapeMark + (mode == kTapeFree ? 3 : 0) + (bars >= 4 ? 3 : bars >= 2 ? 2 : 1)); }
    // Where each pad's tape was read, a job at a time: how far along (0 to 1) and how much further a frame (below 0: backwards).
    struct TapePlace { float at, by; };
    static constexpr uint32_t kTapeJobs = (1u << 20) / kJobFrames;   // (22 s, as the recorder's ring)
    TapePlace tape_place(uint32_t job, int row) const { return tape_log_[(job & (kTapeJobs - 1)) * kRows + uint32_t(row)]; }
    TapePlace tape_now(int row) const { return tape_place(tape_edge_ / kJobHalves - 1u, row); }
    uint32_t sequenced() const { return halves_; }     // (in 64s: the next job's first)
    // Loops unheard whatever plays them (bit r: row r), still going round: what is recorded over them can be heard alone.
    void set_loop_hush(int row, bool on) { loop_hush_ = uint8_t(on ? loop_hush_ | (1u << row) : loop_hush_ & ~(1u << row)); }
    // A loop whose note went by on `step` at `tick` (the song's): on from where it would be now.
    void join(int row, int step, uint32_t tick) {
        join_step_[row] = int16_t(step);
        join_tick_[row] = tick;
        joins_[row] = joins_[row] + 1;
    }
    // A loop that goes with the song (SUIT TEMPO): the tempo it was recorded at, 0 as it is. Faster and higher, as a record.
    void set_loop_base(int row, float base) { loop_base_[row] = base; }
    bool any_loop() const {
        for (int r = 0; r < kRows; r++)
            if (loop_length_[r] > 1 || stem_[r].frames > 0) return true;
        return false;
    }
    // A pad of the LOOPER can hold a long sound instead (stems.hpp): a track of a bounced song, a WAV of a folder. Stereo, 48 kHz,
    // played as it is (its pad's VOLUME, the track's volume, pan and DELAI; neither SYNTHESE nor PISTE). Its step starts it and
    // it goes on through the pattern's rounds and the blocks that hold the same note, to its end, then again; those of one song
    // keep together, whatever is muted meanwhile (muted: silent, still going round). What rings after `frames` sounds under the
    // next round. It can follow the tempo as a record does, faster and higher (base: the tempo it was made at; 0: always as it is).
    struct StemSound {
        const int16_t *data = nullptr, *more = nullptr;   // 16-bit, pairs, or one side only (mono): the first `split` frames, the others
        uint32_t split = 0, frames = 0, length = 0;    // (length: with what rings after)
        float l = 1.0f, r = 1.0f;                      // what 1.0 is worth on each side
        bool mono = false;
        uint32_t ring = 0;                             // 0: all of it is there; else `more` holds this many frames (a power of 2)
        float base = 0.0f;                             //   of it at a time, read from the card ahead of the playhead (stem_window)
        float speed = 1.0f;                            // its frames for one of ours, as it was made (44.1 kHz not converted: 0.919)
    };
    void set_stem(int row, const StemSound &x) {
        Stem &s = stem_[row];
        s.frames = 0;
        s.data = x.data; s.more = x.more; s.split = x.split; s.length = x.length;
        s.l = x.l; s.r = x.r; s.mono = x.mono; s.ring = x.ring; s.base = x.base; s.speed = x.speed;
        s.lo = x.split; s.hi = x.split;
        s.leave = false;
        if (x.data && x.length >= x.frames) s.frames = x.frames;
        stems_any_ = false;
        for (const Stem &y : stem_) stems_any_ = stems_any_ || y.frames > 0;
    }
    void set_stem_base(int row, float base) { stem_[row].base = base; }
    // The frames there now, from lo to hi: the old ones given up before they are written over, the new ones told once there.
    // Moved elsewhere: hi 0 first.
    void stem_window(int row, uint32_t lo, uint32_t hi) {
        Stem &s = stem_[row];
        if (lo != s.lo) {
            if (lo > s.hi || lo < s.lo) s.hi = 0;
            s.lo = lo;
        }
        s.hi = hi;
    }
    // What a stem read from the card needs: where its round is (0: not playing), the first frame still to be heard in the window.
    struct StemWant { uint32_t at = 0, keep = 0xFFFFFFFFu; };
    StemWant stem_want(int row) const;
    void leave_stem(int row) { stem_[row].leave = true; }   // it fades out and doesn't start again; its memory freed once
    bool stem_sounds(int row) const { for (const StemHead &h : stem_play_[row].head) if (h.on) return stem_[row].frames > 0; return false; }   // this says no
    bool stems_ready() const;                          // (the export: the card has given what the next job needs)
    uint32_t stems_late() const { return stems_late_; }   // times a stem fell silent, the card late
    uint32_t longest_stem(float tempo) const;          // of those with a note in a block that is on, in frames at that tempo
    void lay_stem(int row);                            // that pad's only note: step 1, in every block that is on
    // The tracks' FILTRE on one knob both ways (MODE SIMPLE): a high-pass at 0 lets all through too, as the low-pass wide open, and from
    // either the filter comes in where it is asked for, never sweeping the whole course to get there.
    void set_filter_sweep(bool on) { sweep_ = on; }
    // A morceau of MODE SIMPLE made one of the whole app's (stopped): the same music at the tempo shown, a STEP of its (an eighth, the clock
    // at half that tempo) become two. Its notes on every other step, twice as long in steps; what moves, on both; the arpeggio and
    // the echo at the same times.
    void twice_as_many_steps();
    void set_quick(float times) { quick_ = times; }     // HACHE, DUB, TRITURE that many times faster than the clock (MODE SIMPLE: 2, its clock at half the tempo shown)
    void set_outside(bool on) { outside_ = on; }       // (another machine's clock: its tempo, a little shaky, followed slowly)
    void clear_stem(int row) { set_stem(row, StemSound()); }
    bool stem(int row) const { return stem_[row].frames > 0; }
    // Where a stem is (0 to 1), -1 when it doesn't play.
    float stem_at(int row) const;
    static int voice_mode(int slot) { return slot == 0 ? kChop : slot == 1 ? kMelody : kLoop; }
    void set_voice_mode(int mode, int slot = 0) { voice_mode_[slot] = uint8_t(mode); }

    // ---- main context ----

    // The patterns: per row, a 16-bit word per bar, bit n for its step n. Steps count from 0 to kMaxSteps - 1.
    bool step(int track, int row, int step) const {
        if (step < 0) return false;
        if (step < kMaxSteps) return (pat_->rows_[track][row][step / kSteps] >> (step % kSteps)) & 1u;
        return track == kDrums && step < kStepIds && ((pat_->ext_rows_[row][(step - kMaxSteps) / kSteps] >> (step % kSteps)) & 1u);
    }
    void set_step(int track, int row, int step, bool on);   // on a bass step, takes off the other notes there
    void toggle_step(int track, int row, int step) { set_step(track, row, step, !this->step(track, row, step)); }
    // The octave pages (a pad or piano track; kNotePages): the page shown is the track's octave (octave(), set_octave()).
    // On another track, or a step past the bars' first 16, page 0 is the step's one note.
    static int page_slot(int track) { return melodic_slot(track) < 0 ? 0 : melodic_slot(track); }   // (a paged track's; never out of the table)
    bool paged(int track) const { return kind(track) == kPad || kind(track) == kPiano; }
    uint32_t note_pages(int track, int row, int step) const {   // a bit a page with a note there (bit 0: page -2)
        if (!this->step(track, row, step)) return 0;
        const int m = paged(track) && step < kMaxSteps ? int(pat_->page_mv_[page_slot(track)][row][0][step]) : kNoMovement;
        return m <= 0 || m >= (1 << kNotePages) ? 1u << kPageMax : uint32_t(m);
    }
    bool note_on(int track, int row, int step, int page) const { return (note_pages(track, row, step) >> (page + kPageMax)) & 1u; }
    void set_note(int track, int row, int step, int page, bool on);
    // A note's own HAUTEUR, DUREE or FORCE (p), as movement() and record_movement() on page 0.
    int note_movement(int track, int row, int p, int step, int page) const {
        page = the_page(track, row, step, page);
        return page == 0 ? movement(track, row, p, step) : int(pat_->page_mv_[page_slot(track)][row][page_lane(page, p)][step]);
    }
    void record_note(int track, int row, int p, int step, int page, int value);   // (kNoMovement: cleared)
    // A note an octave (or more) up or down, as it is; false with nothing changed: no note, no page there, or one there already.
    bool move_note(int track, int row, int step, int page, int by);
    // The same as the screen has them (app.cpp), the bass and KEY too (simon, 26 Dec: "les octaves s'enregistrent même si l'instrument est
    // mono"): one note a step of a line there, its octave in its HAUTEUR as ever (12 a page), so a page is only a way of looking. A note's
    // HAUTEUR is then what is left over its page's (kAnyPage: whole). The sound reads the ones above, never these.
    bool by_pages(int track) const { return paged(track) || kind(track) == kBass || track == kVoice2; }
    uint32_t shown_pages(int track, int row, int step) const;
    bool shown_on(int track, int row, int step, int page) const { return (shown_pages(track, row, step) >> (page + kPageMax)) & 1u; }
    void set_shown(int track, int row, int step, int page, bool on);   // (on, a note of another page there: replaced)
    int shown_note(int track, int row, int p, int step, int page) const;
    void record_shown(int track, int row, int p, int step, int page, int value);
    bool move_shown(int track, int row, int step, int page, int by);
    bool can_shift(int track, int row, int step, int octaves) const;   // the note there, within what a step keeps
    void clear_pages(int track, int row) {
        if (melodic_slot(track) >= 0) __builtin_memset(const_cast<int8_t *>(&pat_->page_mv_[page_slot(track)][row][0][0]), kNoMovement, kPageLanes * kMaxSteps);
    }
    // A step's pages whole, for what moves or copies steps: lane 0 the mask, then the other pages' notes (kPageLanes).
    int page_movement(int track, int row, int lane, int step) const {
        return paged(track) && step >= 0 && step < kMaxSteps ? int(pat_->page_mv_[page_slot(track)][row][lane][step]) : kNoMovement;
    }
    void put_page_movement(int track, int row, int lane, int step, int v) {
        if (paged(track) && step >= 0 && step < kMaxSteps) pat_->page_mv_[page_slot(track)][row][lane][step] = int8_t(v);
    }
    void clear_row(int track, int row) {
        for (int b = 0; b < kBars; b++) pat_->rows_[track][row][b] = 0;
        if (track == kDrums) for (int k = 0; k < kExtPages; k++) pat_->ext_rows_[row][k] = 0;
        clear_pages(track, row);
        ext_serial_ = ext_serial_ + 1;
    }
    // Lengths in steps (1 to kMaxSteps, 16 a bar): each drum has its own, the bass and the voice one each. A row
    // goes round on its own, so a 5-step hat against a 16-step kick makes the rhythm shift. Steps past the length
    // stay kept, silent. length(track) is the longest row's.
    int length(int track, int row) const { return pat_->length_[track][settings_row(track, row)]; }
    int length(int track) const;
    void set_length(int track, int row, int steps);
    void set_length(int track, int steps);   // every row
    // How many steps a row has in a bar (kMinPerBar to kMaxPerBar, 16 as the STEP keys): 12 plays it in triplets,
    // 24 twice as fast in triplets, 5 in fives... Each drum has its own; the bass and the voice one each. Only 16
    // swings.
    int steps_per_bar(int track, int row) const { return pat_->per_bar_[track][settings_row(track, row)]; }
    // (version 22) Each row in each bar of its track: COUNT, the steps it goes round (1 to its STRETCH: 5 is a
    // 5-step loop, again from the bar's start), and STRETCH, the steps a bar holds (16 down to 1: 12, triplets).
    // The steps stay stored at bar * 16 + step. Lengths are a track's now, 16 a bar.
    // The drums: up to 64 (4 pages of 16, played in the one bar: OCTAVE goes from a page to the next). The others: 32 (the
    // 16 steps go round twice).
    static constexpr int kMaxStretch = 64;
    // The steps a page of a bar goes round (sub 0: the bar's first page, 1-3: the drums' pages after it).
    int count_page(int track, int row, int bar, int sub) const {
        return sub == 0 ? count(track, row, bar) : track == kDrums ? pat_->ext_count_[row][(bar & (kBars - 1)) * 3 + sub - 1] : 1;
    }
    void set_count_page(int track, int row, int bar, int sub, int n);
    int count(int track, int row, int bar) const { return pat_->count_[track][row][bar & (kBars - 1)]; }
    int stretch(int track, int row, int bar) const { return pat_->stretch_[track][row][bar & (kBars - 1)]; }
    void set_count(int track, int row, int bar, int n);
    void set_stretch(int track, int row, int bar, int n);   // the count at most as much
    int bars(int track) const { const int b = (length(track) + kSteps - 1) / kSteps; return b < 1 ? 1 : b > kBars ? kBars : b; }
    // Where a time (clock ticks from the start) falls on a row: its step (bar * 16 + step), rounded to the nearest.
    int step_at(int track, int row, double tick) const;
    // The knobs' shortcuts (app.cpp's numbering of a track's or the song's settings), each track's and the
    // song's (kTrackCount): kept in the song. -1: as made.
    void set_steps_per_bar(int track, int row, int steps);
    void set_steps_per_bar_only(int track, int row, int steps);   // the length left as it is
    // Doubles the track: each row's steps and movements copied after themselves, its length twice as long. False
    // when that would pass kMaxSteps.
    bool duplicate(int track);
    void clear_track(int track);
    // The whole track back to its start: no notes, no movements, the knobs and the echo and reverb as new.
    // Recorded sounds stay.
    void reset_track(int track);
    void reset_instrument(int track);   // F8, another instrument of the same engine: its SYNTHESE as made
    void reset_strip(int track);        // with set_kind: the whole track as made, only the notes kept (simon)
    void reset_settings(int track);   // the knobs as made; notes and movements kept
    void load_default_beat();

    // Echo and reverb (0-10): the settings kEcho and kReverb. And the swing (25-75).
    int echo(int track, int row) const { return param(track, row, kEcho); }
    void set_echo(int track, int row, int amount) { set_param(track, row, kEcho, amount); }
    int reverb(int track, int row) const { return param(track, row, kReverb); }
    void set_reverb(int track, int row, int amount) { set_param(track, row, kReverb, amount); }
    int swing() const { return swing_; }
    // The swing a line's steps have (-25 to 25), the drums' own (SWING, MIDI A D) over the song's: the knob's end is always the most.
    float swing_of(int track, int row) const {
        const float g = float(int(swing_) - kSwingStraight);
        return track == kDrums ? swung_over(g, strip_get(kDrums, kDrumSwing + row) + strip_get(kDrums, kKitSwing)) : g;
    }
    static float swung_over(float g, int add) {
        if (add == 0) return g;
        const float d = float(add < -64 ? -64 : add > 64 ? 64 : add) * (1.0f / 64.0f);
        return g + (d > 0.0f ? kSwingMost - g : kSwingMost + g) * d;
    }
    void set_swing(int percent);

    // SON settings (0-10): the track's four (kSoundStart).
    int sound(int track, int k) const;   // out of line: GCC's array-bounds check misfires when inlined
    // A SON setting as the engine counts it: 0 to 10 (5 as made), in fractions.
    int voice_son(int track, int k) const {            // a voice's: as set, or as the song's line has it
        return song_over(track, kParamCount + k, sound_[track][k]);
    }
    float son(int track, int k) const { return float(sound_now(track, k)) * (10.0f / float(kSoundMax)); }
    // A SON setting as set, or where the song's steps have it at the playhead (TRK 2-4).
    int sound_now(int track, int k) const {
        const int lane = synth_lane(track, 0, k);
        const int m = track != kDrums && lane >= 0 ? moved_now(kColSynth + lane) : kNoMovement;
        return m != kNoMovement ? m : sound_[track][k];
    }
    void set_sound(int track, int k, int v);
    int tone(int track, int k) const { return tone_slot(track) < 0 ? 0 : tone_[tone_slot(track)][k]; }
    // SON's 4 below on the song's steps (as VOLUME, PAN): the value at the song's playhead, its movements.
    int tone_now(int track, int k) const;
    int tone_movement(int track, int k, int step) const {
        if (step >= kExact) return tone_slot(track) < 0 ? kNoMovement : loop_read(track, kColTone + tone_slot(track) * kToneSettings + k, step);
        return tone_slot(track) < 0 || step < 0 || step >= kMaxSteps ? kNoMovement : moved(kColTone + tone_slot(track) * kToneSettings + k, step);
    }
    static constexpr int clamp_tone(int k, int v) {   // COMPRESSE both ways (left, an expander: simon, 25 Dec); the others from 0
        const int least = k == kToneComp ? -kSoundMax : 0;
        return v < least ? least : v > kSoundMax ? kSoundMax : v;
    }
    void record_tone(int track, int k, int step, int v) {
        blocks_moved(track);
        if (step >= kExact && tone_slot(track) >= 0) loop_write(track, kColTone + tone_slot(track) * kToneSettings + k, step, clamp_tone(k, v));
        else if (tone_slot(track) >= 0 && step >= 0 && step < kMaxSteps)
            set_moved(pat_->tone_moves_[tone_slot(track)][k][step], kColTone + tone_slot(track) * kToneSettings + k, step, clamp_tone(k, v));
    }
    void clear_tone_movement(int track, int k, int step) {
        if (step >= kExact && tone_slot(track) >= 0) loop_write(track, kColTone + tone_slot(track) * kToneSettings + k, step, kNoMovement);
        else if (tone_slot(track) >= 0 && step >= 0 && step < kMaxSteps) set_moved(pat_->tone_moves_[tone_slot(track)][k][step], kColTone + tone_slot(track) * kToneSettings + k, step, kNoMovement);
    }
    void clear_tone_movements(int track, int k) { if (tone_slot(track) >= 0) loop_clear(track, kColTone + tone_slot(track) * kToneSettings + k); for (int st = 0; st < kMaxSteps; st++) clear_tone_movement(track, k, st); }
    bool tone_moving(int track, int k) const {
        const int lane = kColTone + tone_slot(track) * kToneSettings + k;
        return tone_slot(track) >= 0 && (lane_own(lane) ? loop_has(lane) : any_moved(col_lane(pat_, lane), kMaxSteps));
    }
    void set_tone(int track, int k, int v) {
        if (tone_slot(track) >= 0) tone_[tone_slot(track)][k] = int8_t(clamp_tone(k, v));
    }
    // The global effects, and their movements (on the song's own steps: 16 a bar, as long as its longest track).
    int master(int p) const { return master_of(p, master_[p]); }
    // DUB goes past 127, over a byte: what the tables and the songs hold of it (Dub::byte_of), and the knob's value.
    static constexpr int master_of(int p, int byte) { return p == kMasterDub ? Dub::from_byte(byte) : byte; }
    int8_t master_byte(int p) const { return master_[p]; }
    void set_master(int p, int v) { master_[p] = clamp_master(p, v); }
    // A global effect's knob turned while recording (simon: the hand first, as on the tracks): what it is set to wins
    // over the steps it passes until the hand is let go (the touch over), so no recorded step pulls it back.
    void set_master_hand(int p, int v) { master_hand_[p] = clamp_master(p, v), master_hand_on_ |= 1u << p; }
    void free_master_hand(int p) { master_hand_on_ &= ~(1u << p); }
    // What each part of the sound costs, in the unit's processor cycles since the last reset (always 0 on a PC):
    // each track (by its number here), the sends (echo, reverbs, FLOU), the master (global effects, mastering,
    // limiter), and the whole render. Main context: read, then reset (the audio clears them at its next block).
    enum Profile : int { kProfSends = kTrackCount, kProfMaster, kProfSeq, kProfAll, kProfCount };   // kProfSeq: the rest (the steps, note starts, glue)
    uint32_t profile(int k) const { return prof_[k]; }
    void reset_profile() { prof_reset_ = prof_reset_ + 1; }
    // The costliest single block of each part since the peaks were cleared (cycles), the blocks counted in profile(),
    // and where the song was (its step) when the whole sound cost most.
    uint32_t profile_peak(int k) const { return prof_peak_[k]; }
    uint32_t profile_blocks() const { return prof_blocks_; }
    int profile_peak_step() const { return prof_peak_step_; }
    void clear_peaks() { prof_peak_reset_ = prof_peak_reset_ + 1; }
    // ARPEGE's mode from its setting (0-127): 0 off, then kArpModes: HAUT, BAS, HAUT-BAS, BAS-HAUT, HASARD.
    // How many octaves: OCTAVE ARP (pad, piano: SON 4), 1 to 3.
    static constexpr int kArpModes = 5;
    static int arp_octaves(int v) { return 1 + (v < 0 ? 0 : v > 127 ? 127 : v) * 3 / 128; }
    static int arp_mode(int v) { return v <= 0 ? 0 : 1 + (v - 1) * kArpModes / kAmountMax; }
    // Their loop, the song's own, in half bars: 1/2 to 16 bars (simon: a slow filter over a one-bar beat; a bar and a half,
    // and it turns against the beat); it goes on from block to block, counted from PLAY. 0: the block's length, each block its
    // own movements, as songs were before (own_autos).
    static constexpr int kAutoHalves = 32, kHalf = kSteps / 2, kAutoSteps = kAutoHalves * kHalf, kAutoLanes = 32;   // (kMasterAll and room)
    struct Autos {                                     // (its file, AUTOS.BIN, as it is)
        int8_t mark = 'B', halves = 0, stale = 1, none = 0;   // ('A': whole bars there) stale: the blocks' were changed since these were taken from them
        int8_t mv[kAutoSteps][kAutoLanes];             // step by step: one line of the cache a step (its last lane: kAutoApart)
    };
    // One curve on a loop of its own among the others (simon, 25 Dec: "courbe par courbe changer sa boucle"), 1/2 to 16 bars, 0: the
    // line's, whatever that one becomes. GLOBAL's are kept in the last lane of the table, by setting.
    static constexpr int kAutoApart = kAutoLanes - 1;
    static_assert(kMasterAll <= kAutoApart);
    int auto_apart(int p) const { return auto_apart_ >> p & 1u ? int(autos_.mv[p][kAutoApart]) : 0; }
    void set_auto_apart(int p, int halves);
    int auto_halves() const { return autos_.halves; }
    void set_auto_halves(int halves);                  // 0 (the block) to kAutoHalves
    void own_autos();                                  // a song on its blocks' lengths: from here on, a loop of its own
    bool has_autos() const { return auto_any_ != 0; }
    int auto_moves(int step) const {                   // what their loop has at that step: 0 nothing, 1 a value kept, 2 one that moves
        const int8_t *const at = autos_.mv[step], *const was = autos_.mv[(step > 0 ? step : master_steps()) - 1];
        int found = 0;
        for (int p = 0; p < kMasterAll; p++)
            if (auto_apart_ >> p & 1u) {               // (round its own)
                const int n = master_steps(p), st = step % n;
                if (const int m = autos_.mv[st][p]; m != kNoMovement) { if (m != autos_.mv[(st > 0 ? st : n) - 1][p]) return 2; found = 1; }
            } else if (at[p] != kNoMovement) { if (at[p] != was[p]) return 2; found = 1; }
        return found;
    }
    int master_steps() const { return autos_.halves ? autos_.halves * kHalf : song_steps(); }
    int master_step() const {                          // -1 stopped
        if (!autos_.halves || master_head_ < 0) return int(master_head_);
        const int at = auto_at_, last = autos_.halves * kHalf - 1;
        return at < last ? at : last;                  // (just made shorter: until the next step)
    }
    int master_steps(int p) const { return autos_.halves && (auto_apart_ >> p & 1u) ? autos_.mv[p][kAutoApart] * kHalf : master_steps(); }   // (that setting's)
    int master_step(int p) const { return autos_.halves && (auto_apart_ >> p & 1u) && master_head_ >= 0 ? int(loop_count_ % uint32_t(master_steps(p))) : master_step(); }
    const Autos &autos() const { return autos_; }
    int master_played(int p) const {                              // what the sound reads now
        if (p != kMasterFilter) return master_value(p);
        const float f = filter_meant();
        return int(f < 0.0f ? f - 0.5f : f + 0.5f);
    }
    float filter_played() const { return filter_now(); }
    void adopt_autos(const Autos *kept);               // null: none, the block's length
    void restore_autos(const Autos &kept, uint32_t serial) { adopt_autos(&kept), auto_serial_ = serial; }   // (the undo list's)
    uint32_t auto_serial() const { return auto_serial_; }      // (a number for each state, never used twice)
    int master_movement(int p, int step) const {
        if (autos_.halves) return step >= 0 && step < kAutoSteps ? master_of(p, autos_.mv[step][p]) : kNoMovement;
        return step >= 0 && step < kMaxSteps ? master_of(p, moved(kColMaster + p, step)) : kNoMovement;
    }
    void record_master_movement(int p, int step, int v) {
        if (autos_.halves) { record_auto(p, step, clamp_master(p, v)); return; }
        autos_.stale = 1;
        if (step >= 0 && step < kMaxSteps) set_moved(pat_->master_movement_[p][step], kColMaster + p, step, clamp_master(p, v));
    }
    void clear_master_movement(int p, int step) {      // one step's
        if (autos_.halves) { record_auto(p, step, kNoMovement); return; }
        autos_.stale = 1;
        if (step >= 0 && step < kMaxSteps) set_moved(pat_->master_movement_[p][step], kColMaster + p, step, int8_t(kNoMovement));
    }
    void clear_master_movements(int p) {
        if (autos_.halves) { clear_auto(p); return; }
        autos_.stale = 1;
        for (int st = 0; st < kMaxSteps; st++) pat_->master_movement_[p][st] = int8_t(kNoMovement);
        col_changed();
    }
    bool has_master_movements(int p) const {
        if (autos_.halves) return (auto_any_ >> p) & 1u;
        for (int st = 0; st < kMaxSteps; st++) if (pat_->master_movement_[p][st] != kNoMovement) return true;
        return false;
    }
    float dub_repeat() const { return chips::second_ok() ? chip_dub_.long_repeat() : dub_fx_.long_repeat(); }   // DUB sounding on a time over a half: its seconds, else 0
    int master_playhead() const { return master_head_; }   // -1 stopped

    // ---- A track's automations on a loop of their own, as GLOBAL's (simon, 24 Dec: "de la variation"): 1/2 to 16 bars, over
    // the blocks; 0: the block's length, each block its own (as made). The notes, and what they carry (on_notes), stay the
    // blocks'. Leaving the block's length takes what the blocks have along; back to it, theirs again.
    // A lane is one setting: col_'s, then the strip's read at a note (kVaryLane...), then the settings of each row (Param).
    // A place in the loop is given where a step is, as kExact + its step (REC), or kTile + a step of the grid (a STEP held:
    // that step of each bar's round).
    static constexpr int kExact = 4096, kTile = 8192;
    static constexpr int kLoopSlots = 128;             // the settings with an automation, all tracks together
    static constexpr uint8_t kNotOwn = 255, kNoSlot = 254;
    struct Loops {                                     // (its file, BOUCLES.BIN, as it is)
        int8_t mark = 'R', halves[kTrackCount] = {};
        uint8_t stale = 0xff, none[3] = {};            // a bit a track: the blocks' were changed since these were taken from them
        uint16_t id[kLoopSlots] = {};                  // which setting (lane_id), 0 none
        int8_t mv[kAutoSteps][kLoopSlots];             // step by step: two lines of the cache a step
        uint8_t apart[kLoopSlots] = {};                // a curve's own loop, in half bars; 0: its track's (since 'R')
    };
    static constexpr int kLoopsBefore = 4 + kTrackCount + 1 + kLoopSlots * 2 + kAutoSteps * kLoopSlots;   // (the file's length without apart)
    // apart's two other bits. kFresh: taken from the blocks for itself, which weren't changed since. kEmpty: cleared, the track on its
    // blocks: what they had of it stays unheard.
    static constexpr uint8_t kApartHalves = 63, kFresh = 64, kEmpty = 128;
    bool own_loop(int t) const { return (own_loops_ >> t) & 1u; }
    // A lane kept as a number that stays the same when lanes are added: track, kind, which. Each of a track's, in order.
    enum LoopKind : int { kLoopMix, kLoopTone, kLoopSynth, kLoopStrip, kLoopParam };   // (k: a row's, row * 16 + which)
    int lane_of(int t, int kind, int k) const;         // -1: none there
    int track_halves(int t) const { return rounds_.halves[t]; }
    // 0 (the block) to kAutoHalves. rest: called now and then while the blocks' are taken (a track with many: 80 ms otherwise).
    void set_track_halves(int t, int halves, void (*rest)(void *) = nullptr, void *of = nullptr);
    int loop_steps(int t) const { return own_loop(t) ? rounds_.halves[t] * kHalf : song_steps(); }
    int loop_step(int t) const {                       // -1 stopped
        if (!own_loop(t) || master_head_ < 0) return int(master_head_);
        const int at = loop_at_[t], last = loop_steps(t) - 1;
        return at < last ? at : last;
    }
    // Where REC writes now, and next: the loop's step, else the grid's (a setting of a row: that row's).
    int rec_step(int t) const { return own_loop(t) && master_head_ >= 0 ? kExact + loop_step(t) : int(master_head_); }
    int rec_step(int t, int row, int p) const {
        if (master_head_ < 0 || on_notes(t, p)) return playhead(t, row);
        const int lane = par_lane(t, row, p);
        return lane_own(lane) ? kExact + loop_step(t, lane) : playhead(t, row);
    }
    // One curve (lane_of; -1: any other of the track's): its loop in half bars, 0 the track's; how long it goes round, where it is.
    // A movement of a block that may not be the live one, as it was (REC: the hand let go after the block changed).
    void put_in_block(int block, int lane, int step, int v);
    int lane_of_param(int t, int row, int p) const { return par_lane(t, row, p); }   // (a note's own too)
    bool lane_own(int lane) const { return lane_slot_[lane] != kNotOwn; }
    int lane_apart(int lane) const { const int s = lane < 0 ? int(kNotOwn) : int(lane_slot_[lane]); return s < kNoSlot ? rounds_.apart[s] & kApartHalves : 0; }
    bool set_lane_apart(int t, int lane, int halves);  // false: no place for it
    int loop_steps(int t, int lane) const { const int own = lane_apart(lane); return own ? own * kHalf : loop_steps(t); }
    int loop_step(int t, int lane) const { return master_head_ >= 0 && lane_apart(lane) ? int(loop_count_ % uint32_t(loop_steps(t, lane))) : loop_step(t); }
    int param_lane(int t, int row, int p) const { return on_notes(t, p) ? -1 : par_lane(t, row, p); }
    int rec_lane(int t, int lane) const { return lane >= 0 && lane_own(lane) && master_head_ >= 0 ? kExact + loop_step(t, lane) : rec_step(t); }
    int rec_next(int t, int at, int lane) const { return at < kExact ? at : kExact + (at - kExact + 1) % loop_steps(t, lane); }
    uint32_t loops_heard(uint32_t tracks) const;       // the lengths that go round, a bit a number of half bars less one (the export's)
    int rec_next(int t, int at) const { return at < kExact ? at : kExact + (at - kExact + 1) % loop_steps(t); }
    int held_step(int t, int row, int step, int lane = -1) const {
        if (!(lane >= 0 ? lane_own(lane) : own_loop(t)) || step < 0) return step;
        int bar = step / kSteps, j = step % kSteps;    // (a drum's steps past 16 in a bar cut finer: which 16th of the song)
        if (step >= kMaxSteps) bar = (step - kMaxSteps) / (3 * kSteps), j = kSteps + (step - kMaxSteps) % (3 * kSteps);
        const int wide = stretch(t, row, bar);
        return kTile + bar * kSteps + (wide > 0 ? j * kSteps / wide : j);
    }
    bool loops_full() const { return loops_full_; }
    const Loops &loops() const { return rounds_; }
    void adopt_loops(const Loops *kept);               // null: every track on its blocks
    void restore_loops(const Loops *kept, uint32_t serial) { adopt_loops(kept), loops_serial_ = serial; }
    uint32_t loops_serial() const { return loops_serial_; }
    bool loops_used() const { for (int t = 0; t < kTrackCount; t++) if (rounds_.halves[t]) return true; for (uint16_t i : rounds_.id) if (i) return true; return false; }
    // What the screen draws: at each step, 0 nothing, 1 a value kept, 2 one that moves. The loop: that step. The block: some of
    // the track's settings a call, from `part` on, over what is there; the next part, 0 all looked at.
    int loop_moves(int t, int step) const;
    int block_moves(int t, int part, int8_t *seen) const;
    // VALUE on GLOBAL's line (simon, 24 Dec): how much all the automations move, the song's and the tracks'. Each closes in on
    // its own middle, its mean over its loop ("quand on eteint une sinusoide"), never on the setting it is recorded over: 0 % it
    // stays there, 100 % as recorded. Over that, up to 150, it goes to its ends sooner and stays there longer, never past the
    // lowest and the highest recorded (simon). Nothing is erased; it glides (sync_column), a song starts at 100.
    static constexpr int kDoseAll = 256, kDoseMax = 150;
    void set_dose(int percent) { dose_to_ = int16_t((percent < 0 ? 0 : percent > kDoseMax ? kDoseMax : percent) * kDoseAll / 100); }
    int dose() const { return dose_to_; }
    void full_dose() { dose_to_ = kDoseAll; dose_ = kDoseAll; middles_on_ = false; middles_ok_ = false; be_special(); col_changed(); }   // (a song opened: as recorded, at once)
    void settle_holds();                               // the same: where the drums' recorded sounds can be held (TENUE), one at most
    void settle_some();                                // main context, each pass: the middles, when they are needed
    // (STEP + A-D's offsets: around the setting as it is, their middle)
    bool dose_waits() const { return dose_to_ != dose_ && !middles_on_; }   // (its middles still to be worked out: settle_some)
    void dose_now() { if (dose_to_ != dose_ && !dose_waits()) { dose_ = dose_to_; be_special(); col_changed(); } }   // (not heard yet: at once)
    int offset_dosed(int off) const { return dose_ >= kDoseAll ? off : (off * dose_ + kDoseAll / 2) >> 8; }
    static constexpr bool strip_choice(int k) { return k == kLowCut || k == kMidiOut || k == kMidiIn || k == kHache || k == kArpSpeed || k == kEchoSteps || k == kBassOctave || k == kKitNote || ring_note(k); }
    // A row's note now (the scale and key at the song's step): MIDI for the bass, pad and piano; for a voice's
    // MELODY, semitones from its recording's own pitch (row 5 the key's note).
    int note(int track, int row) const;
    // GAMME PERSO: a pad's note in semitones over the key, the scale's own when another is on (track -1: the song's).
    int degree(int track, int row) const;
    int comb_degree() const;                           // NOTE PEIGNE's, in semitones from the song's NOTE
    int comb_octave() const { int n = 0; for (uint32_t s = comb_scale(); s; s &= s - 1) n++; return n; }   // its notes in an octave
    uint32_t comb_scale() const;
    void start_perso(int scale);                       // the live block's PERSO made again: this scale, no track's pad moved
    bool move_pad(int track, int row, int by);         // PERSO: a pad's note moved, a track's or (-1) every track's; false: at its end
    void clear_pads(int track);                        // that track's pads back on the song's PERSO
    void clear_pad(int track, int row);                // (one of them)
    bool pads_moved(int track) const;                  // some pad of that track is off the song's PERSO
    int perso_from() const;                            // the scale the live block's PERSO was made from
    void perso_back(int row = -1);                     // the song's 8 pads (or that one) back on that scale (GAMME stays on PERSO, the tracks' own moves too)
    int8_t *pads_memory() { return &perso_[0][0][0]; }
    static constexpr uint32_t pads_bytes() { return uint32_t(kBlocks * (1 + kTrackCount) * kRows); }
    uint32_t pads_serial() const { return pads_serial_; }
    void adopt_pads(const int8_t *kept);               // the other blocks', read from the card (the live one's: the song's); null: none
    int song_steps() const;                                 // the song's own length, in 16ths
    // The whole mix's volume (0 silent to 10; 8 as made) and the echo's time (1-12 sixteenths).
    int volume() const { return volume_; }
    void take_master(float *l, float *r) { limiter_.take_peaks(l, r); }   // the mix's loudest since the last look
    uint32_t overs() const { return limiter_.overs(); }   // the end of the mix held down (would have clipped)
    void set_volume(int v) { volume_ = uint8_t(v < 0 ? 0 : v > kVolumeMax ? kVolumeMax : v); }
    // A track's instrument (OK on that track goes to the next): a drum kit, a bass, a pad, a piano or a wind.
    int instrument(int track) const { return instrument_[track]; }
    // The engine a track plays (kBass, kPad, kPiano on TRK 2-4; else the track itself). set_kind: another engine
    // for a free track, its settings as that engine's start (its notes kept).
    int kind(int track) const {
        const int k = track >= 0 && track < kTrackCount ? int(kind_[track]) : 0;
        return k >= 0 && k < kTrackCount ? k : 0;
    }
    void set_kind(int track, int kind);
    // An instrument heard before it is taken: the track's own, kept while another is tried (track -1: none is).
    struct Tried {
        int track = -1;
        uint8_t kind = 0, instrument = 0;
        int8_t param[kRows][kParamCount], synth[kMelodicSynth], tone[kToneSettings], strip[kStripAll], mix[kMixCount];
    };
    void try_instrument(Tried *was, int track, int kind, int instrument);
    void try_back(Tried *was);
    // Each drum pad's own sound, chosen from all of them: its kit and its kind of drum (as made: the track's kit,
    // the pad's own drum). set_instrument(kDrums, kit) gives the 8 pads that kit again.
    int drum_kit(int row) const { return drum_kit_[row]; }
    int drum_sound(int row) const { return drum_sound_[row]; }
    void set_drum(int row, int kit, int sound);
    // The track's octave (OCTAVE buttons, beside the TRK pads): -2 to 2, its notes 12 semitones each, on the pads
    // and the steps alike.
    // The octave the pads play in: the morceau's own (kept with it), or the hand's over it while a song plays (hold_octave; never written in the morceau).
    int octave(int track) const { const int held = octave_held_[track]; return held ? held - kOctaveHeld : octave_[track]; }
    static constexpr int kOctaveHeld = 64;            // (0: nothing held)
    void hold_octave(int track, int held) { octave_held_[track] = uint8_t(held); }
    // No note on any track: while it plays, a soft tick on each beat (set by the app; it stops with the first note).
    bool empty() const;
    // Nothing left in the song's reverb, DUB or a FLOU: what they do can change hands without a cut (the chips woken).
    bool dub_sounds() const { return !(chips::second_ok() ? chip_dub_.asleep() : dub_fx_.asleep()); }
    // (The echo too: simon, 25 Dec, every tail heard to its end before the card is written.)
    bool sends_silent() const { return verb_heard_ == 0 && echo_tail_ == 0 && !dub_sounds() && voice_blur_tail_[0] + voice_blur_tail_[1] + voice_blur_tail_[2] == 0; }
    // `beat`: how many STEPs a beat lasts, 4 to a bar (MODE SIMPLE, its STEPs eighths: 2).
    void set_metronome(bool on, int beat = 4) { metro_beat_ = uint8_t(beat); metronome_ = on; }
    void set_octave(int track, int o) { octave_[track] = int8_t(o < -kOctaveMax ? -kOctaveMax : o > kOctaveMax ? kOctaveMax : o); }
    // A track muted (FX + TRK): its steps and pads play nothing. Also recorded on the song's steps (REC): there,
    // what the step says; muted_now: as it plays now.
    bool muted(int track) const { return muted_[track]; }
    void set_muted(int track, bool on) { if (track >= 0 && track < kTrackCount) muted_[track] = on; }
    // Mute and solo are played live only (simon: no automation for them, the one exception to "everything is
    // recordable"): ON / OFF recorded on older songs' steps (mute_set / mute_on) is left in the file and never read.
    bool muted_now(int track) const { return muted_[track] && !(over_.given >> track & 1u); }   // (the song gives it back: over its own mute)
    // Mode song: a track cut by the place only (chain.hpp); the morceau's own mutes stay as they are.
    bool place_mutes(int track) const { return over_.mutes >> track & 1u; }
    void record_mute(int track, int step, bool on) {
        if (step < 0 || step >= kMaxSteps) return;
        pat_->mute_set_[step] = uint8_t(pat_->mute_set_[step] | (1u << track));
        pat_->mute_on_[step] = uint8_t(on ? pat_->mute_on_[step] | (1u << track) : pat_->mute_on_[step] & ~(1u << track));
        col_put(kColMuteSet, step, int8_t(pat_->mute_set_[step]));
        col_put(kColMuteOn, step, int8_t(pat_->mute_on_[step]));
    }
    bool has_mute_movements(int track) const {
        for (int s = 0; s < kMaxSteps; s++) if ((pat_->mute_set_[s] >> track) & 1u) return true;
        return false;
    }
    bool mute_written(int track, int step) const { return (pat_->mute_set_[step] & pat_->mute_on_[step]) >> track & 1u; }   // (muted by REC there)
    void clear_mute_movements(int track) {
        for (int s = 0; s < kMaxSteps; s++) {
            pat_->mute_set_[s] = uint8_t(pat_->mute_set_[s] & ~(1u << track));
            pat_->mute_on_[s] = uint8_t(pat_->mute_on_[s] & ~(1u << track));
        }
        col_changed();
    }
    // A track paused (live: TRK held + STOP): its notes stop playing, the playhead goes on; not a mute. Never saved.
    bool paused(int track) const { return (paused_ >> track) & 1u; }
    void set_paused(int track, bool on) { paused_ = uint8_t(on ? paused_ | (1u << track) : paused_ & ~(1u << track)); }
    bool any_paused() const { if (paused_) return true; for (int t = 0; t < kTrackCount; t++) if (paused_rows_[t]) return true; return false; }
    void resume_all() { paused_ = 0; for (int t = 0; t < kTrackCount; t++) paused_rows_[t] = 0; }
    // One note (a line of a track) paused on its own: the pad held and STOP; held and PLAY, it plays again.
    bool row_paused(int track, int row) const { return (paused_rows_[track] >> row) & 1u; }
    void set_row_paused(int track, int row, bool on) {
        paused_rows_[track] = uint8_t(on ? paused_rows_[track] | (1u << row) : paused_rows_[track] & ~(1u << row));
    }
    // SOLO is nothing but the mutes (simon, 23 Dec): every other track muted, by one gesture. Who is heard says it all: a track alone
    // is in solo (however it came to that), and the same gesture on it gives back the mutes there were before (none known: all
    // heard); on any other track, that one alone. The song on the card keeps those from before.
    struct Mutes { uint8_t now, before; bool kept; };         // a bit per track muted; those from before the solo, if known
    static constexpr uint32_t kAllTracks = (1u << kTrackCount) - 1u;
    Mutes mutes() const {
        uint32_t now = 0;
        for (int t = 0; t < kTrackCount; t++) now |= muted_[t] ? 1u << t : 0u;
        return {uint8_t(now), solo_before_, solo_kept_};
    }
    void set_mutes(Mutes m) {
        for (int t = 0; t < kTrackCount; t++) muted_[t] = m.now >> t & 1u;
        solo_before_ = m.before;
        solo_kept_ = m.kept;
    }
    int solo() const {                                 // the only track heard, or -1
        const uint32_t heard = ~uint32_t(mutes().now) & kAllTracks;
        for (int t = 0; t < kTrackCount; t++) if (heard == 1u << t) return t;
        return -1;
    }
    bool turn_solo(int track) {                        // true: alone now; false: the mutes from before
        const Mutes m = mutes();
        const int was = solo();
        if (was == track) { set_mutes({uint8_t(m.kept ? m.before : 0), 0, false}); return false; }
        set_mutes({uint8_t(kAllTracks & ~(1u << track)), was >= 0 && m.kept ? m.before : m.now, true});
        return true;
    }
    bool silent(int track) const { return muted_now(track) || place_mutes(track); }
    // An 8 BITS instrument on this free track (the last of its engine's list: 8B BASSE, 8B PIANO, 8B NAPPE).
    bool chip(int track) const { return melodic_slot(track) >= 0 && instrument_[track] == kInstrumentCount[kind(track)] - 1; }
    // Its sixteen knobs where its family starts them (chosen in F8's list): the 8 BITS settings by slot (chip.hpp).
    void chip_defaults(int track, bool movements = true);   // (movements: those of its settings cleared too)
    // Where a track's settings start (CLR held: back to these): an 8 BITS instrument's are its own, dry.
    int synth_start(int track, int q) const;          // (q: SON's four, then the synthesis')
    int param_start(int track, int p) const { return chip(track) && (p == kEcho || p == kReverb) ? 0 : kParamStart[kind(track)][p]; }
    void set_instrument(int track, int i);
    // The same, taken by hand: ARCHET where it starts.
    void pick_instrument(int track, int i);
    // ARCHET (simon), from a slow bow to the finger: VIOLONCEL's in PARTIELS' place, CONTREBAS' in CLAQUE's (as made: plucked).
    // Its synthesis slot, -1 on the others.
    int bow_slot(int track) const { return kind(track) == kPad && instrument_[track] == kPadCello ? kSoundSettings + 6 : kind(track) == kBass && instrument_[track] == kBassUpright ? 2 : -1; }
    int echo_time() const { return echo_time_; }
    void set_echo_time(int v) { echo_time_ = uint8_t(v < 1 ? 1 : v > kEchoWhole + kEchoWholeMax ? 127 : v == kEchoWhole ? 127 : v); }
    // The knob's place for a TPS DELAI (a whole-steps one's: the nearest), and its time in sixteenths.
    static int echo_knob(int v);
    static float echo_steps(int v) { return v > kEchoWhole ? float(v - kEchoWhole) : Dub::steps_of(v, Dub::kMarks); }

    // A drum's or the bass's settings (any of the bass's rows gives its one set), and the steps' movements.
    int param(int track, int row, int p) const { return param_[track][param_row(track, row, p)][p]; }
    // The drum kit's knob (no drum held, simon): added over every drum's own setting, which stays as it was.
    int kit(int p) const { return kit_[p]; }
    int kit_now(int p) const {                         // (its movement under the playhead)
        const int k = kit_move(p), m = k < 0 ? kNoMovement : moved_now(kColStrip + strip_lane(kDrums, k));
        return song_over(kDrums, p, m != kNoMovement ? m : int(kit_[p]));
    }
    int drum_synth(int row, int k, int step) const;    // a drum's own, the kit's over it
    int pad_over(int track, int row, int k, int step) const {   // what a voice's pad moves (PadOwn), on that step
        const int at = step < 0 ? int(master_head_) : step;
        return strip_at(track, kPadOwn + row * 8 + k, at);
    }
    int pad_with(int track, int row, int k, int step, int v, int least = 0, int most = kSoundMax) const {   // the track's setting v, this pad's over it
        const int by = pad_over(track, row, k, step);
        if (by == 0) return v;
        return v + by < least ? least : v + by > most ? most : v + by;
    }
    float drum_cut(int row, int k, int step) const {   // DEBUT (0), FIN (1) of its recorded sound: a part of it, 0 to 1
        return float(strip_at(kDrums, kDrumCut + row * 2 + k, step < 0 ? int(master_head_) : step) + kSoundMax) * (1.0f / float(2 * kSoundMax));
    }
    int drum_body(int row, int k, int step) const;     // the same: FORME (0), TENUE (1)
    // As far as the setting's own range is wide (what the screen draws): no turn left that changes nothing past it.
    static constexpr int kit_most(int p) { return p == kLength ? length_add_most(kDrums) : kParamMax[p] - kParamMin[p] > 127 ? 127 : kParamMax[p] - kParamMin[p]; }
    void set_kit(int p, int v) { kit_[p] = int8_t(v < -kit_most(p) ? -kit_most(p) : v > kit_most(p) ? kit_most(p) : v); }
    void set_param(int track, int row, int p, int value);
    // The movement recorded on a step, or kNoMovement.
    // What the screen shows on a step: its FORCE (0-127), its length in steps (0: not shown) and ROULE's hits (1: none).
    int step_force(int track, int row, int step, int page = kAnyPage) const { return value(track, row, kVelocity, step, page); }
    float step_span(int track, int row, int step, int page = kAnyPage) const;
    // A roll as its track keeps it: the hits and ACCELERE (roll_hits, roll_rush), over how many steps, PENTE (kSlopeMax at most).
    int roll_at(int track, int row, int step) const;
    int roll_length_at(int track, int row, int step) const;
    int roll_slope_at(int track, int row, int step) const;
    int step_hits(int track, int row, int step) const;
    float step_roll_steps(int track, int row, int step) const;   // DUREE ROUL: how many steps the roll covers (1: its own)
    float step_hit_at(int track, int row, int step, int hit) const;   // a roll\'s hit, in steps from the first (ACCELERE counted)
    int movement(int track, int row, int p, int step) const {
        if (step >= kExact) return movement_there(track, row, p, step);
        if (step >= kMaxSteps) return track == kDrums && step < kStepIds ? pat_->ext_move_[row][p][step - kMaxSteps] : kNoMovement;
        return step < 0 ? kNoMovement : pat_->movement_[track][move_row(track, row, p)][p][step];
    }
    void record_movement(int track, int row, int p, int step, int value);
    void clear_movements(int track, int row);
    void clear_movements(int track, int row, int p);   // that setting's only
    // CLR, a TRK or a pad held (simon): that track's settings, or that pad's own, as made, and their automations gone. The
    // notes stay as they are (their pitch, length, force, rolls, DECALE), the instrument and the recordings too.
    void settings_back(int track);
    void pad_back(int track, int row);
    // KEY's DEBUT and FIN are put around the sound as it is recorded: a part of it, not a setting to undo.
    bool kept_setting(int track, int p) const { return track == kVoice2 && (p == kStart || p == kEnd); }
    bool on_notes(int track, int p) const { return note_param(p) || voice_own(track, p) || (!is_voice(track) && (p == kRoll || p == kShape || p == kReverse)); }
    // An octave on a note's step (0: none), over HAUTEUR.
    void mark_octave(int track, int row, int step, int octaves) {
        if (step < 0 || step >= kMaxSteps) return;
        pat_->movement_[track][move_row(track, row, kPitch)][kPitch][step] =
            int8_t(octaves == 0 ? kNoMovement : 12 * (octaves < -2 ? -2 : octaves > 2 ? 2 : octaves));
    }
    // A note's own pitch on page 0 (kNoMovement: none; the other pages': note_movement).
    int pitch_movement(int track, int row, int step) const { return movement(track, row, kPitch, step); }
    int step_value(int track, int row, int p, int step, int page = kAnyPage) const { return own_value(track, row, p, step, page); }   // a step's own setting (its pitch over HAUTEUR)
    int octave_mark(int track, int row, int step) const {   // a note's octave on its step (marked, or an old song's whole octaves)
        const int m = step >= 0 && step < kMaxSteps ? pitch_plain(movement(track, row, kPitch, step)) : kNoMovement;
        return m != kNoMovement && m % 12 == 0 ? m / 12 : 0;
    }
    void clear_movement(int track, int row, int p, int step) {   // one step's
        if (step >= kExact && on_notes(track, p)) step = step >= kTile ? step - kTile : step - kExact;
        if (step >= kExact) { loop_write(track, par_lane(track, row, p), step, kNoMovement); return; }
        blocks_moved(track);
        moved_lane(par_lane(track, row, p));
        if (step >= kMaxSteps) { if (track == kDrums && step < kStepIds) pat_->ext_move_[row][p][step - kMaxSteps] = int8_t(kNoMovement); ext_serial_ = ext_serial_ + 1; }
        else if (step >= 0) pat_->movement_[track][move_row(track, row, p)][p][step] = int8_t(kNoMovement);
    }
    // Is anything recorded in a lane? Eight steps at a time (a lane: a multiple of 8 steps).
    static bool any_moved(const volatile int8_t *lane, int steps) {
        for (int st = 0; st < steps; st += 8) {
            uint64_t eight;
            __builtin_memcpy(&eight, const_cast<const int8_t *>(lane) + st, 8);
            if (eight != 0x8080808080808080ull) return true;      // (kNoMovement, eight times)
        }
        return false;
    }
    bool has_movements(int track, int row) const;
    bool has_movements(int track, int row, int p) const;   // that setting's only
    int value_at(int track, int row, int p, int step) const { return value(track, row, p, step); }
    // A note's length in the track's own units (drums and SPLIT 16 = the whole sound, bass quarter steps, pad and
    // KEY/LOOPER steps, piano half steps): the note's own, times the track's DUREE and the song's.
    float length_units(int track, int row, int step, int page = kAnyPage) const;   // the step's or the setting

    // The whole groove, to keep on the card and bring back (main context). load_from is false for a Song it can't
    // read (another version), and then changes nothing.
    void save_to(Song &song, int tempo) const;
    void save_head(Song &song, int tempo, int block = -1) const;       // save_to in pieces: all but the movements,
    void save_movements(Song &song, int track, int block = -1) const;  // then each track's movements
    void save_pages(Song &song, int slot, int block = -1) const;       // then each free track's octave pages (melodic_slot)
    // block (the undo list's): that block's notes and movements, live or not; -1 the live one. Given, load_from leaves the mutes.
    // A song's files taken into this groove while the other one plays: what goes on between two pieces of it (the sound's jobs). None: nullptr.
    void rest_with(void (*rest)(void *), void *of) { rest_of_ = of, rest_ = rest; }
    bool load_from(Song &song, int *tempo, int block = -1);   // an older song's steps are fitted to version 22 in it first

    // Plays a row now (a pad), velocity 1-127; release() ends a held bass note. render() does it at its next block.
    void hit(int track, int row, int velocity);
    // A note from MIDI IN: the row's note moved `shift` semitones (live, as the pads' OCTAVE), so any note plays exact.
    void hit_shifted(int track, int row, int velocity, int shift);
    // The pitch movement a note `incoming` (MIDI) needs on this row's step: what a recorded step then plays exactly.
    int midi_pitch(int track, int row, int incoming) const { return incoming - note(track, row) - value(track, row, kPitch, -1); }
    // MIDI OUT (CANAL OUT, MIDI D): each note started (steps, pads, arpeggio, echo) sent on, and off when it ends.
    // Drums and the SPLIT and LOOPER pads: 36 + the row (C1 to G1); the others their note. Audio context.
    void midi_all_off();
    // Every note let go at once (a song opened: no note left hanging from the last one, simon): the held notes released,
    // the arpeggios, echoes and rolls dropped, MIDI OUT all off. Asked from the main context, done at the next block.
    void hush() { hush_asked_ = hush_asked_ + 1; }
    void release(int track, int row);
    // A pad pressed again at once (a light touch, then the landing): the note it started, as firm as `velocity` (no new note).
    void lift(int track, int row, int velocity);
    bool held_by_hand(int track, int row) const {      // a pad's own note on a sampler track, still held (tests)
        const int s = voice_slot(track);
        for (int v = 0; v < kVoicePolyphony; v++) if (voice_pad_row_[s][v] == row && voices_[s][v].going()) return true;
        return false;
    }
    int winds_singing(int track) const {               // a pad track's winds going on their breath (tests)
        const int m = melodic_slot(track);
        int k = 0;
        for (int v = 0; v < kKeyVoices; v++) k += winds_[m][v].singing();
        return k;
    }
    int voices_sounding(int slot) const {              // a sampler track's voices still going (tests)
        int n = 0;
        for (const SliceVoice &v : voices_[slot]) n += v.active() ? 1 : 0;
        return n;
    }
    // Each track's VOLUME and PAN (main context), and their movements on the song's steps (as the master's).
    int track_volume(int t) const { return track_volume_[t]; }
    int track_pan(int t) const { return track_pan_[t]; }
    void set_track_volume(int t, int v) { track_volume_[t] = int8_t(v < 0 ? 0 : v > kTrackVolumeMax ? kTrackVolumeMax : v); }
    void set_track_pan(int t, int v) { track_pan_[t] = int8_t(v < -kPanMax ? -kPanMax : v > kPanMax ? kPanMax : v); }
    int volume_movement(int t, int step) const { return pat_->volume_movement_[t][step]; }
    void record_volume(int t, int step, int v) { if (step >= 0 && step < kMaxSteps) set_moved(pat_->volume_movement_[t][step], kColVol + t, step, int8_t(v)); }
    int track_volume_now(int t) const;
    int track_pan_now(int t) const;
    // The track's mix (the knobs of the base screen), all four alike: the setting, the step's movement or the
    // setting, the movements recorded on the song's steps.
    int mix(int t, int w) const { return mix_setting(t, w)[0]; }
    void set_mix(int t, int w, int v) { mix_setting(t, w)[0] = int8_t(v < kMixMin[w] ? kMixMin[w] : v > kMixMax[w] ? kMixMax[w] : v); }
    int mix_now(int t, int w) const;
    int mix_movement(int t, int w, int step) const { return step >= kExact ? loop_read(t, mix_col(t, w), step) : int(mix_moves(t, w)[step]); }
    void record_mix(int t, int w, int step, int v) { if (step >= kExact) loop_write(t, mix_col(t, w), step, v); else if (blocks_moved(t), step >= 0 && step < kMaxSteps) set_moved(mix_moves(t, w)[step], mix_col(t, w), step, int8_t(v)); }
    void clear_mix_movement(int t, int w, int step) { if (step >= kExact) loop_write(t, mix_col(t, w), step, kNoMovement); else if (step >= 0 && step < kMaxSteps) set_moved(mix_moves(t, w)[step], mix_col(t, w), step, kNoMovement); }
    bool mix_moving(int t, int w) const { return lane_own(mix_col(t, w)) ? loop_has(mix_col(t, w)) : any_moved(mix_moves(t, w), kMaxSteps); }
    void clear_mix_movements(int t, int w) { loop_clear(t, mix_col(t, w)), blocks_moved(t); for (int s = 0; s < kMaxSteps; s++) mix_moves(t, w)[s] = int8_t(kNoMovement); col_changed(); }
    // The processor's guard (main context, from Enaga's audio load): 0 all, 1 fewer notes and voices at once,
    // 2 fewer still and no FLOU. So the sound thins out instead of the app stopping.
    void set_lean(int level) { lean_ = uint8_t(level); }
    int lean() const { return lean_; }
    // How many tails of this track's notes (RELACHE), and echoes (ECHO MIDI), the guard has taken: a knob that does nothing can say why.
    uint32_t lean_tails(int track) const { return lean_tails_[track]; }
    uint32_t lean_echoes(int track) const { return lean_echoes_[track]; }
    void stop_loop(int row) { loop_stops_[row] = loop_stops_[row] + 1; }   // a LOOPER loop going round: it ends
    // Live recording put a hit on `step` just before it plays: the sequencer leaves that one out, since the pad
    // already played it. Applies to the next step the sequencer plays only.
    void skip_next(int track, int row, int step, int page = kAnyPage);   // (page: that octave's note only)

    // Times each row has played (pad or sequencer), for the screen and LEDs to flash.
    uint32_t fired(int track, int row) const { return fired_[track][row]; }
    // A row's note still sounding and not let go (its pad lit from the note's start to its end). Main context, read
    // as it goes (only the LEDs): a drum until it has rung out, a held note until let go (or rung out, struck ones).
    bool row_sounding(int track, int row) const;
    // ARPEGE going on this track's notes (its own or the song's, with RYTHME ARP up): a pad held repeats (the screen says ARP).
    bool arp_on(int track) const;
    int32_t arp_every(int track, int step) const;     // RYTHME ARP: frames between notes (its times; STRUM: the last)
    // The step a row played last (0 to its length - 1), or -1 before the first after a start.
    int playhead(int track = kDrums, int row = 0) const { return playhead_[track][row]; }
    void reset_playhead() {
        for (int t = 0; t < kTrackCount; t++)
            for (int r = 0; r < kRows; r++) playhead_[t][r] = -1, prefired_[t][r][0] = prefired_[t][r][1] = 0;
        master_head_ = -1;
        auto_at_ = 0;
    }

    // ---- audio context ----

    // Adds every track to left and right (frames <= kRenderFrames), starting the steps that fall in `ticks`
    // (from enaga::clock::ticks) on their own frame.
    void render(const enaga::clock::Tick *ticks, uint32_t tick_count, float *left, float *right, uint32_t frames);
    // The same a part at a time, 0 to kRenderParts - 1, all given the same (app/ahead.hpp: a job left and taken up again).
    // (the notes, the drums, the drums' second half when brief, the other tracks, the sends, the master)
    static constexpr int kRenderParts = kTrackCount + 4;
    static constexpr int kDrumPart = 1, kSendsPart = kTrackCount + 2, kMasterPart = kTrackCount + 3;
    // audio() computing (app/ahead.hpp): the drums in two parts, a whole job of them can take longer than its block.
    void set_brief(bool on) { brief_ = on; }
    static constexpr uint32_t kLeadJobs = 5, kStepsLate = kLeadJobs * kJobFrames;   // the steps, sequenced that long before they are heard
    void render_part(int part, const enaga::clock::Tick *ticks, uint32_t tick_count, float *left, float *right, uint32_t frames);
    // The clock as it was when the block was filed (app/ahead.hpp: the sound is computed a little later), for
    // render() to read instead of the clock now; null: the clock now.
    void set_clock_view(const enaga::clock::State *clock) { clock_view_ = clock; }
    // The export (bounce.cpp; main context, audio() out of the way, the chains on): a job of kJobFrames as render() makes it,
    // the mix in left and right, and each track apart in `stems` with its own share of the delay and the reverb.
    void render_stems(const enaga::clock::Tick *ticks, uint32_t tick_count, float *left, float *right, Stems &stems);
    // The job about to be computed: the block (audio()'s own count) its first 64 frames' MIDI OUT notes leave at.
    void set_midi_base(uint32_t block) { wire_base_ = block, wired_ = true; }
    void send_wires(uint32_t block);                   // audio(), each block
    void hold_midi(bool on) { midi_hold_ = on; }       // MIDI OUT: nothing sent while a song is exported
    bool has_notes(int track, int block) const;        // a note on any of that block's steps
    int bars_of(int block) const;                      // song_bars() of any block
    // A pattern's lengths as its file has them (the song's; a block's, kAt bytes into it), and the bars they make.
    struct Bars {
        static constexpr uint32_t kAt = 2 * kTrackCount * kRows * kBars;
        uint8_t length[kTrackCount][kRows], per_bar[kTrackCount][kRows];
        int bars() const;
    };
    uint16_t blocks_shape() const {                    // each block's bars, 4 bits a block, 0 one that is off (whatever a place cuts)
        uint32_t s = 0;
        for (int b = 0; b < kBlocks; b++) if (mask_ >> b & 1) s |= uint32_t(bars_of(b)) << 4 * b;
        return uint16_t(s);
    }

private:
    // A row's next step is due (count: its steps since the start). Drums: row r; the bass and the voice: all their
    // rows (r 0).
    void start(int track, int row, float velocity, int step);   // step: whose movements, or -1
    bool skipped(int track, int row, uint32_t index);
    int8_t mix_order_[kTrackCount] = {};             // the tracks as this block mixes them (render_notes)
    void render_notes(const enaga::clock::Tick *ticks, uint32_t tick_count, uint32_t frames);
    void render_sends(float *left, float *right, uint32_t frames);
    void render_master(float *left, float *right, uint32_t frames);
    void keep_peaks();
    void mix_track(int t, float *left, float *right, uint32_t frames);
    void mix_drums(float *left, float *right, uint32_t from, uint32_t n);
    // The notes kept for their moment (mix_track): start() files them while filing_ is on, for the 64 frames filing_at_
    // (counted since the start), and the track plays them when it gets there.
    static constexpr int kFiledNotes = 128;
    struct FiledNote {
        uint8_t track, row;
        int16_t step;
        uint32_t at;
        float velocity;
        int32_t gate, bass_gate;                       // arp_gate_ as it was; the bass's length (set_bass_gate; -2: none)
        int32_t shift;                                 // arp_shift_ as it was
        int32_t page;                                  // arp_page_ as it was (MIDI's: the note's page)
        float longer;                                  // note_long_ as it was
        bool repeat;                                   // one of ECHO MIDI's
        uint8_t shade;                                 // shade_ as it was
    };
    FiledNote filed_[kFiledNotes];
    int filed_count_ = 0;
    static constexpr int kSongStep = -3;               // a note played over the song: a step of its own, with the settings, like a pad's
    uint32_t filing_at_ = 0, halves_ = 4 * (kLeadJobs + 1) * (kJobFrames / kHalfFrames), part_from_ = 0;   // (halves_: 64s sequenced so far, from a whole number of rings, so that playing_ never goes under 0; part_from_: where the part being mixed starts)
    bool filing_ = false;
    void play_filed(int track, uint32_t at);
    bool has_filed(int track, uint32_t at) const;
    // The two chains (simon, 22 Dec: the track open and the master first, the others in the time left, "lazy"). The steps
    // are sequenced kLeadJobs jobs before they are heard: a track nobody touches computes two jobs at once, twice in a row (a quarter of the code and
    // data read again: the cache), well before they are due (work_ahead), into a ring of kRingJobs jobs; the track open, or one
    // played a moment ago, its job when it is due, its pads as quick as ever. One not ready in time: the same.
    static constexpr uint32_t kJobHalves = kJobFrames / kHalfFrames, kRingJobs = kLeadJobs + 1;
    static constexpr int kTouchedJobs = 4 * 48000 / int(kJobFrames);   // (4 s)
    bool chains_ = false, brief_ = false;
    volatile int live_track_ = kDrums;
    uint32_t playing_ = 0;                             // the first 64 frames of the job heard
    uint32_t done_[kTrackCount] = {};                  // each track, computed up to there
    // A track that ducks, computed before the drums are: its sound up to POMPE, and what its end needs, for each 64 frames that begin a piece.
    static constexpr uint32_t kHalves = kRingJobs * kJobHalves;
    struct Tail { float l, r, send, verb, trem, trem_step, beat; uint32_t frames; int slot; };   // (its gains, TREMOLO, the beat there; slot: mix_gain_'s)
    uint32_t owed_[kTrackCount] = {};                  // (in the mix up to there: done_, but for such a track)
    bool holding_ = false;
    uint32_t part_at_ = 0;
    float *out_l_ = nullptr, *out_r_ = nullptr;        // (the mix the track being computed goes to)
    float held_[kTrackCount - 1][kRingJobs * kJobFrames];
    Tail tails_[kTrackCount - 1][kHalves] = {};
    void add_side(int m, const float *side, uint32_t n, float l, float r, float *ol, float *orr);
    void end_track(int t, float *mono, uint32_t from, uint32_t n, const Tail &tail);
    void mix_tail(int t, float *mono, uint32_t from, uint32_t n, const Tail &tail);
    void finish(int t, uint32_t to);
    int touched_[kTrackCount] = {};
    static constexpr int kLateMidi = 64;
    FiledNote midi_late_[kLateMidi];                   // MIDI OUT's notes of the tracks ahead, sent in their job
    int midi_late_count_ = 0;
    uint32_t starting_at_ = 0;                         // (play_filed: the 64 frames its notes are heard in)
    float bus_l_[kRingJobs * kJobFrames] = {}, bus_r_[kRingJobs * kJobFrames] = {};
    float beats_[2 * kRingJobs] = {};                  // each job's beat (beat_block_), from the steps' to the one heard
    bool click_next_ = false;                          // (the metronome's tick, heard in its job)
    uint32_t click_job_ = 0;
    uint32_t col_since_ = 0;                           // the job col_ took its step at: before, col_was_ (moved_now)
    void next_job();
    static uint32_t ring(uint32_t at) { return at % kHalves * kHalfFrames; }
    void look_from(uint32_t at) { cols_ = !chains_ || int32_t(at / kJobHalves - col_since_) >= 0 ? col_ : col_was_; }
    void compute(int track, uint32_t at, uint32_t frames, float *left, float *right);
    void follow_kick(const float *mid, uint32_t from, uint32_t n);
  public:
    void set_chains(bool on) { chains_ = on; }        // before the first render
    void set_live_track(int track) { live_track_ = track; }   // main context: the track open
    static constexpr int kAllAhead = -2;               // (as that track: none, not even one just played: a passage of the song, simon, 26 Dec)
    // In the time left once every job filed is computed: one track, two jobs ahead. False: nothing to do.
    // brief: from audio(), one job, and only a track whose job fits in `room` (cycles).
    bool work_ahead(bool brief = false, uint32_t room = 0xffffffffu, const uint32_t *until = nullptr);   // (until: nothing from there on, sequenced()'s count)
    // The parts of the next job (its first one computed already: begun) that are ready: the tracks ahead (a bit a part).
    uint32_t parts_ready(bool begun) const;
    // Mode song, the song that has left: `dry` (gliding, 0 at the end) what is still heard of its tracks; then ring_out() alone:
    // no track any more, its delays and its reverb ringing on through its own GLOBAL. ringing(): they still sound.
    void set_dry(float to) { dry_to_ = to; }
    // What the song does to it now (audio context, each job): its volume, FILTRE and DUB over its own GLOBAL, the tracks cut.
    void set_over(const chain::Over &o) { over_ = o; }
    // Its tracks' lines (simon: two levels): the song's value instead of the setting's own and of its movements, which stay as they are and
    // come back with the line gone. `along` the place, 0 to 1; no tracks: none. drop_line: that one, at once (a hand on the setting).
    void song_lines(const chain::Tracks *lines, int place, float along, const chain::Live *live = nullptr);
    // The notes played over the song (chain::Notes): those of its place, counted from tick `from` of this groove's clock; nullptr: none.
    void set_song_notes(const chain::Notes *notes, int place, int32_t from) {
        if (notes == song_notes_ && place == notes_place_ && from == notes_from_) return;
        if (notes == song_notes_) notes_prev_place_ = notes_place_, notes_prev_from_ = notes_from_;   // (the job a place begins in still holds ticks of the one before)
        else notes_prev_place_ = -1;
        song_notes_ = notes, notes_place_ = place, notes_from_ = from, notes_next_ = -1;
    }
    uint32_t hits(int track) const { return track_hits_[track]; }   // the notes it has started (tests)
    bool line_moves(int track, int kind, int what) const { return line_at(track, kind, what) >= 0; }
    bool song_line(int l) const { return song_on_ >> l & 1u; }
    // A note setting as the song has it: v, the morceau's, with what the song adds or takes off.
    int song_over(int track, int p, int v) const { return song_params_ && song_v_[track][p] != kNoMovement ? song_param(track, p, v) : v; }
    int song_param(int track, int p, int v) const;
    void ring_out(float *left, float *right, uint32_t frames);
    bool ringing() const { return echo_tail_ > 0 || verb_tail_ > 0 || ring_dub_ > 0; }
    // The groove nobody hears: whatever still sounds in it, frozen when it left, taken out a piece a call (about a millisecond). false: done.
    bool rinse(int step);
    void ring_again() { dry_ = dry_to_ = 1.0f, ring_dub_ = 0; }
  private:
    void set_bass_gate(int track, int32_t gate);
    void render_bass(int track, float *mono, uint32_t n, uint32_t frames48);
    float keys_last_[kMelodicCount] = {};             // (the same for a CHOEUR: mix_keys)
    bool keys_owed_[kMelodicCount] = {};
    struct Raise { float in[7], out[4], owed; bool fine; };        // (a track's way from 24 kHz to 48: the frames from before)
    Raise raise_[kMelodicCount] = {};
    void raise(int m, const float *in, float *out, uint32_t n, bool owed, bool fine);
    float bass_last_[kMelodicCount] = {};             // (a bass's last frame at 24 kHz: mix_bass)
    uint32_t bass_owed_ = 0;                          // (a bit a bass: that frame still to give)
    float tamed(int track, uint32_t n);                           // the gain that keeps a sound's own settings from bringing power
    ToneMix mod_mix(int track);
    static float vibrato_in(float age, int delay, float rate);
    float common_turn(int track, int m);                   // the colour settings of a free track at the playhead, as its engine takes them
    float mod_now(int track, int i) const;              // one of them (0 to 1), at the playhead
  public:
    // A track's gain as it is now, its louder side: its VOLUME and PAN.
    float track_gain(int t) const { return gain_l_[t] > gain_r_[t] ? gain_l_[t] : gain_r_[t]; }
    // The vu-meters (GLOBAL's lines, the bar at the top) and the mix's: on while shown; a track's loudest since the last read (then 0).
    void set_meters(bool on, bool mix) { meter_on_ = on; limiter_.watch(mix); }
    float take_meter(int track) { const float m = meter_[track] > meter_r_[track] ? meter_[track] : meter_r_[track]; meter_[track] = 0.0f; meter_r_[track] = 0.0f; return m; }
    // Left and right, the loudest since the last look (the bar at the top).
    void take_meters(int track, float *l, float *r) { *l = meter_[track], *r = meter_r_[track]; meter_[track] = 0.0f; meter_r_[track] = 0.0f; }
  private:
    float mod_of(int track, int i, int step) const { return float(synth_at(track, 0, kSoundSettings + i, step)) * (1.0f / float(kSoundMax)); }
    void mix_bass(int track, uint32_t from, uint32_t n);
    void start_voice(int track, int row, float velocity, int step);
    struct Stem {
        volatile uint32_t frames = 0;                  // (first: read at +4, GCC bumped the address twice, tools/build.py)
        const int16_t *volatile data = nullptr, *volatile more = nullptr;
        volatile uint32_t split = 0, length = 0, ring = 0, lo = 0, hi = 0;
        volatile float l = 0.0f, r = 0.0f, base = 0.0f, speed = 1.0f;
        volatile bool mono = false, leave = false;
    };
    static constexpr int kStemHeads = 4;               // a round and the tails of those before it
    static constexpr uint32_t kStemSlack = 4800;       // this near its end, its step starts the next round
    static constexpr uint32_t kStemFade = 768;         // the card this late (in frames still there): it fades, without a click
    static constexpr float kStemRateMost = 4.0f;
    struct StemHead {
        uint32_t at = 0, frac = 0;                     // where it is, and between two frames (32 bits)
        float gain = 0.0f;
        bool on = false, gone = false, late = false;
        float beat = 0.0f, base = 0.0f;                // the song's beat at its frame 0, for that base
    };
    struct StemPlay { StemHead head[kStemHeads]; int8_t now = 0; bool held = false; int16_t step = -1; };
    Stem stem_[kRows];
    volatile bool stems_any_ = false, outside_ = false;
    volatile uint32_t stems_late_ = 0;
    float stem_beat_ = 0.0f;                           // beats a frame, eased (the tempo turned: no jump of pitch)
    float stem_rate(int row) const {                   // its frames for one of ours
        const float base = stem_[row].base, speed = stem_[row].speed, bent = stem_beat_ * (60.0f * float(ENAGA_SAMPLE_RATE)) / (base > 0.0f ? base : 1.0f);
        const float off = bent - 1.0f, k = !(base > 0.0f) || (off < 2e-6f && off > -2e-6f) ? speed : speed * bent;
        return k > kStemRateMost ? kStemRateMost : k < 0.05f ? 0.05f : k;
    }
    static const int16_t *stem_span(const Stem &s, int32_t from, uint32_t count, int16_t *hold);
    StemPlay stem_play_[kRows];                        // (audio context)
    void start_stem(int row, int step, bool on);
    void stop_stem(int row);
    void mix_stems(float *left, float *right, uint32_t from, uint32_t n);
    void ease_beat(uint32_t n);
    struct LoopSettings {
        float from, to, ratio, filter, robot, soft, seam, level;
        bool reverse;
    };
    void loop_settings(int row, int step, uint32_t length, LoopSettings *l, float progress = 0.0f, int turn = 0) const;
    void fine_span(int track, int row, int step, uint32_t length, float *from, float *to) const;
    void update_loops();
    int voice_raw(int track, int row, int which) const;
    void follow_voices(int track, uint32_t frames);
    bool join_loop(int row);
    bool loop_clean(int row, uint32_t length, const LoopSettings &l) const {
        const float *const x = worn_[kRows + kVoiceTracks + row];
        return l.from == 0.0f && l.to == float(length - 1) && x[0] == 0.0f && x[length - 1] == 0.0f;
    }
    static constexpr float kLoopUnheard = 1e-4f;       // (-80 dB)
    volatile uint8_t loop_hush_ = 0;
    volatile uint32_t joins_[kRows] = {}, join_tick_[kRows] = {};
    volatile int16_t join_step_[kRows] = {};
    uint32_t joins_heard_[kRows] = {};                 // (audio context)
    int loops_turn_ = 0;                             // whose settings are read this block
    void track_gains(int t, float *left, float *right) const;   // smoothed (gain_l_, gain_r_)
    void target_gains(int t, float *left, float *right) const;  // as the settings and the step say now
    void smooth_gain(int track, uint32_t frames);
    float gain_l_[kTrackCount] = {}, gain_r_[kTrackCount] = {};   // (audio context) each track's, gliding (no click)
    uint32_t gains_set_ = 0;                           // (a bit a track)
    void mix_voice(int track, uint32_t from, uint32_t n);
    void mix_keys(int t, uint32_t from, uint32_t n);
    void add_under(const float *one, float *mono, uint32_t n, int m, int row, float from, float to, bool half = false, bool apart = false);   // SUB (apart: the note itself not added)
    int32_t gate_frames(int track, int step, int row = 0, int page = kAnyPage) const;   // a step's note length, in frames
    float step_frames(int track, int row) const;      // a row's step, in frames
    void run_later(uint32_t frames);                  // the rolls' and the arpeggios' notes due in this block
    void start_roll(int track, int row, int step, float *velocity);   // ROULE: the hits after this one, if any (the first one's velocity)
    // ARPEGE: the rows to play (a single note: with two above it), one after the other; false when it is off.
    void start_arp(int track, const bool *rows, int step, float velocity);
    int value(int track, int row, int p, int step, int page = kAnyPage) const;
    struct Pattern;
    void turn_notes(Pattern &p, int track, bool pages);
    void turn_blocks(int track, int was, int k, int except, bool lengths);
    int whole_pitch(int track, int row, int step) const;   // the bass, KEY: a note's own, its octave in it (0: none)
    int own_value(int track, int row, int p, int step, int page = kAnyPage) const;   // without the song's DUREE
    // An amount (FORCE, the sends, the effects) as 0 to 1; or as 0 to 10, as the effects counted before (1 at least
    // if on): ROULE's hits, ARPEGE's speed, BEGAIE's cuts.
    float amount(int track, int row, int p, int step) const { return float(value(track, row, p, step)) * (1.0f / float(kAmountMax)); }
    int tenth(int track, int row, int p, int step) const {
        const int v = value(track, row, p, step), t = (v * 10 + kAmountMax / 2) / kAmountMax;
        return v <= 0 ? 0 : t < 1 ? 1 : t;
    }   // the step's movement, or the setting

    // Main context writes:
    // Blocks (see above): the pattern arrays copied out / in as bytes, the live one, which are on.
    uint32_t pattern_copy(uint8_t *buffer, bool out);
    void swap_to(int block);
    uint8_t *mem_ = nullptr;
    volatile float own_tempo_ = 0.0f;
    float dry_ = 1.0f, dry_to_ = 1.0f;
    uint32_t ring_dub_ = 0;
    volatile uint8_t live_ = 0, mask_ = 1, pending_ = 255;
    // Each block's GAMME and TONALITE (simon 21 Dec): the live block's are master_'s; the others wait here, swapped in
    // with their block. A block made (on, copied) takes the one it comes from. Kept in the blocks file's header.
    int8_t block_tone_[kBlocks][2] = {};
    uint8_t tone_set_ = 1;                               // the blocks whose tone_ is their own
    void tone_into(int b, int from);                     // block b's tone: block from's
    uint32_t block_start_ = 0;                         // the bar (since PLAY) the block playing began on
    bool used_ = false;
    volatile uint32_t serial_ = 0;
    uint32_t pattern_bytes_ = 0;
    // A free track's voices (kKeyVoices): each plays a note, its line and octave page (note_code); a line's page alone on its
    // step plays on the voice of its number when that one is free, so a held note and shorter ones on the same line both sound.
    static constexpr int note_code(int row, int page) { return row + (page + kPageMax) * kRows; }   // (hides the lengths' own: easydaw::note_code in here)
    int8_t voice_note_[kMelodicCount][kKeyVoices];   // (-1: none yet; set in the constructor)
    int voice_for(int m, int code) const;            // the one a note starts on: its own again, a silent one, a hurried one
    float note_force(int track, int row, int step, int page) const;
    void start_key(int track, int row, int page, float velocity, int step);
    uint16_t hurried_[kMelodicCount] = {};           // a bit per voice sent away for a newer note (fading)
    uint16_t live_keys_[kMelodicCount] = {};         // a bit per voice whose note was played live on a pad (kept before the sequencer's)
    uint32_t key_order_[kMelodicCount][kKeyVoices] = {};   // when each voice's note began (the oldest goes first)
    uint32_t key_clock_ = 0;
    uint16_t keys_live_[kMelodicCount] = {};         // a bit per voice (pad, piano or wind) that may sound (start sets it, mix_keys clears it)
    float poly_gain_[kMelodicCount] = {1.0f, 1.0f, 1.0f};   // a free track's level with many notes at once (mix_keys)
    // The pattern: what differs from block to block, in the order the block store keeps it (BLOCS.BIN: no padding,
    // every part an even size). The live one is one of the store's blocks (pat_), so a block change is a pointer
    // (version 1.3: no 90 KB copied in the audio block at the bar, which clicked).
    struct Pattern {
        volatile uint16_t rows_[kTrackCount][kRows][kBars];
        volatile uint8_t length_[kTrackCount][kRows], per_bar_[kTrackCount][kRows];
        volatile uint8_t count_[kTrackCount][kRows][kBars], stretch_[kTrackCount][kRows][kBars];
        volatile int8_t movement_[kTrackCount][kRows][kParamCount][kMaxSteps];
        volatile int8_t volume_movement_[kTrackCount][kMaxSteps], pan_movement_[kTrackCount][kMaxSteps];
        volatile int8_t eq_movement_[2][kTrackCount][kMaxSteps];
        volatile int8_t tone_moves_[kToneSlots][kToneSettings][kMaxSteps];
        volatile int8_t synth_mv_[kSynthLanes][kMaxSteps];
        volatile uint8_t mute_set_[kMaxSteps], mute_on_[kMaxSteps];
        volatile int8_t master_movement_[kMasterAll][kMaxSteps];
        volatile uint16_t ext_rows_[kRows][kExtPages];
        volatile uint8_t ext_count_[kRows][kExtPages];
        volatile int8_t ext_move_[kRows][kParamCount][kExtSteps];
        volatile int8_t strip_mv_[kStripLanes][kMaxSteps];
        volatile int8_t page_mv_[kMelodicCount][kRows][kPageLanes][kMaxSteps];   // the octave pages (note_pages)
    };
    int the_page(int track, int row, int step, int page) const {   // the page meant: 0 off the pad and the piano
        if (page == 0 || !paged(track) || step < 0 || step >= kMaxSteps) return 0;
        if (page != kAnyPage) return page;
        const uint32_t on = note_pages(track, row, step);
        if (on == 0 || (on >> kPageMax & 1u)) return 0;
        for (int k = 0; k < kNotePages; k++) if (on >> k & 1u) return k - kPageMax;
        return 0;
    }
    Pattern base_ = {};                         // the live pattern until init() makes the store (and while a file loads)
    Pattern *pat_ = &base_;                     // (not volatile: read at every step and note, a reload each time cost 2 points)
    Pattern *pattern_of(int b) const { return b < 0 || b >= kBlocks || b == live_ || !mem_ ? pat_ : const_cast<Groove *>(this)->slot(b); }
    Pattern *slot(int b) { return reinterpret_cast<Pattern *>(mem_ + 16 + uint32_t(b) * pattern_bytes_); }
    // The drums' pages past each bar's first (see step_id): their notes, their counts, their movements.
    volatile int8_t synth_val_[kSynthLanes] = {};
    volatile int8_t strip_val_[kStripLanes] = {};
    int8_t strip_buf_[kStripLanes * (1 + kMaxSteps)] = {};
    volatile uint32_t strip_serial_ = 0;
    struct StripState {                               // COUPE BAS (gliding) and LARGEUR's late copy, a free track's
        float s1 = 0.0f, s2 = 0.0f;                   // the analog FILTRE's two states
        float env = 0.0f;                             // ENV FILTRE: 1 as a note starts, falling
        uint32_t seen = 0;                            // (the notes it has started for)
        bool rising = false;                          // ENV FILTRE's attack (a few ms, not a jump: a jump clicked on BP, simon)
        float g_was = -1.0f, a_was = 0.0f;            // the filter's coefficients at the end of the last block (glided across the next)
        float k_was = 0.0f, back_was = 1.0f, wl_was = 1.0f, wb_was = 0.0f, wh_was = 0.0f;   // (the same for its peak, level, mix)
        float on = 0.0f, steep_was = 0.0f, wb2_was = 0.0f, l2_was = 0.0f;            // the filter heard (1) or left out, wide open (0): faded over a block
        float freq = 1.0f, reso = 0.0f, wl = 1.0f, wb = 0.0f, wh = 0.0f, side_l = 0.0f, side_r = 0.0f, lofi = 0.0f, lofi_was = 0.0f;
        float s3 = 0.0f, s4 = 0.0f, steep = 0.0f;     // the 24 dB second stage, its share (gliding)
        float wah = 0.0f, wah_open = 0.0f, wah_way = 1.0f, wah_env = 0.0f, w1 = 0.0f, w2 = 0.0f, wah_g = 0.0f;   // the bass's WAH: its mix, its sweep (up to 1 as a note starts), its band-pass, its last cutoff (0: none)
        uint32_t wah_seen = 0;
        bool wah_rising = false;
        float lofi_set = -1.0f;                       // (the tape as set last: LOFI's amount)
        enaga_delay_line late = {nullptr, 0, 0};
        bool late_cold = true;                         // (LARGEUR off: its late copy not kept)
    };
    StripState strip_state_[kTrackCount + 1];        // a track each (the drums: their left; the last: their right)
    enaga::dsp::Tape lofi_[kTrackCount];             // LOFI: Enaga's tape (stereo: the drums' kit both sides in one)
    float strip_late_[kTrackCount][1024] = {};
    // A drum's ANNEAU (its amount and note as last worked out), and the movements of its step (FLANGER's two, ANNEAU's two).
    struct Ring {
        float dry = 1.0f, wet = 0.0f, low = 0.0f, phase = 0.0f, inc = 0.0f;
        int16_t wait = 0, step = -2;
        int8_t amount = 0, note = -1, over = 0, moves[4] = {kNoMovement, kNoMovement, kNoMovement, kNoMovement};
        bool on = false;
    };
    void keep_moves(int s);
    void ring_set(Ring &r, int amount, int note, int over, float first);
    Ring ring_[kSoundCount];
    int kit_moves_[4] = {};                            // the kit's FLANGER, TEMPS FLANG, ANNEAU, NOTE ANNEAU over the drums' (kKitFlange...), read once a block
    struct Flange { float time = 0.0f, feed = 0.0f; uint32_t at = 0; };   // a drum's FLANGER: gliding, where it writes
    Flange flange_[int(kSoundCount) + int(kTrackCount) + 1];       // the 8 drums, then a track each (+ the drums' right)
    float flange_buf_[int(kSoundCount) + int(kTrackCount) + 1][512] = {};
    void flanger(int s, float *mono, uint32_t n, bool half = false);   // (half: at 24 kHz)
    float drum_last_[4] = {};                         // (the last frame at 24 kHz: the kit's two sends)
    Airy kit_air_[2] = {};                            // (the kit, left and right: airy)
    bool drum_owed_ = false;                          // (that frame still to give, first of the next range)
    void ring(int s, float *mono, uint32_t n);
    void flange(int i, float feed, float time, float *mono, uint32_t n, int i2 = -1, float *right = nullptr);
    struct Echo {                                     // ECHO MIDI: a step's notes again, later and softer
        int32_t frames = -1, every = 0, gate = -1;
        int left = 0, step = 0;
        uint32_t rows = 0;
        float velocity = 0.0f, factor = 0.0f;
        int8_t shift = 0, page = 0;                    // (a note of the song's: Groove::song_note)
    };
    Echo echoes_[kTrackCount][4];
    uint8_t echo_next_[kTrackCount] = {};
    bool repeat_ = false, left_out_ = false;          // the note starting is one of ECHO MIDI's; it found no room
    static constexpr int kNoCode = 127;
    bool repeat_room(int track, int row, int code) const;   // (code: a key's note_code, SPLIT's and KEY's voice_code)
    // What SPLIT's or KEY's voice plays, to know the same note again: SPLIT its pad, KEY its pitch.
    int voice_code(int track, int row, int step) const { return track == kVoice2 ? note(track, row) + pitch(track, row, step) : row; }
    uint32_t echoing_ = 0;                            // a bit per track with an echo to come
    // VARIATION MIDI: what a step reads of it, once (play_steps); each at 0: the step as written, no dice thrown.
    struct Vary { int ghost, holes, other, human, shade; };   // (shade: a drum's own HASARD)
    Vary vary_at(int track, int step) const;
    int8_t body_knob_[4] = {-1, -1, -1, -1};           // the drums' A-D on FORME (0) or TENUE (1)
    int8_t swing_knob_ = -1;                          // which of the drums' A-D is on SWING (aim_knob; -1: none)
    float drum_swing(int row, int step) const;        // the drums' SWING on a step
    int drum_late(int row, int step, int j) const;
    Vary drum_vary(int row, int step, const Vary &kit) const;   // a drum's own, the kit's over it
    bool drum_used(int row) const;                    // has notes in what the drums play
    // (by: the track's, or the drums' 8, one each: by[r * each])
    uint32_t left_out(int track, uint32_t rows, int j, const Vary *by, int each);              // TROUS: the notes still there
    int other_row(int track, int row, uint32_t rows, int amount);                // HASARD: the pad played in its place
    uint32_t ghost_rows(int track, uint32_t rows, uint32_t played, int i, const Vary *by, int each);   // FANTOMES: the lines that have one here
    void start_varied(int track, int row, float velocity, int step, const Vary &v);
    void start_ghosts(int track, uint32_t rows, float velocity, int i);
    uint32_t busy_[kTrackCount] = {};                 // (halves_ at a bass's last note's end: no ghost before, it would cut it)
    float last_long_ = 1.0f;                          // HUMAIN: what start_varied last gave (the bass's gate)
    float note_long_ = 1.0f;                          // the note being started: this much of its length
    uint8_t shade_ = 0;                               // a drum's own HASARD: the hit being started, another pitch and TIMBRE (0: as set)
    void start_echo(int track, uint32_t rows, int step, float velocity, int32_t gate);
    // The track's effects in parts, so they can be ordered (simon, proposition 3): kFxCrunch, kFxCrush (ECRASE),
    // kFxMove (FLANGER, the bass's WAH), kFxFilter, kFxDrive (DISTO), kFxRadio, kFxLofi, kFxComp. track_fx: the order.
    enum : int { kFxCrunch = 1, kFxCrush = 2, kFxMove = 4, kFxFilter = 8, kFxDrive = 16, kFxRadio = 32, kFxLofi = 64,
                 kFxComp = 128, kFxAll = 255 };
    void bass_wah(int track, float *mono, uint32_t n, bool half);   // (strip_sound's WAH)
    void strip_sound(int track, float *mono, uint32_t n, float *right = nullptr, int parts = kFxAll, bool half = false);   // right: the drums' kit, its right side
    // track_fx in two: the first effects (CRUNCH ECRASE FLANGER/WAH FILTRE: half = at 24 kHz, on a track made there,
    // before it is brought to 48), then the rest at 48 (DISTO RADIO GRAVE/AIGU LOFI COMPRESSE POMPE/HACHE).
    void track_fx_early(int t, float *mono, uint32_t n, bool half);
    void track_fx_late(int t, float *mono, uint32_t n);
    void track_time(int track, float *mono, uint32_t n, bool duck, bool duck_only = false, float *side = nullptr);   // BAISSE and HACHE (C DYNAMIQUE)
    float autopan(int track) const;                                    // AUTOPAN: -1 left .. 1 right, now
    void widen(int track, const float *mono, uint32_t n, float gl, float gr, float *ol, float *orr);
    int8_t synth_buf_[kSynthLanes * (1 + kMaxSteps)] = {};
    ToneMods post_[kMelodicCount];                      // the colour of each free track's sound (see mod_mix)
    volatile uint32_t synth_serial_ = 0;
    int8_t nudge_store_[kBlocks][kTrackCount][kRows][kMaxSteps] = {};   // DECALE, each block's (nudge())
    int8_t knob_store_[kBlocks][kTrackCount][4][kMaxSteps] = {};       // STEP + A-D: each step's offset (knob_mod())
    static constexpr int kParamLine = 0x4000;                          // (song_at_: a setting read with the notes, not a movement lane)
    int line_at(int track, int kind, int what) const;                  // what a line moves: a lane of col_, kParamLine + its number, -1 nothing
    void put_line(int l, int at, const chain::Aim &a, int v);
    int line_value(int l, int own) const;                              // the morceau's own, and what line l does to it
    int line_base(int l) const;                                        // the setting as the morceau has it set, no movement on it
    void line_patch();
    int line_over(int lane, int own) const;                            // own as the song has it on that lane, for a note's step before the playhead or after it (synth_at, strip_at)
    int8_t knob_now_[kTrackCount][4] = {};                             // the offsets heard now (the track's last note's)
    struct KnobTarget { int16_t lane = -1, lo = 0, hi = 0, base = 0, span = 0; int8_t param = -1; bool fold = false; };
    KnobTarget knob_target_[kTrackCount][4];
    volatile bool knobs_any_ = false, knob_live_ = false;   // (none stored / none heard: nothing looks)
    int16_t song_at_[chain::kTrackLanes] = {};                         // where each of the song's lines goes, what it adds, the morceau's own under it
    int8_t song_val_[chain::kTrackLanes] = {}, song_raw_[chain::kTrackLanes] = {};
    chain::Aim song_aim_[chain::kTrackLanes];
    uint32_t song_fixed_[kTrackCount] = {};                            // (a bit a note setting: in place of the morceau's, not over it)
    bool song_fresh_ = false;                                          // the column under the playhead was just read: no line on it yet
    float song_gain_[kTrackCount + 1] = {1, 1, 1, 1, 1, 1, 1, 1}, song_filter_ = 0.0f;   // each track's volume, GLOBAL's; its FILTRE
    bool song_filters_ = false, song_filter_fixed_ = false, song_any_ = false;
    volatile uint32_t knob_serial_ = 0;
    void knob_patch();                                 // the knobs' lanes at the playhead with their offsets (col_)
    int knob_param(int track, int p, int v) const;     // a note setting's
    void knob_step(int track, int step);               // a note of the track on this step: its offsets heard
    volatile bool nudges_any_ = false;                 // (none anywhere: the steps don't look)
    volatile uint32_t nudge_serial_ = 0;
    int prefired_[kTrackCount][kRows][2] = {};         // a step played early (DECALE < 0, SWING) at the step before: its id + 1; by its place in the bar, even or odd (the next one is filed before this one is looked at)
    volatile uint32_t ext_serial_ = 0;                 // changes with any of them
    uint8_t *ext_buf_ = nullptr;                       // the file's bytes: a header, then those
    uint32_t ext_copy(uint8_t *buffer, bool out);      // as pattern_copy: the three arrays, to or from a buffer
    volatile uint32_t requests_[kTrackCount][kRows] = {};
    volatile uint8_t request_velocity_[kTrackCount][kRows] = {};
    volatile int8_t request_shift_[kTrackCount][kRows] = {};   // MIDI IN: the hit's shift (hit_shifted)
    int8_t live_shift_[kTrackCount][kRows] = {};               // and as the audio took it (pitch, step -1)
    // MIDI OUT, by line and octave page (note_code; the drums and voices: page 0): the note sent (-1 none), its channel,
    static constexpr int kMidiNotes = kRows * kNotePages;
    int8_t midi_note_[kTrackCount][kMidiNotes];
    uint8_t midi_chan_[kTrackCount][kMidiNotes] = {};               // (+ kMidiStep: a step's), the frames left (-1: until let go)
    static constexpr uint8_t kMidiStep = 0x80;
    int32_t midi_left_[kTrackCount][kMidiNotes] = {};
    uint8_t midi_live_[kTrackCount] = {};                      // (how many notes on: nothing looked at with none)
    void midi_on(int track, int row, int step, float velocity, int page = 0);
    bool midi_hold_ = false;
    void send_midi(int track, int row, int step, float velocity, int page);
    void midi_off(int track, int code);
    void hush_instrument(int track);
    void strip_made(int track, bool movements);        // the strip and the mix as made; their movements gone too, or left
    void tried_values(Tried *was, bool keep);
    void midi_tick(uint32_t frames);
    volatile uint32_t lifts_[kTrackCount][kRows] = {};
    volatile uint8_t lift_velocity_[kTrackCount][kRows] = {};
    uint32_t lifts_heard_[kTrackCount][kRows] = {};   // (audio context)
    uint8_t hit_velocity_[kTrackCount][kRows] = {};   // (audio context) the velocity of the row's last pad hit
    volatile uint32_t releases_[kTrackCount][kRows] = {};
    volatile uint32_t loop_stops_[kRows] = {};
    volatile uint8_t lean_ = 0;
    volatile uint32_t lean_tails_[kTrackCount] = {}, lean_echoes_[kTrackCount] = {};
    volatile int8_t track_volume_[kTrackCount] = {}, track_pan_[kTrackCount] = {};   // set in the constructor
    volatile int8_t eq_[2][kTrackCount] = {};
    volatile int8_t *mix_setting(int t, int w) { return w == kMixVolume ? &track_volume_[t] : w == kMixPan ? &track_pan_[t] : &eq_[w - kMixLow][t]; }
    const volatile int8_t *mix_setting(int t, int w) const { return const_cast<Groove *>(this)->mix_setting(t, w); }
    volatile int8_t *mix_moves(int t, int w) { return w == kMixVolume ? pat_->volume_movement_[t] : w == kMixPan ? pat_->pan_movement_[t] : pat_->eq_movement_[w - kMixLow][t]; }
    const volatile int8_t *mix_moves(int t, int w) const { return const_cast<Groove *>(this)->mix_moves(t, w); }
    // The song's step under the playhead, every movement lane of it side by side (col_): what the audio reads at
    // each block, instead of one cache line a lane out of the pattern's tables. The next step's is read ahead a
    // few lanes a block (next_) and taken over when the playhead gets there; a movement written on either step
    // goes into its copy too. Stopped: no movement anywhere (col_head_ -1).
    static constexpr int kColVol = 0, kColPan = kColVol + kTrackCount, kColEq = kColPan + kTrackCount,
                         kColTone = kColEq + 2 * kTrackCount, kColSynth = kColTone + kToneSlots * kToneSettings,
                         kColMuteSet = kColSynth + kSynthLanes, kColMuteOn = kColMuteSet + 1, kColMaster = kColMuteOn + 1,
                         kColStrip = kColMaster + kMasterAll, kColAll = kColStrip + kVaryLane;
    static constexpr int mix_col(int t, int w) { return w == kMixVolume ? kColVol + t : w == kMixPan ? kColPan + t : kColEq + (w - kMixLow) * kTrackCount + t; }
    static const volatile int8_t *col_lane(const Pattern *p, int lane) {
        return lane < kColStrip ? reinterpret_cast<const volatile int8_t *>(reinterpret_cast<uintptr_t>(p) + __builtin_offsetof(Pattern, volume_movement_) + uint32_t(lane) * kMaxSteps)
                                : p->strip_mv_[lane - kColStrip];
    }
    int moved_now(int lane) const { return cols_[lane]; }
    int moved(int lane, int step) const {              // (step: 0 to kMaxSteps - 1; col_ has what the song adds in it)
        return step == col_head_ && !special_ && !song_on_ ? int(col_[lane]) : int(col_lane(pat_, lane)[step]);
    }
    void col_put(int lane, int step, int v) {
        moved_lane(lane);
        if (lane_slot_[lane] != kNotOwn) return;       // (a track on its own loop: the blocks' aren't heard)
        if (step == col_head_) col_[lane] = int8_t(v);
        if (step == next_step_) next_[lane] = int8_t(v);
    }
    void set_moved(volatile int8_t &cell, int lane, int step, int v) {
        cell = int8_t(v);
        col_put(lane, step, v);
    }
    void col_changed() {                               // main context: the tables changed wholesale
        col_drop_ = true;
        col_head_ = -1;
        own_changed();
        middles_ok_ = false;
    }
    // Each drum's VARIATION and SWING, 41 lanes a drums' step reads: which are at rest (0, no movement), found again a few a
    // block after a change, so that a step reads one line for them all, not one or two for each.
    static constexpr int kOwnLanes = kStripLanes - kVaryLane;
    void own_changed() { own_serial_ = own_serial_ + 1; }
    bool at_rest(int l) const { return own_seen_ == own_serial_ && !own_[l - kVaryLane]; }
    void look_own();
    uint8_t own_[kOwnLanes] = {};
    volatile uint32_t own_serial_ = 1, own_seen_ = 0;  // (seen: the change own_ was made after; another since: every lane is read)
    uint32_t own_pass_ = 0;
    int own_at_ = 0;                                   // the pass under way: its next lane
    void col_turn(int head);
    void sync_column();
    // The tracks' own loops (Loops). Every lane, by number: col_'s, the strip's others, the rows' settings.
    static constexpr int kParLane = kColAll + kOwnLanes, kAutoLaneCount = kParLane + kTrackCount * kRows * kParamCount;
    static constexpr int strip_auto(int l) { return kColStrip + l; }   // (kVaryLane on: just after col_'s)
    static constexpr int par_lane(int t, int row, int p) { return kParLane + (t * kRows + move_row(t, row, p)) * kParamCount + p; }
    static const volatile int8_t *raw_lane(const Pattern *p, int lane) {
        return lane < kParLane ? col_lane(p, lane) : &p->movement_[(lane - kParLane) / (kRows * kParamCount)][(lane - kParLane) / kParamCount % kRows][(lane - kParLane) % kParamCount][0];
    }
    static constexpr int kLaneTries = kMixCount + kToneSettings + kRows * 16 + 256 + kRows * 16;
    int lane_try(int t, int i, uint16_t *id) const;    // the i-th of kLaneTries
    int loop_now(int t, int lane) const {
        const int s = lane_slot_[lane];
        return s >= kNoSlot || col_head_ < 0 ? kNoMovement : int(rounds_.mv[(rounds_.apart[s] & kApartHalves) ? slot_at_[s] : loop_at_[t]][s]);
    }
    // What is read on the step a note started on stays the note's until the next: the loop's place as that step started.
    int loop_then(int t, int lane, int step) const {
        const int s = lane_slot_[lane];
        if (s >= kNoSlot || col_head_ < 0) return kNoMovement;
        const int own = rounds_.apart[s] & kApartHalves;
        return rounds_.mv[own ? int(count_of_[place_of(t, step)] % uint32_t(own * kHalf)) : int(loop_of_[place_of(t, step)])][s];
    }
    static int place_of(int t, int step) { return t == kDrums ? step : kStepIds + (t - 1) * kMaxSteps + step % kMaxSteps; }
    void loop_starts(int t, int step, int ahead) {     // (a step starts, or its note does before it: ahead 1)
        if (own_loop(t)) loop_of_[place_of(t, step)] = uint8_t(ahead ? (loop_at_[t] + ahead) % loop_steps(t) : loop_at_[t]);
        if (apart_ >> t & 1u) count_of_[place_of(t, step)] = loop_count_ + uint32_t(ahead);
    }
    int loop_read(int t, int lane, int step) const;    // the hand's (rec_step, held_step)
    int movement_there(int t, int row, int p, int step) const;
    // Out of the ordinary: a track on its own loop, or AMPLITUDE AUTO not at 100. col_ then has every lane as heard already; what is read
    // on a step of its own (a drum's, a note's) comes through here. Otherwise nothing more than this byte is looked at.
    volatile uint8_t special_ = 0;
    void be_special() { special_ = (own_loops_ | apart_) != 0 || dose_ != kDoseAll; }
    __attribute__((noinline)) int special(int t, int lane, int step) const;
    __attribute__((noinline)) int special_param(int t, int row, int p, int step) const;
    void dose_column();                                // col_ again, from the movements
    bool loop_has(int lane) const { const int s = lane_slot_[lane]; return s < kNoSlot && !(rounds_.apart[s] & kEmpty); }
    void lanes_apart();                                // apart_ again, from the ids
    void take_blocks(int s, int t, int lane, uint16_t id);   // a setting's as heard on the blocks, one after the other, in that place
    void loop_write(int t, int lane, int step, int v);
    void loop_clear(int t, int lane);
    void blocks_moved(int t) {
        if (own_loop(t)) return;
        if (!((rounds_.stale >> t) & 1u)) rounds_.stale = uint8_t(rounds_.stale | (1u << t)), loops_changed();
        if (fresh_ >> t & 1u) not_fresh(t);
    }
    void not_fresh(int t);
    int free_place(int from = 0);                      // of the kLoopSlots; that many: none
    void loops_changed() { loops_serial_ = ++loops_count_; }
    void map_loops();
    // The middles VALUE closes in on (set_dose), worked out off the sound, a little a pass, and only while it isn't at 100 %:
    // each lane's in each block (its loop there), then the loops' own (kOwnMiddles).
    struct Middle { int8_t at, base; uint8_t up, down, how; uint16_t by_up, by_down; };   // at; how far its ends are, 65536 / that
    enum : uint8_t { kMiddleUsed = 1, kMiddleChoice = 2, kMiddleFold = 4 };        // (a choice by name: at is the one heard longest; base: the setting, on the steps left to it)
    static constexpr int kMiddles = 160, kOwnMiddles = kBlocks;
    struct Middles { uint8_t slot[kAutoLaneCount]; Middle m[kMiddles]; };          // (slot: 0 none)
    int closer(int lane, int m, bool before = false) const;   // a movement's value as VALUE has it (kNoMovement: none on this step)
    // The hand first: a lane just written (a knob turned in REC, a STEP held) is heard as it is, until 0.6 s after.
    static constexpr uint32_t kHandHalves = 450;
    bool in_hand(int lane) const {
        for (int i = 0; i < 4; i++) if (hand_lane_[i] == lane && playing_ - hand_since_[i] < kHandHalves) return true;
        return false;
    }
    void to_hand(int lane) {
        int at = 0;
        for (int i = 0; i < 4; i++) {
            if (hand_lane_[i] == lane) { at = i; break; }
            if (int32_t(hand_since_[at] - hand_since_[i]) > 0) at = i;
        }
        hand_since_[at] = playing_, hand_lane_[at] = int16_t(lane);
    }
    void moved_lane(int lane) { if (middles_on_) { to_hand(lane); if (lanes_due_ < 8) lane_due_[lanes_due_++] = uint16_t(lane); else middles_ok_ = false; } }
    void settle_lane(int row, int t, int lane, int id);
    bool lane_moves(const Pattern *p, int t, int lane) const;
    int8_t raw_at(const Pattern *p, int t, int lane, int step16) const;
    int8_t col_[kColAll], next_[kColAll];              // (col_: set in the constructor)
    int8_t col_was_[kColAll] = {};
    const int8_t *volatile cols_ = col_;               // the one read now: the steps' or the one before (look_from)
    // The same for GLOBAL's movements on their own loop (autos_, at the end).
    void record_auto(int p, int step, int v);
    void clear_auto(int p);
    void auto_changed() { auto_serial_ = ++auto_count_; }
    const Pattern *col_pat_ = nullptr, *next_pat_ = nullptr;
    volatile int col_head_ = -1, next_step_ = -1;
    int next_fill_ = 0, col_check_ = 0;
    volatile bool col_drop_ = true;
    // GRAVE and AIGU: a low and a high shelf on each track's sound (on the drums, on each drum's).
    struct Eq { float low = 0.0f, high = 0.0f, gl = 0.0f, gh = 0.0f; };   // gl, gh: the gains as the last block left them (they glide)
    Eq eq_state_[kTrackCount][kSoundCount];
    struct TrackTone { int low, high, lofi, comp, drive, crush; };   // what equalize() and shape() read of the track
    TrackTone track_tone(int t) const;
    void equalize(int t, int sub, float *mono, uint32_t n, bool half = false, const TrackTone *tt = nullptr);   // (half: at 24 kHz)
    // SON's second block, after GRAVE/AIGU: each track's (each drum's) own state.
    struct ToneState { float env = 0.0f, top[2] = {0.0f, 1.0f}, held = 0.0f, low = 0.0f, high = 0.0f, comp = 0.0f, drive = 0.0f, radio = 0.0f, d_in = 0.0f, d_out = 0.0f, d_gain = -1.0f, lvl = 0.0f, c_low = 0.0f, c_lvl = 0.0f, c_dark = 0.0f, c_in = 0.0f, c_out = 0.0f, c_gain = 0.8f, d_mem[2] = {}, d_amt = 0.0f, d_drive = 1.0f; int count = 0; int16_t crushed = 0; };   // top: the level of the loud parts, the gain (COMPRESSE's left)   // crushed: ECRASE as the last block had it   // c_*: ECRASE's lows kept apart, its highs' level, darker, their energy in and out, its gain back   // lvl: the level heard (DISTO as marked on a soft sound)   // d_*: DISTO's levels in and out, its gain back   // comp, drive, radio: the amounts, gliding
    ToneState tone_state_[kToneSlots][kSoundCount];
    void shape(int t, int sub, float *mono, uint32_t n, bool half = false, const TrackTone *tt = nullptr, int parts = kFxAll);
    volatile int8_t tone_[kToneSlots][kToneSettings] = {};
    uint8_t last_stretch_[kTrackCount][kRows];
          // (audio context) the stretch each row played with last
    void play_steps(int track, uint32_t rows, int i, int j, int stretch);
    // A step's notes spread over the blocks that follow it: the drums in the step's own block, the other tracks one
    // to three blocks later (1.3 ms a block), so no block starts every track's notes at once (that block ran every
    // track's note-starting code cold and peaked: a click). Too short a shift to hear; the drums stay on time.
    static constexpr int kLateSteps = 32;
    static constexpr uint8_t kStepBlocksLate[kTrackCount] = {0, 2, 2, 3, 1, 3, 1};   // by track: drums, bass, voice, pad, piano, voice 2, looper
    struct LateStep {
        int16_t blocks = -1;                           // blocks to wait still (-1: free)
        uint8_t track = 0, j = 0, stretch = 0;
        uint16_t step = 0;
        uint32_t rows = 0;
    };
    LateStep late_steps_[kLateSteps];
    int late_waiting_ = 0;                             // how many of them wait
    void place_steps(uint32_t from);
    void play_steps_spread(int track, uint32_t rows, int i, int j, int stretch);
    bool file_late(int track, uint32_t rows, int i, int j, int stretch, int blocks);   // false: no room (or no wait)
    void prefire(int track, int row, int next, int j);  // DECALE < 0: a row's next step started ahead
    void warm_steps(const enaga::clock::Tick *ticks, uint32_t tick_count);
    uint32_t warm_at_ = 0xffffffffu, warm_sum_ = 0;    // the warming pass: its next line (past the end: none under way)
    void run_late_steps();
    uint32_t loop_stops_heard_[kRows] = {};          // (audio context)
    float loop_velocity_[kVoicePolyphony] = {};      // (audio context) each LOOPER player: its velocity (VOLUME aside)
    struct Slowing { float from = 0.0f, span = 0.0f, cut = 0.0f, more = 0.0f, frames = 1.0f; };
    Slowing slowing_[kVoicePolyphony];                // (audio context) SPLIT's ACCELERE: what goes round, how many more halvings at first, or at the end (under 0), over how long (0: none)
    bool slowing_any_ = false;
    int slowing_turn_ = 0;
    void slow_down();
    uint8_t loop_turn_[kVoicePolyphony] = {};        // (audio context) what VARIATION made of this turn: 1 backwards, + 2 * BEGAIE's choice
    uint8_t this_turn_ = 0;                                // the same, for the loop being started
    TapePlace *tape_log_ = nullptr;                  // (tape_place)
    float tape_at_ = 0.0f, tape_rate_ = 1.0f, tape_frames_ = 96000.0f;   // (audio) the tape: how far along at tape_edge_, its speed, its length
    volatile uint32_t tape_edge_ = 0;
    uint8_t tape_loops_ = 0;                         // (audio) the players that go round by themselves (bit v)
    bool tape_free_ = false;
    int32_t tape_fresh_ = 0;                         // (audio) just after PLAY: the first loop to start is the tape's start
    float loop_ratio_[kVoicePolyphony] = {};         // (audio) each LOOPER player's own speed, the tape's aside
    void run_tape(uint32_t at, uint32_t frames);
    void log_tape(uint32_t at, uint32_t frames);
    int tape_loop(int row) const;                    // the player that goes round on that pad, -1 none
    int8_t loop_step_[kVoicePolyphony] = {};         // (audio context) the step it started on (-1: a pad)
    bool loop_held_[kVoicePolyphony] = {};           // (audio context) started by a pad held: ends when let go
    volatile uint32_t hush_asked_ = 0;
    uint32_t hush_seen_ = 0;
    void hush_all();
    bool was_running_ = false;                       // (audio context) the transport, as last seen
    const enaga::clock::State *clock_view_ = nullptr;   // set_clock_view
    volatile uint32_t skips_[kTrackCount][kRows] = {};
    volatile uint8_t skip_step_[kTrackCount][kRows] = {};
    volatile int8_t skip_page_[kTrackCount][kRows] = {};
    uint8_t hush_[kMelodicCount][kRows] = {}, hush_step_[kMelodicCount][kRows] = {};   // a step's page left out once (skipped, start)
    int16_t played_step_[kTrackCount][kRows] = {};       // the step each row played last (-1: a pad), for its sends
    // (audio context) a drum's settings at the step it played, read again when that step changes and every 8 blocks (a
    // knob turned is heard within 11 ms): the 7 read for each drum, each block, were 80 lines of the song's tables a block.
    enum { kNowFx1, kNowLow, kNowHigh, kNowGain, kNowPan, kNowEcho, kNowVerb, kNowCount };
    struct DrumNow { int16_t step = -32768; int16_t v[kNowCount] = {}; };
    DrumNow drum_now_[kSoundCount];
    uint32_t drum_stale_ = 0, drum_now_blocks_ = 0;
    const int16_t *drum_now(int s);
    volatile uint8_t swing_ = kSwingStraight;
    volatile int8_t param_[kTrackCount][kRows][kParamCount] = {};
    volatile int8_t kit_[kParamCount] = {};          // the drum kit's knobs, over each drum's own (Song.drum_kit)
    int drum_param(int track, int row, int p) const;  // a setting, the kit's over a drum's
    volatile uint32_t sample_length_[kRows] = {};
    float *samples_[kRows] = {};
    float *voice_[kVoiceTracks] = {};
    volatile uint32_t voice_length_[kVoiceTracks] = {};
    float *loops_[kRows] = {};
    volatile uint32_t loop_length_[kRows] = {};
    // What is heard of each sound: the recording, or its worked out one (wear).
    const float *volatile worn_[kSounds] = {};
    uint32_t made_[kSounds] = {};                      // the recordings' lengths
    uint32_t found_made_[kRows] = {};                  // SPLIT's cuts as found in the recording
    const uint16_t *heard_pitch_[kSounds] = {};
    uint32_t heard_pitches_[kSounds] = {};
    bool bared_[kSounds] = {};
    volatile uint8_t wear_on_[kSounds] = {}, wear_any_ = 0;   // set by main, taken by the audio (bytes: no change of one lost in another's)
    struct Wear { const float *x; uint32_t frames; const uint16_t *pitch; uint32_t pitches; } wear_[kSounds] = {};
    void bare(int i, uint32_t frames);
    void forget_hold(int row) {                        // (that sound is going: looked for again)
        HoldLoop *hold = holds_ + row;
        __asm__("" : "+r"(hold));                      // (its address made first: GCC bumped it twice, tools/build.py)
        const_cast<volatile uint32_t &>(hold->to) = 0;
        hold_of_[row].frames = 0;
    }
    // TENUE's stretch in each drum's recorded sound as it is heard, looked for in main context once TENUE is used (settle_holds); what it was
    // looked for in, and between which DEBUT and FIN (frames 0: to be done again).
    HoldLoop holds_[kRows];
    struct HoldOf { const float *x = nullptr; volatile uint32_t frames = 0; int8_t from = 0, to = 0; } hold_of_[kRows];
    int holds_at_ = 0;
    void take_worn(int track);
    bool take_one(int i, int slot);
    volatile float loop_base_[kRows] = {};           // set_loop_base
    // Each recording's pitch every 20 ms (find_pitch, as it is recorded or loaded): ROBOT sings at it.
    static constexpr uint32_t kVoicePitches = 6u * 48000u / kPitchHop, kLoopPitches = 16u * 48000u / kPitchHop;
    uint16_t voice_pitch_[kVoiceTracks][kVoicePitches] = {};
    uint16_t loop_pitch_[kRows][kLoopPitches] = {};
    volatile uint32_t slices_[kVoiceTracks][kRows] = {};
    uint8_t split_cuts_[kRows] = {};
    uint32_t found_[kRows] = {};                      // SPLIT's slices as found in its recording
    volatile uint8_t voice_mode_[kVoiceTracks] = {};   // as kept in songs (unused now)
    uint32_t dice_ = 22u;                              // HASARD's, VARIATION's
    float glide_from_[kVoiceTracks] = {}, glide_last_[kVoiceTracks] = {};   // GLISSE: the pitch before this note (or chord), and its own
    int8_t glide_voice_[kVoiceTracks] = {-1, -1, -1};
    int voice_setting(int track, int k, int step) const;
    float roll_dice();                                 // 0 to 1
    VoiceMoves voice_moves(int track) const;
    // SCRATCH recorded: a place a step, the last the hand had in it; played again, the hand goes there along the step.
    struct HandPlayed { float now = 0.0f, from = 0.0f; int to = 0; float gone = 0.0f, live = 0.0f, left = 0.0f; } hand_played_[kVoiceTracks];
    float hand_place(int track, int slot, uint32_t frames);
    volatile int hand_live_ = -1, bend_live_ = -1;
    volatile float hand_value_ = 0.0f, hand_glide_ = 0.0f;
    // Audio context writes:
    volatile uint32_t fired_[kTrackCount][kRows] = {};
    volatile int playhead_[kTrackCount][kRows] = {};   // set in the constructor
    // Audio context only:
    uint32_t heard_[kTrackCount][kRows] = {}, released_heard_[kTrackCount][kRows] = {}, skips_heard_[kTrackCount][kRows] = {};
    // Each free track's bass (when it plays one), by melodic_slot():
    int bass_row_[kMelodicCount] = {-1, -1, -1};      // the bass note sounding, or -1
    bool bass_from_pad_[kMelodicCount] = {};          // held by a pad: the steps leave it alone
    int32_t bass_gate_left_[kMelodicCount] = {-1, -1, -1};   // frames until a step's bass note ends; -1: none counting
    int bass_step_[kMelodicCount] = {-1, -1, -1};     // the step whose settings the bass plays with, or -1
    DrumVoice drums_[kSoundCount];
    // simon (22 Dec): an open hat played on its pad rings over the song's hats, only a closed one played by hand cuts it.
    // So it has a voice of its own (the song's open hat plays along with it); rows_over_: the rows it may be sounding on.
    DrumVoice drums_over_[kSoundCount];
    uint8_t rows_over_ = 0;
    uint8_t hand_over_ = 0;                           // the rows whose last pad went to drums_over_ (a firmer press lifts that one)
    // A closed hat of these kits cuts the open one.
    bool cuts_open_hat(int row) const {
        const int kit = drum_kit_[row];
        return drum_sound_[row] == kHatClosed && (kit == kKitElectro || kit == kKitTechno || kit == kKitBip || kit == kKitAnalog || kit == kKitAcoustic);
    }
    // ROULE: a drum's hit played again within its step; ARPEGE: a pad or piano chord's notes one after the other.
    struct Later {
        int32_t frames;                               // until it plays; -1: none
        int32_t every;                                // a roll: frames between hits
        int left, step;                               // a roll: hits to come; the step whose settings it plays with
        float velocity, factor;                       // a roll: the next hit's, and how much each is louder than the one before
        float rush;                                   // a roll: each gap by the one before (ACCELERE; 1: even)
        int track;
    };
    Later rolls_[kTrackCount * kRows] = {};
    bool rolls_any_ = false;                          // a roll may be under way (run_later reads the table only then)
    uint8_t voice_hand_[kVoiceTracks] = {};          // a bit per voice whose note was played by hand (a pad, MIDI IN), held or ringing on
    int8_t voice_pad_row_[kVoiceTracks][kVoicePolyphony] = {{-1, -1, -1, -1, -1, -1, -1, -1}, {-1, -1, -1, -1, -1, -1, -1, -1}, {-1, -1, -1, -1, -1, -1, -1, -1}};   // the pad (row) holding each voice, -1: none
    int8_t voice_pad_[2][kVoicePolyphony] = {};      // SPLIT, KEY: what each voice plays (voice_code)
    uint8_t voice_live_[kVoiceTracks] = {};           // a bit per voice of each sampler track that may sound
    struct Arp {                                      // an arpeggio going: the notes held (rows), where it is
        int32_t frames = -1;                          // until the next note (-1: none)
        int32_t row_left[kRows * kNotePages] = {};    // each note (note_code) in the round: frames left (its step's DUREE), -1 a pad held, 0 out
        int8_t rows[kRows * kNotePages] = {};         // the notes in, low to high
        int count = 0, at = 0, mode = 0, step = 0;
        bool again = false;                           // HUMAIN: this note a second time in its gap
        uint32_t held = 0;                            // the pads held (bits: rows)
        int8_t held_page[kRows] = {};                 // and the page each was pressed on
        uint32_t seed = 0x1234567u;                   // HASARD
        float velocity = 0.0f;
    };
    Arp arp_seq_[kMelodicCount];                      // each free track's (a pad's, a piano's)
    int arp_page_ = kAnyPage;                         // the arpeggio's note: its octave page (kAnyPage: the step's notes, all)
    int arp_shift_ = 0;                               // the arpeggio's note: its octaves up (semitones)
    int32_t arp_gate_ = 0;                            // the arpeggio's note: its length (frames; 0: the step's)
    struct Strum {                                    // a chord being swept (RYTHME ARP's STRUM): the notes still to come
        int32_t frames = 0, gap = 0;                  // until the next one; from one to the next
        int32_t rest = 0;                             // since the last chord: closer than kStrumRest, the same sweep goes on
        int16_t step = -1;
        uint8_t left[kRows] = {};                     // each line's notes to come (bits: octave pages)
        uint8_t count = 0;
        uint8_t gone = 0;                             // the pads let go before their note came (bits: rows)
        uint8_t mode = 0;                             // ARPEGE: which way
        bool down = false;                            // this sweep goes down
        uint32_t seed = 0x2545f49u;                   // HASARD
        float velocity[kRows] = {};
        int32_t gate[kRows] = {};                     // (the song's notes: how long each)
    };
    static constexpr int32_t kStrumRest = 7200;       // (0.15 s)
    Strum strums_[kMelodicCount][3];                  // the steps' chord, the pads', the song's own notes'
    void strum_add(Strum &s, int mode, int v);        // before a chord's (or a pad's) notes join: which way, how tight
    // The notes played over the song, as the pads would play them now.
    const chain::Notes *song_notes_ = nullptr;
    int notes_place_ = 0, notes_prev_place_ = -1, notes_in_ = -1, notes_next_ = -1;   // (next: where in them; -1: to be found again)
    int32_t notes_from_ = 0, notes_prev_from_ = 0;
    uint32_t notes_seen_ = 0, notes_tick_ = 0;
    uint32_t bass_song_from_[kMelodicCount] = {}, bass_song_to_[kMelodicCount] = {};   // (in halves: a bass has one note at a time, the song's first)
    uint8_t stem_song_ = 0;                            // (the LOOPER's long sounds they started: a bit a pad)
    uint32_t stem_to_[kRows] = {};
    bool song_holds(int m, uint32_t at) const { return int32_t(at - bass_song_from_[m]) >= 0 && int32_t(bass_song_to_[m] - at) > 0; }
    void song_tick(uint32_t tick, uint32_t frame);
    void song_note(const chain::Note &n, float tick_frames);
    void strum_note(int track, Strum &s);             // the next note of the sweep
    static void arp_rows(Arp &a);                     // the round: the rows still in (row_left), low to high
    void arp_hold(int track, int row, bool down, float velocity);   // a pad pressed or let go, ARPEGE on
    void run_arp(int track, Arp &a);
    void bass_settings(int track);                    // the bass voice's settings now
    void chip_settings(int track);                    // an 8 BITS track's settings now (chip_set_)
    ChipSet chip_set_[kMelodicCount];
    struct FuzzState { float low = 0, pre = 0, dc = 0, lp = 0, lp2 = 0, in = 0, out = 0, level = 0, clean = -1, set = -1, push = 0, rest = 0; };   // (pre to lp2: easydaw_fuzz's state; push and rest: for the amount `set`)
    void crunch(float *x, uint32_t n, float amount, float worn, FuzzState &s, bool half);
    FuzzState track_fuzz_[kTrackCount + 1];           // PISTE's CRUNCH, a track each (+ the drums' right)
    static constexpr float kKickLeast = 0.05f;        // (how loud their lows are, at least)
    float kick_lp_ = 0.0f, kick_env_ = 0.0f, kick_far_ = 0.0f;   // BAISSE: the drums' lows, followed; the deep wave
    float kick_top_ = kKickLeast, kick_low_ = 0.0f, kick_since_ = 8.0f;   // the loudest lately, the lowest since the last hit; the beats since it
    static float deep_wave(float beats);
    float pump_[kTrackCount] = {};                    // POMPE's amount as it glides (under 0: open under the kick only)
    void pump(int track, float *x, float *side, uint32_t n);
    float punch_ = 0.0f, punch_fast_ = 0.0f, punch_slow_ = 0.0f, punch_hold_ = 0.0f, punch_gain_ = 1.0f;   // PUNCH (the drums' PISTE C): its amount, its followers, its gain
    void punch(float *left, float *right, uint32_t n);
    float duck_far_[kRingJobs * kJobFrames] = {};         // (the same, deep: POMPE past half way)
    float duck_[kRingJobs * kJobFrames] = {};             // (how much under the kick, this block: 0 to 1)
    float chop_gain_[kTrackCount] = {}, chop_ph_[kTrackCount] = {};   // HACHE: how shut at the end of the last block (0 open), where in its length
    float chop_boost_[kTrackCount] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};   // HACHE: its level brought back up (1: none)
    bool chopping(int track) const { return chop_gain_[track] != 0.0f || chop_boost_[track] != 1.0f; }
    bool chop_rise_[kTrackCount] = {};               // (rising: a length just began)
    float quick_ = 1.0f;                               // (set_quick)
    float beat_block_ = 0.0f, beat_now_ = 0.0f, beat_step_ = 0.0f;   // the song's beat at the block sequenced, at this part's, a frame's worth
    uint32_t track_hits_[kTrackCount] = {};           // notes started on the drums and voices (ENV FILTRE)
    float note_hz_[kMelodicCount] = {}, turn_[kMelodicCount] = {};   // (turn_: common_turn's, for the notes of turn_seen_)
    uint32_t turn_seen_[kMelodicCount] = {};
    // SUB (pad, piano; as the bass's): under each note, a sine an octave down following that note's level (mix_keys).
    float sub_was_[kMelodicCount] = {};   // SUB's amount the last block ended on (glided across each block)
    float sub_dt_[kMelodicCount][kKeyVoices] = {}, sub_phase_[kMelodicCount][kKeyVoices] = {}, sub_env_[kMelodicCount][kKeyVoices] = {};
    uint32_t note_starts_[kMelodicCount] = {};      // notes started on the free track (ENV FILTRE starts again with each)             // the free track's last note (BRUIT's FM follows it)
    uint32_t note_age_[kMelodicCount] = {};          // frames since the free track's last note started (RETARD VIB)
    FuzzState fuzz_[kSoundCount];                    // CRUNCH SON, a drum each
    int16_t track_crushed_[kTrackCount] = {};         // CRUNCH as the last block had it (0: off)
    float fx1_now_[kMelodicCount] = {}, body_now_[kMelodicCount] = {};   // TREMOLO / VAGUE and CORPS, gliding to the knobs
    float tremolo_[kMelodicCount] = {};              // each piano's TREMOLO, in turns
    BassVoice bass_[kMelodicCount];                  // each free track's engines, by melodic_slot()
    PadVoice pads_[kMelodicCount][kKeyVoices];
    PianoVoice pianos_[kMelodicCount][kKeyVoices];
    WindVoice winds_[kMelodicCount][kKeyVoices];          // a pad's winds (blown tubes)
    Mouth mouths_[kMelodicCount];                         // the CHOEUR's, over all its notes
    volatile uint8_t instrument_[kTrackCount] = {};
    volatile uint8_t kind_[kTrackCount] = {kDrums, kBass, kVoice, kPad, kPiano, kVoice2, kVoice3};
    uint8_t drum_kit_[kRows] = {}, drum_sound_[kRows] = {0, 1, 2, 3, 4, 5, 6, 7};
    volatile int8_t octave_[kTrackCount] = {};
    volatile uint8_t octave_held_[kTrackCount] = {};
    volatile bool metronome_ = false;
    static constexpr int32_t kClickFrames = 720;   // 15 ms
    int32_t click_left_ = 0;
    uint32_t click_from_ = 0;
    float click_phase_ = 0.0f, click_step_ = 0.0f;
    // A note's pitch: on a step, as the step has it (the octave it was put in is a HAUTEUR movement there); played
    // on a pad (step -1), in the octave the black buttons chose.
    int pitch(int track, int row, int step, int page = kAnyPage) const {
        if (step == kSongStep) {                       // (played over the song: as it was played, whatever OCTAVE says now)
            page = paged(track) && page != kAnyPage ? page : 0;
            return value(track, row, kPitch, step, page) + 12 * page + (paged(track) ? 0 : arp_shift_);   // (start_key adds its own)
        }
        if (step >= 0 && paged(track)) page = the_page(track, row, step, page);
        else page = step < 0 ? octave(track) : 0;
        return value(track, row, kPitch, step, page) + 12 * page + (step < 0 ? live_shift_[track][row] : 0);
    }
    volatile bool muted_[kTrackCount] = {};
    volatile uint8_t solo_before_ = 0;                // the mutes from before a solo (turn_solo), if solo_kept_
    volatile bool solo_kept_ = false;
    volatile uint8_t paused_ = 0, paused_rows_[kTrackCount] = {};
    SliceVoice voices_[kVoiceTracks][kVoicePolyphony];
    // TREMOLO and UNISSON of each voice track (mix_voice, at 24 kHz): the unison's ring and its state (mix base depth
    // p1 p2), the tremolo's level now, its drift's target and clock, its sine's turn.
    static constexpr uint32_t kUnisonRing = 1024;
    float unison_ring_[kVoiceTracks][kUnisonRing] = {};
    float unison_state_[kVoiceTracks][5] = {};
    uint32_t unison_at_[kVoiceTracks] = {};
    bool unison_used_[kVoiceTracks] = {};
    float trem_level_[kVoiceTracks] = {1.0f, 1.0f, 1.0f}, trem_goal_[kVoiceTracks] = {}, trem_clock_[kVoiceTracks] = {}, trem_turn_[kVoiceTracks] = {};
    uint32_t trem_seed_ = 22222u;
    void voice_motion(int track, int slot, float *half, uint32_t m);
    float piano_body_[kMelodicCount][2] = {};
    float room_was_[kMelodicCount] = {1.0f, 1.0f, 1.0f};   // SUB and CORPS: the level they leave the track (glided)
    SameLevel board_[kMelodicCount];
    float tamed_[kMelodicCount] = {};                  // (half decibels taken off now)
    volatile float meter_[kTrackCount] = {}, meter_r_[kTrackCount] = {};          // GLOBAL's vu-meters: the loudest since read (meter())
    volatile bool meter_on_ = false;
    void meter(int track, const float *x, uint32_t n, float gl, float gr);        // CORPS of a piano track, its two poles (mix_keys)
    Airy voice_air_[kVoiceTracks] = {};               // (a voice track's last frames at 24 kHz: mix_voice)
    uint32_t voice_owed_ = 0;                         // (a bit a voice track: that frame still to give)
    int voice_row_[kVoiceTracks] = {};                // each voice's row played last, for its sends
    int8_t voice_of_row_[kVoiceTracks][kRows] = {};   // which of its players a row started last (BOUCLE's release)
    int8_t row_of_voice_[kVoiceTracks][kVoicePolyphony] = {};   // and the row each player plays (a pad's LED)
    int8_t loop_row_[kVoicePolyphony] = {};           // the LOOPER: the loop (row) each of its players plays
    SwingClock steps_;
    float bend_now_[kTrackCount] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};   // PITCH: each track's ratio now, gliding (render)
    float bend(int track, uint32_t frames);                           // its ratio for this block (moves bend_now_)
    uint32_t swing_seed_ = 12345u;                   // the swing's small differences (render)
    int steps_swing_ = 0;                             // the swing steps_ was set for (-25 to 25)
    WideEcho echo_fx_;                                // the song's DELAI: from the middle, wider each repeat
    bool echo_ready_ = false;
    float send_l_[kRingJobs * kJobFrames] = {}, send_r_[kRingJobs * kJobFrames] = {};
    ChipReverb chip_reverb_;         // the song's, on a chip (chips.hpp); the next, DUB and FLOU below: if it doesn't answer
    HalfReverb reverb_fx_;            // (at 24 kHz: master.hpp)   // the song's; the drums' own (TAILLE, TON on their SON)
    int verb_set_ = -1;          // the settings they were set to last
    volatile uint32_t prof_[kProfCount] = {};
    volatile uint32_t prof_reset_ = 0;
    uint32_t prof_reset_seen_ = 0;
    volatile uint32_t prof_peak_[kProfCount] = {}, prof_blocks_ = 0, prof_peak_reset_ = 0;
    volatile int prof_peak_step_ = -1;
    uint32_t prof_prev_[kProfCount] = {}, prof_peak_seen_ = 0;
    uint32_t drums_tail_ = 0, verb_tail_ = 0, verb_heard_ = 0, echo_tail_ = 0;   // frames their tails still sound
    MasterFx master_fx_;
    Grinder grinder_;                                 // TRITURE (grind_ring_: what it heard)
    Comb comb_;                                       // GLOBAL PEIGNE (the old BEGAIE's place in the song)
    Color color_;
    Mastering mastering_;
    SafetyCut safety_;
    Limiter limiter_;
    MixGain mix_gain_[int(kSoundCount) + 2 * int(kTrackCount)];
    chain::Over over_;
    volatile uint8_t place_off_ = 0;
    ChipDub chip_dub_;
    Dub dub_fx_;                                      // DUB, the tape delay
    int8_t master_hand_[kMasterAll] = {};            // set_master_hand: the knob's value while it is being recorded
    uint32_t master_hand_on_ = 0;
    ChipBlur chip_blur_[3];
    Blur voice_blur_[3];                              // FLOU, each voice track's own, right after the voice
    uint32_t voice_blur_tail_[3] = {};                // (frames its tail still sounds)
    float voice_blur_amt_[3] = {};                    // (its amount, gliding)
    float voice_blur_out_[kVoiceTracks] = {1.0f, 1.0f, 1.0f};   // (its level: 0 with the processor near full)
    volatile int8_t sound_[kTrackCount][kSoundSettings] = {};   // set in the constructor
    volatile int8_t master_[kMasterAll] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16, 16, 0};
    volatile int master_head_ = -1;
    volatile uint8_t volume_ = kVolumeStart, echo_time_ = kEchoTimeStart;
    static int8_t clamp_master(int p, int v) {         // (the knob's value; a byte kept: master_of first)
        v = v < kMasterMin[p] ? kMasterMin[p] : v > kMasterMax[p] ? kMasterMax[p] : v;
        return int8_t(p == kMasterDub ? Dub::byte_of(v) : v);
    }
    float own_filter() const, shut(float filter) const;
    int dub_now() const;
    float filter_meant() const;
    float filter_now() const;        // FILTRE gliding from step to step
    int master_value(int p) const;   // the hand's, else the step's movement, else the setting
    float verb_l_[kRingJobs * kJobFrames] = {}, verb_r_[kRingJobs * kJobFrames] = {};
    // GAMME PERSO, each block's: the song's 8 notes from MAJEUR, then each track's pads over them. (Last: nothing before it moves.)
    // The drums play no notes: their row's first value is the scale PERSO was made from, plus 1 (0: not kept then).
    static constexpr int kFromRow = 1 + kDrums;
    int degree_kept(int row) const { return kScales[kPersoFrom][row] + perso_[live_][0][row]; }
    int8_t perso_[kBlocks][1 + kTrackCount][kRows] = {};
    volatile uint32_t pads_serial_ = 0;
    float drum_ends_[2 * kSoundCount][DrumVoice::kCut] = {};   // the drums' rooms (set_room)
    int16_t grind_ring_[2 * Grinder::kRing] = {};     // (256 KB, touched only while TRITURE is on)
    // GLOBAL's movements on a loop of their own: last, so that nothing the sound reads moves
    // (their step under the playhead goes into col_, over the block's: col_turn).
    Autos autos_;
    volatile int auto_at_ = 0;                         // 16ths since PLAY, round their loop
    uint32_t auto_any_ = 0;                            // the settings with a movement there
    uint32_t auto_serial_ = 0, auto_count_ = 0;
    // The tracks' (Loops): which have one, where each is, and each lane's place in it.
    volatile uint8_t own_loops_ = 0;
    volatile int16_t dose_ = kDoseAll, dose_to_ = kDoseAll;
    static_assert(kDrums == 0);
    uint8_t loop_of_[kStepIds + (kTrackCount - 1) * kMaxSteps] = {};
    uint8_t loop_at_[kTrackCount] = {};
    volatile uint8_t lane_slot_[kAutoLaneCount];       // (set in the constructor)
    bool loops_full_ = false;
    volatile bool middles_on_ = false, middles_ok_ = false;   // worked out; as the movements are now
    uint8_t col_block_ = 0, col_block_was_ = 0, lanes_due_ = 0;   // the blocks col_ and col_was_ are of
    uint16_t lane_due_[8] = {};
    uint64_t song_on_ = 0;                                             // the song's lines heard now, a bit each
    int song_params_ = 0;                                              // how many of them on a note setting
    int16_t hand_lane_[4] = {-1, -1, -1, -1};
    uint32_t hand_since_[4] = {};
    int middles_at_ = 0;                               // the next to work out, all rows together
    Middles middles_[kBlocks + 1];
    uint32_t loops_serial_ = 0, loops_count_ = 0, loop_count_ = 0;   // (loop_count_: the 16ths since the start)
    Loops rounds_;
    // Curves on a loop of their own (Loops::apart, kAutoApart): a bit a track, a setting of GLOBAL's; where each is; the 16th each step started on.
    volatile uint8_t apart_ = 0;
    uint8_t fresh_ = 0;
    volatile uint32_t auto_apart_ = 0;
    uint8_t slot_at_[kLoopSlots] = {};
    uint32_t count_of_[kStepIds + (kTrackCount - 1) * kMaxSteps] = {};
    // (at the end: put amid the rest they moved every setting after them, 1.5 points more of waits)
    int16_t voice_set_[2][kVoicePlayers][2] = {};      // SPLIT's, KEY's sounds: these settings as they began with (follow_voices)
    uint8_t voice_turned_[kVoiceTracks] = {};          // a bit a sound: moved since
    float drum_monos_[kSoundCount][kRenderFrames / 2 + 1];              // (mix_drums: each drum's own)
    int8_t song_v_[kTrackCount][kParamCount + kSoundSettings];         // (then a voice's own four)
    // MIDI OUT, to one of Enaga's blocks: a job holds several and is computed at one go, so what the steps send waits here for its
    // own, and audio() sends it (send_wires). A pad's note goes at once.
    struct Wire { uint32_t due; uint8_t status, note, velocity; };
    static constexpr uint32_t kWires = 128;            // (a power of 2)
    Wire wires_[kWires];
    volatile uint32_t wires_in_ = 0, wires_out_ = 0;
    uint32_t wire_base_ = 0, wire_half_ = 0;           // the block of audio() the job's first 64 frames are sent at; the 64 frames now
    bool wired_ = false, wire_timed_ = false;
    void wire(int status, int note, int velocity);
    float side_now_[kMelodicCount][2] = {};            // the PIANO's board: how loud on each side now
    Board boards_[kMelodicCount];
    volatile bool leaves_ = false;                     // the block playing was turned off: at its end, another
    uint32_t job_cost_[kTrackCount] = {};              // work_ahead: the cycles a job of each track may take (the dearest of late)
    void (*rest_)(void *) = nullptr;                   // rest_with
    void *rest_of_ = nullptr;
    void rest() const { if (rest_) rest_(rest_of_); }
    bool sweep_ = false;                               // (set_filter_sweep)
    volatile uint8_t metro_beat_ = 4;                  // the metronome's beat, in STEPs
};

}  // namespace easydaw
