# EasyDAW: the manual

**English** | [Français](MANUEL.md)

The [README](../README.md) is enough to get started. Here is everything else, laid out like the unit: in **layers**, from the bottom up. Each chapter answers one question.

**Contents**

- [Your first 10 minutes](#your-first-10-minutes): a beat, a bass, two songs in a row
- [The unit and its layers](#the-unit-and-its-layers): what is where?
1. [NOTE](#1-note-playing): what is a note, and how do you play it?
2. [SOUND](#2-sound-the-instrument): which sound plays the note?
3. [SEQUENCE](#3-sequence-repeating): how do the notes repeat, bar after bar?
4. [TRACK](#4-track-the-tracks-effects): what happens to the sound next?
5. [GLOBAL](#5-global-the-whole-song): how do the 7 tracks and the blocks make a song?
6. [SET](#6-set-songs-in-a-row): how do the songs follow one another?
7. [SONGS](#7-songs-the-sd-card): where does my music go?
8. [The shortcuts, sorted](#8-the-shortcuts-sorted)
9. [Key by key](#9-key-by-key)
- [Simple mode, for learning](#simple-mode-for-learning): an app where nothing breaks
- [Lofi-12 XT and CyDrums](#lofi-12-xt-and-cydrums-volunteers-welcome): what about the other units?

---

## Your first 10 minutes

Six steps, in order, starting from an empty song. At the end, two songs play one after the other.

![The beat of step 2: KICK, SNARE and HAT over 16 steps](img/en/start-beat.png) ![The bass of step 3](img/en/start-bass.png) ![Step 4: FILTER being turned](img/en/start-filter.png) ![Step 6: two songs in the set](img/en/start-set.png)

### 1. Open an empty song

1. Press `F4`: the list of songs opens.
2. With `▼`, choose an empty line (just a dash), then `OK`.

The screen shows an empty grid, with `1` at the top left: these are the drums. If not, touch `TRK 1`, the first pad of the upper row.

### 2. Place a beat

The 8 lower pads play the sounds. Touching a pad also chooses its line, and the `STEP` keys place its notes.

1. Pad 1 (the kick), then `STEP` 1, 5, 9 and 13.
2. Pad 2 (the snare), then `STEP` 5 and 13.
3. Pad 4 (the hi-hat), then `STEP` 1, 3, 5, 7, 9, 11, 13 and 15.
4. `PLAY`: your beat goes round. Let it play.

One note too many? Press its `STEP` again and it goes away.

### 3. Add a bass

1. Touch `TRK 2`. The pads now play a bass, always in the scale: no wrong notes.
2. Pad 1, then `STEP` 1, 4 and 11.
3. Pad 3, then `STEP` 7.

### 4. Turn a knob

1. Turn `A` to the left: `FILTER` goes down and the bass gets duller.
2. Turn it to the right: it gets brighter.
3. Don't like it? `FUNC` + `CLR` undoes it.
4. `STOP`: the music stops and the song is saved.

### 5. Make a second song

1. `F4`, then `FUNC` + `▶`: your song is copied to the next line. `OK` opens it.
2. Touch `TRK 3`, the piano. Pad 1, then `STEP` 1. The same with pad 2, then with pad 4: the three notes make a chord.
3. `PLAY` to listen, `STOP` to save.

### 6. Play them in a row

1. `F4`, then the key under `SET`, at the bottom of the screen.
2. `STEP` 1, then turn `A` to your first song's number.
3. `STEP` 2, then `A` to the second one.
4. `STEP` 1, then `PLAY`: the first song plays, the second one follows, then the set stops.

The set keeps its own copies: changing a song in the set leaves the original alone.

**What next**: to play the notes by hand and keep them, see [Recording what you play](#recording-what-you-play). To change the instrument, see [SOUND](#2-sound-the-instrument). Lost? `F3` shows or hides the help at the top of the screen.

---

## The unit and its layers

![The unit and its six layers, from the bottom up: NOTE, SOUND, SEQUENCE, TRACK, GLOBAL, SET; each one's keys have its colour](img/en/layers.png)

EasyDAW reads vertically. At the bottom, you play a **note** on a pad. Above it, a **sound** plays it. The `STEP` keys repeat it: that is the **sequence**. The sound goes through the effects of its **track**. The 7 tracks together make a song, in **GLOBAL**. At the very top, songs follow one another in a **set**. Each layer uses the ones below it.

The words for time, from the shortest to the longest: a **step** (one `STEP`), a **bar** (16 steps), a **block** (1 to 4 bars), a **song** (up to 4 blocks), a **set** (songs in a row).

### The menus and the knobs

- Each track has **3 menus**, one per layer: **MIDI** (the note), **SYNTH** (the sound), **TRACK**. Touching the `TRK` of the track you are on opens its menus; touching it again goes from one to the next (MIDI, then SYNTH, then TRACK: from the darkest to the lightest), and after TRACK back to MIDI. **`OK` leaves them**, as written at the bottom of the screen. They reopen where you left them (same menu, same group). **Holding** a `TRK` solos its track, without closing the menu.
- **GLOBAL** (`F7`) sets the whole song, and `F7` **held** shows all the [automations](#the-automations-screen-f7-held); **SONGS** (`F4`) keeps the songs on the card.
- In each menu, settings come **in fours**, on the 4 knobs A, B, C, D:
  - **pressing** A, B, C or D opens that group (the four groups are tabs at the top, the open one white with its name, for example `C DYNAMICS`); pressing another letter goes to its group, **`OK`** leaves the menu and does only that (a reminder at the bottom: `OK:STEPS`, or `OK:GLOBAL`);
  - **holding** A, B, C or D puts that knob's setting back to its default (all 4: `CLR` held);
  - the same setting is **in the same place** on every track.
  - all of them go the same way: left **short, low, slow**; right **long, bright, fast**. An amount (`REVERB`, `CRUNCH`...): nothing on the left, full on the right.
- You can tell the layer at a glance, lighter and lighter along the sound's path: **dark** knobs in MIDI (and for a note), **grey** in SYNTH, **white** in TRACK, **amplifier** knobs on a grille pattern in GLOBAL. Top left, the four tabs of the groups; on the right, the icons of the three menus (note, wave, faders), in the order `TRK` opens them: the open one in white, the other two in grey (in GLOBAL, instead, the bar of its automations).
- **Effects in pictures**: each effect has a small icon next to its knob. When you turn it, a drawing takes the knob's place and shows what the effect does, then the knob comes back. For `SHAPE`, `PULSE WIDTH` and `SYNC`, the small icon is the wave itself, as it is set. Settings that go together are framed and share one drawing; for `MIDI ECHO` it stays in the place of the 4th knob; for `ARPEGGIO` it shows there for a moment.
- At the top of the screen, next to the track's name, a **bar** shows its volume (the filled length, in grey) and the sound playing (the part that moves inside it); in `GLOBAL`, those of the whole song.
- A setting acts only on its own layer: nothing hidden reaches into another one.
- **Everything can be recorded** step by step (see [Recording what you play](#recording-what-you-play)), unless noted.

Changing tracks keeps the menu and the group open. Settings with only a few choices (TYPE, CHOP, ARPEGGIO...) move by one choice per detent.

### The 7 tracks

| Track | Colour | What it plays |
|---|---|---|
| **TRK 1 DRUMS** | Red | 8 drum sounds, 7 kits; each pad can take another sound from any kit, or a sound of your own: from the microphone, or a WAV from the card |
| **TRK 2** | Orange | A bass to begin with |
| **TRK 3** | Yellow | A piano to begin with |
| **TRK 4** | Green | A pad sound to begin with |
| **TRK 5 SPLIT** | Sky blue | A voice (6 s) cut automatically into 8 slices, one per pad |
| **TRK 6 KEY** | Blue | A voice (6 s) played like a keyboard, in grains |
| **TRK 7 LOOPER** | Purple | 7 loops (16 s) + pad 8 = **SONG** (one long recording, up to 3 min, played in full) |

The tracks have the colours of the rainbow; a muted track is white. The `TRK` pad of the chosen track is fully lit, that of a track that is playing is half lit, the others are off. The ring of the **VALUE** knob takes the colour of the chosen track (off at volume 0, white if it is muted; white in GLOBAL). While recording, and in GLOBAL during playback, it beats time in three colours: **white**, twice as long, on the first beat of the block; **yellow** on the first beat of the other bars (blue on tracks 2 and 3, orange and yellow); the track's colour on the other beats. It flashes **red** when the output saturates (between the beats, when it is beating time). At the top of the screen, an icon shows the chosen track; the tempo is shown in `GLOBAL`, and elsewhere in large figures for 2 seconds when you change it (`FUNC` + `VALUE`, or `FUNC` + `PLAY` tapped).

---

## 1. NOTE: playing

**What is a note, and how do you play it?** A note is a pad you hit. It has a pitch, a length, a velocity (how hard), and a moment when it starts.

<img src="img/en/layer-note.png" width="420" alt="The NOTE layer's keys: the 8 lower pads, OCTAVE − and +, and TRK for the MIDI menu">

**Try it**: touch `TRK 3` (the piano), then play the 8 lower pads. Press `OCTAVE +` and play again. There are no wrong notes: the pads follow the song's scale.

### Playing the pads

- **The 8 lower pads** play the chosen track and respond to how hard you hit them (instruments: always in the scale, no wrong notes). A pad lights up brightly as its note starts and stays lit while it sounds. The black `OCTAVE − / +` keys change the pads' octave, on the track's screen and in `F8` (on the drums: see steps 17 to 64 of a stretched row).
- **The scale** is chosen in `GLOBAL`, group C (`SCALE` and `NOTE`): it applies to every track. See [GLOBAL](#the-songs-settings).
- **A pad held + `▲ / ▼`** moves its note up or down a semitone (held, it keeps going), **+ `OCTAVE − / +`** by an octave: what the pad plays and the notes already on its row, on this track, in this block (`TRK 2-4` and `KEY`). Only on the track's screen: in `F8`, these keys choose the sound. With the help band off, a pad kept held reminds you of this for a moment at the bottom of the screen. The scale then becomes `CUSTOM`, without changing anything on the other tracks; choosing another scale puts all the pads back on it, returning to `CUSTOM` brings your notes back. To put **one track only** back on the scale: MIDI menu, `A` (NOTES), then `A` held: all its pads come back, and its `PITCH` too (`CLR` held then `OK` does it with all 4 settings; `CLR` + pad, for that pad alone); `FUNC + CLR` undoes. The screen reminds you after each change. Drums, `SPLIT` and `LOOPER`: `▲ / ▼` raises or lowers that sound; `SPLIT` and `LOOPER`: so does `OCTAVE − / +`, by an octave (the notes on its row).
- **An open hi-hat played on its pad** rings over the sequence: the sequence's closed hats do not cut it, only a closed hat played on its pad does. Inside the sequence, each closed hat cuts the open one, as always (also for an open hat recorded with `REC`, from the next round on).
- **ARP** at the bottom of the screen: the track's arpeggio is on, a held note repeats.

### What makes a note

| | What it is | As you play | One placed note | All the track's notes |
|---|---|---|---|---|
| **Pitch** | low or high; on the drums, which sound | the pad, `OCTAVE − / +` | `STEP` held + `▲ / ▼` | `PITCHES` |
| **Length** | how long it lasts | keep the pad pressed | `STEP` held + `◀ / ▶` | `LENGTHS` |
| **Velocity** | soft or loud | hit softer or harder | `STEP` held + `VALUE` | `VELOS` |
| **Moment** | a little before or after its step | | `STEP` held, `A NOTE` page, `NUDGE` | |

The "one placed note" column is explained in [SEQUENCE](#step-held-each-note-on-its-own); the last one, just below.

### The MIDI menu

Touching the track's `TRK` again opens its menus, MIDI first. Nothing here changes the sound itself: only which notes play, when, and how hard.

| Group | Drums | KEY, LOOPER | Bass | Piano, Pad | SPLIT |
|---|---|---|---|---|---|
| **A NOTES** | PITCHES, LENGTHS, VELOS, SWING | PITCHES, LENGTHS, VELOS, PITCH | PITCHES, LENGTHS, VELOS, PITCH | PITCHES, LENGTHS, VELOS, PITCH | PITCHES, LENGTHS, VELOS, PITCH |
| **B VARIATION** (piano, pad: **ARPEGGIO**) | GHOSTS, GAPS, RANDOM, HUMAN | KEY: GHOSTS, GAPS, RANDOM, HUMAN; LOOPER: REVERSE TURN, GAPS, RANDOM, STUTTER TURN | GHOSTS, GAPS, RANDOM, HUMAN | ARPEGGIO, ARP OCTAVE, ARP RATE, HUMAN | GHOSTS, GAPS, RANDOM, HUMAN |
| **C MIDI ECHO** (not on the LOOPER) | TIMES, EVERY, VELO | KEY: TIMES, EVERY, VELO | TIMES, EVERY, VELO | TIMES, EVERY, VELO | TIMES, EVERY, VELO |
| **D CHANS** | CHAN OUT, CHAN IN, CLOCK OUT, CLOCK IN | CHAN OUT, CHAN IN, CLOCK OUT, CLOCK IN | CHAN OUT, CHAN IN, CLOCK OUT, CLOCK IN | CHAN OUT, CHAN IN, CLOCK OUT, CLOCK IN | CHAN OUT, CHAN IN, CLOCK OUT, CLOCK IN |

- `PITCHES`, `LENGTHS` and `VELOS` act on all the notes without erasing anything: `PITCHES` transposes, `LENGTHS` makes every note longer or shorter by a number of steps (0 = as written; `-1/2` = half a step less, `+2` = two steps more: by quarters of a step up to 2, then by whole steps up to 16; a note always keeps at least a quarter of a step; drums and SPLIT, whose sounds play their own length: from -1 to +1), `VELOS` sets the level. These three are not recorded. For a single note: hold its `STEP`.
- `SWING` (drums): the drums' own swing, over the song's (`GLOBAL`, group D). At 0, in the middle, they follow the song; to the right they go towards the tight swing, to the left towards the wide one. Nothing held, the whole kit; with a **pad held**, that sound only (the two add up). Can be recorded per step. The other tracks don't move.
- `PITCH`: like a keyboard's wheel, the notes playing bend up or down (up to 2 semitones); let go, it returns to 0 by itself. With `REC`, the gesture is recorded. It works on `PIANO`, `METAL`, `MARIMBA` and `KALIMBA` too.
- `ARPEGGIO`: OFF, UP, DOWN, UP-DOWN, DOWN-UP or RANDOM. `ARP OCTAVE`: 1 to 3 octaves, spread around the chord (lower and higher notes). `ARP RATE`: the time between two notes, written as it is played, at the song's tempo: `1/2` fully left (a note every two beats), then `1/4.` `1/4` (a new arpeggio starts there, on the beat) `1/8.` `1/8` `1/16` `1/32`. The screen always names the nearest time: `▲` or `▼` says which way to turn; underlined, you are exactly on it. After `1/32`, the last third of the knob (a dot marks where it begins): the name becomes `STRUM` and the value, the gap between two notes; the chord is swept once, as on a guitar, with its own notes only and a short silence between them (80 to 10 milliseconds), then nothing until the next chord. `ARPEGGIO` chooses the direction (UP-DOWN and DOWN-UP: one way, then the other on the next chord), and `ARP OCTAVE`, greyed out, does nothing there. The whole chord at once: `ARPEGGIO` on OFF.
- `VARIATION`: the sequencer varies by itself, never twice the same, without changing the notes you wrote. At 0, everything plays as written; what you play on the pads is never altered. Each setting can be recorded per step (except SPLIT's `RANDOM`).
  - `GHOSTS`: ghost notes, very soft and short, on the empty steps right next to the notes of the same row. On the bass, they wait for the previous note to end.
  - `GAPS`: notes are left out now and then, up to 6 in 10; the first beat of the bar is left out 4 times less often.
  - `RANDOM`: another pad plays instead. Drums: only a sound that already has notes in your beat, of the same family if there is one (hat for hat; snare, clap or rim; tom for tom), never in place of the kick. Bass, KEY: a neighbouring note of the scale. SPLIT: another slice. LOOPER: another loop.
  - `HUMAN`: each note's velocity and length change a little.
  - LOOPER: `REVERSE TURN` and `STUTTER TURN` in place of `GHOSTS` and `HUMAN`. Now and then a loop plays one turn backwards, or one turn that stutters; the further the knob, the more often.
  - Drums: nothing held, the whole kit varies; with a **pad held**, that sound only, and no other pad plays in its place. Its `RANDOM` then changes its pitch and its tone from one hit to the next. The two add up (except `RANDOM`, where each does its own).
- `HUMAN` on a piano or pad sound: the same, with or without an arpeggio. With an arpeggio, past half way, accidents as well: a note skipped, doubled, or played in another octave.
- `MIDI ECHO` (every track but the LOOPER) plays the notes themselves again (the delay repeats the sound): how many `TIMES`, `EVERY` how many steps (from 1 to 16; left of `1 STEP`, a part of a step, for a very tight echo: `1/2 P` to `1/16 P`, which is 8 milliseconds at 120); `VELO`: each repeat is softer than the one before. At 0, the normal fall; to the left the echo dies away faster; to the right, slower, and fully right they stay as loud as the note. The echo comes after what you play: a repeat of a note still sounding is always heard, another note's only if there is room, and never in place of a real note.
- The LOOPER has no group C: a loop's `REVERSE`, `STUTTER` and `SPEED UP` are in the `SYNTH` menu, group `D PLAYBACK`, and its speed follows `PITCHES` (an octave = twice as fast). For a single note: its `STEP` held, `B PLAYBACK` page.
- `CHAN OUT` (OFF, 1-16): each note of the track (sequence, pads, arpeggio, echo) is also sent over MIDI, through the MIDI socket and USB. `CHAN IN` (OFF, 1-16): a MIDI keyboard on that channel plays the track like its pads, and is recorded with `REC`. Drums, SPLIT and LOOPER: notes 36 to 43 (C1 to G1) = the 8 pads; the other tracks play the exact note received.
- `CLOCK OUT` and `CLOCK IN` (from -50 to +50 ms): to line EasyDAW up with another machine, by ear. `CLOCK OUT`: the clock it sends leaves earlier (`+`) or later (`-`) than the sound, for a machine that is slow to respond. `CLOCK IN`: EasyDAW plays earlier (`+`) or later (`-`) than the clock it follows. At 0, the sound falls on the clock. The same for every track and every song, kept on the card.

**What comes next**: the note is sent to the track's sound, layer 2.

---

## 2. SOUND: the instrument

**Which sound plays the note?** An instrument computed live, a drum kit, or a sound recorded with the microphone. Each track has one, and you set it without touching the notes.

<img src="img/en/layer-sound.png" width="420" alt="The SOUND layer's keys: the TRKs for the track and the SYNTH menu, F8 for the instrument">

**Try it**: touch `TRK 3`, then `F8`. Keep a pad held and press `▼`: the pad plays again with each instrument. `OK` takes the one you like.

### Choosing the sound (`F8`, the pencil)

- **Drums**: `▲ / ▼` change the whole kit. Touch a pad: the list of all the sounds for that pad in all the kits, `◀ / ▶` from one family to the next; the sound changes at once. Under the list, `IMPORT A KIT`; beside it, the `SOUND` tab (see [Your own drum sounds](#your-own-drum-sounds)).
- **TRK 2-4**: the list of all the instruments; `▲ / ▼` one by one, `◀ / ▶` from one family to the next, `OK` picks, `OK` again opens its settings (as on a drum sound). **To listen before picking**: keep a pad held while you change with `▲ / ▼` or `◀ / ▶`; the pad plays again with each instrument, whether the music is running or not, and all the pads play it. `OK` takes it; leaving the page without `OK` gives you back the instrument you had, with its settings. Knobs A-D set its `SYNTH` there.
- **Voices**: touching a pad shows its sound: A `VOLUME`, B `START`, C `END`, D `PITCH`; SPLIT: `◀ / ▶` choose a cut. `PITCH` corrects the sound by up to 4 semitones down or up, more finely near the middle.
- **`F8` held**: the song's recorded sounds: `▲ / ▼` choose (when stopped, you hear it), `OK` opens its settings, `CLR` deletes it (after a question).

**Tracks 2, 3 and 4 are interchangeable**: each can take any instrument. Changing instruments keeps the track's notes and effects; the instrument's own settings (`SYNTH` menu) start again as it was made.

### The instruments

- **Basses** (one note at a time): `BASS`, `ACID`, `SOFT`, `PLUCK`, `UPRIGHT` (`BOW`: from a slow bow to the plucked string), `TUBA`.
- **Pianos** (8 notes at a time): `PIANO`, `RHODES`, `CIMBALOM`, `METAL`, `MARIMBA`, `KALIMBA`, `GUITAR`. `PIANO` is a felted grand: soft and dark when played softly, more open when played hard, with its wooden case in stereo.
- **Pads** (6 notes at a time): `PAD`, `STRINGS`, `CELLO`, `ORGAN`, `CHOIR`, `FLUTE`, `SHAKU`, `CLARINET`, `OBOE`, `SAX`.
- Playing the same note again doesn't fill the machine up: each note takes 2 voices at most on `SPLIT` and `KEY` (the new one, and the end of the one before), a single one on the other tracks.
- **Your hand comes first**: on the pianos, the pads and the voices, a note played on a pad (or a MIDI keyboard) always sounds. If there is no room left, a note from the sequencer or the echo gives way, never one you are holding. While you play a piano or a pad sound by hand, and for 4 seconds after, the notes already recorded on that track give way sooner: beyond 5 notes in all on a piano, 3 on a pad sound. Yours keep all the room, and the other tracks don't change.

### The three 8-bit instruments

At the end of the list, one per family (`8B BASS`, `8B PIANO`, `8B PAD`): one 8-bit synthesis, the same 16 knobs in the same places, only the starting point changes (a round bass, a short percussive piano, a pad with two oscillators). From an old console's blip to sculpted textures:

- **A TIMBRE**: `BITS` (from 8 bits to 1: the grit, and the volume in steps), `RESONANCE`, `DIRTY SUB` (a square an octave below, through the same bits), `OCTAVE +`.
- **B MOTION**: `VIBRATO`, `CHIP ARP` (the chord played very fast in a single voice: OFF, OCTAVE, MAJOR, MINOR or FIFTHS), `LOGIC` (a 2nd oscillator added, then mixed bit by bit), `RATIO` (its pitch: unison, fifth, octave... or out of tune in between).
- **C ENVELOPE**: `ATTACK`, `RELEASE`, `SUSTAIN` (the level while the key is held: 0 a blip, at the end an organ), `SWEEP` (a filter that closes on each note).
- **D WAVE**: `SHAPE` (triangle, square, then console noise), `BLIP` (a jump in pitch at the attack, the "pew"), `WIDTH` (the pulse gets thinner, the triangle goes towards a sawtooth), `RATE` (right, 24 kHz, clean; to the left, down to 500 Hz: the aliasing).

### The SYNTH menu

On the drums, it sets the whole kit, over each sound's own settings (shown as `+10`, `-5`: the differences between the sounds stay); with a **pad held**, that sound only. `RING NOTE` then goes up or down as many notes of the scale on every sound. A setting shared by several instruments is always in the same place; the remaining places hold what is specific to each.

| Group | Drums | Bass | Piano | Pad | SPLIT | KEY | LOOPER |
|---|---|---|---|---|---|---|---|
| **A TIMBRE** | SND TIMBRE, NOISE MIX, VARIATION, FILTER | CUTOFF, RESONANCE, SUB, OCTAVE + | BRIGHT, INHARMONIC, SUB, OCTAVE + | BRIGHT, RESONANCE, SUB, OCTAVE + | ROBOT, ROBOT VOX, START, END | UNISON, SPREAD, START, END | ROBOT, ROBOT VOX, START, END |
| **B MOTION** | FLANGER, FLANGE TIME, RING, RING NOTE | VIBRATO, SYNC, WAH, SWEEP | VIBRATO, TONE, TREMOLO, TREM RATE | VIBRATO, VIB DELAY, WAVE, WAVE RATE | VIBRATO, VIB DELAY, TREMOLO, TREM RATE | REVERSE, VARIATION, TREMOLO, TREM RATE | VIBRATO, VIB DELAY, TREMOLO, TREM RATE |
| **C ENVELOPE** | CLICK ATTACK, TENSION, ENVELOPE, SUSTAIN | ATTACK, RELEASE, SLAP, GLIDE | ATTACK, RELEASE, DECAY, HARDNESS | ATTACK, RELEASE, PARTIALS, HARDNESS | ATTACK, RELEASE, SCRATCH, PITCH DROP | ATTACK, RELEASE, SCRATCH, GLIDE | ATTACK, RELEASE, SCRATCH, TAPE STOP |
| **D WAVE** (SPLIT, LOOPER: **PLAYBACK**; KEY: **GRAIN**) | SHAPE, SND DIST, SND CRUNCH, WRECK | SHAPE, OSC DIST, PULSE WIDTH, DETUNE | HAMMER, BODY, SUSTAIN, DETUNE | BREATH, VOWEL, EVOLVE, DETUNE | REVERSE, VARIATION, STUTTER, SPEED UP | GRAINS, GRAIN SIZE, CLOUD, CLOUD TUNE | REVERSE, STUT ENV, STUTTER, SPEED UP |

#### The whole track, or a single pad

- On `SPLIT`, `KEY` and `LOOPER`, a **pad held** + a knob turned = that pad only; nothing held = the whole track (except `START` and `END` on `SPLIT` and the `LOOPER`, and `REVERSE` on `SPLIT`: the last pad touched, because each pad has its own sound). Each pad can have its own:
  - on all three: `REVERSE`, `START`, `END`, `ATTACK` and `RELEASE`;
  - `SPLIT`: `ROBOT`, `ROBOT VOX`, `PITCH DROP`, `VARIATION`, `STUTTER` and `SPEED UP`;
  - `KEY`: `GRAINS`, `GRAIN SIZE`, `CLOUD`, `CLOUD TUNE`, `GLIDE` and `VARIATION`;
  - `LOOPER`: `ROBOT`, `ROBOT VOX`, `TAPE STOP`, `STUTTER`, `STUT ENV` and `SPEED UP`.
- With a **pad held**, the top of the screen says what you are setting: the pad's name (`F 1`, `PART 3`, `LOOP 2`) and `THIS PAD`, followed by the letters of the knobs that set this pad when not all four do (`THIS PAD: C, D`), or the track's name and `WHOLE TRACK`. When you then turn the track's setting, each pad keeps its offset. With the pad held, keeping a finger on the knob gives it the track's setting back.

#### Drums

- `SHAPE` squares the sound off, from round to 8-bit, without making it louder (on the `BLIP` kit's sounds, already square, it rounds them).
- `SUSTAIN` keeps the hit at its loudest, up to half a second, before it dies away: a kick becomes a bass. It holds the sound's note; the noise is held only on sounds that are nothing but noise, such as the hi-hat.
- `TENSION` tightens the skin to the right, slackens it to the left, without softening the hit. Kicks and toms: the note of the body alone, a semitone per notch, two octaves at most (to tune it to the bass without touching the hit). Snare, from the hit on: drier and choked to the right, almost a rim shot; lower and longer to the left. Hats, cymbals and claps: higher and shorter to the right, darker and more open to the left.
- On a sound of your own, recorded or imported, the same knobs do the same thing with what is in the sound: see [Your own drum sounds](#your-own-drum-sounds).
- `RING` multiplies the sound by a note, from a bell's ringing to a robot's voice; `RING NOTE` chooses that note in the song's scale, over 5 octaves (recorded step by step, it makes the sound play a small melody). The sound's lows stay intact.
- `SND DIST`: an overdrive pedal, gentle, that keeps the lows clean.

#### Basses

- `BASS`, `ACID`, `SOFT`, `PLUCK`: `CUTOFF` opens the bass's filter and `RESONANCE`, right beside it, makes it whistle. `UPRIGHT` and `TUBA` don't have that filter: the knob is called `BRIGHT` there and makes the sound clearer.
- `BOW` (`CELLO` in the place of `PARTIALS`, `UPRIGHT` in the place of `SLAP`) = the speed of the bow, from one note to the next. To the left, a slow stroke whose rub covers the change of note; in the middle, a quick bow; to the right, the finger alone, clean. On `UPRIGHT`, the finger is at three quarters and the end of the range plucks the string: that is where it starts.
- `SLAP` = the note's attack, a little distorted. The higher, the stronger and longer it is, never more than a few hundredths of a second; the lows stay clean, and at 0 it does nothing. On `TUBA`, the breath of the start.
- `WAH` and `SWEEP` start in the middle (`WAH` in the middle: nothing). `WAH` to the right: each note starts bright, the filter up high, then it comes down; to the left, it starts low and opens. `SWEEP` = how long the move lasts, from 15 thousandths of a second in the middle to a quarter of a second at either end; to the left, it goes the other way. A song made before keeps its `WAH`.
- `OSC DIST` = a tube bass amplifier. The bass stays whole and clean, a growl in the mids is added to it. `DIST` (TRACK) = an overdrive pedal, the lows stay clean.
- `SUB` (on the pianos and pads too) adds the same note one octave lower; `OCTAVE +` adds the octave above, with a grain that comes in with the knob.
- `VIBRATO`: the note starts straight, then it eases in; `VIB DELAY` brings it in later still.
- `SYNC` (basses): a second wave, higher and higher; its volume stays put and the note itself stays under it.

#### Pianos

- `BRIGHT`: in the middle, the instrument as it is made; clearer to the right, darker to the left.
- `HAMMER` = the strike (on `GUITAR`: the finger, then a pick, then a **bow** that keeps the string sounding); `BODY` = a wooden box that resonates.
- `SUSTAIN` = fully right, the note rings in full; to the left it is muffled, the highs first. `TONE` = fully right, the whole sound; to the left, duller.
- `RELEASE` says how long the note rings once let go: a muted string on the left, one that rings for several seconds on the right. `DECAY` makes the held note last too.
- `CIMBALOM`: two strings struck by a mallet. `HARDNESS` = from felt to wood; `HAMMER` = nearer the bridge, brighter; `INHARMONIC` puts the two strings out of tune; `BODY` = the wooden box.
- `METAL`: struck metal. `INHARMONIC` changes the piece of metal: a xylophone bar (0), a tubular bell (around 42), a bell (around 85), then a plate close to a gong (127). `HARDNESS` = a harder mallet; `HAMMER` = the sound of the strike itself; `BODY` = a wooden box; `SUSTAIN` to the left muffles it; `ATTACK` makes it sing as if bowed. Released, the note still rings a little (`RELEASE`, `DECAY`: longer).

#### Pads

- `BREATH` = air in the sound.
- `VOWEL` = the sound "speaks"; on `CHOIR`, it chooses the vowel sung, from A to E, I, O then U, like a talking filter (worth recording step by step).
- `EVOLVE` = the sound changes slowly by itself.
- `VIBRATO` is the only one to move the pitch: on winds and strings it widens the instrument's own vibrato. `WAVE` makes the level and the brightness swell and sink together, at the speed of `WAVE RATE`.
- `PARTIALS`: each note's harmonics come up, the octave first, then the next ones, at about the same level. A flute jumps to its octave, as when blown too hard; all the way up, the sound turns dirty.
- `BOW` (`CELLO`, in the place of `PARTIALS`): see [Basses](#basses), the same setting as on `UPRIGHT`.
- `FLUTE`, `SHAKU`, `CLARINET`, `OBOE`, `SAX`: **notes that follow each other are slurred**, as if played in one breath. The pitch moves from one note to the next without a new attack; the same note twice in a row is parted by a light tongue. To slur two notes in the sequencer, the first must last until the next one; after a silence, the attack is whole. Chords, the arpeggio and the MIDI echo are not slurred.
- `SHAKU`: a breathy flute. You hear the air as each note starts, and its slow vibrato comes in late. `CHOIR`: several voices that rise gently; `ATTACK` says how long they take.

#### Voices: SPLIT, KEY, LOOPER

- `REVERSE`: the sound played backwards, on to the right, off to the left.
- `GLIDE` (KEY): the note starts from the previous one.
- `PITCH DROP` (SPLIT): 0 in the middle; to the right, the sound starts higher and falls to its note; to the left, it starts lower and rises.
- `VARIATION`: each hit a little different (start, pitch, velocity).
- `SCRATCH`: a hand on the record. Turning left pulls the playhead back, right pushes it forward; with the hand still, the record stops. Slowly, the scratch is low; quickly, it is high. Let go for a quarter of a second, the knob returns to 0 and the sound goes on; a LOOPER loop picks up exactly in time. With `REC`, the gesture is recorded, one position per step: it plays back a little less finely. With `GRAINS`, the hand turns the sound as you hear it, grains and all, forward and backward.
- `TREMOLO` = the volume goes up and down; `TREM RATE` fully left = a slow random drift, then a real tremolo, up to a crackle (40 times a second).
- KEY: `UNISON` = the same voice doubled, slightly late and out of tune (a choir, a pad); `SPREAD` = by how much.
- `ROBOT VOX`: the robot's pitch, lower to the left of the middle, higher to the right.
- `STUTTER`: the part of the sound that goes round, `1/2` to `1/32`.
- `SPEED UP` (SPLIT, LOOPER): 0 in the middle, the stutter stays even; to the right, it starts slow and speeds up, like a bouncing ball; to the left, it starts fast and slows down.
- `TAPE STOP` (LOOPER): when the loop is let go, it slows and sinks to a stop, like a tape machine switched off; the further the knob is turned, the longer it takes.
- `RELEASE`: on `SPLIT`, the sound goes on past its end while fading (0: it stops dead); on `KEY` and `LOOPER`, a released sound fades out gently.

### Recording a sound with the microphone

The built-in microphone only works with headphones plugged in; otherwise, use a microphone on INPUT R.

- **Drums**: hold `REC`, then touch the pad that will take the sound (2.5 s). On that screen, `CLR` = put the pad's factory sound back.
- **SPLIT, KEY**: pad held + `REC` (or `REC` held) records the voice (6 s).
- **LOOPER**: pad held + `REC` records its loop; while the music plays, see [below](#looper-stacking-loops-over-the-music). `CLR` + pad deletes its loop and its steps, after a question (`FUNC + CLR` brings it back); the same in `F8`, the list of the 8 loops: `▲ / ▼` choose, `CLR` deletes, `OK` opens its settings. A loop that only plays in another bar says so at the bottom of the screen (`PLAYS IN BAR 2`), as does a muted loop or one with no step. The tracks of an exported song, or a folder of WAVs, can also go on its pads (see [SONGS](#7-songs-the-sd-card)). Pad 8 = **SONG**: pad 8 + `REC`, and `REC` again to finish.
- **The start and the end** find their own place: the hesitation after `REC`, the silence at the end and the small knocks of the hand are not played. On `KEY` nothing is lost: `START` and `END` are set around the sound, just turn them to get the rest back. On the `LOOPER`, with the music stopped, the loop starts at the first sound; while the music plays, it stays on the bar, silence included.
- **The level**: during the take, a bar shows it, with a line where the loudest sounds should reach. The screen says `TURN GAIN DOWN` if it clips, `TURN GAIN UP` if it is too low, and an arrow points to the small `GAIN` knob to turn on the unit: the built-in microphone's, or INPUT R's.
- Very low rumble (a hand on the unit) is removed from the built-in microphone. A microphone or an instrument on INPUT R keeps its lows.
- **The room's hiss** is lowered automatically between sounds (SPLIT, KEY, LOOPER, layers included): stacking loops adds almost no hiss. It is not removed from under the voice.

### LOOPER: stacking loops over the music

The music plays, and you add loops one after the other.

- `REC`, then touch an empty pad: the screen counts down (`IN 3`), the take starts on the first beat of the bar. A pad touched just after that beat still counts for that bar.
- `REC` again: done. The loop goes round by itself from the next bar, over 1, 2 or 4 bars (the track gets longer if needed). Pressed too early, the bar is finished; a little too late, the bar before was the last one. If you do nothing, it stops at 4 bars (16 seconds at most).
- Touch another empty pad instead of `REC`: the next loop follows on, without an empty bar.
- Touch a full pad (or the one being recorded): **a layer on top**, round after round, until `REC` or another pad. What you add is heard on the next round. Not on a loop whose pitch, `START`, `END` or `REVERSE` you changed, nor one that is stretched or transposed, nor at a tempo other than its own (the screen says so).
- `FUNC + CLR` removes the last take or the last layer, `FUNC + OK` puts it back. One take back only: for older ones, only the notes come back.
- Pad held + `STOP` mutes a loop, pad held + `PLAY` brings it back: it kept going round silently, so it comes back exactly in place. The same for the whole track. Touching the pad of a loop that is playing chooses it without restarting it.
- `STOP` during a take keeps it, in whole bars.
- **LOOPER, the tempo**: a recorded loop then follows the song's tempo, faster and higher, like a vinyl record. To avoid that: `F8`, `STRETCH` tab, knob D, `FOLLOW BPM` on `NO`. A recording loaded from the card, or a loop from an older song, starts on `NO`.

### LOOPER: the cassette

Less precise, more playful. `F8`, then the key under the `TAPE` tab. The usual LOOPER does not change: it is `MODE NORMAL`.

- A `MODE`: `ON BARS`, the loops go round on the bars; `FREE`, the tape's speed is in your hand. B `BARS`: 1, 2 or 4, the length of a new loop (a longer loop keeps its own).
- **Holding a pad records** over what it had, without `REC`; let go, and it plays. Stopped, the music starts with the pad. A very short press, or silence, changes nothing. `FUNC + CLR`: undoes the take. `CLR`: empties the chosen pad's loop.
- C `KEEP`: how much of the old sound stays under the new one. At 0 it is replaced, as on a cassette; fully up, the takes stack. The loop gets no louder for it: the new take goes in at the first one's level, and the whole stays as loud as the louder of the two.
- D `SPEED` (in `FREE`): one notch = one semitone, two octaves each way; slow and low on the left, normal in the middle, fast and high on the right. One speed for the 8 pads, for playing and for recording: what is recorded slowly comes out higher at the normal speed. It changes at once, gliding like a motor, even during a take.
- On the pads' screen, each line is a tape with its playhead. Knobs A-D: `FILTER`, `VIBRATO`, `KEEP`, and `SCRATCH` in `ON BARS` or `TAPE SPEED` in `FREE`. With `REC`, moves on these knobs are recorded.
- In `FREE`, the loops no longer follow the tempo or the steps, and `SCRATCH` moves already recorded on the LOOPER fall silent; they come back in `ON BARS` or `NORMAL`, where each loop goes back to its bar.
- No cassette on a stretched pad (`STRETCH`), an exported track or `SONG`.

### Your own drum sounds

Each drum pad can play a sound of your own: recorded with the microphone (hold `REC`, then the pad) or a WAV file from the card.

<img src="img/en/own-drum-sounds.png" width="560" alt="The SOUND tab of a drum sound, and the files of a kit to import">

**Importing a kit**, with the music stopped:

- On the computer, put one folder of WAVs per kit in `ENAGA/DATA/EASYDAW/KITS/` (made the first time the import is opened).
- `F8`, go down below the list of kits to `IMPORT A KIT`, `OK`: the folders, with how many WAVs are inside. `OK` opens, `CLR` goes back.
- At the top of the list, `ALL 8 ON THE 8 PADS`: `OK` puts one file on each pad, in the order of their names. With fewer than 8 files, the other pads keep their sound.
- Or a single file: touch the pad that will take it, choose the file with `▲ / ▼` (you hear it), `OK`.
- WAV mono or stereo (made mono), 16 or 24 bits, 44.1 or 48 kHz. **2.5 seconds at most**: a longer file is cut with a fade, and the screen says so (`CUT`). The silence at the start and the end is removed. A kit's sounds keep their differences in volume.
- The sounds are copied into the song: the folder can then change or go. Replacing a recorded sound asks first, as it does not come back.

**The `SOUND` tab** (`F8`, then the key under the screen): touch a pad, then A `VOLUME`, B `START`, C `END`, D `PITCH`. `START` and `END` choose the part that plays; they are recorded on the steps like the other settings. On one of the kit's sounds, only `VOLUME` and `PITCH` act.

**In `SYNTH`**, every knob acts on a sound of your own; at 0, it plays as it is:

| Knob | To the left | To the right |
|---|---|---|
| `SND TIMBRE` | darker | brighter, with harmonics, at the same volume |
| `NOISE MIX` | takes away the hiss and the highs above 1.5 kHz | adds a hiss that follows the sound's volume |
| `CLICK ATTACK` | softens the attack | strengthens it |
| `TENSION` | slacker: the body lower, or longer | tighter: higher, or choked and dry |
| `SHAPE`, `SND DIST` | | squarer; more saturated |
| `SUSTAIN` | | holds the sound in a loop, half a second at most |

`CLR` in the `INSTR` tab takes your sounds off (the touched pad's, otherwise all 8), after a question: the kit's come back. Changing the kit does not take them off.

### Stretching and transposing a recorded sound

On the drums, `SPLIT`, `KEY` and the `LOOPER`: `F8`, then the key under the `STRETCH` tab, at the bottom of the screen. On the drums, first touch the sound's pad. You turn, the sound is worked out, and you hear it straight away if the music is stopped (`OK`: again). While the music plays, the old sound goes on, and the new one replaces it when it is ready.

- A `TIME STRETCH`: the length, from 25 to 400 %, without changing the pitch (16 seconds at most). B `PITCH SHIFT`: the pitch, from -24 to +24 semitones, without changing the length.
- C `MODE`: three ways of doing it, each clean or dirty. `HITS`, for drums: `CLEAN` copies each hit as it is and only stretches the silences, `DIRTY` also stretches what rings. `HELD`, for chords and long notes: `CLEAN` keeps the attacks and lengthens the note, `DIRTY` turns it into a pad with grains. `VOX`, for a voice or an instrument playing one note at a time: `CLEAN` stays natural, `DIRTY` puts the note on the nearest semitone (autotune), changes the timbre, saturates and stumbles, more and more as you push the settings.
- ◀ / ▶ `FIT`: stretch to the beat. Each press takes the next length up or down that fits the song's tempo: 1/4, 1/2, 1 or 2 beats, 1, 2, 4 or 8 bars, between 25 and 400 %. The pitch does not change. On the `LOOPER` and `KEY`, it is the part between the chosen pad's `START` and `END` that fits (a silence cut off there does not count); elsewhere, the whole sound. If the tempo changes afterwards, the screen shows `REDO IT`: one press fits it again. On the LOOPER with `FOLLOW BPM` on `YES`, the fitted loop then follows the tempo like a vinyl record.
- A bar shows how far the work has got. It goes faster when the music is stopped.
- The original recording is never touched: each result is made from it again. `CLR` or a knob held: that setting's default. `CLR` held: all of them. A new recording on that pad starts from the defaults; on the LOOPER, `FUNC + CLR` brings the previous take back with its own.
- These settings apply to the whole sound: they are not recorded step by step. They are kept with the song, written to the card once the music is stopped. On a pad playing a long WAV (export, folder), they do nothing.

**What comes next**: the note has a sound. The `STEP` keys can now repeat it: that is layer 3.

---

## 3. SEQUENCE: repeating

**How do the notes repeat, bar after bar?** You place notes on 16 steps, the `STEP` keys. `PLAY` plays them round and round. To go further than 16 steps, you add bars.

<img src="img/en/layer-sequence.png" width="420" alt="The SEQUENCE layer's keys: the 16 STEP keys, the up and down arrows, and the 2 keys under the screen">

**Try it**, in an empty song: touch `TRK 1` (the drums), then pad 1. Press `STEP` 1, 5, 9 and 13, then `PLAY`: the kick marks the four beats.

### Placing notes

- **`▲ / ▼`** choose the row (a sound, or a note) without playing. Touching a pad also chooses its row. **`STEP 1-16`** add or remove the row's note on that step.
- **`◀ / ▶`** jump to the note before or after, in time: the row, the bar and the octave page follow (a chord: from the lowest to the highest; after the last one, the first). The chosen note is framed, its `STEP` blinks, and `A-D` set its pitch, length, velocity and nudge, written at the bottom. When stopped, you hear it. Another key or a pad lets go of it.
- **The octave pages** (bass, piano, pad sounds and `KEY`): `OCTAVE − / +` also changes the sequence's page. There are 5, one per octave; at the bottom right, the octave's number between the two keys that change it, and a small ladder, say which one is shown. All the pages play together, and you only edit the one you see. So a single row can hold a drone on one page and short notes two octaves higher, each with its own length and velocity.
  - On the bass and `KEY`, a row keeps a single note a step (the bass: a single one for the whole step). Putting one replaces the one from another octave. A note whose `PITCH` goes past an octave changes page, and the screen follows it.
  - On `SPLIT`, no pages: the number shown is the pads' octave. On the `LOOPER`, `OCTAVE` changes the pads' speed: it stays on the screen (`X1/4` to `X4`) as long as it isn't the normal one.
  - On the screen, a line above a step: another note, one page higher; two lines: two pages higher or more. Below, the same downwards. The lines show the nearest note.
  - The 16 `STEP` keys: green = a note on this page, yellow = another octave also plays on this step, very dim yellow = a note, but on another page.
  - `CLR` once clears the row on the page shown; `CLR` held, all the notes shown (after a question). The other pages keep theirs.
- **Pausing a single note**: pad held + `STOP` pauses it; pad held + `PLAY` brings it back (in `GLOBAL` too); `PLAY` alone brings everything back.

### `STEP` held: each note on its own

![STEP held, ROW page: STEP, STRETCH, SHIFT, MIRROR](img/en/step-row.png)

Hold a `STEP`: the sequence stays on screen, the held step is framed and the title says `EDIT`. Straight away:

- **`▲ / ▼`** move the note up or down a semitone (held, it keeps going), as with a pad held; **`◀ / ▶` = its length** (one step per press); **`VALUE` turned = its velocity**. You see the note get longer or brighter; a note whose pitch was changed carries **a small arrow**, up or down, even once the `STEP` is let go, and its real name is written next to `NOTE` (and `PITCH` when you choose it with `◀ / ▶`).
- **A note's `GATE` (its length) is written in steps**, up to 64: 4 bars (bass, piano, pad sounds, `KEY`, `LOOPER`). Under one step, the bass goes by quarters and the piano by halves. If the note gets longer than the track's loop, the track goes to 2 or 4 bars when you let go: the other notes are repeated there, the long one goes on. Its line shows on the following bars too, until the next note of the same row. The bass plays one note at a time: the next one stops the long one. Drums and `SPLIT`: `GATE` shortens or lengthens the sound, 16 = all of it.
- **`OCTAVE − / +` = the note one octave lower or higher**, with its length and velocity. Bass, piano, pad sounds and `KEY`: the page follows it. Piano and pad sounds: if there is already a note there, nothing moves and the screen says so. Bass and voices: 2 octaves at most each way.
- **Turning A-D without pressing**: that knob's setting (the starting one, or the one put there with `FUNC` + knob) goes up or down **on this note only**, from -100 % to +100 % of its range, until the track's next note. The setting itself does not move. It belongs to the knob: put something else on A, and A's modulation drives that new setting. `STEP` held + `CLR` clears it.
- **Pressing a letter** opens its page (its name shows in the title), then knobs A-D set it:

| Page | A | B | C | D |
|---|---|---|---|---|
| **A NOTE** (drums, bass, piano, pad) | `PITCH` | `GATE` (its length) | `VELO` | `NUDGE` (the note starts up to half a step early or late) |
| **A NOTE** (SPLIT, KEY, LOOPER) | `PITCH` | `NUDGE` | `START` (where it begins to read its sound) | `END` |
| **B REPEAT** (drums, bass, piano, pad, SPLIT) | `ROLL` (number of hits) | `GATE` (over how many steps) | `SLOPE` (the hits fade or rise) | `SPEED` (the hits get closer to the right, further apart to the left, like a bouncing ball; 0 = even; `ROLL` first) |
| **B TEXTURE** (KEY: what this note takes in the sound) | `GRAIN` | `CLOUD` (`GRAIN` first) | `BLUR` | `REV` |
| **B PLAYBACK** (LOOPER: how its loop is read) | `SPEED` (`X1/4` to `X4`) | `REV` | `STUT` | `ROBOT` |
| **C ROW** (the row, in this bar) | `STEP` (a shorter row goes round on its own: polyrhythm) | `STRETCH` (the row fitted to the bar, up to 32 steps, 64 on the drums; 12 = triplets) | `SHIFT` (one step per detent; what goes out comes back on the other side) | `MIRROR` (the last step becomes the first) |
| **D BAR** (all the rows) | `TRANSPOSE` (by one note of the scale; drums and voices: the sounds change rows) | `UP/DOWN` (the highest note becomes the lowest) | `SHIFT` (as in ROW) | `MIRROR` (in time, as in ROW) |

**A step, a row or the whole bar**: the same keys set what the screen frames. With no page open, and in `A NOTE` and `B REPEAT`, `▲ / ▼`, `◀ / ▶`, `OCTAVE` and `VALUE` set the step held. In `C ROW`, the whole row shown; in `D BAR`, every note of the bar shown, those of the other octave pages too. The pitch moves for all the notes or for none (`TOO HIGH`, `TOO LOW`); length and velocity keep their differences for as long as you hold the `STEP`. The help band says `ALL THE ROW` or `ALL THE BAR`.

Let go of the `STEP`: done. `CLR` while you hold it (or the other way round) clears the step's settings, with what was turned on A-D for it, or only the 4 of the page open. The note stays, and so do the track's automations; in `C ROW` or `D BAR`, those of the whole row or bar, after a question. `FUNC + CLR` undoes it. In a chord, only the note on the chosen row changes.

**An empty `STEP` held**: if the chosen row has no note on that step but another row shown has one, that note is the one you set; with several, the nearest, below first. Let go, and the chosen row comes back. A short press still places a note on the chosen row.

### Recording what you play

`REC` (lit) then `PLAY`: the pads you play and the knobs you turn are recorded on the steps (a small icon next to a setting that moves by itself). Without `REC`, turning a knob that moves clears its movements (the automations' icon, then `CLEARED`). To remove them without changing the setting: hold `CLR` and turn that knob. All the song's automations are on the [AUTOMATIONS](#the-automations-screen-f7-held) screen. Every setting can be recorded, except mute / solo, the MIDI channels and `PITCHES`, `LENGTHS`, `VELOS` in the MIDI menu.

### Bars in a row

- **The 2 keys under the screen** change bar (16 steps per bar, 1 to 4 bars): at the bottom of the screen, an arrow above each of them, and `BAR` with the 4 numbers in between as tabs (the bar shown in white, those that play in grey, those that don't exist with no background; when shown, just a frame). On the empty page after the last bar, **`OK`** adds a bar; on the last one, `OK` removes it.
- **Each track has its own length**: a one-bar drum beat goes round four times while a bass line plays its four bars.
- **Copy / paste / duplicate**: `FUNC + ▲` copies the bar shown, `FUNC + ▼` pastes it on another bar of the track. `FUNC + ▶` duplicates the bar shown onto the next one (the track gets longer if needed) and shows it: press again to go on; `FUNC + ◀` duplicates it onto the previous one. `FUNC` with the 2 keys under the screen does the same: left before, right after.
- The bars of all the tracks make a **block**, as long as its longest track. A song has up to 4 blocks: see [GLOBAL](#the-4-blocks).

### Playing with other machines

- **EasyDAW leads**: in Enaga's `SETTINGS`, `CLOCK OUT` on `ON` (MIDI, socket or USB); the SYNC socket always sends (2 pulses per beat), unless `SYNC OUT` is off.
- **EasyDAW follows**: `CLOCK SRC` on `MIDI` or `SYNC`. The other machine starts, stops and sets the tempo: here, `PLAY` and the tempo change nothing, and `STOP` only ends recording. The very first note comes about 40 ms after the other machine, then everything is in time.

**What comes next**: the sequence plays the sound, and the sound goes through its track's effects, layer 4.

---

## 4. TRACK: the track's effects

**What happens to the sound next?** It goes through its track's effects, then its volume. The menu is **the same on all 7 tracks**.

<img src="img/en/layer-track.png" width="420" alt="The TRACK layer's keys: the TRKs for the TRACK menu, VALUE for the volume">

**Try it**: touch `TRK 3`, then `TRK 3` again until the `TRACK` menu. Press `B` (SPACE), turn `A` (`> REVERB`) to the right and play a pad.

### The TRACK menu

| Group | A | B | C | D |
|---|---|---|---|---|
| **A FILTER** | FILTER | ENVELOPE | TYPE | RESO |
| **B SPACE** | > REVERB (voices: BLUR) | > DELAY | FLANGER | WIDTH |
| **C DYNAMICS** | COMPRESS | PUMP (drums: PUNCH) | CHOP | AUTOPAN |
| **D DIRT** | CRUNCH | CRUSH | DIST | LOFI |

- **FILTER**: in the manner of an analog filter. `ENVELOPE` in the middle = nothing; to the right each note opens the filter then it closes again, to the left the opposite. `TYPE` = LP24 (cuts the highs), BP12 (keeps the middle), HP24 (cuts the lows). `RESO` = the peak that sings (above 100 it sings by itself).
- **SPACE**: `> REVERB` and `> DELAY` send the sound to the song's reverb and delay (set in `GLOBAL`, group B). `BLUR` is the voices' own effect: a cloud right after the voice, inside the track (it goes through its effects). Drums with no pad held: these two set the whole kit on top of each sound (shown as `+3`, `-5`). `FLANGER`: 0 in the middle; to the right, a full whistle that rises; to the left, the same sweep but hollow, with less bass. The same for each drum's own (`SYNTH`, group B).
- **DYNAMICS**: `COMPRESS`: 0 in the middle; to the right, it brings loud and soft closer; to the left, it takes them further apart (an expander): the attacks stay, the tails, the breath and the room go down (the `PIANO`'s wooden body rings after it, and stays). `PUMP`: 0 in the middle; to the right, the track dips at each kick then comes back up. Up to half way it is discreet, deeper when the kick is louder: for a clean mix. From half way to the end the dip gets deep, the same for a soft kick or a loud one, and it comes back in time with the tempo. To the left, the opposite, it only opens while the kick sounds (all the way, silent without drums). `PUNCH` (drums): to the right the attacks snap, to the left they soften (brushes). `CHOP` = the sound restarts in rhythm (half, quarter, eighth, sixteenth, 1/32, and the triplets `1/4 T`, `1/8 T`, `1/16 T`, placed between them by speed): in the middle, nothing; to the right, on the beat; to the left, off the beat; the further from the middle, the faster. The name under the knob says which side you are on. `AUTOPAN` = the sound goes from left to right and back.
- **DIRT**: `LOFI` = a cassette up to the middle, a small radio beyond. `CRUNCH` = a guitar fuzz pedal: the lows stay clean, the rest is pushed hard, at the same volume (on the drums, `WRECK` chokes it like a dying battery).

### The whole track, or a single sound

- **Drums**: the same rule in every menu and on A-D: a `STEP` held = that step, a **pad held** = that sound only, nothing held = the whole kit (over what each sound has of its own). At the top of the screen, the sound's name when you set a single sound, the kit's when you set all the drums. In an open menu (A-D), touching a pad chooses its sound, and it **stays chosen** once let go: play it again as often as you like while you set it; another pad goes to that sound, `TRK 1` back to the whole kit, and a menu always opens on the kit. In the pencil (`F8`), the same.
- **KEY**: turned with no pad held, `START` and `END` move on all the pads at once and each keeps its offset; `REVERSE` sets every pad the same.
- The other settings (`UNISON`, `TREMOLO`, `SCRATCH`, all of `TRACK`'s) apply to the whole track. If you turn one with a pad held, the screen says so: `WHOLE TRACK`.

### The track's mix (`VALUE`)

`VALUE` turned = the track's volume (the bar at the top follows it, and its number shows while you turn); pressed, `VOLUME`, `PAN`, `LOW`, `HIGH` on A-D (pressed again: back). The overall volume is the unit's VOLUME knob.

### Muting a track

- In `GLOBAL`, and in a set that plays, touching a `TRK` then letting go mutes the track (or brings it back), during a solo too. Everything is decided as you let go.
- **Solo**, the same on every screen, a menu open or not (except a stopped set and the list of takes, where `TRK` does something else): holding a `TRK` alone (the screen says `LET GO: SOLO`), then letting go = **SOLO**: all the other tracks are muted, and that one is heard, even if it was muted. So a solo is simply a mute of the others. Holding that `TRK` again takes it off: the mutes from before the solo come back, as they were. Holding another `TRK`: you hear only that one. To hear one more track during a solo, unmute it as usual (`TRK` + `PLAY`, or touch its `TRK` in `GLOBAL`). Nothing else shows it but the muted tracks: crossed out in `GLOBAL`, white `TRK`s, empty squares at the top of the screen.
- **Holding a `TRK` to play never solos it**: once a pad, a knob or another key is used while it is held, letting go changes no track, however long it was held. In `GLOBAL` and in a set that plays, a knob or a pad then chooses that track, as `▲ / ▼` do. A knob already turning as you touch the `TRK` keeps what it sets, and the `TRK` mutes all the same.
- In a menu, the solo does not close it: you adjust the track while hearing it alone.
- **From any screen**: `TRK` held + `STOP` mutes that track, `TRK` + `PLAY` brings it back (you stay where you are). In a set that plays, the same as `TRK` touched: the set cuts the track, the song does not change; stopped, on a set's grid, there is nothing to mute. As long as a `TRK` is held, `STOP` never stops the music: where `TRK` does something else (a `STEP` held in a set, a passage's window, the keyboard for names), it does nothing.
- `PLAY` alone during playback brings everything back, muted tracks and paused notes, and ends the solo. `FUNC + CLR` gives back the mutes, the pauses and the solo from before, `FUNC + OK` brings everything back again; no longer once a track has been muted or unmuted by hand.
- Mute and solo are played live, they are not recorded, and `FUNC + CLR` only gives back those that `PLAY` took off; the pads always play. The song keeps its muted tracks, not the solo.
- A track muted, or silenced by a solo, ends its notes on `CHAN OUT` at once: nothing stays held on the connected instrument. A note held on a pad goes on.
- **Top left**, the number of the open track's `TRK` (1 to 7), its icon, then its name; play or stop at the far right. The number is there on all its screens, help on or off.
- **The 7 small squares** above the volume bar are the 7 tracks, in the order of the `TRK`s: full = heard, empty = muted, a line below = the track open. With the help on, they are at the right of its second line when there is room, and always on the sequencer as soon as a track is muted (`UNMUTED`).

### The 4 knobs ready to play

Outside the menus, knobs A-D already have 4 settings, with the same roles on every track: **A the filter** (the brightness on the pianos), **B what moves**, **C the shape of the note** (basses: the filter's resonance), **D the sound's star**. They change nothing until you turn them, and they follow the chosen instrument. As you come to a track, their 4 names show for a short moment.

| Sound | A | B | C | D |
|---|---|---|---|---|
| `DRUMS`, `TECHNO`, `BLIP`, `ANALOG`, `ACOUSTIC` | FILTER | FLANGER | TENSION | SND CRUNCH |
| `PERC`, `NATURE` | FILTER | FLANGER | SND TIMBRE | SND CRUNCH |
| `ACID` | CUTOFF | WAH | RESONANCE | OSC DIST |
| `BASS`, `SOFT`, `PLUCK`, `TUBA` | FILTER | WAH | RESO | OSC DIST |
| `UPRIGHT` | FILTER | WAH | RESO | BOW (all the way: the plucked string) |
| `PIANO` | BRIGHT | TREMOLO | DECAY | BODY |
| `CIMBALOM` | BRIGHT | TREMOLO | DECAY | HAMMER |
| `RHODES`, `METAL`, `MARIMBA`, `KALIMBA` | BRIGHT | TREMOLO | DECAY | INHARMONIC (METAL: from xylophone to gong) |
| `GUITAR` | BRIGHT | TREMOLO | DECAY | HAMMER (all the way: the bow) |
| `PAD`, `STRINGS`, `CELLO`, `SAX` | FILTER | WAVE | ATTACK | HARDNESS |
| `CHOIR` | FILTER | WAVE | ATTACK | VOWEL |
| `ORGAN`, `FLUTE`, `SHAKU`, `CLARINET`, `OBOE` | FILTER | WAVE | RELEASE | HARDNESS |
| `8B BASS` | FILTER | CHIP ARP | RESO | SHAPE |
| `8B PIANO` | FILTER | CHIP ARP | RELEASE | SHAPE |
| `8B PAD` | FILTER | CHIP ARP | ATTACK | SHAPE |
| `SPLIT`, `LOOPER` | FILTER | VIBRATO | ATTACK | SCRATCH |
| `LOOPER`, cassette | FILTER | VIBRATO | KEEP | SCRATCH (`FREE`: TAPE SPEED) |
| `KEY` | FILTER | GRAINS | ATTACK | SCRATCH |
| GLOBAL (`F7`) | FILTER | DUB | COMB | COMB NOTE |

On the drums, they set the whole kit; with a pad held, that sound only (`FILTER` is always the whole track's). On the basses, C is the filter's resonance: A and C are played together.

**The knobs can be assigned**: turn a setting in a menu, then `FUNC + A` (or B, C, D) puts it on that knob, for this track. A box says what went on which knob, and the help band reminds you when you turn A-D. `FUNC + that knob held` puts the starting setting back. A setting is never on two knobs: the one it leaves takes a starting setting again. An assigned knob is kept with the song and stays in place when you change instruments, if the new one has that setting.

### The order of the effects

The order effects come in changes the sound a lot: a distortion before a filter does not have the same colour as after it. Many programs let you choose; EasyDAW fixes it, to stay simple. Here is the sound's path, from top to bottom:

![The order of the effects: instrument, heavy grain, movement, filter, saturation, equaliser, fine grain, compression, rhythm, mix, sends, then the song's effects and the master](img/en/effects-order.svg)

In short: the heavy grain (`CRUNCH`, `CRUSH`), the `FLANGER` and the basses' `WAH` come before the filter, which softens them; `DIST` and the small radio (`LOFI` past the middle) after it, to dirty the filter. Then the equaliser to correct, `LOFI`'s cassette kept as it is (never filtered again), `COMPRESS`, and the rhythm (`PUMP`, `CHOP`) last, just before the mix: the compression doesn't bring back up what `PUMP` and `CHOP` turn down. The sends (`> REVERB`, `> DELAY`) leave after the track's volume. On the voices, `BLUR` comes right after the voice: its cloud goes through all the track's effects. On the drums, `LOW` and `HIGH` act on each sound, and `PUNCH` comes last, on the whole kit. The master begins with a safety low cut (20 Hz, steep) and always ends with the limiter, which holds the peaks.

**What comes next**: the track's sound joins the 6 others, in GLOBAL, layer 5.

---

## 5. GLOBAL: the whole song

**How do the 7 tracks and the blocks make a song?** The 7 tracks play together. Their bars make a block, and up to 4 blocks follow one another. What you set here acts on the whole song.

<img src="img/en/layer-global.png" width="420" alt="The GLOBAL layer's keys: F7, and the 2 keys under the screen for the block">

**Try it**: start a song with `PLAY`, press `F7`, then turn `A` (`FILTER`) to the left. The whole song goes dull. Bring it back to the middle.

### The screen and its 8 lines

`F7` shows the 7 tracks and their steps (lighter = played harder), on the left each track's level, on the right its bar being played and the automations' icon (a small curve with its points) if it has any; `F7` again returns to the track (when a track's line is chosen, `F7` first puts the knobs back on `GLOBAL`, then again: back).

**`▲ / ▼` choose a line**, a track (1 to 7) or `GLOBAL`, at the bottom (`F7` opens on it). The knobs follow the line:

| On the line | A-D | `VALUE` | `◀ / ▶` |
|---|---|---|---|
| **of a track** | its 4 settings ready, those of its own screen (and those put there with `FUNC` + knob); pressed: its groups, on the track's screen (`F7`: back) | its volume; pressed: its mix | the length of its automations' loop |
| **`GLOBAL`** | the song's settings (below) | the depth of the automations; pressed: all of them still, again: as before | the length of the song's automations' loop |

When you reach a track, its 4 settings' names show at the bottom for a moment.

To mute a track or hear it alone, see [TRACK](#muting-a-track).

### The 4 blocks

The 2 keys under the screen choose a block, `OK` turns it on or off, `FUNC + ▲ / ▼` copy / paste a block, `FUNC + ▶ / ◀`, or `FUNC` and these 2 keys, duplicate it onto the next / previous one. At the bottom of `GLOBAL`, between the arrows of these two keys, `BLOCK` and the 4 numbers: white = the one you are setting, grey = on, no background = off; a block asked for during playback blinks until it starts.

Each block has its own `SCALE` and its own `NOTE` (`GLOBAL`, group C): a copied or new block keeps those of the block it comes from, then you can change them for that block alone.

### The song's settings

A-D pressed open its 4 groups. Outside the groups, knobs A-D have 4 settings ready: `FILTER`, `DUB`, `COMB` and `COMB NOTE` (it is only heard if `COMB` is turned up); `FUNC` + knob puts another one there, as on the tracks; `VALUE` sets the depth of the automations (see below), `FUNC + VALUE` sets the **tempo** (the overall volume = the unit's VOLUME knob).

![GLOBAL, group A: FILTER, SATURATION, COMB, COMB NOTE](img/en/global-color.png)

| Group | A | B | C | D |
|---|---|---|---|---|
| **A COLOR** | FILTER | SATURATION | COMB | COMB NOTE |
| **B SPACE** | DUB | DLY TIME | REV SIZE | REV TONE |
| **C NOTES** | SCALE | NOTE | PITCH | GATE |
| **D RHYTHM** | TEMPO | SWING | MANGLE | COMPRESS |

- `SCALE` and `NOTE`: the notes the pads play. 10 scales: PENTA-, PENTA+, MAJOR, MINOR, BLUES, DORIAN, JAPAN, H.MINOR (harmonic minor), MIXO (mixolydian), ORIENT; then `CUSTOM`, your own notes (MAJOR as long as no pad has been moved).
- On `CUSTOM`, group C shows a **piano**: the pads' numbers on the keys, and below them each pad's note (`+1` = one octave higher). Touching a pad plays it; pad held + `▲ / ▼` = a semitone, + `OCTAVE − / +` = an octave, for every track. `CLR` once puts the last pad moved back on the scale `CUSTOM` started from; `CLR` + a pad, that pad; `CLR` held then `OK`, all 8 (and `NOTE`, `PITCH` and `GATE` to their defaults), without leaving the piano; changes made on a track stay, `FUNC + CLR` undoes. A, B, C and D still set `SCALE`, `NOTE`, `PITCH` and `GATE`. A change made on a track adds to it.
- `COMB` makes the whole song sing on one note (`COMB NOTE`: the notes of the scale, `CUSTOM` included, from an octave below `NOTE` to an octave above; one detent = one note, shown with its octave).

![GLOBAL, group C with SCALE on CUSTOM: the piano, pad 3 held](img/en/global-custom.png)

- `DUB`: a tape echo on the whole song, played like an instrument. The knob sets the repeat time, freely from 1/32 to a whole bar; the screen always names the nearest time that fits the tempo (1/32, 1/16, 1/8, dotted 1/8, 1/4, dotted 1/4, 1/2, dotted 1/2, `1 BAR`), without locking on to it. An arrow says which way to turn to reach it (▲: up a little, to the right; ▼: down a little), and the value is underlined when you are exactly on it. Each detent wakes it: the song goes into the echo, which repeats almost without end while you turn; let go, and the repeats die away in a bar and a half. Past 1/2 they last longer: on `1 BAR`, the song goes into the echo for a whole bar, which comes back softer and softer over three bars (under 46 BPM, the repeat stops at 5.3 seconds). Changing the time slides the tape (a scratch). It can be recorded like the rest. The song itself is never turned down: the repeats are added behind it, with a touch of saturation in the highs.
- `DLY TIME`: the time of the tracks' delay, set like `DUB`, but only up to a half note: freely from 1/32 to 1/2, with the same named times and the same arrows; to put it slightly off the tempo, stop just beside an underlined value. Changing the time slides there too (the pitch bends for a moment).
- `REV SIZE`, `REV TONE`: the tracks' reverb.
- `SWING`: 0 in the middle, everything falls straight. **To the right, the tight swing**: every other step (2, 4, 6...) comes late, the sway of hip-hop or house. **To the left, the wide swing**: the off beat (steps 3, 7, 11, 15) comes late and the steps around it stretch with it, the sway of blues, shuffle or jazz; you hear it even in a beat with no even steps. The late hits are a little softer and never quite the same. A stretched bar (`STRETCH` other than 16) doesn't swing.
- `GATE`: makes the notes of every track longer or shorter, like a track's `LENGTHS` (the two add up): 0 = as written, `-1` = one step less, `+1` = one step more, up to 16.
- `PITCH`: all the notes go up or down, in semitones.
- `FILTER`: a DJ filter (to the left the highs go, to the right the lows).
- `MANGLE`: a grinder in time with the tempo; it catches small pieces of the song and repeats them, plays them backwards or slows them down, at random. It starts in the middle. To the right, those pieces take the song's place: turned a little, a hiccup now and then; all the way, everything is chopped, always in rhythm. To the left, they are added to the song: small details in the highs, no bass, that step aside at the attacks and play in the gaps. In the middle, the song goes on where it should be.
- `COMPRESS` brings loud and soft closer.
- `SATURATION` adds grain from the first detents, without raising the volume.

### The automations' loop

`◀ / ▶` choose the length of the loop that the settings' movements are recorded on, line by line: a filter opening over 8 bars on the bass, another going round in 1.5 bars on the piano, while the drums play a single one.

- From `1/2` to `16` bars, by half bars up to 4. With `1.5` or `2.5` bars, the movements shift a little more against the beat each time round.
- The `GLOBAL` line starts at 4 bars. A track starts on `BLOCK`: its automations follow its blocks, each its own. When you choose a length, it takes over its blocks' automations, one after the other; back on `BLOCK`, each block finds its own again.
- It is a loop of its own: it carries on when the block changes and starts again at each `PLAY`. A knob you let go keeps its value to the end of the loop. A `STEP` held sets that step each time the block's bars go round.
- The notes do not change, nor what each one carries (pitch, length, velocity, roll).

At the bottom of `GLOBAL`, the loop of the chosen line, with its length on the right: a line per bar, white where a setting moves, grey where it stays where you left it, and the playhead; in the groups, `3/8` means bar 3 of 8. Changing the length erases nothing, `FUNC + CLR` goes back. `$  NO ROOM LEFT`: the tracks have 128 moving settings between them, the most there can be.

### The depth of the automations

On the `GLOBAL` line, `VALUE` sets how far **all the automations** move, the song's and the 7 tracks' (`AUTO DEPTH`). Nothing is erased.

- **100 %**: as recorded.
- **Less**: each movement closes in on its own middle (its mean value), like a wave calming down. At **0 %**, the setting stays at that middle, still.
- **More** (up to 150 %): it stays longer at the top and at the bottom, never past the highest and the lowest recorded.
- `VALUE` pressed: 0 % at once; again: as before. `CLR`: 100 %.
- A choice (`SCALE`, `FILTER TYPE`, `REVERSE`, a rhythm) has no middle: under 50 %, it stays on the one heard the longest.
- A knob turned while recording is always heard and written as the hand sets it. Let go (0.7 s without turning), the automation already there goes on, and nothing after the last notch is erased. If there was none, the value stays. A song always opens at 100 %.

### The AUTOMATIONS screen (`F7` held)

**What moves in this song?** Hold `F7`, from any screen (except the simple mode; in a set, they are [its own](#the-sets-automations)): a line per track and one for `GLOBAL`, with how many settings move and the curve of one of them. `F7` again closes it.

![AUTOMATIONS: the 8 lines and their curves; then the bass's settings, one by one](img/en/automations.png)

| Gesture | What it does |
|---|---|
| `▲ / ▼`, or a `TRK` | choose the line |
| `OK` | its settings one by one, each with its curve; `▲ / ▼` chooses one; `OK`: back |
| `CLR` | removes the automations of the chosen line, or of the chosen setting |
| `CLR` held | those of all 8 lines, or of the whole line open; the question says how many |
| `CLR` + `A`-`D` | that knob's automation |
| `REC` + `PLAY`, then `A`-`D` | records some on the chosen line |
| a line open, `REC` + `PLAY`, then `VALUE` | draws the chosen curve again, where the playhead passes |
| `◀ / ▶`, on the 8 lines | the length of the whole line's loop |
| `◀ / ▶`, a line open | the length of the chosen curve's loop only, 1/2 to 16 bars |
| `VALUE`, on the 8 lines | the depth of all the automations; pressed: 0 %, again: as before |
| `TRK` held alone, then let go | solos that track |

- The number at the right of a curve is its length in bars: grey, its line's; white, its own. A filter over 3 bars and a volume over 4 only meet again every 12 bars: the loop keeps moving.
- A curve set on its own keeps its length when its line's changes. Brought back to the line's length, it follows it again.
- `STEP + A-D` and the rolls stay on the block.
- `VALUE` draws any curve of the list again, even that of a setting that is not on `A`-`D`. Without `REC` and `PLAY`, it changes nothing.
- Removing an automation does not change the setting: it stays where it is. `FUNC + CLR` brings it back.
- When a track's loop is on `BLOCK`, you see (and remove) the automations of the block playing, not those of the other blocks.
- `STEP + A-D`, in the list: what was turned with a `STEP` held.

**What comes next**: the song is complete. It can take its place among others, in a set, layer 6.

---

## 6. SET: songs in a row

**How do the songs follow one another?** You put each song in a place, and the set plays them one after the other, with no gap between them. They can have different instruments, sounds and tempos.

<img src="img/en/layer-set.png" width="420" alt="The SET layer's key: F4">

**Try it**: `F4`, the `SET` tab (the keys under the screen). `STEP 1`, then `A` chooses a song. `STEP 2`, `A` chooses another one. `STEP 1`, and `PLAY`.

### The 16 sets and their copies

- **16 sets**: `VALUE`, music stopped, shows their list; a `STEP` chooses one, `VALUE` pressed gives it a name. Each set has 64 places (16 a page).
- **Each place plays a copy** of the song chosen, made by itself. You can change it without touching the original, nor the other places. The same song in 4 places: 4 copies, to vary one by one. The same one repeated unchanged: `B` **X**.
- When the copies of one song differ, a letter tells them apart: `4A`, `4B`. `N1`: a song started in the set.
- **Taking the original again**: turn `A` and choose its number once more; the copy is made anew. Turned there and back in one go, `A` changes nothing: `COPY KEPT`. The surest way: `FUNC + ▲` on the song in `SONGS`, then `FUNC + ▼` on the place.
- **No need for STOP before copying**: a song made or changed while it plays is copied as it is. `STOP FIRST` only shows when memory runs out; nothing is copied then.
- Recorded sounds are not copied as long as they do not change: the copies read the same file.
- On the card, each set has its folder: `ENAGA/DATA/EASYDAW/SONGS/SONG01/`, with one folder per copy (`M01`, `M02`...), the sounds in `SONS`, and `LISTE.TXT`, the order of the places, to read on a computer.

### Filling the places

| Gesture | What it does |
|---|---|
| `STEP 1-16`, arrows | choose a place |
| `A` **SONG** | which of the 64, with its tempo |
| `B` **X** | how many times in a row (1 to 16) |
| `A` to the left, on the empty place right after the last one | puts the `LOOP` card: the set goes back to the first place, without end. Without it, the set stops. `CLR`, or `A` to the right, takes it out |
| `C` **START** | how it begins: `CLEAN`, `FILTER` (the sound opens), `FADE` (the volume comes up) |
| `D` **END** | how it ends: `TAIL`, `CLEAN`, `FILTER`, `DUB`, `FADE` |
| `STEP` held + `C` or `D` | how long it comes in, goes out: half a bar, 1, 2, 4, 8 bars, or `ALL` (the whole place, X included) |
| `STEP` held + `TRK` or pads 1-4 | a track or a block cut at that place only |
| `FUNC + ▲ / ▼`, `FUNC + ◀ / ▶` or the 2 keys under the screen | copy, paste the place; duplicate it beside. The song and X are copied, not how it comes in or goes out, nor the automations |
| `CLR` | once: removes the place; held: clears the set, after a question; + `STEP`: that place's settings to their defaults. `FUNC + CLR` undoes, `FUNC + OK` redoes (one step back only) |

### Playing the set

`PLAY` starts from the chosen place. `STEP` jumps to another place, at the end of the current round. `STOP` stops and writes everything to the card; `STOP` again goes back to the start. Before the first start, the songs are loaded into memory (`LOADING %`). The length of the whole set is on the screen, in minutes and seconds (with `LOOP`: one round's).

While it plays, the screen is `GLOBAL`'s, and so are the gestures. Large, the place playing; beside it, the next one and the time left; below, the 7 tracks and `GLOBAL`, a bar at a time:

![The set playing: the place on air, the tracks, and the 4 settings of the line chosen](img/en/set.png) ![A passage's window: the end of a song on the left, the start of the next one on the right](img/en/passage.png)

| Gesture | What it does |
|---|---|
| `TRK` | cuts the track, brings it back, as you let go |
| `TRK` held alone, then let go | solos that track; again: the cuts from before |
| `▲ / ▼` | choose the line: a track, or `GLOBAL` |
| `TRK` held + `A` to `D`, `VALUE` or a pad | chooses that track in one go, and sets it or plays it: no cut and no solo as you let go. It stays chosen |
| `A` to `D` | the line's 4 settings |
| `VALUE` | the volume of the track chosen; on `GLOBAL`, the whole set's |
| the lower pads | play the track chosen over the set, even when cut |
| `OCTAVE − / +` | the octave of that track's pads (not the drums), written on its line. It stays from place to place until `STOP`; the songs keep their own |
| `◀ / ▶` | choose another place; `STEP`: go there at the next round |
| `OK` | go into the place chosen; the screen names it if it is not the one playing |
| `F7` | a track is chosen: `A` to `D` and `VALUE` are `GLOBAL`'s again, the screen stays. Already on `GLOBAL`: [the automations](#the-sets-automations) |
| `F7` held + `VALUE` | turn the songs' automations down; `VALUE` pressed: none, again: as before ([below](#turning-the-songs-automations-down)) |
| `REC` | records all of it in the set, on the track chosen as on `GLOBAL`, [the notes](#the-sets-notes) too; `REC` again: done |

**The set keeps a difference only**, never the song's setting. The screen says both: `BRIGHT +20 = 84`, 20 more than the song, so 84. Volumes are in per cent, 100 %: as in the song. A setting that is a choice (the arpeggio, for one) is replaced.

**A track you cut stays cut** over the places that follow, until you bring it back; one you bring back stays too, if the next song had it muted. Your hand comes before what the set recorded for that track. `PLAY` while it plays: every track is heard (`FUNC + CLR` puts the cuts back). With `REC`, the cut is written in each place it lasts over, over what was there for that track, and only where the set has passed; back at the start through `LOOP`, it is still heard but no longer written.

**Without `REC`**, nothing is kept: the settings are as the song again when another song comes, and everything, cuts included, at `STOP`.

**Good to know**: when one song passes to the next, a pad may answer a little later than usual, by 27 thousandths of a second at most, for about half a second. The `LOOPER`'s `SONG` (pad 8) doesn't play during the set.

### Going into a song

`OK` opens the place's song on `GLOBAL`, with its blocks; `F7` goes down to the tracks and bars, to edit it as usual; `F4` goes back up to the set. During playback it loops as long as you are in it, then the set goes on at the end of its round. You can record there too (voice, drums, LOOPER): go back up during a take, and the set waits until it is over. You hear the song with its own settings there, without the set's. At the top, `S3` says this is the 3rd place: full while the set goes on, an outline while the song loops or the music is stopped. `OK` on an empty place starts a new song, at the tempo of the one before.

### The passage from one song to the next

Pressing `B`, `C` or `D` opens its window: on the left the song's end, on the right the next one's beginning. `PLAY` plays only that spot, looped, so that you can set it by ear.

| In the window | What it does |
|---|---|
| `A` **END** | `TAIL`: the echoes and the reverb go on over the next one; `CLEAN`: everything stops at once, echoes too; `FILTER`: the sound closes little by little, down to silence; `DUB`: the end goes off in echoes, on the quarter note (4 steps), dying away over 5 beats of the next one; `FADE`: the volume goes down to zero |
| `B` | how long that lasts: half a bar, 1, 2, 4, 8 bars, or `ALL` (the whole place, X included) |
| `C` **START**, `D` | how the next one begins, and how long that lasts |
| `◀ / ▶` then `TRK` | choose the end or the start, and cut a track there during the passage |
| `REC`, then `A` to `D` | records the settings of `GLOBAL`, or a track's with its `TRK` held, at that spot |
| `OK` | opens the song of the side chosen; `F4` comes back to the window |
| `▲ / ▼` | the passage before, the one after |

The two songs never play at the same time (the unit could not keep up): at the change, only the first one's echoes and reverb remain.

### The set's automations

`F7` shows them, `SETTINGS` tab (the two keys under the screen go to `NOTES`): five lines, `A` to `D` and the volume, along the places. `TRK` shows a track's, `TRK` again, or `F7`, those of `GLOBAL`. The line in the middle is the song as it is.

- **Writing**: `REC` while the set plays, then turn. The curve is written over the whole place, X included; let go, the curve already there goes on.
- **Stopped**, without `REC`: one value for the place chosen.
- **Erasing**: `CLR` removes the line of the last knob turned at that place (`CLR` + a knob: its own; `CLR` held: the 5 shown).
- **The tempo**: `FUNC` + `VALUE`, from -60 to +60 BPM around the song's tempo.

**`F7` held**: the automations of one place alone, as a song's [AUTOMATIONS screen](#the-automations-screen-f7-held). `F7` again closes it. `VALUE` there sets how far the song's automations move ([below](#turning-the-songs-automations-down)).

![The automations of a place: its 8 lines; then the bass's, one by one](img/en/set-lines.png)

| Gesture | Effect |
| --- | --- |
| `▲ / ▼`, or `TRK` | choose a line: a track, or `GLOBAL` |
| `◀ / ▶` | the place before, the next one |
| `OK` | open the line: `A` to `D`, the volume, and `MUTE` (a track) or `TEMPO` (`GLOBAL`); `OK` again: back |
| `REC` + `PLAY`, then `VALUE` | draw the curve chosen with `▲ / ▼` again, where the set is playing; let go, the curve already there goes on. `MUTE`: left cuts the track, right gives it back, up to the cut written next |
| `CLR` | remove the line, or the open curve, chosen; held: everything shown |

The automations belong to the place: they follow it when one is added or removed before it. The song's own go on under them. What is set on a STEP or a pad held, and the MIDI channels, have no line in the set.

### Turning the songs' automations down

A song keeps its own automations under the set: if its filter already moves, it fights your hand. **Hold `F7` and turn `VALUE`** to set how far they move (`AUTO DEPTH`), in steps of 10 %: 100 % as recorded, **0 % they no longer move**, up to 150 %. Let go of `F7` to go back to the page you were on.

- **What is turned down**: all the automations recorded in the songs, `GLOBAL`'s and the 7 tracks' together.
- **At 0 %**, each setting stops on the mean value of its automation, not on the one from before the recording ([in detail](#the-depth-of-the-automations)).
- **What doesn't change**: what is written with the notes (`VELO`, `GATE`, `PITCH`), and the muted tracks recorded in a song.
- **`F7` held + `VALUE` pressed**: 0 % at once; again: as before. With `F7`'s screen already open (a place's 8 lines), `VALUE` alone is enough.
- The set's own automations, and what your hand does, keep all their way.
- **While it plays**, without `REC`: it stays over the next songs until `STOP`, as a track you cut. Nothing is kept.
- **With `REC`, or stopped**: it is kept in the place, one value for the whole place, and used by the export. With `REC`, in each place it lasts over.
- Anything but 100 %: the value is shown beside `GLOBAL`, on the `SET` page.
- `CLR` on the screen of the 8 lines, just after setting it, or `CLR` held + `VALUE`: 100 %.
- Gone down into a song (`OK`), it is that song's own setting.

### The set's notes

**One long track of notes, along the whole set.** It plays **on top of** the songs' notes: it never replaces them, and the songs don't change. To stop hearing the song's notes under it, cut its track (`TRK`): the cut silences the song, not the set's notes.

- **Recording**: `REC`, `PLAY`, then choose the track (`▲ / ▼`, or `TRK` held + a pad) and play the pads: these notes are kept at the exact moment you play them. Each note keeps its track, its instrument and its settings. A MIDI keyboard works too.
- **Again at the same spot**: with the same `TRK`, the notes are added (an octave, a chord). With another `TRK`, they replace the bar: only one track plays at a time.
- **`FUNC + CLR`** removes the last take, and that one only; `FUNC + OK` puts it back.
- **Repeats**: a note is at one spot of the place. With `X` at 4, it is heard once, in the round where you played it. With `LOOP`, it comes back at each round of the set.
- On the basses, which play one note at a time, the set's note comes before the song's.
- A place takes its notes along when one is added or removed before it. Copying a place does not copy its notes; removing it removes them (`FUNC + CLR` gives them back). 2048 notes at most in a set.

**Editing them**: `F7`, then `NOTES`. At the top, the track of notes along the places, with the number of the `TRK`; below, one bar and the next. The set's notes are bright, the song's are grey behind them.

![The set's notes, one of them chosen; then the export of the whole set](img/en/set-notes.png)

| Gesture | Effect |
| --- | --- |
| `◀ / ▶` | the note before, the next one |
| `▲ / ▼` | the bar before, the next one |
| `TRK`, then a pad | the track and the line of the notes to add |
| `STEP` | adds a note, or removes it; in another track's bar, a question before replacing it |
| `A` **PITCH** | the pitch, from note to note in the scale |
| `B` **GATE** | the length |
| `C` **VELO** | the velocity |
| `D` **TIME** | the spot in the bar, in small steps; `-` or `+`: a little before or after the `STEP` |
| `STEP` held + `A` to `D`, or `OCTAVE` | sets that step's notes |
| `OCTAVE` | the octave page, as in a song |
| `CLR` | removes the note chosen; + `STEP`: that step's; + `▲ / ▼`: the bar; held: all of the place's, after a question |

**What comes next**: this is the top layer. The set and its songs are kept on the SD card, in the next chapter.

---

## 7. SONGS: the SD card

**Where does my music go?** To the SD card, at each `STOP`. That is where you open, copy and name songs, and take them out to a computer.

### Opening and keeping a song

- **`F4`: the songs** (at the bottom, three tabs, `SONGS`, `SET` and `TAKES`; the two keys under the screen go from one to the other): 64 places (4 banks of 16, like the `STEP` keys). `STEP` or `OK` opens a song (the current one is kept; during playback this would stop the music: press twice), `▲ / ▼` choose in the list, `◀ / ▶` change column or bank. The list shows 16 songs: the number, then the name (or the tempo of a song without one), and its drawing.
- **When the card is written**: never during playback, unless you are recording straight to it (`SONG`, or `FUNC + REC`). A sound recorded while playing waits in memory (`SAVED AT STOP`); `STOP`, or changing songs, writes everything. `STOP` first waits for the echoes and reverbs to die away (1 to 4 seconds, up to 12 after a `DUB`), so as not to cut them: `SAVING...` means it is not written yet, wait before switching off; `STOP: SONG SAVED`, that it is done. `PLAY` before the end: it will be written at the next `STOP`. Changing songs only opens the other one once everything is written; if the card refuses, `NOT SAVED: AGAIN`: the song stays, pressing again opens the other one anyway (what is not written is lost).
- **While it opens**: as soon as it takes more than 0.3 seconds, a screen gives the song's number, `LOAD 45%` and the 7 tracks, each lit once it is in memory. `PLAY` pressed there waits (`PLAY WAITS`) and the song starts as soon as it is open; `STOP` cancels that start. The other keys wait for the end. A WAV lost or damaged does not keep the song from opening, with all the rest. A damaged sound, or an imported track no longer on the card, is said once the song is open, then each time its pad is pressed (`TRK1 PAD3 NOT READ`, `TRK7 PAD4 MISSING`). A song the card cannot read does not open (`SONG NOT READABLE`, `NO CARD`): the current one stays.
- **After a sudden stop** of the app, as long as the unit stayed on: open EasyDAW again, it offers to recover the song (`SUDDEN STOP`, `RECOVER THE SONG ?`), even what was not written yet. `OK` = yes: it comes back in a free place, the one on the card does not change. `CLR` = no. A unit that was switched off has forgotten everything since the last `STOP`.

### Naming and copying

- **Giving a name**: `VALUE` pressed on a song. The keys become a keyboard, drawn on the screen: `STEP 1-16` = A to P, `TRK 1-7` = Q to W, pads 1 to 3 = X, Y, Z. `OCTAVE +` shows the digits and `- + ! ( )`, `OCTAVE -` goes back to the letters. `◀ / ▶` move the cursor (`▶` at the end: a space), `CLR` erases a letter. `OK`, or `VALUE` again, keeps the name; `F4` cancels. 7 letters at most. Meanwhile the pads do not play; `PLAY` and `STOP` still work. An emptied name shows the tempo again.
- **A drawing**: `VALUE` turned on a song, or pads 4 to 8 of the keyboard: star, heart, flame, bolt, robot, or none. What they mean is up to you.
- A full copy takes the name with a number (`DEPART`, then `DEPART2`); deleting a song also removes its name and its drawing.
- **Copying**: `FUNC + ▲` copies the chosen song, `FUNC + ▼` pastes it in the chosen place, asking what: `◀` the **NOTES**, `▶` the **SETTINGS** (sounds, effects, mix), `▼` **ALL** (a place already taken asks you to press again). `FUNC + ◀ / ▶`, or `FUNC` and the 2 keys under the screen, duplicate the song in the place next to it. While the music plays, the copy is the song as it is when you paste; it is written at `STOP` (`COPY TO 21 AT STOP`): no other copy until then, and don't switch off before.
- **Taking up one of the simple mode's songs**: after the fourth bank, `▶` shows `SIMPLE MODE`, the 32 songs of the [simple mode](#simple-mode-for-learning). `OK` or a `STEP` makes a copy of one in your first free place and opens it (`COPY TO 7`); `FUNC + ▲`, then `FUNC + ▼` on one of your places, puts it where you want. The original doesn't change and stays in the simple mode; nothing goes from your other songs to those. The copy sounds the same, at the same tempo. Its 16 steps, which are 2 bars, become 2 bars of 16 steps: a note every 2 steps, with free steps between them to add more.

### Exporting to a computer

For Ableton or other software: `REC` on a song, then `OK`. The app puts one WAV per track in a folder, plus the whole mix: `ENAGA/DATA/EASYDAW/EXPORT/M03_01 120BPM/`, with `0-MIX.WAV`, `1-DRUMS.WAV`, `2-BASS.WAV`... (the song's number, the export's, the tempo; the track's number on the pads and its instrument). If the song has a name, it is there too: `M03_01 DEPART 120BPM/` and `0-MIX DEPART.WAV`. The drawing is not.

- **Everything starts at the same instant and has the same length**: put the files side by side at the start, set the software to the folder's tempo, and it is in time.
- **A track** keeps its instrument, its effects, its volume, its pan, and its share of the delay and the reverb. `GLOBAL`'s effects are only in the mix. A muted or empty track is not exported; during a `SOLO`, only its track is exported.
- **The length**: the blocks that are on, once each, then the end of the echoes (8 seconds at most). If `SONG` plays, the music goes round until it ends.
- Nothing comes out of the speakers meanwhile: the sound is computed, not played. `STOP` cancels and leaves nothing on the card. A song other than the current one is opened first (during playback, press twice).
- **The whole set as one stereo WAV**: `SET` page, music stopped, hold `REC`, then `OK`. It is worked out again from start to end, with its passages, its automations, its cuts and its notes, down to the end of the last echoes (with `LOOP`: one round). The screen shows how far it is; `STOP` cancels. The file is in `F4`, `TAKES` tab, under the set's name. The safest way: play with `REC`, edit, then export.
- To record what you play live, use `FUNC + REC`, see [below](#recording-what-comes-out).

### Putting tracks or WAVs in the LOOPER

- **Taking an export back into the LOOPER, to add tracks**: at the end of the export, `OK` (in a new song). Or later: `F4`, `TAKES` tab, the export is in the list after the recordings (`OK` plays its mix), touch `TRK 7`, choose with `▲ / ▼`, then `OK`:
  - **`A NEW SONG`**: it opens at the same tempo, with `GLOBAL`'s settings (not their automations): each track is on a pad of the `LOOPER`, and the 6 other tracks are empty. The original song does not change. The mix is not taken: it would double the tracks.
  - **`THIS SONG`**: fills the open song's `LOOPER`; its other tracks, its tempo and `GLOBAL` do not move. If loops will be replaced, the screen says how many.
  - The tracks are in stereo and at full quality. They play from end to end, in time with each other, and the end of the echoes carries on under the next round. Up to **64 seconds** (4 blocks of 4 bars at 60 BPM) for 7 tracks, they fit in memory; longer, the rest is read from the card during playback.
  - Once the song is open, these tracks finish loading (`LOAD 45%`), longer if they are long: `TRK 7`'s icon is grey, and a pad not ready yet says so. `PLAY` pressed before the end waits until everything is there (`PLAY WAITS`, the key blinks), then the song starts with all its tracks; `STOP` cancels. If another machine gives the clock, nothing waits: each track comes in at its place as soon as it is there.
  - On these pads: each one's `VOLUME` (`F8`), muting a pad (pad held + `STOP`) or the whole track; the track's volume, pan and delay. `SYNTH` and the other `TRACK` effects do nothing there (`TRACK: NO EFFECT`): they are already in the sound. `GLOBAL`'s effects work.
  - **The tempo**: `F8`, `STRETCH` tab, knob D, `FOLLOW BPM`, for each pad. `YES`: the track goes faster and higher when the tempo goes up, like a vinyl record. `NO`: always the same. An export starts on `YES`.
  - `CLR` + pad takes it out of the song (the file stays on the card). Deleting the export (`TAKES` tab, `CLR`) also removes these tracks from the songs that use them (`TRACK MISSING`).
- **Your own folder of WAVs in the LOOPER**: on the computer, put it in `ENAGA/DATA/EASYDAW/EXPORT/`; it appears in `F4`, `TAKES` tab, and `TRK 7` loads it all at once, like an export. From the `LOOPER`, `F8` leads there too: `IMPORT A FOLDER`, under the list of the 8 loops.
  - One file per pad, in the order of their names. The `LOOPER` has 7 pads (the 8th is `SONG`): if there are more files, the screen says so and takes the first 7.
  - WAV mono or stereo, 16 or 24 bits, 44.1 or 48 kHz, short or long. Each sound is played from start to end.
  - Files that are all the same length follow the tempo (the one written in the folder's name, such as `JAM 100BPM`, otherwise the song's); of different lengths, they do not. `FOLLOW BPM` changes that pad by pad.

### Recording what comes out

- **What comes out, live**: `FUNC + REC` (from the track's screen, `GLOBAL`, `F8` or the `SET` page), then `PLAY` starts recording, `STOP` ends it (30 minutes at most). On the `SET` page, it is the whole set, passages included, with what you play over it; it ends by itself after the last echoes, or at `STOP` if the set is in `LOOP`. The files are in `F4`, `TAKES` tab.
- **`F4`, `TAKES` tab: the recordings** (WAV): `▲ / ▼` choose, `OK` listen, knob A = from which second, VALUE turned = its drawing, VALUE pressed = rename (the same keyboard as for a song, 8 letters at most), a `TRK 5-7` = load it on that track (LOOPER: then touch a pad).

### Undoing, and answering questions

- **Undo / redo**: `FUNC + CLR` undoes, `FUNC + OK` redoes (10 times). Each undo acts in the block where you made the change; if it is not the one you hear, the screen says which.
- In the lists (songs, sounds, recordings), **`CLR`** deletes what is chosen, always after a question.
- When a question is on the screen, `OK` = yes, another key = no; `STOP` says no and stops the music.
- `PLAY` and `STOP` do not change the screen (they only leave the microphone recording).

---

## Simple mode, for learning

**What about playing with nothing to break?** With the music stopped, hold `F4`: EasyDAW goes into `SIMPLE MODE`. It is the same app, with the same tracks, the same names and the same gestures, but fewer things: each button does one thing and there are no settings menus. It is a simplified mode for learning: it has its own 32 songs, apart from the others, and doesn't open the normal mode's. From there, you can [open a copy of its songs](#naming-and-copying). Everything saves by itself, once stopped.

![A track in simple mode: the grid, and the 4 knobs as pictures](img/en/simple-track.png) ![The simple mode's songs, as cards](img/en/simple-songs.png) ![A set of the simple mode: one song in each place](img/en/simple-set.png)

**To leave it**: hold `FUNC` and `F4` together for 3 seconds. You are back on your last song.

Turning the unit off doesn't leave it: the app opens again in simple mode.

### Playing and placing notes

- **The lower pads** play, **the upper row** (`TRK 1` to `TRK 7`) changes track, `PLAY` starts and `STOP` stops.
- **The 16 `STEP` keys** place or remove notes, on the line of the last pad touched. They make 2 bars of 8 steps, always all in view.
- **Short `REC`**, then `PLAY`: what you play on the pads is recorded. So are the knobs you turn: [see below](#knobs-that-move-by-themselves).
- **`F8`**: another kit or another instrument, with `▲ / ▼`, then `OK`.
- **One drum sound only**: `TRK 1`, `F8`, then tap a pad: the list shows every sound of every kit. `▲ / ▼` takes another one, heard at once; `◀ / ▶` jumps to the next family. The other pads don't change. `TRK 1` goes back to the kits; choosing another kit changes all 8 sounds.
- **`OCTAVE`** moves the pads up or down an octave (not the drums nor the `LOOPER`), with `F7` open and during a set too. All the notes stay on the same screen: a note cut at the bottom is higher, cut at the top it is lower, a little more with each octave. A `STEP` already filled removes its note, whatever its octave.
- **`F7`**: the whole song. There, `A` to `D` set the whole song; `▼ / ▲` choose a track, and then they set that one (`F7`: the whole song again; `F7` again closes it). A `TRK` mutes its track or brings it back; held with a knob or a pad, it chooses it. On every screen, `TRK` held + `STOP` mutes it too, `TRK` + `PLAY` brings it back; `TRK` held alone, then let go, plays it without the others (SOLO; not if a pad was played meanwhile), and holding it again brings them back. While it plays, `PLAY` alone brings back every muted track; `FUNC` + `CLR` mutes them again.
- **The speed**: `FUNC` + `VALUE` turned, or `FUNC` + `PLAY` tapped in time, from 80 to 180 (except on the `SET` page).
- **Undo**: `FUNC` + `CLR`; `FUNC` + `OK` redoes. `FUNC` tapped alone changes nothing.
- **Clearing**: `CLR`, a short press, clears the chosen line. `CLR` held clears all the notes on the screen, after a question (`OK`: yes, any other key: no). `CLR` held + a pad clears its notes only, after the same question. `CLR` held + a `STEP` puts that step's note back as it started, without removing it.
- **Setting one note**: hold its `STEP`. `VALUE` sets its velocity, `▲ / ▼` its pitch by semitones, `◀ / ▶` its length (16 steps at most), `OCTAVE` its octave (not the drums). A `STEP` puts its note, or takes it off, when it is let go; if it was used to set something, the note stays.
- **`F3`**: the help of the screen you are on; `▲ / ▼` scroll it, `VALUE` changes the language, `F3` again closes it.
- A key that is only for the normal mode does nothing here: with `FUNC`, the screen says `NOT IN SIMPLE MODE`.

### The 4 knobs

Turning a knob shows its name and its picture, large. Holding it puts the setting back as it was made. `VALUE` sets the track's volume. The extreme settings, which would silence the track or make it too loud, are out of reach. `FILTER` and `MANGLE` start in the middle and go both ways. `FILTER` cuts the highs on the left, the lows on the right.

| Track | A | B | C | D |
|---|---|---|---|---|
| **DRUMS** | FILTER | > DELAY | TENSION | SND CRUNCH |
| **BASS** | FILTER | WAH | GATE | OSC DIST |
| **PIANO** | BRIGHT | RELEASE | > DELAY | ARPEGGIO |
| **PAD** | CHOP | WAVE | > REVERB | HARDNESS |
| **SPLIT** | PITCH | ROBOT | > DELAY | SCRATCH |
| **KEY** | FILTER | GRAINS | > DELAY | SCRATCH |
| **LOOPER** | FILTER | ROBOT | > DELAY | SCRATCH |
| **`GLOBAL`** (`F7`) | FILTER | DUB | COMB | MANGLE |

Another instrument or another kit can change one of these settings.

### Knobs that move by themselves

![A moves by itself: the sign is beside its letter](img/en/simple-automation.png)

- **Recording**: `REC`, `PLAY`, then turn `A` to `D`, or `VALUE` on a track. The movement lasts the 2 bars and starts again. It works on the 7 tracks and on `F7`. `REC` again: done.
- **Seeing it**: a small curve sign beside the knob's letter, and its value moving on its own. The volume has no sign: its bar, at the top, moves.
- **Doing a part again**: `REC`, and turn. Once the knob is let go, the old movement goes on.
- **Clearing**: hold `CLR` and turn the knob. Turning it without `REC` clears it too (`CLEARED`): the hand takes the setting back.
- **`FUNC` + `CLR`** undoes: all that was turned during a recording goes at once, or what was cleared comes back.

A copy of the song keeps its movements, and the set plays them.

### Your voice and your sounds

The built-in microphone only works with headphones plugged in; without them the screen asks for them (`PLUG HEADPHONES IN`).

- **`SPLIT` and `KEY`**: long `REC`, then speak or sing. `REC` again ends it. `SPLIT` cuts the voice into 8 pieces, one on each pad.
- **`KEY`, then `F8`**: the recorded sound. `A` = `REVERSE`, `B` = `START`, `C` = `END`, `D` = `PITCH`, one semitone at a time, to tune it. A knob held goes back as it was made; `OK` leaves.
- **`LOOPER`**: holding a pad records over what was there, like a cassette. Letting go plays it.
- **Drums, a little game**: choose a pad, long `REC`, then make a sound just after 1, 2, 3, 4. Too soon or too late, the old sound stays and you try again. Long `REC` then `CLR`: the kit's sound comes back.

### The simple mode's songs and sets

- **`F4`**: the simple mode's 32 songs, as cards, on 2 pages. The arrows choose one (its frame blinks), `OK` opens it; a `STEP` opens it at once. `VALUE` turned chooses its drawing among 16.
- **Copying, to make a variation**: `FUNC` + `▲` copies the chosen song, the arrows or a `STEP` choose an empty place (nothing opens), `FUNC` + `▼` pastes. `FUNC` + `▶` does it all at once, onto the next empty place. A copy never goes over another song: the screen says `PLACE TAKEN`. While it plays, the copy is written at `STOP`.
- **Deleting**: with the music stopped, `CLR`, then `OK` to the question. The chosen song goes; the copies a set plays stay. `FUNC` + `CLR` doesn't bring it back.
- **The 4 sets**: `F4`, then the key under `SET`. `VALUE` shows the 4, `STEP 1` to `4` opens one. A `STEP` key chooses a place, `A` puts a song in it, `B` says how many times it plays (1 to 4). `PLAY` plays the set from the chosen place. `CLR` takes the place out.
- **While it plays**: `TRK` cuts a track and brings it back, `TRK` held alone plays it without the others, `▲ / ▼` choose a track or `GLOBAL`: `A` to `D`, `VALUE` and the pads are then its own. `TRK` held + a knob or a pad chooses it too. `F7` gives the knobs back to the whole sound. A track that is cut stays cut over the next songs; `PLAY` brings them all back. Nothing is recorded: the settings are back at the next song, and everything at `STOP`.
- **Round and round**: on the empty place right after the last one, `A` to the left puts the `LOOP` card, the set starts again without stopping. `CLR` takes it out.
- **Transitions**, stopped: `C` says how the place starts (`CLEAN`, `FILTER` opening, `FADE`), `D` how it ends (`CLEAN`, `TAIL`, `FILTER`, `DUB`, `FADE`), as in [the normal mode's set](#the-passage-from-one-song-to-the-next). `STEP` held + `C` or `D` sets how long they last: 1, 2, 4, 8 bars or the whole place. `CLR` held + a `STEP` puts the place back to its defaults, its song stays.
- **The set plays copies**: the songs do not change. `OK` opens a place's copy: at the top, `S3` reminds you that this is the 3rd place of the set.

---

## 8. The shortcuts, sorted

### `CLR`: clearing

The same rule everywhere: **`CLR` clears only what the screen shows**.

- **Once**: what is chosen, at once.
- **Held**: the whole screen, after a question (`OK` = yes, any other key = no).
- **With a thing** (a knob, a `STEP`, a pad), in either order: that thing alone.

While you press, the screen reminds you what `CLR` does here; afterwards, a box says what has just gone, and `FUNC + CLR` brings it back.

| Where | Once | Held |
|---|---|---|
| **The track's screen** | the note chosen with `◀ / ▶`, otherwise the notes shown on the chosen row | all the notes shown |
| **4 settings shown** (group A-D, a sound's page in `F8`) | the last knob turned, to its default, its automation too | these 4 settings to their defaults |
| **`GLOBAL`** (the `GLOBAL` line; on a track's line: the same, for that track) | the last knob turned, to its default (the depth: 100 %) | the 4 settings shown, to their defaults |
| **`AUTOMATIONS`** (`F7` held) | the chosen line or setting | all 8 lines, or the whole line open |
| **The track, in `F8`** (list of instruments, of kits, page of a recording) | drums: takes your sounds off; `LOOPER`: empties the chosen loop (after a question) | **the whole track to its defaults**: MIDI, SYNTH, TRACK, volume, automations. The question says what goes; the notes, the instrument and the recordings stay |
| **`SET`** (`F4`) | removes the place; passage window and `F7`: the last knob turned | clears the set (the songs are kept); passage window: that whole passage to its default; `F7`: the automations shown, or the notes, at that place |
| **Lists** (songs, sounds, recordings) | deletes what is chosen, after a question | the same |

**With a thing**:

| `CLR` + | What goes |
|---|---|
| a knob turned | its automation, `REC` on or off; the setting does not move. On a note chosen with `◀ / ▶`: that setting of the note, to its default |
| a `STEP` | that step's settings, the note stays; in `C ROW` or `D BAR`, the whole row's or bar's (after a question); in the `SET`: that place's settings |
| a pad, on the sequence | its notes shown, after a question. `LOOPER`, the order matters: pad then `CLR`, its notes; `CLR` then pad, its loop and its steps |
| a pad, a menu open | those of the 4 settings shown that this pad has of its own, to their defaults, after a question |

Not touched: `TIME STRETCH`, `PITCH SHIFT` and `MODE` of the recorded sounds (`F8`, `STRETCH` tab), and `KEY`'s `START` and `END`, placed around the sound as it is recorded.

**The small dot**: it says a setting is no longer at its default. In the menu's bar, it is under the icon of that menu (MIDI, SYNTH, TRACK), and under the letter of the group's tab; in the group, it is beside the knob's letter. An automation keeps its own sign.

`FUNC + CLR` does not bring back what is a file: a song, a recorded sound, a recording. The question says so first: `(NO UNDO)`. The LOOPER's last take, or the last loop deleted, does come back with its sound.

### Pressing again: going back

- `TRK` of the track you are on: opens its menus, then goes from MIDI to SYNTH to TRACK, and to MIDI again. `OK` leaves them.
- `A`, `B`, `C`, `D`: opens the group. `OK`: leaves it, and does not touch the bars for a second. `VALUE`: the mix; again, or `OK`: back.
- `F3`: the help band, on or off. `F4` (songs), `F7` (GLOBAL), `F8` (sound): again = back. `F7`, when the knobs are on a track: `GLOBAL` first.

### Holding a key

| Key held | What it does |
|---|---|
| `TRK` | alone, then let go, everywhere: its track alone (solo), the menu stays open; held again: the mutes from before |
| `A`-`D` | 4 settings shown: that knob's one to its default, on every screen (nothing if you are turning a knob at the same time); all 4 at once: `CLR` held. `A` in MIDI, NOTES: the track's moved pads too |
| `STEP` | editing that step ([see above](#step-held-each-note-on-its-own)) |
| `REC` | on a track: a sound from the microphone (drums: then touch a pad; voices: the voice); `SET` page, music stopped: export the whole set |
| `F7` | all the song's [automations](#the-automations-screen-f7-held) |
| `F8` | the song's recorded sounds |
| `F3` | the manual for the current screen |
| `CLR` | see the `CLR` table |

### Holding one key and touching another

| Held | + | What it does |
|---|---|---|
| a pad | `▲ / ▼` | its note a semitone higher / lower (played and placed); in `F8`: the previous or next sound, heard at once (`TRK 1-4`) |
| a pad | `OCTAVE − / +` | its note an octave lower / higher (`TRK 2-4`, `KEY`); in `F8`: the octave of all the pads |
| a pad | `STOP` / `PLAY` | pauses its note / brings it back (LOOPER: the loop, which comes back in place) |
| a pad | `CLR` | its notes shown; a menu open: its settings shown, to their defaults (after a question) |
| a pad | `REC` | voices: records that pad (LOOPER: its loop) |
| a pad | a knob turned | drums, `SPLIT`, `KEY`, `LOOPER`: that pad only |
| a `TRK` | `STOP` / `PLAY` | mutes that track / brings it back, from any screen |
| a `STEP` | `▲ / ▼`, `◀ / ▶` | the note a semitone higher / lower, its length |
| a pad or a `STEP` | in `F8` too | the same gestures as on the sequence, except a pad + `▲ / ▼` or `OCTAVE` (above) and `CLR`, which does not touch the notes there (`FUNC` + `CLR` / `OK`: undo / redo) |
| a `STEP` | `VALUE` turned | the note's velocity |
| a `STEP` | `OCTAVE − / +` | the note an octave lower / higher |
| a `STEP` | `A`-`D` | the NOTE, REPEAT, ROW, BAR pages |
| `CLR` | a knob turned | removes its automation, the setting stays |
| `CLR` | a pad (LOOPER) | deletes its loop and its steps, after a question |

### With `FUNC`

`FUNC` tapped alone shows the current screen's `FUNC` shortcuts (in the help).

| With `FUNC` | The track's screen | `GLOBAL` | Songs (`F4`) |
|---|---|---|---|
| `▲` | copy the bar | copy the block | copy the song |
| `▼` | paste the bar | paste the block | paste (NOTES / SETTINGS / ALL) |
| `▶` / `◀`, or the 2 keys under the screen | duplicate the bar onto the next / previous one | duplicate the block | duplicate the song next to it |
| `CLR` / `OK` | undo / redo | undo / redo | |
| `A`-`D` | put the last setting turned on that knob (held: free it) | the same | |
| `REC` | record what comes out as a WAV (`PLAY` starts, `STOP` ends) | the same | |
| `VALUE` turned | the **tempo** | the same | the same |
| `PLAY` tapped in time | **TAP TEMPO**: the tempo follows the taps (from the 2nd), without starting the music | the same | the same |

### The help

`F3` turns the **help band** on or off: two lines at the top of the screen, on every page, that say what the keys do here. It follows what you hold: `STEP`, a pad (one second), `TRK`, `FUNC` each have their own gestures. The top of the screen then grows a little, and the band takes the place of the track's name and volume, which come back for a moment when you change them; playback stays, small, on the right (in `GLOBAL`, the tempo too). It is on the first time; after that the app keeps your choice. Throughout the help, a sign says how to press: **an arrow pointing down** onto a key = once, **two arrows** = twice, **an arrow and a long key** = held (the opening screen and the manual's first line remind you). **A small curve with its points** = the automations, wherever the screen mentions them: next to a knob that moves, in `GLOBAL`, in the help and the questions. In an `A`-`D` menu, it reminds you that `TRK` changes menus, that `OK` leaves them and that a letter held puts that knob's setting back to its default; if one of the settings shown has automations, it shows how to remove them instead (`CLR` + the knob).

`F3` held opens the **manual** for the current screen, with its `FUNC` shortcuts and those that work everywhere; `▲ / ▼` scroll it, `F3` again closes it. In the manual, `VALUE` changes the language (French / English); turning `A-D` opens the knob test (the detents received from the unit, the time between them; `▲ / ▼` returns to the manual). The processor's load is no longer on the screen, except for a small chip at the top right when it is close to its limit (over 75 % for a few seconds): stop adding things, or remove an effect, and it goes away by itself. If the chip **blinks**, the unit is shortening the end of some notes so that the sound never crackles; and if the setting being turned can't be heard because of that, the screen says so (`BLUR: CPU FULL`, the same for `RELEASE` and `MIDI ECHO`). The load is written in the journal on the card (`DEBUG.TXT`) each time you stop.

---

## 9. Key by key

![What does what: the upper row chooses the track, the lower row plays, the STEP keys place notes, and the main keys](img/en/controls.svg)

| Key | Tapped | Held | With `FUNC` |
|---|---|---|---|
| `FUNC` | the screen's `FUNC` shortcuts | + a key: its shortcut | |
| `REC` | record the pads and knobs; `F4`: export the song | a sound from the microphone; `SET` page, stopped: export the set | record what comes out (`PLAY` starts, `STOP` ends) |
| `F3` | the help band, on or off | the manual for the screen | |
| `F4` | the songs; `SET` tab: play them in a row; `TAKES` tab: recordings and exports | music stopped: [simple mode](#simple-mode-for-learning) | |
| `PLAY` | start; during playback: everything muted comes back (`FUNC + CLR`: as before) | | tapped in time: the tempo |
| `STOP` | stop, and write to the card | | |
| `F7` | `GLOBAL`: the whole song; when a track is chosen, the knobs go back to `GLOBAL`, the screen stays | all the automations | |
| `F8` | the track's sound; drums: `SOUND` tab, `IMPORT A KIT`; `STRETCH` tab: stretch, transpose | the song's recorded sounds | |
| The 2 keys under the screen | the bar; `GLOBAL`: the block; `F4` and `F8`: the tab above | | duplicate the bar, block, song or place before / after (`F8`, `TAKES`: the tab) |
| `▲ / ▼` | the row (a sound, a note; `GLOBAL`: a track or the song); lists: choose | the note goes up or down, with a pad or a `STEP` held | copy / paste |
| `◀ / ▶` | the note before / after; `GLOBAL`: the loop of the line's automations; lists: the family | | duplicate before / after |
| `OK` | a menu open: leave it; add or remove a bar; `GLOBAL`: the block on or off; lists: pick; question: yes | | redo |
| `CLR` | clear what is chosen | the whole screen; + a knob, a `STEP`, a pad: that alone | undo |
| `VALUE` | turned: the track's volume (the `GLOBAL` line: the depth of the automations; `F4`: the song's drawing); pressed: the mix (`F4`: the song's name) | | turned: the tempo |
| `A` `B` `C` `D` | turned: 4 settings; pressed: open that group | that setting to its default | put the last setting turned there; held: the starting one |
| `STEP 1-16` | add or remove the note; `F4`: open a song; `SET`: choose a place | set that note alone | |
| `OCTAVE − / +` | the pads' octave and the page, in `GLOBAL` and in a set that plays too; drums: steps 17 to 64 | | |
| `TRK 1-7` (upper row) | choose the track; again: its menus, one after the other (`OK` leaves them); `GLOBAL`, a set that plays: mute or not; held + a knob or a pad: choose it | solo once let go, everywhere, if nothing else was used (held again: the mutes from before) | |
| The 8 pads (lower row) | play | + another key: [two-key gestures](#holding-one-key-and-touching-another) | |

---

## Lofi-12 XT and CyDrums: volunteers welcome

**What about the other Sonicware units?** EasyDAW is made and tried on the SmplTrek. The **Lofi-12 XT** and the **CyDrums** have the same circuit board, the same screen and the same keys in the same places: it should work. As far as we know, **nobody has tried it yet** on a real one. We have only checked in the emulator that the same app starts, plays and stops when told it is on each of the two.

### The keys

Only the printed names change. In this manual the keys have the SmplTrek's names; here is where they are:

<img src="img/en/other-units.png" width="700" alt="The keys of the Lofi-12 XT and the CyDrums, and what they do in EasyDAW">

| Printed on the key | In EasyDAW |
|---|---|
| `func` | `FUNC` |
| `PTN` | `REC`: record |
| `COPY` | `F3`: the help |
| `PAD` | `F4`: the songs |
| **`● REC`** | **`PLAY`** |
| **`▶`** | **`STOP`** |
| `MIX` | `F7`: `GLOBAL` |
| `MUTE` | `F8`: the track's sound |
| The 7 upper pads | `TRK 1` to `TRK 7`: the tracks |
| The 8 lower pads (`TRK 1` to `TRK 8`) | the 8 pads that play |

The trap is in yellow on the picture: `● REC` starts the music, and `▶` stops it.

### Before you try

- You need **Enaga**, in your unit's own file: `Lofi-12 XT.bin` or `CyDrums.bin`, on [Enaga's page](https://github.com/seawaffle/enaga/releases). **Its author marks them as untested.** The `SmplTrek.bin` file is not for these units.
- **Know how to go back first.** Download your unit's official update from Sonicware's site and keep it at hand. To put it back: copy it to the root of the card, switch on while holding `PAD`, then choose `SYSTEM UPDATE`. These are Enaga's own instructions.
- Back up your SD card, and plug in USB or fit new batteries during the installation.
- You try it at your own risk. If you are not at ease with these steps, wait until someone else has done it.

### Tell us

Whether it works or not, **[write a message here](https://github.com/komak1983/easydaw/issues)** (it takes a GitHub account, free), in French or in English. What helps us:

- your unit, and the versions of Enaga and EasyDAW;
- whether the app starts, and whether the screen, the pads, the knobs and the sound respond well;
- which keys get in your way, and where you would put `PLAY`, `STOP` and `REC`.

We will adapt the keys to these units from what you tell us.
