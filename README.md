# EasyDAW

**English** | [Français](README.fr.md)

https://ko-fi.com/komakzik

> **[Notes for developers](docs/DEVELOPERS.md)**: what we learned making an app run fast and well on the SmplTrek / Enaga.

<p align="center"><img src="docs/img/ecran-ouverture.png" width="256" alt="EasyDAW's opening screen the first time: a drawn groovebox, the name EASYDAW, and the choice between FRANCAIS and ENGLISH"></p>

<p align="center"><b><a href="https://komak1983.github.io/easydaw/">Try EasyDAW in your browser</a></b><br>Nothing to install: mouse, keyboard or fingers. No microphone there, and nothing is kept when you close the page.</p>

https://github.com/user-attachments/assets/76568070-5425-4601-a2e0-698c41ea82cf

A groovebox that is **simple to start and deep to explore**, for the **Sonicware SmplTrek** running the [Enaga](https://github.com/seawaffle/enaga) firmware (v1.0.0 or later).

- **Simple to start**: pads, steps, **PLAY**. A beat runs in a few seconds, with no menus to dig through.
- **Deep to explore**: synthesis, sampling, a looper, and settings you can record step by step.

**In short**

- **7 tracks**: drums, three instruments (bass, piano, pad... your choice), and three tracks for recorded sounds, including an 8-track looper.
- **A 16-step sequencer**, with up to 4 blocks per song (a block is a group of 1 to 4 bars).
- **Effects** on every track, **MIDI** in and out, **64 songs** on the card.
- **Sets**: songs follow each other without a gap, each coming in and going out its own way, with the set's own automations. You play over it, keep those notes, and export the set as one WAV.
- **A simplified mode for learning**, with its own 32 songs.
- **Made for the stage**: during playback nothing is written to the card, unless you are recording straight to it; everything is saved at `STOP` or when you change songs.

## The sounds

**The drums** (TRK 1) are modelled, in the manner of analog drum machines: a body, noise, an attack click and resonances. There are 7 kits of 8 sounds, and any pad can also take a recorded sound. `VARIATION` makes each hit slightly different from the last, and `RING` gives any of them a note, from a bell to a robot.

**The instruments** (TRK 2 to 4): 26 of them, any one on any of the three tracks. They are computed live, using several methods:

| Method | Instruments |
|---|---|
| Modelled string | `GUITAR` (finger, pick or bow), `CIMBALOM` (two struck strings a note), `UPRIGHT` (pizzicato or bow) |
| Modelled tube | `FLUTE`, `CLARINET`, `OBOE`, `SAX` |
| Resonances of a struck object | `PIANO`, `MARIMBA`, `KALIMBA`, `METAL` (from a xylophone bar to a bell and a plate) |
| Voice, through vowel filters | `CHOIR` (A, E, I, O, U) |
| FM | `RHODES` |
| Classic synthesis | `BASS`, `ACID`, `SOFT`, `PLUCK`, `TUBA`, `PAD`, `STRINGS`, `CELLO`, `ORGAN`, `SHAKU` |
| 8-bit | `8B BASS`, `8B PIANO`, `8B PAD` |

**The effects** are the same on all 7 tracks: filter, space, dynamics and several kinds of distortion that keep the lows clean. When you turn a setting, a drawing shows what it does.

**Three processors at work**: beside the main processor, the SmplTrek has two small ones (the PRUs). EasyDAW gives them the song's reverb, `DUB` and the voices' `BLUR`, which leaves the main processor to the instruments. [How it works](docs/DEVELOPERS.md#the-two-chips-effects-on-the-prus).

**Everything can be automated**: a knob turned while recording is played back as you moved it, on a loop of each track's own. The `AUTOMATIONS` screen (`F7` held) shows everything that moves in the song, with its curves, and lets you remove what you like.

![AUTOMATIONS: a line per track with its curve, then one track's settings one by one](docs/img/en/automations.png)

**The sequencer can vary by itself**: ghost notes, gaps, a neighbouring sound now and then, a more human touch, and a MIDI echo that plays the notes again. At 0, everything plays exactly as written.

**Sampling** is still there, on the last three tracks, from the microphone or the input:

- **SPLIT** (TRK 5): a recording of up to 6 seconds, cut automatically into 8 slices, one per pad.
- **KEY** (TRK 6): a recording of up to 6 seconds, played at different pitches like a keyboard.
- **LOOPER** (TRK 7): an 8-track looper, one track per pad, which can play together. The first 7 are loops of up to 16 seconds, recorded in time while the music plays, with layers on top; the 8th, `SONG`, holds one long recording, up to 3 minutes.

A recorded sound can be stretched or transposed, each without changing the other. A whole song can be exported to the card, one WAV per track, for other software or to go back into the LOOPER.

## The app in pictures

| Drums | Piano | The whole song (`F7`) |
|---|---|---|
| ![A drum beat over 16 steps: kick, snare, hi-hat](docs/img/en/drums.png) | ![Piano notes, short and long](docs/img/en/piano.png) | ![GLOBAL: the 7 tracks, and the 4 blocks at the bottom](docs/img/en/global.png) |
| **Choose a sound (`F8`)** | **Shape the instrument** | **The track's effects** |
| ![The list of instruments, on GUITAR](docs/img/en/instruments.png) | ![GUITAR's SYNTH menu: HAMMER, BODY, SUSTAIN, DETUNE](docs/img/en/synth.png) | ![TRACK, SPACE: the delay being turned, with its drawing](docs/img/en/track.png) |

![What does what: the upper row chooses the track, the lower row plays, the STEP keys place notes, and the main keys](docs/img/en/controls.svg)

---

## Installing

**Without Enaga on the SmplTrek yet**: on the [Releases](https://github.com/komak1983/easydaw/releases) page, download **easydaw-enaga-carte-sd.zip**. It holds [Enaga](https://github.com/seawaffle/enaga) (by seawaffle, MIT licence), EasyDAW and `READ-ME.txt`, which explains how to install them and how to go back to Sonicware's firmware. For the SmplTrek only.

**With Enaga already installed**:

1. On the [Releases](https://github.com/komak1983/easydaw/releases) page, download **easydaw-carte-sd.zip** (under "Assets") and unzip it.
2. Copy the `ENAGA` folder to the root of the SmplTrek's SD card (if it is already there, agree to merge). **When updating**: first copy the card's `ENAGA/DATA/EASYDAW` folder to the computer. A song saved with 2.1 no longer opens in an older version.
3. On the unit (with Enaga 1.0 or later), choose **EASYDAW** in the menu.
4. On the very first start, choose the language: `◀` **FRANCAIS** or `▶` **ENGLISH**. It is kept on the card; to change it later, turn `VALUE` in the manual (hold `F3`).
   The app was translated into English by **Robert Taylor** ([the fork](https://github.com/robthecunninglinguist-web/easydaw-en)). Thank you!

(The `EASYDAW.ENA` file on its own is for Enaga's Apps page; to install it by hand, name it `APP.ENA` and put it in `ENAGA/APPS/EASYDAW/`.)

**A Lofi-12 XT or a CyDrums?** EasyDAW should work on them, but nobody has tried it on a real one yet. Volunteers welcome: [the keys, and what to know first](docs/MANUAL.md#lofi-12-xt-and-cydrums-volunteers-welcome).

---

## The first few minutes

1. **Choose a track**: the upper row of pads (`TRK 1` to `TRK 7`). TRK 1 = drums, TRK 2 to 4 = instruments, TRK 5 to 7 = recorded sounds.
2. **Play**: the 8 lower pads play the track. On an instrument they always stay in the scale: no wrong notes.
3. **Place notes**: `▲ / ▼` chooses the row (a sound, a note), then the `STEP 1-16` keys add or remove the note on each step.
4. **Listen**: `PLAY` starts, `STOP` stops and saves the song (`STOP: SONG SAVED`).
5. **Change the sound**: `F8` (the pencil).
6. **Record what you play**: `REC` then `PLAY`. The pads you play and the knobs you turn are kept.

That is all you need to get a first beat going. To go as far as two songs in a row, key by key: **[Your first 10 minutes](docs/MANUAL.md#your-first-10-minutes)**.

---

## For learning: simple mode

| A track | The songs | A set |
|---|---|---|
| ![A track in simple mode: the grid, and the 4 knobs as pictures](docs/img/en/simple-track.png) | ![The simple mode's songs, as cards](docs/img/en/simple-songs.png) | ![A set of the simple mode: one song in each place](docs/img/en/simple-set.png) |

With the music stopped, **hold `F4`**: the app becomes very simple. Each button does one thing, there are no settings menus, and this mode has its own 32 songs, apart from the others: you can try anything without harming your songs. Place notes, record your voice, make your own drum sounds and play the songs in a row. To leave it, hold `FUNC` and `F4` together for 3 seconds. [All about simple mode](docs/MANUAL.md#simple-mode-for-learning).

---

## Gestures worth knowing

- **The track's menus**: touch the track's `TRK` again to open its menus, in the order **MIDI > SYNTH > TRACK**; touch it again for the next one, and after the last one comes the first again. **`OK`** leaves them. They reopen where you left them. **Hold** a `TRK`, on any screen, then let it go to solo that track (the others are muted), and again to bring everything back as before. A pad played meanwhile: no solo.
- **Knobs A, B, C, D**: most of the time, **pressing** a knob opens a group of 4 settings, turned with the 4 knobs; `OK` leaves it. **Hold** a knob to put its setting back to its default. Outside the groups, the 4 knobs already have a useful setting each; to change one, turn a setting in a menu, then press `FUNC + A` (or B, C, D).
- **`VALUE`**: turned, the track's volume; pressed, its mix. In `GLOBAL`, `▲ / ▼` choose a track or the song, `◀ / ▶` the length of its automations' loop (from 1/2 to 16 bars); on the `GLOBAL` line, `VALUE` sets the depth of all the automations. While recording, its ring beats time: **white** on the first beat of the block, **yellow** on the first beat of the other bars (blue on tracks 2 and 3), the track's colour on the other beats.
- **Tempo**: hold `FUNC` and tap `PLAY` in time.
- **Keeping a sound recorded from the microphone**: during playback it waits in memory (`SAVED AT STOP`). Press `STOP` and wait for `STOP: SONG SAVED` before switching off (a few seconds, up to 12 after a `DUB`).
- **`STEP` held**: edit that note alone (velocity, length, pitch...). Turning `A-D` without pressing raises or lowers the setting assigned to that knob, for that note only.
- **`CLR`** clears only what the screen shows: once = what is chosen, held = the whole screen (after a question), with a knob, a `STEP` or a pad = that alone. **`FUNC + CLR`** undoes, **`FUNC + OK`** redoes.
- **`FUNC`** is for shortcuts: `FUNC + ▲` copies, `FUNC + ▼` pastes, everywhere.
- **`F7`** shows the whole song (`GLOBAL`), **`F7` held** all its automations, **`F4`** the songs on the card.
- **Lost? `F3`** shows what the keys do at the top of the screen, and follows what you hold (`F3` again turns it off). **Hold `F3`** to open the manual for the current screen (`▲ / ▼` scrolls, `F3` again closes it). Tap `FUNC` alone to see the `FUNC` shortcuts.

---

## Going further: the manual

Everything else (each menu, each setting, the microphone, blocks, MIDI, and all the shortcuts sorted by gesture) is in **[the manual](docs/MANUAL.md)**. On the unit, hold `F3` for the built-in one.

It is laid out in layers, from the bottom up, like the unit's keys: **NOTE** (playing) → **SOUND** (the instrument) → **SEQUENCE** (repeating) → **TRACK** (the effects) → **GLOBAL** (the whole song) → **SET** (songs in a row).

---

## Comments, questions, bugs

Feel free to comment, ask a question, suggest something or report a bug: **[write a message here](https://github.com/komak1983/easydaw/issues)** (New issue; a free GitHub account is needed). In English or in French, a single sentence is enough.

For a bug, it helps to say what you were doing, on which screen, and the version you use. A photo of the screen helps too.

---

## For developers

Everything we learned writing EasyDAW is on **one page: [docs/DEVELOPERS.md](docs/DEVELOPERS.md)**. It is all free to use: help yourself.

- **The cache, not the arithmetic**: on this unit the limit is the processor's cache (256 KB for code and data). [What worked](docs/DEVELOPERS.md#the-one-thing-to-know-the-cache-is-the-bottleneck-not-the-arithmetic), and [keeping the sound's code in the fast block](docs/DEVELOPERS.md#keep-the-sounds-code-in-the-fast-block-check-it-after-every-change) (`tools/hot_check.py`, `tools/hot_text.txt`).
- **TI's free compiler (cl6x)** for the audio loops: half the processor load, and GitHub downloads it on its own. [How to](docs/DEVELOPERS.md#loops-give-the-hot-ones-to-tis-compiler).
- **Two chains**: the open track is computed at the last moment (responsive pads), the others ahead, in free time: [how](docs/DEVELOPERS.md#two-chains-the-track-played-by-hand-live-the-others-well-ahead).
- **Computing the sound 7 blocks ahead** (9.3 ms) to absorb the peaks: [the buffer](docs/DEVELOPERS.md#absorbing-the-peaks-left-compute-the-sound-a-little-ahead-appaheadhpp).
- **Drums, voices, basses and several winds at 24 kHz**, their highs made again afterwards: [half the work](docs/DEVELOPERS.md#half-the-rate-where-the-ear-allows-24-khz).
- **The two small processors (PRUs)**: running effects on them, and what to know first: [the two chips](docs/DEVELOPERS.md#the-two-chips-effects-on-the-prus).
- **A GCC compiler fault** that shifts a write, and the safeguard in the build: [the address bumped twice](docs/DEVELOPERS.md#a-compiler-fault-to-look-for-an-address-bumped-twice).
- **Encoders**: what Enaga really sends, and an acceleration that feels right: [the method](docs/DEVELOPERS.md#encoders-one-detent-an-event-accelerate-by-the-time-between-detents).
- **A journal on the SD card** instead of photos of the screen: [how](docs/DEVELOPERS.md#a-journal-on-the-card-instead-of-photos).
- **Measuring in the emulator**, block by block: [the method](docs/DEVELOPERS.md#measuring-the-emulator-reproduces-the-unit).

---

## Thanks

EasyDAW would not exist without the work of a whole community around the SmplTrek. Thanks to:

- **[seawaffle](https://github.com/seawaffle)**: [Enaga](https://github.com/seawaffle/enaga), the free firmware and app platform EasyDAW runs on; [smpltrek-re](https://github.com/seawaffle/smpltrek-re), the reverse engineering and the emulator we used to measure and hunt down clicks; and the apps that showed what the unit could do ([Chop](https://github.com/seawaffle/chop), [femto8-enaga](https://github.com/seawaffle/femto8-enaga), [enaga-fm1](https://github.com/seawaffle/enaga-fm1)).
- **[Devko](https://github.com/Devko)**: [STRATA](https://github.com/Devko/STRATA), the techno groovebox for Enaga, which led the way: arranging code for the cache, and building the audio with TI's compiler.
- **Robert Taylor**: EasyDAW's English translation ([the easydaw-en fork](https://github.com/robthecunninglinguist-web/easydaw-en)).
- **Phil Millman** and [altstrument.org](https://altstrument.org) ([the repository](https://github.com/philmillman/altstrument)): the catalogue of firmware and tools for instruments, which helps people find all these projects.
- **Perry R. Cook and Gary P. Scavone**: [The Synthesis ToolKit (STK)](https://github.com/thestk/stk), the source of the ideas behind the flute, clarinet and saxophone.
- **Texas Instruments**: the free compiler (cl6x) for the unit's processor.
- The SmplTrek community's other tools: [STK Builder](https://github.com/rveitch/stk_builder) (Ryan Veitch), [STK Forge](https://github.com/gaumondp/stk-forge) (Patrick Gaumond), [smpltrek-loopstart](https://github.com/worthbeer/smpltrek-loopstart) (worthbeer), [ChickenOS](https://github.com/JaDogg/ChickenOS) (JaDogg).
- And **Sonicware**, for the SmplTrek.
