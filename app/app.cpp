// EasyDAW, a groovebox for children on the SmplTrek (Enaga firmware): drum, bass, pad, piano and three voice tracks.
//
// How to play (no menus):
//   - The upper row of pads (TRK 1 to 7) chooses the track: drums, bass, pad (NAPPE), piano, voices 1-3; so do LEFT and
//     RIGHT, and the buttons under the screen. The pad and the piano play chords: several notes on a step. A pad
//     held plays its note as long as it is held.
//   - The lower row's 8 pads play the track's eight sounds or notes (low notes on the left), and choose the one
//     the steps show. UP and DOWN choose without playing.
//   - STEP 1-16 put the chosen sound or note on a step, or take it off. PLAY starts, STOP stops. REC (stopped:
//     from PLAY on) records the pads onto the steps, how long bass, pad and piano notes are held, and the knobs'
//     movements. A knob turned without REC clears its movements.
//   - Knobs, on the chosen drum or on the whole track (the others): A pitch, B echo, C length, D filter. FUNC (F1)
//     held: A velocity, B reverb, C and D the track's two effects (drums CRUNCH / ENVELOPPE, bass GRAS / WAH, pad
//     VAGUE / ARPEGE, piano TREMOLO / ARPEGE, voice GRAIN / NUAGE). VALUE the tempo, FUNC + VALUE the swing.
//   - With REC on while it plays, any knob records its movement: the value turned to goes on each step the
//     playhead passes, like a hand on the knob, until it is back where the turning began (or a bar after the last
//     turn).
//   - CLR empties the chosen sound's or note's steps; with REC on, it clears its recorded movements instead.
//     CLR twice quickly empties the whole track: notes, knobs, movements, lengths.
//   - Longer patterns: up to 4 bars, a page each, chosen with the buttons under the screen (SELECT L / R); a note
//     put on an empty page makes the track that long (what it played going on there), the last bar emptied makes
//     it shorter. The screen and the STEP keys show one bar: the one playing, or, stopped, the page chosen.
//     FUNC + STEP n makes the chosen drum (or the other tracks) n steps long, 1 to 16, for rhythms that shift
//     against the others.
//   - FUNC + UP / DOWN: how many steps the chosen row has in a bar (16 as usual; 12 triplets, 24, 5...). Its steps
//     spread over the bar on the screen; STEP 1 to n edit them (past 16: REC while it plays).
//   - Recording a sound (drums): FUNC + REC, then the pad to record onto: it records from the touch and stops once
//     the sound has come and gone, trimmed and kept on the card. FUNC + REC, CLR, a pad: that pad's own sound again.
//   - The voice tracks (each its own sound): FUNC + REC records up to 6 s; OK switches CHOP (the pads play slices of it, cut where
//     sounds start) and MELODY (the pads play all of it at the scale's notes).
//   - F3 (PROJECT): the 16 songs; STEP n goes to song n (each with its own music and recorded sounds; the one
//     left is kept; the arrows and OK too, CLR twice deletes one). F4 (HOME): every track at once; again, or from
//     elsewhere, back to the track. F7 (MIXER): the settings (MORCEAU, EFFETS on the whole mix, GAMME, the track's SON).
//     F8 (EDIT): the song's recorded sounds. FUNC + CLR undoes, FUNC + OK redoes.
//
// The sound is in groove.cpp (the sequencer, settings, effects and mix), drums.cpp, bass.cpp, keys.cpp (pad and
// piano) and voice.cpp; this file is the panel and the screen (the main context) and the audio callback.
#include <initializer_list>

#include <enaga/app.hpp>
#include <enaga/clock.hpp>
#include <enaga/dsp.hpp>
#include <enaga/files.hpp>
#include <enaga/wav.hpp>
#include <enaga/sequencer.hpp>

#include "ahead.hpp"
#include "mic.hpp"
#include "aside.hpp"
#include "bounce.hpp"
#include "shapes.hpp"
#include "takes.hpp"
#include "stems.hpp"
#include "decks.hpp"
#include "groove.hpp"
#include "kits.hpp"
#include "knob.hpp"
#include "lang.hpp"
#include "lead.hpp"
#include "pictures.hpp"
#include "recorder.hpp"
#include <new>

#include "rescue.hpp"
#include "storage.hpp"

namespace easydaw {
namespace {
#include "small_icons.inc"
}  // namespace
}  // namespace easydaw

using namespace easydaw;

namespace {

// The 15 pads lie in two staggered rows (Enaga docs/hardware.md "Panel MCU"): 7 above (TRK 1-7, the odd pad
// numbers), 8 below (TRK 8 to EXT SRC, the even ones), left to right. The lower row plays the track's 8 sounds or
// notes (the low notes on the left); the upper row chooses the track.
constexpr int kPadOfRow[kRows] = {0, 2, 4, 6, 8, 10, 12, 14};
constexpr int kTrackPads = 7;
constexpr int kTrackPadFloor = 12;
constexpr uint32_t kMergeMs = 30;      // a pad pressed again this soon after its press: the same hit landing (simon's logs)    // the upper row: a press under this velocity (1-127) is a brush, not a track chosen
constexpr int kTrackPad[kTrackPads] = {1, 3, 5, 7, 9, 11, 13};

const char *const kTrackNames[kTrackCount] = {"BATTERIE", "BASSE", "SPLIT", "NAPPE", "PIANO", "KEY", "LOOPER"};
// Each track's instruments (OK goes from one to the next), as groove.hpp orders them; the voices have none.
const char *const kKitNames[kKitCount] = {"BATTERIE", "TECHNO", "BIP", "ANALOG", "PERCUS", "NATURE", "ACOUSTIC"};
static_assert(kKitCount == kDrumKits, "a recipe per kit");
const char *const kBassNames[kBassModelCount] = {"BASSE", "ACIDE", "DOUCE", "PINCEE", "CONTREBAS", "TUBA", "8B BASSE"};
const char *const kPadNames[kPadModelCount] = {"NAPPE", "CORDES", "VIOLONCEL", "ORGUE", "CHOEUR", "FLUTE", "SHAKU", "CLARINET", "HAUTBOIS", "SAXO", "8B NAPPE"};
const char *const kPianoNames[kPianoModelCount] = {"PIANO", "RHODES", "CYMBALUM", "METAL", "MARIMBA", "KALIMBA", "GUITARE", "8B PIANO"};
// Each track's own effects (FUNC + C / D: kFx1, kFx2).
const char *const kFxNames[kTrackCount][2] = {
    {"CRUNCH SON", "ENVELOPPE"}, {"GRAS", "WAH"}, {"BEGAIE", "ROBOT"}, {"VAGUE", "ARPEGE"}, {"TREMOLO", "ARPEGE"},
    {"GRAIN SON", "NUAGE SON"}, {"ROBOT", "BEGAIE"}};
// The sound's settings (FUNC + TRK) that only shape one of those effects: 1 kFx1's, 2 kFx2's, 0 heard always.
constexpr int kSoundNeeds[kTrackCount][4] = {{0, 0, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 1, 2}, {0, 0, 1, 2},
                                              {0, 0, 1, 2}, {0, 0, 0, 0}};
// A track's name on the screen: its instrument's, for those that have several.
const char *track_title(const Groove &g, int track) {
    const int i = g.instrument(track);
    switch (g.kind(track)) {
    case kDrums: return kKitNames[i];
    case kBass: return kBassNames[i];
    case kPad: return kPadNames[i];
    case kPiano: return kPianoNames[i];
    default: return kTrackNames[g.kind(track)];
    }
}
// The tracks in order: TRK 1 to 7 of the upper row, and the order the arrows go through them.
constexpr int kTrackOrder[kTrackCount] = {kDrums, kBass, kPiano, kPad, kVoice, kVoice2, kVoice3};   // short, then long attacks
static_assert(kTrackCount == kTrackPads, "a track per upper pad");
// Each track's colour, red, green, blue (0-10), on its upper pad and on the lower row while it is chosen. Single
// LED colours or plain mixes, so every pad shows them alike.
// The tracks' colours, TRK 1 to 7, as a rainbow (simon); a muted track is white (kMutedColour), whatever it is.
constexpr uint8_t kTrackColour[kTrackCount][3] = {
    {10, 0, 0},     // TRK 1: red
    {10, 5, 0},     // TRK 2: orange (half green: with 3 it read as red, simon)
    {10, 10, 0},    // TRK 3: yellow
    {0, 10, 0},     // TRK 4: green
    {0, 8, 10},     // TRK 5: sky blue
    {0, 0, 10},     // TRK 6: blue
    {8, 0, 10},     // TRK 7: violet
};
constexpr uint8_t kMutedColour[3] = {4, 4, 4};
// On the unit a pad's level 1 is off, 2 the dimmest light (simon's try 21 Dec).

// Names to read aloud, in the 5 x 7 font (capitals, no accents).
// Each kit's 8 sounds, by row.
const char *const kDrumNames[kKitCount][kRows] = {
    {"BOUM", "TCHAK", "DOIGTS", "TSS", "TCHHH", "DOUM", "TOM", "TOC"},
    {"BOUM", "TCHAK", "CLAP", "TSS", "TCHHH", "SUB", "TOM", "RIDE"},
    {"BOUM", "TCHAK", "PCHH", "TSS", "TCHHH", "DOUM", "TOM", "BIP"},
    {"BOUM 808", "CAISSE", "CLAP", "TSS", "TCHHH", "TOM", "CLOCHE", "RIM"},
    {"DJEMBE", "DJEM MAIN", "SHAKER", "CLAVES", "TAMBOURI", "CONGA", "BONGO", "TRIANGLE"},
    {"TONNERRE", "GOUTTE", "OISEAU", "CRAC", "VAGUE", "BOL", "GRILLON", "BOIS"},
    {"BOUM", "TCHAK", "BAGUETTE", "TSS", "TCHHH", "DOUM", "TOM", "RIDE"}};
// Each kit's sound's family, so a drum pad's list offers its own kind first: 0 GROSSE CAISSE, 1 CAISSE CLAIRE, 2 CLAP,
// 3 CHARLEY, 4 CYMBALE, 5 TOM, 6 PERCUS, 7 BRUITAGE. A pad's own kind: its row's in BATTERIE.
constexpr int kDrumFamilies = 8;
const char *const kFamilyNames[kDrumFamilies] = {"GROSSE CAISSE", "CAISSE CLAIRE", "CLAP", "CHARLEY", "CYMBALE", "TOM", "PERCUS", "BRUITAGE"};
constexpr int8_t kDrumFamily[kKitCount][kRows] = {
    {0, 1, 2, 3, 4, 5, 5, 6}, {0, 1, 2, 3, 4, 0, 5, 4}, {0, 1, 2, 3, 4, 5, 5, 6},
    {0, 1, 2, 3, 4, 5, 6, 6}, {0, 1, 3, 6, 3, 5, 5, 6}, {7, 7, 7, 7, 7, 7, 7, 7}, {0, 1, 6, 3, 4, 5, 5, 4}};
// Notes' names, a semitone each from DO; the scales' and keys' names (F7, GAMME).
const char *const kPitchNames[12] = {"DO", "DO#", "RE", "MIB", "MI", "FA", "FA#", "SOL", "SOL#", "LA", "SIB", "SI"};
const char *const kScaleNames[kScaleAll] = {"PENTA-", "PENTA+", "MAJEUR", "MINEUR", "BLUES", "DORIEN", "JAPON", "MIN.HAR", "MIXO", "ORIENT", "PERSO"};
// "SOL 2": a MIDI note's name and octave (C2, MIDI 36, is DO 1, as the bass's lowest).
void note_name(int midi, char *out) {
    const char *name = kPitchNames[((midi % 12) + 12) % 12];
    int n = 0;
    while (*name) out[n++] = *name++;
    out[n++] = ' ';
    const int octave = midi / 12 - 2;
    if (octave < 0) out[n++] = '-';
    out[n++] = char('0' + (octave < 0 ? -octave : octave));
    out[n] = 0;
}
const char *const kSliceNames[kRows] = {"BOUT 1", "BOUT 2", "BOUT 3", "BOUT 4", "BOUT 5", "BOUT 6", "BOUT 7", "BOUT 8"};
// Each voice's recording on the card (the first kept its name from before).
constexpr const char *kVoiceFile[kVoiceTracks] = {"VOIX.WAV", "VOIX2.WAV", "VOIX3.WAV"};
// The LOOPER's 8 loops (VOIX3.WAV, its one sound before, becomes the first if it has none).
constexpr const char *kLoopFile[kRows] = {"BOUCLE1.WAV", "BOUCLE2.WAV", "BOUCLE3.WAV", "BOUCLE4.WAV",
                                          "BOUCLE5.WAV", "BOUCLE6.WAV", "BOUCLE7.WAV", "BOUCLE8.WAV"};
constexpr uint32_t kLoopHoldMs = 450;     // a LOOPER pad with a loop, held this long: it records a new one

constexpr int kTempoMin = 60, kTempoMax = 180, kTempoStart = 100;
constexpr uint32_t kFlashMs = 90, kShowMs = 1500;
constexpr uint32_t kWaitMs = 8000;        // waiting this long for a sound to record: give up
constexpr uint32_t kPreviewMs = 600;      // how long a pad or piano note sounds when put on a step, stopped
constexpr uint32_t kSweepMs = 4;         // update's full passes: this far apart
constexpr uint32_t kKeepMs = 5000;        // how often the music is written to the card, if it changed
// Long loops in the main context, cut into short pieces with a call between them. On the unit's processor an
// interrupt can't come in a branch's delay slots, and a tight loop (a byte compare, a big copy) can sit in them the
// whole time: the audio's interrupt then waits and its block is late, a click with the processor far from full.
__attribute__((noinline)) void breathe() { __asm__ __volatile__("" ::: "memory"); }
bool same_bytes(const void *a, const void *b, uint32_t bytes) {
    const uint8_t *x = static_cast<const uint8_t *>(a), *y = static_cast<const uint8_t *>(b);
    for (uint32_t at = 0; at < bytes; at += 512) {
        const uint32_t n = bytes - at < 512 ? bytes - at : 512;
        bool same = true;
        for (uint32_t i = 0; i < n; i++) same &= x[at + i] == y[at + i];
        if (!same) return false;
        breathe();
    }
    return true;
}
void copy_bytes(void *to, const void *from, uint32_t bytes) {
    uint8_t *d = static_cast<uint8_t *>(to);
    const uint8_t *s = static_cast<const uint8_t *>(from);
    for (uint32_t at = 0; at < bytes; at += 1024) {
        __builtin_memcpy(d + at, s + at, bytes - at < 1024 ? bytes - at : 1024);
        breathe();
    }
}
constexpr const char *kSongFile = "MUSIQUE.BIN";
constexpr const char *kStemFile = "PISTES.BIN";      // the LOOPER: the bounced folder on its pads (stems.hpp)
constexpr const char *kChansonFile = "CHANSON.TXT";   // the LOOPER pad 8: which recording (LIVE folder) is its song
constexpr const char *kStripFile = "STRIP.BIN";    // every track's strip: ECHO MIDI, PISTE, ...
constexpr const char *kSynthFile = "DRUMSYN.BIN";   // each drum's own TIMBRE BRUIT VARIATION DISTO CLIC CHUTE, the instruments' synthesis
constexpr const char *kDrumFile = "DRUMX.BIN";     // the drums' pages past 16 steps of each bar
constexpr const char *kBlocksFile = "BLOCS.BIN";   // the song's blocks 1-4 (the song file holds the one playing)
constexpr const char *kKnobFile = "PASAD.BIN";     // STEP + A-D: each step's offset of the knobs' settings, every block's
constexpr const char *kAssignFile = "BOUTONS.BIN"; // what FUNC + A-D put on the base screen's knobs, each track's
constexpr const char *kLoopsFile = "AUTOPIST.BIN"; // the tracks' automations on loops of their own (LEFT / RIGHT in GLOBAL; Groove::Loops)
constexpr const char *kAutosFile = "AUTOS.BIN";    // GLOBAL's automations on a loop of their own, and its bars (VALUE there)
constexpr const char *kPadsFile = "PADS.BIN";      // GAMME PERSO, every block's (the song file holds the live one's)
constexpr const char *kNudgeFile = "DECALE.BIN";   // each note's DECALE (a moment before or after its step), every block's

int row_of_pad(int pad) {
    for (int r = 0; r < kRows; r++)
        if (kPadOfRow[r] == pad) return r;
    return -1;
}

int text_length(const char *s) {
    int n = 0;
    while (s[n]) n++;
    return n;
}
// The automations' sign (simon: one icon, the same everywhere, rather than a word): a curve through its points, 11 by 7.
// In a text, '$' and a space after it (two letters wide).
void auto_mark(enaga::Canvas &canvas, int x, int y, uint8_t grey) {
    static const uint16_t kRows[7] = {0x060, 0x070, 0x098, 0x107, 0x203, 0x600, 0x600};
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < 11; i++) if (kRows[j] & (0x400 >> i)) canvas.pixel(x + i, y + j, grey);
}
// A value near a round one (simon): turn up to reach it, turn down, or right on it. One character of the text each,
// drawn by put_text (Enaga's font has no such signs).
constexpr char kTurnUp = 1, kTurnDown = 2, kRightOn = 3;

// Text as it is, with the three signs above: a triangle up, a triangle down, or what follows underlined (a line before a
// value read as a minus).
void put_text(enaga::Canvas &canvas, int x, int y, const char *s, uint8_t grey) {
    for (int k = 0; s[k]; k++) if (s[k] == '$') {      // the automations' sign, the rest round it
        char rest[32];
        int n = 0;
        for (; s[n] && n < 31; n++) rest[n] = s[n] == '$' ? ' ' : s[n];
        rest[n] = 0;
        put_text(canvas, x, y, rest, grey);
        auto_mark(canvas, x + 6 * k, y, grey);
        return;
    }
    char plain[32];
    int n = 0, at = -1;
    for (; s[n] && n < 31; n++) {
        const bool sign = s[n] >= kTurnUp && s[n] <= kRightOn;
        if (sign) at = n;
        plain[n] = sign ? ' ' : s[n];
    }
    if (at < 0) { canvas.text(x, y, s, grey); return; }
    plain[n] = 0;
    canvas.text(x, y, plain, grey);
    x += 6 * at;
    if (s[at] == kRightOn) {                          // (big_text's rows stop at the screen's foot)
        canvas.rect(x + 6, y + 8 < ENAGA_SCREEN_H ? y + 8 : y + 7, 6 * (n - at - 1) - 1, 1, grey);
        return;
    }
    for (int k = 0; k < 3; k++) canvas.rect(x + 2 - k, s[at] == kTurnUp ? y + 2 + k : y + 4 - k, 1 + 2 * k, 1, grey);
}
// Text on the screen, in the language chosen (lang.hpp: French as written, else its English): at x, centred on
// mid, or ending at right.
void say(enaga::Canvas &canvas, int x, int y, const char *s, uint8_t grey) { put_text(canvas, x, y, tr(s), grey); }
void say_mid(enaga::Canvas &canvas, int mid, int y, const char *s, uint8_t grey) {
    s = tr(s);
    put_text(canvas, mid - 3 * text_length(s), y, s, grey);
}
void say_right(enaga::Canvas &canvas, int right, int y, const char *s, uint8_t grey) {
    s = tr(s);
    put_text(canvas, right - 6 * text_length(s), y, s, grey);
}
// How a key is pressed, drawn in the help's texts (simon: a sign rather than words, and no lone dot, it read as REC): an
// arrow down onto a key, '*' once; '"' twice, two arrows; '=' held, the key long and dots after the arrow. Gives how far the
// text after it goes.
// '&': the two keys under the screen (simon: shown, not said), a screen and them under it.
bool press_sign(char c) { return c == '*' || c == '"' || c == '=' || c == '&'; }
int press_mark(enaga::Canvas &canvas, int x, int y, char c) {
    if (c == '&') {
        canvas.rect(x + 1, y, 11, 1, 9), canvas.rect(x + 1, y + 4, 11, 1, 9);
        canvas.rect(x + 1, y + 1, 1, 3, 9), canvas.rect(x + 11, y + 1, 1, 3, 9);
        canvas.rect(x + 2, y + 6, 4, 1, 15), canvas.rect(x + 7, y + 6, 4, 1, 15);
        return 14;
    }
    const int wide = c == '=' ? 13 : c == '"' ? 11 : 5;
    for (int n = 0; n < (c == '"' ? 2 : 1); n++) {
        const int at = x + 1 + n * 6;
        canvas.rect(at + 2, y, 1, 5, 15), canvas.rect(at, y + 2, 5, 1, 15), canvas.rect(at + 1, y + 3, 3, 1, 15);
    }
    if (c == '=') for (int i = 6; i < wide; i += 2) canvas.pixel(x + 1 + i, y + 2, 15);
    canvas.rect(x + 1, y + 6, wide, 1, 15);
    return wide + 3;
}
// The unit's arrow keys in a text, '^' '_' '{' '}': a full triangle each, 5 by 3.
bool arrow_sign(char c) { return c == '^' || c == '_' || c == '{' || c == '}'; }
void arrow_mark(enaga::Canvas &canvas, int x, int y, char c, uint8_t grey) {
    for (int k = 0; k < 3; k++) {
        if (c == '^') canvas.rect(x + 2 - k, y + 2 + k, 1 + 2 * k, 1, grey);
        else if (c == '_') canvas.rect(x + k, y + 2 + k, 5 - 2 * k, 1, grey);
        else canvas.rect(c == '{' ? x + 1 + k : x + 3 - k, y + 3 - k, 1, 1 + 2 * k, grey);
    }
}
// A help text with these signs: the key (up to its first sign or ':', if the line starts with one) in one grey, the rest in
// another.
void say_pressed(enaga::Canvas &canvas, int x, int y, const char *s, uint8_t key_grey, uint8_t grey) {
    s = tr(s);
    bool key = false;
    for (int k = 0; s[0] != ' ' && s[k] && !key; k++) key = s[k] == ':' || press_sign(s[k]);
    for (int k = 0; s[k]; k++) {
        if (press_sign(s[k])) { x += press_mark(canvas, x, y, s[k]), key = false; continue; }
        const char one[2] = {s[k], 0};
        if (arrow_sign(s[k])) arrow_mark(canvas, x, y, s[k], key ? key_grey : grey);
        else put_text(canvas, x, y, one, key ? key_grey : grey);
        x += 6;
        if (s[k] == ':') key = false;
    }
}
// A number in small digits (3 by 5 pixels, a pixel apart), ending at right: the track's volume by its name.
void tiny_number(enaga::Canvas &canvas, int right, int y, int v, uint8_t grey) {
    static const uint16_t kGlyph[10] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF};
    int x = right - 3;
    do {
        const uint16_t g = kGlyph[v % 10];
        for (int row = 0; row < 5; row++)
            for (int col = 0; col < 3; col++)
                if (g & (1u << (14 - row * 3 - col))) canvas.pixel(x + col, y + row, grey);
        x -= 4, v /= 10;
    } while (v > 0);
}

// Text at twice or more the font's size. Enaga draws text only on the screen's own canvas, so the small text is
// drawn on its bottom 8 rows (kept aside and put back), read back, and copied in blocks.
void big_text(enaga::Canvas &canvas, int x, int y, const char *s, uint8_t grey, int scale);
// The base screen's bottom line: big when it fits (10 letters), else small, on two lines if it must (21 a line).
// Two lines of 12 letters at most, cut at a space (the right of the screen is taken).
void narrow_text(enaga::Canvas &canvas, int x, int y, const char *s, uint8_t grey) {
    s = tr(s);
    int n = 0, cut = 12;
    while (s[n]) n++;
    if (n <= cut) { canvas.text(x, y, s, grey); return; }
    while (cut > 0 && s[cut] != ' ') cut--;
    char first[13];
    for (int i = 0; i < cut; i++) first[i] = s[i];
    first[cut] = 0;
    canvas.text(x, y, first, grey);
    canvas.text(x, y + 8, s + cut + 1, grey);
}
void bottom_text(enaga::Canvas &canvas, const char *s, uint8_t grey) {
    s = tr(s);
    int n = 0;
    while (s[n]) n++;
    if (n <= 10) { big_text(canvas, 2, 104, s, grey, 2); return; }
    if (n <= 21) { put_text(canvas, 2, 110, s, grey); return; }
    int cut = 21;                                      // two lines, cut at a space
    while (cut > 0 && s[cut] != ' ') cut--;
    if (cut == 0) cut = 21;
    char first[22];
    for (int i = 0; i < cut; i++) first[i] = s[i];
    first[cut] = 0;
    canvas.text(2, 105, first, grey);
    canvas.text(2, 115, s + cut + (s[cut] == ' ' ? 1 : 0), grey);
}
void big_text(enaga::Canvas &canvas, int x, int y, const char *s, uint8_t grey, int scale) {
    s = tr(s);
    constexpr int kH = 8, kTop = ENAGA_SCREEN_H - kH;
    uint8_t *px = canvas.data() + kTop * ENAGA_SCREEN_W;
    uint8_t saved[kH * ENAGA_SCREEN_W], glyphs[kH * ENAGA_SCREEN_W];
    for (int i = 0; i < kH * ENAGA_SCREEN_W; i++) { saved[i] = px[i]; px[i] = 0; }
    put_text(canvas, 0, kTop, s, 15);
    for (int i = 0; i < kH * ENAGA_SCREEN_W; i++) { glyphs[i] = px[i]; px[i] = saved[i]; }
    for (int j = 0; j < kH; j++)
        for (int i = 0; i < ENAGA_SCREEN_W / scale; i++)
            if (glyphs[j * ENAGA_SCREEN_W + i]) canvas.rect(x + i * scale, y + j * scale, scale, scale, grey);
}

// A TRK pad's number, 1 to 7, 13 lines tall, 5 wide (the help's two lines).
void tall_number(enaga::Canvas &canvas, int x, int y, int n, uint8_t grey) {
    static const uint8_t kRows7[7][7] = {{4, 12, 4, 4, 4, 4, 14}, {14, 17, 1, 2, 4, 8, 31}, {31, 2, 4, 2, 1, 17, 14}, {2, 6, 10, 18, 31, 2, 2},
                                         {31, 16, 30, 1, 1, 17, 14}, {6, 8, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8}};
    if (n < 1 || n > 7) return;
    for (int j = 0; j < 13; j++)
        for (int i = 0; i < 5; i++)
            if (kRows7[n - 1][j < 7 ? j / 2 : (j + 1) / 2] >> (4 - i) & 1) canvas.pixel(x + i, y + j, grey);
}

// Small pictures, a row of text each ('#' lit), for those who don't read yet: the tracks (11 by 11) and the
// settings pages (9 by 9).
constexpr int kIconSize = 11, kPageIconSize = 9;
const char *const kTrackIcons[kTrackCount][kIconSize] = {   // in the Track order
    {"#...###...#", "..###.###..", ".##.....##.", ".#.......#.", "##.......##", "#.....#...#",   // a bass drum with its hole, drawn by simon
     "##...#.#.##", ".#....#..#.", ".##.....##.", "..###.###..", "##..###..##"},
    {"..#####....", ".##...##.##", "##.....#.##", "###....##..", ".#.....##..", ".......#.##",   // the bass clef
     "......##.##", ".....##....", "....##.....", "..##.......", "##........."},
    {"......#....", "...#..#....", ".#.#..##...", ".#.##.##.#.", "##.##.##.##", "##.##.##.##",   // SPLIT: a sound in slices
     "##.##.##.##", ".#.##.##.#.", ".#.#..##...", "...#..#....", "......#...."},
    {"...........", "....###....", "...#...#...", "..#.....##.", ".##.......#", "#.........#",   // a cloud
     "#.........#", ".#########.", "...........", "...........", "..........."},
    {"###########", "#.###.###.#", "#.###.###.#", "#.###.###.#", "#.###.###.#", "#..#...#..#",   // keys
     "#..#...#..#", "#..#...#..#", "#..#...#..#", "#..#...#..#", "###########"},
    {"..#######..", ".#.......#.", "#..#...#..#", "#..#...#..#", "#.........#", "#...###...#",   // KEY: someone singing
     "#..#####..#", "#..#####..#", "#...###...#", ".#.......#.", "..#######.."},
    {".......#...", ".......##..", ".#########.", "##.....##.#", "#......#..#", "#..#......#",   // LOOPER: round and round
     "#.##.....##", ".#########.", "..##.......", "...#.......", "..........."},
};
const char *const kMicIcon[kIconSize] = {"....###....", "...#####...", "...#####...", "...#####...", "...#####...",
                                         ".#.#####.#.", ".#..###..#.", "..#.....#..", "...#####...", ".....#.....",
                                         "...#####..."};

// The app's own icon (icon.txt, as the Enaga menu shows it), for the screen it opens on.
const char *const kLogo[16] = {
    "................",
    ".FFFFFFFFFFFFFF.",
    ".F............F.",
    ".F.33FF333333.F.",
    ".F.3F33F3333F.F.",
    ".F.F3333F33F3.F.",
    ".F.333333FF33.F.",
    ".F............F.",
    ".F.AA.FF.66.CCF.",
    ".F.AA.FF.66.CCF.",
    ".F............F.",
    ".F.88.FF.AA.55F.",
    ".F.88.FF.AA.55F.",
    ".F............F.",
    ".FFFFFFFFFFFFFF.",
    "................"};
constexpr uint32_t kSplashMs = 4500;      // how long that screen stays, unless a pad or key is touched (2.5 s: too short to read, simon)

void icon(enaga::Canvas &canvas, int x, int y, const char *const *rows, int size, uint8_t grey, int scale = 1) {
    for (int j = 0; j < size; j++)
        for (int i = 0; i < size; i++)
            if (rows[j][i] == '#') canvas.rect(x + i * scale, y + j * scale, scale, scale, grey);
}

// A name's small picture (7 by 7), or nullptr: kSmallIcons, by the name as shown ("@drum", "@mic"... for others).
const char *const *small_icon(const char *name) {
    for (const SmallIcon &icon : kSmallIcons) {
        int i = 0;
        while (icon.name[i] && icon.name[i] == name[i]) i++;
        if (!icon.name[i] && !name[i]) return icon.rows;
    }
    return nullptr;
}
// A name with its small picture before it, if it has one: the picture at x, the name after.
void named(enaga::Canvas &canvas, int x, int y, const char *name, uint8_t grey) {
    const char *const *rows = small_icon(name);
    if (rows) icon(canvas, x, y, rows, 7, grey);
    say(canvas, x + 9, y, name, grey);
}

// A track's picture (each voice its own: a sound in slices, someone singing, a loop).
const char *const *track_icon(int track) { return kTrackIcons[track]; }

// A name, if any, then a number: "ECHO 4", "HAUTEUR +3", "100". out holds 16 characters with the NUL.
void label(char *out, const char *name, int v, bool sign, int room = 0) {
    int n = 0;
    name = tr(name);
    if (!room) room = english() ? 10 : 8;    // (English names are a little longer)
    while (*name && n < room) out[n++] = *name++;
    if (n > 0) out[n++] = ' ';
    if (v < 0) { out[n++] = '-'; v = -v; }
    else if (sign && v > 0) out[n++] = '+';
    char digits[6];
    int d = 0;
    do { digits[d++] = char('0' + v % 10); v /= 10; } while (v > 0 && d < 5);
    while (d > 0) out[n++] = digits[--d];
    out[n] = 0;
}

}  // namespace

// In the browser try page (WebAssembly), the page keeps the music in the browser between visits: it reads the last
// kept copy here, and puts it back on the card before the app starts. Nothing of this is in the unit's build.
#ifdef __EMSCRIPTEN__
namespace {
Song g_web_song;
uint32_t g_web_kept = 0;
}  // namespace
extern "C" {
__attribute__((export_name("easydaw_song"))) const void *easydaw_song() { return &g_web_song; }
__attribute__((export_name("easydaw_song_bytes"))) uint32_t easydaw_song_bytes() { return sizeof(Song); }
__attribute__((export_name("easydaw_song_kept"))) uint32_t easydaw_song_kept() { return g_web_kept; }
}
#endif

// Mode song: the song open is one of two (decks.hpp). Every line that says groove_, shapes_ or stems_ means the open one's.
#define groove_ (*deck_)
#define shapes_ (*shape_)
#define stems_ (*stem_)

class EasyDaw : public enaga::App, private Takes::Host {
public:
    bool init() override {
        open_box();                            // (the first allocation: rescue.hpp)
        set_breath([](void *app) { static_cast<EasyDaw *>(app)->render_pending(); }, this);
        if (!groove_.init() || !recorder_.init() || !takes_.init(&groove_, &recorder_, this)) return false;
        groove_.set_chains(true);              // (the track open live, the others ahead: Groove::mix_track)
        file_ = new uint8_t[sound_file_bytes() + 16];   // (+ a little: a copy reads one byte more, to see a file too big)
        history_ = new Song[kUndo + 1];
        clr_kept_ = new ClrKept[kUndo];
        if (!keeper_.init() || !shapes_.init(groove_, keeper_)) return false;
        shapes_.rest_with([](void *app) { static_cast<EasyDaw *>(app)->render_pending(); }, this);
        before_write([](void *app) { static_cast<EasyDaw *>(app)->split_open(); }, this);   // (a copy two places play: its own first)
        const int language = load_language();         // never chosen (the first time): the opening screen asks
        set_english(language == 1);
        choose_language_ = language < 0;
        band_ = load_band();
        load_clock_ms(clock_ms_, Lead::kMostMs);
        song_clock_.set_early(clock_ms_[0], clock_ms_[1]);
        history_autos_ = new Groove::Autos[kUndo];     // (after all the sound's own: its places in the cache stay)
        const int last = load_last_slot();
        if (last < 0) save_last_slot(0);               // the first time: song 1, empty
        bool play = false;                             // (MODE SIMPLE when the power went: again)
        const int simple_last = load_simple(&play, simple_icon_);
        for (uint8_t &i : simple_icon_) i = i < kKidDrawings ? i : 0;
        open_slot(play ? kSlots + simple_last : last < 0 ? 0 : last, last < 0);
        load_begins();
        mode_ = kPlaying;                              // the song: TRK 1, the drums (F7 only opens when touched)
        track_ = kDrums;
        if (hold_) ask(kAskRescue);
        return true;
    }

    // ---- after a crash (rescue.hpp): the song as it was in RAM offered at the next start, put in a free place: never over
    // the one on the card. ----
    static constexpr uint32_t kBuild = kSongVersion * 1000003u + uint32_t(sizeof(Groove)) * 31u + uint32_t(sizeof(rescue::Box));
    void open_box() {
        box_ = reinterpret_cast<rescue::Box *>(new uint8_t[rescue::kBoxBytes]);
        const uint32_t end = box_->head.end;
        if (rescue::found(*box_, kBuild, ENAGA_APP_LIMIT)) {
            // All that run had is kept as it is: a block over it, whole ways of L2 long, and this run after it.
            left_ = *box_;
            const uint32_t from = uint32_t(uintptr_t(box_)) + rescue::kBoxBytes;
            const uint32_t ways = (end - from + 2 * rescue::kWay) / rescue::kWay;
            hold_ = new (std::nothrow) uint8_t[ways * rescue::kWay - rescue::kHeapAdds];
        }
        box_->head.magic = 0;
    }
    // Now and then (each full pass): the box as things are. The song's place and sum: box_song.
    void watch_box() {
        rescue::Head &h = box_->head;
        const bool nudges = groove_.nudge_serial() != box_nudge_, knobs = groove_.knob_serial() != box_knob_;
        if (nudges || knobs) {                         // 4 KB a pass (changed meanwhile: from the start again)
            const uint32_t bytes = nudges ? Groove::nudge_bytes() : Groove::knob_bytes(), n = bytes - box_at_ < 4096 ? bytes - box_at_ : 4096;
            const uint32_t serial = nudges ? groove_.nudge_serial() : groove_.knob_serial();
            if (box_at_ == 0) box_serial_ = serial;
            __builtin_memcpy((nudges ? box_->nudges : box_->knobs) + box_at_, (nudges ? groove_.nudge_memory() : groove_.knob_memory()) + box_at_, n);
            box_at_ += n;
            if (box_at_ >= bytes) box_at_ = 0, (nudges ? box_nudge_ : box_knob_) = box_serial_;
            return;
        }
        if (groove_.auto_serial() != box_autos_ && !(recording_ && song_clock_.running())) {   // (8 KB: once the recording ends)
            box_autos_ = groove_.auto_serial();
            __builtin_memcpy(&box_->autos, &groove_.autos(), sizeof box_->autos);
            return;
        }
        if (now_ - box_ms_ < 500 && h.magic != 0) return;
        box_ms_ = now_;
        if (!h.song) return;
        groove_.flush_block();                         // (16 bytes: which block is live)
        h.slot = slot();
        h.store = groove_.block_memory();
        h.blocks_used = groove_.blocks_used();
        uint32_t end = uint32_t(uintptr_t(h.store)) + groove_.block_bytes();
        for (int i = 0; i < rescue::kSounds; i++) {
            uint32_t most = 0;
            h.sounds[i] = sound_at(i, h.lengths[i], most);
            const uint32_t to = uint32_t(uintptr_t(h.sounds[i])) + most * 4;
            if (to > end) end = to;
        }
        const uint32_t songs = uint32_t(uintptr_t(history_ + kUndo));
        h.end = songs > end ? songs : end;
        if (const uint32_t to = uint32_t(uintptr_t(h.loops)) + sizeof(Groove::Loops); h.loops && to > h.end) h.end = to;
        groove_.lane_values(h.synth, h.strip);
        __builtin_memcpy(h.pads, groove_.pads_memory(), sizeof h.pads);
        for (int r = 0; r < kRows; r++) h.loop_tempo[r] = loop_tempo(r);
        __builtin_memcpy(h.assigned, &assigned_, sizeof h.assigned);
        static_assert(sizeof h.shapes == sizeof(Shapes::Kept));
        __builtin_memcpy(h.shapes, &shapes_.kept(), sizeof h.shapes);
        h.box = uint32_t(uintptr_t(box_)), h.build = kBuild, h.magic = rescue::kMagic;
        rescue::seal(*box_);
    }
    void box_song(const Song &song, uint32_t sum) {
        box_->head.song = &song, box_->head.song_sum = sum;
        box_->head.loops = loops_of(slot_of(history_at_));
        if (const uint32_t to = uint32_t(uintptr_t(box_->head.loops)) + sizeof(Groove::Loops); box_->head.loops && to > box_->head.end) box_->head.end = to;
        if (box_->head.magic) rescue::seal(*box_);
    }
    // The song's sounds in a row: the drums' 0-7, the voices' 8-10, the loops 11-18.
    float *sound_at(int i, uint32_t &length, uint32_t &most) {
        length = groove_.made_length(i);               // (the recording: what is made of it, shapes.hpp, is made again)
        if (i < kRows) { most = kRecordMaxFrames; return groove_.sample_frames(i); }
        i -= kRows;
        if (i < kVoiceTracks) { most = kVoiceMaxFrames; return groove_.voice_frames(i); }
        i -= kVoiceTracks;
        most = kLoopMaxFrames;
        return groove_.loop_frames(i);
    }
    static const char *sound_name(int i) {
        return i < kRows ? sound_file_name(i) : i < kRows + kVoiceTracks ? kVoiceFile[i - kRows] : kLoopFile[i - kRows - kVoiceTracks];
    }
    void rescue_song(bool yes) {
        if (!hold_) return;
        if (yes) {
            const int from_slot = simple() ? kSlots : 0, most = simple() ? kSlots + kSimpleSlots : kSlots;   // (MODE SIMPLE: stays in it)
            int to = from_slot;
            while (to < most && taken(to)) to++;
            if (to == most) { ask(kAskRescue); show_text("PAS DE PLACE"); return; }
            song_clock_.stop();
            keep_song();
            open_slot(to);
            const rescue::Head &h = left_.head;
            StemRef stems;                             // (a bounced folder on the LOOPER: only its name, on the card already)
            if (read_slot_bytes(h.slot, kStemFile, &stems, sizeof stems) && stems.magic == kStemMagic) {
                stems_.open(groove_, stems);
            }
            for (int r = 0; r < kRows; r++) {
                const float at = h.loop_tempo[r];
                if (!stems_.holds(r)) stems_.set_loop(groove_, r, at < 0.0f ? -at : at, at > 0.0f);
            }
            keep_small(kSmallStems);
            Song &song = now_song_;
            copy_bytes(&song, h.song, sizeof song);
            groove_.load_from(song, &tempo_);
            groove_.restore_store(h.store, h.blocks_used != 0);
            groove_.adopt_pads(h.pads);
            groove_.adopt_autos(&left_.autos);
            groove_.adopt_loops(h.loops);
            groove_.own_autos();
            if (simple()) groove_.set_auto_halves(2);  // (the child's: its 16 steps, all there is)
            __builtin_memcpy(&assigned_, h.assigned, sizeof h.assigned);
            groove_.set_lane_values(h.synth, h.strip);
            __builtin_memcpy(groove_.nudge_memory(), left_.nudges, Groove::nudge_bytes());
            groove_.nudge_adopt();
            __builtin_memcpy(groove_.knob_memory(), left_.knobs, Groove::knob_bytes());
            groove_.knob_adopt();
            for (int i = 0; i < rescue::kSounds; i++) {
                const uint32_t n = h.lengths[i];
                if (n == 0) continue;
                uint32_t was = 0, most = 0;
                float *frames = sound_at(i, was, most);
                __builtin_memcpy(frames, h.sounds[i], n * sizeof(float));
                const int v = i - kRows;
                if (i < kRows) groove_.set_sample_length(i, n);
                else if (v < kVoiceTracks) {
                    uint32_t starts[kRows];
                    find_slices(frames, n, starts, kRows);
                    groove_.set_slices(starts, v);
                    groove_.set_voice_length(n, v);
                    wave_length_[v] = 0xffffffffu;
                } else groove_.set_loop_length(v - kVoiceTracks, n);
                keeper_.mark(sound_name(i), frames, n);
            }
            {
                Shapes::Kept shapes;
                __builtin_memcpy(&shapes, h.shapes, sizeof shapes);
                shapes_.adopt(shapes);
            }
            block_view_ = groove_.block();
            for (int t = 0; t < kTrackCount; t++)
                for (int r = 0; r < kRows; r++)
                    for (int p = 0; p < kParamCount; p++) last_turned_[t][r][p] = groove_.param(t, r, p);
            tempo_ = tempo_ < kTempoMin ? kTempoMin : tempo_ > kTempoMax ? kTempoMax : tempo_;
            enaga::clock::set_tempo(clock_tempo());
            loaded_tempo_ = tempo_;
            loaded_scale_ = groove_.master(kMasterScale), loaded_key_ = groove_.master(kMasterKey);
            forget_history();
            synth_serial_ = groove_.synth_serial() - 1, strip_serial_ = groove_.strip_serial() - 1;      // (all of it to the card)
            nudge_serial_ = groove_.nudge_serial() - 1, knob_serial_ = groove_.knob_serial() - 1;
            pads_serial_ = groove_.pads_serial() - 1;
            autos_serial_ = loops_serial_ = 0;         // (no state has that number)
            ext_serial_ = groove_.ext_serial() - 1, blocks_serial_ = groove_.blocks_serial() - 1;
            saved_.magic = 0;
            changes_++;
            keep_song();
            keep_last(to);
            groove_.reset_playhead();
            show_value("RETROUVE: MORCEAU", to + 1, false);
        }
        delete[] hold_;
        hold_ = nullptr;
    }

    // (the second argument, the first time on this card, no longer matters: song 1 starts empty too)
    // first: the app's first time on this card, when an empty first song gets a beat to start with.
    void rest() { if (filling_) render_pending(); }   // (a song made ready while another plays: the sound's jobs between two pieces of it)
    void open_slot(int to, bool = false) {
        if (!filling_) end_touches(), keep_all();   // (a take of the last song, still being worked out)
        groove_.hush();                        // every note let go first: none left hanging from the last song (simon)
        shapes_.close();
        if (!filling_) keeper_.forget();       // (the last song's sounds: on the card already, or the card refused them)
        set_slot(to);
        groove_.set_quick(simple() ? 2.0f : 1.0f), groove_.set_filter_sweep(simple());
        stems_.close();
        if (!filling_) broken_ = 0;
        kit_rows_ = 0;
        for (int r = 0; r < kRows; r++) {
            groove_.set_sample_length(r, 0);   // silent while its frames change
            groove_.set_sample_length(r, load_sound(r, groove_.sample_frames(r), kRecordMaxFrames, file_));
            sound_read(r, groove_.sample_length(r));
        }
        for (int v = 0; v < kVoiceTracks; v++) {
            groove_.set_voice_length(0, v);
            const uint32_t voice = load_wav(kVoiceFile[v], groove_.voice_frames(v), kVoiceMaxFrames, file_);
            if (v < 2) sound_read(kRows + v, voice);
            uint32_t starts[kRows];
            find_slices(groove_.voice_frames(v), voice, starts, kRows);
            groove_.set_slices(starts, v);
            groove_.set_voice_length(voice, v, known_pitch(kVoiceFile[v], voice));
            wave_length_[v] = 0xffffffffu;
            if (filling_) render_pending();
        }
        if (!filling_) takes_.forget_all(), listening_ = flip_shape_ = false;
        for (int r = 0; r < kRows; r++) {
            groove_.set_loop_length(r, 0);
            uint32_t n = load_wav(kLoopFile[r], groove_.loop_frames(r), kLoopMaxFrames, file_);
            if (r == 0 && n == 0) n = load_wav(kVoiceFile[2], groove_.loop_frames(r), kVoiceMaxFrames, file_);
            groove_.set_loop_length(r, n, known_pitch(kLoopFile[r], n));
            sound_read(kRows + kVoiceTracks + r, n);
            if (filling_) render_pending();
        }
        rest();
        shapes_.open(file_);                   // (ETIREMENT and TRANSPOSE: what was made of them)
        shapes_serial_ = shapes_.serial();
        wave_key_[0] = 0xffffffffu;
        rest();
        // Its music, if it was kept.
        bool opened = false;                           // (else a new song)
        if (load_bytes(kSongFile, &saved_, sizeof saved_) || load_bytes(kSongFile, &saved_, kSongBytesV33)) {   // (or before the octave pages)
            rest();
            groove_.load_from(saved_, &tempo_);
            opened = true;
        } else {                                       // kept by an older EasyDAW
            static SongV15 v15;
            static SongV13 v13;
            static SongV12 v12;
            static SongV11 v11;
            static SongV10 v10;
            static SongV9 v9;
            static SongV8 v8;
            static SongV7 v7;
            static SongV6 v6;
            static SongV5 v5;
            static SongV4 v4;
            static SongV3 v3;
            static SongV2 v2;
            Song &song = now_song_;
            // (version 16 read into saved_, free here: a Song is a little bigger; kept again as now, after)
            static_assert(sizeof(SongV18) <= sizeof(Song) && sizeof(SongV17) <= sizeof(Song), "older songs read into saved_");
            static_assert(sizeof(SongV19) <= sizeof(Song) && sizeof(SongV23) <= sizeof(Song), "older songs read into saved_");
            if ((load_bytes(kSongFile, &saved_, sizeof(SongV23)) && upgrade(reinterpret_cast<const SongV23 &>(saved_), song)) ||
                (load_bytes(kSongFile, &saved_, sizeof(SongV22)) && upgrade(reinterpret_cast<const SongV22 &>(saved_), song)) ||
                (load_bytes(kSongFile, &saved_, sizeof(SongV21)) && upgrade(reinterpret_cast<const SongV21 &>(saved_), song)) ||
                (load_bytes(kSongFile, &saved_, sizeof(SongV20)) && upgrade(reinterpret_cast<const SongV20 &>(saved_), song)) ||
                (load_bytes(kSongFile, &saved_, sizeof(SongV19)) && upgrade(reinterpret_cast<const SongV19 &>(saved_), song)) ||
                (load_bytes(kSongFile, &saved_, sizeof(SongV18)) && upgrade(reinterpret_cast<const SongV18 &>(saved_), song)) ||
                (load_bytes(kSongFile, &saved_, sizeof(SongV17)) && upgrade(reinterpret_cast<const SongV17 &>(saved_), song)) ||
                (load_bytes(kSongFile, &saved_, sizeof(SongV16)) && upgrade(reinterpret_cast<const SongV16 &>(saved_), song)) ||
                (load_bytes(kSongFile, &v15, sizeof v15) && upgrade(v15, song)) ||
                (load_bytes(kSongFile, &v13, sizeof v13) && upgrade(v13, song)) ||
                (load_bytes(kSongFile, &v12, sizeof v12) && upgrade(v12, song)) ||
                (load_bytes(kSongFile, &v11, sizeof v11) && upgrade(v11, song)) ||
                (load_bytes(kSongFile, &v10, sizeof v10) && upgrade(v10, song)) ||
                (load_bytes(kSongFile, &v9, sizeof v9) && upgrade(v9, song)) ||
                (load_bytes(kSongFile, &v8, sizeof v8) && upgrade(v8, song)) ||
                (load_bytes(kSongFile, &v7, sizeof v7) && upgrade(v7, song)) ||
                (load_bytes(kSongFile, &v6, sizeof v6) && upgrade(v6, song)) ||
                (load_bytes(kSongFile, &v5, sizeof v5) && upgrade(v5, song)) ||
                (load_bytes(kSongFile, &v4, sizeof v4) && upgrade(v4, song)) ||
                (load_bytes(kSongFile, &v3, sizeof v3) && upgrade(v3, song)) ||
                (load_bytes(kSongFile, &v2, sizeof v2) && upgrade(v2, song))) {
                groove_.load_from(song, &tempo_);
                opened = true;
            } else {                                   // a new or deleted song: empty (the very first too: simon's choice)
                blank(song);
                groove_.load_from(song, &tempo_);
                for (int t = 0; t < kTrackCount; t++)          // (SON too: what CLR held gives back)
                    for (int k = 0; k < kSoundSettings; k++) groove_.set_sound(t, k, kSoundStart[t][k]);
                for (int t = 0; t < kTrackCount; t++) groove_.set_mix(t, kMixVolume, kTrackVolumeStart);   // (80, as an instrument loaded)
                for (int t = 0; t < kTrackCount; t++)          // a new song: every setting as made now (blank() is an old song's)
                    for (int r = 0; r < kRows; r++)
                        for (int p = 0; p < kParamCount; p++) groove_.set_param(t, r, p, kParamStart[t][p]);
                if (simple()) { groove_.set_echo_time(kSimpleEcho); for (int t = 0; t < kTrackCount; t++) simple_follow(t); }
                groove_.save_to(saved_, tempo_);       // nothing to keep until it changes
            }
        }
        rest();
        groove_.reset_synth();
        if (load_bytes(kSynthFile, groove_.synth_memory(), Groove::synth_bytes())) groove_.synth_adopt();
        synth_serial_ = groove_.synth_serial();
        rest();
        groove_.reset_strip();
        strip_kept_ = true;
        if (load_bytes(kStripFile, groove_.strip_memory(), Groove::strip_bytes())) groove_.strip_adopt();
        else for (int before = 0; before <= Groove::kStripOlder; before++)     // (an older file: Groove::old_strip_lanes)
            if (load_bytes(kStripFile, groove_.strip_memory(), Groove::old_strip_bytes(before))) { Groove::widen_strip(groove_.strip_memory(), before), groove_.strip_adopt(); break; }
            else if (before == Groove::kStripOlder) {                      // (none kept: a song from when it was written only once touched, or a new one)
                strip_kept_ = false;
                if (simple()) { for (int t = 0; t < kTrackCount; t++) if (melodic_slot(t) >= 0) groove_.set_strip(t, Groove::kArpSpeed, kSimpleArp); }
                else if (opened) groove_.strip_as_before();
            }
        strip_serial_ = groove_.strip_serial();
        rest();
        groove_.reset_ext();                             // (the drums' extra pages: the song's own, if it kept any)
        rest();
        groove_.reset_blocks();                          // one block, unless the song kept more
        {   // (read into the store with the live pattern set aside; nothing usable: one block, as reset)
            bool kept = false;
            rest();
            if (load_bytes(kBlocksFile, groove_.park_blocks(), groove_.block_bytes())) kept = groove_.adopt_blocks();
            for (int before = 0; before <= Groove::kStripOlder + 2 && !kept; before++)   // (an older file: Groove::old_pattern_bytes)
                if (load_bytes(kBlocksFile, groove_.park_blocks(), groove_.old_block_bytes(before))) groove_.widen_blocks(before), kept = groove_.adopt_blocks();
            if (!kept) groove_.reset_blocks();
        }
        rest();
        {   // (GAMME PERSO: each block's, after the blocks)
            int8_t kept[Groove::pads_bytes()];
            groove_.adopt_pads(load_bytes(kPadsFile, kept, sizeof kept) ? kept : nullptr);
            pads_serial_ = groove_.pads_serial();
        }
        rest();
        {   // (GLOBAL's automations on their own loop: read into the copies' buffer)
            Groove::Autos *const kept = reinterpret_cast<Groove::Autos *>(file_);
            groove_.adopt_autos(load_bytes(kAutosFile, kept, sizeof *kept) ? kept : nullptr);
            autos_serial_ = groove_.auto_serial();
            groove_.own_autos();                       // (made on the blocks' lengths: its file now)
            if (simple()) groove_.set_auto_halves(2);
            if (!groove_.has_autos()) autos_serial_ = groove_.auto_serial();   // (nothing to keep)
        }
        rest();
        {   // (the tracks' on theirs; and all of them moving as recorded)
            Groove::Loops *const kept = reinterpret_cast<Groove::Loops *>(file_);
            groove_.adopt_loops(load_bytes(kLoopsFile, kept, sizeof *kept) || load_bytes(kLoopsFile, kept, Groove::kLoopsBefore) ? kept : nullptr);   // (or before the curves on their own)
            loops_serial_ = groove_.loops_serial();
            groove_.full_dose();
            amplitude_ = amplitude_back_ = 100;
        }
        rest();
        groove_.reset_nudges();                          // (DECALE: each block's, after the blocks)
        if (load_bytes(kNudgeFile, groove_.nudge_memory(), Groove::nudge_bytes())) groove_.nudge_adopt();
        nudge_serial_ = groove_.nudge_serial();
        rest();
        groove_.reset_knobs();                           // (STEP + A-D: each block's, after the blocks)
        if (load_bytes(kKnobFile, groove_.knob_memory(), Groove::knob_bytes())) groove_.knob_adopt();
        knob_serial_ = groove_.knob_serial();
        rest();
        load_assigned();
        if (load_bytes(kDrumFile, groove_.ext_memory(), groove_.ext_file_bytes())) groove_.ext_adopt();
        ext_serial_ = groove_.ext_serial();
        rest();
        block_view_ = groove_.block();
        if (!filling_) small_ &= uint16_t(~kSmallStems);
        StemRef stems;
        if (load_bytes(kStemFile, &stems, sizeof stems) && stems.magic == kStemMagic) {
            stems_.open(groove_, stems);
        }
        rest();
        deck_slot_[deck_at()] = to;
        if (!filling_) load_chanson();                 // the LOOPER's pad 8: its song, if it has one
        blocks_serial_ = groove_.blocks_serial();
        tempo_ = tempo_ < kTempoMin ? kTempoMin : tempo_ > kTempoMax ? kTempoMax : tempo_;
        for (int t = 0; t < kTrackCount; t++)
            for (int r = 0; r < kRows; r++)
                for (int p = 0; p < kParamCount; p++) last_turned_[t][r][p] = groove_.param(t, r, p);
        if (!filling_) opened_from(to);
        if (!filling_) enaga::clock::set_tempo(clock_tempo());
        loaded_tempo_ = tempo_;                        // a reset goes back to these, not to the start (the key kept)
        loaded_scale_ = groove_.master(kMasterScale), loaded_key_ = groove_.master(kMasterKey);
        if (!filling_) forget_history();
    }

    // ---- Mode song: the next song made ready in the other groove while this one plays, from the shelf (storage.hpp). ----
    // What the app keeps about the open song, set aside while the other one is.
    struct Assigned {                            // the root's A-D put by FUNC + A-D (kAssignFile), GLOBAL's last
        uint32_t magic = 0x31424441u;
        int8_t target[kTrackCount + 1][4] = {};  // target + 1; 0: as made (start_knob); -1: free (load_assigned)
        uint8_t one[kTrackCount + 1][4] = {};    // (no longer used: a pad held says it, simon)
    };
    struct Desk {
        Song saved;
        int slot, tempo, loaded_tempo, loaded_scale, loaded_key, block_view;
        uint32_t synth, strip, ext, autos, loops, pads, nudge, knob, blocks, shapes;
        int amplitude, amplitude_back;
        bool strip_kept;
        Assigned assigned, kept_assigned;
        int last_turned[kTrackCount][kRows][kParamCount];
    };
    Desk *desk_[2] = {};
    bool filling_ = false;
    int deck_at() const { return deck_ == &decks_.groove[0] ? 0 : 1; }
    void set_down(Desk &d) const {
        copy_resting(&d.saved, &saved_, sizeof saved_);
        d.slot = slot(), d.tempo = tempo_, d.loaded_tempo = loaded_tempo_, d.loaded_scale = loaded_scale_, d.loaded_key = loaded_key_, d.block_view = block_view_;
        d.synth = synth_serial_, d.strip = strip_serial_, d.ext = ext_serial_, d.autos = autos_serial_, d.loops = loops_serial_, d.pads = pads_serial_;
        d.nudge = nudge_serial_, d.knob = knob_serial_, d.blocks = blocks_serial_, d.shapes = shapes_serial_;
        d.amplitude = amplitude_, d.amplitude_back = amplitude_back_;
        d.strip_kept = strip_kept_, d.assigned = assigned_, d.kept_assigned = kept_assigned_;
        __builtin_memcpy(d.last_turned, last_turned_, sizeof last_turned_);
    }
    void take_up(int at) {                             // the open song: that groove's
        const Desk &d = *desk_[at];
        deck_ = &decks_.groove[at], shape_ = &shapes_of_[at], stem_ = &stems_of_[at];
        copy_resting(&saved_, &d.saved, sizeof saved_);
        set_slot(d.slot);
        tempo_ = d.tempo, loaded_tempo_ = d.loaded_tempo, loaded_scale_ = d.loaded_scale, loaded_key_ = d.loaded_key, block_view_ = d.block_view;
        synth_serial_ = d.synth, strip_serial_ = d.strip, ext_serial_ = d.ext, autos_serial_ = d.autos, loops_serial_ = d.loops, pads_serial_ = d.pads;
        nudge_serial_ = d.nudge, knob_serial_ = d.knob, blocks_serial_ = d.blocks, shapes_serial_ = d.shapes;
        amplitude_ = d.amplitude, amplitude_back_ = d.amplitude_back, amplitude_last_ = false;
        strip_kept_ = d.strip_kept, assigned_ = d.assigned, kept_assigned_ = d.kept_assigned;
        __builtin_memcpy(last_turned_, d.last_turned, sizeof last_turned_);
        box_at_ = 0, box_nudge_ = box_knob_ = 0xffffffffu, box_autos_ = groove_.auto_serial() - 1;   // (the box after a crash: all of this one)
    }
    // The second groove, the first time a song has two songs (its memory: 33 MB). false: no memory.
    bool two_decks() {
        if (desk_[1]) return true;
        Groove &g = decks_.groove[1];
        for (Desk *&d : desk_) if (!d) d = new (std::nothrow) Desk;
        if (!desk_[0] || !desk_[1] || !g.init() || !shapes_of_[1].init(g, keeper_)) return false;
        g.set_chains(true);
        shapes_of_[1].rest_with([](void *app) { static_cast<EasyDaw *>(app)->render_pending(); }, this);
        return true;
    }
    static constexpr const char *kSongFiles[] = {kSongFile, "VOIX.WAV", "VOIX2.WAV", "VOIX3.WAV", "BOUCLE1.WAV", "BOUCLE2.WAV", "BOUCLE3.WAV", "BOUCLE4.WAV", "BOUCLE5.WAV", "BOUCLE6.WAV",
        "BOUCLE7.WAV", "BOUCLE8.WAV", "SON1.WAV", "SON2.WAV", "SON3.WAV", "SON4.WAV", "SON5.WAV", "SON6.WAV", "SON7.WAV", "SON8.WAV",
        kBlocksFile, kDrumFile, kSynthFile, kStripFile, kNudgeFile, kKnobFile, kPadsFile, kAutosFile, kLoopsFile, kAssignFile, kStemFile, kChansonFile, Shapes::kFile};
    // The song `which` into the groove that is not heard. The sound goes on (load_wav and the rest breathe: render_pending).
    bool fill_next(int which) {
        if (decks_.leaving() || decks_.armed() || !two_decks()) return false;
        const int here = deck_at(), to = 1 - here;
        set_down(*desk_[here]);
        render_pending();
        deck_ = &decks_.groove[to], shape_ = &shapes_of_[to], stem_ = &stems_of_[to];
        filling_ = true;
        groove_.rest_with([](void *app) { static_cast<EasyDaw *>(app)->render_pending(); }, this);
        open_slot(which);
        rest();
        aim_knobs();
        groove_.reset_playhead();
        morceau_seen();
        rest();
        set_down(*desk_[to]);
        rest();
        groove_.rest_with(nullptr, nullptr);
        deck_ok_[to] = true;
        filling_ = false;
        take_up(here);
        render_pending();
        return true;
    }
    struct Band { const char *one, *two; };                 // the help band's two lines (band())
#include "opening.inc"
#include "chain.inc"
#include "song_export.inc"
    // The next one has taken over: the screen and the hands follow it.
    void watch_decks() {
        decks_.rinse_some();
        const float t = decks_.take_tempo();
        if (t > 0.0f) enaga::clock::set_tempo(t);
        if (chain_on_ && decks_.on_air() == deck_at() && decks_.changes() != chain_changes_) chain_passed(true);   // (the next place, the same copy: no other groove)
        if (decks_.on_air() == deck_at() || filling_ || !desk_[1]) return;
        // (the sound in between: the song read, compared, copied, some 700 KB of slow memory just as the new one begins)
        end_touches();
        render_pending();
        stow();                                        // (what was changed in the one that left)
        render_pending();
        set_down(*desk_[deck_at()]);
        deck_ok_[deck_at()] = true;
        render_pending();
        take_up(decks_.on_air());
        render_pending();
        forget_history();
        render_pending();
        chain_passed();
    }

    // The songs' screen (F3): STEP n goes to song n, after keeping the one playing.
    void keep_last(int to) { if (to >= kSlots && to < kChainFirst) simple_last_ = to - kSlots, save_simple(true, to - kSlots, simple_icon_); else if (to < kKidFirst) save_last_slot(to); }
#include "simple.inc"
    void open_songs() {
        read_small();                          // (all in RAM since the app opened: known.inc; no card here, simon)
        write_to_ = kWriteNone;
        song_cursor_ = slot();
        settle_place();
        songs_page_ = in_place_ >= 0 || chain_on_ || slot() >= kChainFirst ? 2 : 0;       // (from a place of the song: back up to it)
        if (songs_page_ == 2) chain_page(), in_place_ = -1;
        if (songs_page_ == 2 && !song_clock_.running()) place_layers();
        mode_ = kSongs;
    }
    const char *sound_name(int track, int k) const {
        static const char *const kSound[kTrackCount][4] = {
            {"REV TAILLE", "REV TON", "ABIME", "-"},    // drums: their own reverb's (whole kit); ABIME: CRUNCH's
            {"SYNC", "GLISSE", "CLAQUE", "BALAYE"},      // bass (SYNC: the old TON's place; CONTREBAS: ARCHET for CLAQUE)
            {"ATTAQUE", "RELACHE", "-", "HASARD"},     // voice 1: SPLIT
            {"ATTAQUE", "RELACHE", "RYTHME VAGUE", "OCTAVE ARP"},    // pad
            {"BRILLANT", "RELACHE", "RYTHME TREMOLO", "OCTAVE ARP"},   // piano
            {"ATTAQUE", "RELACHE", "TAILLE GRAIN", "HAUT NUAGE"},  // voice 2: KEY
            {"ATTAQUE", "RELACHE", "ENVEL BEGAIE", "ACCELERE"}};    // voice 3: LOOPER; ENVELOPPE: the dip at each repeat (tremolo); ACCELERE: BEGAIE closer and closer; left, fast at first, slowing
        return k == groove_.bow_slot(track) ? "ARCHET" : kSound[groove_.kind(track)][k];
    }
    // The tempo (wide range): x2 from 3 detents in a row, x5 from 7, x10 from 11 (each under 120 ms apart).
    int tempo_fast() const { return tempo_fast_; }
    // How much a detent is worth on a setting of this range (knob.hpp).
    int accel(int range) const { return knob_step(fast_, full_, range); }
    // TAP TEMPO (FUNC held + PLAY tapped in time): from the second tap, the mean of the last gaps (up to 4); a pause
    // over 2 s starts again. Every screen, playing or not.
    uint32_t taps_[5] = {};
    int tap_count_ = 0;
    void tap_tempo() {
        const uint32_t at = enaga::event_ms();
        if (tap_count_ > 0 && at - taps_[tap_count_ - 1] > 2000) tap_count_ = 0;
        if (tap_count_ == 5) { for (int i = 0; i < 4; i++) taps_[i] = taps_[i + 1]; tap_count_ = 4; }
        taps_[tap_count_++] = at;
        if (tap_count_ < 2) { show_text("TAP TEMPO"); return; }
        const uint32_t span = taps_[tap_count_ - 1] - taps_[0];
        if (span == 0) return;
        set_tempo(int(60000.0f * float(tap_count_ - 1) / float(span) + 0.5f));
        tempo_until_ = now_ + 2000;                    // (shown large a moment: draw_top)
    }
    // MODE SIMPLE: a STEP is an eighth, the 16 of them 2 bars (simon): the clock at half the tempo said.
    float clock_tempo() const {
        const float t = float(tempo_) + (chain_on_ ? chain_offset_ : 0.0f);   // (the mode song's TEMPO over it)
        return (simple() ? 0.5f : 1.0f) * (t < float(kTempoMin) ? float(kTempoMin) : t > float(kTempoMax) ? float(kTempoMax) : t);
    }
    static int beat_steps() { return simple() ? 2 : 4; }     // the STEPs of a beat (4 beats a bar): the metronome, PLAY's and VALUE's lights
    void set_tempo(int t) {
        t = t < kTempoMin ? kTempoMin : t > kTempoMax ? kTempoMax : t;
        if (t == tempo_) return;
        tempo_ = t;
        enaga::clock::set_tempo(clock_tempo());
    }
    int master_now(int p) const {
        if (master_touch_[p].active) return master_touch_[p].value;   // (REC: the hand's, as heard; the step just begun has it a moment later)
        const int head = groove_.master_step(p);
        const int m = head >= 0 ? groove_.master_movement(p, head) : kNoMovement;
        return m != kNoMovement ? m : groove_.master(p);
    }
    void master_turn(int p, int delta) {
        if (kMasterMax[p] - kMasterMin[p] > 20 && !exact_turn_) delta *= accel(kMasterMax[p] - kMasterMin[p]);   // wide ranges: faster when turned fast
        const int step = groove_.master_step(p);
        if (recording_ && song_clock_.running() && step >= 0) {
            const int v = master_now(p) + delta;       // the hand first, not what plays
            Touch &t = master_touch_[p];
            groove_.record_master_movement(p, step, v);
            if (t.active) t.back.notch([&](int) { return step; });
            t = {true, -1, 0, groove_.master_movement(p, step), step, kSteps, step, false, false, now_, t.active ? t.back : Back()};
            groove_.set_master_hand(p, master_touch_[p].value);   // (the hand first, until let go)
        } else {
            groove_.set_master(p, groove_.master(p) + delta);
            if (groove_.has_master_movements(p)) {
                groove_.clear_master_movements(p);
                show_text("$  EFFACEE");
            }
        }
    }

    // ---- FUNC + TRK: the track's own screen, all on one: its sound's 4 settings (the knobs A to D, pushed: back
    // as made) and its instruments (a lower pad each). A voice: pad 1 records it, CLR twice empties it.
    int choices(int track) const { return is_voice(track) ? 1 : kInstrumentCount[groove_.kind(track)]; }
    int chosen(int track) const { return is_voice(track) ? -1 : groove_.instrument(track); }
    const char *choice_name(int track, int i) const {
        static const char *const kModes[1] = {"MICRO"};
        switch (groove_.kind(track)) {
        case kDrums: return kKitNames[i];
        case kBass: return kBassNames[i];
        case kPad: return kPadNames[i];
        case kPiano: return kPianoNames[i];
        default: return kModes[i];
        }
    }
    // A sound setting whose effect is off just now (it shapes it, so turning it alone changes nothing).
    bool sleeping(int k) const {
        const int need = kSoundNeeds[groove_.kind(track_)][k];
        return need && groove_.param(track_, selected_[track_], need == 1 ? kFx1 : kFx2) == 0;
    }
    // A voice's pad, its own: A VOLUME, B DEBUT, C FIN, D HAUTEUR: a pad held on the base
    // screen (all three voices), the LOOPER's SON page (its chosen loop). Recordable on the steps as any setting.
    static constexpr int kLoopKnob[4] = {kDrumGain, kStart, kEnd, kDrumPan};
    static constexpr const char *kLoopKnobName[4] = {"VOLUME", "DEBUT", "FIN", "HAUTEUR"};
    void loop_turn(int k, int delta) {
        if (pencil_tape()) { tape_turn(k, delta); return; }
        if (pencil_two()) {
            if (k == 3 && follow_here()) follow_turn(delta);
            else if (k < 3 && shape_sound() >= 0) shape_turn(k, delta);
            else show_text(k < 3 && stem_here() ? "PISTE: SANS EFFET" : "RIEN A REGLER ICI");
            return;
        }
        if (k > 0 && stem_here()) { show_text("PISTE: SANS EFFET"); return; }
        turn(kLoopKnob[k], delta, kLoopKnobName[k], k == 3);
        const float *data = nullptr;
        uint32_t n = 0;
        const int row = selected_[track_];
        if (k == 3) {
            int at = 0;
            for (const char *c = kLoopKnobName[k]; *c; c++) shown_[at++] = *c;
            shown_[at++] = ' ';
            quarters(shown_ + at, value_now(row, kDrumPan));
        } else if ((k == 1 || k == 2) && shown_[0] == kLoopKnobName[k][0] && pad_sound(track_, row, &data, &n)) {
            int at = 0;                                // "DEBUT 1.25S"
            for (const char *c = kLoopKnobName[k]; *c; c++) shown_[at++] = *c;
            shown_[at++] = ' ';
            seconds(shown_ + at, track_, row, value_now(row, kLoopKnob[k]), n);
        }
    }
    // ---- F8's second page (the keys under the screen): the whole recording made longer, higher... (shapes.hpp). A SPLIT or KEY
    // voice: its recording; the LOOPER, the drums: the chosen pad's. Worked out once, so never on the steps (simon).
    static constexpr int kLoopSound = kRows + kVoiceTracks;
    static constexpr const char *kWayNames[Shapes::kWays] = {"FRAPPE PROPRE", "FRAPPE SALE", "TENU PROPRE", "TENU SALE", "VOIX PROPRE", "VOIX SALE"};
    int shape_sound() const {                          // -1: nothing recorded there
        const int row = selected_[track_];
        const int i = track_ == kDrums ? (one_drum() ? row : -1) : !is_voice(track_) ? -1 : track_ != kVoice3 ? kRows + voice_slot(track_) : stems_.holds(row) ? -1 : kLoopSound + row;
        return i >= 0 && groove_.made_length(i) > 1 ? i : -1;
    }
    static const char *shape_name(int k) {             // (TRANSPOSE alone is the bar's, in the step editor)
        static const char *const kFr[3] = {"ETIREMENT", "TRANSPOSE", "MODE"}, *const kEn[3] = {"TIME STRETCH", "PITCH SHIFT", "MODE"};
        return (english() ? kEn : kFr)[k];
    }
    const char *shape_text(char *out, int i, int k) const {
        const Shapes::Set &s = shapes_.at(i);
        if (k == 2) return kWayNames[s.way];
        label(out, "", k == 0 ? int(s.percent) : int(s.high), k == 1);
        int n = 0;
        while (out[n]) n++;
        if (k == 0) out[n++] = '%', out[n] = 0;
        return out;
    }
    void shape_turn(int k, int delta) {
        if (step_held_ >= 0) { step_turned_ = true; show_text("REGLE LE SON ENTIER"); return; }
        const int i = shape_sound();
        if (track_ == kVoice3 && takes_.on() && takes_.row() == selected_[kVoice3]) { show_text("PRISE EN COURS"); return; }
        const Shapes::Set s = shapes_.at(i);
        const int one = delta > 0 ? 1 : -1;
        if (k == 0) {
            const int to = s.percent + delta * (exact_turn_ ? 1 : accel(Shapes::kLongMax - Shapes::kLongMin));
            shapes_.set(i, to, s.high, s.way);
            if (to > shapes_.longest(i) && shapes_.longest(i) < Shapes::kLongMax) { show_text("16 SECONDES AU PLUS"); return; }
        } else shapes_.set(i, s.percent, s.high + (k == 1 ? delta : 0), s.way + (k == 2 ? one : 0), s.fit, s.tempo);
        char value[12], text[22];
        const char *const name = shape_name(k), *const v = tr(shape_text(value, i, k));
        int n = 0;
        for (const char *c = name; *c; c++) text[n++] = *c;
        text[n++] = ' ';
        for (const char *c = v; *c && n < 21; c++) text[n++] = *c;
        text[n] = 0;
        show_text(text);
    }
    // CALAGE (LEFT, RIGHT; simon: "etirer au temps"): the next length, shorter or longer, that lasts a whole number of beats at
    // the song's tempo, to the frame. Worked out once: another tempo later, and it is to be done again; a loop that follows
    // the tempo follows it from there (loop_bases).
    static constexpr int kFits = 8;
    static constexpr const char *kFitNames[kFits] = {"1/4 TEMPS", "1/2 TEMPS", "1 TEMPS", "2 TEMPS", "1 MESURE", "2 MESURES", "4 MESURES", "8 MESURES"};
    static float fit_frames(int f, float tempo) { return float(1u << f) * 720000.0f / tempo; }   // (a sixteenth, twice, four times...)
    // The LOOPER, KEY: how much of the sound the chosen pad plays, DEBUT to FIN (that part is what CALAGE fits: a silence left
    // at an end by the recording, cut there, doesn't count; simon).
    float shape_part() const {
        if (track_ != kVoice3 && track_ != kVoice2) return 1.0f;
        const int row = selected_[track_], a = groove_.param(track_, row, kStart), b = groove_.param(track_, row, kEnd);
        const int most = b > a ? b - a : a - b;
        return most > 0 ? float(most) / float(2 * kFineMax) : 1.0f;
    }
    float shape_heard(int i) const {                   // how long it lasts now, in frames, SUIT TEMPO with it
        const int row = i - kLoopSound;
        const float made = row >= 0 && stems_.follows(row) ? loop_base(row) : 0.0f;
        return float(shapes_.length(i)) * shape_part() * (made > 0.0f ? made / tempo_now() : 1.0f);
    }
    static bool fit_is(float frames, float heard) { return heard > frames - 48.0f && heard < frames + 48.0f; }   // (a millisecond)
    const char *fit_text(int i) const {
        const float heard = shape_heard(i);
        for (int f = 0; f < kFits; f++) if (fit_is(fit_frames(f, tempo_now()), heard)) return kFitNames[f];
        return shapes_.at(i).tempo > 0.0f ? "A REFAIRE" : "LIBRE";   // (the tempo changed since)
    }
    void shape_fit(bool longer) {
        const int i = shape_sound();
        if (i < 0) return;
        if (track_ == kVoice3 && takes_.on() && takes_.row() == selected_[kVoice3]) { show_text("PRISE EN COURS"); return; }
        const float heard = shape_heard(i), tempo = tempo_now(), part = shape_part();
        const uint32_t n = groove_.made_length(i);
        for (int k = 0; k < kFits; k++) {
            const int f = longer ? k : kFits - 1 - k;
            const float to = fit_frames(f, tempo);
            if (fit_is(to, heard) || (to > heard) != longer) continue;
            const uint32_t whole = uint32_t(to / part + 0.5f);
            if (!Shapes::fits(n, whole)) break;
            const Shapes::Set s = shapes_.at(i);
            shapes_.set(i, s.percent, s.high, s.way, whole, tempo);
            four_ = kShapeFour, four_knob_ = 0, four_track_ = track_;   // (CLR: ETIREMENT)
            loop_bases();
            show_text(kFitNames[f]);
            return;
        }
        show_text(longer ? "PAS PLUS LONG" : "PAS PLUS COURT");
    }
    // The tempo a loop that follows the song's goes from: its own, or the one CALAGE put it at.
    float loop_base(int row) const {
        const Shapes::Set &s = shapes_.at(kLoopSound + row);
        return s.tempo > 0.0f ? s.tempo : stems_.ref().pads[row].tempo;
    }
    void loop_bases() {
        for (int r = 0; r < kRows; r++)
            if (!stems_.holds(r)) groove_.set_loop_base(r, stems_.follows(r) ? loop_base(r) : 0.0f);
    }
    void shape_reset(int k) {
        const int i = shape_sound();
        if (i < 0 || k > 2) return;
        const Shapes::Set s = shapes_.at(i), made = Shapes::first(i);
        shapes_.set(i, k == 0 ? made.percent : s.percent, k == 1 ? made.high : s.high, k == 2 ? made.way : s.way, k == 0 ? 0 : s.fit, k == 0 ? 0.0f : s.tempo);
    }
    // That page's keys: UP/DOWN the pad, OK hears it.
    bool pencil_two_key(int key) {
        if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) {
            selected_[track_] = (selected_[track_] + (key == ENAGA_KEY_DOWN ? 1 : kRows - 1)) % kRows;
            drum_one_ = selected_[track_];
        }
        if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN || key == ENAGA_KEY_OK) {
            if (key == ENAGA_KEY_OK || !song_clock_.running()) hear_shape();
            return true;
        }
        if (key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT) { shape_fit(key == ENAGA_KEY_RIGHT); return true; }
        return (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D);
    }
    // Held: as made (DEBUT at the start, FIN at the end, HAUTEUR 0), as a group held elsewhere (ENVERS: SYNTHESE, D).
    static constexpr const char *kToneNames[kToneSettings] = {"COMPRESSE", "DISTO", "ECRASE", "RADIO"};
    // SON's 4 below: on the song's steps, as VOLUME and PAN (a STEP held: that step; REC playing: where it plays;
    // else the setting, its movements gone).
    // A STEP held as the automations count it (Groove::held_step); a movement, else the setting.
    // Each curve on its own loop may be elsewhere (Groove::lane_of, rec_lane): asked for that one.
    int held_lane(int track, int lane) const { return groove_.held_step(track, selected_[track], step_held_, lane); }
    int held_at(int track, int row, int p) const { return groove_.held_step(track, row, step_held_, groove_.param_lane(track, row, p)); }
    int mix_lane(int t, int w) const { return groove_.lane_of(t, Groove::kLoopMix, w); }
    int tone_lane(int t, int k) const { return groove_.lane_of(t, Groove::kLoopTone, k); }
    int synth_lane(int t, int row, int k) const { return groove_.lane_of(t, Groove::kLoopSynth, row * 16 + k); }
    int strip_lane(int t, int k) const { return groove_.lane_of(t, Groove::kLoopStrip, k); }
    static int or_set(int m, int setting) { return m != kNoMovement ? m : setting; }
    void tone_turn(int k, int delta) {
        const int t = track_, lane = tone_lane(t, k), step = groove_.rec_lane(t, lane);
        if (step_held_ >= 0) {
            step_turned_ = true;
            if (groove_.stretch(t, selected_[t], id_bar(step_held_)) != kSteps) { show_text("PAS: 16 PAR MESURE"); return; }
            const int m = groove_.tone_movement(t, k, held_lane(t, lane));
            groove_.record_tone(t, k, held_lane(t, lane), (m != kNoMovement ? m : groove_.tone(t, k)) + delta);
            show_value(kToneNames[k], groove_.tone_movement(t, k, held_lane(t, lane)), k == kToneComp);
            return;
        }
        if (recording_ && song_clock_.running() && step >= 0) {
            Lane &l = lane_touch(kLaneTone, t, 0, k, or_set(groove_.tone_movement(t, k, step), groove_.tone(t, k)), step);
            groove_.record_tone(t, k, step, l.value + delta);
            l.value = groove_.tone_movement(t, k, step);
            show_value(kToneNames[k], l.value, k == kToneComp);
            return;
        }
        const bool moved = groove_.tone_moving(t, k);
        groove_.set_tone(t, k, groove_.tone(t, k) + delta);
        if (moved) groove_.clear_tone_movements(t, k), show_text("$  EFFACEE");
        else show_value(kToneNames[k], groove_.tone(t, k), k == kToneComp);
    }
    void open_track(int track) {
        if (mode_ != kTrack) track_back_mode_ = mode_ == kOverview ? kOverview : kPlaying;   // where the same TRK again goes back to
        leave_sampling();
        drum_one_ = -1;                               // the drums: the whole kit first
        import_at_ = -1;
        if (pencil_page_ == 2) pencil_page_ = 0;      // (K7, SON: a track's own page)
        bank_ = -1;                                   // (the pencil starts on its list)
        track_ = track;
        mode_ = kTrack;
        track_page_ = track_pages() == 3 ? 2 : 3;     // INSTRU (a voice: its groups' map)
        instru_cursor_ = instru_index(0);
    }
    void choose(int i) {
        if (i >= choices(track_)) return;
        if (is_voice(track_)) { record_voice(); return; }   // pad 1: record it, now
        groove_.pick_instrument(track_, i);
        show_text(choice_name(track_, i));
        if (song_clock_.running()) return;
        if (preview_.active) end_preview();   // hear it
        groove_.hit(track_, selected_[track_], 75);
        if (track_ == kDrums) return;
        preview_ = {true, track_, selected_[track_], now_ + kPreviewMs};
    }
    bool track_key(int key) {
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) {   // held: that step's settings
            if (!func_) hold_step(key);
            return true;
        }
        if (key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT) {   // the recorded sounds: the second page, as the songs'
            if (pencil_pages() && track_ == kVoice3) {      // (the LOOPER: three, one beside the other)
                if (key == ENAGA_KEY_SELECT_RIGHT) pencil_page_ = pencil_page_ < 2 ? pencil_page_ + 1 : 2; else pencil_page_ = pencil_page_ ? pencil_page_ - 1 : 0;
            } else if (pencil_pages() && track_ == kDrums && !simple()) { if (kit_open()) kit_close(); drum_page_turn(key == ENAGA_KEY_SELECT_RIGHT ? 1 : -1); }
            else if (pencil_pages()) pencil_page_ = pencil_page_ == 1 ? 0 : 1;
            return true;
        }
        if (kit_open()) return kit_key(key);
        if (pencil_sound()) return pencil_sound_key(key);
        if (pencil_two()) return pencil_two_key(key);
        if (pencil_tape()) {
            if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) selected_[kVoice3] = (selected_[kVoice3] + (key == ENAGA_KEY_DOWN ? 1 : kRows - 1)) % kRows;
            return key != ENAGA_KEY_PUSH_VALUE;
        }
        if (track_page_ == 3) return voice_page_key(key);   // a voice: its sound
        return instru_key(key);
    }
    // The base screen's knobs: the track's VOLUME (0 silent to 10, 8 as made), PAN (G 5 to D 5), GRAVE and AIGU
    // (-12 to 12): recorded on the song's steps while REC plays (held on, as the global effects), else the setting,
    // its movements gone.
    static constexpr const char *kMixNames[kMixCount] = {"VOLUME", "PAN", "GRAVE", "AIGU"};
    void mix_turn(int which, int delta) {
        if (kMixMax[which] - kMixMin[which] > 20 && step_held_ < 0) delta *= accel(kMixMax[which] - kMixMin[which]);   // wide ranges: faster turned fast
        if (track_ == kDrums && one_drum()) {      // a drum pad held: that drum's own mix
            static const int kDrumMix[kMixCount] = {kDrumGain, kDrumPan, kDrumLow, kDrumHigh};
            static const char *const kSeul[kMixCount] = {"VOL SEUL", "PAN SEUL", "GRV SEUL", "AIG SEUL"};
            turn(kDrumMix[which], delta, kSeul[which], which != kMixVolume);
            return;
        }
        const int t = track_, lane = mix_lane(t, which), step = groove_.rec_lane(t, lane);
        if (step_held_ >= 0 && which == kMixVolume) {   // a STEP held, VOL: how loud its note is (its FORCE)
            if (scope()) { scope_turn(kVelocity, delta * accel(kParamMax[kVelocity])); return; }   // (LIGNE, MESURE: every note there)
            turn(kVelocity, delta, "FORCE", false);
            say_step(kVelocity);
            return;
        }
        if (step_held_ >= 0) {                     // a STEP held: on that step of the song (16 steps a bar only)
            step_turned_ = true;
            if (groove_.stretch(t, selected_[t], id_bar(step_held_)) != kSteps) { show_text("PAS: VA AU CRAYON"); return; }
            const int m = groove_.mix_movement(t, which, held_lane(t, lane));
            int v = (m != kNoMovement ? m : groove_.mix(t, which)) + delta;
            v = v < kMixMin[which] ? kMixMin[which] : v > kMixMax[which] ? kMixMax[which] : v;
            groove_.record_mix(t, which, held_lane(t, lane), v);
            show_value(which == kMixVolume ? "VOLUME PISTE" : kMixNames[which], v, which != kMixVolume);
            return;
        }
        if (recording_ && song_clock_.running() && step >= 0) {
            if (mix_touch_[which].track != t) end_mix(which);
            Touch &was = mix_touch_[which];
            int v = (was.active ? was.value : or_set(groove_.mix_movement(t, which, step), groove_.mix(t, which))) + delta;   // the hand first
            v = v < kMixMin[which] ? kMixMin[which] : v > kMixMax[which] ? kMixMax[which] : v;
            groove_.record_mix(t, which, step, v);
            if (was.active) was.back.notch([&](int) { return step; });
            mix_touch_[which] = {true, t, 0, v, step, kSteps, step, false, false, now_, was.active ? was.back : Back()};
            mix_turn_value(t, which, v);   // VALUE: the number by the name (simon), shown at the bottom for the others
            return;
        }
        const bool moved = groove_.mix_moving(t, which);
        groove_.set_mix(t, which, groove_.mix(t, which) + delta);
        if (moved) groove_.clear_mix_movements(t, which);
        if (moved) show_text("$  EFFACEE");
        else mix_turn_value(t, which, groove_.mix(t, which));
    }
    void mix_turn_value(int, int which, int v) {
        if (which == kMixVolume) volume_until_ = now_ + 1500, volume_track_ = track_;   // (its number, by the bar at the top)
        if (which != kMixVolume) show_value(which == kMixVolume ? "VOLUME PISTE" : kMixNames[which], v, which != kMixVolume);
    }
    void reset_mix(int which) {
        if (track_ == kDrums && one_drum()) {      // a drum pad held: that drum's own, as made
            static const int kDrumMix[kMixCount] = {kDrumGain, kDrumPan, kDrumLow, kDrumHigh};
            reset_param(kDrumMix[which]);
            show_text("PAR DEFAUT");
            return;
        }
        groove_.set_mix(track_, which, which == kMixVolume ? kTrackVolumeStart : 0);
        groove_.clear_mix_movements(track_, which);
        show_value(which == kMixVolume ? "VOLUME PISTE" : kMixNames[which], groove_.mix(track_, which), which != kMixVolume);
    }

    // ---- The knobs' shortcuts (macros), and the settings in groups of 4 ----
    // A track's settings, numbered: 0-7 its 8 effects (as F8 EFFETS: HAUTEUR ECHO DUREE FILTRE, FORCE REVERB and its
    // own two), 8-11 SON, 12-15 SON's 4 below (COMPRESSE...), 16-19 VOLUME, PAN, GRAVE, AIGU. The song's (the house
    // screen): 0-3 the creative effects, 4-7 the mastering, 8-11 TEMPO, SWING, VOLUME, ECHO, 12-13 GAMME, NOTE, 14-15
    // free. The knobs turn their 4 (start_knob; the house: kSongDirect); A-D pushed shows a group of 4 that the
    // knobs turn until another key: on a track, by theme (see bank_target).
    // The whole song (FX): 0 to kMasterAll - 1 its settings (Master: FILTRE ... AIGU, ARPEGE, DUREE, VOYELLE...),
    // then TEMPO, SWING, the echo's time. Its knobs: kSongDirect; its
    // groups by theme too.
    static constexpr int kSongTempo = kMasterAll, kSongSwing = kMasterAll + 1, kSongEcho = kMasterAll + 2;
    static constexpr int kSongDirect[4] = {kMasterFilter, kMasterDub, kMasterStutter, kMasterCombNote};   // GLOBAL's A-D off the groups, ready as a track's: FILTRE, DUB, PEIGNE and its note (simon)
    static constexpr int8_t kSongGroups[4][4] = {{kMasterFilter, kMasterLimit, kMasterStutter, kMasterCombNote},   // COULEUR: the DJ FILTRE, SATURATION, PEIGNE and its note (simon, 25 Dec: by subject)
                                                 {kMasterDub, kSongEcho, kMasterVerbSize, kMasterVerbTone},    // ESPACE: DUB (its own tape echo), TPS DELAI (the tracks' DELAI); the reverb
                                                 {kMasterScale, kMasterKey, kMasterTranspose, kMasterLength},  // NOTES: GAMME NOTE, HAUTEUR DUREE as everywhere
                                                 {kSongTempo, kSongSwing, kMasterCrush, kMasterComp}};         // RYTHME: the time, TRITURE (in time), COMPRESS
    static constexpr const char *kSongNames[kMasterAll + 3] = {
        "FILTRE", "TRITURE", "PEIGNE", "DUB", "GAMME", "NOTE", "COMPRESS", "SATURATION", "GRAVE", "AIGU", "-",
        "DUREE", "VOYELLE", "HAUTEUR", "RADIO", "VINYLE", "NOTE PEIGNE", "REV TAILLE", "REV TON", "-", "TEMPO", "SWING", "TPS DELAI"};
    static bool song_signed(int t) { return t == kMasterFilter || t == kMasterCrush || t == kMasterLow || t == kMasterHigh || t == kMasterTranspose || t == kMasterLength || t == kSongSwing; }
    int song_value(int t) const {
        return t < kMasterAll ? master_now(t) : t == kSongTempo ? tempo_ : t == kSongSwing ? groove_.swing() - kSwingStraight : groove_.echo_time();
    }
    void song_turn(int t, int delta) {
        if (t < kMasterAll) master_turn(t, delta);
        else if (t == kSongTempo) set_tempo(tempo_ + delta * tempo_fast());
        else if (t == kSongSwing) groove_.set_swing(groove_.swing() + delta);
        else {
            const int v = Groove::echo_knob(groove_.echo_time()) + delta * (exact_turn_ ? 1 : accel(127));
            groove_.set_echo_time(v > 127 ? 127 : v);
        }
        if (t == kMasterScale || t == kMasterKey) { show_text(t == kMasterScale ? kScaleNames[song_value(t)] : kPitchNames[song_value(t)]); return; }
        if (t == kMasterDub) {                         // DUB: its time, the nearest beat's name (each turn wakes it)
            char text[22] = "DUB: ";
            dub_text(text + 5, song_value(t));
            show_text(text);
            return;
        }
        if (t == kMasterCombNote) {                    // NOTE PEIGNE: the note it rings on, by name
            char text[22] = "NOTE PEIGNE: ";
            note_name(comb_note(), text + 13);
            show_text(text);
            return;
        }
        if (t == kSongSwing) {                         // SWING (swing.hpp): which of the two, and how much
            const int v = song_value(t);
            if (v == 0) show_text("SWING: DROIT");
            else show_value(v < 0 ? "SWING LARGE" : "SWING SERRE", v < 0 ? -v : v, false);
            return;
        }
        if (t == kSongEcho) {                          // TPS DELAI: named as DUB's (simon)
            char text[22] = "TPS DELAI: ";
            echo_text(text + 11, song_value(t));
            show_text(text);
            return;
        }
        if (t == kMasterLength) { show_length(kSongNames[t], song_value(t)); return; }
        show_value(kSongNames[t], song_value(t), song_signed(t));
    }
    // The note NOTE PEIGNE rings on (MIDI): the song's NOTE plus its GAMME's degree.
    int comb_note() const { return 48 + song_value(kMasterKey) + groove_.comb_degree(); }
    void song_clear(int t, bool reset) {
        if (t < kMasterAll) {
            const bool piano = reset && t == kMasterScale && piano_here();
            groove_.clear_master_movements(t);
            if (piano) { groove_.set_master(t, kScalePerso), groove_.perso_back(); return; }   // (simon: PERSO stays on screen, its pads go back)
            // GAMME and NOTE: back as the song was loaded (simon: the key mustn't get lost).
            if (reset) groove_.set_master(t, t == kMasterScale ? loaded_scale_
                                             : t == kMasterKey ? loaded_key_ : master_start(t));
        } else if (reset) {
            if (t == kSongTempo) set_tempo(loaded_tempo_);   // the tempo too, as loaded
            else if (t == kSongSwing) groove_.set_swing(kSwingStraight);
            else groove_.set_echo_time(kEchoTimeStart);
        }
    }
    // GLOBAL's line (UP / DOWN, simon): a track, and A-D, VALUE and REC are that track's as on its own screen; the last, the song's.
    static constexpr int kSongLine = kTrackCount;
    int line_ = kSongLine;
    uint32_t line_until_ = 0;                  // just chosen, or its knobs turned: its 4 by name (draw_autos)
    bool on_line() const { return mode_ == kOverview && line_ != kSongLine; }
    bool song_owner() const { return mode_ == kOverview && line_ == kSongLine; }
    void choose_line(int by) {
        line_ = (line_ + by + kTrackCount + 1) % (kTrackCount + 1);
        if (on_line()) track_ = kTrackOrder[line_], drum_one_ = -1;   // (the pads play it too)
        amplitude_last_ = false;
        for (int8_t &m : auto_seen_) m = 0;
        for (int8_t &m : auto_next_) m = 0;
        auto_look_ = auto_part_ = 0;
        four_ = -1, piano_pad_ = -1;                    // (CLR: a knob of this line, turned since)
        show_until_ = base_until_ = 0;
        line_until_ = now_ + 2500;
    }
    // F7: the whole song's settings, wherever the knobs are on one track's (simon, 26 Dec: one key, always the same). A track chosen: back to
    // GLOBAL, the screen stays; true. Already there: false, F7 opens or closes its screen. (AUTOMATIONS, F7 held: a line there is only looked at.)
    bool to_global() {
        if (on_chain()) {
            if (chain_view_ == kChainGrid && song_plays() && song_owner_now() != int(chain::kGlobal)) { song_track_ = song_last_ = -1; return true; }
            if (chain_view_ == kChainAutos && !song_lines_ && !notes_tab_ && lane_track_ >= 0) { lane_track_ = -1, chain_turned_ = 0; return true; }
            return false;
        }
        if (autos_shown() || !on_line()) return false;
        choose_line(kSongLine - line_);
        return true;
    }
    bool has_tones() const { return tone_slot(track_) >= 0; }
    // The pencil's INSTRU page on an instrument (TRK 2-4): a knob touched opens the synthesis groups there (no note held: the song
    // goes on, nothing sounds); the arrows bring the instrument list back.
    // The base screen's three menus (TRK touched again: MIDI, SYNTHESE, PISTE), kept from track to track (simon).
    static constexpr int kMenuPiste = 0, kMenuSynth = 1, kMenuMidi = 2;
    bool menu_synth() const { return menu_ == kMenuSynth && bank_ >= 0 && mode_ == kPlaying; }
    bool menu_midi() const { return menu_ == kMenuMidi && bank_ >= 0 && mode_ == kPlaying; }
    bool pencil_synth() const { return mode_ == kTrack && track_page_ == 2 && melodic_slot(track_) >= 0; }
    bool macros_here() const { return mode_ == kPlaying || mode_ == kOverview || mode_ == kChoosePad || pencil_synth(); }
    // A STEP held (on the base screen): its own four, FORCE DUREE ROULE FORME (voices: FORCE DUREE DEBUT FIN), as a group.
    static constexpr int kStepBank = 4, kBaseBank = 5;   // (VALUE pushed: the track's MIX, VOLUME PAN GRAVE AIGU; GLOBAL: its base)
    static constexpr int kSynthT = 26;            // a drum pad held: that drum's TIMBRE BRUIT VARIATION DISTO (26-29)
    static constexpr int kStripT = 42;            // PISTE of TRK 2-4: Groove's strip settings, 42 + k
    static constexpr int kFlangeT = 53;           // a drum's FLANGER, TEMPS FLANG (the drum chosen)
    static constexpr int kSynthT2 = 55;           // a drum pad held: its CLIC and TENSION (55-56: synth 4-5)
    // A drum's own synthesis setting (0-5) from a target; -1 for others.
    static int drum_k(int t) { return t >= 26 && t < 30 ? t - 26 : t >= kSynthT2 && t < kSynthT2 + 2 ? t - kSynthT2 + 4 : -1; }
    static constexpr int kDuckT = 57, kChopT = 58;   // PISTE C: POMPE (was BAISSE), HACHE (every track)
    static constexpr int kCrunchT = 59, kVibDelayT = 60, kBassWidthT = 61, kFilterEnvT = 62;   // 59: CRUNCH (PISTE D4) 60: RETARD VIB (pad), 61: LARGEUR ONDE (bass), 62: ENVELOPPE (the filter's)
    static constexpr int kAutoPanT = 66, kFreqT = 67, kBendT = 68, kMidiOutT = 69, kMidiInT = 70;
    static constexpr int kTremT = 71, kTremRateT = 72, kUnisonT = 73, kUnisonGapT = 74, kRobotVoiceT = 75;   // the voices' SYNTHESE (strip lanes)   // 69-70: CANAL OUT / IN (MIDI D)   // 68: PITCH (MIDI A D, a pitch bend that springs back)  // PISTE C4 AUTOPAN; A1 FREQUENCE (the drums' and voices' filter: TRK 2-4 keep FILTRE, 3)
    static constexpr int kClockOutT = 76, kClockInT = 77;   // MIDI D3-D4: HORLOGE OUT / IN, ms, + early (the unit's, the same on every track and song: Lead)
    static constexpr int kVaryT = 78;             // MIDI B, VARIATION MIDI: FANTOMES TROUS HASARD HUMAIN (78-81)
    static constexpr int kRingT = 82;              // a drum's ANNEAU, NOTE ANNEAU (82-83, the drum chosen)
    static constexpr int kSwingT = 84;             // the drums' SWING over the song's (MIDI A D)
    static constexpr int kBodyT = 85;              // a drum's FORME, TENUE (85-86, SYNTHESE)
    static bool body_target(int t) { return t == kBodyT || t == kBodyT + 1; }
#include "tape.inc"
#include "kit.inc"
    static bool vary_target(int t) { return t >= kVaryT && t < kVaryT + 4; }
    static bool clock_target(int t) { return t == kClockOutT || t == kClockInT; }
    static bool mod2_target(int t) { return t >= kModT2 && t < kModT2 + 3; }
    // The drums with nothing held (simon: a STEP held, that step; a pad held, that sound; nothing, the whole track): SYNTHESE's settings
    // move the kit's own over every drum's (Groove::kKit). -1: any other setting, or one drum's.
    int kit_k(int t) const {
        if (song_owner() || track_ != kDrums || one_drum() || step_held_ >= 0) return -1;
        return drum_k(t) >= 0 ? Groove::kKit + drum_k(t) : t >= kFlangeT && t < kFlangeT + 2 ? Groove::kKitFlange + (t - kFlangeT)
             : t >= kRingT && t < kRingT + 2 ? Groove::kKitRing + (t - kRingT) : vary_target(t) ? Groove::kGhost + (t - kVaryT)
             : t == kSwingT ? int(Groove::kKitSwing) : body_target(t) ? Groove::kKitBody + (t - kBodyT) : -1;
    }
    // One drum's own strip setting (FLANGER, ANNEAU, VARIATION, SWING); and as far as the kit's goes, one way or two.
    static int drum_strip(int t, int row) {
        return cut_target(t) ? Groove::kDrumCut + (t - kCutT) + row * 2 : body_target(t) ? Groove::kDrumBody + (t - kBodyT) + row * 2 : t == kSwingT ? Groove::kDrumSwing + row : t >= kRingT ? Groove::kDrumRing + (t - kRingT) + row * 2
             : vary_target(t) ? Groove::kDrumVary + (t - kVaryT) + row * 4 : Groove::kDrumFlange + (t - kFlangeT) + row * 2;
    }
    static constexpr int kit_far(int k) { return k == Groove::kKitNote ? Groove::kKitNotes : k == Groove::kKitSwing ? 64 : kSoundMax; }
    // -127 to 127 (Groove::strip_far): HACHE, and what works another way on the left.
    bool far_target(int t) const {
        return !song_owner() && t >= kStripT && !mod2_target(t) && !clock_target(t) && Groove::strip_far(Groove::strip_lane(track_, strip_k(t)));
    }
    static constexpr bool kit_two_way(int k) { return k >= Groove::kKit; }
    // The voices the same (simon): a pad held, what only its sound reads as it starts (Groove::PadOwn). -1: the whole track's.
    int pad_kind(int t) const {
        if (song_owner() || !is_voice(track_) || t < 0) return -1;
        if (t == 8) return Groove::kPadAttack;
        if (t == 9) return Groove::kPadRelease;
        if (t == kStripT + Groove::kVoiceFrom) return Groove::kPadFrom;
        if (track_ == kVoice2) return t == kBassWidthT ? Groove::kPadVary : t == 6 ? Groove::kPadGrain : t == 10 ? Groove::kPadSize : t == 7 ? Groove::kPadCloud : t == 11 ? int(Groove::kPadTune) : -1;
        if (t == kRobotVoiceT) return Groove::kPadVoice;
        if (track_ == kVoice) return t == kBassWidthT ? Groove::kPadVary : t == 7 ? Groove::kPadRobot : t == 6 ? Groove::kPadStutter : t == kUnisonT ? int(Groove::kPadSlow) : -1;
        return t == 10 ? Groove::kPadVary : t == 6 ? Groove::kPadRobot : t == 7 ? Groove::kPadStutter : t == 11 ? int(Groove::kPadSlow) : -1;
    }
    int pad_strip(int t) const {                       // the pad held's own lane, else -1
        const int kind = simple() ? -1 : pad_kind(t), row = kind < 0 || step_held_ >= 0 ? -1 : pad_held_row();   // (MODE SIMPLE: a knob is the whole track's, as for its drums)
        return row < 0 ? -1 : Groove::kPadOwn + row * 8 + kind;
    }
    int strip_k(int t) const { const int k = kit_k(t); return k >= 0 ? k : strip_own(t); }
    int strip_own(int t) const {
        if (t == kBassWidthT) return Groove::kBassWidth;
        if (t == kFilterEnvT) return Groove::kFilterEnv;
        if (t == kVibDelayT) return Groove::kVibDelay;
        if (t == kCrunchT) return Groove::kCrunch;
        if (t == kDuckT) return Groove::kDuck;
        if (t == kChopT) return Groove::kHache;
        if (t == kAutoPanT) return Groove::kAutoPan;
        if (t == kFreqT) return Groove::kFreq;
        if (t == kBendT) return Groove::kBend;
        if (t == kMidiOutT) return Groove::kMidiOut;
        if (t == kMidiInT) return Groove::kMidiIn;
        if (t >= kTremT && t <= kRobotVoiceT) return Groove::kTremolo + (t - kTremT);
        if (vary_target(t) && track_ != kDrums) return Groove::kGhost + (t - kVaryT);
        return t >= kFlangeT ? drum_strip(t, selected_[kDrums]) : t - kStripT;
    }
    static constexpr int kModT = 30;              // a note held on TRK 2-4: the engine's new settings, 30 + k (k 4-11; 8-11 are SON's four)
    static constexpr int kModT2 = 63;             // and its last three (SYNTHESE D1-D3: piano MARTEAU CORPS TENUE, pad SOUFFLE VOYELLE EVOLUTION): k 12-14
    static constexpr int kEchoTime = 25;          // a track's group B: the echo's time (the song's, as on GLOBAL)
    // A note held on an instrument (TRK 2-4): its four are the instrument's SON (how its sound is made).
    int shown_bank() const { return step_held_ >= 0 && mode_ == kPlaying && !simple() ? kStepBank : bank_; }
    // The note editor (a STEP held): page NOTE (HAUTEUR DUREE FORCE, as MIDI A), B pushed: the drums' ROULEMENT, the
    // voices' DEBUT FIN (simon). The note of the line chosen only, never the chord's others.
    bool bank_shown() const { return macros_here() && shown_bank() >= 0; }
    // The root's A-D: as made, or what FUNC + A-D pushed assigned (a copy of the setting just turned; one for each slot).
    int macro_target(int k) const {
        return knob_of(assign_owner(), k);
    }
    // The 4 settings a track's A-D start with (simon: played at once, no menu; FUNC + A-D puts another): the same part on
    // every track. A the filter (or BRILLANT), B what moves, C the note's shape, D the sound's star. Each heard on its sound (measured);
    // they follow the instrument, and change nothing until turned.
    int start_knob(int t, int k) const {
        if (t == kTrackCount) return kSongDirect[k];   // GLOBAL's
        const int kind = groove_.kind(t), i = groove_.instrument(t);
        if (k == 2 && kind == kVoice3 && tape_on()) return kTapeKeepT;   // K7: GARDE
        if (k == 0 && kind == kPiano && !groove_.chip(t)) return 8;                                    // the pianos: BRILLANT, more than a filter on what has few highs (simon)
        if (kind == kBass && i == 1 && !groove_.chip(t) && (k == 0 || k == 2)) return kModT + (k ? 11 : 4);   // ACIDE: its own filter, COUPURE and RESONANCE (simon)
        if (k == 0) return kind == kBass || kind == kPiano || kind == kPad ? 3 : int(kFreqT);                    // FILTRE
        if (kind == kBass && k == 2) return kStripT + 4;   // every bass: the low pass's RESO beside its FILTRE (simon)
        if (groove_.chip(t)) { static const int8_t kC[3] = {kModT + 9, 9, kModT + 4}; return kind == kPad && k == 2 ? 8 : kC[k - 1]; }   // ARP CONSOLE, RELACHE (NAPPE: ATTAQUE), FORME
        static const int8_t kBassD[] = {40, 40, 40, 40, 10, 40};                                                 // DISTO OSC (CONTREBAS: ARCHET)
        static const int8_t kPianoD[] = {kModT2 + 1, 39, kModT2, 39, 39, 39, kModT2};                            // CORPS, INHARMONIE (METAL: xylophone to gong), MARTEAU (CYMBALUM; GUITARE: to the bow)
        static const int8_t kPadC[] = {8, 8, 8, 9, 8, 9, 9, 9, 9, 8};                                                  // ATTAQUE (RELACHE where it says little)
        static const int8_t kPadD[] = {39, 39, 39, 39, kModT2 + 1, 39, 39, 39, 39, 39};                                  // DURETE (CHOEUR: VOYELLE)
        static_assert(sizeof kBassD == kBassModelCount - 1 && sizeof kPianoD == kPianoModelCount - 1 && sizeof kPadC == kPadModelCount - 1 && sizeof kPadD == kPadModelCount - 1);
        switch (kind) {
        case kDrums: return k == 1 ? int(kFlangeT) : k == 2 ? (i == kKitPercussion || i == kKitNature ? int(kSynthT) : kSynthT2 + 1) : 6;        // FLANGER, TENSION (PERCUS, NATURE: TIMBRE SON), CRUNCH SON
        case kBass: return k == 1 ? 7 : kBassD[i];                                                               // WAH
        case kPiano: return k == 1 ? 6 : k == 2 ? 38 : kPianoD[i];                                               // TREMOLO, DECLIN
        case kPad: return k == 1 ? 6 : k == 2 ? kPadC[i] : kPadD[i];                                             // VAGUE
        default: return k == 1 ? (kind == kVoice2 ? 6 : kStripT + Groove::kBassVibrato) : k == 2 ? 8 : voice_star<Groove>(kind);   // VIBRATO (KEY: GRAIN SON), ATTAQUE, SCRATCH
        }
    }
    // The voices' D: SCRATCH, once the engine has it (claude/scratch); until then BEGAIE, KEY: NUAGE SON.
    template <class G> static constexpr int voice_star(int kind) {
        if constexpr (requires { G::kScratch; }) return kStripT + G::kScratch;
        else return kind == kVoice ? 6 : 7;
    }
    // What a track's knob moves: the one put there (FUNC + A-D), else its start; that one put on another knob, this one
    // takes that knob's start in return (never twice the same setting). -1: free.
    int knob_of(int t, int k) const {
        const int8_t *slots = assigned_.target[t];
        if (slots[k] != 0) return tape_target(t, slots[k] - (slots[k] > 0 ? 1 : 0));
        int d = start_knob(t, k);
        for (int turn = 0; turn < 3; turn++)
            for (int j = 0; j < 4; j++) if (slots[j] == d + 1) { d = start_knob(t, j); break; }
        return tape_target(t, d);
    }
    // The knobs put by hand, in the song's folder. A song kept before this file: its STEP + A-D offsets said nothing any
    // more (what they moved was not kept), so those knobs stay free rather than move a setting nobody chose.
    void load_assigned() {
        assigned_ = {};
        Assigned read;
        if (load_bytes(kAssignFile, &read, sizeof read) && read.magic == Assigned{}.magic) assigned_ = read;
        else if (groove_.knobs_any()) {
            const int8_t *n = groove_.knob_memory();
            for (uint32_t i = 0; i < Groove::knob_bytes(); i++)
                if (n[i]) assigned_.target[i / (4 * kMaxSteps) % kTrackCount][i / kMaxSteps % 4] = -1;
        }
        kept_assigned_ = assigned_;
    }
    // An instrument loaded: a knob put by hand stays on its setting, by its name (its number is another engine's); one
    // this instrument doesn't have: the knob's start.
    struct Named { char name[4][16]; };
    void name_assigned(Named &was) {
        for (int k = 0; k < 4; k++) {
            const int a = assigned_.target[track_][k] - 1;
            const char *n = a >= 0 ? target_name(a) : "";
            int i = 0;
            for (; n[i] && i < 15; i++) was.name[k][i] = n[i];
            was.name[k][i] = 0;
        }
    }
    static const char *one_name(const char *n) { return same_text(n, "COUPURE") ? "BRILLANT" : n; }   // (the bass's filter: the same knob, its name true)
    void rename_assigned(const Named &was) {
        const int mode = mode_, menu = menu_, bank = bank_;
        for (int k = 0; k < 4; k++) {
            if (!was.name[k][0]) continue;
            int found = -1;
            for (int at = 0; at < 48 && found < 0; at++) {   // (the three menus' settings)
                mode_ = kPlaying, menu_ = at / 16, bank_ = at / 4 % 4;
                const int t = bank_target(bank_, at % 4);
                bank_ = -1;
                if (t >= 0 && same_text(one_name(target_name(t)), one_name(was.name[k]))) found = t;
            }
            assigned_.target[track_][k] = int8_t(found + 1);
        }
        mode_ = decltype(mode_)(mode), menu_ = menu, bank_ = bank;
    }
    int assign_owner() const { return song_owner() ? kTrackCount : track_; }
    void assign_knob(int k) {
        if (step_held_ >= 0 || last_target_ < 0 || last_owner_ != assign_owner()) { show_text("TOURNE UN REGLAGE"); return; }
        int8_t *slots = assigned_.target[last_owner_];
        for (int j = 0; j < 4; j++) if (slots[j] == last_target_ + 1) slots[j] = 0;   // one place for it
        slots[k] = int8_t(last_target_ + 1);
        assigned_.one[last_owner_][k] = 0;
        char text[22] = "ASSIGNE A ";
        text[10] = char('A' + k), text[11] = 0;
        show_text(text);
        assigned_key_ = k, assigned_target_ = last_target_, assigned_until_ = now_ + 2000;   // (over a menu too: drawn last)
    }
    int assigned_key_ = 0, assigned_target_ = -1;
    uint32_t assigned_until_ = 0;
    // A group A-D open: how it is left, on the 7 lines free at the bottom (simon). The help band says it itself: nothing then.
    void draw_way_out(enaga::Canvas &canvas) {
        if (!thin_ || mode_ == kTrack || !bank_shown() || shown_bank() == kStepBank) return;
        const char *const to = tr(song_owner() ? "GLOBAL" : "SEQUENCE");
        const int x = 64 - (18 + 6 * text_length(to)) / 2;
        canvas.rect(x - 3, 120, 128 - 2 * (x - 3), 8, 0);   // (GLOBAL has a pattern there)
        put_text(canvas, x, 121, "OK", 15), put_text(canvas, x + 12, 121, ":", 9), put_text(canvas, x + 18, 121, to, 9);
    }
    // FUNC + A-D done: a box over everything, what went where (simon: a menu shown hid the line at the bottom).
    void draw_assigned(enaga::Canvas &canvas) {
        if (now_ >= assigned_until_ || assigned_target_ < 0) return;
        canvas.rect(4, 44, 120, 34, 15);
        canvas.rect(5, 45, 118, 32, 0);
        char head[22];
        const char *w = tr("ASSIGNE SUR");
        int n = 0;
        while (w[n] && n < 18) head[n] = w[n], n++;
        head[n++] = ' ', head[n++] = char('A' + assigned_key_), head[n] = 0;
        say_mid(canvas, 64, 49, head, 11);
        say_mid(canvas, 64, 62, target_name(assigned_target_), 15);
    }   // track: A-D its 4 (start_knob, FUNC + A-D), VALUE the volume (FORCE: a STEP held)
    // The group's 4 (-1: none there).
    int bank_target(int bank, int k) const {
        if (bank == kBaseBank) return song_owner() ? -1 : 16 + k;   // VALUE pushed: the track's MIX, everywhere (simon)
        if (song_owner()) return bank >= 0 && bank < 4 ? kSongGroups[bank][k] : -1;   // GLOBAL: the song's, whatever track was last
        if (bank == kStepBank) {   // the step editor: NOTE (HAUTEUR, DECALE: step_knob, the voices' DEBUT FIN), REPETE (a roll)
            const bool voice = is_voice(track_);
            if (step_page_ == 0) return k == 0 ? 0 : k >= 2 && voice ? 20 + k : -1;   // (the others' DUREE FORCE DECAL: step_knob)
            if (step_page_ == 1 && voice) return track_ == kVoice2 ? (k == 2 ? 5 : k == 3 ? 24 : -1) : track_ == kVoice3 && k == 1 ? 24 : -1;   // (KEY: FLOU, ENVERS; LOOPER: ENVERS; the rest: own_turn)
            if (step_page_ == 1 && !voice) { static const int8_t kRoll3[4] = {20, 21, 24, -1}; return kRoll3[k]; }
            return -1;
        }
        if (bank < 0 || bank > 3) return -1;
        // Three menus on every track, by what a setting touches (simon): MIDI (the notes, before any sound), SYNTHESE (the
        // instrument), PISTE (the track's sound). The same letter means the same thing on every track; nothing twice.
        // Targets: 0 HAUTEUR 1 DELAI 2 DUREE 3 FILTRE 4 FORCE 5 REVERB/FLOU 6 kFx1 7 kFx2, 8-11 SON, 12-15 COMPRESSE DISTO
        // ECRASE RADIO, 16-19 VOLUME PAN GRAVE AIGU, 20-24 the step's, 26-29 + 55-56 a drum's synthesis, 34-41 the engine's
        // (mod_name 0-7), 42 + k the strip (kStripT), 53-54 a drum's FLANGER, 57 POMPE 58 HACHE 59 CRUNCH, 66 AUTOPAN 67 FREQUENCE,
        // 60 RETARD VIB, 61 LARGEUR ONDE, 62 ENV FILTRE.
        const int kind = groove_.kind(track_);
        if (menu_midi()) {   // A NOTES (the track's knobs over its notes) B VARIATION MIDI (pad, piano: ARPEGE) C ECHO MIDI
            static const int8_t kMidi[kTrackCount][4][4] = {
                {{0, 2, 4, kSwingT}, {kVaryT, kVaryT + 1, kVaryT + 2, kVaryT + 3}, {42, 43, 44, -1}, {kMidiOutT, kMidiInT, kClockOutT, kClockInT}},     // drums
                {{0, 2, 4, kBendT}, {kVaryT, kVaryT + 1, kVaryT + 2, kVaryT + 3}, {42, 43, 44, -1}, {kMidiOutT, kMidiInT, kClockOutT, kClockInT}},     // bass
                {{0, 2, 4, kBendT}, {kVaryT, kVaryT + 1, 11, kVaryT + 3}, {42, 43, 44, -1}, {kMidiOutT, kMidiInT, kClockOutT, kClockInT}},     // SPLIT: HASARD (which slice a pad plays)
                {{0, 2, 4, kBendT}, {7, 11, 49, kVaryT + 3}, {42, 43, 44, -1}, {kMidiOutT, kMidiInT, kClockOutT, kClockInT}},      // pad: ARPEGE OCTAVE ARP RYTHME ARP
                {{0, 2, 4, kBendT}, {7, 11, 49, kVaryT + 3}, {42, 43, 44, -1}, {kMidiOutT, kMidiInT, kClockOutT, kClockInT}},      // piano
                {{0, 2, 4, kBendT}, {kVaryT, kVaryT + 1, kVaryT + 2, kVaryT + 3}, {42, 43, 44, -1}, {kMidiOutT, kMidiInT, kClockOutT, kClockInT}},     // KEY
                {{0, 2, 4, kBendT}, {kVaryT, kVaryT + 1, kVaryT + 2, kVaryT + 3}, {-1, -1, -1, -1}, {kMidiOutT, kMidiInT, kClockOutT, kClockInT}}};    // LOOPER: VARIATION its own; no MIDI echo (simon), so no C (no_group)
            return kMidi[kind][bank][k];
        }
        if ((pencil_synth() || menu_synth()) && groove_.chip(track_)) {   // 8 BITS (chip.hpp), in the same grid
            static const int8_t kChip[4][4] = {{kModT + 6, kModT2, kModT2 + 1, kStripT + Groove::kBassOctave},             // BITS RESONANCE SUB SALE OCTAVE +
                                               {kStripT + Groove::kBassVibrato, kModT + 9, kModT + 10, kModT + 11},           // VIBRATO ARP CONSOLE LOGIQUE RAPPORT
                                               {8, 9, 10, kModT2 + 2},                                                        // ATTAQUE RELACHE TENUE BALAYAGE
                                               {kModT + 4, kModT + 8, kModT + 5, kModT + 7}};                                    // FORME BLIP LARGEUR ECHANT
            return kChip[bank][k];
        }
        // SYNTHESE: A TIMBRE B MOUVEMENT C ENVELOPPE D ONDE. One grid for every instrument (simon): a setting several have is
        // always at the same place (SUB A3, OCTAVE + A4, VIBRATO B1, TREMOLO B3-B4, FORME D1, RESONANCE A2 beside BRILLANT, DETUNE D4, the voices' DEBUT
        // FIN A3-A4), an instrument's own ones take the free places; an effect's settings side by side.
        if (pencil_synth() || menu_synth()) {
            static const int8_t kSynth[kTrackCount][4][4] = {
                {{26, 27, 28, 3}, {kFlangeT, kFlangeT + 1, kRingT, kRingT + 1}, {55, 56, 7, kBodyT + 1}, {kBodyT, 29, 6, 10}},   // the drum chosen: TIMBRE SON DOSE BRUIT VARIATION FILTRE / FLANGER TEMPS ANNEAU NOTE / ATTAQUE CLIC TENSION ENVELOPPE TENUE / FORME DISTO SON CRUNCH SON ABIME
                {{34, 41, 35, 51}, {50, 8, 7, 11}, {37, 38, 10, 9}, {39, 40, kBassWidthT, 36}},           // bass: BRILLANT (COUPURE) RESONANCE SUB OCTAVE + / VIBRATO SYNC WAH BALAYE / ATTAQUE RELACHE CLAQUE (CONTREBAS: ARCHET) GLISSE / FORME DISTO OSC LARGEUR DETUNE
                {{7, kRobotVoiceT, 22, 23}, {50, kVibDelayT, kTremT, kTremRateT}, {8, 9, 49, 51}, {24, kBassWidthT, 6, kUnisonT}},   // SPLIT: ROBOT VOIX ROBOT DEBUT FIN / VIBRATO RETARD VIB TREMOLO RYTHME TREMOLO / ATTAQUE RELACHE SCRATCH CHUTE HAUTEUR / ENVERS VARIATION BEGAIE ACCELERE
                {{34, 37, 36, 41}, {38, kVibDelayT, 6, 10}, {8, 9, 40, 39}, {kModT2, kModT2 + 1, kModT2 + 2, 35}},   // pad: BRILLANT RESONANCE SUB OCTAVE + / VIBRATO RETARD VIB VAGUE RYTHME VAGUE / ATTAQUE RELACHE PARTIELS (VIOLONCEL: ARCHET) DURETE / SOUFFLE VOYELLE EVOLUTION DETUNE
                {{8, 39, 40, 41}, {50, 36, 6, 10}, {37, 9, 38, 34}, {kModT2, kModT2 + 1, kModT2 + 2, 35}},   // piano: BRILLANT INHARMONIE SUB OCTAVE + / VIBRATO TON TREMOLO RYTHME TREMOLO / ATTAQUE RELACHE DECLIN DURETE / MARTEAU CORPS TENUE DETUNE
                {{kUnisonT, kUnisonGapT, 22, 23}, {24, kBassWidthT, kTremT, kTremRateT}, {8, 9, 49, 51}, {6, 10, 7, 11}},   // KEY: UNISSON ECART DEBUT FIN / ENVERS VARIATION TREMOLO RYTHME TREMOLO / ATTAQUE RELACHE SCRATCH GLISSE / GRAIN TAILLE NUAGE HAUT NUAGE (the granular four together, simon 23 Dec)
                {{6, kRobotVoiceT, 22, 23}, {50, kVibDelayT, kTremT, kTremRateT}, {8, 9, 49, 51}, {24, 10, 7, 11}}};   // LOOPER: ROBOT VOIX ROBOT DEBUT FIN / VIBRATO RETARD VIB TREMOLO RYTHME TREMOLO / ATTAQUE RELACHE SCRATCH ARRET BANDE / ENVERS ENVELOPPE BEGAIE ACCELERE
            return tape_target(track_, kSynth[kind][bank][k]);
        }
        // PISTE (the mix is VALUE's, everywhere, simon)
        // The same on every track (simon): A FILTRE (TRK 2-4: their FILTRE; the others FREQUENCE, same place) B ESPACE
        // (> REVERB and > DELAI: sends to the song's, set in GLOBAL; the voices: their FLOU) C DYNAMIQUE (COMPRESSE, POMPE
        // under the kick, HACHE, AUTOPAN) D SALE, in the order the sound goes through them (CRUNCH ECRASE, the filter, DISTO LOFI).
        static const int8_t kPiste[4][4] = {{kFreqT, kFilterEnvT, 45, 46}, {5, 1, 52, 47}, {12, kDuckT, kChopT, kAutoPanT}, {kCrunchT, 14, 13, 48}};
        const int t = kPiste[bank][k];
        if (t == kFreqT && melodic_slot(track_) >= 0) return 3;
        if (t >= 12 && t < 16 && !has_tones()) return -1;
        return t;
    }
    static constexpr const char *kStepNames[5] = {"ROULEMENT", "DUREE ROUL", "DEBUT", "FIN", "PENTE ROUL"};
    static constexpr int kStepParams[5] = {kRoll, kShape, kStart, kEnd, kReverse};
    // The new settings by engine (0-7): bass, piano, pad (and strings, organ, winds, choir).
    static const char *mod_name(int kind, int i) {
        static const char *const kNames[3][11] = {
            {"BRILLANT", "SUB", "DETUNE", "ATTAQUE", "RELACHE", "FORME", "DISTO OSC", "RESONANCE", "-", "-", "-"},
            {"DURETE", "DETUNE", "TON", "ATTAQUE", "DECLIN", "INHARMONIE", "SUB", "OCTAVE +", "MARTEAU", "CORPS", "TENUE"},
            {"BRILLANT", "DETUNE", "SUB", "RESONANCE", "VIBRATO", "DURETE", "PARTIELS", "OCTAVE +", "SOUFFLE", "VOYELLE", "EVOLUTION"}};
        return kNames[kind == kBass ? 0 : kind == kPiano ? 1 : 2][i < 0 ? 0 : i > 10 ? 10 : i];
    }
    // An 8 BITS track's own knob names (chip.hpp), by synthesis slot; nullptr: not one of them.
    const char *chip_name(int t) const {
        if (song_owner() || !groove_.chip(track_)) return nullptr;
        static const char *const kNames[15] = {"ATTAQUE", "RELACHE", "TENUE", nullptr, "FORME", "LARGEUR", "BITS", "ECHANT",
                                               "BLIP", "ARP CONSOLE", "LOGIQUE", "RAPPORT", "RESONANCE", "SUB SALE", "BALAYAGE"};
        const int k = t >= 8 && t < 11 ? t - 8 : mod2_target(t) ? t - kModT2 + 12 : t >= kModT + 4 && t < kModT + 12 ? t - kModT : -1;
        return k < 0 ? nullptr : kNames[k];
    }
    bool melodic_here() const { return !song_owner() && melodic_slot(track_) >= 0; }   // (GLOBAL: the song's, never the last track's)
    // One step's synthesis movements, copied from another step (-1: cleared).
    void synth_copy(int t, int from, int to) {
        const int rows = t == kDrums ? kRows : 1, ks = t == kDrums ? Groove::kDrumSynth : melodic_slot(t) >= 0 ? Groove::kMelodicSynth : 0;
        for (int r = 0; r < rows; r++)
            for (int k = 0; k < ks; k++) {
                const int m = from < 0 ? kNoMovement : groove_.synth_movement(t, r, k, from);
                if (m == kNoMovement) groove_.clear_synth_movement(t, r, k, to);
                else groove_.record_synth(t, r, k, to, m);
            }
        for (int k = 0; k < Groove::strip_count(t); k++) {   // (PISTE of TRK 2-4, the drums' FLANGER, too)
            const int m = from < 0 ? kNoMovement : groove_.strip_movement(t, k, from);
            if (m == kNoMovement) groove_.clear_strip_movement(t, k, to);
            else groove_.record_strip(t, k, to, m);
        }
    }
    // A synthesis setting on the song's steps (as VOLUME and PAN): STEP held, that step; REC playing, where it plays; else the
    // setting itself (its movements gone). Track kDrums: the drum chosen.
    // Every knob goes from short, low and slow on the left to long, bright and fast on the right (simon, 23 Dec). These are
    // kept the other way round in the songs (the piano's TON, how much darker; the bass's BALAYE, how much shorter; 8 BITS'
    // ECHANT, how much is left out; the piano's TENUE, how damped; ECHO FORCE, how fast the echoes fade): turned over on the
    // way to the knob and the screen only, so a song made before sounds the same and nothing is converted.
    // The bass's BALAYE goes on past there, to the left of its middle (wah_sweep): the same turn, its other side as it is.
    bool turned_over(int track, int k) const {
        const int kind = groove_.kind(track);
        if (melodic_slot(track) < 0) return false;
        return groove_.wah_sweep(track, k) || (groove_.chip(track) ? k == 7 : kind == kPiano && (k == kSoundSettings + 2 || k == 14));
    }
    bool strip_over(int k) const { return (k == Groove::kEchoFall && track_ != kVoice3) || (k == Groove::kSplitSlow && track_ == kVoice); }   // (the LOOPER: VITESSE K7)
    // SPLIT's and the LOOPER's ACCELERE (simon, 25 Dec): slower to the left, faster to the right, as every knob; kept the other
    // way round, over 0 what was RALENTI.
    bool rush_target(int t) const { return !song_owner() && ((track_ == kVoice && t == kUnisonT) || (track_ == kVoice3 && t == 11)); }
    int synth_shown(int track, int k, int v) const { return turned_over(track, k) ? Groove::unfold(v) : v; }
    // A setting turned by delta: its value as kept.
    int synth_moved(int track, int k, int v, int delta) const {
        if (!turned_over(track, k)) return v + delta;
        const int to = Groove::unfold(v) + delta, least = groove_.wah_sweep(track, k) ? -kSoundMax : 0;
        return Groove::unfold(to < least ? least : to > kSoundMax ? kSoundMax : to);
    }
    void synth_turn(int track, int k, int delta, const char *name) {
        const int row = track == kDrums ? selected_[kDrums] : 0, lane = synth_lane(track, row, k), step = groove_.rec_lane(track, lane);
        const bool two = (track == kDrums && k == 1) || groove_.wah_sweep(track, k);
        if (step_held_ >= 0) {
            step_turned_ = true;
            if (groove_.stretch(track, selected_[track], id_bar(step_held_)) != kSteps) { show_text("PAS: 16 PAR MESURE"); return; }
            const int m = groove_.synth_movement(track, row, k, held_lane(track, lane));
            groove_.record_synth(track, row, k, held_lane(track, lane), synth_moved(track, k, m != kNoMovement ? m : groove_.synth_get(track, row, k), delta));
            show_value(name, synth_shown(track, k, groove_.synth_movement(track, row, k, held_lane(track, lane))), two);
            return;
        }
        if (recording_ && song_clock_.running() && step >= 0) {
            Lane &l = lane_touch(kLaneSynth, track, row, k, or_set(groove_.synth_movement(track, row, k, step), groove_.synth_get(track, row, k)), step);
            groove_.record_synth(track, row, k, step, synth_moved(track, k, l.value, delta));
            l.value = groove_.synth_movement(track, row, k, step);
            show_value(name, synth_shown(track, k, l.value), two);
            return;
        }
        const bool moved = groove_.synth_moving(track, row, k);
        groove_.set_synth(track, row, k, synth_moved(track, k, groove_.synth_get(track, row, k), delta));
        if (moved) groove_.clear_synth_movements(track, row, k), show_text("$  EFFACEE");
        else show_value(name, synth_shown(track, k, groove_.synth_get(track, row, k)), two);
    }
    // HORLOGE OUT / IN (simon: a button to turn until it sounds together): how early the clock goes out, how early EasyDAW
    // plays on the one it follows, for what the other machine takes to answer. Kept for the unit, never recorded.
    void clock_turn(int t, int ms) {
        int &kept = clock_ms_[t - kClockOutT];
        ms = ms < -Lead::kMostMs ? -Lead::kMostMs : ms > Lead::kMostMs ? Lead::kMostMs : ms;
        if (ms != kept) kept = ms, song_clock_.set_early(clock_ms_[0], clock_ms_[1]), keep_small(kSmallClock);
        char text[22];
        const char *name = tr(target_name(t));
        int i = 0;
        for (; name[i] && i < 12; i++) text[i] = name[i];
        text[i++] = ':', text[i++] = ' ';
        ms_text(text + i, ms);
        show_text(text);
    }
    static void ms_text(char *out, int ms) {   // "+12MS"
        const int n = ms < 0 ? -ms : ms;
        if (ms != 0) *out++ = ms > 0 ? '+' : '-';
        if (n > 9) *out++ = char('0' + n / 10);
        *out++ = char('0' + n % 10), *out++ = 'M', *out++ = 'S', *out = 0;
    }
    // A PISTE setting of TRK 2-4, as synth_turn: STEP held, that step; REC playing, where it plays; else the setting.
    void strip_turn(int k, int delta, const char *name) {
        if (track_ == kVoice3 && k == Groove::kTapeSpeed) { tape_speed_turn(delta, name); return; }
        if (k == Groove::kMidiOut || k == Groove::kMidiIn) {   // CANAL OUT / IN: OFF, 1-16, a notch each; a setting, never recorded
            const int was = groove_.strip_get(track_, k), c = was + (delta > 0 ? 1 : delta < 0 ? -1 : 0);
            if (k == Groove::kMidiOut && c != was) groove_.midi_all_off();   // (no note left on the old channel)
            groove_.set_strip(track_, k, c);
            const int v = groove_.strip_get(track_, k);
            if (v == 0) show_text(k == Groove::kMidiOut ? "CANAL OUT: OFF" : "CANAL IN: OFF");
            else show_value(name, v, false);
            return;
        }
        if (k == Groove::kHache) {                     // HACHE: OFF and 8 lengths each way, one notch each
            const int m = step_held_ >= 0 ? groove_.strip_movement(track_, k, held_lane(track_, strip_lane(track_, k))) : kNoMovement;
            const int was = m != kNoMovement ? m : groove_.master_playhead() >= 0 && recording_ ? groove_.strip_now(track_, k) : groove_.strip_get(track_, k);
            const int most = Groove::kChopChoices - 1, c = (was < 0 ? -1 : 1) * Groove::chop_choice(was) + (delta > 0 ? 1 : delta < 0 ? -1 : 0);
            strip_value_turn(k, Groove::chop_middle(c < -most ? -most : c > most ? most : c) - was, name);
            return;
        }
        if (track_ == kDrums && Groove::ring_note(k)) {   // NOTE ANNEAU: the GAMME's next note, one notch each
            const int m = step_held_ >= 0 ? groove_.strip_movement(track_, k, held_lane(track_, strip_lane(track_, k))) : kNoMovement;
            const int was = m != kNoMovement ? m : groove_.master_playhead() >= 0 && recording_ ? groove_.strip_now(track_, k) : groove_.strip_get(track_, k);
            const int dir = delta > 0 ? 1 : -1;
            int want = was;
            while (want + dir >= 0 && want + dir <= kSoundMax && groove_.ring_midi(want) == groove_.ring_midi(was)) want += dir;
            if (delta != 0) strip_value_turn(k, want - was, name);
            return;
        }
        if (k == Groove::kEchoRepeats || k == Groove::kEchoSteps) {   // a few choices: one notch each (simon), not the whole knob
            const int step = groove_.rec_lane(track_, strip_lane(track_, k));
            const int m = step_held_ >= 0 ? groove_.strip_movement(track_, k, held_lane(track_, strip_lane(track_, k))) : kNoMovement;
            const int was = m != kNoMovement ? m : step >= 0 && recording_ ? groove_.strip_now(track_, k) : groove_.strip_get(track_, k);
            const int dir = delta > 0 ? 1 : delta < 0 ? -1 : 0;
            int want;
            if (k == Groove::kEchoRepeats) {           // OFF, 1 to 8 FOIS (16 values each: the middle)
                const int c = (was <= 0 ? 0 : 1 + was * 8 / (kSoundMax + 1)) + dir;
                want = c <= 0 ? 0 : (c > 8 ? 8 : c) * 16 - 8;
            } else {                                   // 1/16 of a step to 1/2, then 1 to 16 PAS (8 values each)
                want = Groove::echo_middle(Groove::echo_choice(was) + dir);
            }
            strip_value_turn(k, want - was, name);
            return;
        }
        if (k != Groove::kLowCut) { strip_value_turn(k, strip_over(k) ? -delta : delta, name); return; }
        // TYPE FILTRE: 3 choices, one notch each, shown by name (each choice set at 0 64 127).
        const int step = groove_.rec_lane(track_, strip_lane(track_, k));
        auto now = [&]() {
            const int m = step_held_ >= 0 ? groove_.strip_movement(track_, k, held_lane(track_, strip_lane(track_, k))) : kNoMovement;
            return m != kNoMovement ? m : step >= 0 && recording_ ? groove_.strip_now(track_, k) : groove_.strip_get(track_, k);
        };
        const int was = now(), pick = filter_type(was) + (delta > 0 ? 1 : delta < 0 ? -1 : 0), want = pick <= 0 ? 0 : pick == 1 ? 64 : 127;
        strip_value_turn(k, want - was, name);
        const char *const kTypes[3] = {"TYPE: LP24 COUPE HAUT", "TYPE: BP12 BANDE", "TYPE: HP24 COUPE BAS"};
        if (!(shown_[0] == '$'))     // (AUTO EFFACEE stays)
            show_text(kTypes[filter_type(now())]);
    }
    // ECHO COMBIEN and ECHO TOUS LES (the MIDI echo) in words, not numbers (simon): how many times, how many steps apart.
    // As Groove::start_echo counts them. False for the other settings.
    static bool echo_words(char *out, int k, int v) {
        int n = 0;
        const char *unit;
        if (k == Groove::kEchoRepeats) {
            if (v <= 0) { out[0] = 'O', out[1] = 'F', out[2] = 'F', out[3] = 0; return true; }
            n = 1 + v * 8 / (kSoundMax + 1), unit = " FOIS";
        } else if (k == Groove::kEchoSteps) {
            n = Groove::echo_choice(v), unit = " PAS";
            if (n <= 0) {                              // (a part of a step, "1/16 P": the place is short)
                const int part = Groove::kEchoShort[-n];
                int i = 0;
                out[i++] = '1', out[i++] = '/';
                if (part >= 10) out[i++] = char('0' + part / 10);
                out[i++] = char('0' + part % 10), out[i++] = ' ', out[i++] = english() ? 'S' : 'P', out[i] = 0;
                return true;
            }
        } else if (k == Groove::kHache) {               // HACHE: OFF, then its lengths
            static const char *const kChops[Groove::kChopChoices] = {"OFF", "BLANCHE", "NOIRE", "NOIRE T", "CROCHE", "CROCHE T", "DOUBLE", "DOUBLE T", "1/32"}   /* T: a triplet */;
            const char *w = kChops[Groove::chop_choice(v)];
            int i = 0;
            for (; w[i]; i++) out[i] = w[i];
            out[i] = 0;
            return true;
        } else {
            return false;
        }
        int i = 0;
        if (n >= 10) out[i++] = char('0' + n / 10);
        out[i++] = char('0' + n % 10);
        if (n >= 10 && k == Groove::kEchoSteps && english()) unit = " ST";   // ("11 STEP" is a letter too long)
        for (; *unit; unit++) out[i++] = *unit;
        out[i] = 0;
        return true;
    }
    void strip_show(const char *name, int k, int v) {
        char words[16];
        const float *data = nullptr;
        uint32_t n = 0;
        if (track_ == kDrums && k >= Groove::kDrumCut && pad_sound(kDrums, (k - Groove::kDrumCut) / 2, &data, &n)) seconds(words, kDrums, 0, v, n);
        else if (k == Groove::kArpSpeed && arp_track()) {
            int i = 0;
            for (const char *n = Groove::strumming(v) ? "STRUM " : ""; *n; n++) words[i++] = *n;
            arp_text(words + i, v);
        }
        else if (track_ == kDrums && Groove::ring_note(k)) note_name(groove_.ring_midi(v), words);
        else if (track_ == kVoice3 && k == Groove::kTapeSpeed) tape_text(words, v);
        else if (k == Groove::kHache && v < 0) echo_words(words, k, v), name = "CONTRETPS";
        else if (!echo_words(words, k, v)) { show_value(name, strip_over(k) ? -v : v, k == Groove::kFilterEnv || k == Groove::kEchoFall || Groove::strip_far(Groove::strip_lane(track_, k)) || (k >= Groove::kKit && k < Groove::kDrumVary) || (k >= Groove::kDrumSwing && k < Groove::kDrumBody) || k >= Groove::kKitBody); return; }
        char text[22];
        int i = 0, room = 19 - text_length(words);      // (its name whole when the line's 21 letters allow it)
        if (room < 11) room = 11;
        for (; name[i] && i < room; i++) text[i] = name[i];
        text[i++] = ':', text[i++] = ' ';
        for (int j = 0; words[j] && i < 21; j++) text[i++] = words[j];
        text[i] = 0;
        show_text(text);
    }
    void strip_value_turn(int k, int delta, const char *name) {
        const int step = groove_.rec_lane(track_, strip_lane(track_, k));
        const bool hand = is_voice(track_) && k == Groove::kScratch;
        if (k == Groove::kBend) bend_track_ = track_, bend_at_ = now_;   // PITCH: let go, it springs back (bend_spring)
        // SCRATCH: from where the hand is (kept finer than the setting), as far as its speed says. (Let go: scratch_let_go.)
        const auto pull = [&](int from) {
            if (scratch_track_ != track_ || from != nearest(scratch_place_)) scratch_place_ = float(from);
            scratch_place_ = enaga::dsp::clamp(scratch_place_ + (delta < 0 ? -1.0f : 1.0f) * scratch_reach(pace_), -64.0f, 64.0f);
            scratch_track_ = track_, scratch_at_ = now_;
            return nearest(scratch_place_) - from;
        };
        if (step_held_ >= 0) {
            step_turned_ = true;
            const int m = groove_.strip_movement(track_, k, held_lane(track_, strip_lane(track_, k)));
            groove_.record_strip(track_, k, held_lane(track_, strip_lane(track_, k)), (m != kNoMovement ? m : groove_.strip_get(track_, k)) + delta);
            strip_show(name, k, groove_.strip_movement(track_, k, held_lane(track_, strip_lane(track_, k))));
            return;
        }
        if (recording_ && song_clock_.running() && step >= 0) {
            Lane &l = lane_touch(kLaneStrip, track_, 0, k, or_set(groove_.strip_movement(track_, k, step), groove_.strip_get(track_, k)), step);
            groove_.record_strip(track_, k, step, l.value + (hand ? pull(l.value) : delta));
            l.value = groove_.strip_movement(track_, k, step);
            if (hand) groove_.set_hand(track_, scratch_place_, scratch_glide(pace_));
            if (k == Groove::kBend) groove_.hold_bend(-1);   // (recorded: heard from its steps)
            strip_show(name, k, l.value);
            return;
        }
        const bool moved = k != Groove::kBend && !hand && groove_.strip_moving(track_, k);   // (PITCH played live: its automation kept)
        groove_.set_strip(track_, k, groove_.strip_get(track_, k) + (hand ? pull(groove_.strip_get(track_, k)) : delta));
        if (hand) groove_.set_hand(track_, scratch_place_, scratch_glide(pace_));
        if (k == Groove::kBend) groove_.hold_bend(track_);
        if (moved) groove_.clear_strip_movements(track_, k), show_text("$  EFFACEE");
        else strip_show(name, k, groove_.strip_get(track_, k));
    }
    // Whether a setting of the group has movements (a small mark by it).
    static constexpr int kDrumMixOf[kMixCount] = {kDrumGain, kDrumPan, kDrumLow, kDrumHigh};   // (one drum's own mix)
    bool target_moving(int t) const {
        if (t < 0) return false;
        if (song_owner()) return t < kMasterAll && groove_.has_master_movements(t);
        if (t < 8) return moving(effect_param(t % 4, t >= 4));
        if (t < 12) return melodic_here() && groove_.synth_moving(track_, 0, t - 8);
        if (t < 16) return has_tones() && groove_.tone_moving(track_, t - 12);
        if (t == kEchoTime) return false;
        if (kit_k(t) >= 0) return groove_.strip_moving(kDrums, kit_k(t)) || drums_moving(t);
        if (const int k = pad_strip(t); k >= 0 && groove_.strip_moving(track_, k)) return true;
        if (drum_k(t) >= 4) return groove_.synth_moving(kDrums, selected_[kDrums], drum_k(t));
        if (mod2_target(t)) return groove_.synth_moving(track_, 0, t - kModT2 + 12);
        if (clock_target(t)) return false;
        if (t >= kStripT) return groove_.strip_moving(track_, strip_k(t));
        if (t >= kModT) return groove_.synth_moving(track_, 0, t - kModT);
        if (t >= kSynthT) return groove_.synth_moving(kDrums, selected_[kDrums], t - kSynthT);
        if (t >= 20) return moving(kStepParams[t - 20]);
        if (one_drum()) return moving(kDrumMixOf[t - 16]);
        return groove_.mix_moving(track_, t - 16);
    }
    const char *target_name(int t) {
        if (t < 0) return "-";
        if (song_owner()) return kSongNames[t];
        if (menu_midi() && bank_ == 0 && step_held_ < 0 && (t == 0 || t == 2 || t == 4))   // MIDI A NOTES: over all the notes (simon)
            return t == 0 ? "HAUTEURS" : t == 2 ? "DUREES" : "FORCES";
        if (t < 8) return effect_name(track_, t % 4, t >= 4);
        if (const char *c = chip_name(t)) return c;
        if (t < 12) return sound_name(track_, t - 8);
        if (t < 16) return has_tones() ? kToneNames[t - 12] : "-";
        if (drum_k(t) >= 0) {
            static const char *const kDrumSynthNames[6] = {"TIMBRE SON", "DOSE BRUIT", "VARIATION", "DISTO SON", "ATTAQUE CLIC", kTensionName};
            return kDrumSynthNames[drum_k(t)];
        }
        if (t == kVibDelayT) return "RETARD VIB";
        if (is_voice(track_) && t == kStripT + Groove::kVoiceFrom) return track_ == kVoice ? "CHUTE HAUTEUR" : track_ == kVoice2 ? "GLISSE" : "ARRET BANDE";
        if (track_ == kVoice && t == kUnisonT) return "ACCELERE";
        if (is_voice(track_) && t == kBassWidthT) return "VARIATION";
        if (scratch_target(t)) return "SCRATCH";
        if (track_ == kVoice3 && (t == kTapeSpeedT || t == kTapeKeepT)) return t == kTapeKeepT ? "GARDE" : "VITESSE K7";
        if (t == kBassWidthT) return "LARGEUR ONDE";
        if (t == kFilterEnvT) return "ENVELOPPE";
        if (t == kCrunchT) return "CRUNCH";
        if (t == kDuckT) return track_ == kDrums ? "PUNCH" : "POMPE";   // (the drums: their attacks; the others: under the kick)
        if (t == kChopT) return "HACHE";
        if (t == kAutoPanT) return "AUTOPAN";
        if (t == kFreqT) return "FILTRE";
        if (t == kBendT) return "PITCH";
        if (t == kMidiOutT) return "CANAL OUT";
        if (t == kMidiInT) return "CANAL IN";
        if (t == kClockOutT) return "HORLOGE OUT";
        if (t == kClockInT) return "HORLOGE IN";
        if (t == kSwingT) return "SWING";
        if (cut_target(t)) return t == kCutT ? "DEBUT" : "FIN";
        if (body_target(t)) return t == kBodyT ? "FORME" : "TENUE";
        if (t >= kRingT) return t == kRingT ? "ANNEAU" : "NOTE ANNEAU";
        if (t >= kVaryT && t < kVaryT + 4 && track_ == kVoice3 && !song_owner() && ((t - kVaryT) & 3) % 3 == 0) return t == kVaryT ? "TOUR ENVERS" : "TOUR BEGAIE";   // (long loops, simon: a chance, each turn)
        if (t >= kVaryT) { static const char *const kVaryNames[4] = {"FANTOMES", "TROUS", "HASARD", "HUMAIN"}; return kVaryNames[(t - kVaryT) & 3]; }
        if (t >= kTremT && t <= kRobotVoiceT) { static const char *const kVoiceNames[5] = {"TREMOLO", "RYTHME TREMOLO", "UNISSON", "ECART", "VOIX ROBOT"}; return kVoiceNames[t - kTremT]; }
        if (mod2_target(t)) return mod_name(groove_.kind(track_), t - kModT2 + 8);
        if (t >= kFlangeT) return t == kFlangeT ? "FLANGER" : "TEMPS FLANG";
        if (t >= kStripT) {
            static const char *const kStripNames[Groove::kStripSettings] = {"ECHO COMBIEN", "ECHO TOUS LES", "ECHO FORCE", "TYPE", "RESO", "LARGEUR", "LOFI",
                                                                                 "RYTHME ARP", "VIBRATO", "OCTAVE +", "FLANGER"};
            return kStripNames[t - kStripT];
        }
        if (t == kModT + 4 && groove_.kind(track_) == kBass && groove_.instrument(track_) < 4) return "COUPURE";   // (a real low-pass, opened: BASSE ACIDE DOUCE PINCEE; elsewhere a tilt, BRILLANT)
        if (t >= kModT) return t - kModT == groove_.bow_slot(track_) ? "ARCHET" : mod_name(groove_.kind(track_), t - kModT - 4);
        if (t >= kSynthT) { static const char *const kSynthNames[4] = {"TIMBRE SON", "DOSE BRUIT", "VARIATION", "DISTO SON"}; return kSynthNames[t - kSynthT]; }
        if (t == kEchoTime) return "TPS DELAI";
        if (reverse_target(t)) return "ENVERS";
        if (t >= 20) return kStepNames[t - 20];
        return kMixNames[t - 16];
    }
    // A drum's own value of a setting the kit goes over (kit_k), and its movements: whether there are some, or away.
    int drum_own(int t, int row) const {
        if (drum_k(t) >= 0) return groove_.synth_get(kDrums, row, drum_k(t));
        return groove_.strip_get(kDrums, drum_strip(t, row));
    }
    bool drums_moving(int t) const {
        for (int r = 0; r < kRows; r++)
            if (drum_k(t) >= 0 ? groove_.synth_moving(kDrums, r, drum_k(t))
                : groove_.strip_moving(kDrums, drum_strip(t, r))) return true;
        return false;
    }
    void clear_drums(int t) {
        for (int r = 0; r < kRows; r++)
            if (drum_k(t) >= 0) groove_.clear_synth_movements(kDrums, r, drum_k(t));
            else groove_.clear_strip_movements(kDrums, drum_strip(t, r));
    }
    // The drum kit's knob for a target (no drum held): the setting it goes over, else -1.
    int kit_target(int t) const {
        if (song_owner() || track_ != kDrums || one_drum() || step_held_ >= 0) return -1;
        return t >= 0 && t < 8 ? effect_param(t % 4, t >= 4) : t >= 20 && t < 25 ? kStepParams[t - 20] : -1;
    }
    // 24: the drums' and instruments' PENTE ROUL, the voices' ENVERS (on or off).
    bool reverse_target(int t) const { return t == 24 && !song_owner() && is_voice(track_); }
    bool scratch_target(int t) const { return is_voice(track_) && t == kStripT + Groove::kScratch; }
    bool wah_param(int p) const { return p == kFx2 && groove_.param_min(track_, p) < 0; }   // the bass's WAH, both ways
    // TENSION (the drums): 24 notches each way; a kick's or a tom's, semitones.
    static constexpr const char *kTensionName = "TENSION";
    bool tension_target(int t) const { return !song_owner() && (kit_k(t) == Groove::kKit + 5 || drum_k(t) == 5); }
    void tension_turn(int t, int delta) {
        const int kit = kit_k(t);
        int was = target_value(t);
        if (step_held_ >= 0) {                         // (the step's own, or what it starts from)
            const int m = groove_.synth_movement(kDrums, selected_[kDrums], 5, held_lane(kDrums, synth_lane(kDrums, selected_[kDrums], 5)));
            was = m != kNoMovement ? m : groove_.synth_get(kDrums, selected_[kDrums], 5);
        }
        const int n = Groove::tension_notch(was) + delta;
        delta = Groove::tension_kept(n < -24 ? -24 : n > 24 ? 24 : n) - was;
        exact_turn_ = true;
        if (kit >= 0) strip_value_turn(kit, delta, kTensionName);
        else synth_turn(kDrums, 5, delta, kTensionName);
        exact_turn_ = false;
    }
    bool split_fall(int t) const { return track_ == kVoice && t == kStripT + Groove::kVoiceFrom; }   // SPLIT's CHUTE HAUTEUR, two ways
    bool target_signed(int t) const {
        if (song_owner()) return song_signed(t);
        if (kit_target(t) >= 0) return true;
        if (kit_k(t) >= 0) return kit_two_way(kit_k(t));
        if (length_target(t)) return true;
        if (t < 8) return effect_param(t % 4, t >= 4) == kPitch || wah_param(effect_param(t % 4, t >= 4));
        if (t < 12) return groove_.wah_sweep(track_, t - 8) || rush_target(t);
        if (t < 16) return t - 12 == kToneComp;
        if (t == kEchoTime) return false;
        if (drum_k(t) >= 0) return Groove::kSynthMin[drum_k(t)] < 0;
        if (clock_target(t) || t == kSwingT || t == kFilterEnvT || t == kBendT || t == kRobotVoiceT || far_target(t) || t == kStripT + Groove::kEchoFall || (t == kDuckT && track_ == kDrums) || split_fall(t) || scratch_target(t)) return true;
        if (mod2_target(t)) return false;
        if (t >= kModT) return false;
        if (t >= 20) return !reverse_target(t) && (t == 24 || (is_voice(track_) && t >= 22));
        return t > 16;
    }
    int target_value(int t) {
        const int v = track_value(t), k = pad_strip(t);
        if (k < 0) return v;
        int lo, hi;
        target_range(t, &lo, &hi);
        const int own = groove_.strip_now(track_, k), w = v + (rush_target(t) ? -own : own);
        return w < lo ? lo : w > hi ? hi : w;
    }
    // One pad's own, over the track's (which may move meanwhile: the pads keep their distance, as the drums' and their kit).
    void pad_turn(int t, int k, int delta) {
        int lo, hi;
        target_range(t, &lo, &hi);
        const int was = target_value(t), n = named_of(t);
        int want;
        if (n) {                                       // (BEGAIE: one notch each)
            const int c = Groove::choice_of(was, n) + (delta > 0 ? 1 : delta < 0 ? -1 : 0);
            want = Groove::choice_middle(c < 0 ? 0 : c >= n ? n - 1 : c, n);
        } else want = was + delta * accel(kSoundMax);
        want = want < lo ? lo : want > hi ? hi : want;
        const bool playing = recording_ && song_clock_.running() && groove_.master_playhead() >= 0;
        strip_value_turn(k, (rush_target(t) ? -1 : 1) * (want - track_value(t)) - (playing ? groove_.strip_now(track_, k) : groove_.strip_get(track_, k)), target_name(t));
        if (shown_[0] == '$') return;                  // (AUTO EFFACEE stays)
        if (n) show_text(choice_long(t, want));
        else show_value(target_name(t), want, target_signed(t));
    }
    int track_value(int t) {
        if (t < 0) return 0;
        if (song_owner()) return song_value(t);
        if (kit_target(t) >= 0) return groove_.kit_now(kit_target(t));
        if (kit_k(t) >= 0) return groove_.strip_now(kDrums, kit_k(t));
        if (t < 8) return value_now(selected_[track_], effect_param(t % 4, t >= 4));
        if (t < 12) return melodic_here() ? synth_shown(track_, t - 8, groove_.synth_now(track_, 0, t - 8)) : is_voice(track_) ? (rush_target(t) ? -1 : 1) * groove_.voice_son(track_, t - 8) : groove_.sound(track_, t - 8);
        if (t < 16) return groove_.tone_now(track_, t - 12);
        if (t == kEchoTime) return song_value(kSongEcho);
        if (drum_k(t) >= 0) return groove_.synth_now(kDrums, selected_[kDrums], drum_k(t));
        if (mod2_target(t)) return synth_shown(track_, t - kModT2 + 12, groove_.synth_now(track_, 0, t - kModT2 + 12));
        if (clock_target(t)) return clock_ms_[t - kClockOutT];
        if (t >= kStripT) { const int v = groove_.strip_heard(track_, strip_k(t)); return strip_over(strip_k(t)) ? -v : v; }
        if (t >= kModT) return synth_shown(track_, t - kModT, groove_.synth_now(track_, 0, t - kModT));
        if (t >= 20) { const int v = value_now(selected_[track_], kStepParams[t - 20]); return t == 20 && !is_voice(track_) ? (hits_of(v) - 1) * 16 : v; }
        return groove_.mix_now(track_, t - 16);
    }
    // A setting turned while the note held is quiet: it plays for a moment (at most every 700 ms) to hear the change.
    void hear_setting() {
        if (song_clock_.running() || now_ - heard_at_ < 700) return;     // (playing: the song is what is heard)
        if (!pencil_synth() && !menu_synth() && !pencil_sound()) return;
        for (int r = 0; r < kRows; r++) if (pad_down_[r]) return;         // a note held: that one is heard, not cut by another
        heard_at_ = now_;
        audition(track_, selected_[track_]);                              // the note chosen, as it is set
    }
    // A bounced track on the LOOPER (stems.hpp) heeds the track's volume, pan and DELAI: the rest says so and stays.
    static bool stem_heeds(int t) { return t == 1 || t == 16 || t == 17 || t == kAutoPanT || t == kMidiOutT || t == kMidiInT || t == kEchoTime; }
    // A setting turned while the processor's guard keeps it from being heard (simon): the screen says why. FLOU is left out,
    // the ends of the notes cut short, the echoes not played.
    const char *guarded(int t) const {
        if (song_owner() || groove_.lean() == 0) return nullptr;
        if (t == 5 && is_voice(track_)) return groove_.lean() > 1 ? "FLOU: CPU PLEIN" : nullptr;
        if (t == 9 && groove_.kind(track_) != kBass && track_ != kDrums) return now_ - tails_cut_at_[track_] < 3000 ? "RELACHE: CPU PLEIN" : nullptr;
        if (t >= 42 && t <= 44) return now_ - echoes_cut_at_[track_] < 3000 ? "ECHO MIDI: CPU PLEIN" : nullptr;
        return nullptr;
    }
    void watch_guard() {                       // (update(): what the guard has cut since)
        for (int t = 0; t < kTrackCount; t++) {
            if (const uint32_t n = groove_.lean_tails(t); n != tails_cut_[t]) tails_cut_[t] = n, tails_cut_at_[t] = now_;
            if (const uint32_t n = groove_.lean_echoes(t); n != echoes_cut_[t]) echoes_cut_[t] = n, echoes_cut_at_[t] = now_;
        }
    }
    void target_turn(int t, int delta) {
        turn_target(t, delta);
        if (const char *why = t >= 0 ? guarded(t) : nullptr; why && shown_[0] != '$') show_text(why);   // (AUTO EFFACEE stays)
    }
    void turn_target(int t, int delta) {
        if (t < 0) return;
        if (stem_here() && !song_owner() && !stem_heeds(t)) { show_text("PISTE: SANS EFFET"); return; }
        if (step_held_ < 0) last_target_ = cut_target(t) ? -1 : t, last_owner_ = assign_owner();   // (DEBUT, FIN: one drum's, never a track's A-D)
        seen_target_ = t, seen_owner_ = assign_owner(), seen_until_ = now_ + kSeenMs;   // (its picture in the group shown)
        hear_setting();
        if (tension_target(t)) { tension_turn(t, delta); return; }
        if (const int k = pad_strip(t); k >= 0) { pad_turn(t, k, delta); return; }
        // NOTE PEIGNE (GLOBAL, an octave of the GAMME each way): one notch a note, to its last.
        if (song_owner() && t == kMasterCombNote) {
            exact_turn_ = true;
            const int n = groove_.comb_octave(), was = song_value(t), at = (was > n ? n : was < -n ? -n : was) + (delta > 0 ? 1 : delta < 0 ? -1 : 0);
            song_turn(t, (at > n ? n : at < -n ? -n : at) - was);
            exact_turn_ = false;
            return;
        }
        // ARPEGE (6 choices) and OCTAVE ARP (3): one notch each, a detent to the next (simon), not the whole knob.
        if (is_arp(t) || (t == 11 && arp_track() && melodic_here())) {
            const int was = target_value(t), dir = delta > 0 ? 1 : delta < 0 ? -1 : 0;
            int want;
            if (t == 11 && !song_owner()) {
                const int o = Groove::arp_octaves(was) - 1 + dir;
                want = (o < 0 ? 0 : o > 2 ? 2 : o) * 43 + 21;                  // 21 64 107: the middle of each
            } else {
                const int m = Groove::arp_mode(was) + dir, c = m < 0 ? 0 : m > Groove::kArpModes ? Groove::kArpModes : m;
                want = c == 0 ? 0 : 1 + ((2 * (c - 1) + 1) * kAmountMax) / (2 * Groove::kArpModes);   // the middle of each
            }
            delta = want - was;
            exact_turn_ = true;
            if (song_owner()) song_turn(t, delta);
            else if (t < 8) {
                const int p = effect_param(t % 4, t >= 4);
                turn(p, delta, effect_name(track_, t % 4, t >= 4), false);
                show_text(arp_long(target_value(t)));
            } else {
                synth_turn(track_, t - 8, delta, sound_name(track_, t - 8));
                static const char *const kOct[3] = {"OCTAVE ARP: 1", "OCTAVE ARP: 2", "OCTAVE ARP: 3"};
                show_text(strum_here() ? "STRUM: SANS OCTAVE" : kOct[Groove::arp_octaves(target_value(t)) - 1]);
            }
            exact_turn_ = false;
            return;
        }
        if (const int n = named_of(t)) {                // BEGAIE (6) and ARP CONSOLE (5), named: one notch each too
            const int was = target_value(t), c = Groove::choice_of(was, n) + (delta > 0 ? 1 : delta < 0 ? -1 : 0);
            delta = Groove::choice_middle(c < 0 ? 0 : c >= n ? n - 1 : c, n) - was;
            exact_turn_ = true;
            if (t < 8) turn(effect_param(t % 4, t >= 4), delta, target_name(t), false);
            else synth_turn(track_, t - kModT, delta, target_name(t));
            exact_turn_ = false;
            if (!(shown_[0] == '$')) show_text(choice_long(t, target_value(t)));   // (AUTO EFFACEE stays)
            return;
        }
        if (song_owner()) { song_turn(t, delta); return; }
        if (const int k = kit_k(t); k >= 0) { strip_value_turn(k, k == Groove::kKitNote ? (delta > 0 ? 1 : delta < 0 ? -1 : 0) : delta * accel(kSoundMax), target_name(t)); return; }
        if (t < 8) {
            const int p = effect_param(t % 4, t >= 4);
            turn(p, delta, effect_name(track_, t % 4, t >= 4), p == kPitch || p == kLength || wah_param(p));
            if (is_arp(t)) show_text(arp_long(target_value(t)));
        } else if (t < 12) {
            if (melodic_here()) {
                synth_turn(track_, t - 8, delta * accel(kSoundMax), sound_name(track_, t - 8));
                if (t == 11 && arp_track()) {                // OCTAVE ARP: in octaves
                    static const char *const kOct[3] = {"OCTAVE ARP: 1", "OCTAVE ARP: 2", "OCTAVE ARP: 3"};
                    show_text(strum_here() ? "STRUM: SANS OCTAVE" : kOct[Groove::arp_octaves(target_value(t)) - 1]);
                }
                return;
            }
            const int way = rush_target(t) ? -1 : 1;
            groove_.set_sound(track_, t - 8, groove_.sound(track_, t - 8) + way * delta * accel(kSoundMax));
            show_value(sound_name(track_, t - 8), way * groove_.sound(track_, t - 8), way < 0);
        } else if (t < 16) {
            if (has_tones()) tone_turn(t - 12, delta * accel(127));
        } else if (drum_k(t) >= 0) {
            synth_turn(kDrums, drum_k(t), delta * accel(127), target_name(t));
        } else if (mod2_target(t)) {
            synth_turn(track_, t - kModT2 + 12, delta * accel(kSoundMax), target_name(t));
        } else if (clock_target(t)) {
            clock_turn(t, clock_ms_[t - kClockOutT] + delta);   // (a notch, a ms)
        } else if (t >= kStripT) {
            strip_turn(strip_k(t), scratch_target(t) ? delta * 3 : tape_speed(t) ? delta * (full_ ? 3 : 1) : delta * accel(kSoundMax), target_name(t));   // (SCRATCH: a step's, 3 a detent; the hand's own place: strip_value_turn, never faster than it)
        } else if (t >= kModT) {
            synth_turn(track_, t - kModT, delta * accel(kSoundMax), target_name(t));
        } else if (t >= kSynthT) {
            synth_turn(kDrums, t - kSynthT, delta * accel(127), target_name(t));
        } else if (t == kEchoTime) {
            song_turn(kSongEcho, delta);
        } else if (reverse_target(t)) {                // right on, left off
            if ((target_value(t) > 0) != (delta > 0)) flip_reverse();
            else show_text(delta > 0 ? "ENVERS: OUI" : "ENVERS: NON");
        } else if (t >= 20) {
            turn(kStepParams[t - 20], delta, kStepNames[t - 20], t == 24 || (is_voice(track_) && t >= 22));
        } else {
            mix_turn(t - 16, delta);
        }
    }
    // What a pad held turns for itself alone: on the drums the notes, the mix and SYNTHESE, on a voice DEBUT FIN ENVERS, on
    // every line its roll. The rest is one setting for the whole track (its effects are worked out once): turned with
    // a pad held, the screen says so (simon: the same logic everywhere).
    bool pad_own(int t) const {
        return (t >= 20 && t < 25) || (track_ == kDrums && (t < 8 || (t >= 16 && t < 20) || drum_k(t) >= 0 || (t >= kFlangeT && t < kFlangeT + 2) || (t >= kRingT && t < kRingT + 2) || vary_target(t) || t == kSwingT || body_target(t) || cut_target(t))) || pad_kind(t) >= 0;
    }
    bool whole_turned() const {
        return now_ < seen_until_ && seen_target_ >= 0 && seen_owner_ == assign_owner() && !song_owner() && step_held_ < 0 &&
               pad_held_row() >= 0 && seen_target_ != kEchoTime && !pad_own(seen_target_);
    }
    // The drums: is one drum being set, or the whole kit? The top says its name, or the kit's (simon, as the pencil's page). A
    // knob just turned: what it moved; else what the next one would: a pad held (longer than one played).
    bool drum_shown() const {
        if (track_ != kDrums || song_owner() || step_held_ >= 0 || (mode_ != kPlaying && mode_ != kTrack)) return false;
        if (now_ < seen_until_ && seen_owner_ == assign_owner() && seen_target_ >= 0) {
            const int t = seen_target_;
            return one_drum() && pad_own(t);
        }
        const int r = pad_held_row();
        if (r < 0 && !menu_drum()) return one_drum();
        if (!bank_shown()) return r < 0 || now_ - pad_since_[r] >= kDrumPadMs || mode_ == kTrack;
        for (int k = 0; k < 4; k++)                    // (a group with nothing of one drum's, FILTRE: the kit's all the same)
            if (const int t = bank_target(shown_bank(), k); t >= 0 && pad_own(t)) return true;
        return false;
    }
    // The voices the same (simon, 23 Dec: on KEY nothing said it): DEBUT, FIN, ENVERS and pad_kind's are one pad's own, the rest the track's.
    // The knob just turned; else what the next one would, a pad held.
    bool pad_only(int t) const { return t >= 22 && t < 25 ? !one_sound(kStepParams[t - 20]) : pad_strip(t) >= 0; }
    bool voice_here() const {
        return is_voice(track_) && !song_owner() && step_held_ < 0 && (mode_ == kPlaying || mode_ == kTrack) && !pencil_two();
    }
    const char *pad_name() {                           // (recorded or not: row_name says REC then)
        static char name[16] = "BOUCLE 1";
        if (track_ == kVoice) return kSliceNames[selected_[track_]];
        if (track_ == kVoice3) label(name, "BOUCLE", selected_[track_] + 1, false);
        else note_name(groove_.note(track_, selected_[track_]) + 48, name);
        return name;
    }
    bool voice_held() const { const int r = pad_held_row(); return r >= 0 && now_ - pad_since_[r] >= kDrumPadMs; }
    bool voice_shown() const {
        if (!voice_here()) return false;
        if (now_ < seen_until_ && seen_owner_ == assign_owner() && seen_target_ >= 0) return pad_only(seen_target_);
        if (mode_ == kTrack && !bank_shown()) return !all_pads();   // (F8: the pad chosen, or the 8)
        if (!voice_held()) return false;
        for (int k = 0; k < 4; k++)
            if (pad_only(bank_shown() ? bank_target(shown_bank(), k) : macro_target(k))) return true;
        return false;
    }
    // The group's line, a pad held: which of its four are this pad's own, by their letters.
    const char *held_says() {
        static char says[22];
        if (!voice_here() || !voice_held()) return nullptr;
        int n = 0, own = 0, all = 0;
        for (const char *w = tr("CE PAD"); *w && n < 10; w++) says[n++] = *w;
        const int whole = n;
        for (int k = 0; k < 4; k++) {
            const int t = bank_target(shown_bank(), k);
            if (t < 0) continue;
            all++;
            if (!pad_only(t)) continue;
            says[n++] = own++ ? ',' : ':', says[n++] = ' ', says[n++] = char('A' + k);
        }
        says[own == all ? whole : n] = 0;
        return own ? says : "TOUTE LA PISTE";
    }
    static constexpr uint32_t kDrumPadMs = 250;
    const char *drum_or_kit() const { return tr(drum_shown() ? row_name(selected_[kDrums]) : track_title(groove_, kDrums)); }
    // CLR on a group shown: once or twice, its 4's automations; held, the 4 as made.
    void target_clear(int t, bool reset) {
        if (t < 0) return;
        if (song_owner()) { song_clear(t, reset); return; }
        if (const int k = pad_strip(t); k >= 0) {          // (a voice's pad held: its own, the track's stays)
            groove_.clear_strip_movements(track_, k);
            if (reset) groove_.set_strip(track_, k, 0);
            return;
        }
        if (const int k = kit_k(t); k >= 0) {              // (each drum's own setting stays)
            groove_.clear_strip_movements(kDrums, k), clear_drums(t);
            if (reset) groove_.set_strip(kDrums, k, 0);
            return;
        }
        if (t < 8) {
            const int p = effect_param(t % 4, t >= 4);
            if (reset) reset_param(p); else clear_moves(p);
        } else if (t < 12) {
            if (melodic_here()) groove_.clear_synth_movements(track_, 0, t - 8);
            if (reset) groove_.set_sound(track_, t - 8, groove_.synth_start(track_, t - 8));
        } else if (t < 16) {
            if (!has_tones()) return;
            groove_.clear_tone_movements(track_, t - 12);
            if (reset) groove_.set_tone(track_, t - 12, 0);
        } else if (drum_k(t) >= 0) {
            groove_.clear_synth_movements(kDrums, selected_[kDrums], drum_k(t));
            if (reset) groove_.set_synth(kDrums, selected_[kDrums], drum_k(t), 0);
        } else if (mod2_target(t)) {
            groove_.clear_synth_movements(track_, 0, t - kModT2 + 12);
            if (reset) groove_.set_synth(track_, 0, t - kModT2 + 12, groove_.synth_start(track_, t - kModT2 + 12));
        } else if (clock_target(t)) {
            if (reset) clock_turn(t, 0);
        } else if (t >= kStripT) {
            groove_.clear_strip_movements(track_, strip_k(t));
            if (reset) groove_.set_strip(track_, strip_k(t), Groove::strip_start(track_, strip_k(t)));
        } else if (t >= kModT) {
            groove_.clear_synth_movements(track_, 0, t - kModT);
            if (reset) groove_.set_synth(track_, 0, t - kModT, groove_.synth_start(track_, t - kModT));
        } else if (t >= kSynthT) {
            groove_.clear_synth_movements(kDrums, selected_[kDrums], t - kSynthT);
            if (reset) groove_.set_synth(kDrums, selected_[kDrums], t - kSynthT, 0);
        } else if (t == kEchoTime) {
            song_clear(kSongEcho, reset);
        } else if (t >= 20) {
            if (reset) reset_param(kStepParams[t - 20]); else clear_moves(kStepParams[t - 20]);
        } else {
            if (reset) reset_mix(t - 16); else if (one_drum()) clear_moves(kDrumMixOf[t - 16]); else groove_.clear_mix_movements(track_, t - 16);
        }
    }
    // ---- Is a setting away from its default? Its small point beside the knob's letter, its menu's and its group's in the bar (simon:
    // a setting changed long ago, found again without knowing where). As set: an automation has its own sign.
    bool rows_changed(int p) const {
        if (groove_.kept_setting(track_, p)) return false;
        for (int r = 0; r < kRows; r++)
            if (!(track_ == kDrums && one_drum() && r != selected_[kDrums]) && groove_.param(track_, r, p) != groove_.param_start(track_, p)) return true;
        return false;
    }
    bool strip_changed(int k) const { return groove_.strip_get(track_, k) != Groove::strip_start(track_, k); }
    bool target_changed(int t) const {
        if (t < 0 || (!song_owner() && clock_target(t))) return false;
        if (song_owner()) {
            if (t < kMasterAll) return groove_.master(t) != (t == kMasterScale ? loaded_scale_ : t == kMasterKey ? loaded_key_ : master_start(t));
            return t == kSongSwing ? groove_.swing() != kSwingStraight : t == kSongEcho ? groove_.echo_time() != kEchoTimeStart : false;
        }
        if (const int k = kit_k(t); k >= 0) {              // (the kit, no pad held: any drum's own shows too)
            if (groove_.strip_get(kDrums, k) != 0) return true;
            for (int r = 0; r < kRows; r++)
                if (drum_k(t) >= 0 ? groove_.synth_get(kDrums, r, drum_k(t)) != 0
                                   : strip_changed(drum_strip(t, r))) return true;
            return false;
        }
        if (const int p = kit_target(t); p >= 0 && groove_.kit(p) != 0) return true;
        if (const int kind = pad_kind(t), own = pad_held_row(); kind >= 0)   // (a voice's pads: any of them, or the one held)
            for (int r = 0; r < kRows; r++) if ((own < 0 || r == own) && groove_.strip_get(track_, Groove::kPadOwn + r * 8 + kind) != 0) return true;
        if (t < 8) { const int p = effect_param(t % 4, t >= 4); return rows_changed(p) || (p == kPitch && groove_.pads_moved(track_)); }
        const int q = t < 12 ? t - 8 : mod2_target(t) ? t - kModT2 + 12 : -1;
        if (q >= 0) return (q < kSoundSettings ? groove_.sound(track_, q) : melodic_here() ? groove_.synth_get(track_, 0, q) : 0) != (q < kSoundSettings || melodic_here() ? groove_.synth_start(track_, q) : 0);
        if (t < 16) return has_tones() && groove_.tone(track_, t - 12) != 0;
        if (drum_k(t) >= 0) return groove_.synth_get(kDrums, selected_[kDrums], drum_k(t)) != 0;
        if (t == kEchoTime) return false;                  // (the song's: said in GLOBAL)
        if (t >= kStripT) return strip_changed(strip_k(t));
        if (t >= kModT) return melodic_here() && groove_.synth_get(track_, 0, t - kModT) != groove_.synth_start(track_, t - kModT);
        if (t >= 20) return t < 25 && rows_changed(kStepParams[t - 20]);
        if (track_ == kDrums && one_drum()) { static const int kDrumMix[kMixCount] = {kDrumGain, kDrumPan, kDrumLow, kDrumHigh}; return rows_changed(kDrumMix[t - 16]); }
        return groove_.mix(track_, t - 16) != (t - 16 == kMixVolume ? kTrackVolumeStart : 0);
    }
    // The groups with something changed: 4 bits a menu (PISTE, SYNTHESE, MIDI). Looked at 5 times a second, a group on screen.
    uint32_t changed_groups_ = 0, changed_at_ = 0;
    uint32_t changed_groups() {
        if (changed_groups_ && now_ - changed_at_ < 200) return changed_groups_ & 0xFFFu;
        const int menu = menu_;
        uint32_t found = 1u << 31;
        for (int m = 0; m < 3; m++) {
            menu_ = m;
            for (int i = 0; i < 16; i++) if (target_changed(bank_target(i / 4, i % 4))) found |= 1u << (m * 4 + i / 4);
        }
        menu_ = menu, changed_at_ = now_, changed_groups_ = found;
        return found & 0xFFFu;
    }
    // F8, CLR held: the track's settings as made, its automations gone (asked first, with the list of what goes).
    void track_back(int t) {
        if (groove_.strip_get(t, Groove::kMidiOut) != 0) groove_.midi_all_off();   // (its CANAL OUT goes too)
        groove_.settings_back(t);
        groove_.clear_mute_movements(t);
        keep_turned(t);
    }
    void keep_turned(int t) { for (int r = 0; r < kRows; r++) for (int p = 0; p < kParamCount; p++) last_turned_[t][r][p] = groove_.param(t, r, p); }
    // The 4 settings on screen that CLR is about: a group A-D's, a voice's own (F8), GLOBAL's; -1: none.
    static constexpr int kVoiceFour = 9, kSongFour = 8, kShapeFour = 10, kTapeFour = 11;   // (kShapeFour: F8's second page)
    int four_shown() const {
        if (pencil_two()) return shape_sound() >= 0 ? kShapeFour : -1;
        if (pencil_sound()) return one_drum() ? kDrumFour : -1;
        if (pencil_tape()) return kTapeFour;
        if (mode_ == kTrack && track_page_ == 3 && is_voice(track_)) return track_ == kVoice3 && all_pads() ? -1 : kVoiceFour;   // (the LOOPER's list: none shown)
        return bank_shown() ? shown_bank() : mode_ == kOverview ? kSongFour : -1;
    }
    int four_target(int four, int k) const { return four == kSongFour ? macro_target(k) : four == kDrumFour ? int(kDrumFourT[k]) : bank_target(four, k); }
    void clear_four(int four, int k, bool reset) {
        if (four == kShapeFour) { if (reset) shape_reset(k); }   // (never on the steps)
        else if (four == kTapeFour) tape_reset(k, reset);
        else if (four != kVoiceFour) target_clear(four_target(four, k), reset);
        else if (reset) reset_param(kLoopKnob[k]);
        else clear_moves(kLoopKnob[k]);
    }
    void clear_bank(bool reset) {
        clearing(reset ? "REGLAGES PAR DEFAUT" : "$  OTEES", "(CES 4 REGLAGES)", [&]() {
            for (int k = 0; k < 4; k++) clear_four(clr_bank_, k, reset);
            if (reset && clr_bank_ == 0 && own_pads()) groove_.clear_pads(track_);   // MIDI, NOTES: this track's pads too
        });
        if (reset) piano_said();
    }
    // The piano on screen: what a reset did is said over it, not in the box, so that the pads are seen going back.
    void piano_said(int row = -1) {
        if (!piano_here()) return;
        char text[22] = "PADS SUR ";
        const char *scale = kScaleNames[groove_.perso_from()];
        int n = 9;
        if (row >= 0) copy_bytes(text, "PAD 1 SUR ", 11), text[4] = char('1' + row), n = 10;
        for (; *scale && n < 21; scale++) text[n++] = *scale;
        text[n] = 0;
        note_until_ = now_;
        show_text(text);
    }
    // CLR once on 4 settings: the one turned last, as made (its automation gone too).
    void clear_touched() {
        if (piano_here() && piano_pad_ >= 0) {         // the piano: the pad moved last, alone (held: the 8)
            clearing("PAD", nullptr, [&]() { groove_.perso_back(piano_pad_); });
            piano_said(piano_pad_);
            return;
        }
        if (song_owner() && amplitude_last_) { set_amplitude(100); return; }
        const int four = clr_bank_ >= 0 ? clr_bank_ : int(kSongFour), k = four_knob_;
        if (four_ != four || (four != kSongFour && four_track_ != track_)) { said("TOURNE UN BOUTON,", "PUIS CLR: DEFAUT", false); return; }
        clear_knob(four, k);
    }
    // MIDI's NOTES open on a track with pads moved from the song's scale (GAMME PERSO): its reset puts them back too.
    bool own_pads() const { return menu_midi() && tuned(track_) && song_value(kMasterScale) == kScalePerso && groove_.pads_moved(track_); }
    // One of the 4 settings shown, back as made: CLR once (the last turned), or its knob held.
    void clear_knob(int four, int k) {
        if (four == kShapeFour ? k == 3 : four != kVoiceFour && four != kTapeFour && four_target(four, k) < 0) { said("RIEN SUR CE BOUTON", nullptr, false); return; }
        clearing(four == kShapeFour ? shape_name(k) : four == kTapeFour ? tape_setting(k) : four == kVoiceFour ? kLoopKnobName[k] : target_name(four_target(four, k)), "REMIS PAR DEFAUT", [&]() { clear_four(four, k, true); });
        if (four == 0 && k == 0) piano_said();
    }
    // A group that isn't there: the LOOPER's MIDI C (no MIDI echo). Its letter does nothing; come to with another track's open, NOTES.
    bool no_group(int k) const { return k == 2 && track_ == kVoice3 && menu_midi(); }
    // A-D pushed (the base screen, the house): its group shown, until another key (the same again: gone).
    void push_knob(int k) {
        if (on_line()) mode_ = kPlaying, bank_ = -1;    // GLOBAL, a track's line: its menus are on its own screen (F7: back)
        if (macros_here() && !song_owner() && bank_ >= 0 && bank_ < 4 && no_group(k)) return;
        if (bank_ == k) { leave_until_ = now_ + 1200; return; }   // the one open: it stays (simon: left by accident); OK leaves
        bank_ = k, leave_until_ = 0;
        bank_since_ = now_;
    }
    // A setting's range, for its knob's drawing.
    void target_range(int t, int *lo, int *hi) const {
        *lo = 0, *hi = kAmountMax;
        if (song_owner()) {
            if (t == kMasterCombNote) *lo = -groove_.comb_octave(), *hi = -*lo;
            else if (t < kMasterAll) *lo = kMasterMin[t], *hi = kMasterMax[t];
            else if (t == kSongTempo) *lo = kTempoMin, *hi = kTempoMax;
            else if (t == kSongSwing) *lo = kSwingMin - kSwingStraight, *hi = kSwingMax - kSwingStraight;
            else *lo = 1, *hi = 127;
            return;
        }
        if (kit_target(t) >= 0) { *hi = Groove::kit_most(kit_target(t)), *lo = -*hi; return; }
        if (tension_target(t)) { *lo = -64, *hi = 64; return; }
        if (kit_k(t) >= 0) { *hi = kit_far(kit_k(t)), *lo = kit_two_way(kit_k(t)) ? -*hi : 0; return; }
        if (tape_speed(t)) *lo = -Groove::kTapeFar, *hi = Groove::kTapeFar;   // (first: it takes ECHO FIN's place below)
        else if (t < 8) { const int p = effect_param(t % 4, t >= 4); *lo = groove_.param_min(track_, p), *hi = kParamMax[p]; if (length_target(t)) *hi = length_add_most(groove_.kind(track_)), *lo = -*hi; else if (p == kLength) *hi = length_most(groove_.kind(track_)); }
        else if (t < 16) *hi = kSoundMax, *lo = t < 12 && (groove_.wah_sweep(track_, t - 8) || rush_target(t)) ? -kSoundMax : t - 12 == kToneComp ? -kSoundMax : 0;
        else if (drum_k(t) >= 0) *lo = Groove::kSynthMin[drum_k(t)], *hi = Groove::kSynthMax[drum_k(t)];
        else if (t == kSwingT || t == kFilterEnvT || t == kBendT || t == kRobotVoiceT || t == kStripT + Groove::kEchoFall || (t == kDuckT && track_ == kDrums) || split_fall(t) || scratch_target(t)) *lo = -64, *hi = 64;
        else if (far_target(t) || cut_target(t)) *lo = -kSoundMax, *hi = kSoundMax;
        else if (t == kStripT + Groove::kEchoSteps) *lo = -8 * Groove::kEchoShorts, *hi = kSoundMax;
        else if (clock_target(t)) *lo = -Lead::kMostMs, *hi = Lead::kMostMs;
        else if (t == kMidiOutT || t == kMidiInT) *hi = 16;   // (0: OFF)   // ENVELOPPE (FILTRE), PUNCH: two-way, centred
        else if (mod2_target(t)) *hi = kSoundMax;
        else if (t >= kModT) *hi = kSoundMax;   // (PISTE strip ones too, 0-127)
        else if (t >= kSynthT) *lo = Groove::kSynthMin[t - kSynthT], *hi = Groove::kSynthMax[t - kSynthT];
        else if (t == kEchoTime) *lo = 1, *hi = 127;
        else if (reverse_target(t)) *hi = 1;
        else if (t == 24) *lo = -kSlopeMax, *hi = kSlopeMax;
        else if (t >= 20) *lo = is_voice(track_) && t >= 22 ? -kFineMax : 0, *hi = kFineMax;
        else *lo = kMixMin[t - 16], *hi = kMixMax[t - 16];
    }
    bool strum_here() const { return arp_track() && Groove::strumming(groove_.strip_get(track_, Groove::kArpSpeed)); }   // (OCTAVE ARP does nothing there)
    bool arp_track() const { return groove_.kind(track_) == kPad || groove_.kind(track_) == kPiano; }
    // ARPEGE's modes: short (6 letters, the knob view) and whole (turned).
    static const char *arp_short(int v) {
        static const char *const k[Groove::kArpModes + 1] = {"OFF", "HAUT", "BAS", "HT-BAS", "BAS-HT", "HASARD"};
        return k[Groove::arp_mode(v)];
    }
    static const char *arp_long(int v) {
        static const char *const k[Groove::kArpModes + 1] = {"ARPEGE: OFF", "ARPEGE: HAUT", "ARPEGE: BAS", "ARPEGE: HAUT-BAS",
            "ARPEGE: BAS-HAUT", "ARPEGE: HASARD"};
        return k[Groove::arp_mode(v)];
    }
    bool is_arp(int t) const { return !song_owner() && t == 7 && arp_track(); }
    // BEGAIE (SPLIT, LOOPER: how much of the sound goes round), ARP CONSOLE (8 BITS): how many choices, or 0; their names.
    int named_of(int t) const {
        if (song_owner()) return 0;
        if ((t == 6 && track_ == kVoice) || (t == 7 && track_ == kVoice3)) return Groove::kStutterChoices;
        return t == kModT + 9 && groove_.chip(track_) ? Groove::kConsoleChoices : 0;
    }
    const char *choice_short(int t, int v) const {
        static const char *const kCuts[Groove::kStutterChoices] = {"OFF", "1/2", "1/4", "1/8", "1/16", "1/32"};
        static const char *const kChords[Groove::kConsoleChoices] = {"OFF", "OCTAVE", "MAJEUR", "MINEUR", "QUINTE"};
        const int n = named_of(t);
        return (n == Groove::kStutterChoices ? kCuts : kChords)[Groove::choice_of(v, n)];
    }
    const char *choice_long(int t, int v) const {
        static const char *const kCuts[Groove::kStutterChoices] = {"BEGAIE: OFF", "BEGAIE: 1/2", "BEGAIE: 1/4", "BEGAIE: 1/8", "BEGAIE: 1/16", "BEGAIE: 1/32"};
        static const char *const kChords[Groove::kConsoleChoices] = {"ARP CONSOLE: OFF", "ARP CONSOLE: OCTAVE", "ARP CONSOLE: MAJEUR", "ARP CONSOLE: MINEUR",
            "ARP CONSOLE: QUINTES"};
        const int n = named_of(t);
        return (n == Groove::kStutterChoices ? kCuts : kChords)[Groove::choice_of(v, n)];
    }
    // RYTHME ARP (simon: the real speed, shown as DUB's): the time from one note to the next by the nearest name, an
    // arrow to it; past the last, STRUM's milliseconds from one note to the next (its name in place of RYTHME ARP's).
    static void arp_text(char *out, int v) {
        static const char *const kNames[Groove::kArpMarks] = {"1/2", "1/4.", "1/4", "1/8.", "1/8", "1/16", "1/32"};
        if (Groove::strumming(v)) {                     // (always two figures: 80 to 10)
            const int ms = Groove::strum_ms(v);
            out[0] = char('0' + ms / 10), out[1] = char('0' + ms % 10), out[2] = ' ', out[3] = 'M', out[4] = 'S', out[5] = 0;
            return;
        }
        near_text(out, v, Groove::kArpMarkAt, kNames, Groove::kArpMarks);
    }

    // DUB (simon: one knob, 127 steps to a half, 32 more to a bar): OFF, or a beat's time by its name (a dot = dotted), always the nearest (simon, on the
    // unit: no numbers in between): after an arrow, up or down to it, and underlined on it.
    static void dub_text(char *out, int v, int marks = Dub::kAllMarks) {
        const char *const names[Dub::kAllMarks] = {"OFF", "1/32", "1/16", "1/8", "1/8.", "1/4", "1/4.", "1/2", "1/2.", tr("1 MES")};
        if (v <= 0) { for (int i = 0; i < 4; i++) out[i] = names[0][i]; return; }
        near_text(out, v, Dub::kMarkAt + 1, names + 1, marks - 1);
    }
    static void near_text(char *out, int v, const int *at, const char *const *names, int count) {
        int best = 0;
        for (int k = 1; k < count; k++) if ((v > at[k] ? v - at[k] : at[k] - v) < (v > at[best] ? v - at[best] : at[best] - v)) best = k;
        const int d = v - at[best];
        int i = 0;
        out[i++] = d < 0 ? kTurnUp : d > 0 ? kTurnDown : kRightOn;
        for (const char *n = names[best]; *n; n++) out[i++] = *n;
        out[i] = 0;
    }

    // TPS DELAI: as DUB; an older song's whole steps, until turned, in steps.
    static void echo_text(char *out, int v) {
        if (v <= kEchoWhole) { dub_text(out, v, Dub::kMarks); return; }
        int i = 0;
        v -= kEchoWhole;
        if (v >= 10) out[i++] = char('0' + v / 10);
        out[i++] = char('0' + v % 10);
        for (const char *u = " PAS"; *u; u++) out[i++] = *u;
        out[i] = 0;
    }

    // DUREE over the notes (GLOBAL's, a track's, the kit's; not a held STEP's own length): in steps added or taken off.
    bool length_target(int t) const {
        return song_owner() ? t == kMasterLength : t >= 0 && t < 8 && step_held_ < 0 && effect_param(t % 4, t >= 4) == kLength;
    }
    // "0", "+1/4", "-1 1/2", "+3".
    static void length_text(char *out, int v) {
        if (v != 0) *out++ = v < 0 ? '-' : '+';
        quarters_text(out, length_quarters(v < 0 ? -v : v));
    }
    // A note's own length: "3/4", "2 1/2", "64" steps (the drums and SPLIT: their sound's, 16 the whole of it); brief: the nearest whole
    // step past the first, 3 letters at most.
    void note_length_text(char *out, int v, bool brief) const {
        const int k = groove_.kind(track_), q = steps_long(k) ? note_quarters(k, v) : v * 4;
        quarters_text(out, brief && q > 4 ? (q + 2) / 4 * 4 : q);
    }
    static void quarters_text(char *out, int q) {
        static const char *const kPart[4] = {"", "1/4", "1/2", "3/4"};
        const int whole = q / 4;
        int i = 0;
        if (whole >= 10) out[i++] = char('0' + whole / 10);
        if (whole > 0 || q == 0) out[i++] = char('0' + whole % 10);
        if (whole > 0 && q % 4) out[i++] = ' ';
        for (const char *p = kPart[q % 4]; *p; p++) out[i++] = *p;
        out[i] = 0;
    }
    void show_note_length(int v) {
        char text[24] = "DUREE: ";
        const char *n = tr("DUREE");
        int i = 0;
        for (; n[i] && i < 12; i++) text[i] = n[i];
        text[i++] = ':', text[i++] = ' ';
        note_length_text(text + i, v, false);
        show_text(text);
    }
    // A STEP's own length by so many steps, as an arrow does: a whole one each, under one step by what the instrument can (the bass's
    // quarters, the piano's halves).
    int step_length(int v, int by) const {
        const int k = groove_.kind(track_), fine = k == kBass ? 1 : k == kPiano ? 2 : 4;
        if (!steps_long(k)) return v + by;
        int q = note_quarters(k, v);
        for (; by > 0; by--) q = q < 4 ? q + fine : (q / 4 + 1) * 4;
        for (; by < 0; by++) q = q <= 4 ? q - fine : (q - 1) / 4 * 4;
        return note_code(k, q);
    }
    void show_length(const char *name, int v) {
        char text[24], value[8];
        int i = 0;
        for (; name[i] && i < 8; i++) text[i] = name[i];
        text[i++] = ':', text[i++] = ' ';
        length_text(value, v);
        for (const char *p = value; *p; p++) text[i++] = *p;
        for (const char *p = " PAS"; *p; p++) text[i++] = *p;
        text[i] = 0;
        show_text(text);
    }

    // What a setting shows: its value, or for the scale and the key their names.
    // DEBUT and FIN of KEY and the LOOPER: a place in the whole sound, said in % (SPLIT's: moved from its slice, a + or a -).
    bool whole_sound(int t) const { return !song_owner() && (t == 22 || t == 23) && (track_ == kVoice2 || track_ == kVoice3); }
    bool whole_param(int p) const { return (p == kStart || p == kEnd) && (track_ == kVoice2 || track_ == kVoice3); }
    void show_percent(const char *name, int v) {
        char text[24], value[8];
        sound_percent(value, v);
        label(text, name, 0, false);
        int n = 0;
        while (text[n]) n++;
        copy_bytes(text + n - 1, value, 6);                // (over the 0)
        show_text(text);
    }
    static void sound_percent(char *out, int v) {
        label(out, "", ((v + kFineMax) * 100 + kFineMax) / (2 * kFineMax), false);
        int n = 0;
        while (out[n]) n++;
        out[n] = '%', out[n + 1] = 0;
    }
    void target_text(char *out, int t) {
        int v = target_value(t);
        if (tape_speed(t)) { tape_text(out, v); return; }
        if (tension_target(t)) v = Groove::tension_notch(v);
        if (reverse_target(t)) {
            const char *n = tr(v > 0 ? "OUI" : "NON");
            int i = 0;
            for (; n[i] && i < 15; i++) out[i] = n[i];
            out[i] = 0;
            return;
        }
        if (song_owner() && t == kMasterDub) { dub_text(out, v); return; }
        if (length_target(t)) { length_text(out, v); return; }
        if (!song_owner() && t == kStripT + Groove::kLowCut) {   // TYPE FILTRE: its name, on every track
            const char *const kTypes[3] = {"LP24", "BP12", "HP24"};   // (low-pass 24 dB, band-pass 12, high-pass 24: simon)
            const char *n = kTypes[filter_type(v)];
            int i = 0;
            for (; n[i]; i++) out[i] = n[i];
            out[i] = 0;
            return;
        }
        if (named_of(t)) {
            const char *n = tr(choice_short(t, v));
            int i = 0;
            for (; n[i] && i < 15; i++) out[i] = n[i];
            out[i] = 0;
            return;
        }
        if (!song_owner() && clock_target(t)) { ms_text(out, v); return; }
        if (!song_owner() && (t == kMidiOutT || t == kMidiInT) && v == 0) { copy_bytes(out, "OFF", 4); return; }
        if (whole_sound(t)) { sound_percent(out, v); return; }
        if (!song_owner() && t == kStripT + Groove::kArpSpeed && arp_track()) { arp_text(out, v); return; }
        if (!song_owner() && t == kRingT + 1 && kit_k(t) < 0) { note_name(groove_.ring_midi(v), out); return; }   // NOTE ANNEAU: by name
        if (!song_owner() && t >= kStripT && !mod2_target(t) && echo_words(out, strip_k(t), v)) return;   // ECHO COMBIEN / TOUS LES: in words
        if ((song_owner() && t == kSongEcho) || (!song_owner() && t == kEchoTime)) { echo_text(out, v); return; }
        if (!song_owner() && t == 11 && arp_track()) {   // OCTAVE ARP: 1 to 3 octaves
            const char *const kOct[3] = {"1 OCT", "2 OCT", "3 OCT"};
            const char *n = kOct[Groove::arp_octaves(v) - 1];
            int i = 0;
            for (; n[i]; i++) out[i] = n[i];
            out[i] = 0;
            return;
        }
        if (is_arp(t)) {
            const char *n = arp_short(v);
            int i = 0;
            for (; n[i] && i < 15; i++) out[i] = n[i];
            out[i] = 0;
            return;
        }
        if (song_owner() && t == kMasterCombNote) {   // (its octave against its name, "SIB1": the place is short)
            const char *n = tr(kPitchNames[comb_note() % 12]);
            int i = 0;
            for (; n[i] && i < 10; i++) out[i] = n[i];
            out[i] = char('0' + comb_note() / 12 - 2), out[i + 1] = 0;
            return;
        }
        if (song_owner() && (t == kMasterScale || t == kMasterKey)) {
            const char *n = t == kMasterScale ? kScaleNames[v] : kPitchNames[v];
            int i = 0;
            for (; n[i] && i < 15; i++) out[i] = n[i];
            out[i] = 0;
            return;
        }
        const bool roll = !song_owner() && !is_voice(track_);   // ROULEMENT in hits, DUREE ROUL in steps
        label(out, "", roll && t == 20 ? hits_of(v) : roll && t == 21 ? steps_of(v) : v, target_signed(t));
    }
    // The group shown (A-D pushed): four big knobs where the four knobs are, each turned as its setting, its value
    // under it and its name below (on two lines when long). The header says whose: GLOBAL or the track.
    // Two of a group that work together (an effect and what shapes it: ROULE and MONTEE, DUB and TPS ECHO).
    // An effect's own settings, side by side in one group: framed together, the others dim while the first is at 0 (they
    // do nothing yet), but where they are heard without it (the filter's four, WAH's, BITS').
    static constexpr const char *kFamilies[][4] = {
        {"ECHO COMBIEN", "ECHO TOUS LES", "ECHO FORCE", nullptr}, {"ENVEL BEGAIE", "BEGAIE", "ACCELERE", nullptr},
        {"TREMOLO", "RYTHME TREMOLO", nullptr, nullptr}, {"UNISSON", "ECART", nullptr, nullptr}, {"ROBOT", "VOIX ROBOT", nullptr, nullptr},
        {"FLANGER", "TEMPS FLANG", nullptr, nullptr}, {"ANNEAU", "NOTE ANNEAU", nullptr, nullptr}, {"VIBRATO", "RETARD VIB", nullptr, nullptr}, {"WAH", "BALAYE", nullptr, nullptr}, {"LOGIQUE", "RAPPORT", nullptr, nullptr}, {"BITS", "ECHANT", nullptr, nullptr},
        {"PEIGNE", "NOTE PEIGNE", nullptr, nullptr}, {"FILTRE", "ENVELOPPE", "TYPE", "RESO"}};
    static bool same_text(const char *a, const char *b) {
        while (*a && *a == *b) a++, b++;
        return *a == *b;
    }
    // The family starting at knob k of the group shown: how many of its settings follow (0: none).
    int family(int bank, int k) {
        for (const auto &f : kFamilies) {
            int n = 0;
            while (n < 4 && f[n] && k + n < 4 && bank_target(bank, k + n) >= 0 && same_text(target_name(bank_target(bank, k + n)), f[n])) n++;
            if (n >= 2 && (n == 4 || !f[n])) return n;
        }
        return 0;
    }
    bool linked(int a, int b) const {
        if (a < 0 || b < 0) return false;
        auto both = [&](int x, int y) { return (a == x && b == y) || (a == y && b == x); };
        // (DUB is its own tape echo on the whole mix, its time set by DUB itself: not framed with TPS DELAI, the
        // tracks' DELAI, which made them look like one effect, simon)
        if (song_owner()) return both(kMasterVerbSize, kMasterVerbTone);
        if (track_ == kDrums && both(8, 9)) return true;   // the drums' reverb: TAILLE and TON
        if (arp_track() && both(11, kStripT + Groove::kArpSpeed)) return false;   // (OCTAVE ARP framed with ARPEGE)
        auto pair = [&](int fx, int son) {
            return fx >= 6 && fx < 8 && son >= 8 && son < 12 && kSoundNeeds[groove_.kind(track_)][son - 8] == fx - 5;
        };
        return pair(a, b) || pair(b, a);
    }
    // A shaper whose effect is off (it does nothing yet): drawn dim.
    bool asleep(int t) const { return !song_owner() && t >= 8 && t < 12 && (sleeping(t - 8) || (t == 11 && strum_here())); }
    // ---- The effects in pictures (pictures.hpp, simon): a small icon by the knob, a larger picture in its place while it turns.
    Picture picture_here(int t) {
        if (t < 0) return kNoPicture;
        if (track_ == kDrums && !song_owner() && t == 7) return kPicRelease;             // a drum's ENVELOPPE: how it dies away
        if (!song_owner() && groove_.chip(track_) && t == kModT + 5) return kPicWave;    // (8 BITS' LARGEUR: a pulse's)
        return picture_of(target_name(t));
    }
    // A setting's value on 0 to 127 (two-way: 64 the middle); the kit's knob: where it takes the drum chosen.
    int seen_value(int t) {
        if (t < 0) return 64;
        int lo, hi, v = target_value(t);
        if (const int k = kit_k(t); k >= 0) {
            v = drum_own(t, selected_[kDrums]) + (k == Groove::kKitNote ? 4 * v : v);
            lo = drum_k(t) >= 0 ? Groove::kSynthMin[drum_k(t)] : Groove::strip_far(Groove::strip_lane(kDrums, drum_strip(t, selected_[kDrums]))) ? -kSoundMax : 0, hi = drum_k(t) >= 0 ? Groove::kSynthMax[drum_k(t)] : kSoundMax;
            if (t == kSwingT) lo = -64, hi = 64;
        } else if (kit_target(t) >= 0 && !length_target(t)) v += groove_.param(kDrums, selected_[kDrums], kit_target(t)), lo = kParamMin[kit_target(t)], hi = kParamMax[kit_target(t)];
        else target_range(t, &lo, &hi);
        return hi <= lo || v <= lo ? 0 : v >= hi ? 127 : (v - lo) * 127 / (hi - lo);
    }
    // An effect and the settings that shape its picture (b, c), wherever they are in the group: by their names, so a
    // setting moved in a group takes its picture with it.
    static constexpr const char *kShapers[][3] = {
        {"VIBRATO", nullptr, "RETARD VIB"}, {"VAGUE", "RYTHME VAGUE", nullptr}, {"TREMOLO", "RYTHME TREMOLO", nullptr},
        {"FLANGER", "TEMPS FLANG", nullptr}, {"ANNEAU", "NOTE ANNEAU", nullptr}, {"REV TAILLE", "REV TON", nullptr}, {"PEIGNE", "NOTE PEIGNE", nullptr},
        {"BEGAIE", "ACCELERE", "ENVEL BEGAIE"}, {"ROBOT", "VOIX ROBOT", nullptr}, {"UNISSON", "ECART", nullptr},
        {"BITS", "ECHANT", nullptr}, {"CRUNCH SON", "ABIME", nullptr},
        {"GRAIN SON", "TAILLE GRAIN", nullptr}, {"NUAGE SON", "HAUT NUAGE", nullptr}, {"WAH", "BALAYE", nullptr}};
    int knob_named(int bank, const char *name) {
        for (int k = 0; name && k < 4; k++) if (bank_target(bank, k) >= 0 && same_text(target_name(bank_target(bank, k)), name)) return k;
        return -1;
    }
    // The knob of the effect that knob k shapes, if it is in the group; else k itself.
    int effect_knob(int bank, int k) {
        const char *name = target_name(bank_target(bank, k));
        for (const auto &f : kShapers)
            if ((f[1] && same_text(name, f[1])) || (f[2] && same_text(name, f[2]))) { const int at = knob_named(bank, f[0]); return at < 0 ? k : at; }
        return k;
    }
    // What the picture of the effect on knob k shows: its value, and those of what shapes it.
    PictureValues picture_values(int bank, int k, Picture pic) {
        const int t = bank_target(bank, k);
        const char *name = target_name(t);
        PictureValues v;
        v.a = seen_value(t);
        int b = -1, c = -1;
        for (const auto &f : kShapers)
            if (same_text(name, f[0])) b = knob_named(bank, f[1]), c = knob_named(bank, f[2]);
        if (b >= 0) v.b = seen_value(bank_target(bank, b));
        if (c >= 0) v.c = seen_value(bank_target(bank, c));
        switch (pic) {
        case kPicFilter: case kPicReso: case kPicType:
            v.b = pic == kPicReso ? v.a : 0, v.c = 0;
            if (pic == kPicReso) v.a = 64;
            if (song_owner()) {                        // the DJ's: left closes from above, right from below
                const int at = target_value(t);
                v.a = at <= 0 ? seen_value(t) * 2 : (seen_value(t) - 64) * 2, v.c = at > 0 ? 2 : 0;
            } else if (family(bank, 0) == 4) {         // PISTE A: one curve for the three
                v.a = seen_value(bank_target(bank, 0)), v.b = seen_value(bank_target(bank, 3)), v.c = filter_type(target_value(bank_target(bank, 2)));
            }
            break;
        case kPicEnv:                                  // (WAH and BALAYE: both ways, from their middle)
            v.c = 0;
            if (same_text(name, "WAH")) {
                const int at = target_value(t), sweep = b >= 0 ? target_value(bank_target(bank, b)) : 64;
                v.a = at == 0 ? 64 : (at > 0 ? 76 : 52) + at * 51 / 127, v.b = sweep < 0 ? -sweep : sweep, v.c = sweep < 0;
            }
            break;
        case kPicDelay:                                // (> DELAI: how much; TPS DELAI, the song's: how far apart)
            v.b = Groove::echo_knob(groove_.echo_time());
            if (song_owner()) v.a = 100;
            break;
        case kPicChop: v.a = Groove::chop_choice(target_value(t)), v.b = target_value(t) < 0; break;
        case kPicFlanger: v.c = v.a < 63, v.a = (v.a < 63 ? 63 - v.a : v.a - 63) * 127 / 64; if (b < 0) v.b = 32; break;                 // (one knob: what is heard growing is the copies fed back)
        case kPicWave: {                               // FORME and LARGEUR: the one wave they make together
            const bool chip = groove_.chip(track_);
            v.a = seen_value(kModT + (chip ? 4 : 9)), v.b = seen_value(chip ? kModT + 5 : kBassWidthT);
            v.c = chip ? 3 : groove_.instrument(track_) == 2 ? 1 : groove_.instrument(track_) == 4 ? 2 : 0;   // (DOUCE a sine, CONTREBAS a string)
            break;
        }
        case kPicVibrato: v.b = b < 0 ? 48 : v.b / 3; if (c < 0) v.c = 0; break;
        case kPicCrush:
            v.b = b < 0 ? 0 : 127 - v.b;               // (ECHANT: right, nothing left out)
            if (song_owner()) { const int at = target_value(t); v.a = at < 0 ? -at : at, v.c = at < 0; }   // (TRITURE: in the song's place, or added)
            break;
        case kPicComp:                                 // (a track's: left, the soft ones softer)
            v.c = target_signed(t) && v.a < 63;
            if (target_signed(t)) v.a = (v.c ? 63 - v.a : v.a - 63) * 127 / 64;
            break;
        case kPicPump: v.c = v.a < 63, v.a = (v.a < 63 ? 63 - v.a : v.a - 63) * 127 / 64; break;   // (left: open under the kick only)
        case kPicStutter: {                            // (ACCELERE: closer and closer to the right; turned off its group, on a middling BEGAIE)
            const bool self = same_text(name, "ACCELERE");
            v.b = self ? 2 * (63 - v.a) : b < 0 ? 0 : 2 * (63 - v.b);
            if (self || (v.a < 8 && v.b != 0)) v.a = 64;   // (heard with BEGAIE at 0 too)
            break;
        }
        case kPicCrunch: if (b < 0) v.b = 0; break;
        default: break;
        }
        return v;
    }
    // Three settings of one effect (A B C, D free): their picture, always there, in D's place.
    void draw_three(enaga::Canvas &canvas, int bank, int look) {
        constexpr int x = 66, y = 79, w = 54, h = 45;
        const int t = bank_target(bank, 0), b = target_value(bank_target(bank, 1)), c = target_value(bank_target(bank, 2));
        int a = target_value(t);
        if (t == kStripT + Groove::kEchoRepeats) a = a <= 0 ? 0 : 1 + a * 8 / (kSoundMax + 1), draw_echoes(canvas, x, y, w, h, look, a, Groove::echo_every(b),
                                                                      int(128.0f * enaga::dsp::exp2(-3.0f / float(a ? a : 1) * Groove::echo_fall(-c))));
        else draw_picture(canvas, picture_here(t), x, y, w, h, look, picture_values(bank, 0, picture_here(t)));
    }
    // A setting's name in its group: ECHO MIDI's title already says the echo (simon: words a child reads).
    // The LOOPER's LECTURE (a STEP held, B): HAUTEUR by octaves, so the sound's speed doubled or halved.
    static const char *speed_name(int semitones) {
        static const char *const kSpeeds[5] = {"X1/4", "X1/2", "X1", "X2", "X4"};
        return semitones % 12 != 0 ? "" : kSpeeds[(semitones < -24 ? -24 : semitones > 24 ? 24 : semitones) / 12 + 2];
    }
    const char *bank_name(int t) {
        if (!song_owner() && t == kStripT + Groove::kEchoRepeats) return "COMBIEN";
        if (!song_owner() && t == kStripT + Groove::kEchoSteps) return "TOUS LES";
        if (!song_owner() && t == kStripT + Groove::kEchoFall) return "FORCE";
        if (const int v = !song_owner() && t == kChopT ? target_value(t) : 0; v != 0) return v < 0 ? "HACHE CONTRETPS" : "HACHE SUR TEMPS";
        if (t == (song_owner() ? int(kSongSwing) : int(kSwingT)))
            if (const int v = target_value(t); v != 0) return v < 0 ? "SWING LARGE" : "SWING SERRE";
        return target_name(t);
    }
    // The group shown: its 4 as the knobs lie, A top left, B top right, C bottom left, D bottom right; each a small
    // turning knob, its value beside it, its name on two full lines below. Two that work together: framed together.
    // GLOBAL, group C, with GAMME on PERSO (simon): a piano of 12 keys in the knobs' place, each pad's number on its key;
    // under it the 8 pads, their note and its octave. A pad plays; held, UP/DOWN and OCTAVE < > move it, on every track.
    // The knobs stay theirs: A GAMME, B NOTE, C HAUTEUR, D DUREE.
    bool scale_group() const { return mode_ == kOverview && bank_ == 2; }
    bool piano_here() const { return scale_group() && song_value(kMasterScale) == kScalePerso; }
    void draw_piano(enaga::Canvas &canvas) {
        static const uint8_t kKeyX[12] = {1, 13, 19, 31, 37, 55, 67, 73, 85, 91, 103, 109};
        constexpr uint32_t kBlack = 1u << 1 | 1u << 3 | 1u << 6 | 1u << 8 | 1u << 10;
        const int key = key_shift(song_value(kMasterKey)) + song_value(kMasterTranspose);
        int note[kRows], octave[kRows];
        for (int r = 0; r < kRows; r++) {
            const int n = key + groove_.degree(-1, r) + 60;     // (never under 0)
            note[r] = n % 12, octave[r] = n / 12 - 5;
        }
        if (now_ < show_until_) {
            say(canvas, 2, 31, shown_, 15);                    // (a knob's value, an end reached...)
        } else {
            for (int k = 0; k < 2; k++) {
                const char letter[2] = {char('A' + k), 0};
                canvas.rect(1 + 65 * k, 30, 7, 9, 15);
                say(canvas, 2 + 65 * k, 31, letter, 0);
                say(canvas, 11 + 65 * k, 31, k == 0 ? kScaleNames[kScalePerso] : kPitchNames[song_value(kMasterKey)], 15);
            }
            if (target_moving(kMasterScale)) auto_mark(canvas, 50, 31, 15);
        }
        for (int black = 0; black < 2; black++)                // the white keys, then the black over them
            for (int n = 0; n < 12; n++) {
                if (int(kBlack >> n & 1) != black) continue;
                int on = 0;
                bool held = false;
                for (int r = 0; r < kRows; r++) if (note[r] == n) on++, held = held || pad_down_[r];
                const int x = kKeyX[n], most = black ? 2 : 4;
                if (black) canvas.rect(x - 1, 42, 13, 24, 0), canvas.rect(x, 42, 11, 23, held ? 15 : on ? 4 : 2);
                else canvas.rect(x, 42, 17, 38, on ? 15 : 9);
                for (int r = 0, i = 0; r < kRows; r++) {
                    if (note[r] != n || i >= most) continue;
                    const char digit[2] = {i == most - 1 && on > most ? '+' : char('1' + r), 0};   // (more than fit: "+")
                    const int shown = on < most ? on : most, y = (black ? 55 : 71) - 9 * (shown - 1 - i++);
                    say(canvas, x + (black ? 3 : 6), y, digit, black && !held ? 15 : 0);
                }
            }
        for (int r = 0; r < kRows; r++) {
            const int x = r % 4 * 32, y = 84 + r / 4 * 22;
            const bool held = pad_down_[r];
            if (held) canvas.rect(x, y - 1, 31, 20, 15);
            const char digit[2] = {char('1' + r), 0};
            say(canvas, x + 3, y, digit, held ? 0 : 9);
            if (octave[r] != 0) {
                const int o = octave[r] < 0 ? -octave[r] : octave[r];
                const char text[3] = {octave[r] < 0 ? '-' : '+', char('0' + o), 0};
                say(canvas, x + 15, y, text, held ? 0 : 15);
            }
            say(canvas, x + 3, y + 10, kPitchNames[note[r]], held ? 0 : 15);
        }
    }
    void draw_bank(enaga::Canvas &canvas) {
        static const char *const kThemes[4] = {"COULEUR", "ESPACE", "NOTES", "RYTHME"};
        // The pointer's end (r 9) for 0 to 32, and the ring (r 12) in 48 points, from -135 to 135 degrees (drawn
        // at three quarters).
        static const int8_t kDx[33] = {-6, -7, -8, -8, -9, -9, -9, -9, -8, -8, -7, -6, -5, -4, -3, -1, 0, 1, 3, 4, 5, 6, 7, 8, 8, 9, 9, 9, 9, 8, 8, 7, 6};
        static const int8_t kDy[33] = {6, 5, 4, 3, 2, 0, -1, -2, -3, -5, -6, -7, -7, -8, -9, -9, -9, -9, -9, -8, -7, -7, -6, -5, -3, -2, -1, 0, 2, 3, 4, 5, 6};
        static const int8_t kCx[48] = {-8, -9, -10, -11, -11, -12, -12, -12, -12, -12, -12, -11, -11, -10, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 11, 11, 12, 12, 12, 12, 12, 12, 11, 11, 10, 9, 8};
        static const int8_t kCy[48] = {8, 8, 7, 6, 4, 3, 2, 1, 0, -1, -3, -4, -5, -6, -7, -8, -9, -10, -10, -11, -11, -12, -12, -12, -12, -12, -12, -11, -11, -10, -10, -9, -8, -7, -6, -5, -4, -3, -1, 0, 1, 2, 3, 4, 6, 7, 8, 8};
        canvas.rect(0, 18, 128, 110, 0);
        const int bank = shown_bank();
        char title[22] = "A ";
        if (bank == kBaseBank) {
            const char *own = song_owner() ? "BASE" : track_ == kDrums && one_drum() ? "MIX DE CE SON" : "MIX DE LA PISTE";
            for (int i = 0; own[i]; i++) title[i] = own[i], title[i + 1] = 0;
        } else if (bank == kStepBank) {
            const char *own = "CETTE NOTE";
            for (int i = 0; own[i]; i++) title[i] = own[i], title[i + 1] = 0;
        }
        canvas.rect(0, 18, 128, 10, 6), canvas.rect(1, 19, 126, 8, 0);   // (a frame, no ground: read better on the unit, simon)
        const char *const why = now_ < seen_until_ && seen_target_ >= 0 && seen_owner_ == assign_owner() ? guarded(seen_target_) : nullptr;
        if (why) {                                     // (the setting turned can't be heard now: simon)
            say_mid(canvas, 64, 20, why, 15);
        } else if (now_ < leave_until_) {              // (the open letter pushed again: the way out)
            say_mid(canvas, 64, 20, "OK: SORTIE", 15);
        } else if (whole_turned()) {
            say_mid(canvas, 64, 20, "TOUTE LA PISTE", 15);
        } else if (const char *const held = bank == kStepBank ? nullptr : held_says(); held != nullptr) {
            say_mid(canvas, 64, 20, held, 15);
        } else if (bank == kBaseBank || bank == kStepBank) {
            say_mid(canvas, 64, 20, title, 15);
        } else {
            // The stage (MIDI, SYNTHESE, PISTE, MASTER; a drum held: CE SON), then its menu (simon).
            const bool synth = pencil_synth() || menu_synth(), midi = !synth && menu_midi();
            static const char *const kSynthThemes[4] = {"TIMBRE", "MOUVEMENT", "ENVELOPPE", "ONDE"};
            static const char *const kMidiThemes[4] = {"NOTES", "ARPEGE", "ECHO MIDI", "CANAUX"};
            static const char *const kPisteThemes[4] = {"FILTRE", "ESPACE", "DYNAMIQUE", "SALE"};
            // (the voices' D is no wave: how the sound is read, KEY's its grains; simon, 25 Dec)
            const char *theme = song_owner() ? kThemes[bank] : synth ? (bank != 3 || !is_voice(track_) ? kSynthThemes[bank] : track_ == kVoice2 ? "GRAIN" : "LECTURE") : midi ? (bank == 1 && !arp_track() ? "VARIATION" : kMidiThemes[bank])
                              : melodic_here() && bank == 0 ? "FILTRE" : kPisteThemes[bank];
            // The four groups as tabs, the one open white with its name (simon: which was open wasn't seen); a point under a
            // letter: something in it is not as made. On the right the three menus in TRK's order, the one open white; in F8
            // the one there is, in GLOBAL its automations' place.
            const uint32_t groups = changed_groups();
            const uint32_t mine = groups >> ((song_owner() ? 0 : synth ? kMenuSynth : midi ? kMenuMidi : kMenuPiste) * 4) & 15u;
            canvas.rect(0, 18, 128, 10, 0);
            for (int g = 0, x = 0; g < 4; g++) {
                const char letter[2] = {char('A' + g), 0};
                const bool here = g == bank;
                if (midi && no_group(g)) { x += 10; continue; }   // (its place kept, so that D stays where it is)
                const int w = here ? 13 + 6 * text_length(tr(theme)) : 9;
                canvas.rect(x, 18, w, 10, here ? 15 : 4);
                say(canvas, x + 2, 20, letter, here ? 0 : 13);
                if (here) canvas.rect(x + 9, 19, 1, 8, 8), say(canvas, x + 12, 20, theme, 0);
                else if (mine >> g & 1u) canvas.rect(x + 3, 27, 3, 1, 15);
                x += w + 1;
            }
            static const char *const kMenus[3] = {"@midi", "@synth", "@piste"};
            if (song_owner()) {                        // GLOBAL: where its automations are in their loop, 3/8
                const int own = groove_.auto_halves() / 2, step = groove_.master_step();
                if (groove_.auto_halves() & 1) {       // (half a bar more: its length alone, 1.5)
                    char length[8];
                    auto_length(length);
                    say_right(canvas, 127, 20, length, 15);
                } else {
                    const int right = own >= 10 ? 115 : 121;
                    number_right(canvas, 127, 20, own, 15);
                    say(canvas, right - 6, 20, "/", 9);
                    number_right(canvas, right - 6, 20, step < 0 ? 1 : step / kSteps + 1, 15);
                }
            }
            const int here = synth ? 1 : midi ? 0 : 2;
            for (int i = song_owner() ? 3 : pencil_synth() ? 2 : 0; i < 3; i++) {   // (a point under a menu changed; kMenus: MIDI SYNTHESE PISTE, kMenu...: the other way)
                const int m = pencil_synth() ? here : i;
                icon(canvas, 101 + 9 * i, 19, small_icon(kMenus[m]), 7, m == here ? 15 : 8);
                if (groups >> ((2 - m) * 4) & 15u) canvas.rect(103 + 9 * i, 27, 3, 1, 15);
            }
        }
        if (piano_here()) { draw_piano(canvas); return; }
        if (song_owner())                              // GLOBAL: an amp's grille cloth behind its knobs (simon)
            for (int y = 28; y < 128; y++) {
                if ((y & 7) == 0) render_pending();
                for (int x = 0; x < 128; x++)
                    if (((x + y) & 3) == 0 || ((x - y) & 3) == 0) canvas.pixel(x, y, ((x >> 1) + (y >> 1)) & 1 ? 6 : 4);
            }
        // A group with nothing in it: why, in a line or two (simon: no arpeggio on the bass, say so).
        if (bank_target(bank, 0) < 0 && bank_target(bank, 1) < 0 && bank_target(bank, 2) < 0 && bank_target(bank, 3) < 0) {
            const char *one = "RIEN ICI", *two = "POUR CETTE PISTE";
            if (song_owner() && bank == kBaseBank) one = "RIEN ICI", two = "";
            else if (bank == kBaseBank || bank == kStepBank) one = "RIEN A REGLER", two = "";
            else if (song_owner()) one = "PLACES LIBRES", two = "";
            else if (menu_midi() || menu_synth() || pencil_synth()) {
                one = "GROUPE LIBRE", two = "RIEN A REGLER ICI";
            }
            say_mid(canvas, 64, 60, one, 15);
            if (two[0]) say_mid(canvas, 64, 72, two, 15);
            return;
        }
        // An effect's settings framed together (families): a pair, three as an L, the filter's four all round.
        const int first = family(bank, 0), second = first < 3 ? family(bank, 2) : 0;
        const bool last3 = first < 2 && family(bank, 1) == 3;                  // B C D: an L the other way (ENVEL BEGAIE, BEGAIE under it)
        auto quiet = [&](int k) {                                             // its effect at 0: it does nothing yet
            if (last3) return k != 0 && k != 2 && target_value(bank_target(bank, 2)) == 0 && !target_moving(bank_target(bank, 2));
            const int at = first > 1 && k < first ? 0 : 2, n = at ? second : first;
            if (k <= at || n < 2 || n > 3 || same_text(target_name(bank_target(bank, at)), "WAH")
                || same_text(target_name(bank_target(bank, at)), "BITS")) return false;
            if (kit_k(bank_target(bank, at)) >= 0)     // (the kit's: every drum's as well)
                for (int r = 0; r < kRows; r++) if (drum_own(bank_target(bank, at), r) != 0) return false;
            return target_value(bank_target(bank, at)) == 0 && !target_moving(bank_target(bank, at));
        };
        constexpr int wide = 128;
        // The threes (ECHO MIDI): with their picture in D, all framed. ARPEGE's four (HUMAIN in D) and VARIATION MIDI's: framed too.
        const bool three = bank_target(bank, 3) < 0 && first == 3;
        const bool notes = !song_owner() && bank == 1 && menu_midi() && !pencil_synth();
        if (first == 4 || three || notes) {
            canvas.rect(0, 30, wide, 1, 8), canvas.rect(0, 125, wide, 1, 8);
            canvas.rect(0, 30, 1, 96, 8), canvas.rect(wide - 1, 30, 1, 96, 8);
        }
        if (last3) {
            canvas.rect(64, 30, wide - 64, 1, 8), canvas.rect(64, 30, 1, 47, 8), canvas.rect(0, 76, 65, 1, 8);
            canvas.rect(0, 76, 1, 50, 8), canvas.rect(0, 125, wide, 1, 8), canvas.rect(wide - 1, 30, 1, 96, 8);
            canvas.rect(60, 91, 8, 1, 8), canvas.rect(79, 72, 1, 8, 8);           // links: C-D, B down to D
        }
        bool pair[2] = {false, last3};
        for (int row = 0; row < 2; row++) {                                   // a pair: one frame round both
            if (three || last3 || !((row ? second : first) == 2 || linked(bank_target(bank, 2 * row), bank_target(bank, 2 * row + 1)))) continue;
            pair[row] = true;
            const int y = 30 + 49 * row;
            canvas.rect(0, y, wide, 1, 8), canvas.rect(0, y + 46, wide, 1, 8);
            canvas.rect(0, y, 1, 47, 8), canvas.rect(wide - 1, y, 1, 47, 8);
            canvas.rect(60, y + 12, 8, 1, 8);                                  // and a link between the knobs
        }
        // Each stage its own knobs, brighter as the sound goes on (simon): MIDI and the note dark, SYNTHESE a plain grey
        // disc, PISTE white, GLOBAL white with a halo.
        const int style = song_owner() ? 3 : bank == kStepBank || (bank != kBaseBank && menu_midi() && !pencil_synth()) ? 0
                        : bank != kBaseBank && (pencil_synth() || menu_synth()) ? 1 : 2;
        if (three) draw_three(canvas, bank, style);
        const int seen = now_ < seen_until_ && seen_owner_ == assign_owner() ? seen_target_ : -1;
        for (int k = 0; k < 4; k++) {
            render_pending();
            if (three && k == 3) break;                                       // (D: their picture)
            if (k == 3 && notes && arp_track() && (seen == 7 || seen == 11 || seen == kStripT + Groove::kArpSpeed)) {   // ARPEGE's three, turned: their picture over HUMAIN a moment
                const int speed = target_value(kStripT + Groove::kArpSpeed);
                draw_arpeggio(canvas, 66, 79, 54, 45, style, Groove::arp_mode(target_value(7)), Groove::strumming(speed) ? 0 : Groove::arp_octaves(target_value(11)), speed);
                break;
            }
            const int t = bank_target(bank, k), x0 = 64 * (k & 1), y0 = 30 + 49 * (k >> 1);
            const int cx = x0 + 15, cy = y0 + 14;
            const char letter[2] = {char('A' + k), 0};
            // Turned just now: its picture in place of the knob, of the two knobs for a pair (then drawn with the first).
            const bool two = pair[k >> 1];
            const int lead = two ? k & ~1 : k, from = three || t < 0 ? k : effect_knob(bank, k);
            const Picture pic = three || t < 0 ? kNoPicture : picture_here(bank_target(bank, from));
            const bool shown = pic != kNoPicture && seen >= 0 && (seen == t || (two && seen == bank_target(bank, k ^ 1)));
            if (style == 3) {   // (GLOBAL: the words on black, stopping short of the edge, simon)
                const int right = x0 ? 121 : x0 + 63;
                canvas.rect(x0 + 1, y0 + 28, right - x0 - 1, 18, 0);
                if (!shown) canvas.rect(x0 + 27, y0 + 1, right - x0 - 27, 19, 0);
            }
            if (shown && k == lead)
                draw_picture(canvas, pic, x0 + 1, y0 + 1, two ? 120 : x0 ? 57 : 62, 26, style, picture_values(bank, from, pic));
            if (!shown) say(canvas, x0 + 28, y0 + 2, letter, 11);
            if (!shown && target_changed(t)) canvas.rect(x0 + 22, y0 + 1, 4, 4, 0), canvas.rect(x0 + 23, y0 + 1, 3, 3, 15);   // (not as made: left of the letter, its icon is on the right)
            if (target_moving(t) && !shown) auto_mark(canvas, x0 + 50, y0 + 2, 15);   // it moves on its own (recorded steps)
            if (t < 0) { canvas.rect(cx - 3, cy, 6, 1, 4); continue; }
            const uint8_t ink = asleep(t) || quiet(k) ? 6 : 15;
            // A drum pad held: what can't be set for one drum (the SON's, COMPRESSE...) says it's the whole kit's.
            int lo, hi;
            target_range(t, &lo, &hi);
            int v = target_value(t);
            v = v < lo ? lo : v > hi ? hi : v;
            const int at = hi > lo ? (v - lo) * 32 / (hi - lo) : 0;          // 0 to 32
            if (shown) {
            } else if (style == 3) {   // GLOBAL: an amp's knob, black with a white rim, its line running past the edge
                for (int dy = -12; dy <= 12; dy++)
                    for (int dx = -12; dx <= 12; dx++) {
                        const int d = dx * dx + dy * dy;
                        if (d <= 144) canvas.pixel(cx + dx, cy + dy, d >= 100 ? 15 : 0);
                    }
                for (int j = 0; j <= 5; j++) canvas.rect(cx + kDx[at] * j / 4, cy + kDy[at] * j / 4, 2, 2, 15);
            } else {   // The knob, drawn its stage's way (style above)
                const bool white = style == 2;
                if (style != 0)
                    for (int dy = -11; dy <= 11; dy++)
                        for (int dx = -11; dx <= 11; dx++)
                            if (dx * dx + dy * dy <= 116) canvas.pixel(cx + dx, cy + dy, white ? 15 : 6);
                if (style == 0)
                    for (int i = 0; i < 48; i++)                              // the ring: lit up to the value
                        canvas.pixel(cx + kCx[i] * 3 / 4, cy + kCy[i] * 3 / 4, i * 32 <= at * 47 ? ink : 3);
                for (int j = 0; j <= 3; j++)                                  // the pointer, from the middle
                    canvas.rect(cx + kDx[at] * j / 4, cy + kDy[at] * j / 4, 2, 2, white ? 0 : style == 1 && ink != 15 ? 0 : ink);
            }
            if (!shown && !song_owner() && t == kStripT + Groove::kArpSpeed && arp_track()) {   // RYTHME ARP: where STRUM begins
                const int edge = Groove::kArpMarkAt[Groove::kArpMarks - 1] * 32 / kSoundMax;
                canvas.rect(cx + kDx[edge] * 6 / 4, cy + kDy[edge] * 6 / 4, 2, 2, 15);
            }
            char n[16];
            target_text(n, t);
            {
                const char *e = tr(n);
                int i = 0;
                for (; e[i] && i < 15; i++) n[i] = e[i];
                n[i] = 0;
            }
            const int whole = text_length(n);
            if (whole > 6 && !(shown && whole <= 8 && n[whole - 2] == ' ' && n[whole - 1] == 'T')) {
                if (n[whole - 2] == ' ' && n[whole - 1] == 'T') n[4] = ' ', n[5] = 'T';   // a triplet keeps its T, the word shorter: NOIR T, CROC T, DOUB T (simon)
                n[6] = 0;
            }
            if (!shown) say(canvas, x0 + (x0 && text_length(n) > 5 ? 26 : 28), y0 + 11, n, ink);   // (6 letters: clear of the frame)
            if (!shown && !three && (pic == kPicWave || pic == kPicSync)) draw_wave_icon(canvas, pic, x0 + 37, y0 + 1, ink, picture_values(bank, k, pic));
            else if (!shown && !three) picture_icon(canvas, from == k ? pic : kNoPicture, x0 + 37, y0 + 1, ink);
            // The name: on one line if it fits (9 letters: the next name, the frame), else cut at a space onto two.
            const char *name = !song_owner() && t == kStripT + Groove::kArpSpeed && strum_here() ? "STRUM" : tr(bank_name(t));
            if (shown && t == kChopT && !song_owner() && target_value(t) != 0) name = tr(target_value(t) < 0 ? "CONTRETPS" : "SUR TEMPS");   // (its side, its value below)
            char line[2][11] = {};
            const int len = text_length(name);
            int cut = len;
            if (len > 9) { cut = 9; while (cut > 0 && name[cut] != ' ') cut--; if (cut == 0) cut = 10; }
            for (int i = 0; i < cut && i < 10; i++) line[0][i] = name[i];
            for (int i = 0, j = cut + (name[cut] == ' ' ? 1 : 0); name[j] && i < 10; i++, j++) line[1][i] = name[j];
            if (int i = 0; length_target(t) && !line[1][0])                   // (DUREE counts steps: said under it)
                for (const char *u = tr("PAS"); i < 10 && u[i]; i++) line[1][i] = u[i];
            say(canvas, x0 + 3, y0 + 29, line[0], ink);
            if (line[1][0]) say(canvas, x0 + 3, y0 + 38, line[1], ink);
            if (shown) say(canvas, line[1][0] ? (x0 ? (style == 3 ? 119 : 123) : 63) - 6 * text_length(n) : x0 + 3, line[1][0] ? y0 + 29 : y0 + 38, n, ink);   // its value: below, or at the right of a name on two lines
        }
    }
    // ---- F8's third page, INSTRU (TRK 1 to 4): a free track's engine (BASSE, PIANO, NAPPE: the arrows choose, OK
    // changes it, its settings as new, its notes kept); the drums: each pad's own sound from every kit's (a pad
    // touched: LEFT/RIGHT its kit, UP/DOWN its drum; TRK 1, the whole kit: LEFT/RIGHT the kit for all 8).
    // TRK 2-4: one list of every instrument of the three engines, basses first, then pianos, then pads.
    static constexpr int kEngines[3] = {kBass, kPiano, kPad};
    static constexpr int kAllInstruments = int(kBassModelCount) + int(kPianoModelCount) + int(kPadModelCount);
    // Each engine's instruments in their order (its 8 bits last), the engines one after the other (simon).
    static constexpr bool is_chip(int kind, int instrument) { return instrument == kInstrumentCount[kind] - 1; }
    static void instru_entry(int i, int *kind, int *instrument) {
        for (int e = 0; e < 3; e++) {
            const int n = kInstrumentCount[kEngines[e]];
            if (i < n) { *kind = kEngines[e]; *instrument = i; return; }
            i -= n;
        }
        *kind = kBass, *instrument = 0;
    }
    static int instru_of(int kind, int instrument) {
        int i = 0;
        for (int e = 0; e < 3; e++) {
            if (kEngines[e] == kind) return i + instrument;
            i += kInstrumentCount[kEngines[e]];
        }
        return 0;
    }
    static const char *instru_name(int i) {
        int k, n;
        instru_entry(i, &k, &n);
        return k == kBass ? kBassNames[n] : k == kPiano ? kPianoNames[n] : kPadNames[n];
    }
    int instru_index(int) const {
        if (melodic_slot(track_) < 0) return 0;
        if (tried_.track == track_) return instru_of(tried_.kind, tried_.instrument);   // (one tried: the track's own is still that)
        return instru_of(groove_.kind(track_), groove_.instrument(track_));
    }
    // OK on a sound in the pencil's lists: its settings (simon, 23 Dec: the same everywhere). An instrument's or a drum's: SYNTHESE.
    void open_sound() {
        mode_ = kPlaying;
        menu_ = kMenuSynth, menu_group_ = 0;
        bank_ = clr_bank_ = 0, bank_since_ = now_, ok_since_ = now_ | 1u;   // (OK opened it: pressed twice, it stays)
    }
    // The pencil's list (TRK 2-4), a pad held + the arrows (simon): the instrument reached is heard at once on that pad, and plays the
    // track until OK takes it; leaving the list, or any other key, puts the track's own back, settings and all. Nothing is kept
    // meanwhile (keep_song, check_history). With REC writing, the list only moves: a try would mark the notes.
    bool trying() const { return tried_.track >= 0; }
    void try_chosen() {
        if (melodic_slot(track_) < 0 || (recording_ && song_clock_.running()) || (!trying() && pad_held_row() < 0)) return;
        if (preview_.active) end_preview();
        int k, n;
        instru_entry(instru_cursor_, &k, &n);
        if (trying() && instru_cursor_ == instru_index(0)) groove_.try_back(&tried_);   // (back on its own: as it is set)
        else groove_.try_instrument(&tried_, track_, k, n);
        hear_held();
    }
    void end_try() {
        if (trying()) groove_.try_back(&tried_);
    }
    // The pads held, heard again: with another instrument, in another octave.
    void hear_held() {
        for (int r = 0; r < kRows; r++)
            if (pad_down_[r] && pad_track_[r] == track_) groove_.hit(track_, r, pad_hit_vel_[r] > 0 ? pad_hit_vel_[r] : 100);
    }
    void watch_try() {
        if (trying() && (mode_ != kTrack || track_ != tried_.track || bank_ >= 0 || (recording_ && song_clock_.running()))) end_try();
    }
    int track_pages() const { return track_ == kDrums || melodic_slot(track_) >= 0 ? 3 : 2; }
    bool instru_key(int key) {
        const bool back = key == ENAGA_KEY_UP || key == ENAGA_KEY_LEFT, on = key == ENAGA_KEY_DOWN || key == ENAGA_KEY_RIGHT;
        if (track_ == kDrums) {                          // a list, as the instruments': UP/DOWN one by one, < > the kit
            if (!back && !on) {
                if (key == ENAGA_KEY_OK) { if (kit_line()) kit_enter(); else open_sound(); }
                return key == ENAGA_KEY_OK;
            }
            const int d = on ? 1 : -1;
            if (!one_drum()) {                           // the whole kit: another kit for all 8
                const int now = groove_.instrument(kDrums);
                if (!simple() && kit_arrow(d, now, kKitCount)) return true;
                choose((now + d + kKitCount) % kKitCount);
                if (own_sounds()) show_text("TES SONS RESTENT");
                return true;
            }
            const int row = selected_[kDrums], all = int(kKitCount) * int(kSoundCount);
            int order[int(kKitCount) * int(kSoundCount)];
            drum_order(row, order);
            int at = drum_place(row, order);
            if (!simple() && (kit_line() || key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) && kit_arrow(d, at, all)) return true;
            if (key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT) {   // the next family's first
                const int f = family_of(order[at]);
                do at = (at + d + all) % all; while (family_of(order[at]) == f);
                if (d < 0) while (family_of(order[(at + all - 1) % all]) == family_of(order[at])) at = (at + all - 1) % all;
            } else {
                at = (at + d + all) % all;
            }
            const int i = order[at];
            groove_.set_drum(row, i / kSoundCount, i % kSoundCount);
            groove_.hit(kDrums, row, 75);               // hear it
            groove_.release(kDrums, row);
            if (own_sound(row)) show_text("TON SON RESTE");
            return true;
        }
        if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) {   // one by one
            instru_cursor_ = (instru_cursor_ + (on ? 1 : kAllInstruments - 1)) % kAllInstruments;
            try_chosen();
            return true;
        }
        if (key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT) {   // the next family's first (basses, pianos, pads)
            int k, n;
            instru_entry(instru_cursor_, &k, &n);
            const int e = k == kBass ? 0 : k == kPiano ? 1 : 2;
            instru_cursor_ = instru_of(kEngines[(e + (on ? 1 : 2)) % 3], 0);
            try_chosen();
            return true;
        }
        if (key == ENAGA_KEY_OK) {
            end_try();                                   // (taken from the track's own: one step of the undo list)
            if (instru_cursor_ == instru_index(0)) { open_sound(); return true; }   // the one playing: its settings (simon)
            int k, n;
            instru_entry(instru_cursor_, &k, &n);
            // An instrument loaded (another engine, or the same one): the whole track as made,
            // as a 90s synth (simon), only the notes kept.
            Named was;
            name_assigned(was);
            groove_.set_kind(track_, k);
            groove_.reset_strip(track_);
            groove_.clear_knob_mods(track_);             // (STEP + A-D too)
            for (int r = 0; r < kRows; r++)
                for (int p = 0; p < kParamCount; p++) last_turned_[track_][r][p] = groove_.param(track_, r, p);
            if (is_chip(k, n)) {                        // 8 BITS: dry, no echo nor reverb to start with (simon)
                for (int r = 0; r < kRows; r++) groove_.set_param(track_, r, kEcho, 0), groove_.set_param(track_, r, kReverb, 0);
                groove_.set_instrument(track_, n);
                groove_.chip_defaults(track_);          // and its knobs where its family starts them
            }
            if (pad_held_row() >= 0) groove_.pick_instrument(track_, n), show_text(choice_name(track_, n)), hear_held();
            else choose(n);                              // and hear it
            rename_assigned(was);
            return true;
        }
        return key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D;
    }
    // A drum pad's list: every kit's sounds, its own family first (as its row in BATTERIE), then the next ones.
    static int family_of(int i) { return kDrumFamily[i / kSoundCount][i % kSoundCount]; }
    static void drum_order(int row, int *order) {
        int n = 0;
        const int own = kDrumFamily[0][row < 0 ? 0 : row % kRows];
        for (int f = 0; f < kDrumFamilies; f++)
            for (int i = 0; i < int(kKitCount) * int(kSoundCount); i++)
                if (family_of(i) == (own + f) % kDrumFamilies) order[n++] = i;
    }
    int drum_place(int row, const int *order) const {
        const int now = groove_.drum_kit(row) * kSoundCount + groove_.drum_sound(row);
        for (int k = 0; k < int(kKitCount) * int(kSoundCount); k++) if (order[k] == now) return k;
        return 0;
    }
    void draw_instru(enaga::Canvas &canvas) {
        if (track_ == kDrums) {                          // a list, as the instruments': kits, or every kit's drums; IMPORTER under it
            if (kit_open()) { draw_kits(canvas); return; }
            const bool whole = !one_drum();
            const int row = selected_[kDrums], all = whole ? int(kKitCount) : int(kKitCount) * int(kSoundCount);
            int order[int(kKitCount) * int(kSoundCount)];
            drum_order(row, order);
            const int cursor = whole ? groove_.instrument(kDrums) : drum_place(row, order);
            constexpr int kShown = 7;
            const int first = all <= kShown || cursor < 4 ? 0 : cursor > all - 4 ? all - kShown : cursor - 3;
            for (int line = 0; line < kShown && first + line < all; line++) {
                const int i = first + line, y = 32 + line * 10;
                const bool at = i == cursor && !kit_line();
                if (at) canvas.rect(0, y - 2, 128, 11, 15);
                icon(canvas, 2, y - 2, track_icon(kDrums), kIconSize, at ? 0 : 7);
                if (whole) {
                    named(canvas, 16, y, kKitNames[i], at ? 0 : 9);
                } else {
                    const int o = order[i];
                    say(canvas, 16, y, kKitNames[o / kSoundCount], at ? 0 : 6);
                    say(canvas, 70, y, kDrumNames[o / kSoundCount][o % kSoundCount], at ? 0 : 11);
                }
            }
            draw_kit_line(canvas, 102);
            char hint[22] = "{}:";
            if (!whole) {                                  // the family shown: LEFT/RIGHT the next one
                const char *f = tr(kFamilyNames[family_of(order[cursor])]);
                for (int n = 0; f[n] && n < 17; n++) hint[n + 3] = f[n], hint[n + 4] = 0;
            }
            if (now_ < show_until_) say(canvas, 2, 111, shown_, 15);
            else if (kit_line()) band_line(canvas, 2, 111, "OK:MES DOSSIERS");
            else if (whole ? own_sounds() : own_sound(row)) band_line(canvas, 2, 111, whole ? "CLR:OTE TES SONS" : "CLR:OTE TON SON");
            else if (whole) say(canvas, 2, 111, "TOUCHE UN PAD: SON", 9);
            else band_line(canvas, 2, 111, hint);
            return;
        }
        // The list, 8 lines seen, scrolled to keep the cursor in sight.
        const int now = instru_index(0), first = instru_cursor_ < 4 ? 0 :
            instru_cursor_ > kAllInstruments - 5 ? kAllInstruments - 8 : instru_cursor_ - 3;
        for (int line = 0; line < 8; line++) {
            const int i = first + line, y = 32 + line * 10;
            int k, n;
            instru_entry(i, &k, &n);
            const bool at = i == instru_cursor_;
            if (at) canvas.rect(0, y - 2, 128, 11, 15);
            icon(canvas, 2, y - 2, track_icon(k), kIconSize, at ? 0 : (i == now ? 15 : 7));
            named(canvas, 16, y, instru_name(i), at ? 0 : (i == now ? 15 : 9));
            if (i == now) say(canvas, 104, y, "ICI", at ? 0 : 11);
        }
        if (now_ < show_until_) say(canvas, 2, 117, shown_, 15);
        else band_line(canvas, 2, 117, instru_cursor_ == now ? "OK:REGLE {}:FAMILLE" : "OK:PREND {}:FAMILLE");
    }
    // ---- F8 on a voice: its sound. SPLIT: the chosen piece's 4 (A-D) and the whole recording with its 8 cuts (< >
    // moves the chosen one's); KEY: the chosen note's 4 and its sound; LOOPER: the 8 loops, one a line. UP/DOWN:
    // the pad (a pad touched too); OK: record (LOOPER: hear it). A-D turn the chosen pad's own (VOLUME DEBUT FIN
    // HAUTEUR), as a voice pad held on the base screen.
    bool voice_page_key(int key) {
        const int row = selected_[track_];
        if (track_ != kVoice && (key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT)) return true;   // (KEY, LOOPER: nothing; UP/DOWN choose the pad)
        if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) {
            const bool on = key == ENAGA_KEY_DOWN;
            const bool list = loops_list();          // (the LOOPER's list: chosen in it; OK opens it, simon)
            if (list && (import_line() || row == (on ? kRows - 1 : 0))) {   // (under the 8 loops, a line of its own: a folder)
                const bool was = import_line();
                import_at_ = was ? -1 : row;
                if (!was) return true;
                selected_[track_] = on ? 0 : kRows - 1;
                if (!song_clock_.running()) audition(track_, selected_[track_]);
                return true;
            }
            if (list || drum_one_ >= 0) selected_[track_] = (row + (on ? 1 : kRows - 1)) % kRows;
            if (!list) drum_one_ = selected_[track_];   // (all the pads: the chosen one first)
            if (!song_clock_.running()) audition(track_, selected_[track_]);
            return true;
        }
        if (key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT) {   // SPLIT: the chosen piece's cut, earlier or later
            const uint32_t n = groove_.voice_length(0);
            if (n <= 1) { show_text("VIDE: OK ENREGISTRE"); return true; }
            int cut = groove_.split_cut(row);
            if (cut == 0) cut = 1 + int(uint64_t(groove_.slice_start(row, 0)) * 254u / n);
            groove_.set_split_cut(row, cut + (key == ENAGA_KEY_RIGHT ? 1 : -1));
            wave_key_[0] = 0xffffffffu;
            show_value("DECOUPE", row + 1, false);
            if (!song_clock_.running()) audition(track_, row);
            return true;
        }
        if (key == ENAGA_KEY_OK) {
            if (loops_list() && import_line()) {     // F4's recordings, on the folders (simon: from the LOOPER too)
                open_songs();
                songs_page_ = 1, folders_first_ = true;
                show_lives();
            }
            else if (loops_list()) drum_one_ = row;  // its settings, as OK on a sound in any list (simon)
            else if (track_ == kVoice3) audition(track_, row);
            else record_voice();
            return true;
        }
        return key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D;   // (held: long_presses)
    }
    void draw_voice_page(enaga::Canvas &canvas) {
        const int row = selected_[track_];
        if (track_ == kVoice3 && drum_one_ < 0 && pad_held_row() < 0) {   // TOUS: the 8 loops, each its shape and length
            for (int r = 0; r < kRows; r++) {
                const int y = 29 + r * 9;
                const bool at = r == row && !import_line();
                if (at) canvas.rect(0, y - 1, 128, 9, 4);
                const char number[2] = {char('1' + r), 0};
                say(canvas, 2, y, number, at ? 15 : 9);
                const float *data = groove_.heard_frames(kLoopSound + r);
                const uint32_t n = groove_.loop_length(r);
                if (stems_.holds(r)) {                 // a track of a bounced song
                    for (int c = 0; c < 80 && groove_.stem(r); c++) {
                        const int bar = 1 + stems_.wave(r)[c * StemTracks::kWave / 80] * 7 / 255;
                        canvas.rect(12 + c, y + (8 - bar) / 2, 1, bar, at ? 15 : 8);
                    }
                    char what[5];                       // BATT, 4 letters of its name
                    stem_name(r, what, 5, true);
                    if (groove_.stem(r)) canvas.text(128 - 6 * 4, y, what, at ? 15 : 9);
                    else say(canvas, 14, y, stem_says(r), 7);
                    continue;
                }
                if (chanson_here(r)) { say(canvas, 14, y, "CHANSON", at ? 15 : 9); continue; }
                if (n <= 1) { say(canvas, 14, y, "VIDE", 5); continue; }
                for (int c = 0; c < 80; c++) {
                    const uint32_t f = uint32_t(uint64_t(n) * c / 80), e = uint32_t(uint64_t(n) * (c + 1) / 80);
                    const uint32_t by = (e - f) / 16 > 0 ? (e - f) / 16 : 1;
                    float peak = 0.0f;
                    for (uint32_t i = f; i < e; i += by) peak = data[i] > peak ? data[i] : -data[i] > peak ? -data[i] : peak;
                    int bar = int(peak * 8.0f / 0.9f);
                    bar = bar < 1 ? 1 : bar > 8 ? 8 : bar;
                    canvas.rect(12 + c, y + (8 - bar) / 2, 1, bar, at ? 15 : 8);
                }
                char secs[8];
                const uint32_t tenths = n * 10u / uint32_t(ENAGA_SAMPLE_RATE);
                secs[0] = char('0' + (tenths / 10) % 10), secs[1] = '.', secs[2] = char('0' + tenths % 10), secs[3] = 'S', secs[4] = 0;
                say(canvas, 128 - 6 * 4, y, secs, at ? 15 : 9);
            }
            if (import_line()) canvas.rect(0, 101, 128, 9, 4);
            icon(canvas, 1, 102, small_icon("@folder"), 7, import_line() ? 15 : 9);
            say(canvas, 12, 102, "IMPORTER UN DOSSIER", import_line() ? 15 : 9);
            if (now_ < show_until_) say(canvas, 2, 111, shown_, 15);
            else band_line(canvas, 2, 111, import_line() ? "OK:MES DOSSIERS" : "OK:REGLE CLR:EFFACE");
            return;
        }
        if (stem_here()) draw_stem(canvas, row, 30);
        else draw_loop(canvas, row, 30);
        if (track_ == kVoice && groove_.voice_length(0) > 1) {   // SPLIT: its 8 cuts, small marks over the sound
            const uint32_t n = groove_.voice_length(0);
            for (int r = 0; r < kRows; r++)
                canvas.rect(2 + int(uint64_t(groove_.slice_start(r, 0)) * 124 / n), 30 + 44 + 8, 1, 2, r == row ? 15 : 7);
        }
        if (now_ < show_until_) say(canvas, 2, 111, shown_, 15);
        else band_line(canvas, 2, 111, track_ == kVoice ? "{}:DECOUPE OK:REC" : track_ == kVoice3 ? "TRK:TOUS OK:ECOUTE" : "^_:NOTE OK:REC");
    }
    void draw_track(enaga::Canvas &canvas) {
        canvas.rect(0, 18, 128, 110, 0);
        // The pencil: INSTRU (the effects and SON are on A-D's groups); the voices: their sound.
        track_page_ = track_pages() == 3 ? 2 : 3;
        canvas.rect(0, 18, 128, 10, 15);
        const char *head = pencil_two() ? "ETIRER" : pencil_sound() ? "LE SON" : pencil_tape() ? "CASSETTE" : track_page_ == 2 ? "INSTRU" : track_ == kVoice3 ? "LES 8 BOUCLES" : "LE SON";
        if (!kit_open()) say_mid(canvas, 64, 20, head, 0);   // (the import: its own)
        if (pencil_pages() && track_ == kVoice3) draw_three(canvas, "BOUCLES", "ETIRER", "K7", pencil_page_);
        else if (pencil_pages() && track_ == kDrums) draw_three(canvas, "INSTRU", "SON", "ETIRER", drum_page());
        else if (pencil_pages()) draw_pages(canvas, "LE SON", "ETIRER", pencil_page_ == 1);
        if (pencil_sound()) draw_pencil_sound(canvas);
        else if (pencil_two()) {
            draw_pencil_two(canvas, selected_[track_], 30);
            if (now_ < show_until_ || (song_clock_.running() && shape_sound() >= 0 && shapes_.busy(shape_sound()))) canvas.rect(0, 109, 128, 9, 0);   // (its line over the shape's foot)
            if (song_clock_.running() && shape_sound() >= 0 && shapes_.busy(shape_sound())) say(canvas, 2, 111, "PLUS VITE SUR STOP", 15);   // (what is turned is above)
            else if (now_ < show_until_) say(canvas, 2, 111, shown_, 15);
        } else if (pencil_tape()) draw_tape_page(canvas);
        else if (track_page_ == 2) draw_instru(canvas);
        else draw_voice_page(canvas);
    }

    // What a voice's pad plays, before its own DEBUT, FIN: SPLIT its slice, KEY the sound from SON DEBUT, LOOPER its
    // loop. False: nothing recorded.
    // A voice's whole sound (LOOPER: that pad's loop; SPLIT, KEY: the recording).
    bool pad_sound(int track, int row, const float **data, uint32_t *n) {
        const int i = track == kDrums ? row : track == kVoice3 ? kLoopSound + row : kRows + voice_slot(track);
        *data = groove_.heard_frames(i);
        *n = groove_.heard_length(i);
        return *n > 1;
    }
    // What a pad plays of it, as the engine works it out: KEY, LOOPER DEBUT to FIN (-127 to 127: the whole);
    // SPLIT its piece, DEBUT and FIN moving its ends (by up to half the recording), DUREE how much of it.
    void pad_span(int track, int row, int step, uint32_t n, uint32_t *from, uint32_t *to) {
        const float whole = float(n - 1), unit = whole / float(2 * kFineMax);
        int a = groove_.value_at(track, row, kStart, step), b = groove_.value_at(track, row, kEnd, step);
        float f, e;
        if (track == kVoice) {
            f = float(groove_.slice_start(row, 0)) + float(a) * unit;
            e = (row + 1 < kRows ? float(groove_.slice_start(row + 1, 0)) : whole) + float(b) * unit;
            f = f < 0.0f ? 0.0f : f > whole ? whole : f;
            e = e > whole ? whole : e < f ? f : e;
            float keep = groove_.length_units(track, row, step) * 0.0625f;
            keep = keep > 1.0f ? 1.0f : keep < 0.0f ? 0.0f : keep;
            e = f + (e - f) * keep;
        } else {
            if (b < a) { const int c = a; a = b; b = c; }
            f = float(a + kFineMax) * unit;
            e = float(b + kFineMax) * unit;
        }
        *from = uint32_t(f);
        *to = uint32_t(e);
    }
    // A voice's HAUTEUR (-127 to 127: four semitones either way, a correction, Groove::own_tune) in semitones, to the hundredth: "+0.50", "-1.00".
    static void quarters(char *out, int v) {
        int k = 0;
        if (v < 0) out[k++] = '-', v = -v;
        else if (v > 0) out[k++] = '+';
        const int cents = int(Groove::own_tune(v) * 100.0f + 0.5f);
        out[k++] = char('0' + cents / 100);
        out[k++] = '.';
        out[k++] = char('0' + cents / 10 % 10);
        out[k++] = char('0' + cents % 10);
        out[k] = 0;
    }
    // A DEBUT or FIN in seconds (SPLIT: how far it moves the cut, + or -), e.g. "1.25S".
    void seconds(char *out, int track, int row, int v, uint32_t n) {
        const bool moves = track == kVoice;
        const int64_t frames = moves ? int64_t(v) * int64_t(n) / (2 * kFineMax) : int64_t(v + kFineMax) * int64_t(n) / (2 * kFineMax);
        int64_t hundredths = frames * 100 / ENAGA_SAMPLE_RATE;
        int k = 0;
        if (hundredths < 0) out[k++] = '-', hundredths = -hundredths;
        else if (moves && hundredths > 0) out[k++] = '+';
        char digits[8];
        int d = 0;
        int64_t whole = hundredths / 100;
        do { digits[d++] = char('0' + whole % 10); whole /= 10; } while (whole > 0 && d < 4);
        while (d > 0) out[k++] = digits[--d];
        out[k++] = '.';
        out[k++] = char('0' + (hundredths / 10) % 10);
        out[k++] = char('0' + hundredths % 10);
        out[k++] = 'S';
        out[k] = 0;
        (void)row;
    }
    // A voice's pad, as a pad held (and the voice's F8 page) shows it: its 4 own settings (the step's while REC
    // plays), then its whole sound drawn, a bar where it starts and what it plays lit, and its name.
    void draw_loop(enaga::Canvas &canvas, int row, int top) {
        const int track = track_;
        static const char *const kKnob[4] = {"A", "B", "C", "D"};
        const int step = recording_ && song_clock_.running() ? groove_.playhead(track, row) : -1;
        const float *data = nullptr;
        uint32_t n = 0;
        const bool sound = pad_sound(track, row, &data, &n);
        for (int k = 0; k < 4; k++) {
            const int y = top + 1 + k * 10, p = kLoopKnob[k], v = groove_.value_at(track, row, p, step);
            canvas.rect(0, y - 1, 9, 9, 15);
            say(canvas, 2, y, kKnob[k], 0);
            named(canvas, 11, y, kLoopKnobName[k], 15);
            char text[16];
            if ((k == 1 || k == 2) && sound) seconds(text, track, row, v, n);
            else if (k == 3) quarters(text, v);
            else label(text, "", v, false);
            if (k == 0) {
                canvas.rect(62, y + 2, 26, 3, 3);
                canvas.rect(62, y + 2, v * 26 / kDrumGainMax, 3, 15);
            } else if (k < 3) {
                canvas.rect(62, y + 2, 26, 3, 3);
                canvas.rect(62 + (v + kFineMax) * 25 / (2 * kFineMax), y + 1, 1, 5, 15);
            }
            say_right(canvas, 128, y, text, 15);
        }
        const int y = top + 44;
        char name[16];
        if (all_pads()) label(name, "TOUS", 8, false), name[4] = 0;
        else if (track == kVoice3) label(name, "BOUCLE", row + 1, false);
        else if (track == kVoice) label(name, "MORCEAU", row + 1, false);
        else label(name, "NOTE", row + 1, false);
        say(canvas, 2, y, name, 15);
        if (!sound && chanson_here(row) && !all_pads()) {
            say(canvas, 2, y + 12, "CHANSON", 15);
            say(canvas, 2, y + 22, "PAD+REC: LA REFAIRE", 11);
            return;
        }
        if (!sound) {
            say(canvas, 2, y + 12, "VIDE: PAD + REC", 15);
            say(canvas, 2, y + 22, "PUIS PARLE", 11);
            return;
        }
        uint32_t from = 0, to = 0;
        pad_span(track, row, step, n, &from, &to);
        const int a = int(uint64_t(from) * 124 / n), b = int(uint64_t(to) * 124 / n);
        draw_wave(canvas, row, y + 10, data, n, 15, a, b);
        canvas.rect(2 + (a > 123 ? 123 : a), y + 8, 1, 26, 15);    // where it starts: a bar
        if (groove_.param(track, row, kReverse)) say(canvas, 104, y, "<<", 15);
    }


    // ---- F8: the song's recorded sounds: the 8 drums' and the 3 voices'. The arrows choose, OK plays, CLR twice
    // deletes (a drum gets its own sound back; a voice is empty).
    static constexpr int kSoundCountAll = kRows + kVoiceTracks;
    void sounds_key(int key) {
        switch (key) {
        case ENAGA_KEY_UP: case ENAGA_KEY_LEFT: sound_cursor_ = (sound_cursor_ + kSoundCountAll - 1) % kSoundCountAll; hear_sound(); break;
        case ENAGA_KEY_DOWN: case ENAGA_KEY_RIGHT: sound_cursor_ = (sound_cursor_ + 1) % kSoundCountAll; hear_sound(); break;
        case ENAGA_KEY_OK: open_recorded(); break;
        case ENAGA_KEY_CLR: list_clr(); break;   // the one chosen, asked
        default: break;
        }
    }
    void open_recorded() {                       // OK: that sound's screen, where it is set (simon)
        const int i = sound_cursor_;
        open_track(i < kRows ? int(kDrums) : kVoiceTrack[i - kRows]);
        pencil_page_ = i < kRows && groove_.made_length(i) > 1 ? 2 : 0;   // (a drum recorded: SON; its kit's: INSTRU)
        if (i < kRows) drum_one_ = selected_[kDrums] = i;
    }
    void hear_sound() {                          // chosen: heard, the music stopped (as the LOOPER's list)
        if (song_clock_.running()) return;
        if (preview_.active) end_preview();
            if (sound_cursor_ < kRows) groove_.hit(kDrums, sound_cursor_, 80);
            else if (sound_cursor_ - kRows < 2) audition(kVoiceTrack[sound_cursor_ - kRows], 5);
            else {                                     // the LOOPER: its first loop, on or off
                for (int r = 0; r < kRows; r++)
                    if (groove_.loop_length(r) > 1) { audition(kVoice3, r); break; }
            }
    }
    void delete_sound(int which) {
        if (which < kRows) {
            drum_plain(which);
            show_text("SON D'ORIGINE");
        } else {
            const int v = which - kRows;
            if (v == 2) {                              // the LOOPER: its 8 loops
                for (int r = 0; r < kRows; r++) erase_loop(r);
                show_text("BOUCLES VIDES");
                return;
            }
            groove_.set_voice_length(0, v);
            shapes_.reset(kRows + v);
            keeper_.mark(kVoiceFile[v], nullptr, 0);
            show_text("VOIX VIDE");
        }
    }
    void draw_sounds(enaga::Canvas &canvas) {
        canvas.rect(0, 18, 128, 110, 0);
        static const char *const kVoices[kVoiceTracks] = {"SPLIT", "KEY", "LOOPER"};
        for (int i = 0; i < kSoundCountAll; i++) {
            const int y = 20 + i * 8;
            const bool here = i == sound_cursor_;
            if (here) canvas.rect(0, y - 1, 128, 9, 5);
            const bool mine = i < kRows ? groove_.sample_length(i) > 0
                            : i - kRows == 2 ? groove_.any_loop() : groove_.voice_length(i - kRows) > 0;
            icon(canvas, 2, y, small_icon(i < kRows ? "@drum" : "@mic"), 7, here ? 15 : 11);
            say(canvas, 11, y, i < kRows ? drum_name(i) : kVoices[i - kRows], here ? 15 : 11);
            const char *state = i < kRows ? (mine ? "MON SON" : "ORIGINE") : (mine ? "ENREGISTRE" : "VIDE");
            say_right(canvas, 126, y, state, mine ? 15 : 6);
        }
        if (now_ < show_until_) say(canvas, 2, 113, shown_, 15);
        else say(canvas, 2, 113, "OK: REGLER CLR: OTER", 7);
    }

    // ---- undo and redo ----
    // Each state on the list belongs to a block (the music as it was with that block's notes): undoing puts it back
    // into that block, whichever plays now. Two states of different blocks never follow each other as a change: the
    // first one of another block is that block as it was before being touched (history_start_), stepped over.
    void forget_history() {
        pass_ = false;
        mutes_undo_ = kMutesNone;
        if (!history_) return;
        look_part_ = -1;
        start_block_ = -1;
        history_first_ = 0;
        groove_.save_to(history_[0], tempo_);
        history_[0].mutes = 0;
        for (int t = 0; t < kTrackCount; t++) pages_seen_[t] = history_[0].octaves[t];
        groove_.side_knobs(side_of(&history_[0]));
        for (int8_t &ref : loops_ref_) ref = -1;       // (the states before: another song's, maybe of the other groove, whose numbers can be the same)
        keep_autos(0);
        history_block_[0] = int8_t(groove_.block());
        history_start_[0] = true;
        history_clr_[0] = false;
        history_take_[0] = 0;
        history_count_ = 1;
        history_at_ = 0;
        box_song(history_[0], rescue::song_sum(history_[0]));
    }
    // The block the next look compares: the one the last touches were made in.
    int look_block() const { return start_block_ >= 0 ? start_block_ : history_block_[slot_of(history_at_)]; }
    // Before anything is changed in a block the list isn't on (the song went on to it, or it was chosen): what was
    // done in the other one goes on the list, then this block as it is now is set aside, to come back to.
    void follow_block() {
        if (!history_ || groove_.block() == look_block()) return;
        while (look_part_ >= 0) look_some();
        if (history_due_ > 0) check_history(true);
        const int b = groove_.block();
        start_block_ = -1;
        if (b == history_block_[slot_of(history_at_)]) return;   // (back on the list's own block: as the list has it)
        Song &start = history_[kUndo];
        groove_.save_head(start, tempo_, b);
        start.mutes = 0;
        groove_.side_knobs(side_of(&start));
        for (int t = 0; t < kTrackCount; t++) groove_.save_movements(start, t, b);
        for (int m = 0; m < kMelodicCount; m++) groove_.save_pages(start, m, b);
        start_block_ = b;
    }
    // A block replaced whole (pasted, doubled onto): what the list has of it is no longer true, nor what came before.
    void forget_block(int b) {
        if (!history_) return;
        if (look_part_ >= 0 || start_block_ == b || look_block() == b) { forget_history(); return; }
        int last = -1;
        for (int i = 0; i < history_count_; i++) if (history_block_[slot_of(i)] == b) last = i;
        if (last < 0) return;
        if (last >= history_at_) { forget_history(); return; }
        history_first_ = slot_of(last + 1);
        history_at_ -= last + 1;
        history_count_ -= last + 1;
    }
    // Every quarter second: if the music changed (not while a recording goes on: that is kept as one change), the
    // new state goes on the list, the oldest dropped past kUndo; anything undone before is gone.
    // Only after something was touched (a pad, a key, a knob, the transport), once the hands rest (0.15 s, or 1.5 s
    // into a run of touches), and once more a second later (a key held does its thing late): the check reads and
    // compares three songs' worth of memory, which empties the processor's cache under the audio. Every quarter
    // second, as it was, cost the sound a peak each time with nothing to find.
    void touched() {
        if (history_due_ == 0) history_due_since_ = now_;
        history_due_ = 2;
        history_touched_ = now_;
    }
    void check_history(bool at_once = false) {
        if (pass_) { if (!at_once) return; pass_end(); }
        if (!history_) return;
        if (at_once) end_try();
        else if (trying()) return;             // (an instrument only tried: no change)
        if (at_once) {                         // (undo: now, whole)
            look_part_ = -1;
            begin_look();
            while (look_part_ >= 0) look_some();
            return;
        }
        if (look_part_ >= 0) {                 // a look under way: its next piece, a few ms after the last
            if (now_ - look_ms_ >= kSweepMs) look_some();
            return;
        }
        if (history_due_ == 0 || now_ - history_checked_ < 250) return;
        if (history_due_ == 2 && now_ - history_touched_ < 150 && now_ - history_due_since_ < 1500) return;
        if (history_due_ == 1 && now_ - history_touched_ < 1150) return;
        history_checked_ = now_;
        if (recording_ && song_clock_.running()) return;   // (still due: looked at again once the recording ends)
        history_due_--;
        history_due_since_ = now_;
        begin_look();
        look_some();
    }
    // The look in pieces, a few ms apart: all but the movements, then each track's movements (7.7 KB each), each
    // compared with the last state on the list. Whole, it read and compared 180 KB at once: the processor's cache
    // emptied under the audio, a peak a little after each touch. Written straight into the list's next place (no
    // copy), unless there is something to redo there (then into now_song_, copied if it differs).
    void begin_look() {
        look_adds_ = start_block_ >= 0 ? 2 : 1;           // (another block: how it was, then how it is)
        look_into_ = history_count_ > history_at_ + 1 ? &now_song_ : &history_[slot_of(history_at_ + look_adds_)];
        look_part_ = 0;
        look_differs_ = look_force_;
        look_sum_ = 0;
    }
    void look_some() {
        Song &into = *look_into_;
        const Song &last = start_block_ >= 0 ? history_[kUndo] : history_[slot_of(history_at_)];
        const int block = look_block();
        look_ms_ = now_;
        if (look_part_ == 0) {
            groove_.save_head(into, tempo_, block);
            if (into.mutes != mutes_seen_) mutes_seen_ = into.mutes, changes_++;   // (a mute: kept on the card, never undone)
            into.mutes = 0;
            // The octave page shown on a pad or a piano is a view: kept on the card, never a change to undo.
            int8_t shown[kTrackCount];
            for (int t = 0; t < kTrackCount; t++) {
                shown[t] = into.octaves[t];
                if (!groove_.by_pages(t)) continue;
                if (shown[t] != pages_seen_[t]) pages_seen_[t] = shown[t], changes_++;
                into.octaves[t] = last.octaves[t];
            }
            constexpr uint32_t from = __builtin_offsetof(Song, movements), to = from + sizeof(Song::movements);
            const uint8_t *a = reinterpret_cast<const uint8_t *>(&into), *b = reinterpret_cast<const uint8_t *>(&last);
            look_differs_ = look_force_ || !same_bytes(a, b, from) || !same_bytes(a + to, b + to, rescue::kPages - to);
            for (int t = 0; t < kTrackCount; t++) into.octaves[t] = shown[t];
            groove_.side_knobs(side_of(&into));
            if (!look_differs_) look_differs_ = !same_bytes(side_of(&into), side_of(&last), Groove::kSideKnobs);
            if (!look_differs_) look_differs_ = groove_.auto_serial() != autos_at_[slot_of(history_at_)] || groove_.loops_serial() != loops_at_[slot_of(history_at_)];
        } else if (look_part_ <= kTrackCount) {
            const int t = look_part_ - 1;
            groove_.save_movements(into, t, block);
            if (!look_differs_) look_differs_ = !same_bytes(into.movements[t], last.movements[t], sizeof into.movements[t]);
        } else {                               // the octave pages
            const int m = look_part_ - 1 - kTrackCount;
            groove_.save_pages(into, m, block);
            if (!look_differs_) look_differs_ = !same_bytes(into.pages[m], last.pages[m], sizeof into.pages[m]);
        }
        look_sum_ += rescue::song_part(into, look_part_);
        if (++look_part_ < rescue::kParts) return;
        look_part_ = -1;
        if (!look_differs_) return;
        // A change: on the list (full: the oldest goes, a ring with two places kept free for the next look).
        for (int i = look_adds_; i > 0; i--) {
            const int was = slot_of(history_at_);
            if (mutes_undo_ == kMutesBack || history_at_ < mutes_at_ || (mutes_at_ == 0 && history_at_ + 1 > kUndo - 3)) mutes_undo_ = kMutesNone;   // (gone with what FUNC + OK had, or the oldest)
            else if (history_at_ + 1 > kUndo - 3) mutes_at_--;
            if (history_at_ + 1 > kUndo - 3) history_first_ = (history_first_ + 1) % kUndo;
            else history_at_++;
            const int now = slot_of(history_at_);
            history_block_[now] = int8_t(block);
            history_start_[now] = i == 2;
            history_clr_[now] = false;
            history_take_[now] = 0;
            if (i == 2) copy_bytes(&history_autos_[now], &history_autos_[was], sizeof history_autos_[now]), autos_at_[now] = autos_at_[was], loops_at_[now] = loops_at_[was], loops_ref_[now] = loops_ref_[was];
            else keep_autos(now);
            if (i == 2) copy_bytes(&history_[now], &history_[kUndo], sizeof(Song)), copy_bytes(side_of(&history_[now]), side_of(&history_[kUndo]), Groove::kSideKnobs);
        }
        if (look_into_ == &now_song_) {
            copy_bytes(&history_[slot_of(history_at_)], &now_song_, sizeof now_song_);
            copy_bytes(side_of(&history_[slot_of(history_at_)]), side_of(&now_song_), Groove::kSideKnobs);
        }
        start_block_ = -1;
        history_count_ = history_at_ + 1;
        box_song(history_[slot_of(history_at_)], look_sum_);
        changes_++;
    }
    // GLOBAL's automations on their own loop, with each state of the list (8 KB: told apart by their number).
    void keep_autos(int slot) {
        copy_bytes(&history_autos_[slot], &groove_.autos(), sizeof history_autos_[slot]);
        autos_at_[slot] = groove_.auto_serial();
        keep_loops(slot);
    }
    // The tracks' (33 KB): a copy only for a state that changed them, its memory taken the first time it is needed.
    void keep_loops(int slot) {
        loops_at_[slot] = groove_.loops_serial();
        loops_ref_[slot] = -1;                         // (none)
        if (!groove_.loops_used()) return;
        for (int s = 0; s < kUndo; s++) if (s != slot && loops_at_[s] == loops_at_[slot] && loops_ref_[s] >= 0) { loops_ref_[slot] = loops_ref_[s]; return; }
        for (int i = 0; i < kUndo; i++) {
            bool used = false;
            for (int s = 0; s < kUndo; s++) used = used || loops_ref_[s] == i;
            if (used) continue;
            if (!loops_pool_[i]) loops_pool_[i] = new (std::nothrow) Groove::Loops;
            if (!loops_pool_[i]) { loops_ref_[slot] = -2; return; }   // (no memory: that state leaves them as they are)
            const uint8_t *const from = reinterpret_cast<const uint8_t *>(&groove_.loops());
            uint8_t *const to = reinterpret_cast<uint8_t *>(loops_pool_[i]);
            for (uint32_t at = 0; at < sizeof(Groove::Loops); at += 8192) {
                const uint32_t left = sizeof(Groove::Loops) - at;
                copy_bytes(to + at, from + at, left < 8192 ? left : 8192);
                render_pending();
            }
            loops_ref_[slot] = int8_t(i);
            return;
        }
    }
    const Groove::Loops *loops_of(int slot) const { return loops_ref_[slot] >= 0 ? loops_pool_[loops_ref_[slot]] : nullptr; }
    int slot_of(int at) const { return (history_first_ + at) % kUndo; }
    // The knobs kept beside the song (Groove::side_knobs), with each state of the list and the look under way.
    int8_t *side_of(const Song *s) { return history_side_[s == &now_song_ ? kUndo + 1 : int(s - history_)]; }
    void flip_take() {                                 // the last take's pad as it was before it, or again as after
        const int row = takes_.spare_row();
        const float now = loop_tempo(row);
        takes_.flip();
        loop_made(row, spare_tempo_ < 0.0f ? -spare_tempo_ : spare_tempo_, spare_tempo_ > 0.0f);
        spare_tempo_ = now;
        flip_shape_ = !flip_shape_;                    // (the sound changes a little later: take_kept)
    }
    void undo(int by) {
        end_touches();
        if (history_) check_history(true);     // what was just done is on the list first
        if (undo_mutes(by) || !history_) return;
        int at = history_at_;                  // (a block's start is no change: stepped over)
        if (by < 0) while (at > 0 && history_start_[slot_of(at)]) at--;
        else while (at + 1 < history_count_ && history_start_[slot_of(at + 1)]) at++;
        const int to = at + by;
        if (to < 0 || to >= history_count_) { show_text(by < 0 ? "RIEN A ANNULER" : "RIEN A REFAIRE"); return; }
        history_at_ = to;
        start_block_ = -1;
        const int cleared = by < 0 ? slot_of(at) : slot_of(to);   // a CLR undone, or done again: with what Song doesn't hold
        changes_++;                            // (the song kept on the card follows)
        int tempo = tempo_;
        const int block = history_block_[slot_of(to)];
        int page[kTrackCount];
        for (int t = 0; t < kTrackCount; t++) page[t] = groove_.octave(t);
        groove_.load_from(history_[slot_of(to)], &tempo, block);
        groove_.set_side_knobs(side_of(&history_[slot_of(to)]));
        if (groove_.auto_serial() != autos_at_[slot_of(to)]) groove_.restore_autos(history_autos_[slot_of(to)], autos_at_[slot_of(to)]);
        if (const int s = slot_of(to); groove_.loops_serial() != loops_at_[s] && loops_ref_[s] != -2) groove_.restore_loops(loops_of(s), loops_at_[s]);
        if (history_clr_[cleared] && clr_kept_) groove_.load_beside(by < 0 ? clr_kept_[cleared].before : clr_kept_[cleared].after, block), shapes_back(clr_kept_[cleared], by < 0), clocks_back(clr_kept_[cleared], by < 0);
        for (int t = 0; t < kTrackCount; t++) if (groove_.by_pages(t)) groove_.set_octave(t, page[t]);   // (the octave page shown stays)
        box_song(history_[slot_of(to)], rescue::song_sum(history_[slot_of(to)]));
        set_tempo(tempo);
        for (int t = 0; t < kTrackCount; t++)
            for (int r = 0; r < kRows; r++)
                for (int p = 0; p < kParamCount; p++) last_turned_[t][r][p] = groove_.param(t, r, p);
        char what[22] = "BLOC 1 ANNULE";        // (said when it isn't the block heard)
        if (by > 0) copy_bytes(what + 7, "REFAIT", 7);
        what[5] = char('1' + block);
        instru_cursor_ = instru_index(0);      // (F8: the list on the instrument back)
        show_text(block != groove_.block() ? what : what + 7);
        const int made = history_take_[cleared];       // (the LOOPER's last take: its sound too)
        if (made == 0) return;
        if (made > 0 && (made & kEmptied)) {           // (or its loop emptied)
            if (takes_.can_flip(made & ~kEmptied, by < 0)) flip_take(), show_text(by < 0 ? "BOUCLE REVENUE" : "BOUCLE EFFACEE");
            else show_text("NOTES SEULEMENT");
            return;
        }
        const int take = made;
        if (takes_.can_flip(take < 0 ? -take : take, by < 0)) flip_take(), show_text(take < 0 ? (by < 0 ? "COUCHE ENLEVEE" : "COUCHE REMISE") : (by < 0 ? "PRISE ENLEVEE" : "PRISE REMISE"));
        else show_text(take < 0 ? "COUCHE GARDEE" : "NOTES SEULEMENT");   // (an older one: only the last one's sound is kept)
    }
    // What a CLR changed that Song doesn't hold, before and after.
    struct ClrKept { Groove::Beside before, after; Shapes::Kept shapes, shapes_after; int clocks[2], clocks_after[2]; };   // (clocks: HORLOGE OUT, IN)
    // Something cleared (CLR, A-D held): `act` does it, one step of the undo list by itself, whole (what Song doesn't hold
    // too), then the box at the bottom says what went and how to get it back.
    // The state as it is now on the undo list, with what Song doesn't hold: as it was (`clr_before_`) and as it is.
    void keep_beside(const Shapes::Kept &shapes, const int *clocks) {
        look_force_ = true;
        check_history(true);
        look_force_ = false;
        if (!clr_kept_ || !history_) return;
        const int now = slot_of(history_at_);
        history_clr_[now] = true;
        copy_bytes(&clr_kept_[now].before, &clr_before_, sizeof clr_before_);
        groove_.save_beside(&clr_kept_[now].after, -1);
        clr_kept_[now].shapes = shapes, clr_kept_[now].shapes_after = shapes_.kept();
        for (int i = 0; i < 2; i++) clr_kept_[now].clocks[i] = clocks[i], clr_kept_[now].clocks_after[i] = clock_ms_[i];
    }
    // The simple mode: knobs recorded, from the first one turned to REC off, are one thing on the list (FUNC takes it all off).
    bool pass_ = false;
    uint32_t pass_at_ = 0;
    void pass_begin() {
        if (pass_ || !clr_kept_ || !history_) return;
        check_history(true);
        groove_.save_beside(&clr_before_, -1);
        pass_ = true;
    }
    void pass_end() {
        if (!pass_) return;
        pass_ = false;
        end_touches();
        keep_beside(shapes_.kept(), clock_ms_);
    }
    template <class Act> void clearing(const char *what, const char *more, Act act) {
        end_touches();                                 // (REC on: the hand no longer writes it)
        follow_block();
        check_history(true);
        if (clr_kept_) groove_.save_beside(&clr_before_, -1);
        const Shapes::Kept shapes = shapes_.kept();
        const int clocks[2] = {clock_ms_[0], clock_ms_[1]};
        act();
        keep_beside(shapes, clocks);
        said(what, more, true);
    }
    // HORLOGE OUT and IN: only if this CLR changed them.
    void clocks_back(const ClrKept &k, bool before) {
        if (k.clocks[0] == k.clocks_after[0] && k.clocks[1] == k.clocks_after[1]) return;
        for (int i = 0; i < 2; i++) clock_ms_[i] = before ? k.clocks[i] : k.clocks_after[i];
        song_clock_.set_early(clock_ms_[0], clock_ms_[1]), keep_small(kSmallClock);
    }
    // ETIREMENT, TRANSPOSE and MODE: only those this CLR changed.
    void shapes_back(const ClrKept &k, bool before) {
        for (int i = 0; i < Shapes::kSounds; i++) {
            const Shapes::Set &a = k.shapes.set[i], &b = k.shapes_after.set[i], &to = before ? a : b;
            if (!Shapes::same(a, b)) shapes_.set(i, to);
        }
    }
    // The box at the bottom of any screen: up to three short lines, 2.5 s or until a key.
    void said(const char *one, const char *two, bool undoable) {
        if (simple()) { show_text(undoable ? "FUNC+CLR: ANNULER" : two); return; }
        note_[0] = one, note_[1] = two, note_[2] = undoable ? "FUNC+CLR: ANNULER" : nullptr;
        note_until_ = now_ + 2500;
        show_until_ = now_;
    }
    void draw_box(enaga::Canvas &canvas) {
        const char *line[3];
        int n = 0;
        if (clr_down_ && !clr_used_ && !clr_long_) {   // CLR down: what once and held do here, and with something else
            const bool list = clr_list_here(), tape = tape_here() && mode_ == kPlaying;
            if (autos_shown()) {
                line[0] = autos_ == 1 ? "*CETTE LIGNE" : "*CE REGLAGE", line[1] = autos_ == 1 ? "=LES 8 LIGNES" : "=TOUTE LA LIGNE", line[2] = "+BOUTON: OTE SON $";
                n = 3;
            } else {
            line[n++] = tape ? "*VIDE LA BOUCLE" : list && track_ == kDrums ? "*TES SONS OTES" : list && loops_list() ? "*VIDE LA BOUCLE" : list && clr_bank_ < 0 ? "OTE CE QU'ON VOIT:" : piano_here() && piano_pad_ >= 0 ? "*CE PAD" : clr_bank_ >= 0 ? "*DERNIER BOUTON" : picked() ? "*LA NOTE" : "*LA LIGNE";
            if (!tape) line[n++] = list ? "=PISTE PAR DEFAUT" : clr_bank_ >= 0 ? "=LES 4: DEFAUT" : "=LA MESURE";
            line[n++] = track_ == kVoice3 && !song_owner() ? "+PAD: VIDE SA BOUCLE" : clr_bank_ < 0 && !list ? "+BOUTON, PAD OU STEP" : list && clr_bank_ < 0 ? "+PAD: LE SIEN" : "+BOUTON: OTE SON $";
            }
        } else if (now_ < note_until_) {
            for (const char *l : note_) if (l) line[n++] = l;
        }
        if (n == 0) return;
        const int top = 124 - n * 9;
        canvas.rect(0, top - 3, 128, 131 - top, 15);
        canvas.rect(1, top - 2, 126, 129 - top, 0);
        for (int i = 0; i < n; i++) say_pressed(canvas, 4, top + 1 + i * 9, line[i], i == 0 ? 15 : 11, i == 0 ? 15 : 11);
    }

    // The songs' screen keys: the arrows move, OK opens, CLR deletes the song the arrows are on (asked first).
    void songs_key(int key) {
        if (func_ && songs_page_ != 1 && (key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT)) {   // FUNC with them: as FUNC and the arrows (simon)
            if (paste_ask_) { paste_ask_ = false; copy_asked_ = 0; show_text("ANNULE"); return; }   // (never an answer to what to paste)
            key = key == ENAGA_KEY_SELECT_RIGHT ? ENAGA_KEY_RIGHT : ENAGA_KEY_LEFT;
        }
        if (key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT) {   // the 2 keys under the screen: page 1 songs, page 2 banks and recordings
            laying_ = kLayNone;
            turn_song_tab(key == ENAGA_KEY_SELECT_RIGHT ? 1 : -1);
            stop_preview();
            live_pick_ = false;
            if (songs_page_ == 1) show_lives();
            return;
        }
        if (songs_page_ == 1) {                            // the recordings (up, down); the banks: the arrows on page 1
            if (laying_ != kLayNone) { where_key(key); return; }
            if (key == ENAGA_KEY_PUSH_VALUE) { write_take(); return; }
            if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) {
                if (const int n = list_count()) live_cursor_ = (live_cursor_ + n + (key == ENAGA_KEY_UP ? -1 : 1)) % n;
                live_pick_ = false;
                stop_preview();
                live_start_ = 0;
            } else if (key == ENAGA_KEY_OK) {             // hear it (again: stop)
                if (preview_on_) stop_preview(); else start_preview();
            } else if (key == ENAGA_KEY_CLR) {
                list_clr();
            }
            return;
        }
        if (kid_list()) {                                  // the child's morceaux: opened as a copy, never changed here
            const bool step = key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kBankSlots, side = key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT;
            if (step) song_cursor_ = song_cursor_ / kBankSlots * kBankSlots + key - ENAGA_KEY_STEP1;
            if (step || key == ENAGA_KEY_OK || (func_ && side)) { adopt(song_cursor_); return; }
            if (func_ ? key != ENAGA_KEY_UP : key == ENAGA_KEY_CLR || key == ENAGA_KEY_PUSH_VALUE) { show_text("MODE SIMPLE:OK COPIE"); return; }
        }
        if (paste_ask_) {                                  // FUNC + DOWN asked: < NOTES, > REGLAGES, DOWN TOUT; another key: no
            const int mode = key == ENAGA_KEY_LEFT ? kPasteNotes : key == ENAGA_KEY_RIGHT ? kPasteSettings : key == ENAGA_KEY_DOWN ? kPasteAll : -1;   // (simon: DOWN, as it was asked)
            if (mode < 0) { paste_ask_ = false; copy_asked_ = 0; show_text("ANNULE"); return; }
            if (ask_copy(clip_song_, song_cursor_, mode)) paste_ask_ = false;
            return;
        }
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kBankSlots) { open_chosen(song_cursor_ / kBankSlots * kBankSlots + key - ENAGA_KEY_STEP1); return; }
        if (func_) {   // the same as everywhere (simon): FUNC + UP copies, DOWN pastes, < > doubles onto the next / last one
            switch (key) {
            case ENAGA_KEY_UP: clip_song_ = song_cursor_, clip_morceau_ = true; show_value("COPIE", slot_number(song_cursor_), false); break;
            case ENAGA_KEY_DOWN:
                if (clip_song_ < 0 || (!has_song_[clip_song_] && clip_song_ != slot())) { show_text("RIEN A COLLER"); break; }
                if (clip_song_ == song_cursor_) { show_text("AUTRE MORCEAU"); break; }
                if (clip_song_ >= kSlots && clip_song_ < kChainFirst) { adopt(clip_song_, song_cursor_); break; }
                paste_ask_ = true;
                copy_asked_ = 0;
                break;
            case ENAGA_KEY_LEFT:
            case ENAGA_KEY_RIGHT: {
                if (!has_song_[song_cursor_] && song_cursor_ != slot()) { show_text("RIEN A COLLER"); break; }
                const int to = (song_cursor_ + (key == ENAGA_KEY_RIGHT ? 1 : kSlots - 1)) % kSlots;
                if (ask_copy(song_cursor_, to, kPasteAll)) song_cursor_ = to;
                break;
            }
            default: break;
            }
            return;
        }
        switch (key) {
        case ENAGA_KEY_UP: list_move(-1); break;   // (a list, two columns of 8)
        case ENAGA_KEY_DOWN: list_move(1); break;
        case ENAGA_KEY_LEFT: list_move(-8); break;
        case ENAGA_KEY_RIGHT: list_move(8); break;
        case ENAGA_KEY_PUSH_VALUE: write_song(song_cursor_); break;
        case ENAGA_KEY_OK: open_chosen(song_cursor_); break;
        case ENAGA_KEY_CLR: list_clr(); break;
        default: break;
        }
    }
    // A song copied (FUNC + UP) pasted onto another (FUNC + DOWN), as it is when asked (the open one set aside in RAM), written once
    // the music is stopped: all of it (its files one per update, the screen showing how far), its NOTES only (steps, movements, blocks, DECALE) or its REGLAGES only (instruments, sounds, every
    // setting): the other part the target's own (an empty song's, as made). A partial paste ends in the target, opened.
    // Onto a song already there, the same key a second time to be sure. true: started.
    enum { kPasteAll, kPasteNotes, kPasteSettings };
    bool ask_copy(int from, int to, int mode) {
        if (from < 0 || from == to || copy_busy()) return false;
        if ((has_song_[to] || (!songs_known_ && taken(to))) && !(copy_asked_ == to + 1 && copy_asked_mode_ == mode && now_ - copy_asked_at_ < 3000)) {
            copy_asked_ = to + 1;
            copy_asked_mode_ = mode;
            copy_asked_at_ = now_;
            show_text("ENCORE: ECRASER");
            return false;
        }
        copy_asked_ = 0;
        const bool playing = song_clock_.running();
        if (from == slot()) {                          // (what is heard now, all of it: the files wait for STOP)
            if (!set_aside(mode)) { show_text("MEMOIRE PLEINE"); return false; }
        } else if (mode != kPasteAll) {                // (its settings and notes are read from its file: today's only)
            Song *other = reinterpret_cast<Song *>(file_);
            if (!read_slot_bytes(from, kSongFile, other, sizeof(Song)) || other->magic != kSongMagic || other->version != kSongVersion) {
                show_text("OUVRE-LE UNE FOIS");
                return true;
            }
        }
        keeper_.retry();
        copy_from_ = from;
        copy_to_ = to;
        copy_mode_ = mode;
        copy_state_ = kCopyWaits;
        copy_left_ = kCopyFiles;
        copy_failed_ = false;
        copy_filled_ = false;
        if (playing) { char t[24]; copy_waits_text(t); show_text(t); }
        return true;
    }
    // A child's morceau for the whole app (simon): a copy of it among the 64, on the first free place unless one is said, opened at once
    // and made over (adopted): 2 bars of 16 at the tempo shown. The child's own is only read.
    int adopt_ = -1;
    void adopt(int from, int to = -1) {
        if (!song_here(from)) { show_text("MORCEAU VIDE"); return; }
        if (copy_busy()) return;
        if (to < 0) {
            to = 0;
            while (to < kSlots && taken(to)) to++;
            if (to == kSlots) { show_text("PAS DE PLACE"); return; }
        }
        if (!sure(from, "ENCORE: OUVRIR")) return;
        if (!ask_copy(from, to, kPasteAll)) return;
        chain_leave();
        song_clock_.stop();
        recording_ = false;
        adopt_ = to;
    }
    void adopted() {                                       // (open_slot: just read, nothing heard yet)
        groove_.twice_as_many_steps();
        for (int r = 0; r < kRows; r++)
            if (const float at = loop_tempo(r); at != 0.0f && !stems_.holds(r)) stems_.set_loop(groove_, r, at < 0.0f ? -2.0f * at : 2.0f * at, at > 0.0f);
        loop_bases();
        keep_small(kSmallStems);
        forget_history();
        for (int t = 0; t < kTrackCount; t++)
            for (int r = 0; r < kRows; r++)
                for (int p = 0; p < kParamCount; p++) last_turned_[t][r][p] = groove_.param(t, r, p);
        changes_++;
        keep_song();
    }
    // Asked, and not all done yet: one paste at a time, and the two songs in it stay as they are until then.
    bool copy_busy() {
        if (copy_state_ == kNoCopy) return false;
        show_text("STOP: LA COPIE FINIT");
        return true;
    }
    void copy_waits_text(char *t) const {              // "COPIE EN 21 AU STOP"
        label(t, "COPIE EN", slot_number(copy_to_), false);
        int n = 0;
        while (t[n]) n++;
        t[n++] = ' ';
        for (const char *s = tr("AU STOP"); *s; s++) t[n++] = *s;
        t[n] = 0;
    }
    // The open song into aside_, as its files would be now. A block that changes under way (audio()) would mix two of them:
    // taken again. false: no memory for it.
    bool set_aside(int mode) {
        constexpr auto up = Aside::padded;
        const uint32_t room = up(sizeof(Song)) + up(groove_.block_bytes()) + up(Groove::strip_bytes()) + up(Groove::synth_bytes()) + up(groove_.ext_file_bytes()) +
                              up(Groove::pads_bytes()) + up(sizeof(Groove::Autos)) + up(sizeof(Groove::Loops)) + up(sizeof(Shapes::Kept)) + up(Groove::nudge_bytes()) + up(Groove::knob_bytes()) +
                              up(sizeof(Assigned)) + up(sizeof(StemRef)) + up(sizeof chanson_);
        if (!aside_.begin(room)) return false;
        uint32_t serial;
        do {
            serial = groove_.blocks_serial();
            aside_.forget_pieces();
            groove_.save_to(*reinterpret_cast<Song *>(aside_.put(kSongFile, sizeof(Song))), tempo_);
            render_pending();
            groove_.strip_flush();
            aside_put(kStripFile, groove_.strip_memory(), Groove::strip_bytes());
            render_pending();
            groove_.synth_flush();
            aside_put(kSynthFile, groove_.synth_memory(), Groove::synth_bytes());
            render_pending();
            groove_.ext_flush();
            aside_put(kDrumFile, groove_.ext_memory(), groove_.ext_file_bytes());
            groove_.flush_block();                     // (its header; the patterns are in place)
            aside_put(kBlocksFile, groove_.block_memory(), groove_.blocks_used() ? groove_.block_bytes() : 0);
            aside_put(kPadsFile, groove_.pads_memory(), Groove::pads_bytes());
            aside_put(kAutosFile, &groove_.autos(), sizeof(Groove::Autos));
            render_pending();
            aside_put(kLoopsFile, &groove_.loops(), groove_.loops_used() ? sizeof(Groove::Loops) : 0);
            aside_put(kNudgeFile, groove_.nudge_memory(), Groove::nudge_bytes());
            aside_put(kKnobFile, groove_.knob_memory(), Groove::knob_bytes());
        } while (groove_.blocks_serial() != serial);
        aside_put(Shapes::kFile, &shapes_.kept(), sizeof(Shapes::Kept));
        aside_put(kAssignFile, &assigned_, sizeof assigned_);
        aside_put(kStemFile, &stems_.ref(), stems_.kept() ? sizeof(StemRef) : 0);
        aside_put(kChansonFile, chanson_, chanson_[0] ? sizeof chanson_ : 0);
        return mode == kPasteNotes || aside_.take_sounds(keeper_);
    }
    void aside_put(const char *name, const void *data, uint32_t bytes) {
        if (uint8_t *const to = aside_.put(name, bytes)) copy_bytes(to, data, bytes);
    }
    // A file of the song copied, read whole: from aside_, else from its folder.
    bool read_copied(const char *name, void *data, uint32_t bytes) {
        const Aside::Piece *const p = aside_.find(name);
        if (!p) return read_slot_bytes(copy_from_, name, data, bytes);
        if (p->bytes != bytes) return false;
        copy_bytes(data, p->data, bytes);
        return true;
    }
    static const char *copy_file(int i) {
        if (i == 0) return kSongFile;
        if (i <= 3) return kVoiceFile[i - 1];
        if (i <= 3 + kRows) return kLoopFile[i - 4];
        if (i == 4 + 2 * kRows) return Shapes::kFile;
        if (i > 4 + 2 * kRows && i <= 4 + 2 * kRows + Shapes::kSounds) return Shapes::file(i - 5 - 2 * kRows);
        if (i == kCopyFiles - 1) return kSynthFile;
        if (i == kCopyFiles - 6) return kNudgeFile;
        if (i == kCopyFiles - 7) return kKnobFile;
        if (i == kCopyFiles - 8) return kPadsFile;
        if (i == kCopyFiles - 9) return kAssignFile;
        if (i == kCopyFiles - 10) return kStemFile;
        if (i == kCopyFiles - 11) return kAutosFile;
        if (i == kCopyFiles - 12) return kLoopsFile;
        if (i == kCopyFiles - 4) return kStripFile;
        if (i == kCopyFiles - 5) return kChansonFile;
        if (i == kCopyFiles - 2) return kDrumFile;
        if (i == kCopyFiles - 3) return kBlocksFile;
        return sound_file_name(i - 4 - kRows);
    }
    // Which part a file is: 0 both (the song, SYNTHESE's and PISTE's lanes: values and movements), else a paste's mode.
    static int copy_part(int i) {
        if (i == 0 || i == kCopyFiles - 1 || i == kCopyFiles - 4 || i == kCopyFiles - 7 || i == kCopyFiles - 9) return 0;
        if (i == kCopyFiles - 6 || i == kCopyFiles - 2 || i == kCopyFiles - 3 || i == kCopyFiles - 8 || i == kCopyFiles - 11 || i == kCopyFiles - 12) return kPasteNotes;   // (PADS.BIN: with the blocks, as their GAMME)
        return kPasteSettings;
    }
    // Each full pass, only while the music is stopped (simon: no card write while playing; PLAY again: the rest at the next STOP).
    void copy_some() {
        if (copy_state_ == kNoCopy || quiet_from_ != 0 || (copy_state_ == kCopyWaits && !copy_ready()) || song_clock_.running() || shelf_waits()) return;
        if (copy_state_ == kCopyWaits) {
            if (copy_to_ == slot()) {                  // onto the open song: it is kept as it is, then what the paste brings
                keep_song();
                if (copy_mode_ != kPasteNotes) keeper_.forget();             // (its recorded sounds: replaced)
                else if (keeper_.pending() && !keeper_.failed()) return;
            }
            if (copy_mode_ == kPasteAll) save_slot_bytes(copy_to_, kSongFile, nullptr, 0);   // (its song file last: cut short, no song rather than a mix)
            copy_state_ = kCopying;
        }
        while (copy_left_ > 0) {                       // (a file a turn; those of the other part skipped)
            const int i = (kCopyFiles - copy_left_ + 1) % kCopyFiles;
            const bool want = copy_mode_ == kPasteAll || copy_part(i) == copy_mode_;
            if (want) copy_one(copy_file(i), i == 0);
            --copy_left_;
            if (copy_left_ == 0) break;
            if (want) { say_part("COPIE", 100 * (kCopyFiles - copy_left_) / kCopyFiles, 300); return; }
        }
        const bool opens = copy_mode_ != kPasteAll || copy_to_ == slot();
        if (copy_state_ == kCopying) {
            copy_state_ = kCopied;                     // (the sounds changed since the paste may go to the card now)
            if (!copy_failed_ && copy_mode_ == kPasteAll) has_song_[copy_to_] = true;
            if (opens) return;
        }
        if (opens && !copy_failed_) {                  // (the open song's sounds first: another one opens)
            if (copy_to_ != slot() && keeper_.pending() && !keeper_.failed()) return;
            has_song_[copy_to_] = true;
            if (!read_ahead(copy_to_)) return;         // (its files into RAM first, the screen saying how far)
            if (copy_mode_ == kPasteAll) copy_title(copy_from_, copy_to_);
            finish_paste();
        } else if (copy_failed_) {
            show_text("COPIE RATEE: CARTE");
        } else {
            copy_title(copy_from_, copy_to_);
            show_value("COPIE EN", slot_number(copy_to_), false);
        }
        const int opened = copy_failed_ ? -1 : adopt_;
        if (copy_failed_) adopt_ = -1;
        copy_state_ = kNoCopy;
        aside_.drop();
        if (opened >= 0) choose_slot(opened);
    }
    // The recorded sounds set aside too, a millisecond a pass while the music plays. One of them recorded again before that (or
    // just after: a take is laid over half a second): said, nothing is written.
    bool copy_ready() {
        if (!aside_.on() || !aside_.sounds()) return true;
        if (copy_filled_ && now_ - copy_filled_at_ > 600) return true;
        const uint32_t from = enaga::ms(), most = song_clock_.running() ? 1 : 4;
        while (!copy_filled_ && enaga::ms() - from < most) {
            if (aside_.fill()) copy_filled_ = true, copy_filled_at_ = now_;
            render_pending();
        }
        if (!aside_.spoiled(keeper_)) return false;
        copy_state_ = kNoCopy;
        aside_.drop();
        show_text("COPIE RATEE: REFAIS");
        return false;
    }
    void copy_one(const char *name, bool needed) {
        const Aside::Piece *const p = aside_.find(name);
        const bool done = p ? save_slot_bytes(copy_to_, name, p->data, p->bytes)
                            : copy_slot_file(copy_from_, copy_to_, name, file_, sound_file_bytes() + 1);
        if (!done && (p || needed)) copy_failed_ = true;   // (a sound the song doesn't have is no failure)
    }
    // The sounds that wait must not replace the files a paste still reads.
    bool copy_reads_open() const { return aside_.on() && copy_state_ != kNoCopy && copy_state_ != kCopied; }
    // The paste's end: the target opened (its files read again), and with a partial paste the other song's part put in
    // over it (the song, SYNTHESE's and PISTE's lanes), kept.
    static void copy_notes(Song &to, const Song &from) {
#define EASYDAW_NOTES(f) __builtin_memcpy(&to.f, &from.f, sizeof to.f)
        EASYDAW_NOTES(rows); EASYDAW_NOTES(movements); EASYDAW_NOTES(lengths); EASYDAW_NOTES(steps_per_bar);
        EASYDAW_NOTES(master_movements); EASYDAW_NOTES(volume_movements); EASYDAW_NOTES(pan_movements);
        EASYDAW_NOTES(eq_movements); EASYDAW_NOTES(mute_set); EASYDAW_NOTES(mute_on); EASYDAW_NOTES(tone_movements);
        EASYDAW_NOTES(counts); EASYDAW_NOTES(stretches); EASYDAW_NOTES(more_master_movements); EASYDAW_NOTES(voice_tone_movements);
        EASYDAW_NOTES(pages);
#undef EASYDAW_NOTES
    }
    void paste_lanes(int8_t *mine, const char *name, uint32_t lanes, bool strip) {
        int8_t *other = reinterpret_cast<int8_t *>(file_);
        const uint32_t bytes = lanes * (1 + kMaxSteps);
        int before = -1;                                          // (an older file: Groove::old_strip_lanes)
        bool there = read_copied(name, other, bytes);
        while (!there && strip && before < Groove::kStripOlder) there = read_copied(name, other, Groove::old_strip_bytes(++before));
        if (there) {
            if (before >= 0) Groove::widen_strip(other, before);
        } else                                                   // none kept there: as made, no movements
            for (uint32_t l = 0; l < bytes; l++) other[l] = l < lanes ? int8_t(strip ? Groove::strip_before(int(l)) : 0) : int8_t(kNoMovement);
        if (copy_mode_ == kPasteNotes) copy_bytes(mine + lanes, other + lanes, bytes - lanes);
        else copy_bytes(mine, other, lanes);
    }
    void finish_paste() {
        const int to = copy_to_;
        mode_ = kPlaying;
        track_ = kDrums;
        bank_ = -1;
        song_clock_.stop();
        if (to != slot()) keep_song();         // (the song left: what was changed since the paste was asked)
        recording_ = false;
        open_slot(to);
        if (adopt_ == to) adopted();
        adopt_ = -1;
        load_begins();
        groove_.reset_playhead();
        keep_last(to);
        song_cursor_ = to;
        if (copy_mode_ != kPasteAll) {
            Song &mine = now_song_;
            Song *other = reinterpret_cast<Song *>(file_);
            groove_.save_to(mine, tempo_);
            if (read_copied(kSongFile, other, sizeof(Song)) && other->version == kSongVersion) {
                if (copy_mode_ == kPasteNotes) {
                    copy_notes(mine, *other);
                } else {
                    copy_notes(*other, mine);
                    copy_bytes(&mine, other, sizeof mine);
                }
                groove_.load_from(mine, &tempo_);
            }
            groove_.synth_flush();
            paste_lanes(groove_.synth_memory(), kSynthFile, Groove::kSynthLanes, false);
            groove_.synth_adopt();
            groove_.strip_flush();
            paste_lanes(groove_.strip_memory(), kStripFile, Groove::kStripLanes, true);
            groove_.strip_adopt();
            if (copy_mode_ == kPasteSettings) {        // (its knobs too: they go with its instruments)
                Assigned theirs;
                if (!read_copied(kAssignFile, &theirs, sizeof theirs) || theirs.magic != assigned_.magic) theirs = {};
                assigned_ = theirs;
            }
            tempo_ = tempo_ < kTempoMin ? kTempoMin : tempo_ > kTempoMax ? kTempoMax : tempo_;
            for (int t = 0; t < kTrackCount; t++)
                for (int r = 0; r < kRows; r++)
                    for (int p = 0; p < kParamCount; p++) last_turned_[t][r][p] = groove_.param(t, r, p);
            enaga::clock::set_tempo(clock_tempo());
            loaded_tempo_ = tempo_;
            loaded_scale_ = groove_.master(kMasterScale), loaded_key_ = groove_.master(kMasterKey);
            changes_++;
            saved_.magic = 0;                          // (written even if it is as a new song)
            keep_song();
        }
        static const char *const kDone[3] = {"COLLE: TOUT", "COLLE: NOTES", "COLLE: REGLAGES"};
        show_text(kDone[copy_mode_]);
    }
    // ---- the export (REC on the songs' screen): bounce.hpp. The song chosen, opened first if it isn't the one here, then asked
    // with what it will give; a file a track and the mix, in EXPORT/M<song>_<n> <name> <tempo>BPM. Computed, not played: audio() is
    // silent, the keys do nothing but STOP.
    enum Export : int { kNoExport, kExportWaits, kExporting, kExportDone, kExportFailed };
    struct ChansonGuest : Bounce::Guest {                  // CHANSON, streamed from the card, on the LOOPER's track
        EasyDaw *app = nullptr;
        void job(bool first) override {
            const uint32_t fired = app->deck_->fired(kVoice3, kChansonRow);
            if (fired == app->chanson_fired_[app->deck_at()]) return;
            app->chanson_fired_[app->deck_at()] = fired;
            if (first && app->chanson_ready_ && app->chanson_player_.ready()) app->chanson_on_ = true;   // (once more round: its end only)
        }
        uint32_t add(float *left, float *right, uint32_t n) override {
            const int got = app->chanson_player_.render_add(left, right, int(n), app->chanson_player_.rate_for(0.0f), 0.8f, 0.8f);
            const int32_t st = app->chanson_player_.state();
            if (st == enaga::wav::StreamPlayer::ended || st < 0) { app->chanson_on_ = false; app->chanson_rewind_ = true; }
            return got > 0 ? uint32_t(got) : 0;
        }
        bool going() override { return app->chanson_on_; }
    };
    void ask_export() {
        const int to = song_cursor_;
        if (kid_list() && to < kChainFirst && !simple()) { show_text("MODE SIMPLE:OK COPIE"); return; }
        if (copy_busy()) return;
        if (to != slot()) {
            if (!has_song_[to]) { show_text("MORCEAU VIDE"); return; }
            if (!sure(to, "ENCORE: OUVRIR")) return;
            export_next_ = to;                         // (watch_go: asked once it is open)
            choose_slot(to);
            return;
        }
        export_plan_ = Bounce::plan(groove_, float(tempo_));
        if (export_plan_.tracks == 0) { show_text("RIEN A EXPORTER"); return; }
        ask(kAskExport);
    }
    void begin_export() {
        song_clock_.stop();
        stop_export();
        stop_preview();
        live_armed_ = recording_ = false;
        keep_song();
        keeper_.retry();
        groove_.hush();
        groove_.reset_playhead();
        if (chanson_on_) { chanson_on_ = false; chanson_rewind_ = true; }
        exporting_ = kExportWaits, export_was_song_ = false;
        export_at_ = now_;
        enaga::system::set_busy(true);
    }
    // The last notes let go, the sounds on the card, CHANSON at its start: then audio() leaves the groove to the export.
    void watch_export_start() {
        if (exporting_ != kExportWaits || now_ - export_at_ < 200 || export_state_ != 0 || shapes_.busy() || (keeper_.pending() && !keeper_.failed()) || stems_.loading()) return;
        if (chanson_ready_ && !chanson_player_.ready() && now_ - export_at_ < 5000) return;
        audio_off_ = true;
        while (ahead_.pending()) render_next();        // (the jobs filed, one perhaps begun by audio())
        export_block_ = groove_.block();
        chanson_heard();
        chanson_guest_.app = this;
        const float tempo = enaga::clock::tempo();
        char folder[128], names[kTrackCount][16] = {};
        for (int i = 0; i < kTrackCount; i++) {        // 1-BATTERIE: its place on the pads, its instrument
            char *n = names[kTrackOrder[i]];
            n[0] = char('1' + i), n[1] = '-';
            const char *title = tr(track_title(groove_, kTrackOrder[i]));
            for (int k = 0; title[k] && k < 13; k++) n[2 + k] = title[k];
        }
        export_plan_ = Bounce::plan(groove_, tempo);
        char mix[16] = "0-MIX";                        // "0-MIX DEPART.WAV": the file one gives away says whose it is
        if (const char *own = song_name(slot())) { mix[5] = ' '; for (int k = 0; k <= kTitle; k++) if (!(mix[6 + k] = own[k])) break; }
        const bool ok = export_folder(slot(), song_name(slot()), int(tempo + 0.5f), folder, sizeof folder, export_name_, sizeof export_name_) &&
                        bounce_.begin(groove_, tempo, export_plan_, folder, names, mix, chanson_ready_ ? &chanson_guest_ : nullptr);
        exporting_ = kExporting;
        if (!ok) end_export(false);
    }
    void end_export(bool ok) {
        if (chanson_ready_) { chanson_on_ = false; chanson_rewind_ = true; chanson_heard(); }
        groove_.hush();
        groove_.select_block(export_block_);
        groove_.reset_playhead();
        audio_off_ = false;
        enaga::system::set_busy(false);
        exporting_ = ok ? kExportDone : kExportFailed;
        lives_known_ = false;                  // (one more in PRISES)
        bounce_.forget();
    }
    // update() while it works: nothing else goes on.
    void run_export() {
        if (export_song_) { run_song_export(); return; }
        bounce_.step(&enaga::ms);
        stems_.step(enaga::ms());
        watch_chanson();
        if (bounce_.state() == Bounce::kDone) { export_files_ = bounce_.files(); end_export(true); }
        else if (!bounce_.working()) end_export(false);
    }
    // A key while the export's page is there: STOP ends it, the rest waits; once finished, any key closes the page.
    bool export_key(int key, bool down) {
        if (exporting_ == kNoExport || !down) return false;
        if (key >= 0 && key < ENAGA_KEY_COUNT) key_long_[key] = true;   // (its letting go: nothing)
        if (exporting_ == kExportDone || exporting_ == kExportFailed) {
            const bool back = exporting_ == kExportDone && key == ENAGA_KEY_OK && !export_was_song_;
            exporting_ = kNoExport;
            if (back) import_folder(exported());
            return true;
        }
        if (key != ENAGA_KEY_F6) return true;
        if (export_song_) song_export_end(false);
        else if (exporting_ == kExporting) bounce_.cancel(), end_export(false);
        else enaga::system::set_busy(false);
        exporting_ = kNoExport;
        show_text("PAS EXPORTE");
        return true;
    }
    void draw_exporting(enaga::Canvas &canvas) {
        canvas.clear();
        big_text(canvas, 4, 6, "EXPORT", 15, 2);
        icon(canvas, 106, 6, small_icon("@folder"), 7, 15, 2);
        char t[24];
        if (exporting_ == kExportFailed) {
            say(canvas, 4, 40, "EXPORT RATE", 15);
            say(canvas, 4, 52, "CARTE PLEINE ?", 11);
            say(canvas, 4, 112, "UNE TOUCHE: RETOUR", 9);
            return;
        }
        if (export_song_ || export_was_song_) { draw_song_export(canvas); return; }
        if (exporting_ == kExportDone) {
            label(t, "", export_files_ - 1, false);
            int n = 0;
            while (t[n]) n++;
            for (const char *more = export_files_ > 2 ? " PISTES + LE MIX" : " PISTE + LE MIX"; *more;) t[n++] = *more++;
            t[n] = 0;
            say(canvas, 4, 32, t, 15);
            say(canvas, 4, 50, "SUR LA CARTE, DANS", 9);
            say(canvas, 4, 60, "ENAGA/DATA/", 9);
            int cut = 0;                                 // EASYDAW/EXPORT/ then M01_01 120BPM
            for (int i = 0; export_name_[i]; i++) if (export_name_[i] == '/') cut = i + 1;
            char where[40];
            int m = 0;
            for (; m < cut && m < 39; m++) where[m] = export_name_[m];
            where[m] = 0;
            canvas.text(4, 70, where, 9);
            canvas.text(4, 80, export_name_ + cut, 15);
            say(canvas, 4, 98, "OK: DANS LE LOOPER", 15);   // (a new song, the tracks free again)
            say(canvas, 4, 112, "AUTRE: RETOUR", 9);
            return;
        }
        label(t, "MORCEAU ", slot_number(slot()), false);
        say(canvas, 4, 32, t, 15);
        export_line(t);
        say(canvas, 4, 43, t, 9);
        const uint32_t all = bounce_.song_frames() ? bounce_.song_frames() : 1, done = exporting_ == kExporting ? bounce_.done_frames() : 0;
        const uint32_t part = done < all ? done : all;
        canvas.rect(4, 62, 120, 10, 6);
        canvas.rect(5, 63, 118, 8, 0);
        canvas.rect(6, 64, int(uint64_t(part) * 116u / all), 6, 15);
        const int state = exporting_ == kExporting ? int(bounce_.state()) : int(Bounce::kQuiet);
        say(canvas, 4, 80, state == Bounce::kClosing ? "ECRIT SUR LA CARTE" : state == Bounce::kTail ? "FIN DES ECHOS" : state == Bounce::kSong ? "CALCUL DU SON" : "PREPARE...", 11);
        say(canvas, 4, 112, "STOP: ANNULER", 9);
    }
    void export_line(char *t) const {                      // "5 PISTES+MIX, 32 S"
        label(t, "", export_plan_.count(), false);
        int n = 0;
        while (t[n]) n++;
        for (const char *more = export_plan_.count() > 1 ? " PISTES+MIX, " : " PISTE+MIX, "; *more;) t[n++] = *more++;
        label(t + n, "", int((export_plan_.frames + 24000u) / 48000u), false);
        while (t[n]) n++;
        t[n++] = ' ', t[n++] = 'S', t[n] = 0;
    }

    // ---- a folder on the LOOPER (stems.hpp), a file a pad: a bounced song, or WAV files put on the card by hand. In a new song
    // (after an export: OK; the song it comes from stays as it is), or in this one: asked, from the recordings' list (TRK7 on it).
    const char *exported() const {
        int cut = 0;
        for (int i = 0; export_name_[i]; i++) if (export_name_[i] == '/') cut = i + 1;
        return export_name_ + cut;
    }
    void import_folder(const char *folder) {           // (looked at first: watch_stems goes on)
        importing_ = true;
        browse_.open(folder);
    }
    void lay_new() {
        if (browse_.pads() == 0) { show_text("PAS DE WAV ICI"); return; }
        int to = 0;
        while (to < kSlots && (taken(to) || (copy_state_ != kNoCopy && to == copy_to_))) to++;
        if (to == kSlots) { show_text("PAS DE PLACE"); return; }
        stop_preview();
        import_tempo_ = browse_.tempo() > 0.0f ? int(browse_.tempo() + 0.5f) : tempo_;
        import_to_ = to;
        choose_slot(to);
    }
    void lay_import() {                                // (the new song open, empty)
        set_tempo(import_tempo_);
        StemTracks::lay(groove_, browse_, float(tempo_));
        loaded_scale_ = groove_.master(kMasterScale), loaded_key_ = groove_.master(kMasterKey);
        lay_files();
        forget_history();
        saved_.magic = 0;                              // (all of it to the card)
        keep_song();
        has_song_[slot()] = true;
    }
    void lay_here() {                                  // (this song: only the pads that get a file change)
        stop_preview();
        follow_block();
        check_history(true);
        for (int r = 0; r < kStemPads; r++) {
            if (!browse_.name(r)[0]) continue;
            if (groove_.loop_length(r) > 1) {
                groove_.stop_loop(r);
                takes_.forget(r);
                groove_.set_loop_length(r, 0);
                shapes_.reset(kLoopSound + r);
                keeper_.mark(kLoopFile[r], nullptr, 0);
                if (r == 0) keeper_.mark(kVoiceFile[2], nullptr, 0);
            }
            groove_.set_param(kVoice3, r, kDrumGain, kDrumGainStart);
            groove_.clear_movements(kVoice3, r, kDrumGain);
            groove_.lay_stem(r);
        }
        lay_files();
        mode_ = kPlaying;
    }
    void lay_files() {
        StemRef ref = stems_.ref();
        browse_.refer(ref, float(tempo_));
        stems_.put(groove_, ref);
        wave_key_[0] = 0xffffffffu;
        keep_small(kSmallStems);
        changes_++;
        track_ = kVoice3, selected_[kVoice3] = 0;
        show_text(browse_.bad() ? "WAV ILLISIBLE LAISSE" : "CHARGE LES PISTES");
    }
    int laid_over() const {                            // the pads that would lose a sound
        int n = 0;
        for (int r = 0; r < kStemPads; r++) n += browse_.name(r)[0] && (groove_.loop_length(r) > 1 || stems_.holds(r));
        return n;
    }
    // Which song (UP, DOWN), then OK; another key: neither.
    void ask_where() {
        if (!browse_.ready()) { show_text("UN INSTANT..."); return; }
        if (browse_.pads() == 0) { show_text(browse_.bad() ? "WAV ILLISIBLE" : "PAS DE WAV ICI"); return; }
        stop_preview();
        laying_ = laid_over() ? kLayNew : kLayHere;
    }
    void where_key(int key) {
        if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) { laying_ = laying_ == kLayNew ? kLayHere : kLayNew; return; }
        const int where = laying_;
        laying_ = kLayNone;
        if (key != ENAGA_KEY_OK) show_text("ANNULE");
        else if (where == kLayNew) lay_new();
        else lay_here();
    }
    void draw_where(enaga::Canvas &canvas) {
        canvas.rect(0, 18, 128, 110, 0);
        char t[32];
        plain_text(t, browse_.folder(), 21);
        canvas.text(2, 24, t, 15);
        const int files = browse_.files() - browse_.bad(), pads = browse_.pads();
        label(t, "", files, false);
        add_say(t, files > pads ? "SONS, 7 PADS" : files > 1 ? "SONS," : "SON,");
        if (files <= pads) {
            char secs[12];
            label(secs, "", int((browse_.frames() + 24000u) / 48000u), false);
            add_say(t, secs), add_say(t, "S");
        }
        canvas.text(2, 35, t, 11);
        if (files > pads) say(canvas, 2, 44, "(LES 7 PREMIERS)", 9);
        else if (browse_.bad()) {
            label(t, "", browse_.bad(), false);
            add_say(t, "ILLISIBLE");
            canvas.text(2, 44, t, 9);
        } else if (browse_.together() && browse_.tempo() > 0.0f) {
            label(t, "TEMPO", int(browse_.tempo() + 0.5f), false);
            add_say(t, "ICI");
            char here[12];
            label(here, "", tempo_, false);
            add_say(t, here);
            canvas.text(2, 44, t, 9);
        }
        say(canvas, 2, 57, "DANS LE LOOPER DE:", 11);
        const bool here = laying_ == kLayHere;
        for (int k = 0; k < 2; k++) {
            const bool on = here == (k == 0);
            canvas.rect(2, 67 + 13 * k, 124, 12, on ? 15 : 2);
            say(canvas, 8, 69 + 13 * k, k == 0 ? "CE MORCEAU" : "NOUVEAU MORCEAU", on ? 0 : 9);
        }
        const int over = laid_over();
        if (!here) say(canvas, 2, 97, "(CELUI-CI RESTE)", 9);
        else if (over) {                               // (no way back for a loop: said before)
            label(t, "", over, false);
            add_say(t, over > 1 ? "BOUCLES REMPLACEES" : "BOUCLE REMPLACEE");
            canvas.text(2, 97, t, 15);
        } else say(canvas, 2, 97, "(SES NOTES RESTENT)", 9);
        say(canvas, 2, 109, "HAUT/BAS: CHOISIR", 9);
        say(canvas, 2, 118, "OK: OUI  AUTRE: NON", 9);
    }
    static void add_say(char *t, const char *more) {   // (a space, then that)
        int n = 0;
        while (t[n]) n++;
        t[n++] = ' ';
        for (more = tr(more); *more && n < 21;) t[n++] = *more++;
        t[n] = 0;
    }
    // A name from the card: capitals, what the screen can't draw left out.
    static void plain_text(char *out, const char *from, int most) {
        int n = 0;
        for (; *from && n < most; from++) {
            const char c = *from;
            if (c >= ' ' && c < 127) out[n++] = c >= 'a' && c <= 'z' ? char(c - 32) : c;
        }
        out[n] = 0;
    }
    void stem_name(int row, char *out, int max, bool brief = false) const {   // without .WAV; brief: without its number
        const char *from = stems_.ref().pads[row].name;
        if (brief && from[0] >= '0' && from[0] <= '9' && (from[1] == '-' || from[1] == ' ' || from[1] == '_')) from += 2;
        int n = 0;
        while (from[n]) n++;
        n = n > 4 ? n - 4 : 0;
        plain_text(out, from, n < max - 1 ? n : max - 1);
    }
    const char *stem_says(int row) const {
        switch (stems_.pad(row)) {
        case StemTracks::kPlays: return stems_.follows(row) ? "SUIT LE TEMPO" : "SON LONG";
        case StemTracks::kMissing: return "PISTE ABSENTE";
        case StemTracks::kUnreadable: return "WAV ILLISIBLE";
        case StemTracks::kNoRoom: return "MEMOIRE PLEINE";
        default: return "CHARGE...";
        }
    }
    void drop_stem(int row) {
        if (!stems_.holds(row)) return;
        stems_.drop(row);
        keep_small(kSmallStems);
        wave_key_[0] = 0xffffffffu;
    }
    void loop_made(int row, float tempo, bool follows) {   // a pad's loop recorded, loaded or taken off
        const StemRef::Pad &p = stems_.ref().pads[row];
        if (tempo <= 0.0f && p.tempo <= 0.0f) return;
        stems_.set_loop(groove_, row, tempo, follows);
        keep_small(kSmallStems);
    }
    bool follow_here() const { return track_ == kVoice3 && (stem_here() || groove_.loop_length(selected_[kVoice3]) > 1); }
    void follow_turn(int delta) {                      // D on its second page: it follows the tempo, or is always as it is
        const int row = selected_[kVoice3];
        const bool on = delta > 0;
        if (on != stems_.follows(row)) {
            const float made = stems_.ref().pads[row].tempo;
            if (stems_.holds(row)) stems_.set_follows(row, on, float(tempo_));
            else stems_.set_loop(groove_, row, made > 0.0f ? made : float(tempo_), on);   // (a loop of before, or loaded: from this tempo on)
            loop_bases();
            keep_small(kSmallStems);
            changes_++;
        }
        show_text(on ? "SUIT TEMPO: OUI" : "SUIT TEMPO: NON");
    }
    // PLAY pressed while the song is still on its way from the card (its long tracks, or the song itself): kept until all of it is
    // in memory, so that every track is there from step 1 (simon, 23 Dec). STOP, another song or the mic: given up. Another
    // machine's clock starts when it wants: nothing waits then.
    bool song_there() const { return song_clock_.outside() || (opening_to() < 0 && !left_to_load()); }
    void start_song() {
        if (song_clock_.running()) return;
        groove_.reset_playhead();
        chain::Playing alone;
        if (in_place_ >= 0) alone = playing_of(groove_, in_place_, -1), alone.hold = true;   // (gone down into a place of the song: that morceau, as cut there)
        decks_.begin_with(alone, 0);
        song_clock_.start();
    }
    void watch_play() {
        if (!play_waits_) return;
        if (song_clock_.running() || mode_ == kSampling || exporting_ != kNoExport) { play_waits_ = false; return; }
        if (!song_there()) {
            show_text("PLAY ATTEND");
            add_number(shown_, opening_to() >= 0 ? reader_.percent() : left_percent());
            show_until_ = now_ + 300;
            return;
        }
        play_waits_ = false;
        if (preview_on_) stop_preview();
        if (live_armed_ && export_state_ == 0) begin_live();
        start_song();
    }
    static void share_stems(StemTracks &one, const StemTracks &by) {
        constexpr uint32_t both = StemTracks::kMostBytes - (33u << 20);
        one.limit(by.held() < both ? both - by.held() : 0);
    }
    void watch_stems() {
        loop_bases();
        groove_.set_outside(song_clock_.outside());
        if (mode_ == kSongs && songs_page_ == 1 && on_folder() && !folders_scanning_ && !importing_ && import_to_ < 0 && !same_name(browse_.folder(), folders_[live_cursor_ - live_count_]))
            laying_ = kLayNone, browse_.open(folders_[live_cursor_ - live_count_]);
        browse_.step();
        if (importing_ && browse_.ready()) importing_ = false, lay_new();
        if (desk_[1]) {                                // (the second groove's memory taken, the morceau being made ready has its share)
            StemTracks &next = stems_of_[other()];
            share_stems(stems_, next), share_stems(next, stems_);
            if (next.loading() && !stems_.loading() && stems_.fed()) next.step(now_);
        }
        stems_.step(now_);
        watch_load();
    }
    static void add_number(char *text, int v) {        // (0 to 100 %, after its name)
        int n = 0;
        while (text[n]) n++;
        text[n++] = ' ';
        if (v > 99) text[n++] = '1', v -= 100, text[n++] = char('0' + v / 10);
        else if (v > 9) text[n++] = char('0' + v / 10);
        text[n++] = char('0' + v % 10), text[n++] = '%', text[n] = 0;
    }
    static bool same_name(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
    bool stem_here() const { return track_ == kVoice3 && stems_.holds(selected_[kVoice3]); }
    // F8's second page (the keys under the screen), the LOOPER: how a sound goes with the song. D: it follows the tempo.
    bool pencil_pages() const { return mode_ == kTrack && (track_ == kDrums || is_voice(track_)); }
    bool pencil_two() const { return pencil_pages() && pencil_page_ == 1; }
    // A recording's ETIREMENT, TRANSPOSE, MODE, its shape as it is heard, and how far the one being made is.
    void draw_shape(enaga::Canvas &canvas, int row, int top) {
        const int i = shape_sound(), y = top + 51;
        if (i < 0) {
            const bool whole = track_ == kDrums && !one_drum();
            say(canvas, 2, top + 1, whole ? "TOUCHE UN PAD: SON" : track_ == kDrums ? "SONS AU MICRO SEULS" : "VIDE: PAD + REC", 15);
            return;
        }
        static const char *const kKnob[3] = {"A", "B", "C"};
        char text[16];
        for (int k = 0; k < 3; k++) {
            canvas.rect(0, top + k * 10, 9, 9, 15);
            say(canvas, 2, top + 1 + k * 10, kKnob[k], 0);
            say(canvas, 11, top + 1 + k * 10, shape_name(k), 15);
            say_right(canvas, 128, top + 1 + k * 10, shape_text(text, i, k), 15);
        }
        if (follow_here()) {
            canvas.rect(0, top + 30, 9, 9, 15);
            say(canvas, 2, top + 31, "D", 0);
            say(canvas, 11, top + 31, "SUIT TEMPO", 15);
            say_right(canvas, 128, top + 31, stems_.follows(row) ? "OUI" : "NON", 15);
        }
        canvas.rect(0, top + 40, 15, 9, 15);           // LEFT, RIGHT: CALAGE
        for (int k = 0; k < 4; k++) canvas.rect(2 + k, top + 44 - k, 1, 1 + 2 * k, 0), canvas.rect(12 - k, top + 44 - k, 1, 1 + 2 * k, 0);
        say(canvas, 17, top + 41, "CALAGE", 15);
        say_right(canvas, 128, top + 41, fit_text(i), 15);
        if (track_ == kDrums) say(canvas, 2, y, row_name(row), 15);
        else if (track_ == kVoice3) label(text, "BOUCLE", row + 1, false), say(canvas, 2, y, text, 15);
        else say(canvas, 2, y, "LE SON ENTIER", 15);   // (its 8 pads with it)
        const float *data = nullptr;
        uint32_t n = 0;
        if (!pad_sound(track_, row, &data, &n)) return;
        const bool busy = shapes_.busy(i);
        if (busy) {
            label(text, "", shapes_.working(i) ? shapes_.percent_done() : 0, false);
            int c = 0;
            while (text[c]) c++;
            text[c++] = '%', text[c] = 0;
        }
        else {
            const uint32_t tenths = (n * 10u + 24000u) / 48000u;
            label(text, "", int(tenths / 10), false);
            int c = 0;
            while (text[c]) c++;
            text[c++] = '.', text[c++] = char('0' + tenths % 10), text[c++] = 'S', text[c] = 0;
        }
        say_right(canvas, 128, y, text, busy ? 11 : 9);
        draw_wave(canvas, row, y + 9, data, n, busy ? 7 : 15);
        if (!busy) return;                             // how far it is: a bar that fills
        canvas.rect(2, y + 32, 124, 4, 4);
        canvas.rect(2, y + 32, shapes_.working(i) ? 124 * shapes_.percent_done() / 100 : 0, 4, 15);
    }
    // The sound's shape, 124 by 22 (kept: read again only for another one).
    void draw_wave(enaga::Canvas &canvas, int row, int top, const float *data, uint32_t n, uint8_t grey, int a = 0, int b = -1) {
        look_wave(row, data, n);
        constexpr int h = 22;
        for (int c = 0; c < 124; c++) {
            int bar = pad_wave_[c] * h / 900;
            bar = bar < 1 ? 1 : bar > h ? h : bar;
            const bool lit = c >= a && c <= b;
            if (lit) canvas.rect(2 + c, top, 1, h, 3);              // what it plays: lit behind
            canvas.rect(2 + c, top + (h - bar) / 2, 1, bar, lit || b < 0 ? grey : 5);
        }
    }
    void look_wave(int row, const float *data, uint32_t n) {
        if (wave_key_[0] == uint32_t(track_ * 8 + row) && wave_key_[1] == n) return;
        wave_key_[0] = uint32_t(track_ * 8 + row);
        wave_key_[1] = n;
        for (int c = 0; c < 124; c++) {
            const uint32_t f = uint32_t(uint64_t(n) * c / 124), e = uint32_t(uint64_t(n) * (c + 1) / 124);
            const uint32_t by = (e - f) / 32 > 0 ? (e - f) / 32 : 1;
            float peak = 0.0f;
            for (uint32_t i = f; i < e; i += by) peak = data[i] > peak ? data[i] : -data[i] > peak ? -data[i] : peak;
            pad_wave_[c] = int16_t(peak * 1000.0f);
        }
    }
    void draw_pencil_two(enaga::Canvas &canvas, int row, int top) {
        if (!stem_here()) { draw_shape(canvas, row, top); return; }
        char text[24];
        stem_name(row, text, 21);
        canvas.text(2, top + 1, text, 15);
        const bool on = stems_.follows(row);
        canvas.rect(0, top + 30, 9, 9, 15);
        say(canvas, 2, top + 31, "D", 0);
        say(canvas, 11, top + 31, "SUIT TEMPO", 15);
        say_right(canvas, 128, top + 31, on ? "OUI" : "NON", 15);
        const float made = stems_.ref().pads[row].tempo;
        say(canvas, 2, top + 48, on ? "PLUS VITE, PLUS AIGU" : "TOUJOURS PAREIL", 9);
        if (!on || made <= 0.0f) return;
        label(text, "FAIT A", int(made + 0.5f), false);
        add_say(text, "BPM");
        canvas.text(2, top + 58, text, 11);
        label(text, "ICI", tempo_, false);
        add_say(text, "BPM");
        canvas.text(2, top + 68, text, 11);
    }
    // Its page (F8): its name, its VOLUME, its shape and where it is.
    void draw_stem(enaga::Canvas &canvas, int row, int top) {
        const int v = groove_.value_at(kVoice3, row, kDrumGain, recording_ && song_clock_.running() ? groove_.playhead(kVoice3, row) : -1);
        canvas.rect(0, top, 9, 9, 15);
        say(canvas, 2, top + 1, "A", 0);
        named(canvas, 11, top + 1, "VOLUME", 15);
        canvas.rect(62, top + 3, 26, 3, 3);
        canvas.rect(62, top + 3, v * 26 / kDrumGainMax, 3, 15);
        char text[24];
        label(text, "", v, false);
        say_right(canvas, 128, top + 1, text, 15);
        stem_name(row, text, 17);
        canvas.text(2, top + 16, text, 15);
        if (const uint32_t round = stems_.round(row)) {
            label(text, "", int((round + 24000u) / 48000u), false);
            int n = 0;
            while (text[n]) n++;
            text[n++] = ' ', text[n++] = 'S', text[n] = 0;
            say_right(canvas, 126, top + 16, text, 11);
        }
        const uint8_t *const wave = stems_.wave(row);
        const float at = groove_.stem_at(row);
        const int now = at < 0.0f ? -1 : int(at * 120.0f);
        for (int c = 0; c < 120; c++) {
            const int bar = 1 + wave[c * StemTracks::kWave / 120] * 29 / 255;
            canvas.rect(4 + c, top + 30 + (30 - bar) / 2, 1, bar, c <= now ? 15 : 7);
        }
        say(canvas, 2, top + 63, stem_says(row), 11);
        say(canvas, 2, top + 72, stems_.pad(row) == StemTracks::kPlays && stems_.from_card(row) ? "LU SUR LA CARTE" : "EFFETS DEJA DEDANS", 7);
    }

    // ---- a recording onto the card (FUNC + REC, CHANSON): the audio writes into a stream; the file is closed, with its
    // header, in update.
    static constexpr uint32_t kExportRing = 1u << 18;
    void stop_export() { if (export_state_ == 1) export_state_ = 2; }
    void watch_export() {
        watch_live();
        if (export_state_ == 1 && (export_bytes_ >= export_max_ || export_.status().state < 0)) export_state_ = 2;
        if (export_state_ != 3) return;
        uint8_t head[44];
        enaga::wav::Format format;
        format.channels = 2;
        format.bits = 16;
        enaga::wav::header(head, format, export_bytes_);
        const bool ok = export_.close(head, sizeof head) >= 0 && export_bytes_ > 0;
        export_state_ = 0;
        export_done_until_ = now_ + 8000;
        export_ok_ = ok;
        scan_lives();                                    // a new recording for F4's list
        if (live_song_ && ok) {                          // (the song's: under its name; scan_lives has read those there)
            int cut = 0;
            for (int i = 0; export_name_[i]; i++) if (export_name_[i] == '/') cut = i + 1;
            name_live(export_name_ + cut);
        }
        live_song_ = false;
        if (chanson_rec_) {                               // the LOOPER's song: this recording
            chanson_rec_ = false;
            int cut = 0;
            for (int i = 0; export_name_[i]; i++) if (export_name_[i] == '/') cut = i + 1;
            if (ok) { set_chanson(export_name_ + cut); show_text("CHANSON GARDEE"); export_done_until_ = now_; }   // (its box would hide it)
        }
    }
    void draw_export(enaga::Canvas &canvas) {
        // While recording (or armed) only the dot at the top left says so (draw_screen): the bottom stays visible.
        if (export_state_ != 0 || now_ >= export_done_until_) return;
        canvas.rect(0, 100, 128, 28, 0);
        canvas.rect(0, 100, 128, 1, 15);
        {
            if (!export_ok_) {
                say(canvas, 2, 104, "ENREGISTREMENT RATE", 15);
                say(canvas, 2, 115, "CARTE PLEINE ?", 11);
                return;
            }
            int cut = 0;                                 // EASYDAW/EXPORT/ then M01_01.WAV
            for (int i = 0; export_name_[i]; i++)
                if (export_name_[i] == '/') cut = i + 1;
            char where[40];
            int n = 0;
            for (; n < cut && n < 39; n++) where[n] = export_name_[n];
            where[n] = 0;
            say(canvas, 2, 103, "GARDE: ENAGA/DATA/", 15);
            say(canvas, 2, 111, where, 15);
            say(canvas, 2, 119, export_name_ + cut, 15);
        }
    }

    // ---- Live recordings (resampling): FUNC + REC arms (REC blinks), PLAY then records what comes out (stereo, 16-bit,
    // 48 kHz) into LIVE/R001.WAV... until STOP, half an hour at most, from the first beat on. The mode song's page has it too (simon: the same as
    // on a morceau): the whole song, its passages, until its last tail has died away; LOOP: until STOP. F4's second page lists them: OK hears one from
    // the start (A: where from), a TRK 5-7 pad loads 6 s of it from there into that voice (TRK7: then a lower pad).
    static constexpr uint32_t kLiveMaxBytes = 30u * 60u * 48000u * 4u, kChansonMaxBytes = 3u * 60u * 48000u * 4u, kLiveWindow = kVoiceMaxFrames, kLiveNames = 24;
    void arm_live() {
        if (export_state_ != 0) return;
        live_armed_ = !live_armed_;
        show_text(live_armed_ ? "PLAY: ENREGISTRE" : "ENREGISTREMENT NON");
    }
    // ---- The LOOPER's pad 8: CHANSON, a whole song (up to 3 min) recorded from the microphone onto the card (a
    // recording of the LIVE list, as F4 shows them) and played from there, start to end, when its step comes.
    static constexpr int kChansonRow = 7;
    bool chanson_here(int row) const { return track_ == kVoice3 && row == kChansonRow && (chanson_ready_ || chanson_rec_); }
    void begin_chanson() {
        if (export_state_ != 0) { show_text("DEJA EN COURS"); return; }
        if (!export_ring_) export_ring_ = new uint8_t[kExportRing];
        char path[ENAGA_FILE_PATH_MAX + 1];
        if (!export_ring_ || !live_new(path, sizeof path, export_name_, sizeof export_name_)) { show_text("PAS DE PLACE"); return; }
        if (export_.create(path, 44, export_ring_, kExportRing) < 0) { show_text("PAS DE CARTE"); return; }
        open_mic();
        stop_preview();
        export_bytes_ = 0;
        export_dropped_ = 0;
        export_max_ = kChansonMaxBytes;
        live_skip_ = 0;
        chanson_rec_ = true;
        export_state_ = 1;
        show_text("CHANSON: REC = FIN");
    }
    void set_chanson(const char *name) {
        int i = 0;
        for (; name[i] && i < int(sizeof chanson_) - 1; i++) chanson_[i] = name[i];
        chanson_[i] = 0;
        keep_small(kSmallChanson);
        open_chanson();
    }
    void open_chanson() {
        chanson_slot_ = slot();
        chanson_on_ = false;
        chanson_player_.close();
        chanson_ready_ = false;
        if (!chanson_[0]) return;
        if (!chanson_ring_) chanson_ring_ = new uint8_t[1u << 18];
        if (!chanson_ring_) return;
        char path[ENAGA_FILE_PATH_MAX + 1];
        live_file(chanson_, path, sizeof path);
        chanson_ready_ = chanson_player_.open(path, chanson_ring_, 1u << 18) >= 0;
        chanson_heard();
    }
    void chanson_heard() { for (int d = 0; d < 2; d++) chanson_fired_[d] = decks_.groove[d].fired(kVoice3, kChansonRow); }   // (what was played so far doesn't start it)
    void load_chanson() {
        for (char &c : chanson_) c = 0;
        if (!load_bytes(kChansonFile, chanson_, sizeof chanson_)) chanson_[0] = 0;
        chanson_[sizeof chanson_ - 1] = 0;
        open_chanson();
    }
    void watch_chanson() {                           // (main context) ended or stopped: back to its start, ready
        // The mode song left another morceau open: its own, once stopped.
        if (chanson_slot_ != slot() && !song_clock_.running() && !chanson_on_ && !chanson_rec_ && !(small_ & kSmallChanson)) load_chanson();
        if (!chanson_ready_) return;
        const int32_t st = chanson_player_.state();
        if (st < 0) { chanson_ready_ = false; chanson_on_ = false; return; }
        if ((chanson_on_ && st == enaga::wav::StreamPlayer::ended) || chanson_rewind_) {
            chanson_on_ = false;
            chanson_rewind_ = false;
            chanson_player_.seek(0);
        }
    }
    void begin_live(bool song = false) {               // song: the mode song's (it ends by itself: end_live)
        live_armed_ = false;
        live_song_ = false, live_tail_ = 0;
        if (!export_ring_) export_ring_ = new uint8_t[kExportRing];
        char path[ENAGA_FILE_PATH_MAX + 1];
        if (!export_ring_ || !live_new(path, sizeof path, export_name_, sizeof export_name_)) { show_text("PAS DE PLACE"); return; }
        if (export_.create(path, 44, export_ring_, kExportRing) < 0) { show_text("PAS DE CARTE"); return; }
        stop_preview();
        export_bytes_ = 0;
        export_dropped_ = 0;
        export_max_ = kLiveMaxBytes;
        live_song_ = song;
        live_loud_ = 0;
        live_skip_ = song_clock_.running() ? 0 : Groove::kLeadJobs;
        export_state_ = 1;
    }
    // The song has come to its end: recorded until its last tail has died away (half a second of silence), 20 s at most. STOP ends it at once.
    static constexpr uint32_t kLiveTailMost = 20000, kLiveTailQuiet = 48000u * 4u / 2u;
    void end_live() { if (live_song_ && export_state_ == 1) live_tail_ = export_bytes_ ? export_bytes_ : 1; }
    void watch_live() {
        if (live_tail_ == 0) return;
        if (export_state_ != 1) { live_tail_ = 0; return; }
        const uint32_t since = (export_bytes_ - live_tail_) / 192u;   // (ms of sound: computed off line, they go by faster)
        if (since < 500 || (since < kLiveTailMost && (export_bytes_ - live_loud_ < kLiveTailQuiet || groove_.dub_sounds()))) return;
        live_tail_ = 0;
        stop_export();
    }
    void live_entry(const enaga::files::Info &e) {
        if ((e.flags & ENAGA_FILE_FOLDER) || live_count_ >= int(kLiveNames) || e.size <= 44) return;
        const char *n = e.name;
        if (n[0] != 'R' || n[4] != '.') return;
        int i = 0;
        for (; i < 8 && n[i]; i++) lives_[live_count_].name[i] = n[i];
        lives_[live_count_].name[i] = 0;
        lives_[live_count_].bytes = e.size;
        live_count_++;
    }
    void live_done(int32_t) {
        live_scanning_ = false;
        for (int i = 1; i < live_count_; i++)             // by name (the order they were made)
            for (int j = i; j > 0; j--) {
                bool before = false;
                for (int k = 0; k < 8; k++) {
                    if (lives_[j].name[k] != lives_[j - 1].name[k]) { before = lives_[j].name[k] < lives_[j - 1].name[k]; break; }
                }
                if (!before) break;
                const Live t = lives_[j];
                lives_[j] = lives_[j - 1];
                lives_[j - 1] = t;
            }
        char root[ENAGA_FILE_PATH_MAX + 1];               // then the exports' folders, after them
        export_root(root, sizeof root);
        folders_scanning_ = enaga::files::list<&EasyDaw::folder_entry, &EasyDaw::folder_done>(root, this) >= 0;
        if (!folders_scanning_) folder_done(0);
    }
    void folder_entry(const enaga::files::Info &e) {
        uint32_t size = 0;
        while (e.name[size]) size++;
        if (!(e.flags & ENAGA_FILE_FOLDER) || e.name[0] == '.' || size >= kStemText || folder_count_ >= kFolders) return;
        int i = 0;
        for (; e.name[i]; i++) folders_[folder_count_][i] = e.name[i];
        folders_[folder_count_++][i] = 0;
    }
    void folder_done(int32_t) {
        folders_scanning_ = false, lives_known_ = true;
        for (int i = 1; i < folder_count_; i++)
            for (int j = i; j > 0; j--) {
                int k = 0;
                while (folders_[j][k] && folders_[j][k] == folders_[j - 1][k]) k++;
                if (folders_[j][k] >= folders_[j - 1][k]) break;
                char t[kStemText];
                __builtin_memcpy(t, folders_[j], sizeof t);
                __builtin_memcpy(folders_[j], folders_[j - 1], sizeof t);
                __builtin_memcpy(folders_[j - 1], t, sizeof t);
            }
        if (folders_first_) {
            folders_first_ = false;
            if (folder_count_ > 0) live_cursor_ = live_count_;
            else show_text("AUCUN DOSSIER"), show_until_ = now_ + 4000;
        }
        if (live_cursor_ >= list_count()) live_cursor_ = list_count() > 0 ? list_count() - 1 : 0;
        if (!importing_ && import_to_ < 0) browse_.close();
    }
    int list_count() const { return live_count_ + folder_count_; }
    bool on_folder() const { return live_cursor_ >= live_count_ && live_cursor_ < list_count(); }
    void delete_folder() {
        const char *const folder = folders_[live_cursor_ - live_count_];
        const BounceInfo info = browse_.info();
        char path[ENAGA_FILE_PATH_MAX + 1], name[24], mix[20] = {};
        for (int i = 0; i < 19 && browse_.mix()[i] && browse_.mix()[i] != '.'; i++) mix[i] = browse_.mix()[i];
        for (int t = 0; t <= kTrackCount; t++) {          // (only what the export put there: anything else keeps the folder)
            const char *const from = t < kTrackCount ? info.names[t] : mix;
            if (!from[0]) continue;
            int n = 0;
            for (; from[n]; n++) name[n] = from[n];
            for (const char *ext = ".WAV"; *ext;) name[n++] = *ext++;
            name[n] = 0;
            export_file(folder, name, path, sizeof path);
            enaga::files::remove(path);
        }
        export_file(folder, "LOOPER.BIN", path, sizeof path);
        enaga::files::remove(path);
        export_root(path, sizeof path);
        int n = 0;
        while (path[n]) n++;
        path[n++] = '/';
        for (int i = 0; folder[i]; i++) path[n++] = folder[i];
        path[n] = 0;
        const bool gone = enaga::files::remove(path) >= 0;
        scan_lives();
        show_text(gone ? "EFFACE" : "DOSSIER PAS VIDE");
    }
    static bool same_file(const char *a, const char *b) { for (int i = 0; i < 4; i++) if (a[i] != b[i]) return false; return true; }
    const char *live_label(const char *file) const {
        for (const LiveName &n : live_names_) if (n.file[0] && same_file(n.file, file) && n.label[0]) return n.label;
        return nullptr;
    }
    void set_live_label(const char *file, const char *label) {
        int at = -1;
        for (int i = 0; i < kLiveLabels && at < 0; i++) if (live_names_[i].file[0] && same_file(live_names_[i].file, file)) at = i;
        for (int i = 0; i < kLiveLabels && at < 0; i++) if (!live_names_[i].file[0]) at = i;
        if (at < 0) {                                   // full: the first whose recording is gone
            for (int i = 0; i < kLiveLabels && at < 0; i++) {
                bool there = false;
                for (int j = 0; j < live_count_; j++) there = there || same_file(lives_[j].name, live_names_[i].file);
                if (!there) at = i;
            }
        }
        if (at < 0) at = 0;
        LiveName &n = live_names_[at];
        for (int i = 0; i < 4; i++) n.file[i] = file[i];
        n.file[4] = 0;
        int len = 0;
        for (; label && label[len] && len < 8; len++) n.label[len] = label[len];
        while (len > 0 && n.label[len - 1] == ' ') len--;      // (no spaces at the end)
        n.label[len] = 0;
        if (len == 0) n.file[0] = 0;
        keep_small(kSmallNames);
    }
    int live_icon(const char *file) const {
        for (const LiveIcon &n : live_icons_) if (n.file[0] && same_file(n.file, file)) return n.icon;
        return 0;
    }
    void set_live_icon(const char *file, int icon) {   // (as set_live_label: its place, else a free one, else a gone one's)
        int at = -1;
        for (int i = 0; i < kLiveLabels && at < 0; i++) if (live_icons_[i].file[0] && same_file(live_icons_[i].file, file)) at = i;
        for (int i = 0; i < kLiveLabels && at < 0; i++) if (!live_icons_[i].file[0]) at = i;
        for (int i = 0; i < kLiveLabels && at < 0; i++) {
            bool there = false;
            for (int j = 0; j < live_count_; j++) there = there || same_file(lives_[j].name, live_icons_[i].file);
            if (!there) at = i;
        }
        if (at < 0) at = 0;
        LiveIcon &n = live_icons_[at];
        for (int i = 0; i < 4; i++) n.file[i] = file[i];
        n.file[4] = 0, n.icon = uint8_t(icon);
        if (icon == 0) n.file[0] = 0;
        keep_small(kSmallLiveIcons, true);
    }
#include "names.inc"
#include "known.inc"
    void show_lives() {                                    // the tab opened: while the music plays, as last looked at (every new take looks again)
        if (!lives_known_ || !song_clock_.running()) { scan_lives(); return; }
        if (folders_first_ && folder_count_ > 0) live_cursor_ = live_count_;
        folders_first_ = false;
    }
    void scan_lives() {
        if (!live_names_read_) {
            live_names_read_ = true;
            if (!live_names_load(live_names_, sizeof live_names_)) for (LiveName &n : live_names_) n.file[0] = 0;
            if (!live_icons_load(live_icons_, sizeof live_icons_)) for (LiveIcon &n : live_icons_) n.file[0] = 0;
            for (LiveIcon &n : live_icons_) n.file[4] = 0, n.icon = n.icon < kFavourites ? n.icon : 0;
            for (LiveName &n : live_names_) n.file[4] = 0, n.label[8] = 0;
        }
        if (live_scanning_) return;
        live_count_ = folder_count_ = 0;
        char folder[ENAGA_FILE_PATH_MAX + 1];
        live_folder(folder, sizeof folder);
        live_scanning_ = enaga::files::list<&EasyDaw::live_entry, &EasyDaw::live_done>(folder, this) >= 0;
        if (!live_scanning_) live_done(0);             // (none yet: the exports all the same)
    }
    uint32_t live_frames() const { return on_folder() ? (browse_.bounced() ? browse_.info().length : 0) : live_count_ > 0 ? (lives_[live_cursor_].bytes - 44) / 4 : 0; }
    void stop_preview() {
        preview_on_ = false;
        preview_player_.close();
    }
    void start_preview() {
        if (list_count() == 0 || export_state_ != 0) return;
        if (!preview_ring_) preview_ring_ = new uint8_t[1u << 18];
        if (!preview_ring_) return;
        char path[ENAGA_FILE_PATH_MAX + 1];
        if (on_folder()) {
            if (!browse_.has_mix()) { show_text("PAS DE 0-MIX.WAV"); return; }
            export_file(folders_[live_cursor_ - live_count_], browse_.mix(), path, sizeof path);
        }
        else live_file(lives_[live_cursor_].name, path, sizeof path);
        if (preview_player_.open(path, preview_ring_, 1u << 18) < 0) { show_text("PAS DE CARTE"); return; }
        preview_on_ = true;
        live_seek_ = true;
    }
    void live_update() {                                  // (main context, each update)
        if (live_seek_ && preview_on_ && preview_player_.state() >= enaga::wav::StreamPlayer::filling) {
            const uint32_t at = uint32_t(live_start_) * 48000u;
            if (at > 0) preview_player_.seek(at);
            live_seek_ = false;
        }
        if (preview_on_ && (preview_player_.state() == enaga::wav::StreamPlayer::ended || preview_player_.state() < 0)) stop_preview();
    }
    void live_turn(int encoder, int delta) {              // A: where from (seconds)
        if (encoder != 0 || list_count() == 0) return;
        const int total = int(live_frames() / 48000u);
        const int last = total > int(kLiveWindow / 48000u) ? total - int(kLiveWindow / 48000u) : 0;
        live_start_ += delta * (fast_ > 8 ? 8 : fast_);
        live_start_ = live_start_ < 0 ? 0 : live_start_ > last ? last : live_start_;
        if (preview_on_) live_seek_ = true;
        show_value("DEPUIS (S)", live_start_, false);
    }
    void live_assign(int track) {                         // a TRK 5-7 pad on F4's second page
        if (on_folder()) {                             // a folder: all its files on the LOOPER, in this song or a new one
            if (track == kVoice3) ask_where();
            else show_text("TRK7: DANS LE LOOPER");
            return;
        }
        if (!is_voice(track)) { show_text("TRK5, 6 OU 7"); return; }
        if (live_count_ == 0) { show_text("RIEN ENREGISTRE"); return; }
        if (track == kVoice3) { live_pick_ = true; show_text("TAPE UN PAD (TRK7)"); show_until_ = now_ + 4000; return; }
        live_load(track, 0);
    }
    void live_load(int track, int row) {
        live_pick_ = false;
        if (live_busy_ || live_count_ == 0 || on_folder()) return;
        keep_all();
        if (track == kVoice3 && row == kChansonRow) {     // pad 8: the whole recording, as the LOOPER's song
            set_chanson(lives_[live_cursor_].name);
            show_text(chanson_ready_ ? "CHANSON: TRK7 PAD 8" : "PAS DE CARTE");
            return;
        }
        if (!live_buf_) live_buf_ = new uint8_t[kLoopMaxFrames * 4];   // (the LOOPER's pads take up to 16 s)
        if (!live_buf_) { show_text("PAS DE PLACE"); return; }
        const uint32_t total = live_frames(), at = uint32_t(live_start_) * 48000u;
        if (at >= total) { show_text("PAS DE SON LA"); return; }
        const uint32_t window = track == kVoice3 ? kLoopMaxFrames : kLiveWindow;
        const uint32_t want = (total - at < window ? total - at : window) * 4;
        char path[ENAGA_FILE_PATH_MAX + 1];
        live_file(lives_[live_cursor_].name, path, sizeof path);
        if (live_file_.open(path, ENAGA_FILE_READ) < 0 || live_file_.seek(44 + at * 4) < 0 ||
            live_file_.read<&EasyDaw::live_loaded>(live_buf_, want, this) < 0) {
            live_file_.close();
            show_text("PAS DE CARTE");
            return;
        }
        live_track_ = track, live_row_ = row, live_busy_ = true;
        show_text("CHARGE...");
    }
    void live_loaded(int32_t result) {
        live_busy_ = false;
        live_file_.close();
        const uint32_t n = result > 0 ? uint32_t(result) / 4u : 0;
        if (n < 480) { show_text("RIEN LU"); return; }
        const int track = live_track_;
        const bool looper = track == kVoice3;
        const int v = voice_slot(track);
        float *dst = looper ? groove_.loop_frames(live_row_) : groove_.voice_frames(v);
        if (looper) drop_stem(live_row_), takes_.forget(live_row_), groove_.set_loop_length(live_row_, 0); else groove_.set_voice_length(0, v);
        const int16_t *pcm = reinterpret_cast<const int16_t *>(live_buf_);
        for (uint32_t i = 0; i < n; i++) dst[i] = float(int(pcm[2 * i]) + int(pcm[2 * i + 1])) * (0.5f / 32768.0f);
        if (!looper) shapes_.reset(kRows + v);
        if (looper) {
            groove_.set_loop_length(live_row_, n);
            shapes_.reset(kLoopSound + live_row_);
            loop_made(live_row_, 0.0f, false);         // (as it is, until SUIT TEMPO)
            keeper_.mark(kLoopFile[live_row_], dst, n);
            show_text("CHARGE: TRK7");
        } else {
            if (v == 0) for (int r = 0; r < kRows; r++) groove_.set_split_cut(r, 0);
            uint32_t starts[kRows];
            find_slices(dst, n, starts, kRows);
            groove_.set_slices(starts, v);
            groove_.set_voice_length(n, v);
            wave_length_[v] = 0xffffffffu;
            wave_key_[0] = 0xffffffffu;
            for (int r = 0; r < kRows; r++)
                for (int p : {int(kStart), int(kEnd)}) {
                    groove_.set_param(track, r, p, kParamStart[track][p]);
                    groove_.clear_movements(track, r, p);
                }
            keeper_.mark(kVoiceFile[v], dst, n);
            show_text(track == kVoice ? "CHARGE: TRK5" : "CHARGE: TRK6");
        }
    }
    void delete_live() {
        if (live_count_ == 0) return;
        stop_preview();
        char path[ENAGA_FILE_PATH_MAX + 1];
        live_file(lives_[live_cursor_].name, path, sizeof path);
        enaga::files::remove(path);
        if (live_label(lives_[live_cursor_].name)) set_live_label(lives_[live_cursor_].name, "");   // (its name goes too)
        scan_lives();
        show_text("EFFACE");
    }

    void delete_slot(int which) {
        if (copy_state_ != kNoCopy && (which == slot() || which == copy_from_ || which == copy_to_) && copy_busy()) return;
        static const char *const kFiles[] = {kSongFile, kVoiceFile[0], kVoiceFile[1], kVoiceFile[2], kLoopFile[0],
                                             kLoopFile[1], kLoopFile[2], kLoopFile[3], kLoopFile[4], kLoopFile[5],
                                             kLoopFile[6], kLoopFile[7], kBlocksFile, kDrumFile, kSynthFile, kStripFile, kChansonFile, kNudgeFile, kKnobFile, kPadsFile, kAutosFile, kLoopsFile, kAssignFile, kStemFile, Shapes::kFile};
        static_assert(Shapes::kSounds <= 32);
        const char *shapes[Shapes::kSounds];
        for (int i = 0; i < Shapes::kSounds; i++) shapes[i] = Shapes::file(i);
        forget_slot(which, shapes, Shapes::kSounds);
        if (which == slot()) keeper_.forget(), small_ &= uint16_t(~(kSmallChanson | kSmallStems));
        forget_slot(which, kFiles, int(sizeof kFiles / sizeof kFiles[0]));
        has_song_[which] = false;
        if (which < kSlots || which >= kChainFirst) forget_title(which);
        if (which == slot()) {                // the one here: it starts again, empty
            song_clock_.stop();
            recording_ = false;
            open_slot(which);
            groove_.reset_playhead();
        }
        show_value("EFFACE", slot_number(which), false);
    }
    // While the music plays, what would cut it (another song opened) is done at the second press within 3 s.
    bool sure(int what, const char *text) {
        if (!song_clock_.running() || (sure_ == what && now_ - sure_at_ < 3000)) { sure_ = -1; return true; }
        sure_ = what;
        sure_at_ = now_;
        show_text(text);
        return false;
    }
    void open_chosen(int to) {
        song_cursor_ = to;
        if ((to != slot() || !chain_on_) && (to == slot() || !song_clock_.running() || sure_ == to)) chain_leave();
        if (to == slot() || sure(to, "ENCORE: OUVRIR")) choose_slot(to);
    }
    void first_screen() {                      // a song opened: on TRK 1, the drums (never on the mixer: a mute by mistake)
        mode_ = kPlaying;
        track_ = kDrums;
        bank_ = -1;
        menu_ = kMenuMidi, menu_group_ = 0;
    }
    // (the screen stays as it is until the song is there, or says how far it is: draw_opening; never the last song's notes as if they were its)
    void choose_slot(int to) {
        if (to != slot()) {
            // As STOP: the music or CHANSON's recording end, then all that waits in memory goes to the card
            // (a second or so at most), and only then the other song opens (watch_go).
            song_clock_.stop();
            play_waits_ = false;
            if (chanson_rec_) stop_export();
            save_failed_ = false;
            keep_song();
            recording_ = false;
            keeper_.retry();
            go_slot_ = to;
            opening_since_ = now_;
            watch_go();
            return;
        }
        first_screen();
        show_value("MORCEAU", slot_number(to), false);
    }
    bool leaving_export() const { return export_state_ != 0 && chanson_rec_; }
    // The song asked for opens once this one is on the card. The card refused something: said, and it stays here; asked
    // again, it opens all the same (what wasn't kept is lost).
    void watch_go() {
        if (go_slot_ < 0 || leaving_export() || copy_state_ != kNoCopy || (keeper_.pending() && !keeper_.failed())) return;
        const int to = go_slot_;
        go_slot_ = -1;
        if (shelf_waits()) { go_slot_ = to; return; }     // (what the mode song still has to put on the card)
        if ((save_failed_ || keeper_.failed()) && lost_slot_ != to) {
            lost_slot_ = to;
            stay_here(to, "PAS SAUVE: ENCORE");
            return;
        }
        if (!read_ahead(to)) { go_slot_ = to; return; }
        if (reader_.on() && (reader_.lost() || reader_.bad(0))) {   // (the card, or its music: never opened as an empty song, that the next change would keep)
            reader_.end();
            stay_here(to, reader_.lost() ? "PAS DE CARTE" : "MORCEAU ILLISIBLE");
            return;
        }
        go_to_slot(to);
    }
    void stay_here(int to, const char *why) {  // it can't be opened: still on this song, the list says so
        export_next_ = import_to_ = -1;
        play_waits_ = false;
        if (go_enter_) go_enter_ = false, in_place_ = -1, new_tempo_ = 0;
        mode_ = kSongs;
        if (!on_chain()) song_cursor_ = to;
        show_text(why);
    }
    void go_to_slot(int to) {
        lost_slot_ = -1;
        const bool entering = go_enter_;
        go_enter_ = false;
        open_slot(to);
        const bool copied = adopt_ == to;
        adopt_ = -1;
        if (copied) adopted();
        load_begins();
        first_screen();
        if (entering) {
            if (!simple()) mode_ = kOverview;
            if (new_tempo_) set_tempo(new_tempo_), changes_++;
            new_tempo_ = 0;
            place_layers();
        }
        groove_.reset_playhead();
        keep_last(to);
        if (!left_to_load()) show_value(copied ? "COPIE EN" : "MORCEAU", slot_number(to), false);   // (else CHARGE at once: watch_load)
        if (export_next_ == to) mode_ = kSongs, song_cursor_ = to, ask_export();
        export_next_ = -1;
        if (import_to_ == to) lay_import();
        import_to_ = -1;
    }

    void stop() override {
        song_clock_.stop();
        bounce_.cancel();                      // (an export not finished is taken away)
        keep_song();
        box_->head.magic = 0;                  // (left well: nothing to find again)
        const uint32_t from = enaga::ms();
        chain_store();
        while (orders_due_) { const uint32_t was = orders_due_; order_again_ = now_, orders_write(); if (orders_due_ == was) break; }
        keeper_.all(file_, 2000);              // (Enaga gives 3 s here; what is left out keeps its file from before)
        if (copy_mode_ == kPasteAll && copy_to_ != slot())   // (a copy still waiting: whole if there is time, else none)
            while (copy_state_ != kNoCopy && !song_clock_.running() && enaga::ms() - from < 2200) copy_some();
        if (enaga::ms() - from < 2300) log_new_ = true, log_save(log_saved_at_ + 5000);   // (the journal too, if there is time: a set played to the end is in it)
        chips::stop();                         // (last: the sound goes on till here)
    }

    // ---- main context: the panel ----

    // Diagnostic (simon's doubled hits): every pad press and release on Enaga's log (menu, STATUS page):
    // "P4 v87 h312 u40" = pad 4, velocity 87, 312 ms since its last press, 40 ms since its last release.
    uint32_t log_hit_[15] = {}, log_up_[15] = {};
    static char *log_num(char *o, uint32_t v) { char t[12]; int n = 0; do { t[n++] = char('0' + v % 10); v /= 10; } while (v && n < 11); while (n) *o++ = t[--n]; return o; }
    void log_pad(char what, int pad, int velocity) {
        if (pad < 0 || pad >= 15) return;
        const uint32_t at = enaga::event_ms();
        char line[40], *o = line;
        *o++ = what; o = log_num(o, uint32_t(pad));
        if (what != 'R') { *o++ = ' '; *o++ = 'v'; o = log_num(o, uint32_t(velocity)); *o++ = ' '; *o++ = 'h'; o = log_num(o, at - log_hit_[pad] > 99999 ? 99999 : at - log_hit_[pad]); }
        *o++ = ' '; *o++ = 'u'; o = log_num(o, at - log_up_[pad] > 99999 ? 99999 : at - log_up_[pad]);
        *o++ = ' '; *o++ = 't'; o = log_num(o, at % 100000u);   // (the time, to see one pad's press next to another's)
        *o = 0;
        if (what == 'R') log_up_[pad] = at; else if (what == 'P') log_hit_[pad] = at;
        enaga::log(line);
    }

    void on_pad_press(int pad, int velocity) override {
        if (export_key(-1, true)) return;
        if (recording_ && song_clock_.running()) follow_block();   // (only heard: nothing to undo)
        touched();
        if (opening_to() >= 0) return;
        log_pad('P', pad, velocity);
        song_settle();
        trk_touched(pad, velocity);
        if (writing()) { write_pad(pad, velocity); return; }
        splash_ = false;
        picked_ = -1;
        if (simple() && simple_pad(pad, velocity)) return;
        if (func_) func_used_ = true;
        for (int i = 0; i < kTrackCount; i++)          // the upper row: the track; with FUNC, its own screen
            if (kTrackPad[i] == pad) {
                // The upper row asks a firmer touch than the notes (a track chosen by a brush or a neighbour's hit,
                // simon): no time window, so no note is ever skipped.
                if (velocity < kTrackPadFloor) return;
                if (tape_row_ >= 0) tape_off();        // (K7: another track, what was recorded kept)
                {   // pressed again within kMergeMs of its last press: the same touch (a pad lands in two goes)
                    const uint32_t at = enaga::event_ms();
                    if (at - trk_hit_at_[i] < kMergeMs) return;
                    trk_hit_at_[i] = at;
                    knobs_going();
                }
                if (on_chain()) { chain_trk(i); return; }
                if (clr_with()) { said("PISTE PAR DEFAUT:", "F8, PUIS CLR TENU", false); return; }   // (CLR: only what is seen, simon)
                if (mode_ == kSongs && songs_page_ == 1) { trk_take_ = i; return; }   // F4's recordings: load it here, once let go (+ STOP: muted)
                trk_held_[i] = true;
                trk_long_[i] = false;
                trk_since_[i] = now_;
                const bool mixer = mode_ == kOverview;   // GLOBAL: the mixer, a tap mutes, held soloes
                trk_fx_[i] = mixer;
                trk_used_[i] = func_ && !mixer;          // (nothing else done yet: trk_with)
                trk_back_[i] = track_;
                if (autos_shown()) { line_ = i, choose_line(0), line_until_ = 0; if (autos_ == 2) autos_ = 1; }   // AUTOMATIONS: its line (held: SOLO)
                else if (mixer) {                      // GLOBAL + TRK: let go, mute it or hear it again; held, SOLO
                } else if (mode_ == kPlaying) {
                    // TRK touched: that track's steps (no menu opened, simon). The same again, let go: its menus, then
                    // MIDI, SYNTHESE, PISTE in turn, round and round (on release, so a hold never flashes one). Another track while a menu
                    // is open: the same menu and group on it. Held: SOLO, the menu stays (long_presses).
                    trk_again_[i] = trk_back_[i] == kTrackOrder[i];
                    track_ = kTrackOrder[i];
                    if (!trk_again_[i]) came_until_ = now_ + 2500;
                    if (!trk_again_[i] && bank_ >= 0 && bank_ < 4) clr_bank_ = bank_;
                } else if (mode_ == kTrack) {
                    trk_again_[i] = track_ == kTrackOrder[i];   // the same again: once let go (on_pad_release)
                    if (!trk_again_[i] && pencil_page_ == 2) pencil_page_ = 0;
                    if (!trk_again_[i]) end_try(), track_ = kTrackOrder[i], drum_one_ = -1, track_page_ = track_pages() == 3 ? 2 : 3, instru_cursor_ = instru_index(0);   // another: that track's screen
                }
                return;
            }
        const int row = row_of_pad(pad);
        if (row < 0) return;
        came_until_ = 0;
        // A pad hit hard bounces: its reading dips under the release level and comes back, a softer hit (ghost notes,
        // simon; louder since light touches count more). Pressed again soon after letting go (40 ms) and after the hit
        // (120 ms), much softer than that hit: the same hit, still held. A real quick note again is as firm: it plays.
        const uint32_t at = enaga::event_ms();
        // A pad often lands in two goes (simon's logs: a press, let go 4-11 ms later, pressed again 15-19 ms after the
        // first, as firm or firmer): pressed again within kMergeMs of its last press, it is the same hit. Its release
        // was kept back (pad_up_due_), the note goes on, as firm as the firmer press. No one plays a pad twice in 30 ms.
        if (up_held_[row] && at - pad_hit_at_[row] < kMergeMs) {
            up_held_[row] = false;
            pad_down_[row] = true;
            if (velocity > pad_hit_vel_[row] && played_.track == pad_track_[row] && played_.row == row && !played_.ms) {
                groove_.lift(pad_track_[row], row, velocity);   // (the note this pad played, still going)
                if (held_[row].active) record_force(held_[row].track, row, held_[row].step, velocity, held_[row].page);
                played_.velocity = velocity;
            }
            if (velocity > pad_hit_vel_[row]) pad_hit_vel_[row] = velocity;
            log_pad('M', pad, velocity);
            return;
        }
        // A pad can also come back alone well after a hit (simon's log: v3, half a second after a v19, a single tap):
        // within a second of its hit, a press both tiny (under 8) and under a quarter of that hit is that hit's echo.
        // Played softly on purpose, even a ghost note, a press is firmer than that: it plays.
        if (at - pad_hit_at_[row] < 1000 && velocity < 8 && velocity * 4 < pad_hit_vel_[row]) { pad_down_[row] = true; log_pad('X', pad, velocity); return; }
        if (at - pad_up_at_[row] < 40 && at - pad_hit_at_[row] < 120 && velocity * 10 < pad_hit_vel_[row] * 6) { pad_down_[row] = true; log_pad('X', pad, velocity); return; }
        pad_hit_vel_[row] = velocity;
        pad_hit_at_[row] = at;
        if (mode_ == kSongs && songs_page_ == 1) { if (live_pick_) live_load(kVoice3, row); return; }   // TRK7: which of its 8 pads
        pad_down_[row] = true;
        pad_since_[row] = now_;
        trk_with(), trk_choose();                      // (a TRK held: to play it, no solo)
        if (on_chain() && chain_pad(row)) return;
        if (on_chain() && song_held_ >= 0 && notes_here()) song_pads();   // (the notes' page, a TRK held: the pads are that track's from now on)
        import_at_ = -1;
        if (mode_ == kChoosePad) { sample_pad(row); return; }
        if (mode_ == kSampling && taking_) { take_pad(row); return; }   // the LOOPER: the next take
        if (mode_ == kSampling) { recorder_.stop(); return; }
        if (clr_on() && track_ != kVoice3) {    // CLR held + a pad: what the screen shows of it
            clr_with();
            selected_[track_] = row, pad_track_[row] = track_, held_[row].active = false;
            if (mode_ == kTrack && (track_ == kDrums || is_voice(track_))) drum_one_ = row;
            clr_pad(row);
            return;
        }
        if (clr_on()) {                         // the LOOPER, CLR + a pad: empties its loop
            clr_with();
            selected_[kVoice3] = row;
            if (groove_.loop_length(row) > 1 || stems_.holds(row)) { ask_row_ = row; ask(kAskLoop); }   // (its file goes for good: asked first)
            else erase_loop(row);
            return;
        }
        if (tape_here()) { tape_pad(row, velocity); return; }           // K7: held, it records
        if (track_ == kVoice3 && recording_ && on_track() && (song_clock_.running() || (groove_.loop_length(row) <= 1 && !stems_.holds(row)))) {
            if (song_clock_.running() && row != kChansonRow) { take_pad(row); return; }   // the LOOPER, REC on: a take from the bar; a full pad, a layer
            selected_[kVoice3] = row;
            record_voice();
            return;
        }
        selected_[track_] = row;
        say_not_there(row);
        if (mode_ == kTrack && (track_ == kDrums || (is_voice(track_) && !simple()))) drum_one_ = row;   // the pencil: this pad's settings from now
        if (track_ == kDrums && mode_ == kPlaying && bank_ >= 0 && !simple()) menu_drum_ = true;   // (a menu: the same)
        if (piano_here() && !(recording_ && song_clock_.running())) {   // PERSO's piano: the song's note, whichever track is open
            held_[row].active = false;
            hear_pad(row, velocity);
            return;
        }
        pad_track_[row] = track_;
        if (on_chain()) { held_[row].active = false; if (track_ != kVoice3 || !groove_.loop_turning(row)) groove_.hit(track_, row, velocity), note_down(track_, row, velocity, 0); return; }   // (played over the song; REC: kept there, never in the morceau)
        if (track_ == kVoice3 && song_clock_.running() && groove_.loop_turning(row)) { held_[row].active = false; return; }   // going round already: only chosen, never out of time
        played_ = {track_, row, velocity, now_, 0};   // the last note played: a STEP tapped next keeps its touch
        groove_.hit(track_, row, velocity);
        held_[row].active = false;
        if (recording_ && song_clock_.running()) {
            held_[row] = {true, track_, record(track_, row, shown_page()), shown_page(), song_at()};
            record_force(track_, row, held_[row].step, velocity, held_[row].page);
            mark_octave(track_, row, held_[row].step);
        }
    }

    // MIDI IN (CANAL IN, MIDI D): a note on a track's channel plays it as its pads do, and is recorded the same with
    // REC. Drums, SPLIT and LOOPER: notes 36-43 (C1-G1) their 8 pads (and on, an octave at a time). The others: any
    // note, exact: the row whose note is nearest (one not held by MIDI already), moved the rest of the way.
    void on_midi(const enaga::MidiMessage &msg) override {
        if (audio_off_) return;
        const int type = msg.status & 0xF0, ch = msg.status & 0x0F, n = msg.data1;
        if (type != enaga::MidiMessage::note_on && type != enaga::MidiMessage::note_off) return;
        for (int t = 0; t < kTrackCount; t++) {
            if (groove_.strip_get(t, Groove::kMidiIn) != ch + 1) continue;
            if (type == enaga::MidiMessage::note_off) {
                const int row = midi_row_[t][n] - 1;
                if (row < 0) continue;
                midi_row_[t][n] = 0;
                groove_.release(t, row);
                note_up(t, row);
                if (held_[row].active && held_[row].track == t) record_held(row);
                continue;
            }
            int row = -1, shift = 0;
            if (t == kDrums || t == kVoice || t == kVoice3) {
                row = ((n - 36) % kRows + kRows) % kRows;
            } else {
                int best = 1000;
                for (int r = 0; r < kRows; r++) {
                    bool taken = false;
                    for (int k = 0; k < 128 && !taken; k++) taken = midi_row_[t][k] == r + 1;
                    const int m = groove_.midi_pitch(t, r, n), d = m < 0 ? -m : m;
                    if (!taken && d < best) best = d, row = r;
                }
                if (row < 0) continue;
                shift = groove_.midi_pitch(t, row, n) - 12 * groove_.octave(t);
            }
            midi_row_[t][n] = int8_t(row + 1);
            const int velocity = msg.data2 < 1 ? 1 : msg.data2;
            if (shift != 0) groove_.hit_shifted(t, row, velocity, shift);
            else groove_.hit(t, row, velocity);
            held_[row].active = false;
            if (on_chain()) { note_down(t, row, velocity, shift); continue; }
            if (recording_ && song_clock_.running()) {
                const bool notes = t != kDrums && t != kVoice && t != kVoice3;   // its exact note on the step
                const int m = notes ? groove_.midi_pitch(t, row, n) : 0;
                int page = !groove_.paged(t) ? 0 : (m + 12 * kNotePages + 6) / 12 - kNotePages;   // (its nearest octave's page)
                page = page < -kPageMax ? -kPageMax : page > kPageMax ? kPageMax : page;
                held_[row] = {true, t, record(t, row, page), page, song_at()};
                record_force(t, row, held_[row].step, velocity, page);
                if (notes) {
                    groove_.record_shown(t, row, kPitch, held_[row].step, page, m == 12 * page ? kNoMovement : m - 12 * page);
                } else {
                    mark_octave(t, row, held_[row].step);
                }
            }
        }
    }

    void on_pad_release(int pad) override {
        touched();
        log_pad('R', pad, 0);
        for (int i = 0; i < kTrackCount; i++)
            if (kTrackPad[i] == pad) {
                if (enaga::event_ms() - trk_hit_at_[i] < kMergeMs) { trk_up_held_[i] = true; return; }   // (kept back: it may land again)
                trk_up_held_[i] = trk_down_[i] = false;
            }
        pad_let_go(pad);
    }
    void pad_let_go(int pad) {
        if (wrote_pads_ >> pad & 1) { wrote_pads_ &= uint16_t(~(1u << pad)); return; }   // (a letter: no note to let go)
        for (int i = 0; i < kTrackCount; i++)
            if (kTrackPad[i] == pad) {
                if (trk_take_ == i) { trk_take_ = -1; if (mode_ == kSongs && songs_page_ == 1) live_assign(kTrackOrder[i]); }
                chain_trk_up(i);
                if (trk_held_[i] && trk_long_[i] && !trk_used_[i]) mute_track(i, true);   // held alone, let go: SOLO (simon, 26 Dec: never while it is held to play)
                if (trk_held_[i] && !trk_long_[i] && trk_fx_[i] && !trk_used_[i] && !autos_shown()) mute_track(i, false);
                // The track already chosen, touched again (not held, no key or knob meanwhile): its menus; open, the next.
                if (trk_held_[i] && !trk_long_[i] && !trk_used_[i] && trk_again_[i] && mode_ == kPlaying && track_ == kTrackOrder[i]) {
                    if (menu_drum()) menu_drum_ = false, seen_until_ = 0;   // one drum was being set: the whole kit again, as the pencil's
                    else if (bank_ < 0 || bank_ >= 4) track_menu();
                    else menu_ = (menu_ + 2) % 3, clr_bank_ = bank_;   // MIDI > SYNTHESE > PISTE (dark to light) > MIDI: OK alone leaves (simon, 25 Dec)
                }
                if (trk_held_[i] && !trk_long_[i] && !trk_used_[i] && trk_again_[i] && mode_ == kTrack && was_mode_ == kTrack && track_ == kTrackOrder[i]) {   // the pencil, its own TRK
                    if ((track_ == kDrums || is_voice(track_)) && drum_one_ >= 0) drum_one_ = -1;   // all the drums / pads
                    else mode_ = track_back_mode_;     // back where it came from
                }
                trk_held_[i] = trk_fx_[i] = trk_again_[i] = false;
            }
        const int row = row_of_pad(pad);
        if (row < 0) return;
        pad_up_at_[row] = enaga::event_ms();
        if (pad_up_at_[row] - pad_hit_at_[row] < kMergeMs) { up_held_[row] = true; return; }   // (kept back: it may land again)
        pad_up(row);
    }

    // A lower pad let go (on_pad_release, or kMergeMs after its press when it was let go sooner).
    void pad_up(int row) {
        if (tape_row_ == row) tape_off();
        up_held_[row] = false;
        pad_down_[row] = false;
        groove_.release(pad_track_[row], row);
        note_up(pad_track_[row], row);
        record_held(row);
        if (played_.track == pad_track_[row] && played_.row == row && !played_.ms) played_.ms = now_ - played_.from + 1;
    }

    // ---- the LOOPER: a loop per lower pad, played while held or from its steps (each starts it again from its
    // DEBUT, round and round to the next). REC held records the chosen one (the pad touched last). CLR + a pad
    // empties it.
    void open_mic() {
        // The built-in microphone is heard only with headphones in; without, a microphone at INPUT R. Only when it changes:
        // the input switched is silent for 10 ms, then takes about 0.3 s to settle, and a take began on that noise (simon).
        const bool inside = enaga::system::headphones();
        if (mic_open_ && inside == mic_inside_) return;
        mic_inside_ = inside, mic_open_ = true;
        enaga::system::input(mic_inside_ ? ENAGA_INPUT_MIC : ENAGA_INPUT_DYNAMIC_MIC, ENAGA_INPUT_NORMAL);
        recorder_.set_no_rumble(mic_inside_);          // (INPUT R: as it comes, it may be a bass)
    }
    // Open from the start, and again when the headphones come or go (still for 0.1 s), never during a take: it has settled
    // long before REC.
    void watch_mic() {
        if ((mic_open_ && enaga::system::headphones() == mic_inside_) || mode_ == kSampling || takes_.on()) { mic_since_ = now_; return; }
        if (!mic_open_ || now_ - mic_since_ >= 100) open_mic();
    }
    // A pad's loop emptied, its notes with it (simon: they stayed drawn). The last one can come back, as a take.
    void empty_loop(int row) {
        if (takes_.on()) { show_text("PRISE EN COURS"); return; }
        const bool back = groove_.loop_length(row) > 1 && !stems_.holds(row);
        groove_.stop_loop(row);
        take_changes();
        if (back) {
            takes_.keep_aside(row);
            spare_tempo_ = loop_tempo(row);
            spare_shape_ = shapes_.at(kLoopSound + row);
        }
        erase_loop(row);
        if (back) take_done(row, takes_.changed(row, 0.0f) | kEmptied, false);
        label(emptied_, "BOUCLE", row + 1, false);
        said(emptied_, "SON ET STEPS EFFACES", back);
    }
    void erase_loop(int row) {
        groove_.stop_loop(row);
        groove_.clear_row(kVoice3, row);
        groove_.set_row_paused(kVoice3, row, false);
        takes_.forget(row);
        drop_stem(row);
        groove_.set_loop_length(row, 0);
        shapes_.reset(kLoopSound + row);
        loop_made(row, 0.0f, false);
        keeper_.mark(kLoopFile[row], nullptr, 0);
        if (row == 0) keeper_.mark(kVoiceFile[2], nullptr, 0);
        show_value("VIDE: BOUCLE", row + 1, false);
    }
    // The keys with a short and a long press (REC, the pencil): the short one done when let go, the long one once held
    // kLongMs (update). A TRK pad held as long opens its track's settings. The menu key (help) and the house (the
    // songs) have one use each, done when let go.
    bool two_ways(int key) const { return key == ENAGA_KEY_F2 || key == ENAGA_KEY_F3 || key == ENAGA_KEY_F4 || key == ENAGA_KEY_F8 || (key == ENAGA_KEY_F7 && !simple()); }
    // The knobs' mode on the base screen: PISTE (the track's groups) or SYNTHESE (the note's sound), kept until another key; TRK touched
    // or held = PISTE, a note touched = SYNTHESE.
    void track_menu() {
        // Opened again where it was left, menu and group (simon: something left on the fire found again); the first time
        // MIDI, then SYNTHESE, PISTE: towards the light.
        bank_ = clr_bank_ = menu_group_;
    }
    // REC held takes a sound for the track on screen: on a screen that shows none, held is as pressed (simon).
    bool mic_here() const { return !tape_here() && mode_ != kSongs && mode_ != kOverview && mode_ != kSounds && mode_ != kHelp; }
    bool song_file_here() const { return on_chain() && !simple() && !song_clock_.running(); }   // REC held on the song's page: its WAV
    void long_presses() {
        for (int i = 0; i < kTrackCount; i++)           // a TRK held alone: SOLO once let go, on every screen; what is open stays (simon)
            if (trk_held_[i] && !trk_long_[i] && now_ - trk_since_[i] >= kLongMs) {
                trk_long_[i] = true;
                if (step_held_ >= 0) trk_used_[i] = true;
                if (!trk_used_[i]) show_text(groove_.solo() == kTrackOrder[i] ? "LACHE: FIN DU SOLO" : "LACHE: SOLO");
            }
        for (int k : {int(ENAGA_KEY_F2), int(ENAGA_KEY_F3), int(ENAGA_KEY_F4), int(ENAGA_KEY_F7), int(ENAGA_KEY_F8)})
            if (key_held_[k] && !key_long_[k] && now_ - key_since_[k] >= kLongMs && !(k == int(ENAGA_KEY_F2) && !mic_here() && !song_file_here()) && two_ways(k)) {
                key_long_[k] = true;
                long_press(k);
            }
        for (int k = 0; k < 4; k++) {                  // A-D held, 4 settings shown: that knob's as made (its automation gone too), the same everywhere (simon)
            const int key = ENAGA_KEY_PUSH_A + k;
            if (!key_held_[key] || key_long_[key]) continue;
            if (step_held_ >= 0) key_turned_[k] = true;   // (a STEP held with it: its page, never a reset)
            const int four = four_shown();                // (the 4 on screen: a group, or F8's on a voice)
            if (now_ - key_since_[key] < kLongMs || step_held_ >= 0 || !(macros_here() || four == kVoiceFour || four == kShapeFour || four == kTapeFour || four == kDrumFour)) continue;
            if (key_turned_[k]) { key_long_[key] = true; continue; }   // turned while held: only that
            if (!func_ && (four < 0 || four == kSongFour)) continue;   // no group on screen: only opened, when let go
            key_long_[key] = true;
            if (func_) {                               // FUNC + A-D held: that knob back as made (its assignment gone)
                func_used_ = true;
                assigned_.target[assign_owner()][k] = 0, assigned_.one[assign_owner()][k] = 0;
                char text[22] = "A COMME AVANT";
                text[0] = char('A' + k);
                show_text(text);
                continue;
            }
            if (four == 0 && k == 0 && own_pads()) {   // HAUTEUR held in MIDI's NOTES: the pads' own notes with it (said by tune_pad)
                clearing("HAUTEUR PAR DEFAUT", "PADS SUR LA GAMME", [&]() { clear_four(four, k, true); groove_.clear_pads(track_); });
                continue;
            }
            clear_knob(four, k);
        }
        // An arrow held with a STEP (its note, DUREE): after a moment it goes on by itself.
        for (int k : {int(ENAGA_KEY_UP), int(ENAGA_KEY_DOWN), int(ENAGA_KEY_LEFT), int(ENAGA_KEY_RIGHT)}) {
            if (!key_held_[k] || !on_track() || step_held_ < 0 || func_ || now_ < repeat_at_) continue;
            step_arrow(k);
            repeat_at_ = now_ + 110;
        }
        for (int k : {int(ENAGA_KEY_LEFT), int(ENAGA_KEY_RIGHT)})   // and from note to note
            if (key_held_[k] && !func_ && now_ >= repeat_at_ && picked()) {
                next_note(k == ENAGA_KEY_RIGHT ? 1 : -1);
                repeat_at_ = now_ + 160;
            }
        // The same with a pad held (its note): up or down until let go.
        if (pad_arrow_ >= 0 && (!key_held_[pad_arrow_] || (mode_ != kPlaying && !scale_group()) || step_held_ >= 0 || func_ || pad_held_row() < 0)) pad_arrow_ = -1;
        if (pad_arrow_ >= 0 && now_ >= repeat_at_) {
            shift_pad(pad_held_row(), pad_arrow_ == ENAGA_KEY_UP ? 1 : -1);
            repeat_at_ = now_ + 160;
        }
    }
    void short_press(int key) {
        switch (key) {
        case ENAGA_KEY_F2:                     // REC: the pads and knobs onto the steps (stopped: ready for PLAY)
            if (on_chain()) { song_rec(!recording_); break; }
            if (mode_ == kSongs) { if (on_list()) ask_export(); break; }
            recording_ = !recording_;
            break;
        case ENAGA_KEY_F3:                     // the help band, on or off, on every page (simon); in the manual: back
            if (mode_ == kHelp) { mode_ = help_back_, bank_ = help_bank_, help_enc_ = false; break; }
            band_ = !band_;
            band_back_at_ = now_;              // (shown at once)
            keep_small(kSmallBand);
            break;
        case ENAGA_KEY_F4:                     // HOUSE: the songs; again: back
            if (on_chain() && chain_view_ != kChainGrid) { chain_stop_hearing(), chain_view_ = kChainGrid; break; }   // (its windows: back to its places)
            if (mode_ == kSongs) { stop_preview(); chain_out(); }
            else { leave_sampling(); open_songs(); }
            break;
        case ENAGA_KEY_F7:                     // GLOBAL, the song's settings; again: back (there TRK mutes, held soloes, simon)
            show_until_ = now_;                // (what holding it does: not over GLOBAL)
            if (mode_ == kHelp) { mode_ = help_back_; break; }
            if (to_global()) break;
            if (on_chain()) { chain_autos_key(false); break; }
            if (autos_shown()) { autos_close(); break; }
            if (mode_ == kOverview) mode_ = kPlaying;
            else { leave_sampling(); mode_ = kOverview, line_ = kSongLine; }
            break;
        case ENAGA_KEY_F8:                     // the pencil: the track's instrument (INSTRU); again: back
            if (mode_ == kTrack || mode_ == kSounds) mode_ = kPlaying;
            else { leave_sampling(); open_track(track_); }
            break;
        default: break;
        }
    }
    void long_press(int key) {
        switch (key) {
        case ENAGA_KEY_F3:                     // F3 held: the manual, on the screen shown (again: back)
            help_enc_ = false;
            if (mode_ == kHelp) { mode_ = help_back_, bank_ = help_bank_; break; }
            if (mode_ == kSampling || mode_ == kChoosePad) leave_sampling();
            help_back_ = mode_, help_bank_ = bank_, help_func_ = false, help_scroll_ = 0, mode_ = kHelp;
            break;
        case ENAGA_KEY_F2:                     // REC held: a sound, from the microphone; the song's page: its file
            if (on_chain()) { ask_song_export(); break; }
            if (track_ == kDrums) enter_sampling();
            else if (is_voice(track_)) record_voice();
            else show_text("MICRO: BATT/VOIX");
            break;
        case ENAGA_KEY_F4:                     // the songs' key held: MODE SIMPLE
            simple_enter();
            break;
        case ENAGA_KEY_F7:                     // F7 held: the AUTOMATIONS
            if (mode_ == kHelp) mode_ = help_back_;
            if (on_chain()) chain_autos_key(true), amp_opened_ = song_lines_ != 0; else autos_open();
            break;
        case ENAGA_KEY_F8:                     // the pencil held: the song's recorded sounds
            if (mode_ == kSounds) mode_ = kPlaying;
            else { leave_sampling(); mode_ = kSounds; }
            break;
        default: break;
        }
    }

    void on_key(int key, bool down) override {
        if (export_key(key, down)) return;
        follow_block();
        touched();
        if (down) splash_ = false;                     // (let go: the key that chose the language, the screen stays)
        if (choose_language_) {                        // the opening screen asks the language: LEFT or RIGHT, nothing else
            if (down && (key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT)) set_language(key == ENAGA_KEY_RIGHT);
            return;
        }
        if (opening_to() >= 0 && down) {               // (a song about to open: only PLAY, kept until it is there, and STOP)
            if (key == ENAGA_KEY_F5) play_waits_ = true;
            if (key == ENAGA_KEY_F6) play_waits_ = false;
            return;
        }
        if (asking_ == kAskRescue) {                   // OK or CLR, nothing else: not lost by a key pressed too soon
            if (down && (key == ENAGA_KEY_OK || key == ENAGA_KEY_CLR)) { asking_ = kAskNone; rescue_song(key == ENAGA_KEY_OK); }
            return;
        }
        if (down && trying() && key != ENAGA_KEY_UP && key != ENAGA_KEY_DOWN && key != ENAGA_KEY_LEFT && key != ENAGA_KEY_RIGHT && key != ENAGA_KEY_OK &&
            key != ENAGA_KEY_OCTAVE_LEFT && key != ENAGA_KEY_OCTAVE_RIGHT && key != ENAGA_KEY_F3 && key != ENAGA_KEY_F5 && key != ENAGA_KEY_F6) end_try();
        if (down && song_look_ >= 0) {                 // (the song shown is the one; a STEP says another)
            if (choosing_song() && key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) song_look_ = -1; else song_settle();
        }
        if (down && key != ENAGA_KEY_F1) trk_with();   // (A-D pushed...: for that track, not the pencil, no solo)
        if (simple()) {
            if (down && !simple_func_ && mode_ != kSampling && mode_ != kChoosePad && trk_stop_play(key)) { simple_trk_ = -1; return; }
            if (!down && key == simple_place_) simple_place_ = -1;
            simple_key(key, down);
            return;
        }
        if (asking_ == kAskNone && tape_key(key, down)) return;
        if (down && key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps && (clr_on() || chain_clr_on())) asking_ = kAskNone;   // (CLR still held: about that STEP)
        if (asking_ != kAskNone && down) {               // a question on screen: OK yes, else no (STOP: no, and the music stops)
            answer(key == ENAGA_KEY_OK);
            if (key != ENAGA_KEY_F6 && key != ENAGA_KEY_F5) return;   // (PLAY: no, and it plays)
        }
        if (writing() && down && write_key(key)) return;
        if (down) note_until_ = 0;
        if (key == ENAGA_KEY_F1) {                 // FUNC: held, the second use of the others; tapped alone, what it changes
            if (down) { func_ = true; func_used_ = false; func_since_ = now_; return; }
            func_ = false;
            if (!func_used_ && now_ - func_since_ < kLongMs && mode_ != kSampling && mode_ != kChoosePad) {
                // (the help: open at FUNC's part; there, again: back to its top)
                if (mode_ != kHelp) { help_back_ = mode_; help_bank_ = bank_; help_scroll_ = 0; mode_ = kHelp; }
                help_func_ = true;
                const int at = help_func_at();
                help_scroll_ = help_scroll_ == at || at == 0 ? 0 : at;
                const int most = help_count() - kHelpRows;
                if (help_scroll_ > most) help_scroll_ = most > 0 ? most : 0;
            }
            return;
        }
        if (func_) func_used_ = true;
        if (down && !func_ && key != ENAGA_KEY_LEFT && key != ENAGA_KEY_RIGHT && key != ENAGA_KEY_F2 && key != ENAGA_KEY_F3 &&
            key != ENAGA_KEY_F5 && key != ENAGA_KEY_F6 && (key != ENAGA_KEY_CLR || func_)) picked_ = -1;   // the note chosen by < >: let go by any other key
        // OK, a group open: back out of it, that alone (simon); and OK again within a second does nothing to the bars or the blocks.
        if (down && key == ENAGA_KEY_OK && !func_ && (mode_ == kPlaying || mode_ == kOverview) && (bank_ >= 0 || ok_quiet())) {
            if (!ok_quiet()) bank_ = clr_bank_ = -1, ok_since_ = now_ | 1u;
            return;
        }
        if (down && (key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT)) ok_since_ = 0;   // (a bar chosen: OK is for it)
        // A group shown (A-D pushed) stays until another key; F3 (its help), REC, PLAY, STOP, CLR and a STEP held work with it.
        if (down && bank_ >= 0 && key > ENAGA_KEY_PUSH_D && key != ENAGA_KEY_CLR && !(func_ && key == ENAGA_KEY_OK) && key != ENAGA_KEY_F2 && key != ENAGA_KEY_F3 &&   // (undo, redo: it stays)
            key != ENAGA_KEY_F5 && key != ENAGA_KEY_F6 && key != ENAGA_KEY_PUSH_VALUE &&
            !(key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) &&
            !(scale_group() && pad_held_row() >= 0 && (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN ||
                                                       key == ENAGA_KEY_OCTAVE_LEFT || key == ENAGA_KEY_OCTAVE_RIGHT)))   // (a pad moved there)
            bank_ = -1;
        if (key >= 0 && key < ENAGA_KEY_COUNT) {
            key_held_[key] = down;
            if (down) {
                key_since_[key] = now_, key_long_[key] = false;
                if (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D) key_turned_[key - ENAGA_KEY_PUSH_A] = false;
            }
        }
        if (down && key == ENAGA_KEY_CLR && !func_ && asking_ == kAskNone && any_trk_held()) {   // (nothing of a track is erased unseen, simon)
            said("PISTE PAR DEFAUT:", "F8, PUIS CLR TENU", false);
            return;
        }
        if (down && !func_ && asking_ == kAskNone && trk_stop_play(key)) return;
        if (taking_ && down && !func_ && any_pad_down() >= 0 && (key == ENAGA_KEY_F2 || key == ENAGA_KEY_F5 || key == ENAGA_KEY_F6)) {
            // A pad just touched for the next take, and held: it was for this key (the same as elsewhere). REC: that pad anew.
            const int row = any_pad_down();
            if (key != ENAGA_KEY_F2 || (takes_.state() == Takes::kWait && takes_.row() == row)) {
                key_long_[key] = true;
                if (key == ENAGA_KEY_F2) { takes_.replace(); return; }
                if (takes_.state() == Takes::kWait) takes_.drop(), leave_sampling();
                else takes_.unchain();
                groove_.set_row_paused(kVoice3, row, key == ENAGA_KEY_F6);
                show_text(key == ENAGA_KEY_F6 ? "NOTE EN PAUSE" : "NOTE JOUE");
                return;
            }
        }
        if (key == ENAGA_KEY_F2 && down && chanson_rec_ && export_state_ == 1) { key_long_[key] = true; stop_export(); return; }   // the song's end
        if (key == ENAGA_KEY_F2 && down && !func_ && is_voice(track_) && pad_held_row() >= 0 &&
            (mode_ == kPlaying || mode_ == kTrack)) {   // a voice: a pad held + REC records (again; LOOPER: its loop)
            key_long_[key] = true;                 // (not REC held as well)
            record_voice();
            return;
        }
        if (step_held_ >= 0 && on_track() && !func_ &&
            (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN || key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT)) {
            if (down) { key_long_[key] = true; step_arrow(key); repeat_at_ = now_ + 350; }   // a STEP held: its note, DUREE
            return;
        }
        if (step_held_ < 0 && (mode_ == kPlaying || scale_group()) && !func_ && pad_held_row() >= 0 &&   // (the pencil: the arrows are its list's, simon)
            (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN)) {   // a pad held + UP/DOWN: all its notes a semitone higher/lower (simon)
            if (down) { key_long_[key] = true; shift_pad(pad_held_row(), key == ENAGA_KEY_UP ? 1 : -1); pad_arrow_ = tuned(track_) || scale_group() ? key : -1; repeat_at_ = now_ + 350; }
            return;
        }
        if (two_ways(key) && !func_ && !(key == ENAGA_KEY_F2 && (mode_ == kSampling || mode_ == kChoosePad))) {
            if (down && ((key == ENAGA_KEY_F2 && (mic_here() || song_file_here())) || key == ENAGA_KEY_F8 || key == ENAGA_KEY_F7 || key == ENAGA_KEY_F4)) {   // what holding it does, while it is held
                show_text(key == ENAGA_KEY_F2 ? (on_chain() ? "TIENS: EXPORTER" : "TIENS: MICRO") : key == ENAGA_KEY_F4 ? "TIENS: MODE SIMPLE" : key == ENAGA_KEY_F7 ? (autos_shown() || (on_chain() && song_lines_) ? "RETOUR" : "TIENS: AUTOMATIONS") : "TIENS: SONS");
                show_until_ = now_ + kLongMs;
            }
            if (key == ENAGA_KEY_F7) { if (down) amp_held_ = amp_opened_ = false; else if (amp_let_go()) return; }
            if (!down && !key_long_[key]) short_press(key);
            return;
        }
        if (on_chain() && chain_key(key, down)) return;
        if (mode_ == kHelp) {        // the help stays until F3 (simon): UP/DOWN go through it; F4 F7 F8 leave it
            if (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN) {
                if (down && help_enc_) { help_enc_ = false; return; }   // (the knobs' test: back to the help)
                if (down) {
                    const int most = help_count() - kHelpRows;
                    help_scroll_ += key == ENAGA_KEY_DOWN ? 1 : -1;
                    help_scroll_ = help_scroll_ > most ? (most > 0 ? most : 0) : help_scroll_ < 0 ? 0 : help_scroll_;
                }
                return;
            }
            if (key == ENAGA_KEY_F4 || key == ENAGA_KEY_F7 || key == ENAGA_KEY_F8) { if (down) mode_ = help_back_; }
            else if (key != ENAGA_KEY_F3 && key != ENAGA_KEY_F5 && key != ENAGA_KEY_F6 && key != ENAGA_KEY_F2) return;
        }
        // (F7 in the song: chain_autos_key; MODE SIMPLE has its own)
        if (key == ENAGA_KEY_F7) {   // F7: the song's settings, GLOBAL (again: back). There, TRK mutes, held soloes (simon:
            if (!down || to_global()) return;   // only in GLOBAL; F7 held + TRK is gone)
            if (mode_ == kOverview) mode_ = kPlaying;
            else { leave_sampling(); mode_ = kOverview, line_ = kSongLine; }
            return;
        }
        if (key == ENAGA_KEY_CLR && !func_ && (clr_down_ || (down && (mode_ == kPlaying || mode_ == kTrack || mode_ == kOverview)))) {
            clr_key(down);                     // once, twice, held (the base screen, the pencil)
            return;
        }
        if (!down) {
            if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) let_go_step(key);
            if (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D && step_held_ >= 0 && mode_ == kPlaying) {
                // A STEP held: A-D pushed opens that page of the step editor (NOTE REPETE LIGNE MESURE, simon).
                step_page_ = key - ENAGA_KEY_PUSH_A;
                step_turned_ = true;                  // (the note stays as it is when the STEP is let go)
                return;
            }
            if (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D && !key_long_[key] && macros_here() && (func_ || !autos_shown())) {
                if (func_) { func_used_ = true; assign_knob(key - ENAGA_KEY_PUSH_A); }   // FUNC + A-D: the setting just turned goes there
                else push_knob(key - ENAGA_KEY_PUSH_A);   // its group of 4 (again: gone)
            }
            return;
        }
        if (step_held_ >= 0 && on_track() && (key == ENAGA_KEY_OCTAVE_LEFT || key == ENAGA_KEY_OCTAVE_RIGHT) &&
            groove_.by_pages(track_)) {   // a STEP held: its note an octave up or down
            const int row = selected_[track_];
            step_turned_ = true;                       // (let go: the note stays)
            if (scope()) { scope_octave(key == ENAGA_KEY_OCTAVE_RIGHT ? 1 : -1); return; }
            if (!groove_.shown_on(track_, row, step_held_, shown_page())) { step_said_until_ = now_ + 1200; show_text("PAS DE NOTE ICI"); return; }
            // Its note alone moves, as it is; the screen follows it to its page.
            const int by = key == ENAGA_KEY_OCTAVE_RIGHT ? 1 : -1, to = shown_page() + by;
            if (to < -kPageMax || to > kPageMax) return;
            if (!groove_.move_shown(track_, row, step_held_, shown_page(), by)) { step_said_until_ = now_ + 1200; show_text(groove_.paged(track_) ? "DEJA UNE NOTE LA" : by > 0 ? "TROP HAUT" : "TROP BAS"); return; }
            groove_.set_octave(track_, to);
            arrow_say(by > 0 ? "NOTE +12" : "NOTE -12");
            return;
        }
        if (track_ == kDrums && mode_ == kPlaying && (key == ENAGA_KEY_OCTAVE_LEFT || key == ENAGA_KEY_OCTAVE_RIGHT)) {
            turn_sub(key == ENAGA_KEY_OCTAVE_RIGHT ? 1 : -1);   // the drums have no octave: the 16 steps before or after, in this bar
            return;
        }
        if (key == ENAGA_KEY_OCTAVE_LEFT || key == ENAGA_KEY_OCTAVE_RIGHT) {   // the black buttons: the octave of the track shown
            if (step_held_ < 0 && !func_ && pad_held_row() >= 0 && (scale_group() || (mode_ == kPlaying && track_ != kDrums))) {   // a pad held: its own note, an octave (simon)
                shift_pad(pad_held_row(), key == ENAGA_KEY_OCTAVE_RIGHT ? 12 : -12);
                return;
            }
            if (mode_ == kOverview && !autos_shown() && !func_) {   // GLOBAL: the pads' too, as in the song (simon, 26 Dec: the same gestures on every level)
                trk_with(), trk_choose();
                if (track_ == kDrums) { show_text("SANS OCTAVE"); return; }
                groove_.set_octave(track_, groove_.octave(track_) + (key == ENAGA_KEY_OCTAVE_RIGHT ? 1 : -1));
                say_octave();
                return;
            }
            if ((mode_ != kPlaying && mode_ != kTrack) || track_ == kDrums) return;   // (no track on screen, or the drums: nothing, simon)
            if (step_held_ >= 0) { step_octave(key == ENAGA_KEY_OCTAVE_RIGHT ? 1 : -1); return; }   // a STEP held: its note
            const int o = groove_.octave(track_) + (key == ENAGA_KEY_OCTAVE_RIGHT ? 1 : -1);
            groove_.set_octave(track_, o);
            show_value("OCTAVE", groove_.octave(track_), true);
            if (mode_ == kTrack && tuned(track_) && !(recording_ && song_clock_.running())) hear_held();
            return;
        }
        if (key == ENAGA_KEY_F4 || key == ENAGA_KEY_F3) {   // with FUNC: free
            return;
        }
        if (func_ && key == ENAGA_KEY_CLR && taking_ && mode_ == kSampling) {   // the take under way: forgotten; a layer: off
            const bool there = takes_.state() == Takes::kLayer || takes_.ready();
            takes_.drop();
            if (there) undo(-1); else show_text("PRISE OUBLIEE");
            return;
        }
        if (func_ && key == ENAGA_KEY_CLR && (on_track() || mode_ == kOverview)) { undo(-1); return; }
        if (func_ && key == ENAGA_KEY_OK && (on_track() || mode_ == kOverview)) { undo(1); return; }
        if (func_ && (mode_ == kTrack || mode_ == kSounds || (mode_ == kSongs && songs_page_ == 1)) &&   // (nothing to copy here: no bar seen)
            (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN || key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT || key == ENAGA_KEY_OK || key == ENAGA_KEY_CLR)) return;
        if (func_ && mode_ == kPlaying && step_held_ < 0 && (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN)) {   // FUNC + UP: copy the bar shown; FUNC + DOWN: paste it
            func_used_ = true;
            copy_or_paste(key == ENAGA_KEY_DOWN);
            return;
        }
        if (autos_shown() && ((func_ && (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN || key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT)) || autos_key(key))) return;
        if (func_ && mode_ == kOverview && (key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN)) {   // the same in GLOBAL: the block shown
            func_used_ = true;
            block_copy_paste(key == ENAGA_KEY_DOWN);
            return;
        }
        if (func_ && step_held_ < 0 && (mode_ == kPlaying || mode_ == kOverview) &&
            (key == ENAGA_KEY_LEFT || key == ENAGA_KEY_RIGHT || key == ENAGA_KEY_SELECT_LEFT || key == ENAGA_KEY_SELECT_RIGHT)) {
            // FUNC + RIGHT: the bar shown (GLOBAL: the block) doubled on the next; LEFT: on the one before. The keys under the screen, which
            // choose the bar, do the same (simon).
            const int by = key == ENAGA_KEY_RIGHT || key == ENAGA_KEY_SELECT_RIGHT ? 1 : -1;
            func_used_ = true;
            if (mode_ == kOverview) duplicate_block(by); else duplicate_bar(by);
            return;
        }
        if (mode_ == kTrack && track_key(key)) return;
        if (mode_ == kSounds && key != ENAGA_KEY_F5 && key != ENAGA_KEY_F6) {
            sounds_key(key);
            return;
        }
        if (key >= ENAGA_KEY_PUSH_A && key <= ENAGA_KEY_PUSH_D) {   // (let go: its group; held: the group reset)
            return;
        }
        if (mode_ == kSongs && key != ENAGA_KEY_F5 && key != ENAGA_KEY_F6 && !(key == ENAGA_KEY_F2 && func_)) {   // (FUNC + REC: there too, as everywhere)
            songs_key(key);
            return;
        }
        if (mode_ == kOverview && overview_key(key)) return;
        const int row = selected_[track_];
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) {
            hold_step(key);                    // a note on it or off when let go (held while a knob turns: that step's)
            return;
        }
        switch (key) {
        case ENAGA_KEY_PUSH_VALUE:             // VALUE pushed: the track's MIX (VOLUME PAN GRAVE AIGU); again: back
            if (song_owner()) { set_amplitude(amplitude_ ? 0 : amplitude_back_); break; }   // (all the automations still, then back)
            if (on_line()) mode_ = kPlaying, bank_ = -1;    // (as A-D pushed)
            if (mode_ == kPlaying) { bank_ = bank_ == kBaseBank ? -1 : kBaseBank; clr_bank_ = bank_; bank_since_ = now_; }
            break;
        case ENAGA_KEY_F5:                     // PLAY (a pad held: that note plays again; else every paused one)
            if (func_) { func_used_ = true; tap_tempo(); break; }   // FUNC + PLAY tapped: the tempo (simon), nothing started
            leave_mic();
            if (preview_on_) stop_preview();               // (F4: a recording heard)
            play_waits_ = !song_clock_.running() && !song_there();   // (watch_play: once all of it is in memory; opening.inc)
            if (!play_waits_ && live_armed_ && export_state_ == 0) begin_live();
            {
                if (pad_held_row() >= 0 && (on_track() || mode_ == kOverview)) { groove_.set_row_paused(track_, pad_held_row(), false); show_text("NOTE JOUE"); }
                else {                             // PLAY alone: every paused note and every track heard again, a solo ended too (simon: one logic)
                    play_unmutes();
                }
            }
            if (!play_waits_) start_song();
            break;
        case ENAGA_KEY_F6:                     // STOP (and the end of a WAV export); a pad held while playing: that note pauses
            if (song_clock_.running() && (on_track() || mode_ == kOverview) && pad_held_row() >= 0) {   // a note held: that note pauses
                groove_.set_row_paused(track_, pad_held_row(), true);
                show_text("NOTE EN PAUSE");
                break;
            }
            if (play_waits_) play_waits_ = false, show_text("PLAY ANNULE");
            stop_export();
            {
                const bool played = song_clock_.running();
                if (tape_row_ >= 0 || (tape_on() && takes_.on())) tape_finish();
                leave_mic();
                if (preview_on_) stop_preview();
                song_clock_.stop();
                if (!song_clock_.running()) keep_later(played);   // (another machine's clock goes on: kept at its STOP, no card write while playing)
            }
            groove_.reset_playhead();
            recording_ = false;
            break;
        case ENAGA_KEY_F2:                     // REC while sampling: stop; FUNC + REC: a sound (as REC held)
            if (mode_ == kSampling && taking_) { takes_.end(); recording_ = false; key_long_[ENAGA_KEY_F2] = true; }   // (the LOOPER: no more takes)
            else if (mode_ == kSampling) { recorder_.stop(); key_long_[ENAGA_KEY_F2] = true; }   // (its letting go: nothing)
            else if (mode_ == kChoosePad) leave_sampling();
            else if (func_) arm_live();            // FUNC + REC: ready to record what comes out (PLAY starts it)
            break;
        case ENAGA_KEY_CLR:                    // (the base screen and the pencil: clr_key)
            if (mode_ == kChoosePad) restore_ = !restore_;
            break;
        case ENAGA_KEY_OK:                     // on a bar not played yet: it plays from now; on the last: it goes
            if (mode_ == kPlaying) toggle_page();
            break;
        case ENAGA_KEY_SELECT_LEFT:            // the buttons under the screen: the bar (a page each)
            turn_page(-1);
            break;
        case ENAGA_KEY_SELECT_RIGHT:
            turn_page(1);
            break;
        case ENAGA_KEY_LEFT:                   // the arrows across: the note before, the next one (simon)
        case ENAGA_KEY_RIGHT:
            if (mode_ == kPlaying) { next_note(key == ENAGA_KEY_RIGHT ? 1 : -1); repeat_at_ = now_ + 400; }
            break;
        case ENAGA_KEY_UP:                     // up the screen: a list, or higher notes
            selected_[track_] = notes_up() ? (row + 1) % kRows : (row + kRows - 1) % kRows;
            break;
        case ENAGA_KEY_DOWN:
            selected_[track_] = notes_up() ? (row + kRows - 1) % kRows : (row + 1) % kRows;
            break;
        default:
            break;
        }
    }

    // A knob's readings, by the hand's speed (knob.hpp): one against a spin is held back or dropped.
    // The detents come from the contacts read in audio() (read_contacts); Enaga's own count, short of some under load,
    // serves only a knob whose contacts haven't moved: its remote control.
    void on_encoder(int encoder, int delta) override {
        if (encoder < 0 || encoder >= 5 || !delta) return;
        if (enaga::event_ms() - contact_at_[encoder] < 1000 && contact_at_[encoder]) return;
        detent(encoder, delta, enaga::event_ms());
    }
    void detent(int encoder, int delta, uint32_t at) {
        if (exporting_ != kNoExport) return;
        KnobTurn t[Knob::kMost];
        const int n = knob_[encoder].read(delta, at, t);
        if (!n) { lg("E", int(at)), lg(" skip ", encoder), lg_end(); }
        for (int i = 0; i < n; i++) turn_knob(encoder, t[i]);
    }
    void take_detents(uint32_t ms) {
        // (no update() for a while: Enaga's menu was open, its knobs are not the song's)
        const bool away = ms - updated_at_ > 400;
        updated_at_ = ms;
        Detents::Seen seen;
        for (int left = 64; left > 0 && detents_.take(seen); left--)
            if (!away) detent(seen.knob, seen.delta, seen.at);
    }
    // Audio context, every block: the five knobs' contacts (Enaga's hal/encoders.c: the same pins, both high at rest).
    void read_contacts() {
#ifdef __TMS320C6X__
        const uint32_t g3 = *reinterpret_cast<const volatile uint32_t *>(0x01E26048u) >> 16;   // GPIO IN_DATA23: bank 3
        const uint32_t g5 = *reinterpret_cast<const volatile uint32_t *>(0x01E26070u) >> 16;   // IN_DATA45: bank 5
        const uint32_t now = (g3 >> 10 & 1u) << 3 | (g3 >> 12 & 1u) << 2 | (g3 >> 14 & 3u) | (g5 & 1u) << 5 | (g5 >> 2 & 1u) << 4 |
                             (g5 >> 4 & 1u) << 7 | (g5 >> 5 & 1u) << 6 | (g5 >> 7 & 3u) << 8;
        if (now == contacts_now_) return;            // (nearly always)
        contacts_now_ = now;
        const uint32_t at = enaga::ms();
        for (int e = 0; e < 5; e++) {
            const uint32_t phase = now >> (2 * e) & 3u;
            if (phase != 3) contact_at_[e] = at ? at : 1;
            const int d = contacts_[e].read(phase);
            if (d) detents_.put(e, d, at);
        }
#endif
    }
    void flush_flips(uint32_t now_ms) {                // (update(): a reading held back and nothing after: the hand's)
        KnobTurn t[Knob::kMost];
        for (int e = 0; e < 5; e++)
            for (int i = 0, n = knob_[e].late(now_ms, t); i < n; i++) turn_knob(e, t[i]);
    }
    void turn_knob(int encoder, const KnobTurn &turn) {
        const int delta = turn.delta;
        end_try();                                 // (a knob sets the track's own)
        for (int k = 0; k < 4; k++) key_turned_[k] = true;   // (A-D held: a knob turned, not a reset asked for)
        follow_block();
        touched();
        if (func_) func_used_ = true;
        trk_knob(encoder);                             // (a TRK pad held: the knob sets that track, it is chosen)
        // The help: A-D turned = the knobs' test (simon: what the unit sends when turned fast, for a better
        // acceleration), all 5 knobs then logged; VALUE otherwise the language.
        if (simple()) {
            if (opening_to() >= 0) return;
            pace_ = turn.pace, fast_ = turn.by, full_ = turn.full;
            tempo_fast_ = fast_ >= 2 ? 2 : 1;
            simple_turn(encoder, delta);
            log_simple(encoder, delta, turn);
            return;
        }
        const bool knob_test = mode_ == kHelp && (encoder < 4 || help_enc_);
        if (mode_ == kHelp && encoder == 4 && !knob_test) { set_language(!english()); return; }
        if (opening_to() >= 0) return;
        if (mode_ == kHelp && !knob_test) return;
        const bool tempo = encoder == 4 && mode_ != kHelp && func_;   // FUNC + VALUE: the tempo, on every screen (simon)
        const int raw = delta;
        const uint32_t gap = turn.gap;
        if (!tempo && clr_turn(encoder)) return;
        if (writing()) { if (encoder == 4 && !tempo) write_icon((write_icon_ + kFavourites + (delta > 0 ? 1 : -1)) % kFavourites); return; }
        if (on_chain() && !tempo) { pace_ = turn.pace, fast_ = turn.by, full_ = turn.full, tempo_fast_ = fast_ >= 12 ? 10 : fast_ >= 8 ? 5 : fast_ >= 2 ? 2 : 1; chain_turn(encoder, delta); return; }
        if (on_chain()) { tempo_fast_ = turn.by >= 12 ? 10 : turn.by >= 8 ? 5 : turn.by >= 2 ? 2 : 1; chain_tempo_turn(delta); return; }
        if (mode_ == kSongs && songs_page_ == 1 && encoder == 4 && !tempo) {   // ENREGISTREMENTS: VALUE = its icon, as a song's
            if (live_count_ == 0 || on_folder()) return;
            const char *file = lives_[live_cursor_].name;
            const int now = (live_icon(file) + kFavourites + (delta > 0 ? 1 : -1)) % kFavourites;
            set_live_icon(file, now);
            show_text(kFavouriteNames[now]);
            return;
        }
        if (mode_ == kSongs && songs_page_ == 1 && !tempo) { live_turn(encoder, delta); return; }
        if (mode_ == kSongs && encoder == 4 && !tempo) {         // MORCEAUX: VALUE = the song's icon (simon: the ones he loves marked)
            const int i = song_cursor_;
            if (kid_list()) { show_text("MODE SIMPLE:OK COPIE"); return; }
            if (!song_here(i)) { show_text("MORCEAU VIDE"); return; }
            favourite_[i] = uint8_t((favourite_[i] + kFavourites + (delta > 0 ? 1 : -1)) % kFavourites);
            name_changed(i, kSmallFavourites, true);
            show_text(kFavouriteNames[favourite_[i]]);
            return;
        }
        // Turned fast, a knob goes in bigger steps (on settings with a wide range), by the hand's speed.
        if (encoder >= 0 && encoder < 5) {
            pace_ = turn.pace, fast_ = turn.by, full_ = turn.full;
            lg("E", int(turn.at)), lg(" m", int(mode_)), lg(" ", encoder), lg(" ", raw), lg(">", delta), lg(" ", int(gap > 99999 ? 99999 : gap)), lg(" x", full_ ? 99 : fast_), lg_end();
            tempo_fast_ = fast_ >= 12 ? 10 : fast_ >= 8 ? 5 : fast_ >= 2 ? 2 : 1;
        }
        if (knob_test) {                               // logged: the newest first
            help_enc_ = true;
            for (int i = kKnobLog - 1; i > 0; i--) knob_log_[i] = knob_log_[i - 1];
            KnobLog &l = knob_log_[0];
            l.knob = int8_t(encoder), l.raw = int8_t(raw < -99 ? -99 : raw > 99 ? 99 : raw), l.used = int8_t(delta < -99 ? -99 : delta > 99 ? 99 : delta);
            l.gap = uint16_t(gap > 9999 ? 9999 : gap), l.fast = int8_t(fast_);
            knob_logged_ = knob_logged_ < kKnobLog ? knob_logged_ + 1 : kKnobLog;
            knob_sum_[encoder] += delta * fast_;
            return;
        }
        if (tempo) {
            set_tempo(tempo_ + delta * tempo_fast());
            tempo_until_ = now_ + 2000;                    // (shown large a moment: draw_top)
            return;
        }
        turned_knob_ = encoder, turned_at_ = now_;
        if (encoder < 4) piano_pad_ = -1, amplitude_last_ = false;
        if (encoder < 4 && step_held_ < 0 && !func_) four_ = pencil_synth() && bank_ < 0 ? 0 : four_shown(), four_knob_ = encoder, four_track_ = track_;
        if (pencil_synth() && encoder < 4) {           // the pencil on an instrument: its synthesis, group by group
            if (bank_ < 0) bank_ = clr_bank_ = 0;
            target_turn(bank_target(shown_bank(), encoder), delta);
            return;
        }
        if (mode_ == kTrack && encoder < 4) {          // F8 on a voice: the chosen pad's own
            if (pencil_sound()) drum_sound_turn(encoder, delta);
            else if (track_page_ == 3 || pencil_two()) loop_turn(encoder, delta);
            return;
        }
        if (encoder < 4 && !macros_here()) return;     // (a list: A-D do nothing there)
        if (encoder < 4 && step_held_ >= 0 && mode_ == kPlaying) {   // a STEP held: the step editor's page
            step_turned_ = true;
            step_knob(encoder, delta);
            return;
        }
        if (encoder < 4 && !func_ && picked()) { pick_turn(encoder, delta); return; }   // the note chosen by < >: its own four
        if (encoder < 4) {                             // the base screen, the house: the shortcuts, or the group shown
            if (bank_shown()) {
                target_turn(bank_target(shown_bank(), encoder), delta);
                return;
            }
            // A track's A-D: 4 settings to play with at once; each takes any other of the 3 menus (turned there, then FUNC + that knob, simon).
            if (macro_target(encoder) < 0 && !song_owner() && step_held_ < 0) {   // a free one: how to fill it
                char text[22] = "A LIBRE: FUNC+A";   // (the house: one line; the base screen: two, below)
                text[0] = char('A' + encoder), text[14] = char('A' + encoder);
                show_text(text);
                free_knob_ = encoder, free_until_ = now_ + 4000;
                return;
            }
            target_turn(macro_target(encoder), delta);
            if (on_line() && !autos_shown()) line_until_ = now_ + 2500;
            base_knob_ = encoder, base_owner_ = assign_owner(), base_until_ = now_ + 2000;   // (the help band: it can be changed)
            return;
        }
        if (encoder == 4 && autos_shown() && autos_ == 2) autos_draw_turn(delta);   // (a line opened: the curve chosen)
        else if (encoder == 4 && (song_owner() || autos_shown())) set_amplitude(amplitude_ + 5 * delta);   // VALUE: the line's volume; here, how much everything moves
        else if (encoder == 4) mix_turn(kMixVolume, delta);   // the track's
    }
    // AMPLITUDE AUTO (simon, 24 Dec), VALUE on GLOBAL's line: how far all the automations move, GLOBAL's and the tracks', around
    // their own middle (Groove::set_dose). 0: still; 100: as recorded; 150: longer at their ends. Never kept: a song opens at 100.
    void set_amplitude(int percent) {
        percent = percent < 0 ? 0 : percent > Groove::kDoseMax ? Groove::kDoseMax : percent;
        if (percent == 0 && amplitude_ > 0) amplitude_back_ = amplitude_;
        amplitude_ = percent;
        groove_.set_dose(percent);
        amplitude_last_ = true;
        char text[22] = "AMPLITUDE AUTO: ";
        percent_text(text + 16, percent);
        show_text(text);
    }
    static void percent_text(char *out, int v) {
        int n = 0;
        if (v >= 100) out[n++] = char('0' + v / 100);
        if (v >= 10) out[n++] = char('0' + v / 10 % 10);
        out[n++] = char('0' + v % 10), out[n++] = '%', out[n] = 0;
    }
    // LEFT / RIGHT in GLOBAL (simon): how long the line's automations go round, a track's or GLOBAL's (a track's also by the block, as
    // made: BLOC), 1/2 to 16 bars; by half bars up to 4 (a bar and a half, and
    // they turn against the beat). A notch a length; nothing is lost on the way (a brush on stage: turned back, all is as it was).
    int halves_by(int now, int delta) const {
        static const int8_t kHalves[13] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 24, 32};
        const int least = on_line() ? 0 : 1;
        int to = now;
        if (delta > 0) { for (int i = 12; i > 0; i--) if (kHalves[i] > now) to = kHalves[i]; }
        if (delta < 0) { for (int i = least; i < 13; i++) if (kHalves[i] < now) to = kHalves[i]; }
        return to;
    }
    void auto_turn(int delta) {
        const int now = line_halves(), to = halves_by(now, delta);
        if (to != now) {
            end_touches();
            if (on_line()) groove_.set_track_halves(track_, to, [](void *app) { static_cast<EasyDaw *>(app)->render_pending(); }, this);
            else groove_.set_auto_halves(to);
            auto_look_ = auto_part_ = 0;
            for (int8_t &m : auto_seen_) m = 0;
            for (int8_t &m : auto_next_) m = 0;
        }
        if (to == 0) { show_text("BOUCLE $  BLOC"); return; }   // (each block its own)
        say_halves("BOUCLE $  ", to);                  // ("$": the automations' sign, auto_mark)
    }
    void say_halves(const char *what, int halves) {
        char text[22];
        int n = 0;
        add_text(text, n, what);
        n += halves_text(text + n, halves);
        copy_bytes(text + n, halves > 2 ? " MESURES" : " MESURE", halves > 2 ? 9 : 8);
        show_text(text);
    }
    // Their length in bars: 1/2, 1, 1.5... How many letters.
    int line_halves() const { return on_line() ? groove_.track_halves(track_) : groove_.auto_halves(); }
    int auto_length(char *out) const { return halves_text(out, line_halves()); }
    static int halves_text(char *out, int halves) {
        const int bars = halves / 2;
        int n = 0;
        if (halves == 1) out[n++] = '1', out[n++] = '/', out[n++] = '2';
        else {
            if (bars >= 10) out[n++] = '1';
            out[n++] = char('0' + bars % 10);
            if (halves & 1) out[n++] = '.', out[n++] = '5';
        }
        out[n] = 0;
        return n;
    }
    // GLOBAL, over the blocks: its automations as one more track (simon), always there: whose they are and how long they go
    // round (VALUE's choice; a message takes this line's place a moment), then their loop from end to end, lit where a setting
    // moves, grey where it stays where it was put, with the playhead.
    void line_frame(enaga::Canvas &canvas, int y, int h) {   // the line UP / DOWN chose
        canvas.rect(0, y, 128, 1, 9), canvas.rect(0, y + h - 1, 128, 1, 9);
        canvas.rect(0, y, 1, h, 15), canvas.rect(127, y, 1, h, 15);
    }
    // What A-D are on this track, by name (came_until_: said a moment on its steps as it is chosen, until a pad is played).
    uint32_t came_until_ = 0;
    void draw_knob_names(enaga::Canvas &canvas, int top, int apart) {
        const char *names[4];
        int longest[2] = {};                           // (each column's)
        for (int k = 0; k < 4; k++) {
            const int t = macro_target(k), n = text_length(names[k] = tr(t < 0 ? "-" : target_name(t)));
            if (n > longest[k & 1]) longest[k & 1] = n;
        }
        const int whole = 121 - 6 * longest[1];        // (B and D further left when a name needs it and A and C leave the room: INHARMONIE)
        const int right = whole < 66 && whole > 11 + 6 * longest[0] ? whole : 66;
        for (int k = 0; k < 4; k++) {
            const int x = k & 1 ? right : 2, y = top + (k & 2 ? apart : 0), most = right < 66 ? 10 : 9;
            const char letter[2] = {char('A' + k), 0};
            canvas.text(x, y, letter, 15);
            char name[11] = {};
            for (int i = 0; names[k][i] && i < most; i++) name[i] = names[k][i];
            put_text(canvas, x + 8, y, name, 11);
        }
    }
    void draw_autos(enaga::Canvas &canvas) {
        if (on_line() && now_ < line_until_ && now_ >= show_until_) {   // a track just chosen: what A-D are there
            draw_knob_names(canvas, 103, 8);
            return;
        }
        if (song_owner()) line_frame(canvas, 102, 17);
        const int steps = on_line() ? groove_.loop_steps(track_) : groove_.master_steps(), step = on_line() ? groove_.loop_step(track_) : groove_.master_step();
        if (now_ < show_until_) say(canvas, 2, 104, shown_, 15);
        else {
            char length[8];
            auto_length(length);
            auto_mark(canvas, 0, 104, 12);
            if (on_line()) {
                const char number[2] = {trk_number(track_), 0};
                canvas.text(14, 104, number, 12);
                say(canvas, 26, 104, track_title(groove_, track_), 12);
            } else if (amplitude_ != 100) {            // (AMPLITUDE AUTO, turned)
                char text[12];
                int n = 0;
                for (const char *s = tr("AMPLI"); *s; s++) text[n++] = *s;
                text[n++] = ' ';
                percent_text(text + n, amplitude_);
                put_text(canvas, 14, 104, text, 15);
            } else say(canvas, 14, 104, "AUTO GLOBAL", 12);
            const bool block = line_halves() == 0;
            say_right(canvas, 128, 104, block ? "BLOC" : "MES.", 9);
            if (!block) say_right(canvas, 100, 104, length, 15);
        }
        if (on_line() && !groove_.own_loop(track_)) {  // the block's: some of its settings a frame, shown once all were looked at
            auto_part_ = groove_.block_moves(track_, auto_part_, auto_next_);
            if (auto_part_ == 0) for (int i = 0; i < Groove::kAutoSteps; i++) auto_seen_[i] = auto_next_[i], auto_next_[i] = 0;
        } else for (int i = 0; i < kSteps; i++, auto_look_ = (auto_look_ + 1) % Groove::kAutoSteps)   // (a bar looked at each frame)
            auto_seen_[auto_look_] = auto_look_ >= steps ? int8_t(0) : int8_t(on_line() ? groove_.loop_moves(track_, auto_look_) : groove_.auto_moves(auto_look_));
        const int tall = 1 + (amplitude_ * 4 + 50) / 100;   // (what moves, as tall as AMPLITUDE AUTO lets it)
        for (int from = 0; from < steps; from += kSteps) {      // each bar, a gap after it
            const int to = from + kSteps < steps ? from + kSteps : steps, x = 1 + from * 126 / steps;
            canvas.rect(x, 117, 1 + to * 126 / steps - x - 1, 1, 4);
        }
        for (int x = 0; x < 126; x++) {
            const int from = x * steps / 126, to = (x + 1) * steps / 126;
            int most = 0;
            for (int s = from; s == from || s < to; s++) most = auto_seen_[s] > most ? auto_seen_[s] : most;
            if (most > 0) canvas.rect(1 + x, most > 1 ? 117 - (tall > 5 ? 5 : tall) : 114, 1, most > 1 ? (tall > 5 ? 5 : tall) : 3, most > 1 ? 15 : 5);
        }
        if (step >= 0) canvas.rect(1 + step * 126 / steps, 111, 2, 7, 9);
    }
    void number_right(enaga::Canvas &canvas, int right, int y, int v, uint8_t grey) {
        const char text[3] = {v >= 10 ? char('0' + v / 10) : char('0' + v), v >= 10 ? char('0' + v % 10) : char(0), 0};
        say(canvas, right - (v >= 10 ? 12 : 6), y, text, grey);
    }

    // A track's effects (F8, page EFFETS): A HAUTEUR, B ECHO, C DUREE, D FILTRE;
    // on F8 with FUNC, A FORCE, B REVERB (the voices' FLOU), C and D the track's own two.
    const char *effect_name(int track, int k, bool second) const {
        if (second) {
            if (k == 0) return "FORCE";
            // ("> ": a send to the song's effect, set in GLOBAL, simon; the voices' FLOU is their own)
            if (k == 1) return is_voice(track) ? "FLOU" : "> REVERB";
            return kFxNames[groove_.kind(track)][k - 2];
        }
        static const char *const kFirst[4] = {"HAUTEUR", "> DELAI", "DUREE", "FILTRE"};   // (DELAI: the sound sent to the song's delay; ECHO is the notes played again, ECHO MIDI)
        return kFirst[k];
    }
    static int effect_param(int k, bool second) {
        static const int kFirst[4] = {kPitch, kEcho, kLength, kFilter}, kSecond[4] = {kVelocity, kReverb, kFx1, kFx2};
        return second ? kSecond[k] : kFirst[k];
    }

    void on_transport(int what, uint32_t) override {
        touched();
        if (what == ENAGA_TRANSPORT_STOP) {
            groove_.reset_playhead();
            if (chanson_on_) { chanson_on_ = false; chanson_rewind_ = true; }   // the song stops too, back to its start
            if (song_clock_.outside()) stopped_outside_ = true;
        }
    }

    // The two chips (chips.hpp) are woken once the app is open, never in init(): started there they froze a unit (24 Dec), woken a
    // little after they didn't. Once, a while after the first screen, nothing playing or sounding. PUCES.BIN is 1 meanwhile: found so at
    // the next start, the unit froze; the chips are then left asleep for good, said once (2). The file deleted: tried again.
    enum Waking : int { kAsleep, kAwake, kNoAnswer, kLeftAsleep };
    static constexpr uint32_t kWakeAfter = 2500;
    int waking_ = kAsleep;
    bool waking_said_ = false;                         // still to be said
    uint32_t first_drawn_ = 0;
    void wake_chips(uint32_t ms) {
        if (waking_said_ && !splash_ && !choose_language_)      // (seen: not under the opening screens)
            waking_said_ = false, save_waking(2), show_text("PUCES NON REVEILLEES"), show_until_ = ms + 5000;
        if (waking_ != kAsleep || first_drawn_ == 0 || ms - first_drawn_ < kWakeAfter) return;
        if (song_clock_.running() || exporting_ != kNoExport || mode_ == kSampling || decks_.leaving() || !groove_.sends_silent()) return;
        const int left = load_waking();
        if (left > 0) {
            waking_ = kLeftAsleep, waking_said_ = left == 1;
            return;
        }
        save_waking(1);
        waking_ = load_waking() == 1 && chips::start() ? kAwake : kNoAnswer;   // (no witness kept: not tried)
        save_waking(0);
    }
    void update(uint32_t ms) override {
        wake_chips(ms);
        take_note();
        if (length_turned_ && step_held_ < 0 && now_ - length_at_ > 700) grow_for_length();   // (the note chosen with < >: the knob at rest)
        if (stopped_outside_ && !song_clock_.running()) stopped_outside_ = false, keep_later(true);   // (as STOP does)
        song_clock_.poll();                    // (Enaga's clock starts as the first step is heard: app/lead.hpp)
        ahead_.main_alive();
        if (exporting_ == kExporting) { now_ = ms; run_export(); return; }
        take_detents(ms);
        flush_flips(ms);                       // (a knob reading held back: taken now if nothing came after)
        groove_.set_meters(true, mode_ == kOverview);   // (the bar at the top is always there; the mix's in GLOBAL only)
        if (mode_ == kPlaying && bank_ >= 0 && bank_ < 4 && step_held_ < 0) menu_group_ = bank_;   // (opened again there)
        if (groove_.knobs_any()) aim_knobs();  // (STEP + A-D: what each knob moves, its value as set)
        render_pending();                      // the sound first: what audio() filed since (app/ahead.hpp)
        look_card();
        watch_decks();
        for (int r = 0; r < kRows; r++)        // a short press's release, kept back in case the pad landed again
            if (up_held_[r] && enaga::ms() - pad_hit_at_[r] >= kMergeMs) pad_up(r);
        for (int i = 0; i < kTrackCount; i++)
            if (trk_up_held_[i] && enaga::ms() - trk_hit_at_[i] >= kMergeMs) trk_up_held_[i] = trk_down_[i] = false, pad_let_go(kTrackPad[i]);
        now_ = ms;
        if (autos_ && mode_ != kOverview && mode_ != kHelp) autos_ = 0;   // (left by F4, F8, a TRK's menu)
        // Enaga calls this on every turn of its main loop, about once an audio block. A full pass every 4 ms is
        // plenty for the lights and the held keys, and the turns between leave the processor's cache to the audio
        // (each pass's code and memory pushed some of the sound's out: 5 points of its load).
        if (ms - swept_at_ < kSweepMs && swept_at_ != 0) return;
        swept_at_ = ms ? ms : 1;
        if (ms - battery_at_ >= 3000 || battery_at_ == 0) {      // the batteries: warned at 1 of 4, before Enaga's own (0) and its switching off
            battery_at_ = ms ? ms : 1;
            const int level = enaga::system::battery();
            const bool low = level >= 0 && level <= 1;
            if (low && !battery_low_) {
                lg("W", int(now_ / 100)), lg(" PILES", level), lg_end();
                refused_ = false;
                keep_song();
                const bool waits = keeper_.pending() || small_ || chain_unsaved_ || orders_due_ || shelf_waits() || (song_clock_.running() && groove_.blocks_used());
                show_text(refused_ || waits ? "PILES FAIBLES !" : "PILES FAIBLES: SAUVE");   // (SAUVE only when nothing is left to write)
                show_until_ = ms + 5000;
            }
            battery_low_ = low;
        }
        {   // the tick while the song is empty, and a bar more once the first note is in (simon: time to finish recording it)
            const bool running = song_clock_.running(), empty = groove_.empty();
            if (running && !empty && metro_was_empty_) metro_until_ = ms + uint32_t(240000.0f / clock_tempo()) + 1;   // (the 16 STEPs)
            if (!running) metro_until_ = ms;
            metro_was_empty_ = running && empty;
            groove_.set_live_track(decks_.passing(song_clock_.state().position, uint32_t(clock_tempo() * float(ENAGA_CLOCK_PPQN) * (0.2f / 60.0f))) ? int(Groove::kAllAhead) : track_);                    // (the two chains: its pads and knobs at once)
            groove_.set_metronome(running && (empty || int32_t(metro_until_ - ms) > 0), beat_steps());
        }
        copy_some();   // a tick to play along, the song empty
        for (int t = 0; t < kTrackCount; t++)
            for (int r = 0; r < kRows; r++) {
                const uint32_t f = groove_.fired(t, r);
                if (f != seen_fired_[t][r]) {
                    seen_fired_[t][r] = f;
                    flash_until_[t][r] = ms + kFlashMs;
                }
            }
        watch_try();
        if ((recording_ && song_clock_.running()) || clr_down_) follow_block();
        keep_recording_touches();
        groove_.settle_some();                         // (AMPLITUDE AUTO: the movements' middles)
        groove_.settle_holds();                        // (TENUE on the user's own drum sounds: where each is held)
        watch_clr();
        if (preview_.active && int32_t(ms - preview_.until) >= 0) end_preview();
        // The processor's guard: near full, fewer notes at once, so the audio never starves the rest (which
        // would stop the app); back to all once there is room again.
        // It watches the average and, since the last look, the highest block: a block past its time is a click
        // (computed ahead, app/ahead.hpp: a job may take up to 1500, three blocks' time for its two).
        const uint32_t load = ahead_.load_average(), top = ahead_.load_max(true);
        load_top_ = top > load_top_ ? top : load_top_;   // (the journal's MAX)
        // The little chip at the top (simon: a sign to stop adding things, only near the end): the average over some 2 s,
        // so never for a peak; from 75 % (the guard acts at 84, clicks from about 85), gone under 70.
        if (ms - chip_at_ >= 100) {
            chip_at_ = ms;
            chip_load_ += (int(load * 16) - chip_load_) / 16;
            chip_ = chip_load_ >= (chip_ ? 700 : 750) * 16 || groove_.lean() > 0;
        }
        const int lean = groove_.lean();
        if (lean > 0) watch_guard();
        // Only when really near full (simon, twice: it cut too many notes; the sound is lighter now; no click up to 85 % in the emulator): a block close to its time, or a high average.
        if ((load > 890 || top > 1425) && lean < 2) { groove_.set_lean(2); calm_since_ = ms; }
        else if ((load > 840 || top > 1275) && lean < 1) { groove_.set_lean(1); calm_since_ = ms; }
        else if (load > 780 || top > 1125) calm_since_ = ms;
        else if (lean > 0 && ms - calm_since_ > 2000) { groove_.set_lean(lean - 1); calm_since_ = ms; }   // 2 s calm
        if (ms - profiled_at_ >= 1000) {       // each second: what each part of the sound cost (the journal's C)
            profiled_at_ = ms;
            for (int k = 0; k < Groove::kProfCount; k++) profiled_[k] = groove_.profile(k);
            profiled_blocks_ = groove_.profile_blocks();
            if (song_clock_.running() && ms - log_cpu_at_ >= 2000) log_cpu_at_ = ms, log_load(), log_card();   // (the journal)
            if (song_clock_.running() && ms - log_cfg_at_ >= 10000) log_cfg_at_ = ms, log_settings();
            groove_.reset_profile();
        }
        watch_quiet();
        if (!song_clock_.running() && quiet_from_ == 0) log_save(ms);   // the journal onto the card, the music stopped
        if (ms - kept_at_ > kKeepMs && quiet_from_ == 0) {         // now and then, the music onto the card if it changed
            kept_at_ = ms;
            keep_song(true);
        }
        watch_shapes();
        watch_chain();
        watch_chain_clr();
        watch_notes(), watch_note_heard();
        watch_lanes();
        watch_keeper();
        watch_box();
        watch_takes();
        watch_sampling();
        watch_mic();
        long_presses();
        if (simple()) simple_watch(); else watch_tape();
        watch_export();
        live_update();
        watch_chanson();
        watch_stems();
        watch_kits();
        watch_play();
        watch_export_start();
        check_history();
        bend_spring();
        scratch_let_go();
        lights();
        render_pending();                      // (a block filed during this pass: Enaga sleeps until the next one after it)
    }
    // PITCH (MIDI A D) let go: back to 0 as a pitch bend wheel springs back, a quarter of the way each pass (about
    // 60 ms), from 60 ms after the last turn. While recording, the way back is recorded too.
    void scratch_let_go() {                    // SCRATCH: the knob still for a quarter of a second, the hand is off: 0
        if (scratch_track_ < 0 || now_ - scratch_at_ < 250) return;
        const int t = scratch_track_, step = groove_.rec_lane(t, strip_lane(t, Groove::kScratch));
        scratch_track_ = -1;
        groove_.set_hand(-1);
        for (Lane &l : lanes_)
            if (l.active && l.kind == kLaneStrip && l.track == t && l.k == Groove::kScratch) l.value = 0, l.ahead = false;
        if (recording_ && song_clock_.running() && step >= 0) groove_.record_strip(t, Groove::kScratch, step, 0);
        groove_.set_strip(t, Groove::kScratch, 0);
        if (t == track_ && now_ < show_until_) strip_show("SCRATCH", Groove::kScratch, 0);
    }
    void bend_spring() {
        // Held where it is while the knob turns (a pause of 0.4 s between detents keeps it: simon, it came back too
        // soon to pull it aside), then back to 0 in about 0.3 s, whatever the screen's rate.
        if (bend_track_ < 0 || now_ - bend_at_ < 400) { bend_back_at_ = now_; return; }
        const uint32_t ms = now_ - bend_back_at_;
        if (ms < 15) return;
        bend_back_at_ = now_;
        const int t = bend_track_, step = groove_.rec_lane(t, strip_lane(t, Groove::kBend));
        const bool rec = recording_ && song_clock_.running() && step >= 0;
        // While recording, the hand's own lane comes back, and is what is kept on the next steps: the two each wrote
        // their value (the one held, the one coming back) and the pitch jumped up again at every step.
        Lane *hand = nullptr;
        for (Lane &l : lanes_)
            if (rec && l.active && l.kind == kLaneStrip && l.track == t && l.k == Groove::kBend) hand = &l;
        const int v = hand ? hand->value : groove_.strip_get(t, Groove::kBend);
        if (v == 0) { bend_track_ = -1, groove_.hold_bend(-1); return; }
        const int part = int(float(v) * float(ms < 100 ? ms : 100) * (1.0f / 100.0f));
        const int back = part != 0 ? part : v > 0 ? 1 : -1;
        if (hand) hand->value = v - back, hand->ahead = false;
        if (hand) groove_.hold_bend(-1), groove_.record_strip(t, Groove::kBend, step, v - back);   // (let go: the curve goes on, bend_spring no more)
        else groove_.set_strip(t, Groove::kBend, v - back);
    }

    void draw(enaga::Canvas &canvas) override {
        if (exporting_ != kNoExport) {
            if (!audio_off_) render_pending();
            draw_exporting(canvas);
            if (!audio_off_) render_pending();
            return;
        }
        render_pending();                      // (a frame takes about a block: the sound before it, and after the screen)
        thin_ = false;
        if (opening_shows()) { draw_opening(canvas); render_pending(); return; }
        draw_screen(canvas);
        render_pending();
        if (!macros_here()) bank_ = -1;
        if (menu_drum_ && mode_ != kHelp && (bank_ < 0 || track_ != kDrums)) menu_drum_ = false;   // (the menu left: the kit first, next time)
        else if (bank_ >= 0 && !song_owner() && no_group(bank_)) bank_ = 0, clr_bank_ = clr_bank_ == 2 ? 0 : clr_bank_;
        if (!opening() && bank_shown() && shown_bank() != kStepBank) draw_bank(canvas);   // (a STEP held: the grid stays, draw_step_editor)
        if (thin_ && !opening() && mode_ != kHelp && !on_chain() && !(simple() && (mode_ != kSampling || simple_split())) && ((bank_shown() && shown_bank() != kStepBank) || (mode_ != kPlaying && mode_ != kOverview))) lift_screen(canvas);
        if (!opening()) draw_way_out(canvas);
        if (!opening()) draw_assigned(canvas);
        if (!opening()) draw_export(canvas);
        if (asking_ != kAskNone) draw_ask(canvas);
        else if (!opening()) draw_box(canvas);
        if (battery_low_ && (now_ / 600) % 2 == 0 && now_ >= show_until_ && now_ >= note_until_) {   // (never over a message) blinking at the bottom: time to plug in or change the batteries
            canvas.rect(0, 112, 128, 14, 15);
            say(canvas, 16, 116, "PILES FAIBLES !", 0);
        }
        if (first_drawn_ == 0) first_drawn_ = enaga::ms() | 1u;
    }
    // A STEP held (simon): the grid stays, so FORCE (brightness), DUREE (width, tail) and the octave are seen changing on
    // the note; the step held framed, and under the grid what A-D do: the note's three and D, the bar turned.
    // LEFT / RIGHT on the base screen (simon): from note to note in time, whatever its line, its octave page or its bar (a
    // chord: from its lowest note up; the drums: down the lines); past the last one, the first again. The screen follows,
    // and the note chosen has A-D: HAUTEUR DUREE FORCE DECALAGE, shown at the bottom, until another key or a pad.
    int picked_ = -1, picked_track_ = 0, picked_row_ = 0, picked_page_ = 0, picked_block_ = 0;
    bool picked() const {                                 // still that note, still on screen
        return picked_ >= 0 && mode_ == kPlaying && step_held_ < 0 && !bank_shown() && picked_track_ == track_ && picked_row_ == selected_[track_] &&
               picked_page_ == shown_page() && picked_block_ == groove_.block() && id_bar(picked_) == page() && id_sub(picked_) == sub() &&
               groove_.shown_on(track_, picked_row_, picked_, picked_page_);
    }
    // A note's place in time, then in its chord: one number to compare.
    int note_place(int row, int octave, int step) const {
        const int bar = id_bar(step), per_bar = groove_.stretch(track_, row, bar), at = id_sub(step) * kSteps + step % kSteps;
        return (bar * 65536 + at * 65536 / (per_bar < 1 ? 1 : per_bar)) * 64 + (octave + kPageMax) * kRows + row;
    }
    void next_note(int by) {
        const int bars = track_bars(), subs = track_ == kDrums ? 4 : 1;
        const int from = picked() ? note_place(picked_row_, picked_page_, picked_) : (page() + (by > 0 ? 0 : 1)) * 65536 * 64 - (by > 0 ? 1 : 0);   // (none chosen: the bar shown)
        int best = -1, best_at = 0, end = -1, end_at = 0;  // the nearest that way; the first of all (backwards: the last)
        for (int r = 0; r < kRows; r++)
            for (int step_bar = 0; step_bar < bars && step_bar < row_bars(r); step_bar++)
                for (int sb = 0; sb < subs; sb++) {
                    const int n = groove_.count_page(track_, r, step_bar, sb), left = groove_.stretch(track_, r, step_bar) - sb * kSteps;
                    for (int i = 0; i < n && i < left && i < kSteps; i++) {
                        const int step = step_id(step_bar, sb, i);
                        const uint32_t notes = groove_.step(track_, r, step) ? groove_.shown_pages(track_, r, step) : 0;
                        for (int q = 0; q < kNotePages; q++) {
                            if (!(notes >> q & 1u)) continue;
                            const int at = note_place(r, q - kPageMax, step), code = step * 64 + q * kRows + r;
                            if ((at - from) * by > 0 && (best < 0 || (best_at - at) * by > 0)) best = code, best_at = at;
                            if (end < 0 || (end_at - at) * by > 0) end = code, end_at = at;
                        }
                    }
                }
        if (best < 0) best = end;
        if (best < 0) { show_text("PAS DE NOTE"); return; }
        const int step = best / 64, octave = best % 64 / kRows - kPageMax, row = best % kRows;
        selected_[track_] = row;
        page_[track_] = id_bar(step), sub_[track_] = uint8_t(id_sub(step));
        if (groove_.by_pages(track_)) groove_.set_octave(track_, octave);
        picked_ = step, picked_track_ = track_, picked_row_ = row, picked_page_ = octave, picked_block_ = groove_.block();
        step_said_until_ = now_;
        if (song_clock_.running()) return;
        const int own = groove_.shown_note(track_, row, kPitch, step, octave), force = groove_.step_value(track_, row, kVelocity, step, octave);
        const int f = force < 20 ? 20 : force > 127 ? 127 : force;   // (stopped: heard, at its own pitch and force)
        if (tuned(track_) && own != kNoMovement && !is_octave_mark_v28(own)) groove_.hit_shifted(track_, row, f, own);
        else groove_.hit(track_, row, f);
        if (preview_.active) end_preview();
        if (groove_.kind(track_) != kBass && track_ != kDrums) preview_ = {true, track_, row, now_ + kPreviewMs};
        else groove_.release(track_, row);
    }
    void pick_turn(int k, int delta) {
        const bool far = k == 3 && picked_ >= kMaxSteps;   // (DECALE: the first 16 steps of a bar only)
        step_held_ = picked_;                              // (as with its STEP held)
        if (k == 0) turn(kPitch, delta, "HAUTEUR", true);
        else if (k == 1) turn(kLength, delta * accel(64), "DUREE", false);
        else if (k == 2) turn(kVelocity, delta, "FORCE", false);
        else nudge_turn(delta);
        step_held_ = -1;
        step_said_until_ = far ? now_ + 1200 : now_;
    }
    // The note chosen: its place framed, its four under the grid.
    void draw_picked(enaga::Canvas &canvas) {
        const int row = picked_row_, per_bar = shown_per_bar(row, page()), i = picked_ % kSteps;
        if (per_bar > 0 && i < per_bar) {
            const int x = i * 128 / per_bar, w = (i + 1) * 128 / per_bar - x, y = row_top() - 1 + row_high() * (notes_up() ? kRows - 1 - row : row);
            canvas.rect(x, y, w, 1, 15), canvas.rect(x, y + row_high() - 1, w, 1, 15);
            canvas.rect(x, y, 1, row_high(), 15), canvas.rect(x + w - 1, y, 1, row_high(), 15);
        }
        canvas.rect(0, 103, 128, 22, now_ < step_said_until_ ? 0 : 4);
        if (now_ < step_said_until_) { say(canvas, 2, 110, shown_, 15); return; }
        canvas.rect(63, 104, 1, 20, 8);
        const int pitch = groove_.shown_note(track_, row, kPitch, picked_, picked_page_);
        const int length = groove_.step_value(track_, row, kLength, picked_, picked_page_);
        const int own[4] = {pitch == kNoMovement || is_octave_mark_v28(pitch) ? 0 : pitch, 0,
                            groove_.step_value(track_, row, kVelocity, picked_, picked_page_), groove_.nudge(track_, row, picked_)};
        static const char *const kOwn[4] = {"HAUT", "DUREE", "FORCE", "DECAL"};
        for (int k = 0; k < 4; k++) {
            const int x = (k % 2) * 64 + 2, y = 105 + (k / 2) * 10;
            const char letter[2] = {char('A' + k), 0};
            say(canvas, x, y, letter, 15);
            say(canvas, x + 7, y, k == 0 && english() ? tr("HAUTEUR") : kOwn[k], 9);   // ("HAUT" alone: the arp's UP)
            char value[16];
            if (k == 0 && tuned(track_)) own_name(row, picked_, picked_page_, value);   // (by name: a note out of the GAMME is seen)
            else if (k == 1) note_length_text(value, length, true);
            else label(value, "", own[k], k == 0 || k == 3);
            say_right(canvas, x + 61, y, value, 15);
        }
    }
    void draw_step_editor(enaga::Canvas &canvas) {
        const int row = selected_[track_], bar = page() < track_bars() ? page() : 0, per_bar = shown_per_bar(row, bar);
        const int i = step_key_ - ENAGA_KEY_STEP1;
        if (scope()) {                                     // the line, or the bar, framed: what the keys work on
            const int y = scope() == 3 ? row_top() - 2 : row_top() - 1 + row_high() * (notes_up() ? kRows - 1 - row : row), h = scope() == 3 ? 104 - row_top() : row_high();
            canvas.rect(0, y, 128, 1, 15), canvas.rect(0, y + h - 1, 128, 1, 15);
            canvas.rect(0, y, 1, h, 15), canvas.rect(127, y, 1, h, 15);
        } else if (per_bar > 0 && i >= 0 && i < per_bar) {
            const int x = i * 128 / per_bar, w = (i + 1) * 128 / per_bar - x;
            canvas.rect(x, row_top() - 2, w, 1, 15), canvas.rect(x, 101, w, 1, 15);
            canvas.rect(x, row_top() - 2, 1, 104 - row_top(), 15), canvas.rect(x + w - 1, row_top() - 2, 1, 104 - row_top(), 15);
        }
        canvas.rect(0, 103, 128, 22, 4);                   // as the knobs lie: A B on top, C D below
        canvas.rect(63, 104, 1, 20, 8);
        for (int k = 0; k < 4; k++) {
            const int right = (k % 2) * 64 + 63, x = (k % 2) * 64 + 2, y = 105 + (k / 2) * 10;
            // A letter in white: pushed, it opens its page (the page shown: its letter plain).
            const char *name = "-";
            char value[22] = "";
            const int t = bank_target(kStepBank, k);
            switch (step_page_) {
            case -1:
                name = step_page_name(k);
                if (k == 0 && tuned(track_) && note_held()) own_name(row, step_held_, shown_page(), value);   // (the note as it sounds, moved)
                break;
            case 0:
                if (k == (is_voice(track_) ? 1 : 3)) { name = "DECAL"; label(value, "", groove_.nudge(track_, row, step_held_), true); }
                else if (k == 0 && tuned(track_) && note_held()) { name = english() ? tr("HAUTEUR") : "HAUT"; own_name(row, step_held_, shown_page(), value); }   // (by name, as on the page before)
                else if (k > 0 && !is_voice(track_)) {
                    name = k == 1 ? "DUREE" : "FORCE";
                    if (!note_held()) break;
                    if (k == 1) note_length_text(value, groove_.step_value(track_, row, kLength, step_held_, shown_page()), true);
                    else label(value, "", groove_.step_value(track_, row, kVelocity, step_held_, shown_page()), false);
                }
                else if (t >= 0) { name = k == 0 ? (english() ? tr("HAUTEUR") : "HAUT") : k == 2 ? "DEBUT" : "FIN"; target_text(value, t); }   // ("HAUT" alone: the arp's UP)
                break;
            case 1:
                if (is_voice(track_)) { name = own_name_of(k); own_text(value, k); }
                else if (k == 3) { name = "ACCEL"; label(value, "", rush_now(), true); }
                else if (t >= 0) { name = k == 0 ? "ROULE" : k == 1 ? "DUREE" : "PENTE"; target_text(value, t); }
                break;
            case 2: {   // (the tools: their effect is seen on the grid, no number)
                static const char *const kLine[4] = {"PAS", "ETIRE", "DECALE", "MIROIR"};
                name = kLine[k];
                if (k == 0) label(value, "", groove_.count_page(track_, row, bar, sub()), false);
                else if (k == 1) label(value, "", groove_.stretch(track_, row, bar), false);
                break;
            }
            default: {
                static const char *const kBar[4] = {"TRANSPOSE", "HAUT/BAS", "DECALE", "MIROIR"};   // (C D as on LIGNE, simon)
                name = kBar[k];
                break;
            }
            }

            const char letter[2] = {char('A' + k), 0};
            const bool opens = k != step_page_;
            if (opens) canvas.rect(x - 1, y - 1, 7, 9, 15);
            say(canvas, x, y, letter, opens ? 0 : 15);
            say(canvas, x + 7, y, name, step_page_ < 0 ? 15 : 9);
            value[4] = 0;                              // (4 letters at most after the name)
            if (value[0]) say_right(canvas, right, y, value, 15);
        }
        if (now_ < step_said_until_) {                 // (OCTAVE: what it did, over the 4 a moment)
            canvas.rect(0, 103, 128, 22, 0);
            say(canvas, 2, 110, shown_, 15);
        }
    }
    uint32_t step_said_until_ = 0;
    // The help band (F3, simon: on every page, rather than a manual to read): what the keys do here, in the two lines
    // of the top, where the tempo and the track's name were; a key held: what goes with it. Off or on, kept on the
    // card. In a line, a key is bright up to its ':' (drawn as a space), what it does grey; ^ _ { } are the arrows up,
    // down, left, right, ~ a space inside a key. 21 letters a line; nothing held, 18: play or stop and the tempo stay
    // at the right. A held key is told from a played one by its time: a pad played never changes the band.
    static constexpr uint32_t kBandPadMs = 1000;
    int band_pad() const {
        const int r = pad_held_row();
        return r >= 0 && now_ - pad_since_[r] >= kBandPadMs ? r : -1;
    }
    // The help band off, a pad held on the grid of a track whose pads move (tuned): beside its note's name, that it does, in the
    // band's own words (simon had forgotten how). From 0.6 s, so never while playing, to 4 s: a pad held long gets its octave back.
    bool pad_hint() const {
        const int r = pad_held_row();
        if (band_ || r < 0 || !tuned(track_) || func_ || step_held_ >= 0) return false;
        const uint32_t held = now_ - pad_since_[r];
        return held >= 600 && held < 4000;
    }
    bool band_func() const { return func_ && step_held_ < 0 && now_ - func_since_ >= kLongMs; }
    Band band_funcs(bool second) const {
        if (mode_ == kSounds) return {"VALUE:TEMPO PLAY:TAP", ""};
        if (mode_ == kTrack) return second ? Band{pencil_synth() ? "A-D:REGLAGE REC:WAV" : "REC:WAV", ""} : Band{"CLR:ANNULE OK:REFAIT", "VALUE:TEMPO PLAY:TAP"};
        if (second) return {"CLR:ANNULE OK:REFAIT", "A-D:REGLAGE REC:WAV"};
        return {"^:COPIE _:COLLE {}:X2", "VALUE:TEMPO PLAY:TAP"};
    }
    // What the band says; false: this page says it all itself (the microphone).
    bool band(Band *out, bool *held) const {
        const bool playing = song_clock_.running(), voice = is_voice(track_);
        *held = true;
        if (mode_ == kSampling || mode_ == kChoosePad || mode_ == kHelp) return false;
        for (int i = 0; i < kTrackCount; i++)
            if (trk_held_[i] && now_ - trk_since_[i] >= kLongMs) {
                *out = {groove_.muted_now(kTrackOrder[i]) ? "PLAY:ON ENTEND" : "STOP:MUET", trk_used_[i] ? mode_ == kOverview ? "" : "VALUE:VOL" : groove_.solo() == kTrackOrder[i] ? "LACHE:FIN SOLO" : "LACHER:SOLO"};
                return true;
            }
        if (step_held_ >= 0 && on_track() && now_ - step_since_ >= kLongMs) {
            if (!note_held() && !scope()) *out = {"TAPE:MET UNE NOTE", ""};   // (an empty step)
            else if (scope()) *out = {"^_:NOTES {}:DUREES", scope() == 2 ? "TOUTE:LA LIGNE" : "TOUTE:LA MESURE"};
            else *out = {"^_:NOTE   {}:DUREE", track_ == kDrums ? (mode_ == kTrack ? "VALUE:FORCE" : "VALUE:FORCE CLR:ZERO") : "OCT:+-12 VALUE:FORCE"};
            return true;
        }
        if (clr_on()) {                                // (what is held with it says what goes)
            const bool pads = !song_owner(), loop = track_ == kVoice3 && pads;
            const bool list = clr_list_here() && four_shown() < 0;
            *out = {list ? "TENU:PISTE DEFAUT" : "BOUTON:OTE SON $", loop ? "PAD:VIDE SA BOUCLE" : !pads ? "" : mode_ == kPlaying && !bank_shown() ? "PAD:NOTES STEP:ZERO" : "PAD:CE QU'ON VOIT"};
            return true;
        }
        if (band_func()) {   // (its 4 lines: two on the grid's bottom, elsewhere in turn)
            *out = band_funcs(mode_ != kSongs && !band_low() && (now_ - func_since_) / 2500 % 2);
            return true;
        }
        if (tape_here() && tape_row_ >= 0) { *out = {"LACHE:ELLE TOURNE", "FUNC+CLR:OUBLIE"}; return true; }
        if (band_pad() >= 0 && (on_track() || (mode_ == kOverview && playing))) {
            const bool paused = groove_.row_paused(track_, band_pad());   // (what is possible now, only that)
            const char *const clears = "^_:NOTE CLR:OTE";
            const bool own = tuned(track_);            // (OCTAVE too: the pad's own note)
            if (mode_ == kOverview) *out = {paused ? "PLAY:JOUE" : "STOP:PAUSE", ""};
            else if (mode_ == kTrack) *out = {pencil_two() || voice ? "^_:CHOIX" : own ? "^_:ESSAIE OK:PREND" : "^_:SON OK:REGLE",
                                              voice ? (paused ? "REC:MICRO PLAY:JOUE" : playing ? "REC:MICRO STOP:PAUSE" : "REC:MICRO") : paused ? "PLAY:JOUE" : playing ? "STOP:PAUSE" : ""};
            else if (voice) *out = {"^_:NOTE OCT:+-12", paused ? "REC:MICRO PLAY:JOUE" : playing ? "REC:MICRO STOP:PAUSE" : "REC:MICRO"};
            else if (own) *out = {clears, paused ? "OCT:+-12 PLAY:JOUE" : playing ? "OCT:+-12 STOP:PAUSE" : "OCT:+-12"};
            else *out = {clears, paused ? "PLAY:JOUE" : playing ? "STOP:PAUSE" : ""};
            return true;
        }
        *held = false;
        bool moving = false;                           // (a recorded movement among the four: how to take it off)
        for (int k = 0; k < 4 && bank_shown(); k++) moving = moving || target_moving(bank_target(shown_bank(), k));
        const char *const knobs = moving ? "CLR+BOUTON:OTE $" : "A-D=DEFAUT";
        if (now_ < base_until_ && base_owner_ == assign_owner() && !bank_shown() && !picked() && (mode_ == kPlaying || mode_ == kOverview)) {   // A-D just turned (simon: remind that they can be given another setting)
            static const char *const kOne[4] = {"A:ASSIGNABLE. AU MENU", "B:ASSIGNABLE. AU MENU", "C:ASSIGNABLE. AU MENU", "D:ASSIGNABLE. AU MENU"};
            static const char *const kTwo[4] = {":TOURNE PUIS FUNC+A", ":TOURNE PUIS FUNC+B", ":TOURNE PUIS FUNC+C", ":TOURNE PUIS FUNC+D"};
            *out = {kOne[base_knob_], kTwo[base_knob_]}, *held = true;
            return true;
        }
        if (autos_shown()) *out = autos_ == 1 ? Band{"^_:LIGNE {}:BOUCLE", "OK:SES REGLAGES CLR"} : Band{"^_:REGLAGE {}:BOUCLE", "REC,VALUE:TRACE CLR"};
        else if (mode_ == kOverview) *out = bank_shown() ? Band{"OK:SORTIE TRK=SOLO", knobs} : song_owner() ? Band{"^_:PISTE {}:BOUCLE", "VALUE:AMPLITUDE $"} : Band{"^_:PISTE F7:GLOBAL", "VALUE:VOL {}:BOUCLE"};
        else if (writing()) *out = Band{signs_ ? "OCTAVE-:LETTRES" : "OCTAVE+:CHIFFRES", "}:ESPACE CLR:EFFACE"};
        else if (on_chain()) *out = chain_band();
        else if (mode_ == kSongs) *out = songs_page_ == 1 ? (laying_ != kLayNone ? Band{"^_:CHOIX OK:OUI", "AUTRE:NON"} : on_folder() ? Band{"OK:ECOUTE LE MIX", "TRK7:DANS LE LOOPER"} : Band{"OK:ECOUTE A:DEBUT", "TRK5-7:LE CHARGE"}) : Band{"STEP,OK:OUVRE CLR:OTE", "VALUE*NOM REC:EXPORT"};
        else if (mode_ == kSounds) *out = {"^_:CHOIX OK:REGLE", "CLR:EFFACE"};
        else if (mode_ == kTrack) {
            if (pencil_two()) *out = {stem_here() ? "D:REGLE PAD:CHOIX" : shape_sound() >= 0 ? (track_ == kVoice3 ? "A-D:REGLE OK:ECOUTE" : "A-C:REGLE OK:ECOUTE") : "PAD:CHOIX", shape_sound() >= 0 ? "{}:CALE AU TEMPS" : track_ == kDrums ? "&:INSTRU" : track_ == kVoice3 ? "&:BOUCLES" : "&:LE SON"};
            else if (pencil_tape()) *out = tape_on() ? Band{"A-D:REGLE", "PAD~TENU:ENREGISTRE"} : Band{"A:CASSETTE", "&:ETIRER"};
            else if (loops_list()) *out = {"^_:CHOIX OK:REGLE", "CLR:EFFACE REC:MICRO"};
            else if (voice) *out = {track_ == kVoice ? "{}:COUPE REC:MICRO" : "PAD:SON REC:MICRO", "&:ETIRER"};
            else if (kit_open()) *out = kit_view_ == kKitFiles ? Band{"^_:CHOIX OK:IMPORTE", "PAD:CHOIX CLR:RETOUR"} : Band{"^_:CHOIX OK:OUVRE", "CLR:RETOUR"};
            else if (kit_line()) *out = {"OK:MES DOSSIERS", "PAD:UN SEUL SON"};
            else if (pencil_sound()) *out = one_drum() ? Band{"A-D:REGLE OK:ECOUTE", "CLR:DEFAUT &:ETIRER"} : Band{"PAD:CHOIX", "&:ETIRER"};
            else if (track_ == kDrums) *out = one_drum() ? Band{"^_:SON OK:REGLE", own_sound(selected_[kDrums]) ? "CLR:OTE TON SON" : "&:SON, ETIRER"} : Band{"^_:KIT OK:REGLE", "PAD:UN SEUL SON"};
            else *out = {"^_:SON {}:FAMILLE", "OK:PREND A-D:REGLE"};
        } else if (bank_shown()) *out = {menu_drum() ? "TRK1:KIT OK:SORTIE" : "OK:SORTIE TRK*MENU", knobs};
        else if (tape_here()) *out = {"PAD~TENU:ENREGISTRE", "CLR:VIDE LA BOUCLE"};
        else if (track_ == kVoice3 && recording_ && playing) *out = {"PAD~VIDE:BOUCLE", "PAD~PLEIN:COUCHE"};   // (the LOOPER, REC on)
        else {                                         // (OK only where it does something: a bar more, the last one off)
            const int shown = page(), bars = track_bars();
            if (picked()) { *out = {"{}:AUTRE CLR:OTE", "A-D:REGLE LA NOTE"}; return true; }
            *out = {"STEP:POSE {}:NOTES", groove_.by_pages(track_) && shown < bars && !(shown > 0 && shown == bars - 1) ? "OCT:PAGE ^_:LIGNE" : shown >= bars ? "^_:LIGNE OK:AJOUTE" : shown > 0 && shown == bars - 1 ? "^_:LIGNE OK:ENLEVE" : "&:MESURE"};
        }
        return true;
    }
    bool band_low() const { return mode_ == kPlaying && !bank_shown(); }   // the grid: FUNC's other two lines fit under it
    // What the top showed that the band hides (the track, its volume, the tempo, a STEP's NOTE +1): changed, the usual
    // top comes back a moment.
    bool band_result() {
        const uint32_t now = (uint32_t(track_) | uint32_t(groove_.mix(track_, kMixVolume) + 200) << 4 | uint32_t(tempo_) << 14 | uint32_t(groove_.silent(track_)) << 24 |
                             uint32_t(mode_ == kOverview) << 29) ^ uint32_t(groove_.mutes().now) * 2654435761u;
        if (now != band_seen_ || arrow_at_ != band_arrow_) {
            if (band_seen_ != 0 && (arrow_at_ || now != band_seen_)) band_back_at_ = now_ + 1500;
            band_seen_ = now, band_arrow_ = arrow_at_;
        }
        return int32_t(band_back_at_ - now_) > 0;
    }
    int band_line(enaga::Canvas &canvas, int x, int y, const char *text, int most = 128) {   // (returns where it ends)
        const char *s = tr(text);
        int wide = x;                                  // too long for `most`: its gaps half as wide
        for (int i = 0; s[i] && i < 21; i++) wide += 6;
        const int gap = wide > most ? 3 : 6;
        bool key = true;
        for (int i = 0; s[i] && i < 21; i++, x += 6) {
            const char c = s[i];
            if (c == ' ') {                            // a key next, if a ':' comes before the next space
                int j = i + 1;
                while (s[j] == ' ') j++;
                while (s[j] && s[j] != ' ' && s[j] != ':' && !press_sign(s[j])) j++;
                key = s[j] && s[j] != ' ', x += gap - 6;
                continue;
            }
            if (c == ':') { key = false, x += gap - 6; continue; }
            if (press_sign(c)) { x += press_mark(canvas, x, y, c) - 6, key = false; continue; }   // (- 6: the loop's own step)
            if (c == '~') continue;
            const uint8_t grey = key ? 15 : 9;
            if (arrow_sign(c)) { arrow_mark(canvas, x, y, c, grey); continue; }
            const char one[2] = {c, 0};
            put_text(canvas, x, y, one, grey);
        }
        return x;
    }
    void draw_band(enaga::Canvas &canvas, const Band &b, bool held, bool playing) {
        canvas.rect(0, 0, 128, 16, 0);
        // The track's number (simon: always there, clear), in its own box at the left; not in GLOBAL nor the songs, no track there.
        const bool numbered = mode_ != kOverview && mode_ != kSongs;
        const int x = numbered ? 8 : 1;
        if (numbered) canvas.rect(0, 0, 7, 16, 15), tall_number(canvas, 1, 1, trk_number(track_) - '0', 0);
        band_line(canvas, x, 1, b.one, 117);
        int end = 128;                                 // where the second line ends: the tracks after it, if there is room
        if (mode_ == kPlaying && !held && !bank_shown() && groove_.mutes().now != 0) {   // some tracks muted: who is heard (GLOBAL shows it)
            say(canvas, x, 9, "ON ENTEND", 9);
            end = x + 54;
        } else end = band_line(canvas, x, 9, b.two);
        if (held) return;
        if (track_ == kDrums && mode_ == kPlaying && bank_shown() && step_held_ < 0) {   // the band hides the track: one drum, or the kit
            char name[10] = {};
            const char *whole = drum_or_kit();
            int n = 0;
            for (; whole[n] && n < 8; n++) name[n] = whole[n];
            canvas.rect(127 - 6 * n, 8, 1 + 6 * n, 9, 15);
            canvas.text(128 - 6 * n, 9, name, 0);
            end = 128;
        }
        const bool strip = end <= 90 && mode_ != kOverview;
        if (strip) track_strip(canvas, 93, 10, 15, 0);
        if (export_state_ != 0 || live_armed_ || recording_) {   // REC, the recording of what comes out: a blinking dot
            if (live_armed_ || (now_ / 300) % 2) canvas.rect(119, 2, 5, 5, 15), canvas.rect(118, 3, 7, 3, 15), canvas.rect(120, 1, 3, 7, 15);
            else if (chip_) draw_chip(canvas, 117, 0, 15, 0);
        } else if (chip_) {
            draw_chip(canvas, 117, 0, 15, 0);              // (in place of play or stop, as on the other top)
        } else if (playing) {
            for (int i = 0; i < 4; i++) canvas.rect(119 + i, 1 + i, 1, 7 - 2 * i, 15);
        } else {
            canvas.rect(118, 1, 6, 6, 15);
        }
        if (mode_ == kOverview) tiny_number(canvas, 127, 10, tempo_, 15);   // (elsewhere only when it changes, simon)
    }
    static char trk_number(int track) {
        for (int i = 0; i < kTrackCount; i++) if (kTrackOrder[i] == track) return char('1' + i);
        return '?';
    }
    // The 7 tracks above the volume, in the TRK pads' order (simon): full, heard; hollow, muted; a line under the one open. 34 wide.
    void track_strip(enaga::Canvas &canvas, int x, int y, uint8_t ink, uint8_t under) {
        for (int i = 0; i < kTrackCount; i++, x += 5) {
            const int t = kTrackOrder[i];
            canvas.rect(x, y, 4, 4, ink);
            if (groove_.silent(t)) canvas.rect(x + 1, y + 1, 2, 2, under);
            if (t == track_) canvas.rect(x, y + 5, 4, 1, ink);
        }
    }
    // The processor nearly full (chip_): a chip and its legs, 9 by 9, still; blinking while the guard cuts something (simon);
    // nothing at all the rest of the time.
    void draw_chip(enaga::Canvas &canvas, int x, int y, uint8_t ink, uint8_t under) {
        canvas.rect(x - 1, y, 11, 9, under);
        if (groove_.lean() > 0 && (now_ / 250) % 2) return;
        for (int i = 2; i <= 6; i += 2) canvas.rect(x + i, y, 1, 9, ink), canvas.rect(x, y + i, 9, 1, ink);
        canvas.rect(x + 1, y + 1, 7, 7, ink);
        canvas.rect(x + 3, y + 3, 3, 3, under);
    }
    // Top: play or stop, REC, the track; or the help band. The tempo (simon: not all the time, so large, for nothing): in
    // GLOBAL, and elsewhere for 2 s when it changes, in the track's place.
    // The top of the screens: 11 lines (simon, 23 Dec: it took too many), or the help's two lines of text, 16. The screens
    // laid out under the 16 go up by 5 when it is thin (lift_screen); the grid and GLOBAL take taller lines instead.
    static constexpr int kThin = 11;
    bool thin_ = false;
    int row_top() const { return thin_ ? 13 : 20; }
    int row_high() const { return thin_ ? 10 : 9; }
    void lift_screen(enaga::Canvas &canvas) {
        uint8_t *px = canvas.data();
        const bool keys = mode_ == kTrack && pencil_pages(), bank = bank_shown() && shown_bank() != kStepBank;
        const int by = bank && song_owner() ? 4 : 5, end = !bank && (keys || (mode_ == kSongs && !paste_ask_ && laying_ == kLayNone)) ? 119 : 128;   // (GLOBAL's cloth: a whole pattern; the keys' tabs stay)
        __builtin_memmove(px + (18 - by) * 128, px + 18 * 128, uint32_t(end - 18) * 128);
        canvas.rect(0, kThin, 128, 18 - by - kThin, 0);
        if (!(bank && song_owner())) canvas.rect(0, end - by, 128, by, 0);
    }
    // Down in a morceau of the song (simon: what says so?): S and its place, full while the song goes on, an outline
    // when its morceau goes round or the music is stopped. 15 wide, 17 from place 10 on (its number small).
    static constexpr int kBesideMark = 6;             // (letters of a track's name beside it)
    static int mark_wide(int at) { return at < 9 ? 15 : 17; }
    void draw_place(enaga::Canvas &canvas, int x, int y, int at, uint8_t ink, uint8_t under) {
        const bool full = chain_on_ && !chain_hold();
        canvas.rect(x, y, mark_wide(at), kThin, ink);
        if (!full) canvas.rect(x + 1, y + 1, mark_wide(at) - 2, kThin - 2, under);
        const uint8_t on = full ? under : ink;
        const char text[3] = {'S', at < 9 ? char('1' + at) : char(0), 0};
        canvas.text(x + 2, y + 2, text, on);
        if (at >= 9) tiny_number(canvas, x + 15, y + 3, at + 1, on);
    }
    void draw_top(enaga::Canvas &canvas, bool playing) {
        Band says;
        bool held;
        const bool back = band_result();
        const bool files = mode_ == kSongs, global = song_owner() || files, tempo = int32_t(tempo_until_ - now_) > 0;   // (GLOBAL, F4: the song's, no track)
        if (band_ && !simple() && !back && !tempo && band(&says, &held)) { draw_band(canvas, says, held, playing); return; }
        thin_ = true;
        if (export_state_ != 0 || live_armed_) {           // recording: a blinking dot; armed (FUNC + REC): a ring
            static const uint8_t kDisc[9] = {3, 7, 7, 9, 9, 9, 7, 7, 3}, kHole[5] = {3, 5, 5, 5, 3};
            if (export_state_ == 0 || (now_ / 400) % 2)
                for (int y = 0; y < 9; y++) canvas.rect(116 + (9 - kDisc[y]) / 2, 1 + y, kDisc[y], 1, 15);
            else if (chip_) draw_chip(canvas, 116, 1, 15, 0);
            if (export_state_ == 0)
                for (int y = 0; y < 5; y++) canvas.rect(116 + (9 - kHole[y]) / 2, 3 + y, kHole[y], 1, 0);
        } else if (chip_) {
            draw_chip(canvas, 116, 1, 15, 0);              // (simon: in place of play or stop; over the name, it hid its last letters)
        } else if (playing) {
            for (int i = 0; i < 5; i++) canvas.rect(118 + i, 1 + i, 1, 9 - 2 * i, 15);   // a triangle
        } else {
            canvas.rect(117, 2, 7, 7, 15);                                              // a square
        }
        if (global || tempo) {
            char bpm[16];
            label(bpm, "", tempo_, false);
            canvas.text(2, 2, bpm, 15), canvas.text(23, 2, "BPM", 9);
            if (!global) { say(canvas, 47, 2, "TEMPO", 15); return; }
        }
        const int in_song = files ? -1 : song_place();
        const int box = global ? (in_song >= 0 ? 43 : 52) : 21, end = 113;    // (play or stop at the far right; the track: its number, its icon, its name, simon)
        if (!global) {
            icon(canvas, 9, 0, track_icon(groove_.kind(track_)), kIconSize, track_waits(track_) ? 5 : 15);   // (grey: still on its way from the card)
            if (recording_ && (now_ / 250) % 2) canvas.rect(9, 0, kIconSize, kIconSize, 15);   // REC: the icon blinks
        }
        const bool hushed = !global && groove_.silent(track_);
        const char *title = global ? "GLOBAL" : track_title(groove_, track_);
        if (step_held_ >= 0 && mode_ == kTrack && arrow_at_ && now_ - arrow_at_ < 1500) title = arrow_text_;
        if (!global && step_held_ >= 0 && mode_ == kPlaying && !simple())   // the note editor: its page, where the track's name was
            title = arrow_at_ && now_ - arrow_at_ < 1500 ? arrow_text_   // just changed: NOTE, DUREE or FORCE
                  : step_page_ < 0 ? "EDITION" : step_page_name(step_page_);
        if (!global && drum_shown()) title = row_name(selected_[kDrums]);   // one drum being set: its name, not the kit's
        else if (!global && voice_shown()) title = pad_name();              // one pad of a voice: the same
        const uint8_t ink = hushed ? 15 : 0, under = hushed ? 4 : 15;
        canvas.rect(box, 0, end - box, kThin, under);
        if (!global) canvas.rect(0, 0, 8, kThin, under);
        if (files) {                                   // F4: the morceau open, or the song its 16 are of (not a track: simon, 25 Dec)
            char name[20];
            if (slot() >= kChainFirst) chain_name(name, chain_song_, false);
            else label(name, english() ? "SONG" : "MORCEAU", slot() + 1, false);
            put_text(canvas, 83 - 3 * text_length(name), 2, name, ink);
        } else if (global) {
            say(canvas, box + 2, 2, title, ink);
            float l, r;
            groove_.take_master(&l, &r);
            if (in_song >= 0) draw_place(canvas, 82, 0, in_song, ink, under);
            const int bar = in_song >= 0 ? 101 : 92;
            volume_bar(canvas, bar, 111 - bar, 4, groove_.volume(), kVolumeMax, l > r ? l : r, ink, under);
        } else {
            char name[10] = {};                            // (9 letters)
            const char *whole = tr(title);
            int n = 0;
            const int o = simple() && is_voice(track_) && track_ != kVoice3 ? groove_.octave(track_) : 0;
            const int most = in_song >= 0 && title == track_title(groove_, track_) ? (o ? kBesideMark - 3 : kBesideMark) : 9;   // (the track's name makes room for the song's mark; one drum's, one being set, stays whole)
            for (; whole[n] && n < most; n++) name[n] = whole[n];
            if (o && n < 7)   // (MODE SIMPLE: a voice's octave, its line below says REC)
                name[n] = ' ', name[n + 1] = o > 0 ? '+' : '-', name[n + 2] = char('0' + (o < 0 ? -o : o));
            if (in_song >= 0 && text_length(name) <= kBesideMark) draw_place(canvas, 77 - mark_wide(in_song), 0, in_song, ink, under);
            const char number[2] = {trk_number(track_), 0};
            canvas.text(1, 2, number, ink);   // (simon: its TRK pad, always, at the left of its name)
            canvas.text(23, 2, name, ink);
            float l, r;
            groove_.take_meters(track_, &l, &r);
            const float m = l > r ? l : r, g = groove_.track_gain(track_);   // (the sound before the volume: the bar's length says that)
            const int v = groove_.mix_now(track_, kMixVolume);
            const bool turned = volume_track_ == track_ && int32_t(volume_until_ - now_) > 0;
            if (!turned && !hushed) track_strip(canvas, 78, 1, ink, under);
            if (hushed && !turned) canvas.rect(85, 1, 27, 9, ink), say(canvas, 87, 2, "MUET", under);
            else {
                volume_bar(canvas, 78, 34, 7, v, kTrackVolumeMax, g > 1e-3f ? m / g : 0.0f, ink, under);
                if (turned) {                          // (simon: the number only then, small, the name staying)
                    static const uint8_t kVol[5] = {0xAE, 0xAA, 0xAA, 0xAA, 0x4E};   // V, O; L below
                    for (int y = 0; y < 5; y++) {
                        for (int x = 0; x < 3; x++) {
                            if (kVol[y] & (0x80 >> x)) canvas.pixel(78 + x, 1 + y, ink);
                            if (kVol[y] & (0x08 >> x)) canvas.pixel(82 + x, 1 + y, ink);
                        }
                        canvas.rect(86, 1 + y, y == 4 ? 3 : 1, 1, ink);
                    }
                    tiny_number(canvas, 111, 1, v, ink);
                }
            }
        }
    }
    // The volume (simon: one bar, all the time, in place of the vu-meter and its number): as long as the volume is set, and
    // the sound moving inside it, up at once, down slowly.
    float bar_level_ = 0.0f;
    void volume_bar(enaga::Canvas &canvas, int x, int w, int y, int v, int most, float sound, uint8_t ink, uint8_t back) {
        bar_level_ = sound > bar_level_ ? sound : bar_level_ * 0.85f;
        const float db = bar_level_ > 1e-4f ? 20.0f * enaga::dsp::log10(bar_level_) : -80.0f;   // -42 dB to 0
        const int set = (v < 0 ? 0 : v > most ? most : v) * (w - 2) / most;
        const int lit = db <= -42.0f ? 0 : db >= 0.0f ? set : int(float(set) * (db + 42.0f) * (1.0f / 42.0f));
        canvas.rect(x, y, w, 3, ink);
        canvas.rect(x + 1, y + 1, w - 2, 1, back);
        canvas.rect(x + 1, y + 1, set, 1, 9);
        canvas.rect(x + 1, y + 1, lit, 1, ink);
    }
    void draw_screen(enaga::Canvas &canvas) {
        canvas.clear();
        if (opening()) {                             // the opening screen: the icon, big, and the name
            if (!splash_drawn_) splash_drawn_ = true, splash_from_ = now_;
            for (int y = 0; y < 16; y++)
                for (int x = 0; x < 16; x++) {
                    const char c = kLogo[y][x];
                    const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0;
                    if (v) canvas.rect(24 + x * 5, y * 5, 5, 5, uint8_t(v));
                }
            big_text(canvas, 22, 81, "EASYDAW", 15, 2);
            if (choose_language_) {                  // the first time: the language, asked in both (never again)
                canvas.text(2, 108, "< FRANCAIS", 15);
                canvas.text(128 - 6 * 9, 118, "ENGLISH >", 15);
            } else {
                say_mid(canvas, 64, 98, "TOUCHE UN PAD !", 9);
                say_pressed(canvas, 5, 110, "F3 COURT *: AIDE", 15, 15);   // (simon: the two things to know on a first evening, and
                say_pressed(canvas, 5, 120, "F3 LONG =: MANUEL", 15, 15);   // the help's signs learnt by their words)
            }
            return;
        }
        splash_ = false;
        const bool playing = song_clock_.running();
        const int chosen_row = selected_[track_];

        draw_top(canvas, playing);
        render_pending();                      // (the screen in slices, the sound between: a whole frame ate its lead, GLOBAL lost blocks)
        if (mode_ == kOverview) {
            if (autos_) { draw_autos_screen(canvas); return; }
            draw_overview(canvas);
            if (simple()) draw_simple(canvas);
            return;
        }
        if (simple() && track_ == kVoice3 && mode_ == kPlaying) { draw_tapes(canvas), draw_simple(canvas); return; }
        if (tape_here() && mode_ == kPlaying) { draw_tape_screen(canvas); return; }
        // The grid: a row per sound, slice or note (high notes at the top), a bar across, its steps where they fall
        // in time (16 steps: 8 pixels each; 12: 10 or 11).
        const int top = row_top(), row_h = row_high();
        const int page_shown = shown_page();       // the pad and the piano: the octave page shown, the others' notes as lines
        const bool one = one_screen();             // (MODE SIMPLE: all of them here)
        const auto seen = [&](int row, int step) { return one ? groove_.shown_pages(track_, row, step) != 0 : groove_.shown_on(track_, row, step, page_shown); };
        for (int line = 0; line < kRows; line++) {
            if (line & 1) render_pending();
            const int row = notes_up() ? kRows - 1 - line : line;
            const int y = top + line * row_h;
            const bool chosen = row == chosen_row;
            // The bar's steps as they fall in time (its stretch); past its count, the loop again, grey.
            const int bar = page() < track_bars() ? page() : 0, sb = sub(), first = step_id(bar, sb, 0);
            const int per_bar = shown_per_bar(row, bar), n = groove_.count_page(track_, row, bar, sb);
            const int ph = playing ? groove_.playhead(track_, row) : -1;
            const int head = ph >= 0 && id_bar(ph) == bar && id_sub(ph) == sb ? ph - first : -1;
            const bool unplayed = page() >= track_bars();   // a bar not played yet: what would play there, grey
            if (chosen) canvas.rect(0, y - 1, 128, row_h, 3);
            if (groove_.row_paused(track_, row)) for (int x = 0; x < 128; x += 6) canvas.rect(x, y + 4, 3, 1, 15);   // paused: dashed
            // First the held notes' tails (DUREE): a thin line from the note on, as long as it sounds.
            uint64_t tail = 0;   // the empty steps a tail crosses (no dot there)
            for (int step = 0; step < per_bar && !unplayed; step++) {
                if (step >= n || !seen(row, first + step)) continue;
                const float span = groove_.step_span(track_, row, first + step, page_at(row, first + step));
                if (span <= 1.0f) continue;
                const int x = step * 128 / per_bar;
                int end = int(float(x) + span * 128.0f / float(per_bar));
                for (int s = step + 1; s < n && s < per_bar; s++)   // (the line's next note takes over)
                    if (seen(row, first + s)) { const int at = s * 128 / per_bar; if (end > at) end = at; break; }
                canvas.rect(x + 1, y + 3, (end > 128 ? 128 : end) - x - 2, 2, chosen ? 11 : 7);
                for (int s = step + 1; s < per_bar && s < 64 && s * 128 / per_bar + 4 < end; s++) tail |= uint64_t(1) << s;
            }
            // And the line's last note of the bars before, when it still sounds here (4 bars at most, simon).
            for (int b = bar - 1; b >= 0 && !unplayed && steps_long(groove_.kind(track_)); b--) {
                const int from = step_id(b, 0, 0), wide = shown_per_bar(row, b), count = groove_.count_page(track_, row, b, 0);
                int s = (count < wide ? count : wide) - 1;
                while (s >= 0 && !seen(row, from + s)) s--;
                if (s < 0) continue;
                const float left = (float(s) + groove_.step_span(track_, row, from + s, page_at(row, from + s))) / float(wide) - float(bar - b);   // in bars, from this one's start
                int end = left >= 1.0f ? 128 : int(left * 128.0f);
                for (int k = 0; k < n && k < per_bar; k++)
                    if (seen(row, first + k)) { const int at = k * 128 / per_bar; if (end > at) end = at; break; }
                if (end > 1) canvas.rect(0, y + 3, end - 1, 2, chosen ? 11 : 7);
                for (int k = 0; k < per_bar && k < 64 && k * 128 / per_bar + 4 < end; k++) tail |= uint64_t(1) << k;
                break;
            }
            for (int step = 0; step < per_bar; step++) {
                const int x = step * 128 / per_bar, w = (step + 1) * 128 / per_bar - x;
                const bool again = step >= n || unplayed;
                const uint32_t notes = groove_.shown_pages(track_, row, first + step % n);   // (a bit an octave page)
                const int oct = one ? main_page(notes) : page_shown;
                const bool on = (notes >> (oct + kPageMax)) & 1u;
                if (step == head) canvas.rect(x, y - 1, w, row_h, chosen ? 6 : 4);
                // The nearest note on the pages above, and below: a line over the note, or under it; two: 2 pages away or more.
                int up = 0, down = 0;
                for (int q = oct + 1; q <= kPageMax && !up; q++) if (notes >> (q + kPageMax) & 1u) up = q - oct > 1 ? 2 : 1;
                for (int q = oct - 1; q >= -kPageMax && !down; q--) if (notes >> (q + kPageMax) & 1u) down = oct - q > 1 ? 2 : 1;
                if (one) up = up ? 1 : 0, down = down ? 1 : 0;
                if (up | down) {
                    const int lx = x + (w > 3 ? 1 : 0), lw = w > 3 ? w - 2 : w, wide = up == 2 && down == 2;   // (two and two: a pixel more each way)
                    const uint8_t lit = again ? 5 : on ? 15 : 9, under = step == head ? (chosen ? 6 : 4) : chosen ? 3 : 0;
                    if (!on && !wide && up == 2) canvas.rect(lx, y + 3, lw, 1, under);      // (a held note's line passing: thinner there,
                    if (!on && !wide && down == 2) canvas.rect(lx, y + 4, lw, 1, under);    // so it doesn't touch the second one)
                    for (int k = 0; k < up; k++) canvas.rect(lx, y - wide + 2 * k, lw, 1, lit);
                    for (int k = 0; k < down; k++) canvas.rect(lx, y + row_h - 3 + wide - 2 * k, lw, 1, lit);
                    if (!on) continue;
                }
                if (again && on) {
                    canvas.rect(x + (w > 3 ? 1 : 0), y + 2 + up, w > 3 ? w - 2 : w, row_h - 6 - up - down, 5);
                } else if (on) {
                    // The bass and the voices, an octave on the note (the black keys): down, its top cut; up, its bottom; two, more.
                    const int m = groove_.by_pages(track_) ? kNoMovement : groove_.movement(track_, row, kPitch, first + step % n);
                    int o = one ? oct : is_octave_mark_v28(m) ? m - kOctaveMarkV28 : m != kNoMovement && m % 12 == 0 ? m / 12 : 0;
                    o = o < -2 ? -2 : o > 2 ? 2 : o;
                    const int wide = up == 2 && down == 2;
                    const int over = 2 * up - (up ? wide : 0), under = 2 * down - (down ? wide : 0);   // (the lines' room)
                    const int cut = (o < 0 ? -o : o) * (row_h > 9 ? 2 : 1) + over + under, top = o < 0 ? cut : over;
                    // FORCE = brightness; a note shorter than its step, narrower; ROULE = the note cut in its hits.
                    const int id = first + step % n, f = groove_.step_force(track_, row, id, oct);
                    const uint8_t lit = uint8_t(chosen ? 5 + f * 10 / 127 : 3 + f * 6 / 127);
                    const float span = groove_.step_span(track_, row, id, oct);
                    int bw = w > 3 ? w - 2 : w;
                    if (span > 0.0f && span < 1.0f) bw = int(float(bw) * span + 0.5f) < 2 ? 2 : int(float(bw) * span + 0.5f);
                    const int bx = x + (w > 3 ? 1 : 0) + groove_.nudge(track_, row, id) * w / 128, bh = row_h - 2 - cut;   // (DECALE: moved as much)
                    canvas.rect(bx, y + top, bw, bh, lit);
                    // HAUTEUR, the note's own: a small arrow in it, up or down (simon: nothing showed a note had moved). Whole
                    // octaves off the pages have their sign already (the cut above).
                    const int own = groove_.shown_note(track_, row, kPitch, id, oct);
                    if (own != kNoMovement && own != 0 && (!o || one) && !is_octave_mark_v28(own)) {
                        const int mx = bx + bw / 2, my = y + top + (bh - 3) / 2;
                        if (bw >= 5 && bh >= 5) canvas.rect(mx - 1, my + (own > 0 ? 0 : 2), 2, 1, 0), canvas.rect(mx - 2, my + 1, 4, 1, 0);
                        else canvas.rect(bx, own > 0 ? y + top + 1 : y + top + bh - 2, bw, 1, 0);
                    }
                    const int hits = groove_.step_hits(track_, row, id);
                    if (hits > 1) {   // a roll: a notch per hit where it falls (in the note, or ticks after it: DUREE ROUL)
                        for (int h = 1; h < hits; h++) {
                            const int px = bx + int(groove_.step_hit_at(track_, row, id, h) * 128.0f / float(per_bar));
                            if (px > 127) break;
                            if (px < bx + bw) canvas.rect(px, y + top + 2, 1, bh - 2, 0);
                            else canvas.rect(px, y + 2, 1, 4, lit);
                        }
                    }
                } else if (!(step < 64 && (tail >> step) & 1)) {
                    canvas.rect(x + w / 2 - 1, y + 3, 2, 2, step >= n ? 2 : (step * 4) % per_bar == 0 ? 7 : 4);
                }
            }
        }

        if (simple() && mode_ != kHelp && (mode_ != kSampling || simple_split())) { draw_simple(canvas); return; }
        if (on_chain()) {
            if (writing()) canvas.rect(0, thin_ ? 13 : 16, 128, 128, 0), draw_writing(canvas);   // (the song's name)
            else draw_chain(canvas);
            return;
        }
        if (mode_ == kSongs) {
            draw_songs(canvas);
            return;
        }
        if (mode_ == kHelp) {
            draw_help(canvas);
            return;
        }
        if (mode_ == kSounds) {
            draw_sounds(canvas);
            return;
        }
        if (mode_ == kTrack) {
            draw_track(canvas);
            return;
        }
        if (mode_ != kPlaying) {
            draw_sampling(canvas);
            return;
        }

        // Under the grid, a tick under each step where the chosen drum, or the bass, has a recorded movement.
        {
            const int bar = page() < track_bars() ? page() : 0, first = step_id(bar, sub(), 0);
            const int per_bar = shown_per_bar(chosen_row, bar), n = groove_.count_page(track_, chosen_row, bar, sub());
            for (int step = 0; step < n && step < per_bar; step++)
                for (int p = 0; p < kParamCount; p++)
                    if (bar * kSteps < groove_.length(track_, chosen_row) &&
                        (!note_param(p) || !groove_.by_pages(track_) || groove_.shown_on(track_, chosen_row, first + step, shown_page())) &&
                        (note_param(p) ? groove_.shown_note(track_, chosen_row, p, first + step, shown_page())
                                       : groove_.movement(track_, chosen_row, p, groove_.held_step(track_, chosen_row, first + step, groove_.param_lane(track_, chosen_row, p)))) != kNoMovement) {
                        const int x = step * 128 / per_bar, w = (step + 1) * 128 / per_bar - x;
                        if (groove_.by_pages(track_)) canvas.rect(x + w / 2 - 1, 100, 2, 2, 12);   // (a dot: a line says another octave)
                        else canvas.rect(x + (w > 3 ? 1 : 0), 100, w > 3 ? w - 2 : w, 2, 12);
                        break;
                    }
        }

        // The song's 4 blocks, a thin line along the bottom (as the bars at the top, simon): the one on the steps (edited,
        // and playing) bright, the others on grey, off dotted; asked for while playing (from the next bar): blinking.
        for (int b = 0; b < Groove::kBlocks; b++) {
            const int x = b * 32 + 1;
            const bool live = groove_.block() == b, asked = playing && groove_.block_requested() && b == block_view_;
            if (live || (asked && (now_ / 120) % 2)) canvas.rect(x, 126, 30, 2, 15);
            else if (groove_.block_enabled(b)) canvas.rect(x, 126, 30, 2, 5);
            else for (int px = x; px < x + 30; px += 3) canvas.pixel(px, 127, 4);
        }

        // Bottom: the note editor (a STEP held), a knob just turned, or the chosen sound's name, flashing when it plays.
        if (step_held_ >= 0) {
            draw_step_editor(canvas);
        } else if (band_ && band_func() && now_ >= show_until_) {   // the help band, FUNC held: its other two lines
            const Band more = band_funcs(true);
            band_line(canvas, 1, 105, more.one);
            band_line(canvas, 1, 115, more.two);
        } else if (picked()) {
            draw_picked(canvas);
        } else if (now_ < came_until_ && now_ >= show_until_) {   // a track just come to: what A-D are there, as GLOBAL's lines say (simon, 25 Dec)
            draw_knob_names(canvas, 106, 10);
        } else if (now_ < free_until_ && free_knob_ >= 0) {   // a free knob turned: how to fill it
            char one[22] = "A LIBRE. DANS UN MENU", two[22] = "TOURNE, PUIS FUNC+A";
            one[0] = char('A' + free_knob_), two[18] = char('A' + free_knob_);
            say(canvas, 2, 106, one, 15);
            say(canvas, 2, 116, two, 15);
        } else if (now_ < show_until_ && show_until_ == tuned_until_) {   // a pad's note just moved: and how to come back
            say(canvas, 2, 106, shown_, 15);
            say(canvas, 2, 116, "MIDI, A TENU: GAMME", 9);
        } else if (now_ < show_until_ && whole_turned()) {
            say(canvas, 2, 106, shown_, 15);
            say(canvas, 2, 116, "TOUTE LA PISTE", 9);
        } else if (now_ < show_until_ && band_ && track_ == kDrums && now_ < seen_until_ && !song_owner()) {   // (the band hides the top)
            say(canvas, 2, 106, shown_, 15);
            canvas.text(2, 116, drum_or_kit(), 9);
        } else if (now_ < show_until_) {
            bottom_text(canvas, shown_, 15);
        } else {
            const char *name = row_name(chosen_row);
            const uint8_t grey = now_ < flash_until_[track_][chosen_row] ? 15 : 11;
            const bool hint = pad_hint() && page() < track_bars() && !(is_voice(track_) && groove_.voice_length(voice_slot(track_)) == 0);
            if (page() >= track_bars()) {                  // a bar not played yet: how to have it
                char hint[22] = "MESURE 1 - OK: VIDE";
                hint[7] = char('1' + page());
                say(canvas, 2, 106, hint, 15);
                say(canvas, 2, 116, "FUNC+BAS: COLLER", 15);
            } else if (track_ == kVoice3 && stems_.holds(chosen_row)) {
                say(canvas, 2, 106, stem_says(chosen_row), 9);
                char given[22];
                stem_name(chosen_row, given, 22);
                canvas.text(2, 116, given, 15);
            } else if (chanson_here(chosen_row)) {         // pad 8: its song, there or being recorded
                if (chanson_rec_) say(canvas, 2, 110, "CHANSON: REC = FIN", 15);
                else bottom_text(canvas, "CHANSON", grey);
            } else if (track_ == kVoice3 && groove_.loop_length(chosen_row) <= 1) {
                say(canvas, 2, 106, "VIDE: PAD + REC", 15);   // how to fill it
                say(canvas, 2, 116, "PUIS PARLE", 15);
            } else if (track_ != kVoice3 && is_voice(track_) && groove_.voice_length(voice_slot(track_)) == 0) {
                say(canvas, 2, 106, "VIDE: TIENS REC", 15);   // how to fill it
                say(canvas, 2, 116, "PUIS PARLE", 15);
            } else if (hint) {
                big_text(canvas, 2, 103, name, grey, 2);       // (a note's name: 6 letters at most)
                say(canvas, 2, 118, "CETTE PISTE", 9);         // (not the whole song: that is GLOBAL's GAMME PERSO)
                band_line(canvas, 79, 105, "^_:NOTE");
                band_line(canvas, 79, 115, "OCT:+-12");
            } else if (speed_shown()) {                    // the LOOPER: its loop, and why nothing is heard, beside the pads' speed
                const char *const why = loop_says(chosen_row);
                say(canvas, 2, why ? 102 : 110, name, grey);
                if (why) narrow_text(canvas, 2, 110, why, 15);
            } else if (loop_says(chosen_row)) {            // the LOOPER: why nothing is drawn, or heard (simon)
                big_text(canvas, 2, 103, name, grey, 2);
                say(canvas, 2, 118, loop_says(chosen_row), 15);
            } else if (groove_.arp_on(track_)) {           // ARPEGE on: a held note repeats, said beside its name (simon)
                char shown[17];
                int n = 0;
                while (name[n] && n < 16) shown[n] = name[n], n++;
                shown[n] = 0;
                if (n <= 7) big_text(canvas, 2, 104, shown, grey, 2);
                else say(canvas, 2, 110, shown, grey);
                canvas.rect(82, 102, 23, 10, 15);          // (over the octave and its keys)
                say(canvas, 85, 104, "ARP", 0);
            } else {
                bottom_text(canvas, name, grey);
            }
            if (!hint && octave_shown() && page() < track_bars()) {   // the octave page shown, among the 5 (SPLIT: its pads' octave, no pages)
                const int o = groove_.octave(track_), v = o < 0 ? -o : o, wide = track_ == kVoice3 ? 8 : 0;   // (X1/2: four letters)
                for (int q = -kPageMax; q <= kPageMax && groove_.by_pages(track_); q++) canvas.rect(116, 120 - 3 * (q + kPageMax), 10, 2, q == o ? 15 : 4);
                // The octave between the two keys that change it, drawn as they are beside the pads (simon: OCT 0 alone did not
                // say which key); one with nothing further, dim.
                if (!groove_.arp_on(track_)) say(canvas, 76, 104, track_ == kVoice3 ? "VITESSE" : "OCTAVE", 9);
                for (int i = 0; i < 7; i++) {
                    const int half = i < 4 ? i : 3;
                    canvas.rect(76 + i, 117 - half, 1, 2 * half + 1, o > -kPageMax ? 15 : 4);
                    canvas.rect(110 + wide - i, 117 - half, 1, 2 * half + 1, o < kPageMax ? 15 : 4);
                }
                const char says[3] = {o > 0 ? '+' : o < 0 ? '-' : char('0'), char(o ? '0' + v : 0), 0};
                say_mid(canvas, 94 + wide / 2, 114, track_ == kVoice3 ? speed_name(12 * o) : says, 15);
            }
        }
        // All that is under the grid (laid out from line 100) goes up by what the grid's lines gave to the keys under the screen.
        __builtin_memmove(canvas.data() + (100 - kLower) * 128, canvas.data() + 100 * 128, 28 * 128);
        canvas.rect(0, 128 - kLower, 128, kLower, 0);
        draw_under_keys(canvas, "MESURE", max_pages());
    }

    // ---- audio context ----

    // The block is filed with its ticks and input, and the one filed kAheadBlocks blocks ago plays (app/ahead.hpp).
    void audio(const float *in, float *out, uint32_t frames) override {
        read_contacts();
        decks_.send_wires(++midi_block_);
        if (audio_off_) {                          // the export has the groove
            for (uint32_t i = 0; i < 2 * frames; i++) out[i] = 0.0f;
            return;
        }
        const uint32_t began = cycles_now();
        ahead_.audio_began(began);
        if (ahead_.room()) {
            enaga::clock::Tick ticks[kAheadTicks / kJobBlocks];
            enaga::clock::State clock;                 // (the steps' clock, ahead of the one Enaga sends: app/lead.hpp)
            const uint32_t n = song_clock_.block(ticks, kAheadTicks / kJobBlocks, clock);
            ahead_.file(mic_.read(in), ticks, n, clock, midi_block_);
        }
        ahead_.settle();
        if (!ahead_.starving())                    // the main context busy elsewhere: computed here, as much as fits
            for (;;) {
                ahead_.set_ready(decks_.parts_ready(ahead_.part() != 0));
                if (!ahead_.must_render(cycles_now())) break;
                render_next(true);
            }
        if (ahead_.may_spare(cycles_now())) {
            const uint32_t from = cycles_now();
            if (decks_.work_ahead(true, ahead_.spare_room(from))) ahead_.spare_done(cycles_now() - from);
        }
        ahead_.play(out);
        ahead_.audio_took(cycles_now() - began);
        (void)frames;
    }

    // Main context (or audio(), see Ahead): the jobs filed, computed in order.
    void render_pending() {
        // Only the jobs filed so far, then back to the main loop: overloaded for long (the processor past 100 %), the
        // main context would compute forever, its loop would stop and Enaga would drop the app (simon's crash with
        // every track on). This way the loop goes on and audio() computes what's due: clicks, never a crash.
        if (!ahead_.begin()) { render_spare(); return; }
        const uint32_t until = ahead_.queued();
        while (ahead_.rendered() != until) {
            song_clock_.poll();
            if (ahead_.part() == 0) ahead_.take_lead(cycles_now());   // (the blocks already played silent left out)
            ahead_.set_ready(decks_.parts_ready(ahead_.part() != 0));
            if (!ahead_.may_start(cycles_now())) break;
            render_next();
        }
        ahead_.end();
        render_spare();
    }
    // Every job filed is computed: the tracks nobody touches, jobs ahead (Groove::work_ahead), until a job is filed.
    void render_spare() {
        for (bool more = true; more && ahead_.take_spare();) {
            const uint32_t from = cycles_now(), audio_from = ahead_.audio_spent();
            more = decks_.work_ahead();
            if (more) ahead_.spare_done(cycles_now() - from - (ahead_.audio_spent() - audio_from));
            ahead_.end();
        }
    }
    void render_next(bool audio_calls = false) {                       // one part of the next job
        const uint32_t from = cycles_now(), audio_from = ahead_.audio_spent();
        const int part = ahead_.part();
        const bool whole = part == Groove::kDrumPart && !audio_calls && ahead_.time_for_two();   // (the drums' two parts at once: less read again)
        decks_.set_brief(!whole);
        render_job(ahead_.next(), part);
        // its cost: without the audio() calls that came meanwhile (in the main context; none inside audio())
        const uint32_t cost = cycles_now() - from - (ahead_.audio_spent() - audio_from);
        ahead_.part_done(whole ? cost / 2 : cost);
        if (whole) ahead_.part_done(cost / 2);
    }
    static uint32_t cycles_now() {
#ifdef __TMS320C6X__
        uint32_t c;
        __asm__ __volatile__("mvc .s2 TSCL, %0" : "=b"(c));
        return c;
#else
        return 0;
#endif
    }

    // One part of a job's sound (four of Enaga's blocks), from what audio() filed (what audio() itself did before the sound
    // was computed ahead). The mix so far waits in job_left_, job_right_ between two parts.
    void render_job(AheadJob &job, int part) {
        static_assert(kJobParts == Groove::kRenderParts, "a job is computed in the groove's parts");
        constexpr uint32_t frames = kJobFrames;
        float *const left = job_left_, *const right = job_right_;
        const float *const in = job.in;
        float *const out = job.out;
        if (part == 0) {
            enaga_clear(left, int(frames)), enaga_clear(right, int(frames));
            recorder_.process(in, frames);
            // (what is played along to is heard after the clock: the ring, the steps' lead, and 5 blocks for the input and
            // output buffers and the LOOPER's own start: measured from the input to the loop's return, to 2 samples)
            constexpr double late = double((kAheadBlocks + 5) * kHalfFrames + Groove::kStepsLate);
            const double per = double(job.clock.tempo) * double(ENAGA_CLOCK_PPQN) / (60.0 * double(ENAGA_SAMPLE_RATE));
            takes_.heard(frames, double(job.clock.position) + double(decks_.since()) + double(job.clock.fraction) - late * per, per, job.clock.running != 0, uint32_t(late));
        }
        decks_.render_part(part, job, left, right);
        if (part + 1 < kJobParts) return;
        const int air = decks_.on_air();
        const uint32_t fired = decks_.groove[air].fired(kVoice3, kChansonRow);   // the LOOPER's pad 8 played (step or pad): its song
        if (fired != chanson_fired_[air]) {            // (each groove its own count: another on air is no note played)
            chanson_fired_[air] = fired;
            if (deck_slot_[air] == chanson_slot_ && chanson_ready_ && chanson_player_.ready() && !chanson_rec_) chanson_on_ = true;
        }
        if (chanson_on_) chanson_player_.render_add(left, right, int(frames), chanson_player_.rate_for(0.0f), 0.8f, 0.8f);
        if (preview_on_) preview_player_.render_add(left, right, int(frames), preview_player_.rate_for(0.0f), 0.7f, 0.7f);   // F4: a recording heard
        easydaw_sound_out(left, right, out, frames);   // (loops.ti.c)
        if (export_state_ == 1 && live_skip_ > 0) {  // (from the first beat on: its notes are heard that many jobs after PLAY)
            if (job.clock.running) live_skip_ = live_skip_ - 1;
        } else if (export_state_ == 1) {             // the WAV export: what comes out, as 16-bit
            int16_t pcm[2 * kJobFrames];
            const uint32_t n = frames < kJobFrames ? frames : kJobFrames;
            const float *src = chanson_rec_ ? in : out;   // the LOOPER's song: the microphone; else what comes out
            for (uint32_t i = 0; i < 2 * n; i++) {
                const float x = src[i] * 32767.0f;
                pcm[i] = int16_t(x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x);
            }
            const uint32_t taken = export_.write(pcm, n * 4);
            export_bytes_ = export_bytes_ + taken;
            int most = 0;
            for (uint32_t i = 0; i < 2 * n; i++) { const int v = pcm[i] < 0 ? -pcm[i] : pcm[i]; most = v > most ? v : most; }
            if (most > 3) live_loud_ = export_bytes_;   // (the last sound: end_live)
            if (taken < n * 4) export_dropped_ = export_dropped_ + 1;
        } else if (export_state_ == 2) {
            export_state_ = 3;                       // no more writes: the main context closes it
        }
    }

private:
    enum Mode { kPlaying, kChoosePad, kSampling, kSongs, kOverview, kSounds, kTrack, kHelp };
    Mode help_back_ = kPlaying;               // the screen the help is about
    int help_bank_ = -1;                      // and its group open (A-D), there again after
    // A pad held while recording: from when, onto which step.
    struct Held {
        bool active;
        int track, step, page;                  // (page: the octave page it went on)
        uint32_t from;                          // the clock's position
    };

    // The octave page shown on the pad and the piano: the octave the pads play (0 on the other tracks).
    // MODE SIMPLE (simon): no octave pages, the notes of every octave on the one screen, each on its line, the octave a sign on it as the
    // bass's. Several on one STEP: the one nearest the middle, a line over it or under it for the others.
    static int main_page(uint32_t notes) {
        for (int d = 0; d <= kPageMax; d++) for (int q : {-d, d}) if (notes >> (q + kPageMax) & 1u) return q;
        return 0;
    }
    // The LOOPER's: its speed, which only takes the place there when it isn't the plain one.
    bool speed_shown() const { return track_ == kVoice3 && groove_.octave(kVoice3) != 0 && groove_.loop_length(selected_[kVoice3]) > 1 && !stems_.holds(selected_[kVoice3]) && !chanson_here(selected_[kVoice3]); }
    bool octave_shown() const { return speed_shown() || (track_ == kVoice || track_ == kVoice2 ? groove_.voice_length(voice_slot(track_)) != 0 : groove_.by_pages(track_)); }
    bool one_screen() const { return simple() && groove_.by_pages(track_); }
    int page_at(int row, int step) const { return one_screen() ? main_page(groove_.shown_pages(track_, row, step)) : shown_page(); }
    int shown_page() const { return !groove_.by_pages(track_) ? 0 : simple() && step_held_ >= 0 ? held_page_ : groove_.octave(track_); }
    int held_page_ = 0;                                    // (MODE SIMPLE, a STEP held: its note's octave, simple_held)
    // Rows drawn with the first at the bottom: notes (the bass, the voice's melody).
    bool notes_up() const {
        return melodic_slot(track_) >= 0 || (is_voice(track_) && groove_.voice_mode(voice_slot(track_)) != kChop);
    }
    // The LOOPER: a loop muted, without a note, or whose notes are all in bars not shown.
    const char *loop_says(int row) const {
        if (track_ != kVoice3 || groove_.loop_length(row) <= 1) return nullptr;
        if (groove_.row_paused(kVoice3, row)) return "MUETTE: PAD + PLAY";
        static char says[22];
        copy_bytes(says, "JOUE EN MESURE", 14);
        int n = 14;
        for (int bar = 0; bar < track_bars() && bar < 4; bar++)
            for (int i = 0; i < kSteps; i++) {
                if (!groove_.step(kVoice3, row, step_id(bar, 0, i))) continue;
                if (bar == page()) return nullptr;
                says[n++] = ' ', says[n++] = char('1' + bar);
                break;
            }
        says[n] = 0;
        return n > 14 ? says : "AUCUN STEP: SE TAIT";
    }
    const char *row_name(int row) const {
        static char name[16];
        if (melodic_slot(track_) >= 0) {
            note_name(groove_.note(track_, row) + 12 * shown_page(), name);   // (the pad and the piano: as their octave page has it)
            return name;
        }
        if (is_voice(track_)) {
            const int v = voice_slot(track_);
            if (track_ == kVoice3 && groove_.loop_length(row) > 1) {
                static char loop[9] = "BOUCLE 1";
                loop[7] = char('1' + row);
                return loop;
            }
            if (groove_.voice_length(v) == 0) return "REC: ENREG.";
            if (groove_.voice_mode(v) == kChop) return kSliceNames[row];
            note_name(groove_.note(track_, row) + 48 + 12 * shown_page(), name);   // the bass's names: the voice's notes, as low as the bass's
            return name;
        }
        return groove_.sample_length(row) ? "MON SON" : drum_name(row);
    }

    // Writes the music to the card, if it changed since it was last kept.
    // idle (the 5 s keep): the song is read again only if the undo list took a change since the last look (save_to
    // and the compare read 180 KB, a peak in the sound: pads played are touches, not changes), or while recording;
    // once a minute all the same. Else only the other files' serials.
    // Never on its own while the music plays (simon's clicks, 21 Dec: a card write holds the processor for a while,
    // bursts of clicks after a PISTE knob or the volume; none with the card out): kept within 5 s of STOP instead.
    // A save that failed (card out, full, worn) said on the screen, every half minute at most: nothing told before, the
    // song lost at power off.
    bool kept(bool done) {
        if (done || (card_told_ != 0 && now_ - card_told_ < 30000)) return done;
        card_told_ = now_ ? now_ : 1;
        show_text("PAS DE CARTE");
        return false;
    }
    // A file of the open song; one the card refused is remembered (choose_slot: the song isn't left at once).
    bool put(const char *name, const void *data, uint32_t bytes) {
        render_pending();                      // (a file a time, the sound's jobs between them: the tails go on)
        if (save_bytes(name, data, bytes)) return wrote_ = true;
        save_failed_ = refused_ = true;
        return false;
    }
    // The small files a turn of a knob changes (icons, names, CHANSON's recording): at once stopped, else at STOP.
    enum : uint16_t { kSmallFavourites = 1, kSmallNames = 2, kSmallLiveIcons = 4, kSmallChanson = 8, kSmallBand = 16, kSmallClock = 32, kSmallStems = 64, kSmallSimple = 128, kSmallTitles = 256, kSmallSongs = 512 };
    // turned: chosen with a knob, a notch is not a choice yet, and a file at each held the screen: once it rests.
    uint32_t small_rests_ = 0;
    void keep_small(uint16_t which, bool turned = false) {
        small_ |= which;
        if (turned) { small_rests_ = now_ + 700; if (small_rests_ == 0) small_rests_ = 1; return; }
        if (!song_clock_.running() && quiet_from_ == 0) flush_small();
    }
    void flush_small() {
        const uint16_t now = small_;
        small_ = 0;
        if (now & kSmallFavourites) { if (favourites_read_) save_favourites(favourite_); }
        if (now & kSmallTitles) { if (titles_read_) save_titles(title_[0], kTitlesBytes); }
        if (now & kSmallSongs) keep_chain_names();
        if (now & kSmallSimple) save_simple(true, simple_now(), simple_icon_);
        if (now & kSmallBand) save_band(band_);
        if (now & kSmallClock) save_clock_ms(clock_ms_);
        if (now & kSmallNames) live_names_save(live_names_, sizeof live_names_);
        if (now & kSmallLiveIcons) live_icons_save(live_icons_, sizeof live_icons_);
        if (now & kSmallStems) {
            if (stems_.kept()) put(kStemFile, &stems_.ref(), sizeof(StemRef)); else forget_wav(kStemFile);
        }
        if (now & kSmallChanson) put(kChansonFile, chanson_, sizeof chanson_);
    }
    // STOP: the echoes and the reverbs still sound, and a file holds the main context for longer than the sound computed ahead: they
    // were cut (simon, 25 Dec: a big jump at STOP). Nothing goes to the card, the journal neither, before kQuietMs and their end,
    // kQuietMost at most. PLAY before that: all of it at the next STOP. Another song, the app left: at once (keep_song).
    // DUB rings for nearly two bars and 3 s more after the last turn (over a half, for longer): until its end, kQuietDub at most.
    static constexpr uint32_t kQuietMs = 1000, kQuietMost = 4000, kQuietDub = 12000;
    void keep_later(bool played) {
        quiet_played_ = quiet_played_ || played;
        if (quiet_from_ == 0) quiet_from_ = now_ ? now_ : 1;
        if (quiet_played_ && copy_state_ == kNoCopy && export_state_ == 0) show_text("SAUVE...");
    }
    void watch_quiet() {
        if (quiet_from_ == 0) return;
        if (song_clock_.running()) { quiet_from_ = 0; return; }
        const uint32_t since = now_ - quiet_from_;
        if (live_tail_ || since < kQuietMs || (since < kQuietMost && !groove_.sends_silent()) || (since < kQuietDub && groove_.dub_sounds())) {
            if (quiet_played_ && now_ >= show_until_ && copy_state_ == kNoCopy && export_state_ == 0) show_text("SAUVE...");
            return;
        }
        const bool played = quiet_played_;
        quiet_from_ = 0, quiet_played_ = false;
        keep_stopped(played);
    }
    // The music stopped, its tails over: all that waited goes to the card (the sounds a piece at a time: watch_keeper), and STOP says so
    // (simon: a reminder that STOP saves), once it is there. Something else to say: nothing said.
    void keep_stopped(bool played) {
        refused_ = false;
        keep_song();
        keeper_.retry();
        stop_told_ = (played || stop_told_) && !refused_ && copy_state_ == kNoCopy && export_state_ == 0;
    }
    void watch_stop_told() {
        if (!stop_told_) return;
        if (song_clock_.running() || keeper_.failed() || go_slot_ >= 0) { stop_told_ = false; return; }
        if (keeper_.pending()) {
            if (now_ >= show_until_) show_text("SAUVE...");
            return;
        }
        stop_told_ = false;
        show_text("STOP: MORCEAU SAUVE");
    }
    void keep_song(bool idle = false) {
        if (idle && (song_clock_.running() || trying())) return;
        if (!idle) quiet_from_ = 0, quiet_played_ = false;   // (asked for now: another song, the app left)
        end_try();
        const uint16_t later = shelf_held() ? uint16_t(small_ & ~(kSmallStems | kSmallChanson)) : uint16_t(0);   // (stow: only the song's own, the rest is not in RAM)
        small_ &= uint16_t(~later);
        flush_small();
        small_ |= later;
        if (copy_state_ >= kCopying && copy_to_ == slot()) return;   // (a paste onto it under way: its files are being replaced)
        Song &now = now_song_;
        const bool look = !idle || !history_ || changes_ != kept_changes_ || (recording_ && song_clock_.running()) || now_ - kept_look_ms_ > 60000;
        if (look) {
            kept_changes_ = changes_, kept_look_ms_ = now_;
            groove_.save_to(now, tempo_);
            if (look_part_ >= 0 && look_into_ == &now_song_) begin_look();   // (the undo list's look was using it: from its start)
            if (shelf_held()) render_pending();        // (stow, a passage of the song)
        }
        const bool same = !look || same_bytes(&now, &saved_, sizeof now);
        const bool blocks = groove_.blocks_used() && (!song_clock_.running() || shelf_held()) && (!same || groove_.blocks_serial() != blocks_serial_);
        if (blocks) {                                    // the blocks too (stopped: the live one is the song file's)
            groove_.flush_block();
            if (kept(put(kBlocksFile, groove_.block_memory(), groove_.block_bytes()))) blocks_serial_ = groove_.blocks_serial();
        }
        if (groove_.strip_serial() != strip_serial_ || (!same && !strip_kept_)) {   // PISTE of TRK 2-4 (with the song's first file, always)
            groove_.strip_flush();
            if (put(kStripFile, groove_.strip_memory(), Groove::strip_bytes())) strip_serial_ = groove_.strip_serial(), strip_kept_ = true;
        }
        if (groove_.pads_serial() != pads_serial_) {        // GAMME PERSO
            if (put(kPadsFile, groove_.pads_memory(), Groove::pads_bytes())) pads_serial_ = groove_.pads_serial();
        }
        if (groove_.loops_serial() != loops_serial_) {      // the tracks' on theirs (33 KB)
            const uint32_t now_put = groove_.loops_serial();
            if (put(kLoopsFile, &groove_.loops(), sizeof(Groove::Loops))) loops_serial_ = now_put;
        }
        if (groove_.auto_serial() != autos_serial_) {       // GLOBAL's automations on their own loop
            const uint32_t now_put = groove_.auto_serial();
            if (put(kAutosFile, &groove_.autos(), sizeof(Groove::Autos))) autos_serial_ = now_put;
        }
        if (shapes_.serial() != shapes_serial_) {           // ETIREMENT, TRANSPOSE, MODE
            const uint32_t now_put = shapes_.serial();
            if (put(Shapes::kFile, &shapes_.kept(), sizeof(Shapes::Kept))) shapes_serial_ = now_put;
        }
        if (groove_.nudge_serial() != nudge_serial_) {      // DECALE
            if (put(kNudgeFile, groove_.nudge_memory(), Groove::nudge_bytes())) nudge_serial_ = groove_.nudge_serial();
        }
        if (!same_bytes(&assigned_, &kept_assigned_, sizeof assigned_) || groove_.knob_serial() != knob_serial_) {   // FUNC + A-D (and what the offsets below move)
            const Assigned now_put = assigned_;
            if (put(kAssignFile, &now_put, sizeof now_put)) kept_assigned_ = now_put;
        }
        if (groove_.knob_serial() != knob_serial_) {        // STEP + A-D
            if (put(kKnobFile, groove_.knob_memory(), Groove::knob_bytes())) knob_serial_ = groove_.knob_serial();
        }
        if (groove_.synth_serial() != synth_serial_) {      // each drum's own synthesis
            groove_.synth_flush();
            if (put(kSynthFile, groove_.synth_memory(), Groove::synth_bytes())) synth_serial_ = groove_.synth_serial();
        }
        if (groove_.ext_serial() != ext_serial_) {         // the drums' pages past 16 steps
            groove_.ext_flush();
            if (put(kDrumFile, groove_.ext_memory(), groove_.ext_file_bytes())) ext_serial_ = groove_.ext_serial();
        }
        if (same) return;
        if (kept(put(kSongFile, &now, sizeof now))) copy_bytes(&saved_, &now, sizeof now), song_known(slot()), tempos_[slot()] = uint8_t(tempo_);
#ifdef __EMSCRIPTEN__
        if (slot() == 0) {
            g_web_song = now;
            g_web_kept++;
        }
#endif
    }

    // A knob turned while recording: its value goes on each new step the playhead reaches, as long as the hand is on it (kHandMs after
    // the last notch: turned slowly, the wrist turned back, it still is). Then let go (simon, 25 Dec: "reprendre sur l'automation qui était
    // écrite"): the steps written since that last notch take back what they had (Back), and what was recorded goes on from there. Nothing was
    // recorded there: the value stays, up to the first step that has one, a bar at most (a loop of its own: its end).
    static constexpr uint32_t kHandMs = 700;
    struct Back {
        static constexpr int kMost = 192;              // (kHandMs of steps at the fastest tempo, the 8 rows)
        struct Was { int16_t step, value; int8_t row, block; };   // (value: DUB goes past 127)
        bool held;                                     // let go, nothing recorded there: the value stays a while
        int16_t count, passed;                         // the steps written since the last notch; those reached (the others: keep_ahead's)
        Was was[kMost];
        bool has(int step, int row, int block) const {
            for (int i = 0; i < count; i++) if (was[i].step == step && was[i].row == row && was[i].block == block) return true;
            return false;
        }
        void add(int step, int row, int value, int block) {
            if (step >= 0 && count < kMost && !has(step, row, block)) was[count++] = {int16_t(step), int16_t(value), int8_t(row), int8_t(block)};
        }
        // A notch: what was written until now is the hand's for good, but the step to come (`at`: the step now, by row).
        template <class F> void notch(F at) {
            int n = 0;
            for (int i = passed; i < count; i++) if (was[i].step != at(was[i].row)) was[n++] = was[i];
            count = int16_t(n), passed = 0, held = false;
        }
    };
    struct Touch {
        bool active;
        int track, row, value, last_step, steps_left, first_step;   // (first_step: where the last notch was)
        bool all;                               // KEY's 8 pads together
        bool ahead;                             // written on the next step too (keep_ahead)
        uint32_t turned;                        // when, last
        Back back;
    };
    template <class T> bool in_hand(const T &t) const { return now_ - t.turned <= kHandMs; }
    // The hand off: from the first step written since the last notch that had something recorded (or, `own`, past the loop's end), each as it
    // was (`put`). false: none had.
    template <class T, class F> static bool give_back(T &t, bool own, F put) {
        int from = 0;
        while (from < t.back.count && t.back.was[from].value == kNoMovement && !(own && t.back.was[from].step < t.first_step)) from++;
        const bool any = from < t.back.count;
        for (int i = from; i < t.back.count; i++) put(t.back.was[i]);
        t.back.count = t.back.passed = 0;
        return any;
    }
    // Whether the go is over, as the playhead is on `step`. `had`: whether that step has something recorded already.
    template <class T, class F, class H> bool go_over(T &t, bool rec, int step, bool own, F put, H had) const {
        if (!rec) { give_back(t, own, put); return true; }
        if (!t.back.held && !in_hand(t)) {
            const bool ahead = t.back.count > t.back.passed;
            const Back::Was next = ahead ? t.back.was[t.back.count - 1] : Back::Was();
            if (give_back(t, own, put)) return true;
            t.back.held = true;
            if (ahead) t.back.add(next.step, next.row, next.value, next.block);
        }
        if (step < 0 || step == t.last_step) return false;
        for (int i = t.back.count - 1; i >= t.back.passed; i--) {   // the block changed: the step to come was never this one's
            const Back::Was w = t.back.was[i];
            if (w.step < Groove::kExact && !own && w.block != groove_.block()) put(w), t.back.was[i] = t.back.was[--t.back.count];
        }
        t.steps_left--;
        return t.back.held && ((own ? step < t.first_step : t.steps_left <= 0) || had());
    }
    template <class T> bool had_at(const T &t, int step, int row, int movement) const { return movement != kNoMovement && !t.back.has(step, row, groove_.block()); }
    // Whether the step to come is the hand's too.
    template <class T> bool goes_on(T &t, int at, int next, int movement) const {
        if (!t.back.held) return true;
        t.back.count = t.back.passed = 0;
        return movement == kNoMovement && (at < Groove::kExact ? t.steps_left > 1 : next > at);
    }
    // A knob being recorded on a lane of the song's steps (synthesis, strip, colours): the hand goes on from its own
    // value (not from what plays), and keeps it on the next steps for a bar, as touch_ does for the settings.
    enum LaneKind { kLaneSynth, kLaneStrip, kLaneTone };
    struct Lane {
        bool active;
        int kind, track, row, k, value, last_step, steps_left, first_step;
        bool ahead;                             // (as Touch's)
        uint32_t turned;
        Back back;
    };
    Lane &lane_touch(int kind, int track, int row, int k, int playing, int step) {
        Lane *free = nullptr;
        for (Lane &l : lanes_) {
            if (l.active && l.kind == kind && l.track == track && l.row == row && l.k == k) {
                l.last_step = step, l.steps_left = kSteps, l.ahead = false, l.turned = now_, l.first_step = step;
                l.back.notch([&](int) { return step; });
                return l;
            }
            if (!l.active && !free) free = &l;
        }
        if (!free) free = &lanes_[0], end_lane(*free);
        *free = {true, kind, track, row, k, playing, step, kSteps, step, false, now_, {}};
        return *free;
    }
    // The hand's value on the step to come as well, before it is reached: written only once there, the automation being
    // recorded over was heard again for a block or two at each step (a jump back each time, simon: one thing at a time).
    void keep_ahead() {
        if (!recording_ || !song_clock_.running()) return;
        const int head = groove_.master_playhead(), next = head + 1 < groove_.song_steps() ? head + 1 : 0;
        for (int p = 0; p < kParamCount; p++) {
            Touch &t = touch_[p];
            if (!t.active || t.ahead) continue;
            t.ahead = true;
            for (int r = 0; r < kRows; r++) {
                if (t.all || r != t.row) continue;   // (the whole kit: each drum on its own step, as it comes)
                const int at = groove_.playhead(t.track, r), to = at + 1 < groove_.length(t.track, r) ? at + 1 : 0;
                if (const int own = groove_.rec_step(t.track, r, p); own >= Groove::kExact) {
                    const int next_own = groove_.rec_next(t.track, own, groove_.param_lane(t.track, r, p));
                    if (goes_on(t, own, next_own, groove_.movement(t.track, r, p, next_own))) record_touch(t, r, p, next_own);
                }
                else if (at >= 0 && goes_on(t, at, to, groove_.movement(t.track, r, p, to))) record_touch(t, r, p, to);
            }
        }
        if (head < 0) return;
        for (int w = 0; w < kMixCount; w++) {
            Touch &t = mix_touch_[w];
            if (!t.active || t.ahead) continue;
            t.ahead = true;
            const int lane = mix_lane(t.track, w), at = groove_.rec_lane(t.track, lane), to = at < Groove::kExact ? next : groove_.rec_next(t.track, at, lane);
            if (goes_on(t, at, to, groove_.mix_movement(t.track, w, to))) record_touched_mix(t, w, to);
        }
        for (Lane &l : lanes_) {
            if (!l.active || l.ahead) continue;
            l.ahead = true;
            const int lane = lane_number(l), at = groove_.rec_lane(l.track, lane), to = at < Groove::kExact ? next : groove_.rec_next(l.track, at, lane);
            if (goes_on(l, at, to, lane_movement(l, to))) record_lane(l, to);
        }
    }
    void record_touch(Touch &t, int row, int p, int step) {
        t.back.add(step, row, groove_.movement(t.track, row, p, step), groove_.block());
        groove_.record_movement(t.track, row, p, step, t.value);
    }
    void record_touched_mix(Touch &t, int w, int step) {
        t.back.add(step, 0, groove_.mix_movement(t.track, w, step), groove_.block());
        groove_.record_mix(t.track, w, step, t.value);
    }
    int lane_number(const Lane &l) const { return l.kind == kLaneSynth ? synth_lane(l.track, l.row, l.k) : l.kind == kLaneStrip ? strip_lane(l.track, l.k) : tone_lane(l.track, l.k); }
    int lane_movement(const Lane &l, int step) const {
        return l.kind == kLaneSynth ? groove_.synth_movement(l.track, l.row, l.k, step) :
               l.kind == kLaneStrip ? groove_.strip_movement(l.track, l.k, step) : groove_.tone_movement(l.track, l.k, step);
    }
    void clear_lane(const Lane &l, int step) {
        if (l.kind == kLaneSynth) groove_.clear_synth_movement(l.track, l.row, l.k, step);
        else if (l.kind == kLaneStrip) groove_.clear_strip_movement(l.track, l.k, step);
        else groove_.clear_tone_movement(l.track, l.k, step);
    }
    void record_lane(Lane &l, int step) {
        l.back.add(step, 0, lane_movement(l, step), groove_.block());
        put_lane(l, step);
    }
    void put_lane(const Lane &l, int step) {
        if (l.kind == kLaneSynth) groove_.record_synth(l.track, l.row, l.k, step, l.value);
        else if (l.kind == kLaneStrip) groove_.record_strip(l.track, l.k, step, l.value);
        else groove_.record_tone(l.track, l.k, step, l.value);
    }
    void keep_recording_touches() {
        hold_recording_touches();
        keep_ahead();
    }
    // A step as it was, for each kind of knob. Another block's by now (its own loop: the same one): put there.
    bool away(const Back::Was &b, int lane) {
        if (b.step >= Groove::kExact || b.block == groove_.block()) return false;
        groove_.put_in_block(b.block, lane, b.step, b.value);
        return true;
    }
    void put_param(const Touch &t, int p, const Back::Was &b) {
        if (away(b, groove_.lane_of_param(t.track, b.row, p))) return;
        if (b.value == kNoMovement) groove_.clear_movement(t.track, b.row, p, b.step);
        else groove_.record_movement(t.track, b.row, p, b.step, b.value);
    }
    void put_mix(const Touch &t, int w, const Back::Was &b) {
        if (away(b, mix_lane(t.track, w))) return;
        if (b.value == kNoMovement) groove_.clear_mix_movement(t.track, w, b.step);
        else groove_.record_mix(t.track, w, b.step, b.value);
    }
    void put_was(Lane &l, const Back::Was &b) {
        if (away(b, lane_number(l))) return;
        if (b.value == kNoMovement) { clear_lane(l, b.step); return; }
        const int hand = l.value;
        l.value = b.value, put_lane(l, b.step), l.value = hand;
    }
    void put_master(int p, const Back::Was &b) {
        if (b.value == kNoMovement) groove_.clear_master_movement(p, b.step);
        else groove_.record_master_movement(p, b.step, b.value);
    }
    // The go over at once: what follows the last notch as it was.
    static bool own_steps_of(int step) { return step >= Groove::kExact; }
    void end_param(int p) { Touch &t = touch_[p]; if (t.active) give_back(t, own_steps_of(t.first_step), [&](const Back::Was &b) { put_param(t, p, b); }); t.active = false; }
    void end_mix(int w) { Touch &t = mix_touch_[w]; if (t.active) give_back(t, own_steps_of(t.first_step), [&](const Back::Was &b) { put_mix(t, w, b); }); t.active = false; }
    void end_lane(Lane &l) { if (l.active) give_back(l, own_steps_of(l.first_step), [&](const Back::Was &b) { put_was(l, b); }); l.active = false; }
    void end_touches() {                               // (before a loop's length, a CLR, FUNC + CLR, another song: nothing more held on the steps)
        for (int p = 0; p < kParamCount; p++) end_param(p);
        for (int w = 0; w < kMixCount; w++) end_mix(w);
        for (Lane &l : lanes_) end_lane(l);
        for (int p = 0; p < kMasterAll; p++) {
            Touch &t = master_touch_[p];
            if (!t.active) continue;
            give_back(t, true, [&](const Back::Was &b) { put_master(p, b); });
            t.active = false, groove_.free_master_hand(p);
        }
    }
    void hold_recording_touches() {
        if (groove_.loops_full() != loops_full_said_) {
            loops_full_said_ = groove_.loops_full();
            if (loops_full_said_) show_text("$  PLUS DE PLACE");
        }
        const bool rec = recording_ && song_clock_.running();
        for (int p = 0; p < kParamCount; p++) {
            Touch &t = touch_[p];
            if (!t.active) continue;
            const int step = groove_.rec_step(t.track, t.row, p);
            if (go_over(t, rec, step, own_steps_of(t.first_step), [&](const Back::Was &b) { put_param(t, p, b); }, [&] {
                    for (int r = 0; r < kRows; r++) {
                        const int at = t.all ? groove_.rec_step(t.track, r, p) : step;
                        if ((t.all || r == t.row) && had_at(t, at, r, groove_.movement(t.track, r, p, at))) return true;
                    }
                    return false;
                })) { t.active = false; continue; }
            if (step < 0 || step == t.last_step) continue;
            t.last_step = step;
            t.ahead = false;
            for (int r = 0; r < kRows; r++)            // KEY's 8 together: each on its own step
                if (t.all || r == t.row) record_touch(t, r, p, t.all ? groove_.rec_step(t.track, r, p) : step);
            t.back.passed = t.back.count;
        }
        for (int w = 0; w < kMixCount; w++) {            // a track's mix, on the song's steps
            Touch &t = mix_touch_[w];
            if (!t.active) continue;
            const int step = groove_.rec_lane(t.track, mix_lane(t.track, w));
            if (go_over(t, rec, step, own_steps_of(t.first_step), [&](const Back::Was &b) { put_mix(t, w, b); },
                        [&] { return had_at(t, step, 0, groove_.mix_movement(t.track, w, step)); })) { t.active = false; continue; }
            if (step < 0 || step == t.last_step) continue;
            t.last_step = step;
            t.ahead = false;
            record_touched_mix(t, w, step);
            t.back.passed = t.back.count;
        }
        for (Lane &l : lanes_) {                         // the synthesis, the strip, the colours, on the song's steps
            if (!l.active) continue;
            const int step = groove_.rec_lane(l.track, lane_number(l));
            if (go_over(l, rec, step, own_steps_of(l.first_step), [&](const Back::Was &b) { put_was(l, b); },
                        [&] { return had_at(l, step, 0, lane_movement(l, step)); })) { l.active = false; continue; }
            if (step < 0 || step == l.last_step) continue;
            l.last_step = step;
            l.ahead = false;
            record_lane(l, step);
            l.back.passed = l.back.count;
        }
        for (int p = 0; p < kMasterAll; p++) {           // the global effects, on the song's steps
            Touch &t = master_touch_[p];
            if (!t.active) continue;
            const int step = groove_.master_step(p);
            if (go_over(t, rec, step, true, [&](const Back::Was &b) { put_master(p, b); },
                        [&] { return had_at(t, step, 0, groove_.master_movement(p, step)); })) { t.active = false, groove_.free_master_hand(p); continue; }
            if (step < 0 || step == t.last_step) continue;
            t.last_step = step;
            t.back.add(step, 0, groove_.master_movement(p, step), groove_.block());
            t.back.passed = t.back.count;
            groove_.record_master_movement(p, step, t.value);
        }
    }

    // ---- recording a sound ----
    void enter_sampling() {
        mode_ = kChoosePad;
        restore_ = false;
        open_mic();
    }
    // The chosen voice track's own sound, recorded at once (each voice has its own; the others stay as they are).
    void record_voice() {
        if (!is_voice(track_)) { show_text("VOIX: TRK 5 6 7"); return; }
        if (track_ == kVoice3 && selected_[kVoice3] == kChansonRow) { begin_chanson(); return; }
        if (track_ == kVoice3 && song_moves()) { show_text("STOP, PUIS REC + PAD"); return; }
        if (track_ == kVoice3 && song_clock_.running()) { take(selected_[kVoice3], false); return; }
        enter_sampling();
        sample_pad(-1);
    }
    // ---- the LOOPER's takes while the music plays (takes.hpp) ----
    // That pad's loop from the next bar, or a layer on it; one under way: after it, on the bar.
    void take(int row, bool layer) {
        keep_all();                            // (the recorder is needed)
        if (!takes_.on()) open_mic(), selected_[kVoice3] = row;
        if (!taking_) take_back_ = mode_ == kTrack ? kTrack : kPlaying;
        takes_.start(row, layer);
        sample_row_ = -1, sample_voice_ = kVoice3;
        taking_ = true;
        mode_ = kSampling;
    }
    // A pad touched for a take: empty, its loop; full (or the one being recorded), a layer on it.
    void take_pad(int row) {
        if (song_moves()) { show_text("STOP, PUIS REC + PAD"); return; }
        if (row == kChansonRow || stems_.holds(row)) { show_text(row == kChansonRow ? "PAD 8: CHANSON" : "PISTE EXPORTEE"); return; }
        const bool under_way = takes_.state() == Takes::kTake && takes_.row() == row;
        if (takes_.state() == Takes::kWait && takes_.row() == row) return;
        const bool layer = under_way || groove_.loop_length(row) > 1;
        if (layer && !under_way && !(groove_.loop_plain(row) && Shapes::plain(shapes_.at(kLoopSound + row)))) {
            static char back[22] = "REMETS SON TEMPO 100";
            const int made = int(loop_tempo(row) + 0.5f);
            const bool other = made > 0 && made != int(tempo_now() + 0.5f);
            back[17] = char('0' + made / 100 % 10), back[18] = char('0' + made / 10 % 10), back[19] = char('0' + made % 10);
            if (made < 100) back[17] = back[18], back[18] = back[19], back[19] = 0;
            said("COUCHE IMPOSSIBLE", other ? back : "SON MODIFIE (A-D)", false);
            return;
        }
        take(row, layer);
    }
    int any_pad_down() const {
        for (int r = 0; r < kRows; r++) if (pad_down_[r]) return r;
        return -1;
    }
    void watch_takes() {
        const bool playing = song_clock_.running(), listen = song_moves() ? false : simple() ? playing && track_ == kVoice3 && mode_ == kPlaying : tape_here() ? playing : playing && recording_ && track_ == kVoice3 && (on_track() || (taking_ && mode_ == kSampling));
        if (listen != listening_) {
            listening_ = listen;
            if (listen) keep_all();
            if (listen && !takes_.on()) open_mic();
            takes_.listen(listen);
        }
        if (!playing && takes_.on()) takes_.finish();  // (another machine's clock stopped)
        takes_.update(now_);
        if (!taking_) return;
        if (takes_.on()) { selected_[kVoice3] = takes_.row(); return; }
        taking_ = false;
        if (mode_ == kSampling) mode_ = take_back_;
    }
    void take_changes() override {
        follow_block();
        check_history(true);
    }
    // Its loop goes round by itself: a note on that bar, and every `bars`; the track grows to that many bars, as it is.
    void take_lays(int row, uint32_t bar, int bars) override {
        spare_tempo_ = loop_tempo(row);
        spare_shape_ = shapes_.at(kLoopSound + row);
        shapes_.reset(kLoopSound + row);               // (ETIREMENT, TRANSPOSE: the old one's)
        drop_stem(row);
        loop_made(row, tempo_now(), true);             // (it goes with the song from now on, simon)
        for (int p : {int(kStart), int(kEnd), int(kDrumPan), int(kReverse), int(kPitch)}) {
            groove_.set_param(kVoice3, row, p, kParamStart[kVoice3][p]);
            groove_.clear_movements(kVoice3, row, p);
        }
        const int per_bar = groove_.steps_per_bar(kVoice3, 0);
        if (groove_.length(kVoice3, 0) < bars * per_bar) {
            const int was = track_;
            track_ = kVoice3;
            extend_to(0, bars * per_bar - 1);
            track_ = was;
        }
        groove_.clear_movements(kVoice3, row, kLength);
        for (int st = 0; st < kMaxSteps; st++) groove_.set_step(kVoice3, row, st, false);
        for (int st = int(bar % uint32_t(bars)) * per_bar; st < groove_.length(kVoice3, 0); st += bars * per_bar) {
            groove_.set_step(kVoice3, row, st, true);
            groove_.record_movement(kVoice3, row, kLength, st, note_length_of(bars * per_bar));
        }
        groove_.set_row_paused(kVoice3, row, false);
    }
    float tempo_now() const { return song_clock_.outside() ? enaga::clock::tempo() : clock_tempo(); }   // (another machine's clock: its tempo)
    // The tempo a pad's loop was made at, below 0 when it doesn't follow the song's (SUIT TEMPO), 0 unknown.
    float loop_tempo(int row) const { return stems_.holds(row) ? 0.0f : stems_.follows(row) ? stems_.ref().pads[row].tempo : -stems_.ref().pads[row].tempo; }
    void take_done(int row, int id, bool layer) override {
        if (layer) spare_tempo_ = loop_tempo(row), spare_shape_ = shapes_.at(kLoopSound + row);
        look_force_ = true;
        check_history(true);
        look_force_ = false;
        history_take_[slot_of(history_at_)] = layer ? -id : id;
        changes_++;
    }
    void take_kept(int row, uint32_t frames) override {
        const int sound = kLoopSound + row;
        if (flip_shape_ && row == takes_.spare_row()) {    // (undone, redone: its ETIREMENT and TRANSPOSE with it)
            flip_shape_ = false;
            const Shapes::Set to = spare_shape_;
            spare_shape_ = shapes_.at(sound);
            shapes_.reset(sound);
            shapes_.set(sound, to);
        } else shapes_.again(sound);                       // (turned before the end of it was there)
        wave_key_[0] = 0xffffffffu, tape_look_ = 0;
        if (frames > 1) keeper_.mark(kLoopFile[row], groove_.loop_frames(row), frames);
        else keeper_.mark(kLoopFile[row], nullptr, 0);
    }
    void take_empty(int) override { show_text(mic_inside_ ? "PAS DE SON" : "CASQUE !"); }
    void breathe() override { render_pending(); }

    bool take_quiet_ = false;                  // the take ended by PLAY or STOP: not heard once kept
    void leave_sampling() {
        if (taking_) taking_ = false, takes_.end();    // (it goes on to its bar, whatever is on screen)
        else if (mode_ == kSampling) recorder_.cancel();
        mode_ = kPlaying;
    }
    // PLAY and STOP: the screen stays, but the microphone's (left). A take under way ends there and is kept, as with REC
    // (it was lost); not played back at once: the music was just stopped or started.
    void leave_mic() {
        if (takes_.on()) {                             // (PLAY while it plays: nothing to end)
            if (song_clock_.running() && !key_held_[ENAGA_KEY_F6]) return;
            takes_.finish();
            taking_ = false;
            if (mode_ == kSampling) mode_ = take_back_;
            return;
        }
        if (mode_ == kSampling && recorder_.heard()) recorder_.stop(), take_quiet_ = true;
        else if (mode_ == kSampling || mode_ == kChoosePad) leave_sampling();
    }
    // Records onto a drum pad (row), or for the voice (-1).
    void sample_pad(int row) {
        keep_all();
        if (row >= 0) selected_[kDrums] = row;
        if (row >= 0 && restore_) {                        // the pad's own drum again
            drum_plain(row);
            mode_ = kPlaying;
            show_text("SON D'ORIGINE");
            groove_.hit(kDrums, row, 75);
            return;
        }
        sample_row_ = row;
        sample_voice_ = is_voice(track_) ? track_ : kVoice;
        sampling_since_ = now_;
        take_quiet_ = false;
        // Recording from now (the pad, or FUNC + REC for a voice), until the sound has come and gone.
        if (row < 0) recorder_.arm(sample_voice_ == kVoice3 ? kLoopMaxFrames : kVoiceMaxFrames, 72000, true);   // a voice: up to 6 s (LOOPER 16), pauses up to 1.5 s
        else recorder_.arm(kRecordMaxFrames, 24000, true);
        mode_ = kSampling;
    }
    // A new recording: heard at once from RAM, on the card once the music is stopped (storage.hpp, SoundKeeper).
    void keep_sound(const char *name, const float *frames, uint32_t count) {
        keeper_.mark(name, frames, count);
        show_text(song_clock_.running() ? "GARDE AU STOP" : "GARDE !");
    }
    // Each full pass: the sounds waiting for the card, the music stopped (or a song change asked, which waits for them).
    void watch_keeper() {
        if (small_rests_ && int32_t(now_ - small_rests_) >= 0) {
            small_rests_ = 0;
            if (small_) keep_small(0);
        }
        keeper_.step(((!song_clock_.running() && quiet_from_ == 0) || go_slot_ >= 0) && !copy_reads_open() && !shelved(slot()));   // (shelved: stow)
        if (keeper_.fresh_failure()) show_text("PAS DE CARTE");
        watch_stop_told();
        watch_go();
    }
    // ETIREMENT and TRANSPOSE being worked out (shapes.hpp): a little each full pass, the sound's own jobs first. Stopped, the
    // result is heard as soon as its start is there; playing, the steps play it once it is whole.
    void watch_shapes() {
        const bool playing = song_clock_.running(), was = shapes_.busy();
        if (shapes_.serial() != shape_turned_) shape_turned_ = shapes_.serial(), shape_at_ = now_;
        if (playing && was && now_ - shape_at_ < kShapeWaits) return;   // (still being turned: only the value it stops on is made)
        for (int k = playing ? 4 : 3; k > 0; k--) {     // (playing: back to the sound's jobs every millisecond)
            shapes_.step(playing ? 1 : 2, !playing, shape_from());
            if (!shapes_.busy()) break;
            render_pending();
        }
        if (was && !shapes_.busy()) wave_key_[0] = 0xffffffffu;   // (drawn from its start only until now)
        if (shapes_.refused()) show_text("MEMOIRE PLEINE");
        if (!shapes_.took()) return;
        wave_key_[0] = 0xffffffffu;
        for (uint32_t &l : wave_length_) l = 0xffffffffu;
        if (!playing && pencil_two() && shape_sound() == shapes_.last()) hear_shape();
    }
    // Where the pad chosen starts in the result being made (backwards: from its end).
    uint32_t shape_from() {
        const int i = shape_sound(), row = selected_[track_];
        if (i < 0) return 0;
        const uint32_t n = shapes_.length(i);
        if (track_ == kDrums) return 0;
        if (groove_.param(track_, row, kReverse) > 0) return n;
        uint32_t from = 0, to = 0;
        const uint32_t heard = groove_.heard_length(i);
        if (heard < 2) return 0;
        pad_span(track_, row, -1, heard, &from, &to);
        return uint32_t(uint64_t(from) * n / heard);
    }
    void hear_shape() {
        if (track_ == kDrums) groove_.hit(kDrums, selected_[kDrums], 80); else audition(track_, selected_[track_]);
    }
    void watch_sampling() {
        if (keeping_) { keep_more(); return; }
        if (mode_ != kSampling || taking_) return;
        const Recorder::State st = recorder_.state();
        if (st == Recorder::kWaiting && now_ - sampling_since_ > kWaitMs) recorder_.stop();   // gives up: kIdle
        if (st == Recorder::kIdle && now_ - sampling_since_ > 50) {
            mode_ = kPlaying;
            show_text(mic_inside_ ? "PAS DE SON" : "CASQUE !");
        }
        if (st != Recorder::kDone) return;
        keep_says_ = gain_word();
        keep_take();
        if (!keeping_) say_gain();
    }
    void say_gain() {
        if (keep_says_ != 0) show_text(keep_says_ > 0 ? "SATURE:BAISSE LE GAIN" : "FAIBLE: MONTE LE GAIN"), show_until_ = now_ + 4000;   // (heard only once it is done, else)
        keep_says_ = 0;
    }
    // A voice's or a loop's take is worked out a step an update: all at once, a long one held the main loop for a second under a
    // loaded song, and Enaga dropped the app (simon). What needs the recorder or the sounds before that waits for all of it.
    int keeping_ = 0, keep_says_ = 0;          // the step to do, 0: none
    uint32_t keep_n_ = 0, keep_had_ = 0, keep_before_ = 0;
    int keep_begin_ = 0, keep_row_ = 0;
    Trim keep_trim_;
    void keep_more() {
        if (sample_voice_ == kVoice3) keep_loop(); else keep_voice();
        if (!keeping_) say_gain();
    }
    void keep_all() { while (keeping_) keep_more(); }
    void keep_take() {
        if (!recorder_.heard()) {              // only the room's noise: nothing to keep
            mode_ = kPlaying;
            show_text(mic_inside_ ? "PAS DE SON" : "CASQUE !");
            return;
        }
        if (sample_row_ < 0 && sample_voice_ == kVoice3) { keep_row_ = selected_[kVoice3], keeping_ = 1; keep_loop(); return; }
        if (sample_row_ < 0) { recording_ = false; keeping_ = 1; keep_voice(); return; }
        const int row = sample_row_;
        groove_.set_sample_length(row, 0);
        shapes_.reset(row);
        drum_whole(row);
        const uint32_t n = trim(recorder_.data(), recorder_.length(), groove_.sample_frames(row), kRecordMaxFrames);
        groove_.set_sample_length(row, n);
        mode_ = kPlaying;
        if (n == 0) { show_text("PAS DE SON"); return; }
        keep_sound(sound_file_name(row), groove_.sample_frames(row), n);
        if (!take_quiet_) groove_.hit(kDrums, row, 80);   // hear it
    }
    // The LOOPER's new loop, the music stopped: from where the sound begins, its quiet end cut, then whole bars (as far as there is room); it
    // goes round by itself from the first bar.
    void keep_loop() {
        const int row = keep_row_;
        if (keeping_ == 1) {
            mode_ = kPlaying;
            groove_.stop_loop(row);
            take_changes();
            takes_.keep_aside(row);
            keep_had_ = groove_.made_length(kLoopSound + row);
            groove_.set_loop_length(row, 0);
            keeping_ = 2;
            return;
        }
        if (keeping_ == 2) { recorder_.hush(); keeping_ = 3; return; }
        if (keeping_ == 3) { keep_before_ = sound_start(recorder_.data(), recorder_.length(), false); keeping_ = 4; return; }   // (the time to begin, after REC: simon)
        if (keeping_ == 4) { keep_n_ = keep_before_ + sound_end(recorder_.data() + keep_before_, recorder_.length() - keep_before_, false); keeping_ = 5; return; }
        keeping_ = 0;
        const double tempo = double(tempo_now());
        const double bar_frames = 240.0 / (tempo < 1.0 ? 1.0 : tempo) * double(ENAGA_SAMPLE_RATE);
        const bool three = groove_.length(kVoice3, 0) == 3 * groove_.steps_per_bar(kVoice3, 0);
        float gain = 0.0f;
        const uint32_t n = keep_in_time(recorder_.data(), keep_n_, groove_.loop_frames(row), kLoopMaxFrames, -int32_t(keep_before_), &gain);
        if (n == 0) { groove_.set_loop_length(row, keep_had_); show_text("PAS DE SON"); return; }
        const int bars = take_whole(double(n) / bar_frames + 0.1, take_most(bar_frames, three), three);
        uint32_t whole = uint32_t(double(bars) * bar_frames + 0.5);
        whole = whole < kLoopMaxFrames ? whole : kLoopMaxFrames;
        for (uint32_t i = n; i < whole; i++) groove_.loop_frames(row)[i] = 0.0f;
        groove_.set_loop_length(row, whole);
        take_lays(row, 0, bars);
        wave_key_[0] = 0xffffffffu;
        take_done(row, takes_.changed(row, gain), false);
        keep_sound(kLoopFile[row], groove_.loop_frames(row), whole);
        if (song_clock_.running()) groove_.join(row, 0, 0);    // (PLAY ended it: its first step has just gone by)
        else if (!take_quiet_) audition(kVoice3, row);         // hear it
    }
    // The voice's new recording: trimmed, cut into slices, kept on the card.
    void keep_voice() {
        const int v = voice_slot(sample_voice_);
        const bool key = groove_.voice_mode(v) == kMelody;
        if (keeping_ == 1) {
            mode_ = kPlaying;
            groove_.set_voice_length(0, v);
            shapes_.reset(kRows + v);
            keep_begin_ = 0;                           // KEY: DEBUT and FIN where the sound begins and ends (simon); the rest stays, for the knobs
            keeping_ = 2;
            return;
        }
        float *const x = groove_.voice_frames(v);
        if (keeping_ == 2) {
            recorder_.hush();                          // (the hiss between the words)
            keep_trim_ = Trim(recorder_.data(), recorder_.length(), x, kVoiceMaxFrames, key);
            keeping_ = 3;
            return;
        }
        if (keeping_ == 3) {
            if (keep_trim_.step()) return;
            keep_n_ = keep_trim_.kept();
            keeping_ = key && keep_n_ > 1 ? 4 : 5;
            return;
        }
        if (keeping_ == 4) {
            const uint32_t off = onto_notch(sound_start(x, keep_n_, true), keep_n_, 2 * kFineMax, &keep_begin_);
            if (off > 0) {
                keep_n_ -= off;
                for (uint32_t i = 0; i < keep_n_; i++) x[i] = x[i + off];
                for (uint32_t i = 0; i < 96 && i < keep_n_; i++) x[i] *= float(i) * (1.0f / 96.0f);
            }
            keeping_ = 5;
            return;
        }
        keeping_ = 0;
        const uint32_t n = keep_n_;
        const int begin = keep_begin_;
        int end = 2 * kFineMax;
        if (key && n > 1) {
            const uint32_t to = sound_end(x, n, true);
            if (to + 1 < n) end = int((uint64_t(to) * uint32_t(end) + n - 2) / (n - 1));
            if (end <= begin) end = 2 * kFineMax;
        }
        if (v == 0) for (int r = 0; r < kRows; r++) groove_.set_split_cut(r, 0);   // a new sound: cut anew
        uint32_t starts[kRows];
        find_slices(groove_.voice_frames(v), n, starts, kRows);
        groove_.set_slices(starts, v);
        groove_.set_voice_length(n, v);
        wave_length_[v] = 0xffffffffu;
        wave_key_[0] = 0xffffffffu;
        if (n == 0) { show_text("PAS DE SON"); return; }
        for (int r = 0; r < kRows; r++)                // a new sound: each pad plays all of its piece again
            for (int p : {int(kStart), int(kEnd)}) {
                groove_.set_param(sample_voice_, r, p, kParamStart[sample_voice_][p] + (p == kStart ? begin : end - 2 * kFineMax));
                groove_.clear_movements(sample_voice_, r, p);
            }
        keep_sound(kVoiceFile[v], groove_.voice_frames(v), n);
        if (!take_quiet_) audition(sample_voice_, groove_.voice_mode(v) == kChop ? 0 : 5);   // hear it
    }

    // HOME: every track on a line, in the upper pads' order: its name (lit as it plays) and its notes in the bar
    // playing, all its rows together, with the playheads.
    // GLOBAL: each track a line (simon, the light way): its icon, a vu-meter, a square a step (as bright as its
    // FORCE), at the right the bar it is in, small over the automations' sign when it has some.
    float overview_level_[kTrackCount] = {};
    bool overview_moving_[kTrackCount] = {};
    int overview_look_ = 0;
    int8_t auto_seen_[Groove::kAutoSteps] = {};   // what GLOBAL's automations have at each step (Groove::auto_moves)
    int8_t auto_next_[Groove::kAutoSteps] = {};
    int auto_look_ = 0, auto_part_ = 0;
    int amplitude_ = 100, amplitude_back_ = 100;       // AMPLITUDE AUTO, %; what VALUE pushed again goes back to
    bool amplitude_last_ = false, loops_full_said_ = false;   // (the last turned: CLR puts it back)
    int overview_piece_ = 0;
    void draw_overview(enaga::Canvas &canvas) {
        const bool playing = song_clock_.running();
        constexpr int left = 32, width = 84;
        {                                              // the automations: a piece of a track a frame
            const int t = overview_look_;
            const bool moving = has_autos(t, overview_piece_);
            if (moving || ++overview_piece_ == kAutoPieces) {
                overview_moving_[t] = moving;
                overview_look_ = (t + 1) % kTrackCount;
                overview_piece_ = 0;
            }
        }
        for (int i = 0; i < kTrackCount; i++) {
            render_pending();                  // (a track a slice)
            const int t = kTrackOrder[i], y = thin_ ? 13 + i * 13 : 17 + i * 12;
            if (line_ == i) line_frame(canvas, y - 1, 13);
            bool lit = false;
            for (int r = 0; r < kRows; r++) lit = lit || now_ < flash_until_[t][r];
            if (lit) canvas.rect(0, y, 24, 11, 15);
            const bool muted = groove_.silent(t);
            const uint8_t grey = lit ? 0 : muted || track_waits(t) ? 3 : 12;   // (no track chosen here: the whole song)
            icon(canvas, 2, y, track_icon(groove_.kind(t)), kIconSize, grey);
            if (groove_.muted_now(t)) canvas.rect(0, y + 5, 24, 1, 15);   // crossed out
            if (groove_.paused(t)) for (int x = 0; x < 24; x += 4) canvas.rect(x, y + 5, 2, 1, 15);   // paused: dashed
            const char number[2] = {char('1' + i), 0};       // as on the upper pads: TRK 1 to 7
            say(canvas, 15, y + 2, number, grey);
            {                                          // the vu-meter: up at once, down slowly
                const float m = groove_.take_meter(t);
                float &v = overview_level_[t];
                v = m > v ? m : v * 0.85f;
                const float db = v > 1e-4f ? 20.0f * enaga::dsp::log10(v) : -80.0f;   // -48 dB to 0
                const int h = db <= -48.0f ? 0 : db >= 0.0f ? 11 : int((db + 48.0f) * (11.0f / 48.0f) + 0.5f);
                canvas.rect(25, y, 1, 11, 3);
                if (h > 0) canvas.rect(27, y + 11 - h, 3, h, db > -6.0f ? 15 : 9);
            }
            int most = 0, head = -1;
            for (int r = 0; r < kRows; r++) {
                const int per_bar = groove_.steps_per_bar(t, r), length = groove_.length(t, r);
                const int at = playing ? groove_.playhead(t, r) : -1;
                if (length > most) most = length, head = at;
                const int first = at >= 0 ? at / per_bar * per_bar : 0;
                for (int s = 0; s < per_bar; s++) {
                    const int x = left + s * width / per_bar, w = left + (s + 1) * width / per_bar - x;
                    if (first + s >= length) continue;
                    if (first + s == at && (r == 0 || t == kDrums)) canvas.rect(x, y, w, 11, 4);
                    if (!groove_.step(t, r, first + s)) continue;
                    const int force = groove_.value_at(t, r, kVelocity, first + s);   // FORCE: brighter
                    const uint8_t g = muted ? 4 : uint8_t(6 + (force < 0 ? 0 : force > 127 ? 9 : force * 9 / 127));
                    canvas.rect(x + (w > 3 ? 1 : 0), y + 2, w > 3 ? w - 2 : w, 7, g);
                }
            }
            const int bar = head >= 0 ? head / kSteps + 1 : 1;
            char b[3] = {0, 0, 0};
            if (bar >= 10) b[0] = char('0' + bar / 10 % 10), b[1] = char('0' + bar % 10);
            else b[0] = char('0' + bar);
            if (overview_moving_[t]) tiny_number(canvas, 128, y - 1, bar, 8), auto_mark(canvas, 116, y + 5, 15);   // movements recorded
            else say(canvas, bar >= 10 ? 116 : 122, y + 2, b, 8);
        }
        draw_autos(canvas);
        if (song_clock_.running() && !groove_.block_requested() && now_ - block_chosen_ > 1500) block_view_ = groove_.block();   // follows the song
        draw_under_keys(canvas, "BLOC", Groove::kBlocks);
    }
    // A screen with two pages, on the two keys under it: a tab right over each key, with its page's name (simon: an arrow
    // alone seemed to speak of the line above), the one shown filled.
    void draw_pages(enaga::Canvas &canvas, const char *left, const char *right, int shown) {
        for (int p = 0; p < 2; p++) {
            const int x = p * 65, y = 119;
            const char *name = tr(p ? right : left);
            const int at = x + (63 - 6 * text_length(name) - 7) / 2;
            canvas.rect(x, y, 63, 9, p == shown ? 15 : 4);
            put_text(canvas, at, y + 1, name, p == shown ? 0 : 13);
            for (int k = 0; k < 4; k++) canvas.rect(at + 6 * text_length(name) + 1 + k, y + 3 + k, 7 - 2 * k, 1, p == shown ? 0 : 15);   // (down to its key)
        }
    }
    // Three of them, the LOOPER's: the keys go from one to the next.
    void draw_three(enaga::Canvas &canvas, const char *a, const char *b, const char *c, int shown) {
        const char *const names[3] = {tr(a), tr(b), tr(c)};
        const int wide = 6 * (text_length(names[0]) + text_length(names[1]) + text_length(names[2])) + 18, room = (128 - 4 - wide) / 3;
        for (int p = 0, x = 0; p < 3; p++) {
            const int w = p == 2 ? 128 - x : 6 * text_length(names[p]) + (p == 1 ? 0 : 9) + room, at = x + (w - 6 * text_length(names[p]) - (p == 1 ? 0 : 8)) / 2 + (p == 0 ? 8 : 0);
            const uint8_t ink = p == shown ? 0 : 13;
            canvas.rect(x, 119, w, 9, p == shown ? 15 : 4);
            put_text(canvas, at, 120, names[p], ink);
            if (p != 1) for (int k = 0; k < 4; k++) canvas.rect((p ? at + 6 * text_length(names[p]) + 1 : at - 8) + k, 122 + k, 7 - 2 * k, 1, p == shown ? 0 : 15);
            x += w + 2;
        }
    }
    // What is under the grid goes up by this: room for the keys under the screen.
    static constexpr int kLower = 9;
    // The base screen's bars, GLOBAL's blocks (simon: these two keys are black, and forgotten): an arrow down to each key, as
    // draw_pages; between them what they turn and the 4 as tabs: the one shown white, one that plays grey, one not played (a block
    // off) without a ground, framed if shown. The one playing elsewhere blinks; the block copied, underlined.
    void draw_under_keys(enaga::Canvas &canvas, const char *what, int all) {
        constexpr int y = 119, wide = 19, each = 12;
        const bool blocks = mode_ == kOverview;
        for (int x : {0, 128 - wide}) {
            canvas.rect(x, y, wide, 9, 4);
            for (int k = 0; k < 4; k++) canvas.rect(x + 6 + k, y + 3 + k, 7 - 2 * k, 1, 15);
        }
        what = tr(what);
        const int from = 64 - (6 * text_length(what) + 3 + each * all) / 2, first = from + 6 * text_length(what) + 3;
        put_text(canvas, from, y + 1, what, 11);
        const int now = blocks ? (song_clock_.running() ? groove_.block() : -1) : bar_playing();
        for (int b = 0; b < all; b++) {
            const int x = first + b * each;
            const bool here = b == (blocks ? block_view_ : page()), on = blocks ? groove_.block_enabled(b) : b < track_bars();
            const char digit[2] = {char('1' + b), 0};
            if (on || here) canvas.rect(x, y, 11, 9, here ? 15 : 6);
            if (here && !on) canvas.rect(x + 1, y + 1, 9, 7, 0);
            canvas.text(x + 3, y + 1, digit, here ? (on ? 0 : 15) : !on ? 5 : b == now && (now_ / 120) % 2 ? 10 : 15);
            if (blocks && b == block_clip_) canvas.rect(x + 3, y + 8, 5, 1, here && on ? 0 : 15);
        }
    }
    // GLOBAL: the keys under the screen choose a block (stopped: it is the one on the steps now), OK turns it on or
    // off, VALUE pushed copies it, then pastes it on another (the same again: forget the copy).
    void block_select(int by) {
        block_view_ = (block_view_ + by + Groove::kBlocks) % Groove::kBlocks;
        block_chosen_ = now_;
        if (!song_clock_.running()) {
            if (groove_.block() != block_view_) groove_.select_block(block_view_);
            show_value("BLOC", block_view_ + 1, false);
        } else {                                   // playing: the block shown is the one that plays, from the next bar
            if (groove_.block() != block_view_) groove_.request_block(block_view_);
            show_value("BLOC", block_view_ + 1, false);
        }
    }
    void block_toggle() {
        if (!groove_.toggle_block(block_view_)) { show_text("GARDER 1 BLOC ACTIF"); return; }
        show_text(groove_.block_enabled(block_view_) ? "BLOC ACTIF" : "BLOC COUPE");
    }
    // GLOBAL, FUNC + UP: the block shown copied; FUNC + DOWN: pasted on the block shown (as the bars on the base screen).
    void block_copy_paste(bool paste) {
        if (!paste) { block_clip_ = block_view_; show_text("BLOC COPIE"); return; }
        if (block_clip_ < 0) { show_text("RIEN A COLLER"); return; }
        if (block_clip_ == block_view_) { show_text("AUTRE BLOC"); return; }
        if (!groove_.copy_block(block_clip_, block_view_)) { show_text("BLOC QUI JOUE"); return; }
        forget_block(block_view_);
        show_text("BLOC COLLE");
    }

    // A TRK pad touched, whatever it does on this screen: where it was, for TRK + STOP / PLAY.
    void trk_touched(int pad, int velocity) {
        for (int i = 0; i < kTrackCount; i++) {
            if (kTrackPad[i] != pad) continue;
            if (trk_up_held_[i] && enaga::event_ms() - trk_hit_at_[i] < kMergeMs) trk_up_held_[i] = false;   // (landed again: still held)
            if (velocity < kTrackPadFloor) continue;
            trk_down_[i] = true;
            if (enaga::event_ms() - trk_hit_at_[i] < kMergeMs) return;   // (the same touch, landed in two goes: as it was before the first)
            was_mode_ = mode_, was_menu_ = menu_, was_track_ = track_, was_drum_ = drum_one_, was_page_ = track_page_, was_bank_ = bank_;
            was_rec_ = recording_, was_lane_ = lane_track_;
            // Letters, a song's passage or a STEP held there: a TRK is something else, already done.
            trk_apart_ = writing() || (on_chain() && (chain_heard_ || chain_view_ == kChainPass || chain_step_ >= 0));
        }
    }
    // A TRK held + STOP: that track muted; + PLAY: heard again (simon, live: from any screen, the same mute as GLOBAL's), and back
    // where it was. STOP never stops the music with a TRK held (simon, 25 Dec): where it can't mute, nothing. true: the key is used.
    bool trk_stop_play(int key) {
        if (key != ENAGA_KEY_F5 && key != ENAGA_KEY_F6) return false;
        int held = -1;
        for (int i = 0; i < kTrackCount; i++) if (trk_down_[i]) held = i;
        if (held < 0) return false;
        const bool off = key == ENAGA_KEY_F6, runs = song_clock_.running();
        if (trk_apart_ || (was_mode_ == kSongs && songs_page_ == 2 && !runs)) {   // (a song stopped: which morceau's?)
            if (off && runs) key_long_[key] = true;
            return off && runs;
        }
        key_long_[key] = true;
        trk_long_[held] = trk_used_[held] = true, trk_take_ = -1;   // (let go: nothing more)
        if (was_rec_ && !recording_) recording_ = true;
        mode_ = was_mode_, menu_ = was_menu_, track_ = was_track_, drum_one_ = was_drum_, track_page_ = was_page_, bank_ = was_bank_;
        lane_track_ = was_lane_;
        const int t = kTrackOrder[held];
        mutes_undo_ = kMutesNone;
        if (on_chain() && song_plays()) { song_held_used_ = true, song_cut(t, off); return true; }   // (the song's cut, not the morceau's mute)
        groove_.set_muted(t, off);
        show_text(off ? "MUET" : groove_.place_mutes(t) ? "STEP TENU+TRK: COUPE" : "ON ENTEND");   // (cut by the song's place: there)
        return true;
    }
    // PLAY while it plays: every track and note heard again. FUNC + CLR gives them back as they were, FUNC + OK does it again (simon,
    // 25 Dec), in their turn among the changes of the undo list; a track muted or soloed by hand since: nothing to give back.
    enum MutesUndo : uint8_t { kMutesNone, kMutesGone, kMutesBack };
    void all_heard() {
        groove_.resume_all();
        groove_.set_mutes({0, 0, false});
    }
    void play_unmutes() {
        bool any = groove_.any_paused();
        for (int t = 0; t < kTrackCount; t++) any = any || groove_.muted(t);
        if (any && song_clock_.running()) {
            mutes_were_ = groove_.mutes();
            for (int t = 0; t < kTrackCount; t++) {
                rows_were_[t] = 0;
                for (int r = 0; r < kRows; r++) rows_were_[t] = uint8_t(rows_were_[t] | uint32_t(groove_.row_paused(t, r)) << r);
            }
            all_heard();
            mutes_undo_ = kMutesGone, mutes_at_ = history_at_;
            if (!simple() && (on_track() || mode_ == kOverview)) said("TOUT SE JOUE", nullptr, true); else show_text("TOUT SE JOUE");
        } else groove_.resume_all();
    }
    bool undo_mutes(int by) {                          // true: it was their turn
        if (by < 0 ? mutes_undo_ != kMutesGone || history_at_ > mutes_at_ : mutes_undo_ != kMutesBack || history_at_ < mutes_at_) return false;
        if (by < 0) {
            groove_.set_mutes(mutes_were_);
            for (int t = 0; t < kTrackCount; t++) for (int r = 0; r < kRows; r++) groove_.set_row_paused(t, r, rows_were_[t] >> r & 1u);
        } else all_heard();
        mutes_undo_ = by < 0 ? kMutesBack : kMutesGone;
        show_text(by < 0 ? "MUTES REVENUS" : "TOUT SE JOUE");
        return true;
    }
    MutesUndo mutes_undo_ = kMutesNone;
    int mutes_at_ = 0;                                 // where the undo list was then
    Groove::Mutes mutes_were_ = {};
    uint8_t rows_were_[kTrackCount] = {};
    bool trk_down_[kTrackCount] = {}, trk_apart_ = false;   // a TRK under the finger, whatever the screen
    int trk_take_ = -1;                                // the recordings: the TRK to load it on once let go
    // Something else touched with a TRK held (a pad, a key, a knob): it is held for that, however long, no solo and no cut once let go (simon,
    // 26 Dec: held to play over the track, it went solo as well; everything is decided as the TRK is let go).
    void trk_with() {
        for (int i = 0; i < kTrackCount; i++) if (trk_held_[i]) trk_used_[i] = true;
        if (simple_trk_ >= 0) simple_trk_used_ = true;
        if (song_held_ >= 0) song_held_used_ = true;
    }
    // GLOBAL and the song playing: a TRK held + a knob or a lower pad, that track is the line from now on (simon, 26 Dec: two fingers choose, one cuts
    // or soloes). A knob already going as the TRK went down is another hand's: it keeps what it turns, and the TRK cuts all the same.
    static constexpr uint32_t kKnobGoesMs = 300;
    uint32_t knob_last_[5] = {};
    bool knob_goes_[5] = {};
    void knobs_going() { for (int k = 0; k < 5; k++) knob_goes_[k] = knob_last_[k] && now_ - knob_last_[k] < kKnobGoesMs; }
    void trk_knob(int k) {
        if (now_ - knob_last_[k] >= kKnobGoesMs) knob_goes_[k] = false;
        knob_last_[k] = now_ ? now_ : 1;
        if (!knob_goes_[k]) trk_with(), trk_choose();
    }
    void trk_choose() {
        if (on_chain()) {
            if (song_held_ >= 0 && song_plays() && chain_view_ == kChainGrid) song_line(song_owner_held());
            return;
        }
        if (mode_ != kOverview || autos_shown()) return;
        int held = simple_trk_;
        for (int i = 0; i < kTrackCount; i++) if (trk_held_[i] && trk_fx_[i]) held = i;
        if (held >= 0 && line_ != held) line_ = held, choose_line(0);
    }
    // A TRK pad held alone then let go, on every screen, a menu open or not: SOLO, every other track muted; held again, the mutes as they
    // were; another held, that one alone (simon: one at a time, the same mutes as by hand: Groove::turn_solo). Tapped in GLOBAL: its track
    // off or on again, during a solo too. A solo is six mutes, nothing more (simon): no screen says SOLO, the tracks muted show. Live only: never recorded (simon).
    void mute_track(int i, bool held) {
        const int t = kTrackOrder[i];
        mutes_undo_ = kMutesNone;
        if (held) {
            const bool alone = groove_.turn_solo(t);
            if (mode_ != kOverview) show_text(alone ? "SOLO" : "FIN DU SOLO");   // (GLOBAL: the tracks crossed out say it)
            return;
        }
        groove_.set_muted(t, !groove_.muted(t));
    }
    // The whole song (FX): no track chosen; a TRK pad goes into one, OK back into the last one.
    bool overview_key(int key) {
        if (key >= ENAGA_KEY_STEP1 && key < ENAGA_KEY_STEP1 + kSteps) return true;   // (the steps: nothing here)
        switch (key) {
        case ENAGA_KEY_UP: choose_line(-1); return true;
        case ENAGA_KEY_DOWN: choose_line(1); return true;
        case ENAGA_KEY_LEFT: auto_turn(-1); return true;
        case ENAGA_KEY_RIGHT: auto_turn(1); return true;
        case ENAGA_KEY_SELECT_LEFT: block_select(-1); return true;
        case ENAGA_KEY_SELECT_RIGHT: block_select(1); return true;
        case ENAGA_KEY_OK: block_toggle(); return true;
        default: return false;
        }
    }

#include "autos.inc"
    // The help (F3): what the keys do on the screen it was opened from; FUNC tapped alone: what FUNC changes there.
    void help_lists(const char *const **main, const char *const **funcs) {
        static const char *const kDrumsH[] = {"BATTERIE (TRK1)", "PAD: JOUE UN SON", "HAUT/BAS: LIGNE (SON)",
            "STEP: POSER UNE NOTE", "STEP=EDITION", "PAD=CE SON SEUL", "PAD+HAUT/BAS: 1/2 TON", "OCTAVE <>: PAS 17-64", "{}: NOTE SUIVANTE", "  A-D: LA REGLER", "  CLR: L'EFFACER", "CLR*LA LIGNE", "CLR=LA MESURE", "CLR TENU + BOUTON:", "  ENLEVE SON $", "  + STEP: SON REGLAGE", "  + PAD: SES NOTES",
            "SOUS ECRAN &:MESURE", "OK: MESURE EN + / -", "VALUE: MIX DE PISTE", "TRK ENCORE: MENU", "A-D: 4 REGLAGES PRETS", "  FUNC+A-D: CHANGER", nullptr};
        static const char *const kMelodicH[] = {"INSTRU (TRK2-4)", "PAD: JOUE UNE NOTE", "STEP: POSE LA NOTE", "STEP=EDITION",
            "PAD+HAUT/BAS: 1/2 TON", "PAD+OCTAVE: SA NOTE", "OCTAVE <>: PAGE, PADS", "{}: NOTE SUIVANTE", "  A-D: LA REGLER", "TRK ENCORE: MENU", "F8: BASSE/PIANO/NAPPE",
            "CLR*LA LIGNE", "CLR=LA MESURE", "CLR TENU + BOUTON:", "  ENLEVE SON $", "  + STEP: SON REGLAGE", "  + PAD: SES NOTES", "SOUS ECRAN &:MESURE", "OK: MESURE EN + / -", "VALUE: MIX DE PISTE", "A-D: 4 REGLAGES PRETS", "  FUNC+A-D: CHANGER", nullptr};
        static const char *const kVoiceH[] = {"VOIX (TRK5-6)", "PAD: JOUE LE SON", "PAD+REC: ENREGISTRER", "STEP: POSER LE PAD",
            "STEP=EDITION", "OCTAVE <>: LES PADS", "  KEY: SA PAGE AUSSI", "{}: NOTE SUIVANTE", "  A-D: LA REGLER", "  CLR: L'EFFACER", "PAD+HAUT/BAS: 1/2 TON", "PAD+OCTAVE: SA NOTE", "F8: LE SON EN DETAIL", "TRK ENCORE: MENU", "CLR*LA LIGNE", "CLR=LA MESURE", "CLR TENU + BOUTON:", "  ENLEVE SON $", "  + STEP: SON REGLAGE", "  + PAD: SES NOTES",
            "SOUS ECRAN &:MESURE", "OK: MESURE EN + / -", "VALUE: MIX DE PISTE", "A-D: 4 REGLAGES PRETS", "  FUNC+A-D: CHANGER", nullptr};
        static const char *const kLooperH[] = {"LOOPER (TRK7)", "REC, PAD VIDE: BOUCLE", "  DU 1 SUIVANT, 1 2 4", "  MESURES, EN BOUCLE", "PAD SUIVANT: ENCORE", "PAD PLEIN: COUCHE", "REC: C'EST FINI", "FUNC+CLR: L'ENLEVER",
            "PAD+STOP: MUETTE", "PAD+PLAY: REVIENT", "PAD+REC: LA REFAIRE", "CLR+PAD: L'EFFACER", "F8 PUIS CLR: PAREIL", "PAD 8: CHANSON", "STEP: POSER LE PAD", "STEP=EDITION", "PAD+HAUT/BAS: 1/2 TON", "F8: LE SON EN DETAIL", "  UN DOSSIER DE WAV", "  K7: EN CASSETTE", "TRK ENCORE: MENU",
            "CLR*LA LIGNE", "CLR=LA MESURE", "CLR TENU + BOUTON:", "  ENLEVE SON $", "  + STEP: SON REGLAGE", "  + PAD: SES NOTES", "SOUS ECRAN &:MESURE", "OK: MESURE EN + / -", "VALUE: MIX DE PISTE", "A-D: 4 REGLAGES PRETS", "  FUNC+A-D: CHANGER", nullptr};
        static const char *const kGroupH[] = {"UN GROUPE A-D", "TRK ENCORE: MIDI >", "  SYNTHESE > PISTE", "  > MIDI...", "BOUTONS: SOMBRES MIDI", "  GRIS SYNTHESE", "  BLANCS PISTE", "A DROITE: VU-METRE", "TOURNER: REGLER", "REC+PLAY: ENREGISTRE",
            "  LE MOUVEMENT", "CLR*DERNIER BOUTON", "CLR=LES 4", "CLR TENU + BOUTON:", "  ENLEVE SON $", "  + PAD: LE SIEN", "A-D=DEFAUT", "OK: SORTIE", "TRK=SOLO, PUIS FIN", nullptr};
        static const char *const kStepH[] = {"EDITION (STEP)", "HAUT/BAS: 1/2 TON", "{}: DUREE", "VALUE: FORCE", "OCTAVE <>: +-1 OCTAVE", "TOURNE A-D: SON REGL.", "  +-100% SUR LA NOTE", "APPUIE UNE LETTRE:", "A NOTE: HAUTEUR", "  DUREE FORCE DECAL", "  (VOIX: DEBUT FIN)",
            "B REPETE: ROULEMENT", "  ACCELERE (D)", "  KEY: SA MATIERE", "  LOOPER: SA LECTURE", "PAS VIDE:L'AUTRE NOTE", "C LIGNE: PAS ETIRE", "  DECALE MIROIR", "D MESURE: TRANSPOSE", "  HAUT/BAS DECALE", "  MIROIR (C D: LIGNE)", "DECALE: LA FIN", "  REVIENT AU DEBUT", "LACHE LE STEP: FINI",
            "CLR: EFFACE LE REGL.", "C ET D: FLECHES,", "  OCTAVE, VALUE, CLR", "  = TOUTE LA LIGNE,", "  TOUTE LA MESURE", nullptr};
        static const char *const kBaseF[] = {"FUNC (RACCOURCIS)", "HAUT: COPIE MESURE", "BAS: COLLE MESURE", "{} &: DOUBLE MESURE",
            "CLR: ANNULER", "OK: REFAIRE", "A-D: Y MET LE DERNIER", "  REGLAGE TOURNE", "A-D=COMME AVANT", "REC: ENREGISTRER LA", "  SORTIE (PUIS PLAY)", "VALUE: TEMPO", "PLAY TAPE: TAP TEMPO", nullptr};
        static const char *const kTrackH[] = {"CRAYON: INSTRU", "TRK2-4: TOUS LES SONS", "HAUT/BAS: UN PAR UN", "{}: FAMILLE", "OK: LE CHOISIR", "  ENCORE: LE REGLER", "PAD+HAUT/BAS: ESSAYER",
            "PAD BATT.: SON PAD", "IMPORTER UN KIT:", "  SOUS LA LISTE, OK", "  WAV DE LA CARTE", "  OK: KIT OU UN SON", "  CLR: RETOUR", "CLR: OTER TES SONS", "CLR=PISTE PAR DEFAUT", "SOUS ECRAN &: SON", "  A VOLUME  B DEBUT", "  C FIN  D HAUTEUR", "SOUS ECRAN &:ETIRER", "  A ETIREMENT", "  B TRANSPOSE", "  C MODE", "  {} CALE AU TEMPS", "CRAYON=SONS", "CRAYON: RETOUR", nullptr};
        static const char *const kTrackVoiceH[] = {"CRAYON: LE SON", "LOOPER: LES 8 BOUCLES", "  HAUT/BAS: CHOISIR", "  OK: SES REGLAGES", "  CLR: L'EFFACER", "PAD: SON + REGLAGES", "A VOLUME  B DEBUT",
            "C FIN  D HAUTEUR", "A-D=DEFAUT", "CLR*DERNIER BOUTON", "CLR=PISTE PAR DEFAUT", "CLR TENU + BOUTON:", "  ENLEVE SON $", "  + PAD: LE SIEN", "ENVERS: SYNTHESE, D", "SPLIT: {} UNE COUPE", "REC: ENREGISTRER", "SOUS ECRAN &:ETIRER", "  A ETIREMENT", "  B TRANSPOSE", "  C MODE", "  {} CALE AU TEMPS", "  D SUIT TEMPO", "  (LOOPER, WAV)", "K7: CASSETTE (LOOPER)", "  PAD TENU: ENREGISTRE", "  A MODE  B MESURES", "  C GARDE  D VITESSE", "CRAYON=SONS", "CRAYON: RETOUR", nullptr};
        static const char *const kAutosH[] = {"AUTOMATIONS", "F7=OUVRE, F7*FERME", "8 LIGNES: 7 PISTES", "  ET GLOBAL", "HAUT/BAS: LIGNE", "TRK: SA LIGNE =SOLO", "{}: BOUCLE DES $", "  1/2 A 16 MESURES", "VALUE:", "  AMPLITUDE DES $", "  0 A 150%,*COUPE", "OK: SES REGLAGES", "  HAUT/BAS: UN PAR UN", "  {}: SA BOUCLE SEULE", "  REC+PLAY, VALUE:", "  REDESSINE SON $", "  OK: RETOUR", "REC+PLAY, A-D:", "  EN ENREGISTRER",
            "CLR*CE QUI EST CHOISI", "CLR=TOUT L'ECRAN", "FUNC+CLR: ANNULER", nullptr};
        static const char *const kOverH[] = {"GLOBAL (F7)", "F7: GLOBAL, PUIS SORT", "F7=AUTOMATIONS", "TRK*MUET =SOLO", "POINT: REGLAGE CHANGE", "(LES PADS JOUENT)", "A-D*GROUPES", "  DU MORCEAU", "  OK: SORTIE", "A-D: 4 REGLAGES PRETS", "  FUNC+A-D: CHANGER", "SOUS ECRAN &:BLOC", "  (4 BLOCS)", "OK: BLOC ACTIF/COUPE", "FUNC+HAUT: COPIE BLOC",
            "FUNC+BAS: COLLE BLOC", "HAUT/BAS: LIGNE", "  PISTE OU GLOBAL", "  OU TRK TENU + A-D", "  A-D ET VALUE: SIENS", "{}: BOUCLE DES $", "  1/2 A 16 MESURES", "LIGNE GLOBAL, VALUE:", "  AMPLITUDE DES $", "  0 A 150%,*COUPE", "C, GAMME PERSO: PIANO", "  PAD+HAUT/BAS, OCT.", "CLR*DERNIER BOUTON", "CLR=LES 4", "CLR TENU + BOUTON:", "  ENLEVE SON $", nullptr};
        static const char *const kSongsH[] = {"MORCEAUX (F4)", "STEP OU OK: OUVRIR", "FUNC+HAUT: COPIER", "FUNC+BAS: COLLER", "FUNC+{}: DOUBLER", "CLR: EFFACER",
            "VALUE: SON ICONE", "VALUE*NOM", "  STEP, PADS: LETTRES", "  OCTAVE+: CHIFFRES", "  }: ESPACE", "  CLR: EFFACE", "  OK: GARDER", "REC: EXPORTER", "  UN WAV PAR PISTE", "  + LE MIX", "SOUS ECRAN &:PRISES", "  OK: ECOUTER", "  TRK5-7: CHARGER", "  TRK+STOP: MUET", "  A: DEBUT (SECONDES)", "  VALUE: SON ICONE", "  VALUE*NOM", "  DOSSIER + TRK7:", "  DANS LE LOOPER", nullptr};
        static const char *const kChainH[] = {"SONG (F4)", "DES MORCEAUX DE SUITE", "STEP: UNE PLACE", "A: QUEL MORCEAU ICI", "  (SA COPIE A ELLE)", "A LA FIN, A GAUCHE:", "  LOOP, SANS FIN", "B: COMBIEN DE FOIS", "C: SON ENTREE", "D: SA SORTIE", "OK: ENTRER DEDANS", "  F4: REMONTER",
            "OK SUR VIDE: NOUVEAU", "VALUE: SONG 1 A 16", "  VALUE*SON NOM", "QUAND LA SONG JOUE:", "  TRK: COUPE, REMET", "  PLAY: TOUT SE JOUE", "  TRK=SOLO", "  HAUT/BAS: LIGNE", "  OU TRK TENU + A-D", "  A-D, VALUE, PADS:", "  POUR CETTE LIGNE", "  OCTAVE <>: LES PADS", "  F7: GLOBAL REVIENT", "  REC: TOUT EST GARDE", "A L'ARRET, REC=EXPORT", "  UN WAV STEREO", "  DANS PRISES", "STEP TENU: TRK, PADS", "  COUPE PISTES, BLOCS", "  C, D: LONGUEURS",
            "B-D POUSSE: PASSAGE", "  PLAY: L'ECOUTER", "  {}: FIN OU DEBUT", "  HAUT/BAS: UN AUTRE", "F7: AUTOMATIONS", "  TRK: SA PISTE", "F7=CELLES D'UNE PLACE", "  OK: OUVRE UNE LIGNE", "  REC+PLAY, VALUE:", "  REDESSINE SON $", "F7 TENU + VALUE:", "  AMPLITUDE DES $", "  DES MORCEAUX", "  VALUE*AUCUNE, REMET", "F7, &: LES NOTES", "  JOUEES PAR-DESSUS", "CLR*OTE LA PLACE", "CLR=VIDE LA SONG", "  $  : LES 5 ICI", "CLR TENU + STEP:", "  PLACE PAR DEFAUT", "  + BOUTON: SON $", nullptr};
        static const char *const kNotesH[] = {"NOTES (SONG, F7)", "PAR-DESSUS LE MORCEAU", "  JAMAIS A SA PLACE", "TRK COUPE: LE MORCEAU", "  SE TAIT, PAS ELLES", "REC+PLAY, TRK TENU", "  + PAD: ON LES GARDE", "  MEME TRK: AJOUTE", "  AUTRE TRK: REMPLACE", "    LA MESURE", "{}: UNE NOTE", "  A: HAUT  B: DUREE", "  C: FORCE D: TEMPS", "HAUT/BAS: LA MESURE", "TRK: QUELLE PISTE", "PAD: QUELLE LIGNE", "OCTAVE: SON OCTAVE", "STEP: POSE, OTE",
            "STEP TENU: A-D", "  OCTAVE: LA DEPLACE", "CLR*OTE LA NOTE", "  + STEP: CE PAS", "  + BAS: LA MESURE", "CLR=OTE TOUTES ICI", nullptr};
        static const char *const kChainF[] = {"FUNC (SONG)", "HAUT: COPIE LA PLACE", "BAS: LA COLLE", "  (OU LE MORCEAU PRIS", "  DANS UNE LISTE)", "{} &: DOUBLE A COTE", "REC: ENREGISTRER LA", "  SORTIE (PUIS PLAY)", "VALUE: TEMPO", "CLR: ANNULER", "OK: REFAIRE", nullptr};
        static const char *const kSoundsH[] = {"SONS (F8 TENU)", "LES SONS ENREGISTRES", "HAUT/BAS: CHOISIR", "OK: SES REGLAGES",
            "CLR: EFFACER", "CRAYON: RETOUR", nullptr};
        static const char *const kOverF[] = {"FUNC (GLOBAL)", "HAUT: COPIE BLOC", "BAS: COLLE BLOC", "{} &: DOUBLE BLOC", "CLR: ANNULER", "OK: REFAIRE", "A-D: Y MET LE DERNIER",
            "  REGLAGE TOURNE", "A-D=COMME AVANT", "REC: ENREGISTRER LA", "  SORTIE (PUIS PLAY)", "VALUE: TEMPO", "PLAY TAPE: TAP TEMPO", nullptr};
        static const char *const kSongsF[] = {"FUNC (MORCEAUX)", "HAUT: COPIE MORCEAU", "BAS: COLLE, AU CHOIX", "  NOTES TOUT REGLAGES", "{} &: DOUBLE A COTE", "VALUE: TEMPO", "PLAY TAPE: TAP TEMPO", nullptr};
        static const char *const kTrackF[] = {"FUNC (CRAYON)", "CLR: ANNULER", "OK: REFAIRE", "TRK2-4, A-D: Y MET", "  LE DERNIER REGLAGE", "  TOURNE",
            "REC: ENREGISTRER LA", "  SORTIE (PUIS PLAY)", "VALUE: TEMPO", "PLAY TAPE: TAP TEMPO", nullptr};
        const char *const *lines = kMelodicH;
        const char *const *func = kBaseF;
        if (simple()) { *main = simple_help(), *funcs = nullptr; return; }
        if (help_back_ == kOverview) func = kOverF;
        else if (help_back_ == kSongs) func = songs_page_ == 2 ? kChainF : kSongsF;
        else if (help_back_ == kTrack) func = kTrackF;
        else if (help_back_ == kSounds || step_held_ >= 0) func = nullptr;
        if (help_back_ == kTrack) lines = is_voice(track_) ? kTrackVoiceH : kTrackH;
        else if (help_back_ == kOverview) lines = autos_ ? kAutosH : kOverH;
        else if (help_back_ == kSongs) lines = songs_page_ == 2 ? (chain_view_ == kChainAutos && notes_tab_ && !song_lines_ ? kNotesH : kChainH) : kSongsH;
        else if (help_back_ == kSounds) lines = kSoundsH;
        else if (step_held_ >= 0) lines = kStepH;
        else if (help_bank_ >= 0) lines = kGroupH;
        else if (track_ == kDrums) lines = kDrumsH;
        else if (track_ == kVoice3) lines = kLooperH;
        else if (is_voice(track_)) lines = kVoiceH;
        *main = lines;
        *funcs = func;
    }
    // The help's lines, one list (simon): the screen's, then (a title) FUNC's, then the keys of every screen. Its
    // title apart. -1: none.
    static constexpr int kHelpAll = 96;
    int help_line(int i, const char **text) {
        const char *const *main, *const *func;
        help_lists(&main, &func);
        static const char *const kEverywhere[] = {"=PARTOUT", "F3*AIDE EN HAUT", "F3=CE MANUEL", "F4: MORCEAUX", "F7: GLOBAL", "F8*INSTRUMENT",
            "F8=LES SONS", "REC: ENREGISTRER", "TRK=SOLO, PUIS FIN", "  (EN LE LACHANT)", "TRK TENU + PADS:", "  JOUER, SANS SOLO", "OCTAVE <>: LES PADS", "TRK+STOP: MUET", "TRK+PLAY: ON ENTEND", "PAD+STOP: PAUSE NOTE", "PAD+PLAY: LA REJOUE", "CLR: CE QU'ON VOIT", "  TENU: TOUT L'ECRAN", "  + CHOSE: ELLE SEULE", "F8, CLR=PISTE DEFAUT", "POINT: REGLAGE CHANGE", "PLAY: TOUT REVIENT", "STOP: ARRETE ET SAUVE", "FUNC SEUL: SES", "  RACCOURCIS ICI", nullptr};
        if (i == 0) { *text = "*1X \"2X =TENU"; return 0; }   // (first: what the signs say)
        if (i == 1) { *text = "$  : AUTOMATION"; return 0; }
        int n = 2;
        for (int k = 1; main[k]; k++, n++) if (n == i) { *text = main[k]; return 0; }
        if (func) {
            if (n == i) { *text = func[0]; return 1; }
            n++;
            for (int k = 1; func[k]; k++, n++) if (n == i) { *text = func[k]; return 0; }
        }
        const char *const *const all = simple() ? simple_everywhere() : kEverywhere;
        for (int k = 0; all[k]; k++, n++) if (n == i) { *text = all[k][0] == '=' && k == 0 ? all[k] + 1 : all[k]; return k == 0 ? 1 : 0; }
        return -1;
    }
    int help_count() { const char *t; int n = 0; while (n < kHelpAll && help_line(n, &t) >= 0) n++; return n; }
    int help_func_at() {   // where FUNC's part starts (0: none)
        const char *t;
        for (int i = 0; i < kHelpAll; i++) { const int k = help_line(i, &t); if (k < 0) break; if (k == 1) return i; }
        return 0;
    }
    static constexpr int kHelpRows = 11;
    // The help (F3): stays until F3 again (simon), UP/DOWN go through it. A full page (simon: no tempo nor track on
    // top): its title in a white band at the very top, its icon each side; then each line its key bright and what it
    // does grey, the parts boxed, a bar at the right showing where; the language at the bottom.
    void draw_help(enaga::Canvas &canvas) {
        canvas.rect(0, 18, 128, 110, 0);
        if (help_enc_) { draw_knob_test(canvas); return; }
        canvas.rect(0, 0, 128, 18, 0);
        const char *const *main, *const *func;
        help_lists(&main, &func);
        canvas.rect(0, 0, 128, 12, 15);
        const char *badge = help_scroll_ > 0 && help_scroll_ >= help_func_at() && help_func_at() > 0 ? "@func" : "@help";
        icon(canvas, 2, 2, small_icon(badge), 7, 0);
        icon(canvas, 119, 2, small_icon(badge), 7, 0);
        say_mid(canvas, 64, 2, main[0], 0);
        const int total = help_count();
        constexpr int top = 15, row_h = 9;
        for (int r = 0; r < kHelpRows; r++) {
            const char *text;
            const int kind = help_line(help_scroll_ + r, &text);
            if (kind < 0) break;
            const int y = top + r * row_h;
            if (kind == 1) {                           // a part's title, boxed
                canvas.rect(0, y - 1, 123, 9, 5);
                say(canvas, 2, y, text, 15);
                continue;
            }
            say_pressed(canvas, 0, y, text, 15, 10);
        }
        if (total > kHelpRows) {                       // where in it: the bar at the right
            const int span = kHelpRows * row_h, h = span * kHelpRows / total, at = top + (span - h) * help_scroll_ / (total - kHelpRows);
            canvas.rect(125, top, 2, span, 3);
            canvas.rect(125, at, 2, h, 15);
        }
        canvas.rect(0, 117, 128, 11, 0);
        canvas.rect(0, 117, 128, 1, 4);
        canvas.text(2, 120, english() ? "UP/DOWN  LANGUAGE: EN" : "HAUT/BAS  LANGUE: FR", 6);   // (in its own words)
    }

    // The knobs' test: each reading, newest on top: the knob, what the unit sent (detents), what was taken (* when
    // turned the spin's way), the time since that knob's last reading, the speed step; the sums at the bottom.
    void draw_knob_test(enaga::Canvas &canvas) {
        canvas.rect(0, 18, 128, 10, 15);
        say(canvas, 2, 19, "TEST BOUTONS", 0);
        say(canvas, 0, 30, "BTN RECU PRIS  MS  X", 6);
        auto num = [](char *at, int v, int width) {   // right-aligned, its sign
            char d[8];
            int k = 0, a = v < 0 ? -v : v;
            do d[k++] = char('0' + a % 10), a /= 10; while (a && k < 6);
            if (v < 0) d[k++] = '-';
            for (int i = 0; i < width; i++) at[i] = ' ';
            for (int i = 0; i < k && i < width; i++) at[width - 1 - i] = d[i];
        };
        for (int r = 0; r < knob_logged_; r++) {
            const KnobLog &l = knob_log_[r];
            char line[22];
            for (char &c : line) c = ' ';
            line[21] = 0;
            line[1] = l.knob == 4 ? 'V' : char('A' + l.knob);
            num(line + 3, l.raw, 4);
            num(line + 8, l.used, 4);
            line[12] = l.used != l.raw ? '*' : ' ';
            num(line + 13, l.gap, 5);
            num(line + 19, l.fast, 2);
            canvas.text(0, 39 + r * 9, line, r == 0 ? 15 : 10);   // (digits and letters only)
        }
        char sums[22];
        for (char &c : sums) c = ' ';
        sums[21] = 0;
        for (int k = 0; k < 4; k++) num(sums + k * 5, knob_sum_[k], 5);
        canvas.rect(0, 120, 128, 8, 0);
        canvas.text(0, 120, sums, 6);
    }

    // The songs (F4), page 1: the 16 of the bank, as the STEP keys lie (two rows of 8). A song kept on the card
    // filled, the one here framed; the arrows go through all 64 (the bank follows). Page 2 (the keys under the screen):
    // the live recordings.
    static constexpr int kFavourites = 6;
    static constexpr const char *kFavouriteIcons[kFavourites] = {"", "@star", "@heart", "@fire", "@bolt", "@robot"};   // (few, and no meaning given: everyone their code, simon)
    // The simple mode's cards: 16 to choose from (simon, 24 Dec), the first 5 the same.
    static constexpr int kKidDrawings = 17;
    static constexpr const char *kKidIcons[kKidDrawings] = {"", "@star", "@heart", "@fire", "@bolt", "@robot", "@moon", "@sun", "@flower", "@tree", "@fish", "@cat",
                                                            "@rabbit", "@butterfly", "@ghost", "@rocket", "@crown"};
    static constexpr const char *kFavouriteNames[kFavourites] = {"SANS ICONE", "ETOILE", "COEUR", "FLAMME", "ECLAIR", "ROBOT"};
    void draw_songs(enaga::Canvas &canvas) {
        canvas.rect(0, 18, 128, 110, 0);
        if (writing()) { draw_writing(canvas); return; }
        if (on_list()) { draw_song_list(canvas); return; }
        big_text(canvas, 4, 20, tr("PRISES"), 15, 2);
        icon(canvas, 106, 20, small_icon("@folder"), 7, 15, 2);
        if (songs_page_ == 1 && laying_ != kLayNone) { draw_where(canvas); return; }
        if (songs_page_ == 1) {
            say(canvas, 4, 46, "ENREGISTREMENTS", 15);
            if (list_count() == 0) {
                say(canvas, 4, 60, live_scanning_ || folders_scanning_ ? "..." : "FUNC+REC PUIS PLAY", 9);
            } else {
                const int first = live_cursor_ < 3 ? 0 : live_cursor_ - 2;
                for (int k = 0; k < 4 && first + k < list_count(); k++) {
                    const int i = first + k, y = 58 + k * 9;
                    if (i == live_cursor_) canvas.rect(2, y - 1, 124, 9, 15);
                    char t[24];
                    int n = 0;
                    if (i >= live_count_) {              // an export: its folder's name, as on the card
                        plain_text(t, folders_[i - live_count_], 14);
                        canvas.text(4, y, t, i == live_cursor_ ? 0 : 12);
                        if (i == live_cursor_ && browse_.ready() && browse_.frames()) {
                            label(t, "", int((browse_.frames() + 24000u) / 48000u), false);
                            for (n = 0; t[n];) n++;
                            t[n++] = 'S', t[n] = 0;
                            say_right(canvas, 112, y, t, 0);
                        }
                        icon(canvas, 116, y, small_icon("@folder"), 7, i == live_cursor_ ? 0 : 12);
                        continue;
                    }
                    const char *given = live_label(lives_[i].name);
                    if (given) for (int c = 0; given[c] && n < 8; c++) t[n++] = given[c];
                    else for (int c = 0; lives_[i].name[c] && lives_[i].name[c] != '.' && n < 8; c++) t[n++] = lives_[i].name[c];
                    while (given && n < 8) t[n++] = ' ';
                    t[n++] = ' ';
                    const int sec = int((lives_[i].bytes - 44) / (48000u * 4u));
                    char num[16];
                    label(num, "", sec, false);
                    for (int c = 0; num[c] && n < 20; c++) t[n++] = num[c];
                    t[n++] = 'S', t[n] = 0;
                    say(canvas, 4, y, t, i == live_cursor_ ? 0 : 12);
                    if (const int ic = live_icon(lives_[i].name)) icon(canvas, 116, y, small_icon(kFavouriteIcons[ic]), 7, i == live_cursor_ ? 0 : 12);   // its icon (VALUE)
                }
                if (preview_on_) {                       // where it is (and where it starts)
                    const uint32_t total = live_frames() ? live_frames() : 1;
                    canvas.rect(2, 96, 124, 2, 5);
                    canvas.rect(2, 96, int(124u * preview_player_.position() / total), 2, 15);
                }
                char f[24];
                label(f, "DEPART", live_start_, false);
                say(canvas, 4, 100, f, 9);
            }
            draw_song_tabs(canvas);
            if (now_ < show_until_) say(canvas, 4, 110, shown_, 15);
            else say(canvas, 4, 110, live_pick_ ? "TAPE UN PAD" : on_folder() ? "TRK7: DANS LE LOOPER" : "OK ECOUTE VALUE: NOM", 9);
            return;
        }
    }
    void draw_paste(enaga::Canvas &canvas) {               // FUNC + DOWN: which part, a window over the list, each key drawn as a key (simon)
        canvas.rect(2, 52, 124, 74, 15);
        canvas.rect(3, 53, 122, 72, 0);
        say(canvas, 8, 56, now_ < show_until_ ? shown_ : "COLLER ICI:", 15);
        static const char *const kKeys[3] = {"@kleft", "@kright", "@kdown"};
        static const char *const kWhat[3] = {"NOTES SEULES", "REGLAGES SEULS", "TOUT"};
        for (int k = 0; k < 3; k++) {
            const int y = 68 + k * 18;
            canvas.rect(8, y, 22, 13, 15);
            icon(canvas, 16, y + 3, small_icon(kKeys[k]), 7, 0);
            say(canvas, 36, y + 3, kWhat[k], 15);
        }
    }

    void draw_sampling(enaga::Canvas &canvas) {
        canvas.rect(0, 18, 128, 110, 0);
        if (mode_ == kChoosePad) {
            big_text(canvas, 4, 24, restore_ ? "RETOUR" : "MICRO", 15, 2);
            icon(canvas, 104, 20, restore_ ? kTrackIcons[kDrums] : kMicIcon, kIconSize, 15, 2);
            say(canvas, 4, 50, "TAPE UN PAD", 15);
            say(canvas, 4, 60, restore_ ? "POUR REMETTRE" : "PUIS FAIS TON SON", 15);
            say(canvas, 4, 70, restore_ ? "SON SON D'ORIGINE" : "TOUT DE SUITE", 15);
            say(canvas, 4, 90, restore_ ? "CLR: ENREGISTRER" : "CLR: SON D'ORIGINE", 9);
            say(canvas, 4, 100, mic_inside_ ? "MICRO DE LA MACHINE" : "MICRO SUR INPUT R", 9);
            say(canvas, 4, 110, "REC: ANNULER", 9);
            return;
        }
        if (taking_) { draw_take(canvas); return; }
        const bool waiting = !recorder_.heard(), voice = sample_row_ < 0;
        icon(canvas, 104, 20, kMicIcon, kIconSize, (now_ / 400) % 2 || !waiting ? 15 : 6, 2);   // the mic
        if (!mic_inside_) {                    // the built-in microphone: cut by the system without headphones
            big_text(canvas, 4, 22, "CASQUE ?", 15, 2);
            say(canvas, 4, 38, "LE MICRO MARCHE", 15);
            say(canvas, 4, 46, "AVEC UN CASQUE", 15);
            say(canvas, 4, 54, "(OU MICRO INPUT R)", 9);
        } else {
            big_text(canvas, 4, 24, waiting ? (voice ? "PARLE !" : "VAS-Y !") : "J'ECOUTE", 15, 2);
            say(canvas, 4, 50, waiting ? (voice ? "CHANTE, PARLE..." : "FAIS TON SON") : "S'ARRETE TOUT SEUL", 15);
        }
        // The input's level against the place it should be in, what to do about it, then how much of the time is used.
        const int says = gain_word();
        say(canvas, 4, 62, "NIVEAU", 9);
        say_right(canvas, 124, 62, !recorder_.heard() && says == 0 ? "" : says > 0 ? "SATURE" : says < 0 ? "FAIBLE" : "BIEN", says != 0 && (now_ / 250) % 2 ? 6 : 15);
        draw_mic_level(canvas, 4, 71, 120, 8, recorder_.level());
        canvas.rect(4, 86, 120, 3, 3);
        canvas.rect(4, 86, int(recorder_.progress() * 120.0f), 3, 11);
        draw_gain_way(canvas, 95, says);
        if (voice) say(canvas, 4, 112, "REC: C'EST FINI", 7);
        else say(canvas, 4, 104, drum_name(sample_row_), 11), say(canvas, 4, 114, "REC: C'EST FINI", 7);
    }
    // The microphone's level: 48 dB wide (a quarter of full scale filled the old one: nobody saw it clip, simon); under it, a line
    // where the peaks should be, -26 to -4 dB; past full scale, all of it blinks.
    void draw_mic_level(enaga::Canvas &canvas, int x, int y, int w, int h, float level) {
        const auto at = [&](float db) { return db <= -48.0f ? 0 : db >= 0.0f ? w : int((db + 48.0f) * float(w) * (1.0f / 48.0f)); };
        const int now = level > 1e-4f ? at(6.0206f * enaga::dsp::log2(level)) : 0, from = at(-26.0f), to = at(-4.0f);
        const bool over = level >= Recorder::kFull;
        canvas.rect(x, y, w, h, 3);
        canvas.rect(x, y, now, h, over && (now_ / 100) % 2 ? 8 : 15);
        canvas.rect(x + to, y, 1, h, now > to ? 0 : 8);
        canvas.rect(x + from, y + h + 1, to - from, 1, 15);
        canvas.rect(x + from, y + h, 1, 2, 15), canvas.rect(x + to - 1, y + h, 1, 2, 15);
    }
    // What the take says of the GAIN knob so far: 1 too high (it clips), -1 too low (once there has been time to tell), 0 fine.
    int gain_word() const {
        const float top = recorder_.top();
        return top >= Recorder::kFull ? 1 : top > 0.0f && top < 0.05f && recorder_.heard() && recorder_.length() > 24000 ? -1 : 0;
    }
    // Which knob, and where it is on the unit (simon: small, seldom used, forgotten): the built-in microphone's over the screen, at
    // its right; INPUT R's at its left.
    void draw_gain_way(enaga::Canvas &canvas, int y, int says) {
        const char *what = says > 0 ? "BAISSE LE GAIN" : says < 0 ? "MONTE LE GAIN" : mic_inside_ ? "GAIN DU MICRO" : "GAIN INPUT R";
        const uint8_t grey = says != 0 ? 15 : 11;
        if (mic_inside_) {
            say_right(canvas, 112, y, what, grey);
            for (int k = 0; k < 7; k++) canvas.rect(115 + k, y + 6 - k, 2, 1, grey);      // an arrow up and to the right
            canvas.rect(117, y, 5, 1, grey), canvas.rect(121, y, 1, 5, grey);
        } else {
            say(canvas, 16, y, what, grey);
            canvas.rect(4, y + 3, 9, 1, grey);                                            // to the left
            for (int k = 0; k < 4; k++) canvas.pixel(4 + k, y + 3 - k, grey), canvas.pixel(4 + k, y + 3 + k, grey);
        }
    }

    // The LOOPER's: how long to wait, then the bars going by, one box each (those of this take full, the others it may still have).
    void draw_take(enaga::Canvas &canvas) {
        const Takes::State st = takes_.state();
        const double at = takes_.at();
        const bool wait = st != Takes::kTake && st != Takes::kLayer, layer = st == Takes::kLayer || (wait && takes_.layer());
        const int beats = wait ? 1 + int(-at * 4.0) : 0, bar = wait || at < 0.0 ? 0 : int(at), most = takes_.most();
        icon(canvas, 104, 20, kMicIcon, kIconSize, !wait || (now_ / 400) % 2 ? 15 : 6, 2);
        char big[22] = "DANS 1", what[22] = "BOUCLE 1", over[22] = "PAR-DESSUS BOUCLE 1";
        if (!wait) copy_bytes(big, "MESURE 1", 9), big[7] = char('1' + (bar < 8 ? bar : 8));
        else big[5] = char('0' + (beats < 1 ? 1 : beats > 4 ? 4 : beats));
        what[7] = over[18] = char('1' + takes_.row());
        big_text(canvas, 4, 22, !mic_inside_ ? "CASQUE ?" : layer && !wait ? "+ COUCHE" : big, 15, 2);
        say(canvas, 4, 44, layer ? over : what, 12);
        const int n = layer && !wait ? loop_bars(takes_.row()) : most;
        const double in = layer && !wait && n > 0 ? at - double(int(at / double(n)) * n) : at;
        for (int m = 0; m < n && m < 4; m++) {
            const int x = 4 + m * 31;
            canvas.rect(x, 54, 28, 14, 3);
            if (wait) continue;
            const double part = in - double(m);
            const int w = part >= 1.0 ? 28 : part > 0.0 ? int(part * 28.0) : 0;
            if (w > 0) canvas.rect(x, 54, w, 14, layer ? 11 : 15);
        }
        say(canvas, 4, 74, recorder_.top() >= Recorder::kFull ? "SATURE" : "NIVEAU", recorder_.top() >= Recorder::kFull && (now_ / 250) % 2 ? 6 : 15);
        draw_mic_level(canvas, 44, 74, 80, 5, takes_.level());
        if (takes_.next_row() >= 0) {
            char next[22] = "ENSUITE BOUCLE 1";
            next[15] = char('1' + takes_.next_row());
            say(canvas, 4, 88, next, 15);
        } else {
            say(canvas, 4, 88, wait ? "ATTENDS LE 1" : takes_.ending() ? "ELLE TOURNE BIENTOT" : layer ? "PAD: ENCORE UNE" : "PAD VIDE: SUIVANTE", 15);
        }
        say(canvas, 4, 98, layer && !wait ? "FUNC+CLR: L'ENLEVER" : wait ? "FUNC+CLR: ANNULER" : "MEME PAD: PAR-DESSUS", 9);
        say(canvas, 4, 112, wait ? "REC: ANNULER" : "REC: C'EST FINI", 9);
    }
    // How many bars a loop's round takes (as its notes are).
    int loop_bars(int row) const {
        const double tempo = double(enaga::clock::tempo()), n = double(groove_.loop_length(row)) * (tempo < 1.0 ? 1.0 : tempo) / (240.0 * double(ENAGA_SAMPLE_RATE));
        return n < 1.5 ? 1 : n < 4.0 ? int(n + 0.5) : 4;
    }

    // A step's note by its own name, its HAUTEUR counted, 5 letters at most (SOL#2: without its octave's number).
    void own_name(int row, int step, int page, char *out) const {
        const int m = groove_.shown_note(track_, row, kPitch, step, page);
        char name[12];
        note_name(groove_.note(track_, row) + (melodic_slot(track_) >= 0 ? 0 : 48) + 12 * page + (m == kNoMovement || is_octave_mark_v28(m) ? 0 : m), name);
        const char *said = tr(name);                   // (before the space goes: "DO1" is no word to tr)
        int n = 0;
        for (int k = 0; said[k]; k++) if (said[k] != ' ' && n < 6) out[n++] = said[k];
        if (n > 4 && out[n - 1] >= '0' && out[n - 1] <= '9') n--;
        if (n > 4 && out[n - 1] == '-') n--;
        out[n] = 0;
    }

    const char *drum_name(int row) const { return kDrumNames[groove_.drum_kit(row)][groove_.drum_sound(row)]; }

    // A STEP key: let go at once, a note on or off there; held while a knob turns, that step's setting (as a movement
    // recorded on it, playing or not, a note there or not). CLR while held: that step's movements gone.
    bool step_at(int key, int *out) {
        const int row = selected_[track_], i = key - ENAGA_KEY_STEP1, step = row_first(row) + i;
        const int n = groove_.count_page(track_, row, page(), sub());
        if (i >= n || i >= shown_per_bar(row, page()) || step >= kStepIds) {     // past the line's steps in this bar (< >): not a step
            show_value("PAS", n, false);
            return false;
        }
        *out = step;
        return true;
    }
    // A STEP held (long) where the chosen line has no note but another shown has one there (simon): that note is the one edited,
    // the nearest line's, below first; let go, the line chosen before is back. Only where the notes are seen, nothing turned yet.
    void take_note() {
        if (step_held_ < 0 || step_turned_ || took_ || !on_track() || mode_ != kPlaying || now_ - step_since_ < kLongMs) return;
        took_ = true;                                  // (looked at once a hold)
        const int from = selected_[track_], i = step_key_ - ENAGA_KEY_STEP1, down = notes_up() ? -1 : 1;
        if (step_key_ < 0 || note_held()) return;
        for (int n = 2; n < 2 * kRows; n++) {
            const int row = from + (n % 2 ? -down : down) * (n / 2);
            if (row < 0 || row >= kRows || i >= groove_.count_page(track_, row, page(), sub()) || i >= shown_per_bar(row, page())) continue;
            const int step = row_first(row) + i;
            if (step >= kStepIds || !(one_screen() ? groove_.shown_pages(track_, row, step) != 0 : groove_.shown_on(track_, row, step, shown_page()))) continue;
            took_from_ = from, took_track_ = track_;
            selected_[track_] = row, step_held_ = step;
            simple_held();
            return;
        }
    }
    void give_row_back() {
        if (took_from_ >= 0) selected_[took_track_] = took_from_;
        took_from_ = -1, took_ = false;
    }
    bool took_ = false;
    int took_from_ = -1, took_track_ = 0;
    void hold_step(int key) {
        give_row_back();
        int step;
        if (!step_at(key, &step)) return;
        step_key_ = key;
        step_held_ = step;
        step_turned_ = false;
        step_page_ = -1;                              // (the step editor opens on its 4 choices)
        arrow_at_ = 0;
        step_since_ = now_;
        if (!clr_with()) return;
        step_since_ = now_ - kLongMs;                 // CLR held first: the same as the STEP held first
        take_note();
        clr_step();
    }
    void let_go_step(int key) {
        if (key != step_key_) return;
        const bool turned = step_turned_;
        const int step = step_held_;
        step_key_ = step_held_ = -1;
        give_row_back();
        grow_for_length();
        if (turned || now_ - step_since_ >= kLongMs) return;   // (held long: its settings only, the note stays as it was)
        if ((mode_ != kPlaying && mode_ != kTrack)) return;   // (the pencil too: steps placed while setting a sound)
        const int row = selected_[track_];
        if (id_bar(step) * kSteps >= groove_.length(track_, row)) extend_to(row, id_bar(step) * kSteps, track_ == kDrums ? kEmpty : kRepeat);   // (a new drum bar: empty)
        const int oct = shown_page();
        if (const uint32_t notes = one_screen() ? groove_.shown_pages(track_, row, step) : 0) {   // (all of that line's there, whatever their octave)
            for (int q = -kPageMax; q <= kPageMax; q++) if (notes >> (q + kPageMax) & 1u) groove_.set_shown(track_, row, step, q, false);
            fit_bars(row, step);
            return;
        }
        groove_.set_shown(track_, row, step, oct, !groove_.shown_on(track_, row, step, oct));
        const bool put = groove_.shown_on(track_, row, step, oct);
        if (put && groove_.shown_pages(track_, row, step) == 1u << (oct + kPageMax) && groove_.nudge(track_, row, step)) groove_.set_nudge(track_, row, step, 0);   // (a note put, alone on its step: on time)
        if (put) {
            mark_octave(track_, row, step);
            put_touch(row, step);
        }
        fit_bars(row, step);
        if (put && !song_clock_.running()) {
            groove_.hit(track_, row, 75);
            if (groove_.kind(track_) != kBass && track_ != kDrums) {   // held a moment, to hear it
                if (preview_.active) end_preview();
                preview_ = {true, track_, row, now_ + kPreviewMs};
            } else {
                groove_.release(track_, row);   // a bass note: just a short one, to hear it
            }
        }
    }
    // ---- CLR erases what the screen shows, never anything else (simon, 25 Dec), the same everywhere:
    //   - alone: once, what is chosen (a line, a note, the knob turned last); held, all the screen, asked first;
    //   - with something else, in either order: that thing. A knob turned: its automation, the setting stays (REC on or off, PITCH and
    //     SCRATCH too). A STEP: its settings. A pad: what the screen shows of it, asked (the LOOPER, CLR first: its loop).
    // F8 is where a track is chosen: CLR held there, the whole track as made, asked with the list of what goes.
    // CLR + something: at once when small; asked when it changes the sound a lot. FUNC + CLR brings all of it back.
    static constexpr uint32_t kClrAfterMs = 300;
    bool clr_on() const { return clr_down_ && key_held_[ENAGA_KEY_CLR] && !func_; }
    bool clr_with() {                                // CLR held and something touched: about that; its question, if up by now, gives way
        if (!clr_on()) return false;
        asking_ = kAskNone, clr_used_ = true, note_until_ = 0;
        return true;
    }
    bool any_trk_held() const { for (bool h : trk_held_) if (h) return true; return false; }
    // F8 on a track's instrument, a voice's sound or the LOOPER's loops (not its other pages, nor a group open over it).
    bool clr_list_here() const { return mode_ == kTrack && !pencil_sound() && !pencil_two() && !pencil_tape() && !kit_open() && !(pencil_synth() && bank_ >= 0); }
    void clr_key(bool down) {
        if (down && kit_open()) { kit_back(); return; }   // (the import: one step back)
        if (down) {
            if (step_held_ >= 0) { clr_step(); return; }
            clr_bank_ = four_shown();                    // 4 settings shown: CLR is about them
            if (pad_held_row() >= 0) { clr_pad(pad_held_row()); return; }   // (the LOOPER too; CLR first then a pad: its loop)
            clr_down_ = true, clr_long_ = false, clr_since_ = now_, clr_turned_ = -1;
            clr_used_ = mode_ == kTrack && clr_bank_ < 0 && !clr_list_here();   // (nothing chosen there)
            // Turned and pushed together, the knob a little ahead: about that knob, never the line's notes.
            if (mode_ == kPlaying && clr_bank_ < 0 && turned_knob_ >= 0 && now_ - turned_at_ < kClrAfterMs) clr_turn(turned_knob_);
            return;
        }
        if (!clr_down_) return;
        clr_down_ = false;
        if (!clr_long_ && !clr_used_ && asking_ == kAskNone) clr_once();
    }
    // A knob turned, CLR held: true, the turn is not for the setting. Nor is the end of that turn, CLR just let go.
    bool clr_turn(int k) {
        if (on_chain()) return false;                // (chain_turn)
        if (clr_on()) {
            clr_with();
            if (clr_turned_ != k) clr_turned_ = k, clr_knob(k);
            clr_turned_at_ = now_;
            return true;
        }
        if (clr_turned_ == k && now_ - clr_turned_at_ < kClrAfterMs) return true;
        clr_turned_ = -1;
        return false;
    }
    void clr_knob(int k) {
        if (step_held_ >= 0) return;
        if (k < 4 && mode_ == kPlaying && bank_ < 0 && picked()) {   // the note chosen by < >: that one of its four
            static const char *const kOwn[4] = {"HAUTEUR", "DUREE", "FORCE", "DECALE"};
            clearing(kOwn[k], "REMIS PAR DEFAUT", [&]() {
                if (k == 3) groove_.set_nudge(track_, picked_row_, picked_, 0);
                else groove_.record_shown(track_, picked_row_, k == 0 ? kPitch : k == 1 ? kLength : kVelocity, picked_, picked_page_, kNoMovement);
            });
            return;
        }
        if (k == 4 && autos_shown() && autos_ == 2) { autos_clr_once(); return; }   // (VALUE is the curve chosen's there)
        if (k == 4 && (song_owner() || autos_shown())) { said("AMPLITUDE AUTO", "PAS D'AUTOMATION ICI", false); return; }
        const int four = k == 4 ? -1 : pencil_synth() && bank_ < 0 ? 0 : four_shown();
        if (k < 4 && four < 0 && !macros_here()) return;         // (nothing to turn there)
        const bool own = four == kVoiceFour, none = four == kShapeFour || (four == kTapeFour && k < 2);
        const int t = none || own ? -1 : k == 4 ? 16 + int(kMixVolume) : four == kTapeFour ? (k == 2 ? int(kTapeKeepT) : int(kTapeSpeedT)) : four < 0 ? macro_target(k) : four_target(four, k);
        const char *const name = four == kShapeFour ? (k < 3 ? shape_name(k) : "SUIT TEMPO") : four == kTapeFour ? tape_setting(k) : own ? kLoopKnobName[k] : target_name(t);
        if (!(own ? moving(kLoopKnob[k]) : target_moving(t))) { said(name, "PAS D'AUTOMATION ICI", false); return; }
        clearing(name, "$  OTEE", [&]() {
            if (own) clear_moves(kLoopKnob[k]); else target_clear(t, false);
        });
    }
    // A pad and CLR: what the screen shows of it. Settings shown: those of them that are its own; the steps: its notes shown.
    bool pad_has(int four, int k) const {
        if (four == kVoiceFour || four == kDrumFour) return true;
        if (four == kShapeFour) return k < 3 && track_ != kVoice && track_ != kVoice2 && shape_sound() >= 0;
        if (four == kTapeFour || song_owner()) return false;
        const int t = four_target(four, k);
        return t >= 0 && (pad_own(t) || pad_tune(t));
    }
    bool pad_tune(int t) const { return t == 0 && tuned(track_); }   // (HAUTEURS: the pad's own note, moved with UP/DOWN)
    void clr_pad(int row) {
        if (piano_here()) {                          // GAMME PERSO's piano: that pad, seen going back
            clearing("PAD", nullptr, [&]() { groove_.perso_back(row); });
            piano_said(row);
            return;
        }
        if (tape_here()) {                           // K7: its tape
            if (groove_.loop_length(row) > 1 || stems_.holds(row)) { ask_row_ = row; ask(kAskLoop); } else show_text("RIEN A EFFACER");
            return;
        }
        if (clr_list_here() && track_ == kDrums) { ask_own(); return; }
        const int four = four_shown();
        ask_row_ = row, clr_bank_ = four;
        ask_own_ = 0;
        for (int k = 0; k < 4 && four >= 0; k++) if (pad_has(four, k)) ask_own_ |= 1 << k;
        if (four < 0 ? mode_ != kPlaying : ask_own_ == 0) { said("CE PAD N'A RIEN", "A LUI SUR CET ECRAN", false); return; }
        if (four < 0 && !row_shown(row)) { said(row_name(row), "PAS DE NOTE ICI", false); return; }
        ask(kAskPad);
    }
    void pad_clear(int row, int four) {              // OK to that question (the pad may be let go by now)
        if (four < 0) { clearing(row_name(row), "SES NOTES EFFACEES", [&]() { clear_shown(row); }); return; }
        const bool was = pad_down_[row];
        const int chosen = selected_[track_];
        pad_down_[row] = true, selected_[track_] = row;
        clearing(row_name(row), "REMIS PAR DEFAUT", [&]() {
            for (int k = 0; k < 4; k++) {
                if (!(ask_own_ >> k & 1)) continue;
                if (four != kVoiceFour && four != kShapeFour && pad_tune(four_target(four, k))) groove_.clear_pad(track_, row);
                else clear_four(four, k, true);
            }
        });
        pad_down_[row] = was, selected_[track_] = chosen;
    }
    int ask_own_ = 0;                                // (a bit a knob: what that question is about)
    // The lists (songs, sounds, recordings): the one chosen, always asked (no undo brings a file back); held is the same.
    void list_clr() {
        const int i = sound_cursor_;
        const bool any = mode_ == kSounds ? (i < kRows ? groove_.sample_length(i) > 0 : i - kRows == 2 ? groove_.any_loop() : groove_.voice_length(i - kRows) > 0)
                       : songs_page_ == 1 ? list_count() > 0 : has_song_[song_cursor_] || song_cursor_ == slot();
        if (!any) { show_text("RIEN A EFFACER"); return; }
        if (mode_ == kSongs && songs_page_ == 1 && on_folder() && !browse_.bounced()) { show_text("EFFACE-LE SUR L'ORDI"); return; }   // (not ours)
        ask(mode_ == kSounds ? kAskSound : songs_page_ == 1 ? kAskLive : kAskSlot);
    }
    // Asked first: what would clear a lot at once. The question stays on screen; OK does it, any other key not.
    enum Ask : int { kAskNone, kAskTrack, kAskSlot, kAskSound, kAskLive, kAskLoop, kAskRescue, kAskFour, kAskPad, kAskExport, kAskSong, kAskScope, kAskStrip, kAskOwn, kAskKit, kAskPassage, kAskPlaceAutos, kAskChain, kAskNoteBar, kAskPlaceNotes, kAskAutos };
    void ask(int what) {
        asking_ = what, ask_bank_ = clr_bank_, ask_track_ = track_, ask_mode_ = mode_;
        note_until_ = 0;
    }
    void answer(bool yes) {
        const int what = asking_;
        asking_ = kAskNone;
        if (!yes || track_ != ask_track_ || mode_ != ask_mode_) { show_text(what == kAskExport || what == kAskSong ? "PAS EXPORTE" : what == kAskKit ? "RIEN IMPORTE" : "RIEN EFFACE"); return; }   // (a TRK touched since: no)
        clr_bank_ = ask_bank_;
        if (what == kAskTrack) clr_bar_now();
        else if (what == kAskFour) clear_bank(true);
        else if (what == kAskPad) pad_clear(ask_row_, ask_bank_);
        else if (what == kAskAutos) autos_answer();
        else if (what == kAskStrip) clearing(track_title(groove_, ask_row_), "PISTE PAR DEFAUT", [&]() { track_back(ask_row_); });
        else if (what == kAskScope) clearing(ask_row_ < 0 ? "MESURE" : "LIGNE", "REGLAGES EFFACES", [&]() { clear_scope(ask_row_ < 0 ? 3 : 2, ask_row_); });
        else if (what == kAskOwn) drop_own();
        else if (what == kAskKit) kit_load();
        else if (what == kAskLoop) empty_loop(ask_row_);
        else if (what == kAskSound && mode_ == kSounds) delete_sound(sound_cursor_);
        else if (what == kAskLive && mode_ == kSongs) { if (on_folder()) stop_preview(), delete_folder(); else delete_live(); }
        else if (what == kAskSlot && mode_ == kSongs) { if (simple()) simple_delete(); else delete_slot(song_cursor_); }
        else if (what >= kAskPassage) chain_answer(what);
        else if (what == kAskExport && mode_ == kSongs) begin_export();
        else if (what == kAskSong && on_chain()) begin_song_export();
    }
    // What F8's CLR held takes away, said in the question: the menus with a setting changed, then how many automations (as that track's line says, F7 held).
    void look_strip() {                              // (once, as it is asked)
        const int one = drum_one_, bank = bank_;
        const Mode mode = mode_;
        drum_one_ = -1;                              // (the kit's, not one drum's)
        mode_ = kPlaying, bank_ = 0;                 // (the three menus are told apart there only: menu_synth, menu_midi)
        changed_groups_ = 0;
        const uint32_t groups = changed_groups();
        changed_groups_ = 0;
        strip_menus_ = (groups & 0xF ? 1 : 0) | (groups & 0xF0 ? 2 : 0) | (groups & 0xF00 ? 4 : 0);
        for (int w = 0; w < kMixCount; w++) if (target_changed(16 + w)) strip_menus_ |= 8;
        drum_one_ = one, mode_ = mode, bank_ = bank;
        uint16_t list[kAutoMost];
        for (int i = 0; i < kTrackCount; i++) if (kTrackOrder[i] == track_) with_line(i, [&]() { strip_autos_ = auto_find(list); });
    }
    int strip_menus_ = 0, strip_autos_ = 0;
    static void add_text(char *out, int &n, const char *text) { while (*text && n < 21) out[n++] = *text++; out[n] = 0; }
    void draw_ask_strip(enaga::Canvas &canvas) {
        char text[22];
        int n = 0;
        canvas.rect(0, 40, 128, 50, 15);
        canvas.rect(1, 41, 126, 48, 0);
        say(canvas, 4, 44, "PISTE PAR DEFAUT ?", 15);
        static const char *const kMenus[3] = {"MIDI", "SYNTHESE", "PISTE"};
        static const int kBits[3] = {4, 2, 1};
        text[0] = 0;
        for (int i = 0; i < 3; i++) if (strip_menus_ & kBits[i]) { if (n) add_text(text, n, " "); add_text(text, n, tr(kMenus[i])); }
        canvas.text(4, 53, n ? text : tr(strip_menus_ ? "MIX" : "AUCUN REGLAGE CHANGE"), 12);
        const bool menus = n > 0;
        n = 0, text[0] = 0;
        if (menus && (strip_menus_ & 8)) add_text(text, n, tr("MIX"));
        if (n) add_text(text, n, ", ");
        char number[12];
        label(number, "", strip_autos_, false);
        add_text(text, n, number[0] == ' ' ? number + 1 : number), add_text(text, n, " AUTOMATION"), add_text(text, n, strip_autos_ > 1 ? "S" : "");
        canvas.text(4, 62, text, 12);
        say(canvas, 4, 71, "(LES NOTES RESTENT)", 9);
        say(canvas, 4, 80, "OK: OUI  AUTRE: NON", 12);
    }
    void draw_ask(enaga::Canvas &canvas) {
        if (asking_ == kAskStrip) { draw_ask_strip(canvas); return; }
        const char *q = "";
        char gives[24];
        const char *more = "(PAS D'ANNULATION)";
        switch (asking_) {
        case kAskTrack: q = simple() ? "EFFACER LES NOTES ?" : "EFFACER LA MESURE ?", more = "(CE QU'ON VOIT)"; break;
        case kAskSlot:
            q = "EFFACER LE MORCEAU ?";
            if (simple()) {                          // (its card is under the question: its number)
                int n = 0;
                add_text(gives, n, tr("EFFACER MORCEAU")), gives[n++] = ' ';
                simple_number(gives + n, song_cursor_ - kSlots + 1), n = text_length(gives);
                gives[n++] = ' ', gives[n++] = '?', gives[n] = 0, q = gives;
            }
            break;
        case kAskSound: q = "SUPPRIMER CE SON ?"; break;
        case kAskLive: q = on_folder() ? "SUPPRIMER L'EXPORT ?" : "SUPPRIMER L'ENREG. ?"; break;
        case kAskLoop: q = stems_.holds(ask_row_) ? "OTER CETTE PISTE ?" : "EFFACER LA BOUCLE ?", more = stems_.holds(ask_row_) ? "(RESTE SUR LA CARTE)" : "(FUNC+CLR: ANNULER)"; break;
        case kAskRescue: q = "ARRET BRUTAL"; break;
        case kAskFour: q = "REGLAGES DEFAUT ?", more = "(CES 4 REGLAGES)"; break;
        case kAskExport: q = "EXPORTER CE MORCEAU?", export_line(gives), more = gives; break;
        case kAskSong: q = "EXPORTER LA SONG ?", more = song_line(gives); break;
        case kAskScope: q = "REGLAGES A ZERO ?", more = ask_row_ < 0 ? "(TOUTE LA MESURE)" : "(TOUTE LA LIGNE)"; break;
        case kAskOwn: q = ask_row_ < 0 ? "OTER TES SONS ?" : "OTER TON SON ?"; break;
        case kAskKit: q = kit_all_ ? "REMPLACER TES SONS ?" : "REMPLACER TON SON ?"; break;
        case kAskPassage: q = "PASSAGE PAR DEFAUT ?", more = "(ET SES PISTES)"; break;
        case kAskPlaceAutos: q = "OTER LES $  ICI ?", more = song_lines_ == 1 ? "(TOUTE LA PLACE)" : "(TOUTE LA LIGNE)"; break;
        case kAskAutos: q = ask_row_ < 0 ? "VIDER LES 8 LIGNES ?" : "VIDER CETTE LIGNE ?", autos_asked(gives), more = gives; break;
        case kAskNoteBar: q = "REMPLACER LA MESURE?", more = "(D'UNE AUTRE PISTE)"; break;
        case kAskPlaceNotes: q = "OTER LES NOTES ICI ?", more = "(TOUTE LA PLACE)"; break;
        case kAskChain: q = "VIDER LA SONG ?", more = "LES MORCEAUX RESTENT"; break;
        default: break;
        }
        canvas.rect(0, 44, 128, 42, 15);
        canvas.rect(1, 45, 126, 40, 0);
        if (asking_ == kAskPad) {                    // which one, then what goes
            char which[22] = "PAD 1: ";
            which[4] = char('1' + ask_row_);
            int n = 7;
            add_text(which, n, tr(row_name(ask_row_)));
            canvas.text(4, 48, which, 15);
            say(canvas, 4, 57, ask_bank_ < 0 ? "EFFACER SES NOTES ?" : "REGLAGES DEFAUT ?", 12);
            if (ask_bank_ < 0 || ask_own_ == 15) say(canvas, 4, 66, ask_bank_ < 0 ? "(CE QU'ON VOIT)" : "(CES 4 REGLAGES)", 9);
            else {                                   // (the others of the four are the track's)
                n = 0;
                add_text(which, n, tr("SEULEMENT:"));
                for (int k = 0; k < 4; k++) if (ask_own_ >> k & 1) { const char one[3] = {' ', char('A' + k), 0}; add_text(which, n, one); }
                canvas.text(4, 66, which, 9);
            }
            say(canvas, 4, 75, "OK: OUI  AUTRE: NON", 12);
            return;
        }
        say(canvas, 4, 52, q, 15);
        if (asking_ == kAskRescue) {
            say(canvas, 4, 61, "RETROUVER MORCEAU ?", 12);
            say(canvas, 4, 70, "OK: OUI  CLR: NON", 12);
            return;
        }
        say(canvas, 4, 61, more, 9);
        say(canvas, 4, 70, "OK: OUI  AUTRE: NON", 12);
    }
    void watch_clr() {
        if (clr_down_ && !key_held_[ENAGA_KEY_CLR]) clr_down_ = false;   // (let go where its release went elsewhere)
        if (clr_down_ && !clr_long_ && !clr_used_ && now_ - clr_since_ >= kClrLongMs) {
            clr_long_ = true;
            clr_all();
        }
    }
    void clr_once() {
        if (autos_shown()) { autos_clr_once(); return; }
        if (clr_list_here() && clr_bank_ < 0) {      // F8's list: the user's own drum sounds, the loop chosen
            if (track_ == kDrums) { ask_own(); return; }
            if (loops_list() && !import_line()) {
                if (const int row = selected_[kVoice3]; groove_.loop_length(row) > 1 || stems_.holds(row)) { ask_row_ = row; ask(kAskLoop); return; }
                show_text("RIEN A EFFACER");
                return;
            }
            said("PISTE PAR DEFAUT:", "CLR TENU", false);
            return;
        }
        if (clr_bank_ >= 0 || mode_ == kOverview) { clear_touched(); return; }
        if (picked()) {                          // the note chosen by < >: that one only (once: what is chosen, as everywhere)
            clearing(row_name(picked_row_), "NOTE EFFACEE", [&]() { groove_.set_shown(track_, picked_row_, picked_, picked_page_, false); });
            picked_ = -1;
            return;
        }
        if (tape_here()) {                           // K7: the tape of the pad chosen
            if (groove_.loop_length(selected_[kVoice3]) > 1) empty_loop(selected_[kVoice3]), tape_look_ = 0; else show_text("VIDE: TIENS UN PAD");
            return;
        }
        // The line chosen on the screen (a drum, or a note): its notes shown (that bar, that page of 16 or octave page).
        const int row = selected_[track_];
        if (!row_shown(row)) { show_text("LIGNE VIDE: HAUT/BAS"); return; }   // nothing there: choose another line
        clearing(row_name(row), "LIGNE EFFACEE", [&]() { clear_shown(row); });
    }
    bool row_shown(int row) const {                  // (it has notes on the screen)
        const int bar = page() < track_bars() ? page() : 0;
        for (int i = 0; i < kSteps; i++) if (groove_.shown_on(track_, row, step_id(bar, sub(), i), page_at(row, step_id(bar, sub(), i)))) return true;
        return false;
    }
    void clear_shown(int row) {
        const int bar = page() < track_bars() ? page() : 0;
        const int from = one_screen() ? -kPageMax : shown_page(), to = one_screen() ? int(kPageMax) : from;
        for (int i = 0; i < kSteps; i++) for (int q = from; q <= to; q++) groove_.set_shown(track_, row, step_id(bar, sub(), i), q, false);
    }
    // The track has automations: what F8's CLR held clears (never the notes' own pitch, length and force). In kAutoPieces
    // pieces, one a frame (draw_overview): the whole at once is some 30 KB read, sound pushed out of the cache.
    static constexpr int kAutoPieces = kRows + 1;
    bool has_autos(int t, int piece) const {
        if (piece < kRows) {
            const int ks = t == kDrums ? Groove::kDrumSynth : piece == 0 && melodic_slot(t) >= 0 ? Groove::kMelodicSynth : 0;
            for (int k = 0; k < ks; k++) if (groove_.synth_moving(t, piece, k)) return true;
            for (int p = 0; p < kParamCount; p++) if (!note_param(p) && groove_.has_movements(t, piece, p)) return true;
            return false;
        }
        if (groove_.has_mute_movements(t)) return true;
        for (int w = 0; w < kMixCount; w++) if (groove_.mix_moving(t, w)) return true;
        for (int k = 0; k < kToneSettings; k++) if (groove_.tone_moving(t, k)) return true;
        for (int k = 0; k < Groove::strip_count(t); k++) if (groove_.strip_moving(t, k)) return true;
        return groove_.has_knob_mods(t);
    }
    // CLR held: all the screen, always asked (OK yes, any other key no).
    void clr_all() {
        if (autos_shown()) { autos_clr_all(); return; }
        if (clr_list_here()) { ask_row_ = track_; look_strip(); ask(kAskStrip); return; }
        if (tape_here() && mode_ == kPlaying) { clr_once(); return; }   // (K7: no notes on that screen)
        if (clr_bank_ >= 0) { ask(kAskFour); return; }
        ask(kAskTrack);                          // the notes shown, every line
    }
    void clr_bar_now() {                         // every line's notes on the screen, as CLR once does for one line
        clearing("MESURE EFFACEE", nullptr, [&]() { for (int row = 0; row < kRows; row++) clear_shown(row); });
    }
    // A STEP and CLR: the note's settings, as the STEP shows them; a page open (NOTE, REPETE), that page's four; F8, the four there. The
    // track's own automations on that step stay (CLR + their knob).
    void clr_step() {
        step_turned_ = true;                         // (let go: the note stays)
        if (scope()) {                               // LIGNE, MESURE: asked, the STEP may be let go meanwhile
            ask_row_ = scope() == 2 ? selected_[track_] : -1;
            ask(kAskScope);
            return;
        }
        const int row = selected_[track_];
        if (mode_ == kTrack) {
            const int four = pencil_synth() && bank_ < 0 ? 0 : four_shown();
            if (four < 0 || four == kShapeFour || four == kTapeFour) { show_text("RIEN A EFFACER"); return; }
            clearing("PAS", "CES 4 REGLAGES", [&]() {
                for (int k = 0; k < 4; k++) if (four == kVoiceFour) step_param_off(kLoopKnob[k]); else step_target_off(four_target(four, k));
            });
            return;
        }
        clearing(step_page_ < 0 ? "PAS" : step_page_name(step_page_), "REGLAGES EFFACES", [&]() {
            if (step_page_ < 0) {
                for (int p = 0; p < kParamCount; p++) if (note_param(p) || move_row(track_, 1, p) == 1) step_param_off(p);
                for (int k = 0; k < 4; k++) groove_.set_knob_mod(track_, k, step_held_, 0);   // (A-D turned with it)
                groove_.set_nudge(track_, row, step_held_, 0);   // (DECALE: on time)
                return;
            }
            const bool voice = is_voice(track_);
            for (int k = 0; k < 4; k++) step_target_off(bank_target(kStepBank, k));
            if (step_page_ == 0) {
                groove_.set_nudge(track_, row, step_held_, 0);
                if (!voice) step_param_off(kLength), step_param_off(kVelocity);
            } else if (voice) {
                groove_.clear_movement(track_, row, kOwnA, held_at(track_, row, kOwnA)), groove_.clear_movement(track_, row, kOwnB, held_at(track_, row, kOwnB));
                if (track_ == kVoice3) step_param_off(kPitch);   // (its VITESSE)
            }
        });
    }
    void step_param_off(int p) {                     // the STEP held, the line chosen: nothing of its own there
        const int row = selected_[track_];
        if (note_param(p)) groove_.record_shown(track_, row, p, step_held_, shown_page(), kNoMovement);
        else groove_.clear_movement(track_, row, p, held_at(track_, row, p));
    }
    void step_target_off(int t) {
        if (t < 0 || t == kEchoTime || clock_target(t)) return;
        const int row = track_ == kDrums ? selected_[kDrums] : 0;
        const auto synth = [&](int k) { if (track_ == kDrums || melodic_here()) groove_.clear_synth_movement(track_, row, k, held_lane(track_, synth_lane(track_, row, k))); };
        if (t < 8) step_param_off(effect_param(t % 4, t >= 4));
        else if (t < 12) synth(t - 8);
        else if (t < 16) { if (has_tones()) groove_.clear_tone_movement(track_, t - 12, held_lane(track_, tone_lane(track_, t - 12))); }
        else if (t < 20) { if (one_drum()) step_param_off(kDrumMixOf[t - 16]); else groove_.clear_mix_movement(track_, t - 16, held_lane(track_, mix_lane(track_, t - 16))); }
        else if (drum_k(t) >= 0) synth(drum_k(t));
        else if (t < 25) step_param_off(kStepParams[t - 20]);
        else if (mod2_target(t)) synth(t - kModT2 + 12);
        else if (t >= kStripT) groove_.clear_strip_movement(track_, strip_k(t), held_lane(track_, strip_lane(track_, strip_k(t))));
        else if (t >= kModT) synth(t - kModT);
    }

    // The drums' settings: the whole kit together, or only the drum whose pad is held (as its value shown). The
    // other tracks have one set of settings each.
    // In a menu (A-D, VALUE) a pad touched stays the sound being set once let go, so it can be hit again and again while it is
    // turned (simon, 29 Dec: each time it was let go, the knobs were the kit's again). TRK 1, or the menu left (OK): the kit's.
    // A STEP held keeps its own rule.
    bool menu_drum() const { return menu_drum_ && track_ == kDrums && mode_ == kPlaying && bank_ >= 0 && step_held_ < 0; }
    bool one_drum() const {
        if (track_ != kDrums) return false;
        if (simple()) return mode_ == kTrack && drum_one_ >= 0;   // (its F8 only: a knob is the whole kit's)
        if (held_as_ != kHandsHeld) return held_as_ >= 0;
        if (mode_ == kTrack && drum_one_ >= 0) return true;   // the pencil: the drum chosen last (TRK 1: all again)
        if (menu_drum()) return true;                    // a menu open: the same
        for (int r = 0; r < kRows; r++) if (pad_down_[r]) return true;
        return false;
    }
    // A roll's three (ROULEMENT, DUREE ROUL, PENTE ROUL): a line's own, never the whole kit at once (the drum chosen).
    bool roll_param(int p) const { return (p == kRoll || p == kShape || p == kReverse) && !is_voice(track_); }
    // KEY's pads play one sound: what each keeps of its own (ENVERS, DEBUT, FIN...) is turned for the 8 together, or, as on
    // the drums, for the pad held (the pencil: the pad chosen) only (simon).
    bool one_sound(int p) const {
        return (track_ == kVoice2 || (track_ == kVoice3 && p == kReverse)) && loop_own(p) && step_held_ < 0 && pad_held_row() < 0 && !(mode_ == kTrack && drum_one_ >= 0);
    }
    bool turns_row(int row, int p) const { return roll_param(p) ? row == selected_[track_] : one_sound(p) || turns_row(row); }
    bool turns_row(int row) const {
        if (all_pads()) return true;
        if (step_held_ >= 0 && mode_ == kPlaying) return row == selected_[track_];   // a STEP held: that line's note only
        return track_ != kDrums || one_drum() ? row == selected_[track_] : true;
    }
    // A voice's F8 page with no pad chosen (opened, or its TRK again): A-D set all 8 pads; a pad chosen: that one.
    bool import_line() const { return import_at_ >= 0 && import_at_ == selected_[kVoice3] && loops_list(); }
    bool loops_list() const { return track_ == kVoice3 && all_pads() && !pencil_two() && !pencil_tape(); }   // F8: the LOOPER's 8 loops
    bool all_pads() const { return mode_ == kTrack && track_page_ == 3 && is_voice(track_) && drum_one_ < 0 && pad_held_row() < 0; }
    // A setting's value now: its movement on the step playing (while it plays), else the setting.
    int held_move(int row, int p) const {        // the STEP held's own: a note's, on the octave page shown
        return note_param(p) ? groove_.shown_note(track_, row, p, step_held_, shown_page()) : groove_.movement(track_, row, p, held_at(track_, row, p));
    }
    int value_now(int row, int p) const {
        if (step_held_ >= 0) {                   // a STEP held: that step's (a note's own pitch: over HAUTEUR)
            const int m = held_move(row, p);
            if (p == kPitch) return m != kNoMovement ? m : 0;
            if (p == kLength) return groove_.step_value(track_, row, p, step_held_, shown_page());
            return m != kNoMovement ? m : groove_.param(track_, row, p);
        }
        const int own = value_own(row, p);
        return track_ == kDrums ? own : groove_.song_over(track_, p, own);   // (what the song adds)
    }
    int value_own(int row, int p) const {
        if (note_param(p)) return groove_.param(track_, row, p);   // (the track's knob over the notes': no automation)
        const int step = groove_.rec_step(track_, row, p);
        if (song_clock_.running() && step >= 0 && (step < kMaxSteps || step >= Groove::kExact)) {
            const int m = groove_.movement(track_, row, p, step);
            if (m != kNoMovement) return m;
        }
        return groove_.param(track_, row, p);
    }
    // Whether a setting has movements (on the drums turned: any of them).
    bool moving(int p) const {
        if (track_ == kDrums && !one_drum() && Groove::kit_move(p) >= 0 && groove_.strip_moving(kDrums, Groove::kit_move(p))) return true;   // (the kit's own)
        for (int r = 0; r < kRows; r++) {
            if (turns_row(r, p) && !note_param(p) && groove_.has_movements(track_, r, p)) return true;   // (a note's pitch, length, force: not an automation)
        }
        return false;
    }
    void clear_moves(int p) {
        if (track_ == kDrums && !one_drum() && Groove::kit_move(p) >= 0) groove_.clear_strip_movements(kDrums, Groove::kit_move(p));
        for (int r = 0; r < kRows; r++) {
            if (!turns_row(r, p)) continue;
            if (!note_param(p)) groove_.clear_movements(track_, r, p);   // (HAUTEUR, DUREE, FORCE: the notes' own stay)
        }
    }
    void reset_param(int p) {
        if (track_ == kDrums && !one_drum() && !roll_param(p)) { groove_.set_kit(p, 0); if (Groove::kit_move(p) >= 0) groove_.clear_strip_movements(kDrums, Groove::kit_move(p)); return; }   // the kit's knob back to nothing over the drums (theirs stay)
        for (int r = 0; r < kRows; r++)
            if (turns_row(r, p)) {
                groove_.set_param(track_, r, p, groove_.param_start(track_, p));
                last_turned_[track_][param_row(track_, r, p)][p] = groove_.param_start(track_, p);
            }
        clear_moves(p);
    }

    // A setting turned: of the track (the drums: the whole kit, or the drum held). Recording while it plays: the
    // movement goes on the step playing, starting from what that step plays now. Otherwise the setting itself
    // changes, and its movements are gone.
    // The lowest a setting goes on this track: ROULE (DEBUT's place off the voices) from 0.
    int param_ceiling(int p) const { return Groove::param_max(track_, p); }
    int param_floor(int p) const { return p == kShape && !is_voice(track_) ? 0 : groove_.param_min(track_, p); }   // (ROULE below 0: with ACCELERE)
    // ROULE shows as a number of hits, 1 (none) to 8: 16 steps of the setting each.
    bool roll_count(int p) const { return p == kRoll && !is_voice(track_); }
    static int hits_of(int v) { return roll_hits(v); }
    // DUREE ROUL shows as a number of steps, 1 (within the step) to 16 (a bar), as the engine rounds it (roll_steps).
    bool steps_count(int p) const { return p == kShape && !is_voice(track_); }
    static int steps_of(int v) { return roll_steps(v); }
    static int steps_value(int s) { return ((s - 1) * kFineMax + 7) / 15; }
    int shown(int p, int v) const { return roll_count(p) ? hits_of(v) : steps_count(p) ? steps_of(v) : v; }
    void turn(int p, int delta, const char *name, bool sign) {
        if (roll_count(p)) {          // by one hit
            const int m = groove_.movement(track_, selected_[track_], p, step_held_ >= 0 ? held_at(track_, selected_[track_], p) : 0);
            const int cur = step_held_ >= 0 && m != kNoMovement ? m : groove_.param(track_, selected_[track_], p);
            int h = hits_of(cur) + (delta > 0 ? 1 : -1);
            h = h < 1 ? 1 : h > 8 ? 8 : h;
            delta = roll_value(h, roll_rush(cur)) - cur;   // (its ACCELERE kept)
        } else if (steps_count(p)) {  // by one step
            const int m = groove_.movement(track_, selected_[track_], p, step_held_ >= 0 ? held_at(track_, selected_[track_], p) : 0);
            const int cur = step_held_ >= 0 && m != kNoMovement ? m : groove_.param(track_, selected_[track_], p);
            int s = steps_of(cur) + (delta > 0 ? 1 : -1);
            s = s < 1 ? 1 : s > 16 ? 16 : s;
            delta = steps_value(s) - (cur < 0 ? 0 : cur);
        } else if (p == kLength) {    // (a note's own: by steps, step_length; the track's: its 45 notches)
            if (step_held_ < 0 && !exact_turn_) delta *= accel(64);
        } else if (kParamMax[p] - kParamMin[p] > 20 && !exact_turn_) delta *= accel(param_ceiling(p) - param_floor(p));   // wide ranges: faster when turned fast
        const int row = selected_[track_], step = groove_.rec_step(track_, row, p);
        if (step_held_ >= 0) {                   // a STEP held: that step's setting, as a movement on it
            const int own = held_move(row, p), m = own == kNoMovement || (held_at(track_, row, p) >= Groove::kExact && !note_param(p)) ? own : groove_.step_value(track_, row, p, step_held_, shown_page());
            int v = p == kLength ? step_length(groove_.step_value(track_, row, p, step_held_, shown_page()), delta) :
                    (p == kPitch ? value_now(row, p) : m != kNoMovement ? m : groove_.param(track_, row, p)) + delta;   // (HAUTEUR: the note's own, over the track's)
            const int lowest = p == kLength ? 1 : param_floor(p);
            const int most = p == kLength ? length_most(groove_.kind(track_)) : param_ceiling(p);
            v = p == kPitch ? pitch_kept(v) : v < lowest ? lowest : v > most ? most : v;
            for (int r = 0; r < kRows; r++)
                if (turns_row(r, p)) {
                    if (note_param(p)) groove_.record_shown(track_, r, p, step_held_, shown_page(), v);
                    else groove_.record_movement(track_, r, p, held_at(track_, r, p), v);
                }
            step_turned_ = true;
            if (p == kPitch) v = follow_note(row, step_held_, v);
            if (p == kLength) length_set(), show_note_length(v);   // (a note's length; the track's DUREE is steps more or less)
            else if (whole_param(p)) show_percent(name, v);
            else show_value(name, shown(p, v), sign);
            return;
        }
        const bool all = track_ == kDrums && !one_drum() && !roll_param(p);
        if (all) {                               // the kit (no drum held): over each drum's own, never erasing it (simon)
            const int k = Groove::kit_move(p), at = groove_.rec_lane(kDrums, k < 0 ? -1 : strip_lane(kDrums, k));
            if (k >= 0 && recording_ && song_clock_.running() && at >= 0) {   // REC: the kit's movement, on the song's steps
                Lane &l = lane_touch(kLaneStrip, kDrums, 0, k, or_set(groove_.strip_movement(kDrums, k, at), groove_.kit(p)), at);
                const int most = Groove::kit_most(p), v = l.value + delta;
                groove_.record_strip(kDrums, k, at, v < -most ? -most : v > most ? most : v);
                l.value = groove_.strip_movement(kDrums, k, at);
                show_value(name, l.value, true);
                return;
            }
            const bool moved = k >= 0 && groove_.strip_moving(kDrums, k);
            groove_.set_kit(p, groove_.kit(p) + delta);
            if (moved) groove_.clear_strip_movements(kDrums, k), show_text("$  EFFACEE");
            else if (p == kLength) show_length("DUREES", groove_.kit(p));
            else show_value(name, groove_.kit(p), true);
            return;
        }
        // FORCE and DUREE turned (no STEP held): the track's, over every note's own (each note keeps the force
        // and length it was played with, simon), never written on the steps nor erasing them, REC or not.
        const bool over_notes = note_param(p);   // (HAUTEUR too: it transposes the notes, each keeps its own pitch)
        if (recording_ && song_clock_.running() && step >= 0 && !over_notes) {
            Touch &was = touch_[p];
            const bool going_on = was.active && was.track == track_ && was.row == row && was.all == one_sound(p);
            if (!going_on) end_param(p);
            const int own = groove_.movement(track_, row, p, step), m = own == kNoMovement || step >= Groove::kExact ? own : groove_.step_value(track_, row, p, step);
            // The hand first: a knob being turned goes on from its own value, not from what the song plays.
            int v = (going_on ? was.value : m != kNoMovement ? m : last_turned_[track_][param_row(track_, row, p)][p]) + delta;
            v = v < param_floor(p) ? param_floor(p) : v > param_ceiling(p) ? param_ceiling(p) : v;
            for (int r = 0; r < kRows; r++) {
                if (!turns_row(r, p)) continue;
                groove_.record_movement(track_, r, p, groove_.rec_step(track_, r, p), v);
                last_turned_[track_][param_row(track_, r, p)][p] = v;
            }
            if (going_on) was.back.notch([&](int r) { return groove_.rec_step(track_, r, p); });
            touch_[p] = {true, track_, row, v, step, kSteps, step, one_sound(p), false, now_, going_on ? was.back : Back()};   // and on the next steps
            if (whole_param(p)) show_percent(name, v);
            else show_value(name, shown(p, v), sign);
        } else {                                 // not recording: the setting, and its movements are gone
            int v = groove_.param(track_, row, p) + delta;
            v = v < param_floor(p) ? param_floor(p) : v;
            for (int r = 0; r < kRows; r++) {
                if (!turns_row(r, p)) continue;
                // KEY's 8 together: each pad keeps what it has of its own, as the kit's drums (a switch: all the same).
                const bool own = one_sound(p) && p != kReverse;
                const int w = own && r != row ? groove_.param(track_, r, p) + delta : v;
                groove_.set_param(track_, r, p, w < param_floor(p) ? param_floor(p) : w);
                last_turned_[track_][param_row(track_, r, p)][p] = groove_.param(track_, r, p);
            }
            if (!over_notes && moving(p)) {
                clear_moves(p);                  // (HAUTEUR: the notes' octaves stay, clear_moves keeps them)
                show_text("$  EFFACEE");
            } else if (p == kLength) {
                show_length("DUREES", groove_.param(track_, row, p));
            } else {
                if (whole_param(p)) show_percent(name, groove_.param(track_, row, p));
                else show_value(name, shown(p, groove_.param(track_, row, p)), sign);
            }
        }
    }

    // ENVERS, a switch: the value now (the step's movement while recording) the other way round.
    void flip_reverse() {
        const int row = selected_[track_], step = groove_.rec_step(track_, row, kReverse);
        int now = groove_.param(track_, row, kReverse);
        if (recording_ && song_clock_.running() && step >= 0) {
            const int m = groove_.movement(track_, row, kReverse, step);
            now = m != kNoMovement ? m : last_turned_[track_][param_row(track_, row, kReverse)][kReverse];
        }
        turn(kReverse, now > 0 ? -1 : 1, "ENVERS", false);
        const int v = recording_ && song_clock_.running() && step >= 0
                    ? groove_.movement(track_, row, kReverse, step) : groove_.param(track_, row, kReverse);
        if (now_ < show_until_ && shown_[0] == 'E') show_text(v > 0 ? "ENVERS: OUI" : "ENVERS: NON");
    }

    // Bars: a row's (its length over its steps per bar), the track's (its longest row's).
    int row_bars(int row) const {
        const int per_bar = groove_.steps_per_bar(track_, row);
        return (groove_.length(track_, row) + per_bar - 1) / per_bar;
    }
    int track_bars() const {
        int most = 1;
        for (int r = 0; r < kRows; r++)
            if (row_bars(r) > most) most = row_bars(r);
        return most;
    }
    // The bar the screen and the STEP keys show: the one playing (the row with the most bars leads), or the one
    // chosen (FUNC + the buttons under the screen) when stopped.
    // The bar shown: the one chosen with the buttons under the screen, playing or not (the bar playing is marked in
    // the strip above the grid).
    int page() const {
        return page_[track_] < max_pages() ? page_[track_] : max_pages() - 1;
    }
    // The drums' bars of more than 16 steps have pages of 16 (OCTAVE goes from one to the next): the one shown, and the
    // most the bar shown has on any line. The others: one page.
    int bar_subs() const {
        if (track_ != kDrums) return 1;
        const int bar = page() < track_bars() ? page() : 0;
        int most = 1;
        for (int r = 0; r < kRows; r++) {
            const int n = (groove_.stretch(track_, r, bar) + kSteps - 1) / kSteps;
            if (n > most) most = n;
        }
        return most;
    }
    int sub() const { const int n = bar_subs(); return sub_[track_] < n ? sub_[track_] : n - 1; }
    // The columns the grid draws for a row on a bar: its steps on the page shown (at most 16).
    int shown_per_bar(int row, int bar) const {
        const int left = groove_.stretch(track_, row, bar) - (track_ == kDrums ? sub() * kSteps : 0);
        return left < 0 ? 0 : left < kSteps ? left : kSteps;
    }
    int bar_playing() const {
        if (!song_clock_.running()) return -1;
        int lead = 0;
        for (int r = 1; r < kRows; r++)
            if (row_bars(r) > row_bars(lead)) lead = r;
        const int head = groove_.playhead(track_, lead);
        return head >= 0 ? id_bar(head) : -1;
    }
    // How many bars a track can have (4, fewer with more than 16 steps a bar): the pages the buttons under the
    // screen go through, empty ones too (a note put there makes the track that long).
    int max_pages() const {
        const int per_bar = groove_.steps_per_bar(track_, selected_[track_]);
        const int n = kMaxSteps / (per_bar < 1 ? 1 : per_bar);
        return n < 1 ? 1 : n > kBars ? kBars : n;
    }
    // A row's first step on the screen: the bar its playhead is in while it plays; stopped, the page (a shorter row
    // shows its bars over again).
    int row_first(int row) const {
        const int per_bar = groove_.steps_per_bar(track_, row);
        const int first = page() * per_bar;
        return first + per_bar <= kMaxSteps ? step_id(page(), sub(), 0) - page() * kSteps + first : 0;
    }
    // OCTAVE on the drums: the bar's next 16 steps (when it has more), and round again.
    void turn_sub(int by) {
        const int n = bar_subs();
        if (n < 2) { show_text("MESURE DE 16 PAS"); return; }
        sub_[track_] = uint8_t((sub() + by + n) % n);
        show_value("PAS", sub() * kSteps + 1, false);
    }
    void turn_page(int by) {
        const int pages = max_pages();
        page_[track_] = (page() + by + pages) % pages;
        sub_[track_] = 0;
        show_value("MESURE", page_[track_] + 1, false);
    }
    // OK on the base screen: the bar shown, on or off. A bar past the track's end: the track goes as far (each
    // drum, each row), the new bars as the track was heard (a copy), playing at once; the last bar: taken away.
    enum Extend { kRepeat, kEmpty, kCopy };
    // OK on the base screen: a bar not played yet, now played (empty; FUNC + OK: a copy of the bar before); the last
    // one, taken off.
    void toggle_page(bool copy = false) {
        const int shown = page(), bars = track_bars();
        char what[22] = "MESURE 1: ";
        what[7] = char('1' + shown);
        if (shown >= bars) {
            for (int r = 0; r < kRows; r++) {
                if (track_ != kDrums && r != selected_[track_]) continue;   // one length for the others
                const int per_bar = groove_.steps_per_bar(track_, r);
                if (groove_.length(track_, r) < per_bar) continue;          // a short loop (FUNC + STEP): as it is
                if (row_bars(r) <= shown) extend_to(r, shown * per_bar, copy ? kCopy : kEmpty);
            }
            const char *on = copy ? "COPIE" : "VIDE";
            for (int i = 0; on[i]; i++) what[10 + i] = on[i], what[11 + i] = 0;
        } else if (shown > 0 && shown == bars - 1) {
            for (int r = 0; r < kRows; r++) {
                if (track_ != kDrums && r != selected_[track_]) continue;
                const int per_bar = groove_.steps_per_bar(track_, r);
                if (row_bars(r) <= shown) continue;
                if (track_ == kDrums) groove_.set_length(track_, r, shown * per_bar);
                else groove_.set_length(track_, shown * per_bar);
            }
            const char *off = "ENLEVEE";
            for (int i = 0; off[i]; i++) what[10 + i] = off[i], what[11 + i] = 0;
        } else {
            show_text(shown == 0 ? "MESURE 1: TOUJOURS" : "OK: LA DERNIERE");
            return;
        }
        show_text(what);
    }
    // A step put past the track's end (on an empty page): the track as many bars long as that, its notes going on
    // in the new bars as they were heard (the grey ones on the screen).
    // FUNC + UP on the base screen: the bar shown is copied; FUNC + DOWN on another bar of the track
    // (one past the end too): pasted there, all of it (notes, FORCE, every setting on its steps, the
    // steps of each line); FUNC + CLR takes it back.
    void copy_or_paste(bool paste) {
        const int shown = page();
        if (!paste) {
            clip_bar_ = shown, clip_track_ = track_;
            char what[22] = "MESURE 1 COPIEE";
            what[7] = char('1' + shown);
            show_text(what);
            return;
        }
        if (clip_bar_ < 0 || clip_track_ != track_ || clip_bar_ == shown || clip_bar_ >= track_bars()) {
            show_text(clip_bar_ < 0 ? "RIEN A COLLER" : "AUTRE MESURE");
            return;
        }
        if (shown >= track_bars()) toggle_page();     // past the end: a new bar first
        if (page() >= track_bars()) return;
        copy_bar(track_, clip_bar_, shown);
        char what[22] = "MESURE 1 COLLEE";
        what[7] = char('1' + shown);
        show_text(what);
    }
    // FUNC + RIGHT (simon): the bar shown copied on the next one (one past the end: the track a bar longer), which is
    // then shown, so pressing again goes on; FUNC + LEFT: on the one before. Taken back by FUNC + CLR, as a paste.
    void duplicate_bar(int by) {
        const int shown = page(), to = shown + by;
        if (shown >= track_bars()) { show_text("MESURE VIDE"); return; }
        if (to < 0 || to >= max_pages() || to > track_bars()) { show_text(to < 0 ? "PAS AVANT" : "PAS APRES"); return; }
        page_[track_] = to, sub_[track_] = 0;
        if (to >= track_bars()) toggle_page();         // past the end: a new bar first
        if (page() >= track_bars()) { page_[track_] = shown; return; }
        copy_bar(track_, shown, to);
        char what[22] = "MESURE 1 > 2";
        what[7] = char('1' + shown), what[11] = char('1' + to);
        show_text(what);
    }
    // The same in GLOBAL: the block shown on the next (RIGHT) or the one before (LEFT), then that one shown.
    void duplicate_block(int by) {
        const int from = block_view_, to = (from + by + Groove::kBlocks) % Groove::kBlocks;
        if (!groove_.copy_block(from, to)) { show_text("BLOC QUI JOUE"); return; }
        forget_block(to);
        block_select(by);
        char what[22] = "BLOC 1 > 2";
        what[5] = char('1' + from), what[9] = char('1' + to);
        show_text(what);
    }
    // The drums' pages after a bar's first: copied (from < 0: emptied).
    void copy_drum_pages(int r, int from, int to) {
        for (int sb = 1; sb < 4; sb++) {
            groove_.set_count_page(kDrums, r, to, sb, from < 0 ? kSteps : groove_.count_page(kDrums, r, from, sb));
            for (int i = 0; i < kSteps; i++) {
                const int a = from < 0 ? -1 : step_id(from, sb, i), b = step_id(to, sb, i);
                groove_.set_step(kDrums, r, b, a >= 0 && groove_.step(kDrums, r, a));
                for (int p = 0; p < kParamCount; p++) {
                    const int m = a < 0 ? kNoMovement : groove_.movement(kDrums, r, p, a);
                    if (m == kNoMovement) groove_.clear_movement(kDrums, r, p, b);
                    else groove_.record_movement(kDrums, r, p, b, m);
                }
            }
        }
    }
    void copy_bar(int t, int from, int to) {
        for (int r = 0; r < kRows; r++) {
            groove_.set_stretch(t, r, to, groove_.stretch(t, r, from));
            groove_.set_count(t, r, to, groove_.count(t, r, from));
            if (t == kDrums) copy_drum_pages(r, from, to);
            for (int i = 0; i < kSteps; i++) {
                const int a = from * kSteps + i, b = to * kSteps + i;
                if (b >= kMaxSteps || a >= kMaxSteps) continue;
                groove_.set_step(t, r, b, groove_.step(t, r, a));
                copy_pages(t, r, a, b);
                groove_.set_nudge(t, r, b, groove_.nudge(t, r, a));
                for (int p = 0; p < kParamCount; p++) {
                    const int m = groove_.movement(t, r, p, a);
                    if (m == kNoMovement) groove_.clear_movement(t, r, p, b);
                    else groove_.record_movement(t, r, p, b, m);
                }
                if (r != 0) continue;
                for (int w = 0; w < kMixCount; w++) {
                    const int m = groove_.mix_movement(t, w, a);
                    if (m == kNoMovement) groove_.clear_mix_movement(t, w, b);
                    else groove_.record_mix(t, w, b, m);
                }
                synth_copy(t, a, b);
                if (tone_slot(t) < 0) continue;
                for (int k = 0; k < kToneSettings; k++) {
                    const int m = groove_.tone_movement(t, k, a);
                    if (m == kNoMovement) groove_.clear_tone_movement(t, k, b);
                    else groove_.record_tone(t, k, b, m);
                }
            }
        }
    }
    // ---- The step editor (a STEP held, simon): A-D pushed choose a page, then the four knobs work on it.
    //   A NOTE (this step): HAUTEUR DUREE FORCE DECAL, as the note chosen with LEFT/RIGHT (simon, 25 Dec); the voices: HAUTEUR DECAL, DEBUT and FIN in their sound.
    //   B REPETE (this step played again): ROULEMENT, DUREE ROUL, PENTE, ACCELERE; KEY: MATIERE.
    //   C LIGNE (the line chosen, in the bar shown): its steps, its stretch, turned, mirrored.
    //   D MESURE (every line of the bar shown): turned, transposed, mirrored in time, mirrored high and low.
    // The arrows: HAUTEUR (up, down) and DUREE (left, right), VALUE FORCE: this step's; on LIGNE and MESURE, all of it (scope_turn).
    // The voices' page B (simon), this note's own: SPLIT rolls as the drums do; KEY has MATIERE, what a long note takes in the
    // sound; the LOOPER has LECTURE, how its loop is read. (Groove: kOwnA, kOwnB.)
    const char *step_page_name(int page) const {
        static const char *const kPages[4] = {"NOTE", "REPETE", "LIGNE", "MESURE"};
        return page != 1 || (track_ != kVoice2 && track_ != kVoice3) ? kPages[page] : track_ == kVoice2 ? "MATIERE" : "LECTURE";
    }
    const char *own_name_of(int k) const {               // (short: 5 letters before a value of 4, 6 before 3)
        static const char *const kNames[3][4] = {{"ROULE", "DUREE", "PENTE", "ACCEL"}, {"GRAIN", "NUAGE", "FLOU", "ENVERS"}, {"VITES", "ENVERS", "BEGAIE", "ROBOT"}};
        static const char *const kShort[2][4] = {{"GRAIN", "CLOUD", "BLUR", "REV"}, {"SPEED", "REV", "STUT", "ROBOT"}};   // (in English)
        const int which = track_ == kVoice ? 0 : track_ == kVoice2 ? 1 : 2;
        return english() && which > 0 ? kShort[which - 1][k] : kNames[which][k];
    }
    int own_move(int p) const { return groove_.movement(track_, selected_[track_], p, held_at(track_, selected_[track_], p)); }
    // MATIERE and LECTURE start from what the track's knob gives the note.
    int own_now(int p) const {
        const int m = own_move(p);
        if (m != kNoMovement) return m;
        return track_ == kVoice2 ? groove_.param(track_, 0, p == kOwnA ? kFx1 : kFx2)
                                 : p == kOwnA ? Groove::choice_of(groove_.param(track_, 0, kFx2), Groove::kStutterChoices) : groove_.param(track_, 0, kFx1);
    }
    void own_text(char *out, int k) {
        static const char *const kCuts[Groove::kStutterChoices] = {"OFF", "/2", "/4", "/8", "/16", "/32"};
        const int row = selected_[track_];
        const char *says = nullptr;
        if (track_ == kVoice) {
            const int roll = groove_.roll_at(track_, row, step_held_);
            label(out, "", k == 0 ? roll_hits(roll) : k == 1 ? own_steps(own_move(kOwnB)) : k == 2 ? own_slope(own_move(kOwnB)) : roll_rush(roll), k >= 2);
            return;
        }
        if (track_ == kVoice3 && k == 0) {
            const int m = groove_.shown_note(track_, row, kPitch, step_held_, shown_page());
            says = speed_name(m == kNoMovement ? 0 : m);
        }
        else if (track_ == kVoice3 && k == 2) says = kCuts[own_now(kOwnA) % Groove::kStutterChoices];
        else if (const int t = bank_target(kStepBank, k); t >= 0) { target_text(out, t); return; }
        else { label(out, "", own_now(track_ == kVoice2 && k == 0 ? kOwnA : kOwnB), false); return; }
        int i = 0;
        for (; says[i] && i < 9; i++) out[i] = says[i];
        out[i] = 0;
    }
    void own_turn(int k, int delta) {
        const int t = bank_target(kStepBank, k), row = selected_[track_], way = delta > 0 ? 1 : -1;
        if (no_note_held()) return;
        if (stem_here()) { show_text("PISTE: SANS EFFET"); return; }
        if (t >= 0) { target_turn(t, delta); return; }
        const auto within = [](int v, int least, int most) { return v < least ? least : v > most ? most : v; };
        if (track_ == kVoice) {
            const int roll = groove_.roll_at(track_, row, step_held_), hits = roll_hits(roll), rush = roll_rush(roll), m = own_move(kOwnB);
            if (k == 0) groove_.record_movement(track_, row, kOwnA, held_at(track_, row, kOwnA), roll_value(within(hits + way, 1, 8), rush));
            else if (k == 1) groove_.record_movement(track_, row, kOwnB, held_at(track_, row, kOwnB), own_roll(within(own_steps(m) + way, 1, 16), own_slope(m)));
            else if (k == 2) groove_.record_movement(track_, row, kOwnB, held_at(track_, row, kOwnB), own_roll(own_steps(m), within(own_slope(m) + way, -kOwnSlopes, kOwnSlopes)));
            else if (hits < 2) { step_said_until_ = now_ + 1200; show_text("ROULEMENT D'ABORD"); }
            else groove_.record_movement(track_, row, kOwnA, held_at(track_, row, kOwnA), roll_value(hits, within(rush + way, -kRushMax, kRushMax)));
            return;
        }
        if (track_ == kVoice3 && k == 0) { step_jump(12 * way); return; }
        if (track_ == kVoice2 && k == 1 && own_now(kOwnA) == 0) { step_said_until_ = now_ + 1200; show_text("GRAIN D'ABORD"); return; }   // (NUAGE scatters the grains)
        const int p = track_ == kVoice2 && k == 0 ? kOwnA : track_ == kVoice3 && k == 2 ? kOwnA : kOwnB;
        if (track_ == kVoice3 && k == 2) groove_.record_movement(track_, row, p, held_at(track_, row, p), within(own_now(p) + way, 0, Groove::kStutterChoices - 1));
        else groove_.record_movement(track_, row, p, held_at(track_, row, p), within(own_now(p) + delta * accel(kAmountMax), 0, kAmountMax));
    }
    void step_knob(int k, int delta) {
        if (step_page_ < 0) { knob_step_turn(k, delta); return; }   // no page chosen: the knob's own setting on this note
        const int row = selected_[track_], way = delta > 0 ? 1 : -1;
        if (step_page_ == 0 && k == (is_voice(track_) ? 1 : 3)) { nudge_turn(delta); return; }
        if (step_page_ == 0 && k >= 1 && !is_voice(track_)) {   // DUREE, FORCE: as the note chosen's (pick_turn), as MIDI's A NOTES
            if (no_note_held()) return;
            if (k == 1) turn(kLength, delta * accel(64), "DUREE", false);
            else turn(kVelocity, delta, "FORCE", false);
            return;
        }
        if (step_page_ == 1 && is_voice(track_)) { own_turn(k, delta); return; }
        if (step_page_ == 1 && k == 3) { rush_turn(way); return; }
        if (step_page_ <= 1) { target_turn(bank_target(kStepBank, k), delta); return; }
        if (step_page_ == 2) {
            if (k == 0) change_steps(row, way, false);
            else if (k == 1) change_steps(row, way, true);
            else if (k == 2) bar_time(1u << row, way, false);
            else bar_time(1u << row, 0, true);
            return;
        }
        if (k == 0) bar_rows(way, false);              // TRANSPOSE, HAUT/BAS, then DECALE MIROIR where LIGNE has them
        else if (k == 1) bar_rows(0, true);
        else if (k == 2) bar_time(0xFFu, way, false);
        else bar_time(0xFFu, 0, true);
    }
    // STEP held, A-D turned before a page is pushed (simon): what that knob is assigned to, moved by -100 to 100 % of its
    // range on this note, for as long as the note (until the track's next one); the setting itself never changed.
    void knob_step_turn(int k, int delta) {
        const int a = knob_of(track_, k);
        if (a < 0 || step_held_ >= kMaxSteps) {
            char text[22] = "A LIBRE: FUNC+A";
            text[0] = char('A' + k), text[14] = char('A' + k);
            show_text(a < 0 ? text : "PAS ICI");
            return;
        }
        if (clock_target(a) || (a >= 8 && a < 12 && melodic_slot(track_) < 0)) { show_text("PAS ICI"); return; }   // (the voices' ATTAQUE...: one for the track, no step has its own)
        aim_knobs();
        const int synth = a >= 8 && a < 12 ? a - 8 : mod2_target(a) ? a - kModT2 + 12 : a >= kModT && a < kStripT ? a - kModT : -1;
        const int way = synth >= 0 ? (turned_over(track_, synth) ? -1 : 1) : a >= kStripT && strip_over(strip_own(a)) ? -1 : 1;
        groove_.set_knob_mod(track_, k, step_held_, groove_.knob_mod(track_, k, step_held_) + way * delta * (fast_ > 1 ? 5 : 1));
        show_value(target_name(a), way * groove_.knob_mod(track_, k, step_held_), true);
    }
    // Each track's A-D as the engine reads them (what they move, its range and value as set): every frame while
    // some step has an offset.
    void aim_knobs() {
        for (int t = 0; t < kTrackCount; t++)
            for (int k = 0; k < 4; k++) {
                const int a = knob_of(t, k);
                int kind = Groove::kKnobNone, x = 0, row = 0;
                if (a < 0 || a == kEchoTime || clock_target(a)) {
                } else if (a < 8) kind = Groove::kKnobParam, x = effect_param(a % 4, a >= 4);
                else if (a < 12) { if (t != kDrums) kind = Groove::kKnobSynth, x = a - 8; }
                else if (a < 16) kind = Groove::kKnobTone, x = a - 12;
                else if (drum_k(a) >= 0) { if (t == kDrums) kind = Groove::kKnobSynth, x = drum_k(a), row = selected_[kDrums]; }
                else if (mod2_target(a)) kind = Groove::kKnobSynth, x = a - kModT2 + 12;
                else if (a >= kStripT) kind = Groove::kKnobStrip, x = vary_target(a) ? Groove::kGhost + (a - kVaryT) : a == kSwingT ? int(Groove::kKitSwing) : body_target(a) ? Groove::kKitBody + (a - kBodyT) : strip_own(a);   // (the drums: the kit's)
                else if (a >= kModT) kind = Groove::kKnobSynth, x = a - kModT;
                else if (a >= kSynthT) { if (t == kDrums) kind = Groove::kKnobSynth, x = a - kSynthT, row = selected_[kDrums]; }
                else if (a >= 20) kind = Groove::kKnobParam, x = kStepParams[a - 20];
                else kind = Groove::kKnobMix, x = a - 16;
                groove_.aim_knob(t, k, kind, x, row);
            }
    }
    // ACCELERE (simon): the roll's hits closer and closer (right) or further and further apart (left), in the same time.
    int rush_now() const { return roll_rush(value_now(selected_[track_], kRoll)); }
    void rush_turn(int way) {
        const int row = selected_[track_], was = value_now(row, kRoll), hits = hits_of(was);
        step_turned_ = true;
        if (hits < 2) { show_text("ROULEMENT D'ABORD"); return; }
        const int r = roll_rush(was) + way, rush = r < -kRushMax ? -kRushMax : r > kRushMax ? kRushMax : r;
        groove_.record_movement(track_, row, kRoll, step_held_, roll_value(hits, rush));
        show_value("ACCELERE", rush, true);
    }
    // DECALE: the note of the line chosen (each note of a chord its own), half a step before to half a step after.
    void nudge_turn(int delta) {
        const int row = selected_[track_];
        if (step_held_ >= kMaxSteps) { show_text("PAS DE DECALE ICI"); return; }
        groove_.set_nudge(track_, row, step_held_, groove_.nudge(track_, row, step_held_) + delta * accel(Groove::kNudgeMax));
    }
    // An arrow, a STEP held: FORCE by 10 (up, down), DUREE by a step (left, right).
    void step_arrow(int key) {
        step_turned_ = true;
        exact_turn_ = true;
        const bool note = key == ENAGA_KEY_UP || key == ENAGA_KEY_DOWN;
        if (scope()) {                                   // the page LIGNE or MESURE open: every note there
            exact_turn_ = false;
            scope_turn(note ? kPitch : kLength, key == ENAGA_KEY_UP || key == ENAGA_KEY_RIGHT ? 1 : -1);
            return;
        }
        if (note && no_note_held()) { exact_turn_ = false; return; }
        if (note) {                                      // the note itself, a semitone, as with a pad held (simon: always the notes)
            turn(kPitch, key == ENAGA_KEY_UP ? 1 : -1, "HAUTEUR", true);
        } else {
            turn(kLength, key == ENAGA_KEY_RIGHT ? 1 : -1, "DUREE", false);
        }
        exact_turn_ = false;
        say_step(note ? kPitch : kLength);
    }
    // A STEP held + OCTAVE (SPLIT, the LOOPER): its note an octave up or down (simon: a gesture learnt works everywhere);
    // past its range (2 octaves each way), it stays.
    void step_octave(int by) {
        if (scope()) { scope_turn(kPitch, 12 * by); return; }
        step_jump(12 * by);
    }
    void step_jump(int semitones) {
        if (no_note_held()) return;
        const int row = selected_[track_], m = groove_.shown_note(track_, row, kPitch, step_held_, shown_page()), v = (m == kNoMovement ? 0 : m) + semitones;
        if (v == pitch_kept(v)) groove_.record_shown(track_, row, kPitch, step_held_, shown_page(), v == 0 ? kNoMovement : v), follow_note(row, step_held_, v);
        say_step(kPitch);
    }
    // A note's own pitch within what its step keeps (the bass, KEY: its octave page counted, 2 octaves in all each way).
    int pitch_kept(int v) const {
        const int page = groove_.by_pages(track_) && !groove_.paged(track_) ? 12 * shown_page() : 0;
        const int low = kParamMin[kPitch] - page, high = kParamMax[kPitch] - page;
        return v < low ? low : v > high ? high : v;
    }
    // Its pitch turned past an octave, on the bass or KEY: the note is another page's now, the screen goes there with it. Its pitch there.
    int follow_note(int row, int step, int v) {
        if (!groove_.by_pages(track_) || groove_.paged(track_) || !groove_.step(track_, row, step)) return v;
        const int to = main_page(groove_.shown_pages(track_, row, step)), from = shown_page();
        if (to == from) return v;
        if (simple() && step_held_ >= 0) held_page_ = to;   // (every octave on the one screen: the pads' stays)
        else groove_.set_octave(track_, to);
        if (picked_ == step && picked_row_ == row) picked_page_ = to;
        return v + 12 * (from - to);
    }
    bool note_held() const { return groove_.shown_on(track_, selected_[track_], step_held_, shown_page()); }   // (on the octave page shown)
    // The STEP held has no note on the chosen line: said, and nothing done.
    bool no_note_held() {
        step_turned_ = true;                             // (let go: the step stays as it is)
        if (note_held()) return false;
        step_said_until_ = now_ + 1200;
        show_text("PAS DE NOTE ICI");
        return true;
    }
    // The held STEP's own setting just changed (HAUTEUR, DUREE, FORCE), a moment in the title.
    void say_step(int p) {
        const int row = selected_[track_];
        int v = groove_.step_value(track_, row, p, step_held_, shown_page());
        if (p == kPitch) v = groove_.shown_note(track_, row, kPitch, step_held_, shown_page()), v = v == kNoMovement ? 0 : v;
        if (p == kLength) {                              // ("DUREE 3/4", "DUREE 64")
            char value[12];
            note_length_text(value, v, true);
            say_arrow("DUREE", v, false);
            int n = 0;
            while (arrow_text_[n] && !(arrow_text_[n] >= '0' && arrow_text_[n] <= '9')) n++;
            const int room = 9 - text_length(value);
            if (n > room) n = room;
            for (int i = 0; n < 9; i++) { arrow_text_[n++] = value[i]; if (!value[i]) break; }
            arrow_text_[n < 9 ? n : 9] = 0;
            return;
        }
        say_arrow(p == kPitch ? "NOTE" : p == kLength ? "DUREE" : "FORCE", v, p == kPitch);
    }
    void say_arrow(const char *name, int v, bool sign) {
        label(arrow_text_, name, v, sign);
        if (text_length(arrow_text_) > 9)                // (9 letters: else the space left out)
            for (int i = 0; arrow_text_[i]; i++)
                if (arrow_text_[i] == ' ') { for (int j = i; arrow_text_[j]; j++) arrow_text_[j] = arrow_text_[j + 1]; break; }
        while (text_length(arrow_text_) > 9) {           // (a long English name: shortened before its number)
            int d = 0;
            while (arrow_text_[d] && !(arrow_text_[d] >= '0' && arrow_text_[d] <= '9')) d++;
            if (d < 2) break;
            for (int j = d - 1; arrow_text_[j]; j++) arrow_text_[j] = arrow_text_[j + 1];
        }
        arrow_at_ = now_ ? now_ : 1;
        if (mode_ == kTrack) show_until_ = now_;         // (F8: said at the top, not a second time below)
    }
    void arrow_say(const char *text) {               // said a moment where the track's name is (a STEP held)
        int n = 0;
        for (text = tr(text); text[n] && n < 9; n++) arrow_text_[n] = text[n];
        arrow_text_[n] = 0;
        arrow_at_ = now_ ? now_ : 1;
    }
    // A step's octave pages with it (from < 0: none), once its note is set.
    void copy_pages(int t, int r, int from, int to) {
        for (int l = 0; l < kPageLanes; l++) groove_.put_page_movement(t, r, l, to, from < 0 ? kNoMovement : groove_.page_movement(t, r, l, from));
    }
    // ---- LIGNE, MESURE (the step editor's pages C, D): the arrows, OCTAVE, VALUE and CLR as on the step held, on every note of
    // the line, or of the bar shown (simon: what you do on one thing works on all of it). As those pages' own tools: the 16
    // steps shown, the notes of the other octave pages (drawn as lines) with them.
    int scope() const { return step_held_ >= 0 && mode_ == kPlaying && step_page_ >= 2 ? step_page_ : 0; }   // 2 LIGNE, 3 MESURE
    // act(row, step, octave page) for each note there; how many.
    template <class Act> int scope_notes(int what, int chosen, Act act) const {
        const int bar = page(), sb = sub(), first = step_id(bar, sb, 0);
        if (bar >= track_bars()) return 0;
        int found = 0;
        for (int r = 0; r < kRows; r++) {
            if (what == 2 && r != chosen) continue;
            const int c = groove_.count_page(track_, r, bar, sb), w = shown_per_bar(r, bar);
            for (int st = first; st < first + (c < w ? c : w) && st < kStepIds; st++)
                for (uint32_t pages = groove_.shown_pages(track_, r, st), q = 0; pages >> q; q++)
                    if (pages >> q & 1u) act(r, st, int(q) - kPageMax), found++;
        }
        return found;
    }
    // (the bass, KEY: its pitch whole, its octave in it, whatever page that is)
    int own_page(int q, int p) const { return p == kPitch && groove_.by_pages(track_) && !groove_.paged(track_) ? int(kAnyPage) : q; }
    int note_own(int r, int st, int q, int p) const {      // a note's own pitch, length or force
        q = own_page(q, p);
        const int m = groove_.shown_note(track_, r, p, st, q);
        if (p == kPitch) return m == kNoMovement || is_octave_mark_v28(m) ? 0 : m;
        return p == kLength || m != kNoMovement ? groove_.step_value(track_, r, p, st, q) : groove_.param(track_, r, p);
    }
    void scope_no(const char *why) { step_said_until_ = now_ + 1200; show_text(why); }
    // HAUTEUR: all of them, or none (a chord keeps its shape). DUREE, FORCE: each stops at its end, and comes back as it
    // was if the hand turns back (scope_was_, for as long as the STEP is held).
    void scope_turn(int p, int by) {
        step_turned_ = true;
        const int what = scope(), chosen = selected_[track_], k = groove_.kind(track_);
        const bool steps = p == kLength && steps_long(k);   // (DUREE: worked in quarters of a step)
        const int unit = steps ? 4 : 1;
        const int lowest = p == kPitch ? kParamMin[p] : p == kLength ? 1 : param_floor(p), most = steps ? kNoteQuarters : p == kLength ? length_most(k) : param_ceiling(p);
        const auto plain = [&](int v) { return steps ? note_quarters(k, v) : v; };
        const auto moved = [&](int v, int to) {        // (as kept, moved by so much)
            const int w = plain(v) + to, in = w < lowest ? lowest : w > most ? most : w;
            return steps ? note_code(k, in) : in;
        };
        const auto was = [&](int r, int st, int q) -> int8_t & { return scope_was_[r][st % kSteps][own_page(q, p) == q ? q + kPageMax : 0]; };
        bool same = scope_step_ == step_held_ && scope_what_ == what && scope_p_ == p;
        if (same) scope_notes(what, chosen, [&](int r, int st, int q) { same = same && note_own(r, st, q, p) == moved(was(r, st, q), scope_by_); });
        if (!same) scope_by_ = 0, scope_step_ = step_held_, scope_what_ = what, scope_p_ = p;
        int low = 1000, high = -1000;
        const int found = scope_notes(what, chosen, [&](int r, int st, int q) {
            if (!same) was(r, st, q) = int8_t(note_own(r, st, q, p));
            const int v = plain(was(r, st, q));
            low = v < low ? v : low, high = v > high ? v : high;
        });
        if (!found) { scope_no("PAS DE NOTE ICI"); return; }
        int to = scope_by_ + by * unit;
        if (scope_by_ % unit) to -= to % unit;         // (stopped between two steps: back on a whole one)
        if (p == kPitch) {
            if (high + to > most) { scope_no("TROP HAUT"); return; }
            if (low + to < lowest) { scope_no("TROP BAS"); return; }
        } else {                                       // (past the last one that still moves: no further)
            to = to > most - low ? most - low : to < lowest - high ? lowest - high : to;
        }
        scope_by_ = to;
        if (p == kLength) length_set();
        scope_notes(what, chosen, [&](int r, int st, int q) {
            const int v = moved(was(r, st, q), to);
            groove_.record_shown(track_, r, p, st, own_page(q, p), p == kPitch && v == 0 ? kNoMovement : v);
        });
        say_arrow(p == kPitch ? "NOTES" : p == kLength ? "DUREE" : "FORCE", (to < 0 ? to - unit + 1 : to + unit - 1) / unit, true);
    }
    // OCTAVE, the tracks with octave pages: every note there to the next octave page, the screen after them; all, or none.
    void scope_octave(int by) {
        const int what = scope(), chosen = selected_[track_];
        bool fits = true, far = false;
        const int found = scope_notes(what, chosen, [&](int r, int st, int q) { fits = fits && groove_.can_shift(track_, r, st, by) && q + by >= -kPageMax && q + by <= kPageMax, far = far || st >= kMaxSteps; });
        if (!found) { scope_no("PAS DE NOTE ICI"); return; }
        if (!fits || far) { scope_no(far ? "PAS ICI" : by > 0 ? "TROP HAUT" : "TROP BAS"); return; }
        for (int from = by > 0 ? kPageMax : -kPageMax; from >= -kPageMax && from <= kPageMax; from -= by)   // (the furthest first: its place is free)
            scope_notes(what, chosen, [&](int r, int st, int q) { if (q == from) groove_.move_shown(track_, r, st, q, by); });
        const int to = shown_page() + by;
        if (to >= -kPageMax && to <= kPageMax) groove_.set_octave(track_, to);
        arrow_say(by > 0 ? "NOTES +12" : "NOTES -12");
    }
    // CLR (asked first): the settings of every step there, the notes stay. The whole bar: the track's own on those steps too.
    void clear_scope(int what, int chosen) {
        const int bar = page(), first = step_id(bar, sub(), 0);
        for (int p : {int(kPitch), int(kLength), int(kVelocity)})
            scope_notes(what, chosen, [&](int r, int st, int q) { groove_.record_shown(track_, r, p, st, q, kNoMovement); });
        for (int st = first; st < first + kSteps && st < kStepIds; st++) {
            for (int r = 0; r < kRows; r++) {
                if (what == 2 && r != chosen) continue;
                for (int p = 0; p < kParamCount; p++)
                    if (!note_param(p) && (what == 3 || move_row(track_, 1, p) == 1)) groove_.clear_movement(track_, r, p, st);   // (what the lines share stays)
                if (st < kMaxSteps) groove_.set_nudge(track_, r, st, 0);
            }
            if (what == 2 || st >= kMaxSteps) continue;
            for (int k = 0; k < 4; k++) groove_.set_knob_mod(track_, k, st, 0);
            for (int w = 0; w < kMixCount; w++) groove_.clear_mix_movement(track_, w, st);
            for (int k = 0; k < kToneSettings; k++) groove_.clear_tone_movement(track_, k, st);
            synth_copy(track_, -1, st);
        }
    }
    // The bar shown, the lines in `rows` (a bit each): their steps turned by `by` (later: right), or mirrored (the last
    // first), each line within its own steps; what leaves at one end comes back at the other. Every setting on the steps
    // goes with them; the whole bar (every line): the track's own too (its mix, synthesis, PISTE), with the chosen line's
    // count. The STEP keys stay where they are.
    void bar_time(uint32_t rows, int by, bool mirror) {
        const int bar = page();
        if (bar >= track_bars()) { show_text("MESURE PAS JOUEE"); return; }
        const int t = track_, sb = sub(), first = step_id(bar, sb, 0);
        const bool whole = rows == 0xFFu;
        int buf[kSteps];
        auto move = [&](int n) {
            int was[kSteps];
            for (int i = 0; i < n; i++) was[i] = buf[i];
            const int s = ((by % n) + n) % n;
            for (int i = 0; i < n; i++) buf[mirror ? n - 1 - i : (i + s) % n] = was[i];
        };
        auto redo = [&](int n, auto get, auto put) {   // a table of the bar's n steps: read, moved, written back
            if (n < 2) return;
            for (int i = 0; i < n; i++) buf[i] = get(first + i);
            move(n);
            for (int i = 0; i < n; i++) put(first + i, buf[i]);
        };
        int count[kRows];
        bool on[kRows][kSteps];
        for (int r = 0; r < kRows; r++) {
            const int c = groove_.count_page(t, r, bar, sb), w = shown_per_bar(r, bar);
            int n = c < w ? c : w;
            if (first + n > kStepIds) n = kStepIds - first;
            count[r] = (rows >> r) & 1 && n >= 2 ? n : 0;
            for (int i = 0; i < count[r]; i++) buf[i] = groove_.step(t, r, first + i);
            if (count[r]) move(count[r]);
            for (int i = 0; i < count[r]; i++) on[r][i] = buf[i] != 0;
        }
        static int8_t pages[kRows][kPageLanes][kSteps];   // (their octave pages: read before the notes go, written after)
        if (groove_.paged(t))
            for (int r = 0; r < kRows; r++) for (int l = 0; l < kPageLanes; l++) for (int i = 0; i < count[r]; i++) pages[r][l][i] = int8_t(groove_.page_movement(t, r, l, first + i));
        // The notes: all off, then the moved ones on (a bass step holds one note: one put on takes the others off).
        for (int r = 0; r < kRows; r++) for (int i = 0; i < count[r]; i++) groove_.set_step(t, r, first + i, false);
        for (int r = 0; r < kRows; r++) for (int i = 0; i < count[r]; i++) if (on[r][i]) groove_.set_step(t, r, first + i, true);
        const int chosen = selected_[t];
        for (int r = 0; r < kRows; r++) {
            for (int p = 0; p < kParamCount; p++) {
                // A line's own setting goes with it; one the lines share (kept on line 0): only with the whole bar.
                const bool own = move_row(t, 1, p) == 1;
                const int n = own ? count[r] : whole && r == 0 ? count[chosen] : 0, at = own ? r : 0;
                redo(n, [&](int st) { return groove_.movement(t, at, p, st); },
                     [&](int st, int m) { if (m == kNoMovement) groove_.clear_movement(t, at, p, st); else groove_.record_movement(t, at, p, st, m); });
            }
            for (int l = 0; l < kPageLanes && groove_.paged(t); l++)
                redo(count[r], [&](int st) { return int(pages[r][l][st - first]); }, [&](int st, int m) { groove_.put_page_movement(t, r, l, st, m); });
            redo(first + count[r] <= kMaxSteps ? count[r] : 0, [&](int st) { return groove_.nudge(t, r, st); },
                 [&](int st, int v) { groove_.set_nudge(t, r, st, v); });
            if (t != kDrums || first + count[r] > kMaxSteps) continue;
            for (int k = 0; k < Groove::kDrumSynth; k++)   // a drum's own synthesis
                redo(count[r], [&](int st) { return groove_.synth_movement(t, r, k, st); },
                     [&](int st, int m) { if (m == kNoMovement) groove_.clear_synth_movement(t, r, k, st); else groove_.record_synth(t, r, k, st, m); });
        }
        const int n = count[chosen];
        if (!whole || first + n > kMaxSteps) return;   // (the track's own: none past the bar's first 16)
        for (int w = 0; w < kMixCount; w++)
            redo(n, [&](int st) { return groove_.mix_movement(t, w, st); },
                 [&](int st, int m) { if (m == kNoMovement) groove_.clear_mix_movement(t, w, st); else groove_.record_mix(t, w, st, m); });
        if (melodic_slot(t) >= 0)
            for (int k = 0; k < Groove::kMelodicSynth; k++)
                redo(n, [&](int st) { return groove_.synth_movement(t, 0, k, st); },
                     [&](int st, int m) { if (m == kNoMovement) groove_.clear_synth_movement(t, 0, k, st); else groove_.record_synth(t, 0, k, st, m); });
        for (int k = 0; k < Groove::strip_count(t); k++)
            redo(n, [&](int st) { return groove_.strip_movement(t, k, st); },
                 [&](int st, int m) { if (m == kNoMovement) groove_.clear_strip_movement(t, k, st); else groove_.record_strip(t, k, st, m); });
        if (tone_slot(t) >= 0)
            for (int k = 0; k < kToneSettings; k++)
                redo(n, [&](int st) { return groove_.tone_movement(t, k, st); },
                     [&](int st, int m) { if (m == kNoMovement) groove_.clear_tone_movement(t, k, st); else groove_.record_tone(t, k, st, m); });
    }
    // The bar shown, its lines moved (the notes and their own settings with them; what the lines share stays):
    // TRANSPOSER (way: up or down a line) or MIROIR high and low (flip). On the bass, the pad and the piano the lines
    // are the GAMME's notes: up from the top one, the scale's next note above, an octave up (its HAUTEUR + 12); the
    // mirror turns the notes' own HAUTEUR round too. The drums and the voices: the lines go round.
    void bar_rows(int way, bool flip) {
        const int bar = page();
        if (bar >= track_bars()) { show_text("MESURE PAS JOUEE"); return; }
        const int t = track_, first = step_id(bar, sub(), 0);
        const bool melodic = melodic_slot(t) >= 0, paged = groove_.paged(t);
        const int n = first + kSteps <= kStepIds ? kSteps : kStepIds - first;
        const bool table = first + n <= kMaxSteps;   // (DECALE and the drums' synthesis: the bar's first 16 only)
        static bool on[2][kRows][kSteps];
        static int16_t mv[2][kRows][kParamCount + 1 + Groove::kDrumSynth][kSteps];   // movements, DECALE, a drum's synthesis
        constexpr int kNudgeAt = kParamCount, kSynthAt = kParamCount + 1, kLanes = kParamCount + 1 + Groove::kDrumSynth;
        auto lane_used = [&](int l) {
            if (paged && l < kParamCount && note_param(l)) return false;   // (the octave pages' notes: apart, below)
            if (l < kParamCount) return move_row(t, 1, l) == 1;   // (what the lines share stays)
            return table && (l == kNudgeAt || t == kDrums);
        };
        for (int r = 0; r < kRows; r++)
            for (int i = 0; i < n; i++) {
                on[0][r][i] = groove_.step(t, r, first + i), on[1][r][i] = false;
                for (int l = 0; l < kLanes; l++) {
                    int v = kNoMovement;
                    if (lane_used(l))
                        v = l < kParamCount ? groove_.movement(t, r, l, first + i) : l == kNudgeAt ? groove_.nudge(t, r, first + i)
                          : groove_.synth_movement(t, r, l - kSynthAt, first + i);
                    mv[0][r][l][i] = int16_t(v);
                    mv[1][r][l][i] = int16_t(l == kNudgeAt ? 0 : kNoMovement);
                }
            }
        int scale[kRows];
        for (int r = 0; r < kRows; r++) scale[r] = groove_.degree(t, r);
        constexpr int kNote[3] = {kPitch, kLength, kVelocity};
        struct Note { bool on; int8_t own[3]; };
        static Note notes[2][kRows][kNotePages][kSteps];   // the pad's and the piano's: each octave page's
        if (paged)
            for (int r = 0; r < kRows; r++) for (int q = 0; q < kNotePages; q++) for (int i = 0; i < n; i++) {
                Note &note = notes[0][r][q][i];
                notes[1][r][q][i].on = false;
                note.on = groove_.shown_on(t, r, first + i, q - kPageMax);
                for (int k = 0; k < 3 && note.on; k++) note.own[k] = int8_t(groove_.shown_note(t, r, kNote[k], first + i, q - kPageMax));
            }
        auto put_note = [&](int r, int d, int q, int i, int octave) {   // a note to line d; an octave further: the next page
            Note note = notes[0][r][q][i];
            if (!note.on) return;
            const int own = note.own[0] == kNoMovement ? 0 : note.own[0];
            int to = flip ? kNotePages - 1 - q : q + octave / 12, pitch = flip ? -own : own;
            if (to < 0 || to >= kNotePages || notes[1][d][to][i].on) {   // (no page there, or taken: its own page, its HAUTEUR an octave off)
                if (!notes[1][d][q][i].on) to = q, pitch += octave;
                else if (to < 0 || to >= kNotePages) to = q;
            }
            note.own[0] = int8_t(pitch == 0 ? kNoMovement : pitch < kParamMin[kPitch] ? kParamMin[kPitch] : pitch > kParamMax[kPitch] ? kParamMax[kPitch] : pitch);
            notes[1][d][to][i] = note;
        };
        for (int pass = 0; pass < 2; pass++)            // the empty steps' settings first, then the notes (they win)
            for (int r = 0; r < kRows; r++) {
                int d = r, octave = 0;                   // where this line goes, and its HAUTEUR change
                if (flip) d = kRows - 1 - r;
                else if (!melodic) d = (r + way + kRows) % kRows;
                else if (way > 0) {
                    if (r < kRows - 1) d = r + 1;
                    else { d = 0; while (d < kRows - 1 && scale[d] + 12 <= scale[kRows - 1]) d++; octave = 12; }
                } else {
                    if (r > 0) d = r - 1;
                    else { d = kRows - 1; while (d > 0 && scale[d] >= 12) d--; octave = -12; }
                }
                if (paged && pass == 1)
                    for (int q = 0; q < kNotePages; q++) for (int i = 0; i < n; i++) put_note(r, d, way > 0 ? kNotePages - 1 - q : q, i, octave);
                for (int i = 0; i < n; i++) {
                    if (on[0][r][i] != (pass == 1)) continue;
                    if (pass == 1) on[1][d][i] = true;
                    for (int l = 0; l < kLanes; l++) {
                        int v = mv[0][r][l][i];
                        if (l == kPitch && melodic && flip) v = v == kNoMovement ? v : -v;
                        else if (l == kPitch && octave) { v = (v == kNoMovement ? 0 : v) + octave; v = v < kParamMin[kPitch] ? kParamMin[kPitch] : v > kParamMax[kPitch] ? kParamMax[kPitch] : v; }
                        mv[1][d][l][i] = int16_t(v);
                    }
                }
            }
        for (int r = 0; r < kRows; r++) for (int i = 0; i < n; i++) groove_.set_step(t, r, first + i, false);
        for (int r = 0; r < kRows; r++) for (int i = 0; i < n; i++) if (on[1][r][i] && !paged) groove_.set_step(t, r, first + i, true);
        if (paged)
            for (int r = 0; r < kRows; r++) for (int q = 0; q < kNotePages; q++) for (int i = 0; i < n; i++) {
                const Note &note = notes[1][r][q][i];
                if (note.on) groove_.set_shown(t, r, first + i, q - kPageMax, true);
                for (int k = 0; k < 3; k++) groove_.record_shown(t, r, kNote[k], first + i, q - kPageMax, note.on ? int(note.own[k]) : kNoMovement);
            }
        for (int r = 0; r < kRows; r++)
            for (int l = 0; l < kLanes; l++) {
                if (!lane_used(l)) continue;
                for (int i = 0; i < n; i++) {
                    const int v = mv[1][r][l][i], st = first + i;
                    if (l == kNudgeAt) groove_.set_nudge(t, r, st, v);
                    else if (l >= kSynthAt) {
                        if (v == kNoMovement) groove_.clear_synth_movement(t, r, l - kSynthAt, st);
                        else groove_.record_synth(t, r, l - kSynthAt, st, v);
                    } else if (v == kNoMovement) groove_.clear_movement(t, r, l, st);
                    else groove_.record_movement(t, r, l, st, v);
                }
            }
    }
    // A note's own length in bars (the drums and SPLIT: a sound, never a matter of bars).
    float note_bars(int r, int st, int q) const {
        const int k = groove_.kind(track_);
        if (!steps_long(k) || st < 0 || st >= kMaxSteps) return 0.0f;
        return float(note_quarters(k, groove_.step_value(track_, r, kLength, st, q))) / float(4 * groove_.stretch(track_, r, id_bar(st)));
    }
    int longest_bars() const {                         // the bars the track's longest note asks for, 4 at most
        float most = 0.0f;
        for (int r = 0; r < kRows; r++)
            for (int st = 0; st < groove_.length(track_, r) && st < kMaxSteps; st++)
                for (uint32_t pages = groove_.shown_pages(track_, r, st), q = 0; pages >> q; q++)
                    if (pages >> q & 1u) { const float b = note_bars(r, st, int(q) - kPageMax); most = b > most ? b : most; }
        return most > 2.0f ? kBars : most > 1.0f ? 2 : 1;
    }
    // A DUREE just set, the hand off: a note longer than the track goes round would begin again before its end, so the track takes
    // the bars it needs, the others' notes repeated in them (nothing else heard changes).
    void grow_for_length() {
        if (!length_turned_) return;
        length_turned_ = false;
        if (simple()) return;                          // (its 16 steps, never more)
        const int shown_track = track_;
        track_ = length_track_;
        const int per_bar = groove_.steps_per_bar(track_, 0), bars = longest_bars();
        if (bars > track_bars() && bars * per_bar <= kMaxSteps) extend_to(0, bars * per_bar - 1), show_value("MESURES", bars, false);
        track_ = shown_track;
    }
    void length_set() { length_turned_ = true, length_track_ = track_, length_at_ = now_; }
    bool length_turned_ = false;
    int length_track_ = 0;
    uint32_t length_at_ = 0;
    void extend_to(int row, int touched, int how = kRepeat) {
        const int per_bar = groove_.steps_per_bar(track_, row), was = groove_.length(track_, row);
        const int length = (touched / per_bar + 1) * per_bar;
        if (length > kMaxSteps || was < 1) return;
        for (int r = 0; r < kRows; r++)            // (version 22: every line, the bars are the track's)
            for (int st = was; st < length; st++) groove_.set_step(track_, r, st, false);
        const int had = (was + kSteps - 1) / kSteps;
        for (int b = had; b < length / kSteps; b++)   // each new bar's steps and stretch: as the bar copied
            for (int r = 0; r < kRows; r++) {
                const int from = how == kEmpty ? -1 : how == kCopy ? b - 1 : b % had;
                groove_.set_stretch(track_, r, b, from < 0 ? kSteps : groove_.stretch(track_, r, from));
                groove_.set_count(track_, r, b, from < 0 ? kSteps : groove_.count(track_, r, from));
                if (track_ == kDrums) copy_drum_pages(r, from, b);
            }
        // The notes, and every setting's movements on them (and the track's VOLUME, PAN, EQ and SON below on
        // those steps): as the bar copied, the automations too; an empty bar, none.
        for (int r = 0; r < kRows; r++) {
            for (int st = was; st < length; st++) {
                const int from = how == kEmpty ? -1 : how == kCopy && st >= per_bar ? st - per_bar : st % was;
                if (from >= 0 && groove_.step(track_, r, from)) groove_.set_step(track_, r, st, true);
                copy_pages(track_, r, from, st);
                for (int p = 0; p < kParamCount; p++) {
                    const int m = from < 0 ? kNoMovement : groove_.movement(track_, r, p, from);
                    if (m == kNoMovement) groove_.clear_movement(track_, r, p, st);
                    else groove_.record_movement(track_, r, p, st, m);
                }
                // (a note longer than what is repeated, simon's 4 bars: once, it goes on where its copy would cut it)
                for (uint32_t pages = from >= 0 ? groove_.shown_pages(track_, r, st) : 0, q = 0; pages >> q; q++) {
                    if (!(pages >> q & 1u) || note_bars(r, from, int(q) - kPageMax) * float(kSteps) <= float(was)) continue;
                    for (int p : {int(kPitch), int(kLength), int(kVelocity)}) groove_.record_shown(track_, r, p, st, int(q) - kPageMax, kNoMovement);
                    groove_.set_shown(track_, r, st, int(q) - kPageMax, false);
                }
                if (r != 0) continue;
                for (int w = 0; w < kMixCount; w++) {
                    const int m = from < 0 ? kNoMovement : groove_.mix_movement(track_, w, from);
                    if (m == kNoMovement) groove_.clear_mix_movement(track_, w, st);
                    else groove_.record_mix(track_, w, st, m);
                }
                synth_copy(track_, from, st);
                if (tone_slot(track_) < 0) continue;
                for (int k = 0; k < kToneSettings; k++) {
                    const int m = from < 0 ? kNoMovement : groove_.tone_movement(track_, k, from);
                    if (m == kNoMovement) groove_.clear_tone_movement(track_, k, st);
                    else groove_.record_tone(track_, k, st, m);
                }
            }
        }
        if (track_ == kDrums) groove_.set_length(track_, row, length);
        else groove_.set_length(track_, length);
    }
    // A step put on or taken off: the track (on the drums, that drum) is as many bars long as its last bar with a
    // note; one bar (or the steps chosen with FUNC + STEP, if fewer) with none past the first.
    void fit_bars(int row, int touched) {
        const int per_bar = groove_.steps_per_bar(track_, row);
        const int was = groove_.length(track_, row);
        const int upto = touched + 1 > was ? touched + 1 : was;
        int last = -1;
        for (int r = 0; r < kRows; r++) {
            for (int st = 0; st < upto && st < kMaxSteps; st++)
                if (groove_.step(track_, r, st) && st > last) last = st;
        }
        int bars = last < 0 ? 1 : last / per_bar + 1;
        if (const int need = last < 0 || bars * per_bar >= was ? 1 : longest_bars(); need > bars) bars = need * per_bar > was ? was / per_bar : need;   // (a long note keeps its bars)
        const int length = bars > 1 ? bars * per_bar : was < per_bar ? was : per_bar;
        if (length == was) return;
        if (length < was && touched < was - per_bar) return;   // shorter only when its last bar empties (OK: an empty bar stays)
        if (track_ == kDrums) groove_.set_length(track_, row, length);
        else groove_.set_length(track_, length);
        show_value("MESURES", (length + per_bar - 1) / per_bar, false);
    }
    // LEFT / RIGHT: the chosen line's steps in the bar shown (1-16: a shorter loop, again from the bar's start);
    // with FUNC, how many a bar holds (16 down to 1: 12, triplets). Each line and bar its own. CLR held: 16 again.
    void change_steps(int row, int by, bool stretch) {
        if (page() >= track_bars()) { show_text("MESURE PAS JOUEE"); return; }
        const int b = page();
        if (stretch) {                             // (the drums: up to 64, pages of 16; the others 32)
            groove_.set_stretch(track_, row, b, groove_.stretch(track_, row, b) + by);
            const int s = groove_.stretch(track_, row, b);
            if (track_ == kDrums && sub() >= bar_subs()) sub_[track_] = 0;
            show_value("ETIRE", s, false);
        } else {
            const int sb = sub();
            groove_.set_count_page(track_, row, b, sb, groove_.count_page(track_, row, b, sb) + by);
            show_value("PAS", groove_.count_page(track_, row, b, sb), false);
        }
    }

    // FUNC + C / D: the track's own effects. Voices 1-2: GRAIN and NUAGE; voice 3: ENVERS and ROBOT.
    void fx(int p, int delta) {
        turn(p, delta, kFxNames[groove_.kind(track_)][p == kFx1 ? 0 : 1], false);
    }

    // A note sounding a moment to hear it (put on a step stopped, an instrument chosen, a sound recorded), ended.
    void end_preview() {
        groove_.release(preview_.track, preview_.row);   // (the LOOPER: not the one its steps have started meanwhile)
        preview_.active = false;
    }
    void audition(int track, int row) {
        if (preview_.active) end_preview();
        groove_.hit(track, row, 64);   // (softer: a fresh recording is as loud as it can be)
        preview_ = {true, track, row, now_ + kPreviewMs * 3};
    }
    __attribute__((noinline)) void show_text(const char *text) {   // (not inlined: GCC -O3 sees past short literals)
        int i = 0;
        for (; text[i] && i < 21; i++) shown_[i] = text[i];
        shown_[i] = 0;
        show_until_ = now_ + kShowMs, free_until_ = 0;
    }
    void say_octave() {                                // GLOBAL, the song: whose octave, and which
        char text[22] = "TRK ";
        int i = 0;
        while (i < kTrackCount - 1 && kTrackOrder[i] != track_) i++;
        int n = 4;
        text[n++] = char('1' + i), text[n++] = ' ';
        add_text(text, n, tr("OCTAVE")), text[n] = 0;
        show_value(text, groove_.octave(track_), true);
    }
    void show_value(const char *name, int v, bool sign) {
        if (same_text(name, kTensionName)) v = Groove::tension_notch(v), sign = true;
        int room = 21 - 2;                               // the line's 21 letters, less the space and the number (its name whole)
        for (int left = v < 0 ? -v : v; left >= 10; left /= 10) room--;
        if (v < 0 || (sign && v > 0)) room--;
        label(shown_, name, v, sign, room);
        show_until_ = now_ + kShowMs, free_until_ = 0;
    }

    // A pad hit while recording: onto the nearest step. If that step is still to come, the sequencer leaves it
    // out this time round, since the pad has just played it.
    uint32_t song_at() const { return decks_.own(uint32_t(song_clock_.state().position)); }   // (counted from the start of the morceau heard)
    int record(int track, int row, int page) {
        enaga::clock::State st = song_clock_.state();
        st.position = song_at();
        const uint64_t bar = uint64_t(enaga::clock::sixteenth_ticks) * kSteps;
        const int bars = groove_.bars(track), b = int((st.position / bar) % uint64_t(bars));
        const int stretch = groove_.stretch(track, row, b);
        int now_step, step;
        bool to_come = false;                  // the drums' SWING puts it before the song's: its place on the song's clock is not there yet
        if (stretch == kSteps) {               // in 16ths: the swung steps, each bar's own count
            const uint32_t half = enaga::clock::sixteenth_ticks / 2;
            auto on_row = [&](uint32_t sixteenths) {
                const int in = int((sixteenths / kSteps) % uint32_t(bars)), n = groove_.count(track, row, in);
                return in * kSteps + int(sixteenths % kSteps) % n;
            };
            const SwingClock own(groove_.swing_of(track, row)), song(float(groove_.swing() - kSwingStraight));
            now_step = on_row(own.step_at(uint32_t(st.position)));
            step = on_row(own.step_at(uint32_t(st.position) + half));
            to_come = on_row(song.step_at(uint32_t(st.position))) != step;
        } else {                               // nearest of its own steps
            const double half = double(bar) / (2.0 * double(stretch));
            now_step = groove_.step_at(track, row, double(st.position) - half);
            step = groove_.step_at(track, row, double(st.position));
        }
        groove_.set_shown(track, row, step, page, true);
        if (step != now_step || to_come) groove_.skip_next(track, row, step, page);
        return step;
    }

    // The lower pad held now (the last one pressed), or -1.
    // The tracks whose pads play notes: TRK 2-4 and KEY.
    bool on_track() const { return mode_ == kPlaying || mode_ == kTrack; }   // a track's own screens: a STEP or a pad held means the same on both
    bool tuned(int t) const { return melodic_slot(t) >= 0 || (is_voice(t) && groove_.voice_mode(voice_slot(t)) == kMelody); }
    // A pad held + UP/DOWN, OCTAVE < >, on those: the pad's own note, on this track in the block heard (GAMME PERSO), what it
    // plays and the notes on its line together. The first one makes PERSO from the scale heard: the other tracks play on.
    // In GLOBAL's group A: the song's own 8 notes, so every track's.
    void tune_pad(int row, int by) {
        const bool all = scale_group();
        const int scale = song_value(kMasterScale);
        bool said = false;
        if (scale != kScalePerso) {
            groove_.start_perso(scale);
            said = groove_.has_master_movements(kMasterScale) && !(recording_ && song_clock_.running());   // ("$  EFFACEE")
            exact_turn_ = true;
            master_turn(kMasterScale, kScalePerso);        // (its last value: as GAMME turned there by hand, recorded with REC)
            exact_turn_ = false;
        }
        if (!groove_.move_pad(all ? -1 : track_, row, by)) { show_text("PAD: AU BOUT"); return; }
        const int velocity = pad_hit_vel_[row] > 0 ? pad_hit_vel_[row] : 100;   // (heard at once, held as it was)
        if (all) { piano_pad_ = row; hear_pad(row, velocity); return; }   // (the piano shows the rest; CLR once: that pad)
        groove_.hit(track_, row, velocity);
        if (said) return;
        char text[22] = "PERSO PAD 1: ";
        text[10] = char('1' + row);
        char name[16];
        note_name(groove_.note(track_, row) + (is_voice(track_) ? 48 : 0) + 12 * shown_page(), name);   // (as its line's name says it)
        int n = 13;
        for (int i = 0; name[i] && n < 21; i++) text[n++] = name[i];
        text[n] = 0;
        show_text(text);
        tuned_until_ = show_until_;
    }
    // The song's note of a pad, without the open track's own move of it; a track that plays no notes: on TRK 3's place.
    void hear_pad(int row, int velocity) {
        const int t = tuned(track_) ? track_ : int(kPiano), shift = groove_.degree(-1, row) - groove_.degree(t, row);
        if (pad_track_[row] != t) groove_.release(pad_track_[row], row);
        pad_track_[row] = t;
        if (shift != 0) groove_.hit_shifted(t, row, velocity, shift);
        else groove_.hit(t, row, velocity);
    }
    // A pad held + UP/DOWN: its notes a semitone up or down. Drums: that drum's HAUTEUR (all blocks, the pad too);
    // SPLIT and LOOPER: each note's own pitch on that line in the block shown (HAUTEUR is the track's).
    void shift_pad(int row, int by) {
        if (tuned(track_) || scale_group()) { tune_pad(row, by); return; }
        if (pad_shift_row_ != row || pad_shift_at_ != pad_since_[row]) { pad_shift_row_ = row; pad_shift_at_ = pad_since_[row]; pad_shift_sum_ = 0; }
        const int t = track_;
        if (t == kDrums) {
            groove_.set_param(t, row, kPitch, groove_.param(t, row, kPitch) + by);
        } else {
            for (int st = 0; st < kMaxSteps; st++) {
                if (!groove_.shown_on(t, row, st, shown_page())) continue;
                const int m = groove_.shown_note(t, row, kPitch, st, shown_page());
                groove_.record_shown(t, row, kPitch, st, shown_page(), (m == kNoMovement ? 0 : m) + by);
            }
        }
        pad_shift_sum_ += by;
        char text[24];
        label(text, "HAUTEUR", pad_shift_sum_, true);
        show_text(text);
    }
    int pad_shift_row_ = -1, pad_shift_sum_ = 0;
    Mode was_mode_ = kPlaying;
    int was_menu_ = 0, was_track_ = 0, was_drum_ = -1, was_page_ = 0, was_bank_ = -1, was_lane_ = -1;
    bool was_rec_ = false;
    uint32_t pad_shift_at_ = 0;
    int pad_held_row() const {
        if (simple()) return -1;                         // (a pad held is only played there)
        if (held_as_ != kHandsHeld) return held_as_;     // (autos_draw_turn: as if that one were, or none)
        const int r = selected_[track_];
        return r >= 0 && r < kRows && pad_down_[r] ? r : -1;
    }
    // A note put on a step in another octave (the black buttons): that octave stays with the step, as a HAUTEUR
    // movement there; so changing the octave later moves only the notes played next. Back in the usual octave, a
    // step's octave mark goes.
    void mark_octave(int track, int row, int step) {
        if (step < 0 || groove_.by_pages(track)) return;   // (the octave is the note's page)
        const int o = groove_.octave(track);
        const int m = groove_.pitch_movement(track, row, step);
        if (o != 0) groove_.mark_octave(track, row, step, o);   // (over HAUTEUR: turning it moves the note too)
        else if (m != kNoMovement && m % 12 == 0) groove_.clear_movement(track, row, kPitch, step);
    }
    // How hard a pad was hit while recording: FORCE 1 (softly) to 10 (hard) on its step, as a knob movement.
    void record_force(int track, int row, int step, int velocity, int page) {
        int v = int(pad_level(velocity) * float(kAmountMax) + 0.5f);
        v = v < 1 ? 1 : v > kAmountMax ? kAmountMax : v;
        groove_.record_shown(track, row, kVelocity, step, page, v);
        last_turned_[track][param_row(track, row, kVelocity)][kVelocity] = v;
    }

    // A note played while recording, let go: how long it was held goes on its step as its DUREE (the bass in
    // quarter steps, the pad in steps, the piano in half steps).
    void record_held(int row) {
        Held &h = held_[row];
        if (!h.active) return;
        h.active = false;
        if (!recording_ || !song_clock_.running()) return;
        if (!held_length(h.track)) return;
        const int kind = groove_.kind(h.track);
        const uint32_t now = song_at();
        const float steps = float(now - h.from) * float(groove_.stretch(h.track, row, id_bar(h.step))) /
                            float(uint32_t(enaga::clock::sixteenth_ticks) * kSteps);
        const int v = length_of(kind, steps);
        groove_.record_shown(h.track, row, kLength, h.step, h.page, v);
        const int shown_track = track_;                  // (told the way of the track it went to)
        track_ = h.track;
        show_note_length(v);
        track_ = shown_track;
    }
    // Held this many of its steps: the DUREE (the bass in quarter steps, the pad in steps, the piano in half steps).
    // (KEY and the LOOPER too: their notes last as long as held, in steps, 4 bars at most)
    static bool held_length(int track) { return melodic_slot(track) >= 0 || track == kVoice2 || track == kVoice3; }
    static int length_of(int kind, float steps) {
        const float per = kind == kBass ? 4.0f : kind == kPiano ? 2.0f : 1.0f;   // (rounded to what it keeps; 4 bars at most)
        return note_code(kind, steps > 64.0f ? kNoteQuarters : int(steps * per + 0.5f) * int(4.0f / per));
    }
    // A note put on a STEP just after playing one on that line: how hard it was hit (FORCE) and, on the bass, piano
    // and pad, how long it was held (DUREE; still held: until now) go on the step. No note played before: as made.
    void put_touch(int row, int step) {
        if (played_.track != track_ || played_.row != row) return;
        record_force(track_, row, step, played_.velocity, shown_page());
        if (!held_length(track_)) return;
        const uint32_t ms = played_.ms ? played_.ms : now_ - played_.from;
        const float sixteenth_ms = 15000.0f / clock_tempo();
        const float steps = float(ms) / sixteenth_ms * float(groove_.stretch(track_, row, id_bar(step))) / float(kSteps);
        groove_.record_shown(track_, row, kLength, step, shown_page(), length_of(groove_.kind(track_), steps));
    }

    // PLAY: dim stopped; playing, on, brighter on each beat and red too (bright yellow) on the bar's first.
    // The LEDs' colours, the same meaning everywhere (simon): green = notes and playing, red = the playhead, STOP and
    // REC, orange = what the hand holds (a STEP edited; STOP ready to mute what is held), yellow = something to bring
    // back (PLAY while a track is muted or a note paused) and a note's doubled octave; white pads = muted or paused.
    void play_led(bool playing) {
        if (!playing) { enaga::button_led(ENAGA_KEY_F5, 0, play_waits_ && (now_ / 250) % 2 == 0 ? 10 : 2); return; }   // (blinks: about to play)
        const uint64_t beat = uint64_t(enaga::clock::sixteenth_ticks) * uint32_t(beat_steps()), at = song_at();
        const bool on_beat = at % beat < uint64_t(enaga::clock::sixteenth_ticks);
        const bool first = at % (beat * 4) < uint64_t(enaga::clock::sixteenth_ticks);
        bool back = groove_.any_paused();               // something PLAY brings back: yellow
        for (int t = 0; t < kTrackCount && !back; t++) back = on_chain() && song_plays() ? groove_.silent(t) : groove_.muted(t);
        if (back) { enaga::button_led(ENAGA_KEY_F5, on_beat ? 10 : 5, on_beat ? 10 : 5); return; }
        enaga::button_led(ENAGA_KEY_F5, first ? 10 : 0, on_beat ? 10 : 4);
    }
    void stop_led(bool playing) {                      // a pad or a TRK held while playing: STOP would mute it (orange)
        bool held = playing && pad_held_row() >= 0;
        for (int i = 0; i < kTrackCount && !held; i++) held = trk_down_[i];
        if (held) enaga::button_led(ENAGA_KEY_F6, 10, 5);
        else enaga::button_led(ENAGA_KEY_F6, playing ? 2 : 6, 0);
    }
    void lights() {
        const bool playing = song_clock_.running();
        // The upper row: each track's pad in its colour, bright when chosen or playing.
        for (int i = 0; i < kTrackPads; i++) {
            if (i >= kTrackCount) { enaga::pad_led(kTrackPad[i], 0, 0, 0); continue; }
            const int t = kTrackOrder[i];
            bool lit = false;
            for (int r = 0; r < kRows; r++) lit = lit || now_ < flash_until_[t][r];
            const bool global = song_owner();   // GLOBAL: no track chosen, but by its line
            if (groove_.silent(t)) { enaga::pad_led(kTrackPad[i], kMutedColour[0], kMutedColour[1], kMutedColour[2]); continue; }   // muted: white, for all
            if (t == track_ && !global) { enaga::pad_led(kTrackPad[i], kTrackColour[i][0], kTrackColour[i][1], kTrackColour[i][2]); continue; }
            // A playing track breathes (simon): each note's start lifts it a little (up to half), then it sinks slowly;
            // below 3 tenths it is out (dimmer, the colours go wrong: orange red). Neither always on nor blinking.
            uint32_t last = 0;
            for (int r = 0; r < kRows; r++) last = flash_until_[t][r] > last ? flash_until_[t][r] : last;
            float &g = glow_[t];
            g -= float(now_ - glow_at_) * kGlowFall;
            if (g < 0.0f) g = 0.0f;
            if (last != glow_seen_[t]) { glow_seen_[t] = last; g = g < 3.0f ? 3.5f : g + 1.0f; if (g > 5.0f) g = 5.0f; }
            const unsigned on = g >= 3.0f ? unsigned(g + 0.5f) : 0u;
            enaga::pad_led(kTrackPad[i], (kTrackColour[i][0] * on + 5) / 10, (kTrackColour[i][1] * on + 5) / 10, (kTrackColour[i][2] * on + 5) / 10);
            (void)lit;
        }
        glow_at_ = now_;
        render_pending();                      // (each LED changed holds this context 0.1 ms: on a beat, 20 of them)
        // The lower row: the chosen track's colour; the chosen sound brighter, a sound playing full.
        int place = 0;
        for (int i = 0; i < kTrackCount; i++) if (kTrackOrder[i] == track_) place = i;
        const uint8_t *colour = kTrackColour[place];
        for (int r = 0; r < kRows; r++) {
            if (track_ == kVoice3) {               // LOOPER: red recording, yellow going round, white kept, off empty
                const bool take = takes_.on() && (r == takes_.row() || r == takes_.next_row());   // (blinking: to come)
                const bool rec = take ? (r == takes_.row() && takes_.state() != Takes::kWait) || (now_ / 150) % 2 : mode_ == kSampling && !taking_ && sample_voice_ == kVoice3 && r == selected_[kVoice3];
                if (rec) enaga::pad_led(kPadOfRow[r], 10, 0, 0);
                else if (groove_.row_paused(kVoice3, r) && (groove_.loop_length(r) > 1 || groove_.stem(r))) enaga::pad_led(kPadOfRow[r], kMutedColour[0], kMutedColour[1], kMutedColour[2]);   // paused: as everywhere
                else if (groove_.loop_playing(r) || groove_.stem_at(r) >= 0.0f) enaga::pad_led(kPadOfRow[r], 10, 10, 0);
                else if (groove_.loop_length(r) > 1 || groove_.stem(r)) enaga::pad_led(kPadOfRow[r], 3, 3, 3);
                else enaga::pad_led(kPadOfRow[r], 0, 0, 0);
                continue;
            }
            // Full at the note's start (a flash), then bright for as long as it is heard (held, or ringing for a drum),
            // dim when it's over, the chosen sound too (simon: a pad still lit says a note is playing; the screen shows the line).
            if (groove_.row_paused(track_, r)) { enaga::pad_led(kPadOfRow[r], kMutedColour[0], kMutedColour[1], kMutedColour[2]); continue; }   // paused: white, as a muted track
            if (pad_down_[r]) {                    // touched by hand: the colour turned round (simon), the sequencer's in its own
                enaga::pad_led(kPadOfRow[r], uint8_t(10 - colour[0]), uint8_t(10 - colour[1]), uint8_t(10 - colour[2]));
                continue;
            }
            const bool lit = now_ < flash_until_[track_][r];
            const unsigned on = lit ? 10 : groove_.row_sounding(track_, r) ? 6 : 1;
            enaga::pad_led(kPadOfRow[r], colour[0] * on / 10, colour[1] * on / 10, colour[2] * on / 10);
            if (r == kRows / 2 - 1) render_pending();
        }
        render_pending();
        // VALUE's ring (simon): the chosen track's colour, whole (the ring shows no brightness, only colour: dimmed by
        // the volume, orange read red), off at volume 0; white when it is muted; GLOBAL: white. Recording, and GLOBAL playing: the beats. A red flash when the end of the mix is held down (it would have clipped).
        {
            const uint32_t overs = groove_.overs();
            if (overs != overs_seen_) overs_seen_ = overs, clip_until_ = now_ + 150;
            const auto level = [](int v, int) { return v <= 0 ? 0u : 10u; };
            // The beat, while recording and in GLOBAL (simon: three colours, to know where the 1 falls): white and twice as
            // long on the block's 1, yellow on each other bar's (blue on the orange and yellow tracks), else the track's.
            const int step = song_clock_.running() ? groove_.master_playhead() : -1;   // in the block, in 16ths
            const bool ticking = song_clock_.running() && (recording_ || (song_owner() && groove_.volume() > 0));
            const int beat = beat_steps(), one = beat / 4;               // (MODE SIMPLE: the 1 a STEP long, the next beat right after)
            const bool between = ticking && (step < 0 || (step > one && step % beat != 0) || (step == 1 && one == 0));
            if (now_ < clip_until_ && (between || !ticking)) {            // (clipping: never over a beat, the 1 stays seen)
                enaga::value_led(10, 0, 0);
            } else if (between) {
                enaga::value_led(0, 0, 0);
            } else if (ticking && step <= one) {
                enaga::value_led(10, 10, 10);
            } else if (ticking && step % (4 * beat) == 0) {
                const bool warm = colour[0] == 10 && colour[1] >= 5;
                enaga::value_led(warm ? 0 : 10, warm ? 0 : 10, warm ? 10 : 0);
            } else if (ticking) {
                enaga::value_led(colour[0], colour[1], colour[2]);
            } else if (song_owner()) {                                    // GLOBAL, stopped: white
                const unsigned l = level(groove_.volume(), kVolumeMax);
                enaga::value_led(l, l, l);
            } else if (groove_.silent(track_)) {
                enaga::value_led(kMutedColour[0], kMutedColour[1], kMutedColour[2]);
            } else {
                const unsigned l = level(groove_.track_volume(track_), kTrackVolumeMax);
                enaga::value_led((colour[0] * l + 5) / 10, (colour[1] * l + 5) / 10, (colour[2] * l + 5) / 10);
            }
        }
        // The menu keys: the one whose screen this is, lit.
        // Each menu key lit while its screen shows: the menu key the help, the house the songs, FX the whole song
        // (and ON / OFF while held), the pencil the instrument and the sounds.
        enaga::button_led(ENAGA_KEY_F3, 0, mode_ == kHelp || band_ ? 10 : 1);
        enaga::button_led(ENAGA_KEY_F4, 0, mode_ == kSongs ? 10 : 1);
        enaga::button_led(ENAGA_KEY_F7, 0, mode_ == kOverview ? 10 : 1);
        enaga::button_led(ENAGA_KEY_F8, 0, mode_ == kTrack || mode_ == kSounds ? 10 : 1);
        enaga::button_led(ENAGA_KEY_F1, 0, func_ ? 10 : 1);
        if (mode_ == kOverview) {                 // all the tracks: the steps unused
            for (int i = 0; i < kSteps; i++) enaga::step_led(i + 1, 0, 0);
            play_led(playing);
            stop_led(playing);
            enaga::button_led(ENAGA_KEY_F2, live_armed_ || export_state_ != 0 ? ((now_ / 300) % 2 ? 10 : 1) : recording_ ? 10 : 1, 0);
            return;
        }
        if (simple()) {                           // the keys that do nothing there: dark
            enaga::button_led(ENAGA_KEY_F3, 0, 0);
            if (mode_ == kSongs && !on_chain()) {
                for (int k = 0; k < kBankSlots; k++) {
                    const int i = simple_at_ / kBankSlots * kBankSlots + k;
                    const bool here = i == slot() - kSlots, on = here || (i == simple_at_ && (now_ / 300) % 2);   // (the one chosen blinks)
                    enaga::step_led(k + 1, on ? 10 : 0, on ? 10 : simple_song_[i] ? 5 : 0);
                }
                play_led(playing);
                stop_led(playing);
                return;
            }
            if (track_ == kVoice3 && !on_chain()) {   // the tapes: only where they are, the pad held in red
                const int head = playing ? int(song_clock_.state().position / uint64_t(enaga::clock::sixteenth_ticks) % kSteps) : -1;
                for (int i = 0; i < kSteps; i++) enaga::step_led(i + 1, i == head ? 10 : 0, i == head && tape_row_ < 0 ? 10 : 0);
                play_led(playing);
                stop_led(playing);
                enaga::button_led(ENAGA_KEY_F2, recording_ ? 10 : 1, 0);
                return;
            }
        }
        if (on_chain()) {                         // its places: lit; the one chosen bright; red, the one playing; blinking, the one asked
            if (notes_here()) notes_lights();     // (F7, NOTES: its bar's 16 steps)
            else for (int k = 0; k < chain::kPage; k++) {
                const int at = chain_at_ / chain::kPage * chain::kPage + k;
                const bool plays = chain_on_ && at == chain_place_, asked = chain_on_ && at == chain_jump_ && (now_ / 250) % 2 == 0;
                enaga::step_led(k + 1, plays || chain_step_ == at ? 10 : 0, chain_step_ == at ? 5 : asked || at == chain_at_ ? 10 : chain_.places[at].slot && !plays ? 4 : 0);
            }
            play_led(playing || ready_on_);
            stop_led(playing);
            enaga::button_led(ENAGA_KEY_F2, recording_ ? 10 : 1, 0);
            enaga::button_led(ENAGA_KEY_F7, 0, chain_view_ == kChainAutos ? 10 : 1);
            return;
        }
        if (writing()) {                          // the keyboard: the keys that write, lit
            write_lights();
            play_led(playing);
            stop_led(playing);
            return;
        }
        if (mode_ == kSongs) {                    // the songs: kept ones lit, this one bright
            for (int k = 0; k < kBankSlots; k++) {
                const int i = song_cursor_ / kBankSlots * kBankSlots + k;
                enaga::step_led(k + 1, i == slot() ? 10 : 0, i == slot() ? 10 : has_song_[i] ? 5 : 0);
            }
            play_led(playing);
            stop_led(playing);
            enaga::button_led(ENAGA_KEY_F2, live_armed_ || export_state_ != 0 ? ((now_ / 300) % 2 ? 10 : 1) : recording_ ? 10 : 1, 0);
            return;
        }
        if (tape_here()) {                        // K7: where the chosen pad's tape is, red while it records
            const int r = selected_[kVoice3], bars = tape_how(r).bars;
            const float free = groove_.tape_now(r).at, on = float(double(song_clock_.state().position) / (double(enaga::clock::sixteenth_ticks) * kSteps * bars));
            const float at = tape_free() ? free : on - float(int(on));
            const int head = playing ? int((at < 0.0f ? at + 1.0f : at) * float(kSteps)) & (kSteps - 1) : -1;
            for (int i = 0; i < kSteps; i++) enaga::step_led(i + 1, i == head ? 10 : 0, i == head && tape_row_ < 0 ? 10 : 0);
            play_led(playing);
            stop_led(playing);
            enaga::button_led(ENAGA_KEY_F2, live_armed_ || export_state_ != 0 ? ((now_ / 300) % 2 ? 10 : 1) : recording_ ? 10 : 1, 0);
            return;
        }
        render_pending();
        const int chosen = selected_[track_], first = row_first(chosen), length = groove_.length(track_, chosen);
        const int per_bar = shown_per_bar(chosen, page());
        const int head = playing ? groove_.playhead(track_, chosen) - first : -1;
        for (int step = 0; step < kSteps; step++) {
            const bool past = id_bar(first) * kSteps >= length || (first < kMaxSteps && first + step >= length);
            if (step >= per_bar || (past && length < groove_.steps_per_bar(track_, chosen))) { enaga::step_led(step + 1, 0, 0); continue; }
            if (past) {                                // a bar past the line's end: its loop again, dim (as the screen's grey; simon
                const bool again = length > 0 && groove_.step(track_, chosen, (first + step) % length);   // saw them dark)
                enaga::step_led(step + 1, step == head ? 10 : 0, again ? 1 : 0);
                continue;
            }
            const uint32_t notes = groove_.shown_pages(track_, chosen, first + step), here = one_screen() ? notes : 1u << (shown_page() + kPageMax);
            const bool on = notes & here;              // (the pad and the piano: on the octave page shown)
            // A note's LED shows its force: dim for a soft note, bright for a strong one.
            int green = 1;
            if (on) {
                const int mv = groove_.shown_note(track_, chosen, kVelocity, first + step, page_at(chosen, first + step));
                const int f = mv != kNoMovement ? mv : groove_.param(track_, chosen, kVelocity);
                // 2 (soft) to 10 (strong), on a cube: pads mostly give strong forces (the pad curve), and the LED's
                // top levels look alike; a linear 2-8 showed every note the same (simon).
                const float x = float(f < 0 ? 0 : f > kAmountMax ? kAmountMax : f) / float(kAmountMax);
                green = 2 + int(8.0f * x * x * x + 0.5f);
            }
            if (step_held_ < 0 && first + step == picked_ && (now_ / 200) % 2 && picked()) { enaga::step_led(step + 1, 10, 5); continue; }   // chosen by < >: it blinks
            if (step_held_ >= 0 && first + step == step_held_) { enaga::step_led(step + 1, 10, 5); continue; }   // the STEP edited: orange
            // Yellow: a note on another octave page too; very dim: only there.
            const bool others = notes & ~here;
            enaga::step_led(step + 1, step == head ? 10 : others ? (on ? green : 2) : 0, others && !on ? 2 : green);
        }
        play_led(playing);
        stop_led(playing);
        enaga::button_led(ENAGA_KEY_F2, live_armed_ || export_state_ != 0 ? ((now_ / 300) % 2 ? 10 : 1) : recording_ ? 10 : 1, 0);
    }

    Decks decks_;                              // (mode song: the song heard, and the next one: decks.hpp)
    Groove *deck_ = &decks_.groove[0];         // the one the screen and the hands are on (groove_)
    Song saved_{};                             // the music as last kept on the card
    bool has_song_[kAllSlots] = {};
    uint8_t favourite_[kAllSlots] = {};           // MORCEAUX: each song's icon (VALUE turns it; FAVORIS.BIN)               // the songs' screen: which songs are on the card
    uint32_t profiled_[Groove::kProfCount] = {}, profiled_blocks_ = 0, profiled_at_ = 0;
    // The debug journal (simon: read from the card afterwards): the last lines in a ring (about 5 minutes), written
    // whole to DEBUG.TXT once the music is stopped (never while it plays: a card write could cost a click), at most
    // every 5 s. E: a knob's reading; C: the load (each part's % and peak); S: a track's settings.
    // Two rings, so that knobs turned a lot never push the load out (it is seen nowhere else, simon): E apart.
    static constexpr uint32_t kLogBytes = 24576;
    struct LogRing { char text[kLogBytes] = {}; uint32_t at = 0; bool full = false; };
    LogRing logs_[3];                          // the load and the settings; the knobs; the blocks lost (P: few, so kept since the power came on)
    uint32_t log_clicks_ = 0;                  // the blocks lost at the last C line
    char log_line_[400] = {};
    uint32_t load_top_ = 0;                    // the highest block since the last C line
    uint32_t log_saved_at_ = 0, log_cpu_at_ = 0, log_cfg_at_ = 0;
    int log_n_ = 0;
    bool log_new_ = false;
    void lg(const char *t) { while (*t && log_n_ < 398) log_line_[log_n_++] = *t++; }
    void lg(int v) {
        char d[12];
        int k = 0;
        uint32_t a = v < 0 ? uint32_t(-v) : uint32_t(v);
        do d[k++] = char('0' + a % 10), a /= 10; while (a && k < 11);
        if (v < 0 && log_n_ < 398) log_line_[log_n_++] = '-';
        while (k && log_n_ < 398) log_line_[log_n_++] = d[--k];
    }
    void lg(const char *t, int v) { lg(t), lg(v); }
    void lg_end() {
        log_line_[log_n_++] = '\n';
        LogRing &ring = logs_[log_line_[0] == 'E' ? 1 : log_line_[0] == 'P' ? 2 : 0];
        for (int i = 0; i < log_n_; i++) {
            ring.text[ring.at++] = log_line_[i];
            if (ring.at >= kLogBytes) ring.at = 0, ring.full = true;
        }
        log_n_ = 0, log_new_ = true;
    }
    void log_save(uint32_t ms) {
        if (!log_new_ || ms - log_saved_at_ < 5000) return;
        static char out[3 * kLogBytes];
        uint32_t n = 0;
        for (const LogRing &ring : logs_) {
            if (ring.full) {                           // the oldest part first, from its first whole line
                uint32_t i = ring.at;
                while (i < kLogBytes && ring.text[i] != '\n') i++;
                for (i++; i < kLogBytes; i++) out[n++] = ring.text[i];
            }
            for (uint32_t i = 0; i < ring.at; i++) out[n++] = ring.text[i];
        }
        save_debug(out, n);
        log_saved_at_ = ms, log_new_ = false;
    }
    // U: the two chips (chips.hpp), once and each time something changes: EVEIL 0 not woken yet, 1 woken, 2 no answer, 3 left asleep
    // (the unit froze as they were woken); 1 answers, 0 its effects are the groove's own again; who fell
    // silent (1 the reverb, 2 DUB, 3-5 FLOU); how many times one was waited for, the longest in microseconds.
    void log_chips() {
        const chips::Report r = chips::report();
        const uint32_t now = 1u + (r.reverb ? 2u : 0u) + (r.second ? 4u : 0u) + uint32_t(r.silent) * 8u + (r.waits ? 64u : 0u) + r.longest / 37200u * 128u + uint32_t(waking_) * 0x10000000u;
        if (now == log_chips_) return;
        log_chips_ = now;
        lg("U", int(now_ / 100)), lg(" EVEIL=", waking_), lg(" REVERB=", r.reverb), lg(" DUB_FLOU=", r.second), lg(" MUET=", r.silent), lg(" ECHEC=", r.failed), lg(" ATTENTES=", int(r.waits)), lg(" MAX_US=", int(r.longest / 372u)), lg_end();
    }
    uint32_t log_chips_ = 0;
    void log_load() {                                  // C: each part's % and peak since the last C, the worst, its step, the clicks
        const uint32_t all = profiled_[Groove::kProfAll], blocks = profiled_blocks_;
        const float avg = float(ahead_.load_average()) * 0.1f;
        const float scale = all > 0 && blocks > 0 ? avg * float(blocks) / float(all) : 0.0f;
        lg("C", int(now_ / 100)), lg(" MAX", int(load_top_ / 10)), lg(" PAS", groove_.profile_peak_step() + 1), lg(" CLIC", int(ahead_.clicks())), lg(" LA", int(ahead_.late())), lg(" DR", int(ahead_.dropped())), lg(" OV", int(enaga::audio_overruns()));   // (late, no room, audio() past its block)
        static const char *const kNames[] = {"T1", "T2", "T3", "T4", "T5", "T6", "T7"};
        auto part = [&](const char *name, int k) {
            lg(" "), lg(name), lg("=", int(float(profiled_[k]) / float(blocks > 0 ? blocks : 1) * scale + 0.5f));
            lg("/", int(float(groove_.profile_peak(k)) * scale + 0.5f));
        };
        for (int i = 0; i < kTrackCount; i++) part(kNames[i], kTrackOrder[i]);
        part("FX", Groove::kProfSends), part("MA", Groove::kProfMaster), part("SQ", Groove::kProfSeq), part("TT", Groove::kProfAll);
        if (chain_on_) lg(" PL", chain_place_ + 1), lg(" CH", int(decks_.changes()));   // (the song: its place, its passages so far)
        lg_end();
        log_chips();
        const uint32_t clicks = ahead_.clicks();       // P: how many blocks were lost since, the song, the screen, its group open
        if (clicks > log_clicks_) lg("P", int(now_ / 100)), lg(" +", int(clicks - log_clicks_)), lg(" M", slot() + 1), lg(" m", int(mode_)), lg(" B", bank_), lg(" TRK", track_ + 1), lg(" TT=", int(avg + 0.5f)), lg(" MAX", int(load_top_ / 10)), lg(" PL", int(chain_on_ ? chain_place_ + 1 : 0)), lg(" CH", int(decks_.changes())), lg(" PILES", enaga::system::battery()), lg_end();   // (the place of the song, its passages so far, the batteries 0-4)
        log_clicks_ = clicks;                          // (F3's CLR: from 0 again)
        load_top_ = 0;
        groove_.clear_peaks();
    }
    void log_card() {                                  // K: the LOOPER read from the card: silences, the least ahead (ms), the longest read (ms)
        bool any = false;
        for (int r = 0; r < kRows; r++) any = any || (stems_.pad(r) == StemTracks::kPlays && stems_.from_card(r));
        if (!any) return;
        lg("K", int(now_ / 100)), lg(" TROU", int(groove_.stems_late())), lg(" AVANCE", stems_.least_ahead() == 0xFFFFFFFFu ? -1 : int(stems_.least_ahead() / 48u)), lg(" LU", int(stems_.longest_read()));
        lg_end();
        stems_.forget_worst();
    }
    void log_settings() {                              // S: each track's engine, instrument and every setting not as made
        for (int t = 0; t < kTrackCount; t++) {
            lg("S", int(now_ / 100)), lg(" T", t + 1), lg(" K", groove_.kind(t)), lg(" I", groove_.instrument(t));
            for (int w = 0; w < kMixCount; w++) lg(" M", groove_.mix(t, w));
            for (int p = 0; p < kParamCount; p++) if (groove_.param(t, 0, p) != kParamStart[t][p]) lg(" P", p), lg("=", groove_.param(t, 0, p));
            for (int k = 0; k < Groove::kStripAll; k++)
                if (groove_.strip_get(t, k) != Groove::strip_start(t, k)) lg(" L", k), lg("=", groove_.strip_get(t, k));
            for (int k = 0; k < kToneSettings; k++) if (groove_.tone(t, k)) lg(" O", k), lg("=", groove_.tone(t, k));
            for (int k = 0; k < Groove::kMelodicSynth; k++) if (groove_.synth_get(t, 0, k)) lg(" Y", k), lg("=", groove_.synth_get(t, 0, k));
            lg_end();
        }
        for (int p = 0; p < kMasterAll; p++) if (groove_.master(p)) { lg("G", int(now_ / 100)); break; }
        for (int p = 0; p < kMasterAll; p++) if (groove_.master(p)) lg(" G", p), lg("=", groove_.master(p));
        if (log_n_) lg_end();
    }
    int help_scroll_ = 0;                      // the help's first line shown (UP/DOWN)
    bool exact_turn_ = false;                   // a turn by an exact amount (a notch's), no faster for a fast spin
    uint32_t battery_at_ = 0;                   // when the batteries were last looked at
    bool battery_low_ = false;
    uint32_t chip_at_ = 0;                      // the processor nearly full (draw_chip): its load over 2 s, in 1/16 of 0.1 %
    int chip_load_ = 0;
    bool chip_ = false;
    uint32_t tails_cut_[kTrackCount] = {}, tails_cut_at_[kTrackCount] = {}, echoes_cut_[kTrackCount] = {}, echoes_cut_at_[kTrackCount] = {};   // watch_guard
    uint32_t metro_until_ = 0;
    bool metro_was_empty_ = false;   // the metronome kept until then, once the song stopped being empty
    int pad_arrow_ = -1;                        // UP or DOWN held with a pad, going on by itself
    uint32_t repeat_at_ = 0;                    // the next time a held < > goes on by itself
    uint8_t sub_[kTrackCount] = {};             // the drums: the 16 steps of the bar shown (0-3)
    uint32_t block_chosen_ = 0;                 // when SELECT chose a block last (the view follows the playing one after a while)
    int block_view_ = 0, block_clip_ = -1;      // GLOBAL: the block the keys are on, the one copied
    uint32_t synth_serial_ = 0, strip_serial_ = 0;
    bool strip_kept_ = false;                   // the song has its STRIP.BIN
    uint32_t ext_serial_ = 0;                   // the drums' pages' serial when DRUMX.BIN was kept
    uint32_t loops_serial_ = 0;                 // the tracks' loops' when AUTOPIST.BIN was kept
    uint32_t autos_serial_ = 0;                 // GLOBAL's own loop's when AUTOS.BIN was kept
    uint32_t pads_serial_ = 0;                  // GAMME PERSO's serial when PADS.BIN was kept
    uint32_t nudge_serial_ = 0;                 // DECALE's serial when DECALE.BIN was kept
    uint32_t knob_serial_ = 0;                  // STEP + A-D's when PASAD.BIN was kept
    uint32_t blocks_serial_ = 0;                // the blocks' serial when BLOCS.BIN was kept
    int song_cursor_ = 0;                      // the songs' screen: the song the arrows are on (its bank is shown)
    int import_at_ = -1;                       // the LOOPER's list: on IMPORTER UN DOSSIER, come to from this loop (another chosen: no longer)
    // The user's own drum sounds (kit.inc).
    uint8_t kit_view_ = kKitNone, kit_rows_ = 0;   // (kit_rows_: the drums whose sound came from the card just before: replaced without asking)
    bool kit_all_ = false, kit_hear_ = false;      // the whole kit being put; the file chosen still to be heard
    int kit_at_ = 0, kit_lay_ = -1, kit_row_ = 0, kit_put_ = 0;   // the line chosen; the sound being put (-1: none), the first one's pad, how many could be
    uint32_t kit_turned_ = 0, kit_heard_at_ = 0;
    bool folders_first_ = false;               // F4's page 2 opened from there: on the first folder once they are read
    int songs_page_ = 0;                       // 0 the bank's 16 songs, 1 the banks and the recordings
    Held held_[kRows] = {};
    struct Played {
        int track, row, velocity;
        uint32_t from, ms;                      // when pressed, how long held (0: not let go yet)
    };
    Played played_ = {-1, -1, 0, 0, 0};           // the last note played on a lower pad
    Song now_song_{};                          // room for the music now, to compare with it (too big for the stack)
    int page_[kTrackCount] = {};               // the bar shown when stopped
    uint32_t kept_at_ = 0;
    Recorder recorder_;
    uint8_t *file_ = nullptr;                  // room for a sound's file, to save and load
    static constexpr int kCopyFiles = 1 + 3 + kRows + kRows + 1 + Shapes::kSounds + 12;   // the music, GLOBAL's own loop, the tracks', the bounced folder's name, the voices, the loops, the drums' sounds, the knobs, the blocks, the drums' pages
    int copy_to_ = 0, copy_left_ = 0, copy_asked_ = 0, copy_from_ = 0, copy_mode_ = 0, copy_asked_mode_ = 0, clip_song_ = -1;
    enum CopyState : uint8_t { kNoCopy, kCopyWaits, kCopying, kCopied };   // asked (the music plays, perhaps); its files; what comes after
    CopyState copy_state_ = kNoCopy;
    bool copy_failed_ = false, copy_filled_ = false;
    uint32_t copy_filled_at_ = 0;
    Aside aside_;                              // the open song as it was when the paste was asked
    bool paste_ask_ = false;                    // F4: FUNC + DOWN asked which part (< NOTES, > REGLAGES, DOWN TOUT)
    uint32_t copy_asked_at_ = 0;
    Mode mode_ = kPlaying;
    Mode track_back_mode_ = kPlaying;           // the screen a track's pencil was opened from
    bool restore_ = false, mic_inside_ = false, mic_open_ = false;
    uint32_t mic_since_ = 0;
    int sample_row_ = 0;
    int sample_voice_ = kVoice;                        // the voice track a recording goes to
    uint32_t sampling_since_ = 0;
    int track_ = kDrums;
    int selected_[kTrackCount] = {kKick, 0, 0, 0, 0};
    struct Preview {
        bool active;
        int track, row;
        uint32_t until;
    };
    bool band_ = true;                         // the help band (F3), kept on the card (on the first time)
    int volume_track_ = 0;
    uint32_t volume_until_ = 0;                // the track's volume just turned: its number at the top until then
    uint32_t tempo_until_ = 0;                 // the tempo just changed: large at the top until then
    uint32_t band_seen_ = 0, band_arrow_ = 0, band_back_at_ = 0;   // what the top showed last, when it changed (band_result)
    bool splash_ = true;                       // the opening screen, until kSplashMs or a touch
    bool choose_language_ = false;             // the first time on this card: the opening screen waits for LEFT or RIGHT
    bool opening() const { return choose_language_ || (splash_ && (!splash_drawn_ || now_ - splash_from_ < kSplashMs)); }
    uint32_t splash_from_ = 0;                 // counted from its first image (the song's loading not taken off it), or from
    bool splash_drawn_ = false;                // the language chosen, the first time
    void set_language(bool in_english) {
        set_english(in_english);
        save_language(in_english ? 1 : 0);
        if (choose_language_) { splash_ = true; splash_from_ = now_; }   // the first time: then the two F3 lines to read
        choose_language_ = false;
    }
    uint32_t wave_key_[3] = {0xffffffffu, 0, 0};   // a voice's pad drawn: which (track * 8 + row), from, to
    int16_t pad_wave_[124] = {};
    Lead song_clock_;                          // the clock the steps follow, ahead of Enaga's by the sound's delay
    int clock_ms_[2] = {0, 0};                 // HORLOGE OUT, IN
    bool stopped_outside_ = false;             // another machine's clock stopped: the song to keep
    Takes takes_;                              // the LOOPER's takes while the music plays
    bool taking_ = false, listening_ = false;  // its screen; the microphone open ahead (REC lit)
    Mode take_back_ = kPlaying;
    Shapes::Set spare_shape_ = Shapes::first(kLoopSound);   // its ETIREMENT and TRANSPOSE
    bool flip_shape_ = false;
    float spare_tempo_ = 0.0f;                 // the tempo of the sound kept aside (loop_tempo)
    uint32_t pad_since_[kRows] = {};           // when each lower pad was pressed
    uint32_t pad_hit_at_[kRows] = {}, pad_up_at_[kRows] = {};
    bool trk_up_held_[kTrackCount] = {};       // the same for an upper pad
    bool up_held_[kRows] = {};                 // let go within kMergeMs of its press: the release waits (pad_up)
    uint32_t trk_hit_at_[kTrackCount] = {};    // an upper pad's last press   // (event times) its last hit, its last release: a bounce
    int pad_hit_vel_[kRows] = {};              // its last hit's velocity (a bounce is much softer)
    // CLR held (clr_on). Used: something was touched with it, or nothing to clear alone here; its release does nothing.
    bool clr_used_ = false, clr_down_ = false, clr_long_ = false;
    uint32_t clr_since_ = 0;
    int clr_turned_ = -1;                        // the knob turned with it, let go a moment after it (clr_turn)
    uint32_t clr_turned_at_ = 0;
    int turned_knob_ = -1;                       // the knob turned last, and when
    uint32_t turned_at_ = 0;
    static constexpr uint32_t kClrLongMs = 800;   // CLR held this long: everything (so never by mistake)
    int16_t wave_[kVoiceTracks][124] = {};     // the voices' recordings drawn small, and the length they were drawn at
    uint32_t wave_length_[kVoiceTracks] = {};
    bool trk_fx_[kTrackCount] = {};            // a TRK pad pressed in GLOBAL: ON/OFF (held: SOLO)
    Preview preview_ = {};                     // a pad or piano note put on a step while stopped, sounding a moment
    int pad_track_[kRows] = {};                // the track each pad's last press played, for its release
    uint32_t bank_since_ = 0;
    int clip_bar_ = -1, clip_track_ = -1;     // the bar copied (VALUE pushed), to paste on another
    int tempo_ = kTempoStart, loaded_tempo_ = kTempoStart, loaded_scale_ = 0, loaded_key_ = 0;
    bool recording_ = false;
    uint32_t now_ = 0;
    uint32_t overs_seen_ = 0, clip_until_ = 0;       // VALUE's red flash (the end of the mix held down)
    Knob knob_[5];                      // the knobs: how fast they turn just now
    Contacts contacts_[5];              // audio context: their contacts, and the detents seen there
    uint32_t contacts_now_ = 0;
    volatile uint32_t contact_at_[5] = {};
    Detents detents_;
    uint32_t updated_at_ = 0;
    int fast_ = 1, tempo_fast_ = 1, pace_ = 250;
    bool full_ = false;                 // spun flat out: to the end
    // The knobs' test (F3 help, A-D turned): the last readings, as the unit sent them and as taken.
    static constexpr int kKnobLog = 9;
    struct KnobLog { int8_t knob = 0, raw = 0, used = 0, fast = 1; uint16_t gap = 0; };
    KnobLog knob_log_[kKnobLog];
    int knob_logged_ = 0, knob_sum_[5] = {};
    bool help_enc_ = false;
    char chanson_[12] = {};                     // the LOOPER's pad 8: its recording's name (R001.WAV), none: empty
    Ahead ahead_;                             // the sound computed ahead (audio() files, the main context computes)
    uint32_t midi_block_ = 0;                 // audio()'s count of its blocks (MIDI OUT)
    Mic mic_;                                 // (audio only) the input, without a hole
    enaga::wav::StreamPlayer chanson_player_;
    uint8_t *chanson_ring_ = nullptr;
    volatile bool chanson_on_ = false, chanson_ready_ = false, chanson_rewind_ = false, chanson_rec_ = false;
    uint32_t chanson_fired_[2] = {};
    volatile int chanson_slot_ = -1, deck_slot_[2] = {-1, -1};   // whose it is; the morceau in each groove
    int asking_ = 0;                            // a question on screen (Ask), 0: none
    const char *note_[3] = {};                   // the box at the bottom (said)
    uint32_t note_until_ = 0;
    int piano_pad_ = -1;                           // GAMME PERSO's piano: the pad moved last, no knob turned since (CLR once: that one)
    int four_ = -1, four_knob_ = 0, four_track_ = 0;   // the knob turned last, and in which 4 shown (CLR once: that one)
    int ask_bank_ = -1, ask_track_ = 0, ask_mode_ = 0;   // where the question was asked
    uint32_t seen_fired_[kTrackCount][kRows] = {};
    uint32_t flash_until_[kTrackCount][kRows] = {};
    float glow_[kTrackCount] = {};                 // a playing track's TRK pad: its light now (tenths), lifted by each note, sinking
    uint32_t glow_seen_[kTrackCount] = {}, glow_at_ = 0;
    static constexpr float kGlowFall = 0.004f;      // tenths a ms: from 5 to out (3) in half a second
    char shown_[22] = {};
    int last_turned_[kTrackCount][kRows][kParamCount] = {};   // each setting's last value, for the next movement
    Touch touch_[kParamCount] = {};                           // per setting: a knob being recorded
    Touch master_touch_[kMasterAll] = {};                   // per global effect
    Touch mix_touch_[kMixCount] = {};
    Lane lanes_[6] = {};                                      // synthesis / strip / colour knobs being recorded
    int track_page_ = 2;                          // F8: 2 INSTRU, 3 a voice's sound
    int instru_cursor_ = 0;
    Groove::Tried tried_;                      // the pencil's list: the track's own instrument, while another is tried
    int bank_ = -1, clr_bank_ = -1;                  // the group of 4 shown (A-D pushed, until another key)
    bool pad_down_[kRows] = {};
    static constexpr int kHandsHeld = -2, kNoneHeld = -1;
    int held_as_ = kHandsHeld;                         // what pad_held_row and one_drum answer meanwhile: a row, none, or the hands' own
    int menu_group_ = 0;                           // the group last shown in the three menus (opened again there)
    uint32_t leave_until_ = 0;                     // the open letter pushed again: the title says how to leave
    uint32_t ok_since_ = 0;                        // OK has just left a group, or opened one (open_sound)
    bool ok_quiet() const { return ok_since_ && now_ - ok_since_ < 1000; }
    int menu_ = 2;                                 // the base screen's menu: kMenuPiste, kMenuSynth, kMenuMidi
    uint32_t heard_at_ = 0;                        // when a setting last played it for a moment
    bool menu_drum_ = false;                  // a menu open on the drums: the drum touched last is the one set (menu_drum)
    int drum_one_ = -1;                       // the pencil on the drums: the drum chosen (a lower pad), or -1: all
    uint32_t calm_since_ = 0;                   // the processor guard: since when it has had room
    static_assert(sizeof(Assigned) == rescue::kAssignBytes);
    Assigned assigned_, kept_assigned_;          // (as last kept on the card)
    int base_knob_ = 0, base_owner_ = 0;         // the base screen's or GLOBAL's A-D just turned: the band says it can be changed
    uint32_t base_until_ = 0;
    static constexpr uint32_t kSeenMs = 1200;
    int seen_target_ = -1, seen_owner_ = -1;     // the setting turned just now: its picture in place of its knob, until seen_until_
    uint32_t seen_until_ = 0;
    int last_target_ = -1, last_owner_ = -1;     // the setting turned last, and whose it is
    int free_knob_ = -1;                         // a free A-D just turned: its hint until free_until_
    uint32_t free_until_ = 0;
    uint32_t step_since_ = 0;
    int8_t midi_row_[kTrackCount][128] = {};    // MIDI IN: the row each note on plays (+1; 0: none)
    int bend_track_ = -1;                       // PITCH turned last on this track: springing back (bend_spring)
    int scratch_track_ = -1;                    // SCRATCH turned last on this track, where the hand is, and when
    float scratch_place_ = 0.0f;
    static constexpr int nearest(float x) { return int(x < 0.0f ? x - 0.5f : x + 0.5f); }
    uint32_t scratch_at_ = 0;
    uint32_t bend_at_ = 0, bend_back_at_ = 0;
    int ask_row_ = 0;                           // kAskLoop's pad
    int sure_ = -1;                             // what waits for its second press (sure)
    uint32_t sure_at_ = 0;
    bool key_turned_[4] = {};                   // A-D: a knob turned, or a STEP held, since it was pushed
    uint32_t card_told_ = 0;                    // when a failed save was last said (kept)
    int step_page_ = -1;                        // the step editor's page (a STEP held): -1 the 4 to choose, 0 NOTE 1 REPETE 2 LIGNE 3 MESURE
    uint32_t arrow_at_ = 0;                     // a STEP held, its NOTE, DUREE or FORCE changed: shown a moment in the title
    char arrow_text_[16] = {};
    int8_t scope_was_[kRows][kSteps][2 * kPageMax + 1] = {};   // LIGNE, MESURE: DUREE or FORCE of each note before the hand turned (scope_turn)
    int scope_step_ = -1, scope_what_ = 0, scope_p_ = 0, scope_by_ = 0;
    int step_key_ = -1, step_held_ = -1;        // a STEP key held, and its step
    bool step_turned_ = false;                  // a knob turned while it was (then no note on or off)
    bool live_armed_ = false, live_pick_ = false, live_busy_ = false, live_scanning_ = false, live_seek_ = false;
    volatile bool preview_on_ = false;         // F4's recording heard (the audio context mixes it)
    enaga::wav::StreamPlayer preview_player_;
    uint8_t *preview_ring_ = nullptr, *live_buf_ = nullptr;
    struct Live { char name[12]; uint32_t bytes; };
    // The names given to recordings (VALUE on F4's second page): R001 -> up to 8 letters, kept in LIVE/NOMS.BIN.
    struct LiveName { char file[5]; char label[9]; };
    static constexpr int kLiveLabels = 32;
    LiveName live_names_[kLiveLabels] = {};
    struct LiveIcon { char file[5]; uint8_t icon; };   // each recording's icon (VALUE turned; ICONES.BIN)
    LiveIcon live_icons_[kLiveLabels] = {};
    bool live_names_read_ = false;
    rescue::Box *box_ = nullptr;              // what a crash would leave (rescue.hpp), and what the last one left
    rescue::Box left_;
    uint8_t *hold_ = nullptr;                 // its memory, held until answered
    uint32_t box_ms_ = 0, box_at_ = 0, box_serial_ = 0, box_nudge_ = 0xffffffffu, box_knob_ = 0xffffffffu, box_autos_ = 0, look_sum_ = 0;
    SoundKeeper keeper_;                      // the sounds waiting for the card
    bool play_waits_ = false;                  // PLAY pressed, the song not all in memory yet (watch_play)
    int go_slot_ = -1;                        // a song asked, opened once they are on it
    int lost_slot_ = -1;                      // a song asked while the card refused this one's files: opened if asked again
    bool save_failed_ = false;                // the card refused one of the song's files
    uint32_t quiet_from_ = 0;                  // STOP: since when the files wait for the tails to end (keep_later), 0 not waiting
    bool quiet_played_ = false;                // the music was playing
    bool wrote_ = false, refused_ = false, stop_told_ = false;   // a file written (stow), one refused since STOP; STOP: MORCEAU SAUVE to say
    uint16_t small_ = 0;                       // the small files waiting (keep_small)
    Live lives_[24] = {};
    int live_count_ = 0, live_cursor_ = 0, live_start_ = 0, live_track_ = 0, live_row_ = 0;
    enaga::files::File live_file_;
    Bounce bounce_;
    StemTracks stems_of_[2], *stem_ = &stems_of_[0];   // (stems_: the open song's)                         // the LOOPER: a bounced folder on its pads
    uint8_t pencil_page_ = 0;                  // F8, the LOOPER: its page
    StemFolder browse_;                        // F4, page 2: the folder chosen, what is in it
    bool importing_ = false;                   // laid in a new song as soon as it is read
    int import_tempo_ = 120;
    enum Lay : uint8_t { kLayNone, kLayHere, kLayNew };
    uint8_t laying_ = kLayNone;                // TRK7 on it: in which song, asked
    int import_to_ = -1;
    static constexpr int kFolders = 64;
    char folders_[kFolders][kStemText] = {};   // F4, page 2: the folders of EXPORT, after the recordings
    int folder_count_ = 0;
    bool folders_scanning_ = false;
    Bounce::Plan export_plan_;
    ChansonGuest chanson_guest_;
    int exporting_ = 0, export_next_ = -1, export_block_ = 0, export_files_ = 0;   // (Export; the song to ask about once open)
    uint32_t export_at_ = 0;
    volatile bool audio_off_ = false;
    volatile uint32_t export_max_ = kLiveMaxBytes;
    enaga::files::Stream export_;
    uint8_t *export_ring_ = nullptr;
    volatile int export_state_ = 0;            // 0 none, 1 recording, 2 to stop, 3 stopped (to close)
    float job_left_[kJobFrames], job_right_[kJobFrames];   // the job being computed (render_job)
    volatile uint32_t export_bytes_ = 0, export_dropped_ = 0;
    volatile uint32_t live_loud_ = 0;          // (its last sound, in bytes)
    volatile uint32_t live_skip_ = 0;          // jobs before the first beat
    uint32_t live_tail_ = 0;                   // the song over, its tails being recorded: since when
    bool live_song_ = false;
    char export_name_[48] = {};
    uint32_t export_done_until_ = 0;
    bool export_ok_ = false;
    static constexpr uint32_t kLongMs = 450;   // a long press
    bool key_held_[ENAGA_KEY_COUNT] = {}, key_long_[ENAGA_KEY_COUNT] = {};
    uint32_t key_since_[ENAGA_KEY_COUNT] = {};
    bool trk_held_[kTrackCount] = {}, trk_long_[kTrackCount] = {};
    bool trk_again_[kTrackCount] = {};         // a TRK pad pressed on the track already chosen (let go: its menus)
    bool trk_used_[kTrackCount] = {};   // something else touched while a TRK pad is held: it is for that track, no solo
    int trk_back_[kTrackCount] = {};                                      // the track chosen before it
    uint32_t trk_since_[kTrackCount] = {};
    bool func_used_ = false, help_func_ = false;
    uint32_t func_since_ = 0;
    int sound_cursor_ = 0;                                    // F8: the sound the arrows are on
    // Undo (FUNC + CLR) and redo (FUNC + OK): the music as it was, the last kUndo times it changed.
    static constexpr int kUndo = 13;                   // (10 changes, and the places the looks need)
    Song *history_ = nullptr;
    int history_count_ = 0, history_at_ = 0, history_first_ = 0;
    int8_t history_block_[kUndo] = {};                 // the block each state is of
    bool history_clr_[kUndo] = {};                     // a state a CLR made: clr_kept_ holds the rest of it
    ClrKept *clr_kept_ = nullptr;
    Groove::Autos *history_autos_ = nullptr;           // (keep_autos)
    uint32_t autos_at_[kUndo] = {};
    Groove::Loops *loops_pool_[kUndo] = {};            // (keep_loops)
    uint32_t loops_at_[kUndo] = {};
    int8_t loops_ref_[kUndo] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    static constexpr uint32_t kShapeWaits = 200;       // ms
    uint32_t shape_turned_ = 0, shape_at_ = 0;         // Shapes::serial as last seen, and when it moved
    Shapes shapes_of_[2], *shape_ = &shapes_of_[0];   // (shapes_: the open song's)                                    // ETIREMENT, TRANSPOSE: each recording's
    uint32_t shapes_serial_ = 0;                       // (as last kept on the card)
    Groove::Beside clr_before_;
    static constexpr int kEmptied = 1 << 28;           // (history_take_: a loop emptied, not taken)
    char emptied_[22] = {};                            // its name, said
    int history_take_[kUndo] = {};                     // a state a take of the LOOPER made: its sound (Takes::flip; below 0: a layer)
    bool look_force_ = false;                          // (the look puts a state on the list even if Song is the same)
    bool history_start_[kUndo] = {};                   // a block as it was before being touched: no change by itself
    int8_t history_side_[kUndo + 2][Groove::kSideKnobs] = {};   // the knobs beside the song (side_of)
    int start_block_ = -1;                             // the block set aside after the list (history_[kUndo]); -1 none
    int look_adds_ = 1;                                // the states a look that finds a change puts on the list
    uint8_t mutes_seen_ = 0;
    int8_t pages_seen_[kTrackCount] = {};
    uint32_t history_checked_ = 0;
    int look_part_ = -1;                               // the undo list's look in pieces: the next piece (-1: none going)
    bool look_differs_ = false;
    Song *look_into_ = nullptr;
    uint32_t look_ms_ = 0;
    uint32_t changes_ = 0, kept_changes_ = 0, kept_look_ms_ = 0;   // changes the undo list took: the 5 s keep looks only after one
    uint32_t history_touched_ = 0, history_due_since_ = 0;   // the last touch, and the first one not looked at yet
    int history_due_ = 2;                              // looks still owed (2: after the touch; 1: the late one)
    uint32_t swept_at_ = 0;                            // update's last full pass
    bool func_ = false;                                       // F1 (FUNC) held
    uint32_t show_until_ = 0, tuned_until_ = 0;   // (the second: a pad's note moved, said until then)
    // The songs (72 KB of lines each), last of all: amid the rest they moved what the sound reads, and it waited more for its memory.
    chain::Notes song_notes_, notes_was_;             // (the notes played over the song; before the last change)
    chain::Chain chain_, chain_was_, chain_undone_;    // (chain_was_: FUNC + CLR)
    Kits kits_;                                        // the import's folders and files (kit.inc): the same
};

ENAGA_APP(EasyDaw)
