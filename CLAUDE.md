# EasyDAW: notes for Claude

A groovebox (simple to start, deep to explore; not a kids' toy any more, owner 20 Dec) for the Sonicware SmplTrek running Enaga 1.0 (C++, no libc on the device). The owner writes in French and
tests on the device; replies to them are short and in simple French.

## Where things are
- `app/app.cpp`: the whole UI (keys, pads, knobs, screens, LEDs, help texts, loading and saving). Main context.
  Look up a screen by its `Mode` (`kPlaying` base, `kTrack` pencil F8, `kSettings` F7, `kOverview` F4, `kSongs`, `kSounds`, `kHelp`).
- `app/groove.hpp/.cpp`: the engine (sequencer, params, movements, mix, render) and the `Song` file format with its
  upgrades (`SongVxx`, `upgrade()`, `to_v19()`). Audio context except setters. Bump `kSongVersion` on any layout or
  range change and add an upgrade path.
- `app/mods.*`: the colour stage of TRK 2-4 (tilt, chorus, vibrato, noise, peak, hard wave, octave); the synthesis lanes (`synth_*`) live in `groove.hpp`, kept in `SYNTH.BIN`.
- `app/lang.*`, `app/lang_en.inc`: FR/EN. Texts stay French in app.cpp; every screen text goes through `say`/`say_mid`/`say_right`/`tr` (never `canvas.text` directly), and its English goes in `lang_en.inc` (`host_test.py app lang` checks lengths and that English read again stays the same). Language in `LANGUE.BIN`, asked on the first opening, VALUE in the manual (F3 held). The help band (F3, `Mode`-aware: `band()`): two lines of the top, a gesture added or moved changes it and the manual (`help_lists`); in both, `*` `"` `=` are drawn as an arrow down onto a key (pressed once), two (twice), one on a long key (held): `press_mark`. The automations are a sign too, never a word: `auto_mark` (11 by 7), `$` and a space in any text (a second space before a word).
- The mode song (F4, tab SONG; "SET" in English): `app/chain.hpp` (what is kept, what it does at each moment: host test `chain`), `app/decks.hpp` (two `Groove`, one on
  air, the other filled from the shelf of `storage.*`; `groove_` is the one on the screen), `app/chain.inc` (loading, playing, gestures), `app/chain_screen.inc`.
  The child's (`app/simple.inc`, `app/simple_song.inc`): the same engine and gestures, 4 songs of its own (16 to 19), live only (nothing recorded); C, D: how a place begins and ends, no window of the passage (simon, 26 Dec). Its automations (simon, 26 Dec): `simple_writes`, `simple_moving`,
  the FILTRE's three lanes together (`filter_turn`), GLOBAL's loop on its 16 steps; all that is turned while REC is on is one thing to undo (`pass_begin`). FUNC + CLR undoes, FUNC + OK does it again, as for the adult; FUNC alone changes nothing (`simple_undo`; simon, 26 Dec). A STEP held (force, pitch, length, octave: `simple_step_key`), CLR held or with a STEP, a pad, F3's help (`simple_help`) as for the adult; a key refused says so. F4: the arrows choose (`simple_at_`), OK opens, FUNC + UP / DOWN copy the one chosen onto the place chosen,
  never onto a morceau (`simple_there`). F8 on the drums: a pad touched, that sound alone (`one_drum`), TRK 1 the kit. The adult opens a copy of a child's
  morceau (F4, after the 4th bank: `kid_list`, `adopt`, `adopted`; simon, 26 Dec): `Groove::twice_as_many_steps` puts its half-speed clock back at the tempo shown, 16 steps on 32, so a setting counted
  in steps joins it. A new per-song
  state outside `Groove` goes in `Desk` (`set_down`, `take_up`); a new file of a song goes through the shelf (`read_slot_bytes`).
  A copy a place (simon): `Place::slot` is a copy's number, `slot_of()` its slot (`kChainFirst` on, 64 a song); `chain_choose`, `bring` make it from one of the 64 (the child: of the 32).
  Places may share a copy until one of them is changed: `before_write`, `split_open()` fork it. On the card (`known.inc`, `storage.*`; host tests `copies`, `keeper`): `SONGS/SONG01`
  (`SIMPLE1`) with `SONG.BIN`, `AUTOS.BIN`, `LISTE.TXT` (to read), `M01`... (a copy: its settings and `SONS.TXT`), `SONS/` (the recordings, named by what is in them, shared by
  the copies; one nobody uses goes once stopped, `clean_copies`).
  While it plays: TRK cuts, A-D are GLOBAL's, a TRK held its own, VALUE a volume (`song_turn`, `song_cut`); OK goes down (the morceau alone, `chain_hold`), F4 back up (`chain_out`).
  The song keeps a difference only (simon), never written in the morceau: `chain::Tracks` (`AUTOS.BIN`; owners 0-6 the tracks, 7 GLOBAL, 5 lanes each, 128 points over the
  place, its FOIS included), `chain::Aim` (which setting, how it adds: per cent, clamped, or a choice put in its place), read in the engine by `Groove::song_lines` (into `col_`, or
  `song_v_` for what is read with the notes: `line_value`). A line belongs to its place: moved with it, not copied. Live (`chain::Live`), it lasts as long as the same morceau.
  F7 on that page: a line's five along the places; held (`song_lines_`): one place's, 8 lines, then one line's rows, the last the cuts or TEMPO (`kSongExtra`); VALUE draws (`song_draw_turn`).
  F7 = the whole song's settings, everywhere (simon, 26 Dec; `to_global`): the knobs on a track, back to GLOBAL and the screen stays; already there, it opens or closes its screen. In the song a track chosen stays
  chosen (`song_track_`, until F7, another or STOP), A-D and VALUE its own (`song_owner_now`), its name always on screen.
  The pads play a track over the song: the TRK held last (`song_pads`; simon, 26 Dec); with REC their notes are kept, one long track on top of the morceaux's own, never in their place: `chain::Notes`
  (after the lines in `AUTOS.BIN`), `Groove::song_tick`, `song_note` (`kSongStep`); a track cut silences the morceau's notes, not these. Recorded and edited in `app/song_notes.inc` (F7, tab NOTES): the same
  TRK adds, another replaces the bar, FUNC + CLR takes back the last take alone. A bass: the song's note first (`song_holds`). A place's notes move with it, aren't copied. Host test `notes`.
  `app/song_export.inc`: REC held, stopped: the whole song worked out off line by the very engine that plays it, one stereo WAV in PRISES (LOOP: one round); FUNC + REC, then PLAY: what comes out, live.
  A track cut while the song plays stays cut over the next places, until given back or STOP (simon, 26 Dec: the hand first; child too): `song_cut`, `chain::Live`; with REC written in each,
  what was there taken away only as it passes (`sweep_cuts`), never when the song has gone back (LOOP). PLAY there: `song_all_heard`. LOOP (`Chain::loop`): a card right after the last place (`is_end`), A to the left.
- `app/kit.inc` (included in app.cpp): the user's own drum sounds (simon, 25 Dec). F8 on TRK 1: tabs INSTRU, SON, ETIRER (`pencil_page_` 0, 2, 1), SON's four (`kDrumFour`);
  IMPORTER UN KIT under the lists: `app/kits.*` reads the folders of `KITS` a little each `step()`, stopped only (host test `kits`), 2.5 s at most. Whatever gives a pad another sound calls
  `drum_whole` (DEBUT, FIN back). DEBUT, FIN: strip lanes `Groove::kDrumCut` (`cut_target`), one drum's, never an A-D of the base screen. Every SYNTHESE knob acts on a recorded sound too
  (`DrumVoice::shape_sample`), nothing at 0: bit for bit the recording; TENUE's loop is looked for by `Groove::settle_holds`.
- `app/autos.inc`: the AUTOMATIONS screen (F7 held): GLOBAL with another drawing (`autos_`), 8 lines, then a line's settings one by one. An automation is a kind and a number (`auto_code`)
  as the engine keeps it, by name (`auto_name`): a new kind of movement goes in `each_auto`, `auto_clear`, `auto_value`. One line looked at a frame, never all (the cache).
  A line opened: VALUE draws the curve chosen again in REC + PLAY (`autos_draw_turn`, by `target_turn`; `held_as_`: as if that curve's own pad were held, or none).
  LEFT/RIGHT there: that curve's loop alone (`autos_loop_turn`; `Loops::apart`, GLOBAL's in the last lane of `Autos::mv`), over its line's or the blocks'. So where a curve is, is asked for its lane:
  `lane_own`, `rec_lane`, `held_step(.., lane)`, `master_step(p)`, never `own_loop(t)` alone.
- `app/opening.inc`: a song opened (simon, 25 Dec: never immediate when it can't be, and then it says so). `SongReader` (`storage.*`) reads its files into RAM first, the song before still whole
  (`read_ahead`; the CHARGE screen after 0.3 s, `draw_opening`), then `open_slot` opens it all at once. A new file of a song goes in `kOpenFiles` too, or it is read from the card with the screen held.
  What still comes after (the LOOPER's long tracks, an ETIREMENT to work out): `watch_load`, `track_waits` (icon grey), `say_not_there` (a pad says why it is silent).
- `app/names.inc`: the songs' names (F4 is a list; VALUE pushed) and the takes', one keyboard for both: 16 STEP and 15 pads = 26 letters and 5 drawings (`kFavouriteIcons`;
  the children's cards have 16, `kKidIcons`; simon: few drawings, no meaning given). 7 letters (8 for a take), only what a computer's file name takes: they go in the export's
  folder and its mix (`export_folder`, `mix()`). `TITRES.BIN`; `copy_title`, `forget_title` go with whatever copies or deletes a song. Never through `tr`.
- `app/known.inc`: what the card holds, in RAM (simon, 25 Dec: F4 while playing opens no file; it took 390 reads, a second or more, and lost sound). Looked at once as the app opens,
  a piece a pass (`look_card`): songs there (`has_song_`, `simple_song_`), tempos, names, drawings, the mode song's orders, the takes. What saves, copies, names or deletes keeps it true
  (`song_known`, `forget_title`, `copy_title`, `chain_store`); a free place is asked with `taken()`, never `slot_has_song` alone. An order changed while it plays waits for STOP (`orders_due_`).
- `app/pictures.*` (`pictures.inc`: the icons, 11 by 9): the effects in pictures, by a setting's French name (`kNamed`); a small icon by the knob, a larger
  picture in its place for `kSeenMs` after a turn (`draw_bank`). FORME, LARGEUR ONDE, SYNC: the small icon is the wave as set (`draw_wave_icon`). What shapes an effect (`kShapers`, `app.cpp`) is found by name in the group, so moving a knob breaks
  nothing; renaming one means renaming it in `kNamed`, `kShapers` and `kFamilies`.
- The base screen's A-D: `start_knob` (4 settings per instrument, by role: filter, movement, note's shape, star), `knob_of` (what a knob moves now), FUNC + A-D's choices in `assigned_`, kept in `BOUTONS.BIN`. A setting renumbered or renamed: check both and the manual's table.
- `app/master.*`: global effects (`MasterFx`), `Mastering`, `Limiter`, `Blur`. `drums/bass/keys/voice.*`: instruments.
  `bounce.*`: the export (REC on the songs' screen), a WAV a track and the mix, computed off line (`render_stems`; host test `bounce`).
  `stems.*`: such a folder, or any folder of WAVs put in EXPORT, on the LOOPER's pads in a new song or this one (OK at the export's end, or TRK7 in F4 page 2): in RAM, what doesn't fit streamed from the card
  (`StemTracks::step`, `Groove::set_stem`, `mix_stems`); the song keeps the names and SUIT TEMPO a pad and a recorded loop's own tempo (`set_loop`, `Groove::set_loop_base`)
  (`PISTES.BIN`; F8 page 2, D: `pencil_two`). Journal: line K (TROU: late, AVANCE: ms ahead, LU: ms a read).
  `aside.hpp`: a song pasted (F4) while it plays: its files as they are then, in RAM (`set_aside`, the sounds not yet on the card a little a pass), written at STOP by `copy_some`; a new file of the song joins `set_aside`, `copy_file`, `copy_part`, `delete_slot`.
  `shapes.*`: ETIREMENT, TRANSPOSE, MODE of each recorded sound (F8 page 2, never per step): worked out off line from the recording by
  `reshape.*` (hits / held / voice, each clean or dirty; the inner loops in `reshape_loops.ti.c`), played by `Groove::wear`, kept in
  `FORMES.BIN` and `FORME<nn>.WAV`; whatever changes a recording calls `shapes_.reset` (host test `shapes`). CALAGE (LEFT/RIGHT there): `Set::fit`, an exact length in frames, and its `tempo`, which SUIT TEMPO starts from (`loop_base`). No step of `Reshaper` keeps the main context over half a millisecond or so without `rest()` (the sound's jobs go on in it), and nothing is begun within `kShapeWaits` of a turn while playing. simon: attacks never blurred,
  no note added, no grain repeated.
  `recorder.*`: mic recording, slicing, loop fitting. The input is opened at the start (`watch_mic`), never as a take begins: switched, it is
  silent for 10 ms and then noisy for 0.3 s. The built-in one goes through `cut_rumble` (70 Hz). `sound_start`, `sound_end`: the sound without the time
  taken to begin or to reach REC (simon); KEY keeps it all and has DEBUT and FIN put there (`easy`), the others are cut only when sure. A take while the music plays is never moved. `Gate`: the room's hiss (`Recorder::room`) lowered 14 dB between sounds, ahead by `kSees`; never the length. `storage.*`: SD files.
  `takes.*`: the LOOPER's takes while the music plays: the mic rolls in a ring, a take is a piece of it (1, 2, 4 bars), put in place 0.45 s before its end;
  layers, the last one's sound kept aside (`flip`). A muted loop goes round unheard (`kLoopUnheard`), `Groove::join` starts one where it would be (host test `takes`).
  `tape.inc` (included in app.cpp): the LOOPER as a cassette (simon, 24 Dec; F8, tab K7): CALEE on the bars, LIBRE one speed for the 8 pads
  (`Groove::run_tape`), read and written (`Takes::put_free`, from the places kept by `log_tape`); in LIBRE it has SCRATCH's knob (`tape_target`), SCRATCH silent.
  Its mode, speed, GARDE are strip lanes the LOOPER had no use for (`kTapeLane`...): no change of the file. MODE SIMPLE uses the same `tape_press`, `Takes::tape` (test `takes`).
- `app/chips.*` (`chips_code.inc`, `tools/pru/*.S`): the song's reverb, DUB and the voices' FLOU on the unit's two spare processors, the same sums in C on a PC; the
  groove's own (`HalfReverb`, `Dub`, `Blur`) when a chip doesn't answer: a change of sound goes in both (host test `chips`; `docs/DEVELOPERS.md`, "The two chips"). Journal: line U.
- `app/loops.ti.c` (`loops.h`): the hottest inner loops in plain C, built by TI's cl6x (software-pipelined, 2-5x GCC;
  CI installs it; GCC builds them without it). A new hot loop goes there (no branch/call/divide inside), its name in `[hot]`.
- `tools/build.py`, `tools/hot_text.txt`: the device build and its link order. `docs/DEVELOPERS.md`: speed notes for any Enaga app.
- `app/tests/groove.cpp`, `app/tests/recorder.cpp`: host tests (engine only; app.cpp is checked by the device build).
- Docs, each in both languages, changed together: `README.md` (English, shown first) and `README.fr.md`, a short first guide; `docs/MANUAL.md` and
  `docs/MANUEL.md`, everything, same headings and tables in the same order; screens in `docs/img/en/` and `docs/img/` (taken in the emulator).
  `docs/plan-touches.html` (keys) and `docs/carte-encodeurs.html` (knobs) are made from the manuals' tables: `python3 -B tools/doc_maps.py` after a change.
  `docs/img/ecran-batterie.png` is the cover altstrument.org shows (read from main): keep its name. `web/`: the try page, the app itself in WebAssembly
  (`web/build.py` makes `app.wasm`, not committed), every control where it sits on the unit, no starting song (simon); `web/check.mjs` plays it in Node, and `build.yml` puts it online from main with the public build. A gesture changed: check `FKEYS`, `HINT` and `MOVES` in `page.mjs`.
  Names in the English docs are the screen's own (`app/lang_en.inc`).

## Rules from the owner
- Robert Taylor's credit for the English translation (README "Merci", top of `lang_en.inc`) stays forever.
- Every parameter is recordable per step. Most settings range 0-127 (Song v26; two-way ones such as pans, FILTRE and the voices' HAUTEUR -64..64; DUREE, tempo, swing, EQ dB keep their own range). Lower 8 pads always play notes.
- A song made ready in the other groove while one plays (`fill_next`, `open_slot`): in pieces, `rest()` between them (`Groove::rest_with`, `copy_resting`); in one go it held the sound 16 ms (lost blocks 2 s after a passage, journals of 26 Dec). A file read there: a `rest()` too.
- A track played by hand (`touched_`, 4 s): what is recorded on it comes last (simon, 26 Dec; `kBehind`, `start_key`), the hand's notes keep the whole cap.
- Two fingers at most; FUNC only for hidden shortcuts. Menus in blocks of 4 (UP/DOWN block, LEFT/RIGHT page).
  CLR clears only what the screen shows (simon, 25 Dec), two levels: once = the chosen thing (note, line, knob turned last), at once; held = all the screen, always asked (`ask`).
  Held with something, in either order = that alone: a knob (its automation, the setting stays: `clr_turn`), a STEP (`clr_step`), a pad (`clr_pad`, asked; the LOOPER: its loop). The whole track as made: F8, held.
  Each goes through `clearing()` (undo, `Groove::Beside`) and says what went (`said`). Help screens show the main shortcut.
  In a list of sounds, UP/DOWN choose (and hear, stopped) and OK opens the sound's settings (`open_sound`, `open_recorded`, `loops_list`; simon, 23 Dec).
- REC: the hand first, on the screen too (`master_now`: what the hand holds, not the step playing). A knob's go (`Touch`, `Lane`): `kHandMs` after its
  last notch the hand is off, and the steps written since that notch take back what they had (`Back`, `go_over`), so the automation goes on (simon, 25 Dec); nothing there: the value stays,
  a bar or to the loop's end. What changes the tables under it (CLR, undo, a loop's length, another song) calls `end_touches()` first. A song's lines the same (`rec_was_`, `lane_back`).
- `Groove::settings_back` (F8, CLR held): a new setting must go back there. The small point: `target_changed`, `changed_groups`.
  An empty STEP held takes the nearest line's note (`take_note`), given back when let go. ROULEMENT and ACCELERE share `kRoll` (`roll_value`).
- A note's DUREE goes to 64 steps (4 bars, simon): the byte kept doesn't grow with it, so always through `note_quarters` / `note_code`. Longer than
  the track's loop, the track takes the bars it needs once the hand is off (`grow_for_length`).
- In a menu (A-D), the four groups are tabs at the top; the open letter pushed again does nothing, OK leaves and does that alone (`ok_quiet`: a second
  without touching the bars or blocks). TRK again: MIDI, SYNTHESE, PISTE, MIDI..., never out (simon, 25 Dec); TRK held alone, then let go: SOLO on every screen, nothing closed (simon, 24 Dec); anything else touched meanwhile (`trk_with`: a pad, a knob, a key) and it was held for that: no solo, no cut (simon, 26 Dec).
  GLOBAL and the song playing, the same (simon, 26 Dec: the hands do the same a layer up; all of it is decided as the TRK is let go): touched, cut;
  held alone, SOLO; held + a knob or a lower pad, that track is the line (`trk_choose`), as with UP/DOWN. A knob already turning keeps its own (`trk_knob`).
  OCTAVE there: the pads', as in a morceau; in the song the hand's own (`song_octave_`, `Groove::hold_octave`), until STOP, never written in a morceau.
  TRK held + STOP / PLAY: that track muted / heard, on every screen (`trk_stop_play`, before each screen's own keys); STOP never stops the music with a TRK held. PLAY's
  mutes come back with FUNC + CLR (`play_unmutes`, `undo_mutes`; simon, 25 Dec).
- One rule for what a knob sets (simon, 23 Dec): a STEP held, that step; a pad held, that sound; nothing held, the whole track. The drums, a menu open
  (simon, 29 Dec): the pad touched stays the one set once let go (`menu_drum_`), TRK 1 or closing the menu gives the kit back. The drums: the kit's
  knobs go over each drum's own (`kit()`, `Groove::kKit` lanes; `kit_k`, `kit_target`), recorded too; the top shows the drum's name or the kit's (`drum_shown`).
  The voices: what is read as a sound starts can be a pad's own, an offset over the track's (`Groove::kPadOwn`, `pad_with`; app: `pad_kind`, `pad_strip`);
  SPLIT's ROBOT, KEY's GRAIN and NUAGE turned while a note sounds are heard at once (`follow_voices`: only what the hand moved since it began);
  what is worked out once on the track's mix (UNISSON, TREMOLO, SCRATCH, PISTE) stays the track's. The top names the pad and its knobs (`held_says`).
- Another way of working on the knob's left (simon, 25 Dec), 0 in the middle, nothing there: FLANGER upside down, POMPE open under
  the kick only (`Groove::pump`), ACCELERE slowing down, COMPRESSE an expander (`easydaw_expand`). `Groove::strip_far`, `clamp_tone`: who goes to -127; the side changes
  only through 0, gliding. LOFI and SATURATION stay as they are; PEIGNE's left was tried and taken out (simon: he dislikes it). Host test `mirror`.
- One way for every knob (simon, 23 Dec): left short, low, slow; right long, bright, fast (an amount: nothing on the left). The way wins over the name:
  a name that contradicts it is changed. Kept the other way round in the songs, turned over at the knob only: `turned_over`, `strip_over` (`app.cpp`).
  A speed starts in the middle or on the beat. HACHE: 0 in the middle, right on the beat, left off it; 8 lengths, three of them triplets (simon, 25 Dec).
- POMPE to the right, two halves (simon, 25 Dec): `duck_`, the kick as loud as it is, for a clean mix; then `duck_far_`, a deep wave in time, any kick the same (`deep_wave`). A file
  kept before (a strip one lane shorter, loops marked P, chain tracks AST1) goes through `Groove::new_strip`, so HACHE and POMPE sound the same.
- A setting changes the sound, not its level (simon, 22 Dec): a stage that brings power is held where it is made, by its energy before and
  after (`SameLevel`, `level.hpp`) or, for a synthesis setting measured once, a row of `kTamed` (`Groove::tamed`); no limiter behind the synthesis.

- Distortions sculpt the sound (simon, 23 Dec): the lows pass clean and in phase, the highs take the grain, some clean sound always comes
  through, the level doesn't move. SATURATION a tube, CRUNCH a fuzz, TRITURE a grinder in time; ECRASE, BITS, ECHANT stay digital.

## Commands (from the repo root)
- Tests: `timeout 290 python3 -B $SDK/tools/host_test.py app` (SDK: /home/user/sdk/enaga-sdk-v1.0.0).
- TI's compiler here: install the Linux installer from `dr-download.ti.com` (URL in `.github/workflows/build.yml`) with
  `--mode unattended --prefix ~/ti` (if that host is blocked, ask simon for the file). `--loops` prints the loops' intervals.
- Device build (also compiles app.cpp): `SDK=... python3 -B tools/build.py app --name EasyDAW` -> `app/build/APP.ENA` (without --name the menu says "app"). It runs Enaga's `build_app.py` with the audio code linked together (`tools/hot_text.txt`); CI and releases use it too.
- Device gotchas: no `<cstring>`/`<cstddef>` (use `__builtin_memcpy`), `-Werror`, `show_text` max 21 chars.
- Audio loops on the unit (GCC tic6x): copy member state into locals before a per-sample loop (writes to `float *out`
  alias members, so each sample reloads/stores them), avoid branches inside, split stages into short loops. The LOOPER's
  read went from ~300 to ~45 cycles a sample this way (check with `tic6x-elf-g++ -S`).

## The cache is the bottleneck (read `docs/DEVELOPERS.md` before touching the audio path)
- RULE (simon): the sound's code stays in the fast block. After ANY change to audio code (a new function, a changed
  signature), build then run `SDK=... python3 -B tools/hot_check.py`: it lists the sound's code left outside the
  [hot]/[step] block of `tools/hot_text.txt`; add those names (per block: [hot], per note/step: [step]) and build again
  until it says ~0 KB. Since the render-ahead buffer the sound runs in main context: the emulator's interrupt-8 scripts
  no longer see it.
- L2 is 256 KB for code and data; a block that touches more refetches it every block (misses were 29 points of load, 60 on a step).
  Touch less: no scan of idle voices (`keys_live_`, `voice_live_`, `rolls_any_`), nothing periodic in `update()` that reads much memory,
  `update()`'s full pass every `kSweepMs`. The undo check reads the song in pieces (`look_some`, `Groove::save_head`/`save_movements`).
- Flags by temperature in `enaga-app.json`: loops `-O3`, `groove.cpp` `-O2 -fno-unroll-loops`, `app.cpp` `-Os`; a function run once a
  note or step: `EASYDAW_STEP_CODE` (`app/temp.hpp`) and its name in `tools/hot_text.txt` `[step]` (warmed before each 16th, `Groove::warm_steps`).
- The order of `[hot]` is computed (lines spread over L2's sets): new names at the end, and compute it again once audio code is
  merged (`docs/DEVELOPERS.md`, "Order the hot code"). Main-context work must stay under 1 s with a loaded song playing, or Enaga drops the app.
- STOP writes nothing before the echoes and reverbs are over, 1 to 4 s (`keep_later`, `quiet_from_`; simon, 25 Dec); a new write once stopped waits for `quiet_from_ == 0`.
- RULE (simon): no card write while playing. A changed sound is marked (`keeper_.mark`, `SoundKeeper` in `storage.*`) and a small file goes
  through `keep_small`; both are written once stopped. No more delay from pad to sound either: don't lengthen the buffer or the block.
- Enaga drops an app whose `update()` or `draw()` takes 1 s, and under a loaded song the main context has a fifth of the processor: work on a whole sound
  goes in steps, one an update (`keep_more`, `Trim`), with `render_pending()` (`set_breath`) every 0.1 s of sound; time it at 80 % load.
- After a crash the song is offered again from RAM (`rescue.hpp`): the box stays the app's first allocation; song state added outside `Song`,
  the patterns and the sounds must be put in the box too (`watch_box`, `rescue_song`).
- A drum's step movements (FLANGER, ANNEAU) are kept at its hit (`Groove::keep_moves`), not read from the pattern's tables every block.
- A step's notes start spread over 4 blocks (`kStepBlocksLate`); drums on time.
- The octave pages (pad and piano tracks, Song v34): a step of a line holds a note per octave (`note_pages`, `note_on`, `set_note`, `move_note`,
  `note_movement`/`record_note`), kept in `Pattern::page_mv_`; the page shown is `octave(track)` (`shown_page()` in app.cpp). What copies or moves steps
  takes the pages along (`copy_pages`). The bass and KEY show pages too (`by_pages`; simon, 26 Dec), but keep one note a step of a line, its octave in its HAUTEUR: the screen and the hands go through
  `shown_pages`, `shown_on`, `shown_note`, `record_shown`, `set_shown`, `move_shown`, the sound never does; a pitch turned past an octave: `follow_note`. A voice is found by line and page (`voice_for`), no longer one per line; the caps on notes are unchanged.
  Another engine on a track (`set_kind`, a try, undo): `turn_notes` takes every block's notes from one way to the other, in their octaves (simon, 28 Dec); what a bass can't say waits in the pages (`set_step` drops it).
- VARIATION (MIDI B: FANTOMES TROUS HASARD HUMAIN; HUMAIN also ARPEGE's D): the sequencer's own hand on the steps (`play_steps`: `ghost_rows`, `left_out`,
  `other_row`, `start_varied`), never the pads'; at 0 no dice is thrown. The drums: a pad held, its own (`kDrumVary`, `drum_vary`, the kit's added; read off the
  pattern at its notes, not in `col_`), its HASARD a `shade_` (pitch, TIMBRE); the kit's HASARD only among `drum_used` ones (simon: never a sound the beat does without). Its lanes come after all the strip's others (`kGhost`...; `widen_strip`, `widen_blocks`
  read older files). A note's own length goes with it as `note_long_` (kept when it is filed). ECHO MIDI: every track but the LOOPER. Host test `variation`.
- The top of the screen is 11 lines (`kThin`), 16 with the help band; screens laid out from line 18 are lifted (`lift_screen`). At the
  very bottom, what the two keys under the screen do: named tabs (`draw_pages`: F8, F4) or MESURE / BLOC and their numbers (`draw_under_keys`).
- GLOBAL's automations are one loop of the song's own, in half bars (`auto_halves`, 1/2 to 16 bars); 0, the blocks' length, only in older
  songs, turned on loading (`own_autos`). A solo is six mutes, nothing more: no screen says SOLO (simon).
- GLOBAL (F7) has 8 lines (UP/DOWN, `line_`, simon 24 Dec): a track's (A-D, VALUE and REC are that track's: `on_line()`) or the song's (`song_owner()`).
  LEFT/RIGHT: that line's automation loop. A track's own (`Groove::Loops`, AUTOPIST.BIN, `own_loop`): up to 128 settings over the blocks, `lane_slot_` says where
  each is; steps are given as `rec_step`, `held_step` (`kExact`, `kTile`), never `master_playhead()`, when a movement is written from a hand; plain steps are the blocks' (copy, paste).
  What a note carries (`on_notes`) stays the blocks'. `col_` holds what is heard, own loops and AMPLITUDE AUTO included (`dose_column`); code that reads a table on a step asks `special_` first (one byte), then `special()`, never inlined: the cache. Host test `loops`.
- AMPLITUDE AUTO (VALUE on GLOBAL's line; `set_dose`, `closer`; over the song, F7 held + VALUE: `amp_set`, `song_dose`, kept a place in `Place::moves`): each movement closes in on its own mean, never on the setting; over 100 % never past the ends recorded
  (simon). The middles are worked out in main context (`settle_some`), only when it isn't at 100. A lane just written is the hand's (`in_hand`).
- The drums' FORME, TENUE (`kDrumBody`, `kKitBody`, `drum_body`), SPLIT's ACCELERE (`kSplitSlow`, `rush_target`: kept the other way round), the LOOPER's ARRET BANDE (`kVoiceFrom`): at 0,
  bit for bit as without them.
- The drums' TENSION (`tension_target`, `DrumVoice::set_slide`, `set_tension`; simon, 25 Dec): never a sweep. A kick or a tom: the attack to the bit, then the body on another
  note, joined in 45 ms (validated); the others from the hit on, tight and short or slack and long. Recorded: `low_sound` a note, else `choke_sample`. SPLIT keeps CHUTE HAUTEUR.
- SWING (`swing.hpp`, simon): -25 wide (the off beat late) to 25 tight (every other 16th), in the song as 25 to 75; placed at each beat's start, so a knob turned
  loses no step. The drums' own goes over it (`drum_swing`; MIDI A D): their notes wait or start from the step before, as DECALE (`drum_late`, `prefire`). Host test `swing`.
- A passage of the song (simon, 26 Dec: a slower hand for a moment rather than a click): `Decks::passing`, from 0.2 s before to 0.25 s after, no track is live (`Groove::kAllAhead`, not even one just
  played: up to 27 ms more under the hand); the leaving groove is worked ahead first, up to its bar (`last_`). What `watch_decks` does there breathes (`render_pending`) between its steps. Journal: P gives the place, the passages, the batteries.
- The movements under the playhead are kept side by side (`Groove::col_`, `sync_column`): the audio reads `moved_now(lane)`, never the
  pattern's tables. A new movement table joins `kCol*` (its writer goes through `set_moved`/`col_put`); code that changes tables
  wholesale calls `col_changed()`.
- GCC overlaps work only inside a branch-free loop body: recurrences in a first loop, then the heavy maths four samples side by side
  (`sin_flat`, `sin01_flat` in `fast.hpp`; the piano's strings two samples a turn). Values that only change at a hit are kept (`DrumVoice::keeps_`).
- Settings code that runs every block is kept small: `EASYDAW_SMALL_CODE` (`mod_mix`, `bass_settings`), one out-of-line reader (`mod_now`)
  instead of a dozen inlined copies (8 KB less in the cache: 3 points on the worst block). `Groove::render` crashes GCC at `-Os`: leave it.
- Jobs are 256 frames, four of Enaga's blocks (`kJobFrames`; `kRenderFrames` 512 is the most a track computes at once), 7 blocks ahead (9.3 ms), cut in `kJobParts` parts (`Groove::render_part`) that
  `audio()` can spread over its calls. Whatever moves per block takes its length: `eased(k, frames)`, and a time is never counted in jobs; host tests `groove_long`, `ahead`.
  No clicks up to 85 % sustained (emulator). The guard (`lean`) takes tails and the voices' FLOU only, never a held note.
- Two chains (`docs/DEVELOPERS.md`): steps are sequenced 5 jobs (26.7 ms) before they are heard (`Groove::kLeadJobs`); a track neither open nor just played
  is computed four jobs in a row in free time (`Groove::work_ahead`; one that ducks up to its EQ, then `finish`), the open one (`set_live_track`) when due, its pads undelayed. A note goes through
  `start()`/`play_filed`, a track's per-job state through `compute(t, at, frames)`, an automation through `cols_`; host test `chains`.
- The steps follow `song_clock_` (`app/lead.hpp`), ahead of Enaga's clock by the sound's delay, so that MIDI clock and SYNC meet the sound: start, stop and read
  that one, never `enaga::clock` (but `tempo()`, `set_tempo()`). A longer ring or lead: `kLeadBlocks`, `kFollowFrames` change with it (host test `lead`).
- The sound is computed ahead (`app/ahead.hpp`): `audio()` files ticks, clock state and input and plays the job
  filed 4 blocks earlier; `render_pending()` (top of `update()` and `draw()`) computes the jobs, `audio()` only when the
  main context is busy elsewhere; also inside `lights()` and at the end of `update()` (an LED changed holds 0.1 ms; Enaga sleeps
  after a pass). A block that played silent is left out (`skip_past`, `take_lead`), never computed late. Limit: 80 % mean.
  Code run per block goes in `render_job`, never in `audio()`; the journal's load (`log_load`, C lines of DEBUG.TXT) is `ahead_`'s.
- Drums, voices and basses run at 24 kHz (`kRate` in `drums.cpp`/`voice.cpp`, `BassVoice::rate()`; drums/voices own SON/EQ with `half`), brought to 48 kHz in `groove.cpp`: drums and voices by `airy` (their highs kept, simon), basses and sends by `up2`;
  the drums' kit goes through PISTE left and right in one pass (`strip_sound(..., right)`).
- The reeds, the cello and the organ too (all of `WindVoice` but the flute and the strings; their numbers are for 24 kHz), brought to 48 by
  `Groove::raise`: a longer filter than `up2` and the highs above 12 kHz made again (0.4 point; simon validated them by ear against 48).
- A `WindVoice` taken by another instrument while its note rings: what the models share (`sing_`) is cleared in `start` (SHAKU keeps millions there: a
  burst, then the limiter stuck low). Every instrument after every other: host test `instruments`.
- The winds go on in one voice from note to note (`WindVoice::set_link`, chosen in `start_key`): only when a single note, let go or nearly
  over, sings on the track, so a chord keeps all its notes. Not the cello: simon hears a slide and dislikes it.
- Sounds are read by `enaga_sample_player_*` (`read_run`, the grains) away from a loop's seam and a sound's end; the hand loops only there.
- ARCHET (`Groove::bow_slot`): the VIOLONCEL's in PARTIELS' slot, CONTREBAS' in CLAQUE's (`BassVoice::set_stroke`: bowed under `kPlucked`, plucked over). An
  instrument taken by hand goes through `pick_instrument` (ARCHET where it starts). A bare pitch slide on strings is refused (simon): the rub covers it.
- `tools/build.py` stops on a GCC fault it finds in the linked code (an address bumped twice, `twice_bumped`; a call that never comes back, `lost_returns`; `docs/DEVELOPERS.md`): rewrite the
  access it names (a pointer taken before the loop), never silence it. A sound nobody asked for that the host tests don't show: think compiler,
  run the real app in the emulator (breakpoints, `cpu.read`).
- Measure in the emulator, block by block (scripts in the project files, `easydaw/tools/emu`; never commit them).

## Working cheaply
- Read only the functions involved (grep first, then `sed -n` a range); don't reread whole files.
- While fixing, run the device build and only the tests that matter; run the full host tests once before shipping.
- Batch several requests into one shipped version (zip, both manuals, both READMEs, PR updated once).
