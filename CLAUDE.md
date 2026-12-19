# EasyDAW: notes for Claude

A kids' groovebox for the Sonicware SmplTrek running Enaga 1.0 (C++, no libc on the device). The owner writes in French and
tests on the device; replies to them are short and in simple French.

## Where things are
- `app/app.cpp`: the whole UI (keys, pads, knobs, screens, LEDs, help texts, loading and saving). Main context.
  Look up a screen by its `Mode` (`kPlaying` base, `kTrack` pencil F8, `kSettings` F7, `kOverview` F4, `kSongs`, `kSounds`, `kHelp`).
- `app/groove.hpp/.cpp`: the engine (sequencer, params, movements, mix, render) and the `Song` file format with its
  upgrades (`SongVxx`, `upgrade()`, `to_v19()`). Audio context except setters. Bump `kSongVersion` on any layout or
  range change and add an upgrade path.
- `app/mods.*`: the colour stage of TRK 2-4 (tilt, chorus, vibrato, noise, peak, hard wave, octave); the synthesis lanes (`synth_*`) live in `groove.hpp`, kept in `SYNTH.BIN`.
- `app/master.*`: global effects (`MasterFx`), `Mastering`, `Limiter`, `Blur`. `drums/bass/keys/voice.*`: instruments.
  `recorder.*`: mic recording, slicing, loop fitting. `storage.*`: SD files.
- `app/tests/groove.cpp`, `app/tests/recorder.cpp`: host tests (engine only; app.cpp is checked by the device build).
- `docs/plan-touches.html`: key map (also an artifact); `web/index.html`: browser try page; `README.md`: user guide (French).

## Rules from the owner
- Every parameter is recordable per step. Most settings range 0-127 (Song v26; two-way ones such as pans, FILTRE and the voices' HAUTEUR -64..64; DUREE, tempo, swing, EQ dB keep their own range). Lower 8 pads always play notes.
- Two fingers at most; FUNC only for hidden shortcuts. Menus in blocks of 4 (UP/DOWN block, LEFT/RIGHT page).
  CLR: once = selection, twice = automations, held = all. Help screens show the main shortcut.

## Commands (from the repo root)
- Tests: `timeout 290 python3 -B $SDK/tools/host_test.py app` (SDK: /home/user/sdk/enaga-sdk-v1.0.0).
- Device build (also compiles app.cpp): `python3 -B $SDK/tools/build_app.py app --name EasyDAW` -> `app/build/APP.ENA` (without --name the menu says "app").
- Device gotchas: no `<cstring>`/`<cstddef>` (use `__builtin_memcpy`), `-Werror`, `show_text` max 21 chars.
- Audio loops on the unit (GCC tic6x): copy member state into locals before a per-sample loop (writes to `float *out`
  alias members, so each sample reloads/stores them), avoid branches inside, split stages into short loops. The LOOPER's
  read went from ~300 to ~45 cycles a sample this way (check with `tic6x-elf-g++ -S`).

## Working cheaply
- Read only the functions involved (grep first, then `sed -n` a range); don't reread whole files.
- While fixing, run the device build and only the tests that matter; run the full host tests once before shipping.
- Batch several requests into one shipped version (zip, try page, key map, README, PR updated once).
