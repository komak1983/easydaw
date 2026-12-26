# Notes for developers: making an app fast on the SmplTrek (Enaga)

Written after EasyDAW clicked on the unit with its processor "at 70 %". They hold for any Enaga app, not only this
one. Everything here was measured (December 2026, Enaga 1.0.0, GCC tic6x 13.3); the figures are EasyDAW's.

Two levers did most: keep what an audio block touches small (the cache, just below), and build the hot loops with
TI's own compiler instead of GCC ([Loops: give the hot ones to TI's compiler](#loops-give-the-hot-ones-to-tis-compiler):
half the processor on the unit, and Enaga's build and GitHub Actions already support it).

*En français : toutes nos trouvailles sur la SmplTrek et Enaga, réunies sur cette page (en anglais, pour tous les
développeurs). Servez-vous : tout est libre, copiez ce qui vous aide.*

**Contents**

- Speed: [the cache is the bottleneck](#the-one-thing-to-know-the-cache-is-the-bottleneck-not-the-arithmetic),
  [what worked](#what-worked-in-order-of-gain-easydaw-mean-65---57--worst-block-113---74--estimated-unit-load),
  [keep the sound's code in the fast block](#keep-the-sounds-code-in-the-fast-block-check-it-after-every-change),
  [order the hot code](#order-the-hot-code-spread-it-over-the-caches-sets),
  [compute the sound a little ahead](#absorbing-the-peaks-left-compute-the-sound-a-little-ahead-appaheadhpp),
  [when the load stays high](#the-ring-lends-time-it-does-not-make-any-high-for-long),
  [longer jobs, in parts](#longer-jobs-several-of-enagas-blocks-at-a-time-in-parts),
  [two chains, live and ahead](#two-chains-the-track-played-by-hand-live-the-others-well-ahead),
  [Enaga's 1 s limit](#enaga-drops-an-app-whose-main-loop-stops-for-a-second),
  [half the rate where the ear allows (24 kHz)](#half-the-rate-where-the-ear-allows-24-khz)
- Compilers: [TI's cl6x for the hot loops](#loops-give-the-hot-ones-to-tis-compiler),
  [GCC does not pipeline](#loops-gcc-on-this-chip-does-not-pipeline),
  [a GCC fault to guard against](#a-compiler-fault-to-look-for-an-address-bumped-twice)
- Sound: [who gets a voice](#who-gets-a-voice-when-notes-pile-up),
  [clicks, what moves a setting while it sounds](#clicks-and-bursts-what-moves-a-setting-while-it-sounds),
  [distortions that keep the bass](#distortions-that-keep-the-bass),
  [a setting changes the sound, not its level](#a-setting-changes-the-sound-not-its-level),
  [the microphone](#the-microphone-what-the-input-does-and-a-clean-take),
  [stretching a sound off line](#time-stretch-and-pitch-shift-worked-out-off-line)
- Other machines: [MIDI clock and SYNC on the sound](#in-time-with-other-machines-appleadhpp)
- The card and the memory: [nothing written while playing](#nothing-written-to-the-card-while-playing),
  [several files at once](#several-files-written-at-once-long-pieces-one-file-at-a-time),
  [the song after a crash](#after-a-crash-the-song-is-still-in-the-slow-memory)
- The hand: [encoders, what Enaga sends and an acceleration that feels right](#encoders-one-detent-an-event-accelerate-by-the-time-between-detents)
- The two spare processors: [effects on the PRUs](#the-two-chips-effects-on-the-prus)
- Finding problems: [a journal on the card](#a-journal-on-the-card-instead-of-photos),
  [the emulator reproduces the unit](#measuring-the-emulator-reproduces-the-unit)

## The one thing to know: the cache is the bottleneck, not the arithmetic

The SmplTrek's processor (a C6748) has 32 KB of cache for code (L1P), 32 KB for data (L1D) and **256 KB of second
level cache (L2) shared by code and data**, in 128-byte lines, 4 lines to choose from for any address. An audio
block is 64 frames, 1.33 ms, 496,000 cycles. A line fetched from memory costs 135 to 300 cycles.

What your audio block touches (code it runs, tables it reads, delay lines it walks) plus what the main loop touches
between two blocks has to fit in those 256 KB. When it does not, lines push each other out and are fetched again in
every block. EasyDAW's block ran 114 KB of code and read 61 KB of data, scattered: 600 lines fetched again per
block, **29 points of load that no profiler of arithmetic shows**, and a step (new notes: more code, more data)
tipped the whole cache over: that one block fetched nearly all its code again, 60 points at once, over 100 %, a
click. The fix was not faster maths. It was touching less.

Signs you are there: the load reads far higher on the unit than in the emulator; peaks on steps, on the first
notes, on a screen change; a compiler flag or an unrelated edit moves the load by several points (code moved, other
lines collide: "layout noise").

## What worked, in order of gain (EasyDAW: mean 65 -> 57 %, worst block 113 -> 74 %, estimated unit load)

1. **Do not start everything in one block.** A step's notes are spread over the next blocks: drums in the step's
   block, the other tracks 1 to 3 blocks later (`Groove::play_steps_spread`). 4 ms at most, not heard.
2. **Keep the main loop out of the cache.** Enaga calls `update()` on every turn of its main loop, about once per
   audio block. A full pass every 4 ms is plenty (`kSweepMs`). And nothing periodic that reads a lot of memory:
   EasyDAW compared three 61 KB copies of the song every 250 ms for undo, which emptied L2 four times a second. It
   now does it after a touch only, and in pieces a few ms apart (the song's head, then one track's movements at a
   time, written straight into the undo list's next place). The 5 s autosave reads the song only after a touch.
3. **Compile by temperature, not one flag for all** (`enaga-app.json`, `"build"`):
   per-sample loops `-O3`; the engine's glue `-O2 -fno-unroll-loops`; the screens and files `-Os`; and a function
   that runs once a note or a step `-Os` whatever its file (`EASYDAW_STEP_CODE`, `app/temp.hpp`). `-O3` with
   `-funroll-loops` made `PianoVoice::start` 13 KB; it is 5 KB and nobody hears the difference. The image went
   from 1.15 MB to 0.6 MB.
4. **Do not look at what is idle.** A loop over 24 voices that reads each one's `active` flag reads 24 lines of
   memory per block. Keep a bitmask of what may sound next to the loop (`keys_live_`, `voice_live_`,
   `rolls_any_`).
5. **Link the audio code together and warm the step code** (`tools/build.py`, `tools/hot_text.txt`,
   `Groove::warm_steps`): the code only a step runs sits in one piece, and the blocks before a 16th read one word
   of each of its lines, so the step finds it in L2 (read as data a line costs half what a missed fetch does, and
   in blocks that have time). Grouping alone changed nothing here; it is what makes warming possible.

6. **Keep the step under the playhead in one piece.** The per-step tables are `[lane][step]`: reading one step's
   column touched a line per lane, 122 lines a block. `Groove::col_` is a dense copy of that column (`sync_column`),
   and the audio reads nothing else (`moved_now`).
7. **Shared work once.** The drums' kit effects run once on the whole kit, not once a pad; values that change only at
   a hit are computed at the hit (`DrumVoice::keeps_`).
8. **Once the hot loops are in cl6x, compile the rest smaller.** With the loops in `loops.ti.c`, unrolling what GCC
   still builds costs more cache than it saves arithmetic: `drums`, `mods`, `voice`, `bass` and `chip` went from
   `-O3 -funroll-loops` to `-O2 -fno-unroll-loops` (before cl6x the same change gained nothing). Two files stay as they
   were because of GCC: `master.cpp` gets the [address bumped twice](#a-compiler-fault-to-look-for-an-address-bumped-twice),
   `keys.cpp` an internal compiler error. Look for slow code that relied on `-O3` outside the audio (below, the watchdog).
9. **Order the hot code** ([below](#order-the-hot-code-spread-it-over-the-caches-sets)). 8 and 9 together: 71.4 -> 67.9 % on a loaded song.

Tried and not kept: one flag for everything (`-Os`: the misses fall, the arithmetic rises as much; `-O2`: noise),
grouping whole hot functions without shrinking them. Moving the hot code to other memory (L2 as RAM, the shared RAM) was
measured by Enaga's author and gains nothing (Enaga's `docs/design.md`).

Not done yet, and where the next points are: a loaded song still touches about 250 KB in one block, as much as L2
holds. Computing two blocks' worth per track at a time would fetch each instrument's code half as often (our guess:
10 points or more on a loaded song) for 1.3 to 2.7 ms more latency. Big functions are 30 to 40 % hot: the cold branches
(other models, rare modes) could move out of line.

And when all that is not enough: measure the load all the time and play fewer notes above a limit (`set_lean` in
`app.cpp`: 82 % on average) rather than click.

## Keep the sound's code in the fast block: check it after every change

The gains above hold only while every function the sound runs stays inside the block linked first
(`tools/hot_text.txt`: `[hot]` for what runs every audio block, `[step]` for what runs once a note or a step). New code
lands wherever the linker puts it, and nobody notices: EasyDAW 1.7.1 had quietly let ~110 KB of the sound's code fall
outside, and the load crept back up. So after any change to audio code (a new function, a changed signature), build,
then run `tools/hot_check.py`: it disassembles the built app, follows every call from the audio entry points
(`render_job`, `audio`), and lists the functions that lie outside the block, the largest first, with the name to add.
Add them and build again until it says ~0 KB. The script is short and app-agnostic apart from the entry names: copy it. It follows direct calls only: when a
function of the sound is called through a register (`Groove::render_part` here), add it to the script's entry points, or all
it calls is missed.

## Order the hot code: spread it over the cache's sets

L2 has 512 sets of 4 lines, and a line can only go in the set its address gives (`address / 128 % 512`). A block that
touches 5 lines of the same set fetches some of them again every time, even with room elsewhere. So the *order* of the
functions in the fast block matters, not only their being in it. `tools/build.py` starts each `[hot]` name on a line of its
own, so a function's place depends only on the ones before it, and the order in `tools/hot_text.txt` was computed:

1. For several songs (every instrument at least once), empty the cache, run one block, and note the lines of code it
   fetched: with an empty cache that is exactly what the block touches. Do it for 20 blocks or so.
2. Take the lines it touches outside the hot code (data, firmware) as fixed.
3. Search for the order (swap two names, keep it if better) where the fewest sets hold more than 4 lines.

On a song that was not used to find the order, with the flags of point 8 above: 51.4 -> 48.7 %. **The order belongs to
one build of the code**: after merging another branch's audio code the same list gave 51.0 %, and computed again 47.1 %.
Compute it last, once everything is merged. For a small change, put the new names at the end of `[hot]`.

## Absorbing the peaks left: compute the sound a little ahead (`app/ahead.hpp`)

Enaga plays two buffers of 64 frames in turn (`firmware/kernel/audio.c`): `audio()` always has exactly one block
(1.33 ms), there is no setting for more, and a block that takes longer is a click however light its neighbours are.
EasyDAW's `audio()` now only files each block's input (`clock::ticks`, `clock::state`, the microphone) in a small
ring and plays the block filed 2 blocks earlier (4 now, see just below); the main context computes the filed blocks first thing in `update()`
and `draw()` (one pass of the main loop follows every audio interrupt). A heavy block can then take up to 2 blocks'
time. When the main context is busy elsewhere as a block falls due (a frame, the card, Enaga's menu), `audio()`
computes it itself, as before, so nothing is ever worse than without the ring. The cost: everything 2.7 ms later,
by the same amount (the steps keep their timing; Enaga's MIDI and SYNC clock out are ahead of the sound by as much:
"In time with other machines" below puts them back together).
`audio_load()` then measures only the copy: the app keeps its own figures (`Ahead::load_average`, `clicks`).
Emulator check: the same samples as before, 2 blocks later; with 1.3 blocks of work added to every 16th
(about 1.7 blocks in all), 48 clicks in 2 s without the ring, none with it.

### Longer jobs: several of Enaga's blocks at a time, in parts

Every block refetches the code and data it touches, whatever its length, so half as many blocks halves that wait. A job
was first made 128 frames (`kJobFrames`, `app/block.hpp`; 256 since: "Longer again") and the ring 4 of Enaga's blocks (5.3 ms): from a pad's request to
the output, 8.0 ms on average and 9.0 at most in the emulator (6.0 and 6.4 before). With the loops lightened along the
way, two loaded songs went from 70 to 47 % and from 109 to 69 %, everything on at once from 134 to 88 %.
- `audio()` cannot compute a whole 128-frame job in its own 1.33 ms. So a job is cut in parts (`Groove::render_part`:
  the notes, each track, the sends, the master); when the main context is busy, `audio()` runs a few parts a call.
  Without this, a slow screen lost far more blocks than short jobs did.
- Anything counted in blocks (glides, `x += (to - x) * 0.3f`) must be told the length: `eased(k, frames)`. The host
  test `groove_long` runs the engine tests with other cuts.
- An automation is read once a job, and MIDI out leaves on a grid of one of Enaga's blocks (`Groove::wire`, below).
- Clicks in 2 s with the load held by a busy wait: none at 80 and 85 %, about 30 at 88 %. The table below is the short
  jobs'.
- Tried, no gain: `-Os` on the effects' settings code (its cycles ate the room it left), `--opt_for_speed=3` for
  `loops.ti.c` (half the size, 15 points more cycles).

### Two chains: the track played by hand live, the others well ahead

Half as many computations halves the wait for memory again, but 256 frames is too long for a pad. Only the track open
can be played or turned by hand, so only that one has to wait for the last moment. The steps are sequenced five jobs
(13 ms; three at first) before they are heard (`Groove::next_job`), into notes filed with their time (`filed_`) and a ring of
buses six jobs long. Then:
- the track open, and any played in the last 4 s: computed with its job, 128 frames, a pad heard as soon as before (8.0 ms on
  average);
- the others: 256 frames at once, in the main context's free time (`work_ahead`), or by `audio()` when a frame holds the main
  context. Changing track loses nothing: what is computed plays, then the track goes live. A pad on a track not open is up to
  six jobs (16 ms) late, once.
- a track that ducks (POMPE) needs the drums (see "Four jobs in a row" for the drums open); POMPE now listens to the drums at the track's output.
- MIDI OUT notes wait in a queue and leave as their job is heard. Enaga's own clock out would be 18.7 ms ahead of the sound
  (21.3 at the output): the steps follow a clock of the app's own instead (below). Automations are read as of the job heard,
  not the one sequenced.

With everything on at once, in the emulator: 88 to 82 %. Not the 68 % of everything at 256: the open track, sends and master
are still 128. Normal songs: no change (46, 66 %). Clicks in 1.1 s, the cache's wait imitated in proportion: 28 to 0 (10 at 87 %).
What did not work: half the background tracks at each job (85 %: each job read nearly all the effects' code again), and
all of them within one job (82 % but peaks of 166 % and as many clicks as before). Computed in free time, one after the
other, the cache is kept and the peak is not.

### Four jobs in a row, and the drums open with POMPE (24 Dec 2026)

A song lost 474 blocks in 80 s on the unit, on the drums' screen only. A track with POMPE on needs the drums' level, and with the
drums open that level is known at the last moment: all such tracks fell back to one job at a time, as if they were open.
- Such a track is now computed ahead up to its EQ and held (`held_`, `holding_`); its end (EQ, LOFI, COMPRESSE, POMPE, HACHE, the mix)
  is done when due (`finish`, `mix_tail`). The effects' order and the sound don't change (host test `chains`: 45 dB at least
  between the ways of computing it, drums open or not).
- A background track computes two pairs of jobs in a row: the second pair finds its code and data in the cache. This takes a lead
  of five jobs. The price: PLAY, MUTE and STOP 5 ms later; following an outside clock, the first step 22 ms late instead of 17.
  The open track's pads: 8.0 ms, unchanged.
- What runs at every job whatever plays (microphone in, sound out) went to `loops.ti.c`; the hot code's order computed again, from
  the real songs too.

Estimated load in the emulator, before and after: three real songs 73.9 -> 56.7, 69.1 -> 56.2, 40.5 -> 34.8 %; everything on 89.2 -> 83.9 %.
Clicks in 2 s with everything on: 0 at 83.6 % (its own load), 2 at 86 % (6 before). Not measured on the unit yet.

Two traps. A ring whose length isn't a power of 2 (six jobs) breaks when an unsigned position goes under 0: `halves_` starts at a
whole number of rings. And compare loads on the same demo song: a mask bit the older copy doesn't know turns fewer effects on there.

### Longer again: jobs of 256 frames, 7 blocks ahead (25 Dec 2026)

Simon settled what counts: does it click, and can the open track be played. The rest is a backing track, its delays aren't heard.
So a job is 256 frames for every track, the open one and the master too, and the ring 7 of Enaga's blocks (9.3 ms). A background track
computes two pairs of 512 in a row, still five jobs ahead (now 26.7 ms).
- In the emulator, everything on: 85.1 -> 72.7 % (SAXO), 88.2 -> 76.1 % (FLUTE), 86.9 -> 75.4 % (CORDES); three real songs 55.5 -> 48.7, 55.7 -> 50.8,
  34.0 -> 28.0 %. A busy wait added: no block lost up to 87 % (2 s, everything on).
- The price: a pad of the open track 9.8 ms on average instead of 8.0 (8 to 13); MUTE, PLAY and knobs of the tracks behind
  about 40 ms instead of 20; following an outside clock, the first step 40 ms late instead of 22.
- Each half counts. 512-frame packets behind and 128 in front: no gain, the open track's jobs still read the effects' code twice as
  often. One ring for everything, no lead: about the same load but more lost blocks and later pads.
- A background voice whose FLOU isn't back from the chip is skipped, another track goes first (`ChipBlur::ready`): the busy wait
  took back most of the gain.
- The ring must be a job longer than it looks: a job is filed whole, and only then computed. With 6 blocks it had 3 to be ready, less than
  its own 4: 3 to 7 blocks lost in 2 s at 77 % with everything on, VARIATION included. With 7, none up to 87 %.
- When a slow frame holds the main context, `audio()` computes alone, a part a time, and no part may outlast its block. A whole job of the
  drums does (1.03 to 1.08 block): 23 blocks lost in 2 s with 16 ms more a frame. They are cut in two then (`Groove::set_brief`), and only then,
  whole they read the cache once; a track ahead is one job there, not two: 2 lost.
- MIDI OUT notes were sent as their job was computed, all of it at once: 3 ms of jitter from note to note. Each now waits for its own 64 frames and
  `audio()` sends it (`send_wires`): 4.4 to 4.5 ms before the sound, a pad's note at once.
- What is counted in jobs (a fade, a time out, "every fourth job") has to be written in frames. And the tests that counted in jobs of
  128 failed without a fault in the app: they now follow any length. Give the engine the clock as the job's first block found it
  (`set_clock_view`), as the app does, or a loop joined seems early by the job's length.

### In time with other machines (`app/lead.hpp`)

Enaga sends MIDI clock and SYNC pulses at the block where its clock reaches the tick, before the sound of that tick is even
computed. Measured in the emulator, from the byte or the pulse to the sample at the output: 16.0 ms with a lead of three jobs of 128 frames (38.7 with five of 256); and
following MIDI or SYNC, the sound 17 to 19 ms behind the master. Any app that computes ahead has this, and even one that doesn't has
one block (1.33 ms). Nothing in Enaga delays its clock, but nothing says the app must follow its ticks:
- the steps follow `Lead`, a clock 29 blocks ahead of Enaga's. With CLOCK SRC on INT, PLAY starts `Lead`, and `clock::start()` is called
  29 blocks later (main context, as Enaga asks): START, the first F8 and the first pulse leave with the first step's sound;
- after that `Lead` is only sped up or slowed down (8 % for a tick of error) to stay where it should be against
  `clock::state()`: no tick lost or doubled, and the jitter of an outside clock is smoothed;
- followed, the first step can't be known in advance: 40 ms late, made up within the first 16th or so (up to 45 % faster while it is far);
- the app reads `song_clock_.state()` and `.running()`, never `enaga::clock`'s: its positions match what it sequences.

Result: 0.0 ms (SYNC) and -0.3 (the end of the MIDI byte) sending, within 2 ms following, 1 ms of random jitter on the master
included. HORLOGE OUT / IN add the player's own offset. Limits: the F8s themselves stay on Enaga's blocks (up to 1.33 ms, never
adding up); a master that stops right before a step may have had it computed already; SYNC only says "stop" by its missing pulses.

### The ring lends time, it does not make any: high for long

A ring absorbs peaks. If every block is heavy, nothing pays the loan back, and how it fails matters. We measured it by
adding a busy wait to every job until the load reaches a target (a loaded song, clicks in 2 s, 1500 blocks):

| load aimed at | first version | now |
|---|---|---|
| 78 % | 0 | 0 |
| 80 % | 0 | 2 |
| 82 % | 97 | 1 |
| 88 % | not measured | 21 |
| 90 % | 1425 | not measured |
| 94 % | not measured | 172 |

(Over 6 s at 80 %: none with the first version, 1 now.) So **plan for 80 % on average, not 100**: the screen, the LEDs and
the firmware need the rest. (With the longer jobs above, the emulator shows no click up to 85 % and a dozen or more at 88; the
unit has been measured up to 61 % on average, with single blocks at 94 % and none lost. EasyDAW plays fewer tails from 84 % and shows a
small chip on the screen from 75 % over some 2 s, gone under 70, so that the player stops adding.) The first version fell off a cliff: once a block was late, it was still computed, though its
time was past, so the next one was late too, and every block stayed silent until the load fell. Now a block that played
silent is left out, its ticks go to the next job (a note starts a block late, never lost), and one lost block gives
the lead back (`Ahead::skip_past`, `take_lead`; host test `app/tests/ahead.cpp`).

### What holds the main context while the sound waits

- **LEDs**: each one changed is 5 bytes sent and waited for, 0.1 ms. On a beat 8 to 20 change: up to 2 ms.
- **Enaga's main loop sleeps after each pass until the next interrupt.** A block filed *during* a pass is not computed
  at the end of it but a whole block later. The two together made 3 blocks come due at once on some beats.

So `render_pending()` is not only at the top of `update()` and `draw()`: also in the middle of `lights()` and at the end of
`update()`. Call it between any two pieces of work of a millisecond or so.

A frame is the longest of them, and the easiest to miss: the load looks right (65 % on average), the jobs fit, and blocks go
in bursts of 30 to 60 on one screen only. Ours painted a background of 12800 pixels and seven tracks in one go. We now call
`render_pending()` between slices of the drawing (a track, a line, 8 rows of pixels). The same song, slowed in the emulator to
the unit's load: 155 blocks lost in 6 s before, none after. Measure with a real song on every screen, not only on one.

### Enaga drops an app whose main loop stops for a second

"APP NOT RESPONDING": the main loop stuck for more than 1 s. Work that takes 0.3 s in silence takes far longer under a
song, since the sound interrupts it. In EasyDAW, finding the pitch of a 16 s loop recorded over a song (`find_pitch`)
passed 1 s and the app was stopped in the middle of the music. Four sums side by side in one cl6x loop
(`easydaw_pitch_diffs`, same result to the bit) brought it to 0.36 s with a song at 60 %, 0.73 s at 80 %. **Try every long
job of the main context while the most loaded song plays**, not in silence.

### Nothing written to the card while playing

Enaga writes about 2 MB a second and a card may pause for a third of a second; meanwhile the main context computes no
sound. The slow memory is the buffer: EasyDAW uses 40 MB of the 124 an app has, and every recorded sound of the open
song plays from there anyway. So a sound recorded, loaded or emptied during play is only *marked* (`SoundKeeper`,
`app/storage.hpp`), and written once the music stops, 8 KB at a time with Enaga's background writes:

- PLAY can come back in the middle: the file waits where it is and goes on at the next STOP.
- Each file is written as `NAME.NEW`, then takes the old one's place through `NAME.TMP`, which Enaga reads when `NAME` is
  missing: a power cut leaves the old sound or the new one.
- Another song asked, or a paste: the sounds go first. Leaving the app or an empty battery: Enaga calls `stop()`, which has 3 s
  in all; the song first, then the sounds.
- The price: a crash or a power cut before STOP loses what was recorded since the last one.

Emulator, a busy wait standing for the card's speed (its own answers at once), a song at 76 %: 3 clicks around keeping a loop
while playing before, none now. Still on the card during play, because asked: a recording loaded from the list, a paste, CHANSON,
the live recording; and the song itself once, when the batteries get low.

### Several files written at once: long pieces, one file at a time

Enaga's streams share the card 8 KB at a time: four 24-bit recordings at once lost most of their frames in Enaga's own
benchmark, where one file alone in 64 KB pieces takes 2.45 MB/s. The export (`app/bounce.*`: a WAV a track, up to 8 files)
gives each file 1 MB of slow memory and writes the fullest one, 128 KB in a row, with `File::write`. The song is computed in the
main context while `audio()` plays silence (`audio_off_`), a job a pass while the card is busy: Enaga does its 8 KB between two passes.

The engine runs off line as it is: `set_clock_view()` gives it a clock of our own and the ticks are worked out from the tempo.
Each track is taken from its bus before the shared delay and reverb, which exist once more per track for the export
(`Groove::render_stems`). The mix comes out `Limiter::kLook` frames after the tracks: put back in line. Checked on the PC
(host test `bounce`) and in the emulator; the card's real speed is not measured with it yet.

**A bounced song back as loops** (`app/stems.*`, `Groove::mix_stems`): seven stereo tracks of 64 s at 48 kHz, 16-bit, are 82 MB,
as much as the heap has free here. They fit because a loop's own buffer (16 s of mono floats) holds the first 16 s of 16-bit
stereo, and a track that is the same on both sides is kept once. Read straight ahead at the unit's own rate, with one gain, a
stereo track costs about 0.2 % of the processor (emulator, seven tracks: 1 to 2 % in all): a finished sound in memory is
nearly free, whatever made it. The seam needs no crossfade: what rings after the song's last bar is in the file, and goes on
under the next round. The tracks follow one position, so one muted, or read from the card later than the others, comes back in
its place.

**Sounds longer than the memory** are read from the card while playing: the first 16 s (stereo; 32 s mono) stay in memory, so a
start or a round never waits, and the rest goes through a ring. Whatever is furthest behind is read next, 256 KB a request,
through one file at a time. A file at 44.1 kHz isn't converted then (the resampler can't feed seven): it is kept as it is and
read at its speed by the same cubic reader that follows the tempo. If the card is late, that track fades out in 10 ms and
comes back in its place. A trap: a run of frames that ends on the ring's seam must go through the copy, the cubic reads two
frames further. Emulator, seven stereo tracks of 100 s: 2 to 3 % of the processor, about 8 s ahead at least; it doesn't imitate a slow card, not measured on the unit.

### After a crash: the song is still in the slow memory

A crash can't save anything: Enaga drops an app that hangs without calling it again, and `audio()` may not touch the card. But
starting an app only zeroes its `.bss`: the heap keeps its bytes while the unit stays on. `app/rescue.hpp` uses that:

- The app's first allocation, at the same address at each start, is a small box: where the undo list's last state, the live
  patterns and the sounds are, their lengths, and sums. Refreshed twice a second; the sound pays nothing for it.
- The next start finds the box (same build, sums right), allocates one block over everything the last run used, and so runs
  beside it: 40 of the 84 MB free. The song is offered, and goes to a free place, never over the one on the card.
- Leaving the app the normal way erases the box. A power cut empties the memory: the sums are wrong, nothing is offered.

Emulator: main loop hung, or `fatal()`, in the middle of a song with a 16 s loop never saved: every setting, step, block and
sound back, bit for bit. Not tried on the unit.

## Half the rate where the ear allows: 24 kHz

Drums, recorded voices and basses are computed at 24 kHz and brought to 48 kHz once per track (`up2` in
`groove.cpp`, its loop in `loops.ti.c`): half the samples for everything inside (oscillators, envelopes, the track's
own effects). Drums and voices together went from 54 to 49 % mean in the emulator, and the basses followed. What is
lost is above 12 kHz, which a bass barely has, and the dirty effects after it (distortion,
bit crushing) put highs back anyway. The other pianos and pads stay at 48 kHz (`RHODES`, `CYMBALUM` and most winds don't): their top end is heard. Keep each time and
pitch constant in terms of the rate the voice runs at (`kRate` in `drums.cpp`, `voice.cpp`, `BassVoice::rate()`), so
a voice can move between rates without retuning.
The drums' own effects up to FILTRE and the choir run at 24 kHz too; DISTO and what follows stay at 48 kHz: the highs a
distortion makes are its light.

**Give the highs back on the way up.** `up2` is short, and already takes 2.5 dB off at 8 kHz: fine for a bass, dull on a hi-hat. Two
other ways up, each once a track, both chosen by ear against the same sound at 48 kHz:
- `airy` (drums, voices): a filter that corrects that loss and lets some of the highs through mirrored above 12 kHz.
- `Groove::raise` (`CLARINET`, `HAUTBOIS`, `SAXO`, `SHAKU`, `VIOLONCEL`, `ORGUE`, `CHOEUR`): a longer half-band filter, flat to 9 kHz, then new highs made
  from the highest octave kept (rectified, so an octave up, less its lows), added in proportion. 0.4 point of load in the emulator.

## Loops: give the hot ones to TI's compiler

TI's C6000 compiler (cl6x, free: https://www.ti.com/tool/C6000-CGT) software-pipelines loops; GCC for this chip
does not. Enaga's build already uses it for files named `*.ti.c` when it finds it in `~/ti/ti-cgt-c6000_*` (GCC
builds the same files otherwise, so host tests and builds without it still work). EasyDAW keeps its hottest loops
in `app/loops.ti.c` (declared in `app/loops.h`): plain C functions on floats, called from the C++ classes with
their state copied in and out. CI installs cl6x on its own (`.github/workflows/build.yml`: TI's official
`dr-download.ti.com` address, checked by SHA-256, kept in the Actions cache; `software-dl.ti.com` answers 403 to
scripts). `build.py --loops` prints each loop's initiation interval (cycles a sample).

What it gave: on the unit (EasyDAW 1.7.0, F3), the same kind of song (4 tracks, many effects turned up) took **half
the processor** it took with GCC, its first 4 tracks 10-15 % at most. In the emulator, on a busy song with few
effects: 30.6 % mean / 37.8 % peak with GCC, 24.8 % / 30.7 % with these loops in cl6x. Per loop: PISTE filter 193 -> 42 cycles a sample (stereo: two channels for the same 42),
limiter 14, mix safety 3, the piano's 8 resonators 9, a sine drum 10 (12 with its second partial), NAPPE's four
sines 19 (four library calls before).

How to do it in your own app:
1. Install cl6x on your PC from TI's page (free; Linux, macOS, Windows) into `~/ti`, or point `ENAGA_TI_CGT` at it.
2. Move a hot loop into a `*.ti.c` file: a C function taking plain pointers and floats; the C++ class copies its
   state in before the call and back after. Keep it C that GCC compiles too.
3. Build with `build_app.py --loops`: each loop says `pipelined, ii N` (N cycles a sample) or why it was not.
4. In CI, download the installer from `dr-download.ti.com` (see `.github/workflows/build.yml`), check its SHA-256,
   run it with `--mode unattended --prefix ~/ti`, and cache `~/ti`. Releases need the same step, or they ship GCC's loops.

- A loop pipelines only without branches (`a ? b : c`), calls or divides inside; `restrict` on every pointer.
- Feedback (filters, resonators) bounds the interval: write the recurrence with the shortest path from one sample's
  state to the next (products of gliding values off it), and process two channels in one loop when you can (free).
- A reciprocal in a feedback path: `_rcpsp` and one Newton step on cl6x (loops.ti.c `rough_reciprocal`) instead of
  `enaga_reciprocal`'s three (ii 78 -> 42 for the filter).

## Loops: GCC on this chip does not pipeline

- Enaga's DSP library (`enaga_*`) is compiled by TI's cl6x and pipelined; your own loops are GCC's and cost about
  the sum of their float latencies (4 cycles a multiply or add), 50 to 450 cycles a sample. Use the library's block
  functions wherever one fits (`enaga_one_pole_process`, `enaga_oscillator_add`, `enaga_mix_product`,
  `enaga_ramp_stereo_add`, `enaga_scale`...).
- In a hand loop: copy members into locals first (a store to `float *out` may alias them, so each sample reloads
  and stores them), no branch, no `floor`, no divide or modulo per sample, short loops one stage each.
- No `double` in audio code. (The toolchain's GCC carries the fix for the float-to-double scheduling bug found by
  the Hako project, `gcc-13.3.0-tic6x-dp2-cost.patch`; build your own GCC without it and that code is wrong, not
  just slow.)
- Device gotchas: no `<cstring>` or `<cstddef>` (`__builtin_memcpy`), `-Werror`, a tight main-loop loop can hold
  the audio interrupt off (`breathe()` in `app.cpp`).

## A compiler fault to look for: an address bumped twice

GCC 13 for this chip (Enaga 1.0's toolchain) sometimes writes a store to `table[i]`, where the table sits at an
offset of 4 past a round address, as "leave `A0 + 4` in another register, store at `*+A0(4)`". When the allocator
gives that other register the name `A0` too, the add runs first and the store lands one cell on:

    add .D1 a0,4,a0
    stw .D1T1 a17,*+a0(4)      ; meant *+a0(4) of the a0 before the add

Nothing in the source is wrong and the same file compiles right or wrong from one build to the next (any change
that moves the registers about). In EasyDAW it wrote each row's playhead one row late, the last one into the next
table, which the audio read as "a pad was pressed": a soft kick at every step, on the unit and in the emulator,
never in the host tests. `tools/build.py` disassembles every link and stops on that pair (`twice_bumped`); copy it.
The cure at the place it names: write the access another way (a pointer to the row taken before the loop).

A second fault of the same compiler: a call made under a condition (`[A0] b f`, then `[A0] addkpc back,B3`) with A0
itself written in between. When A0 comes out as 0 the return address is never set, and the function returns to its
caller's caller with the stack and the saved registers not restored; the app falls a few instructions later, far from
there. A division or a `%` in one branch of an `if` is such a call. In EasyDAW it was the arpeggio's BAS, in one build
out of several, and never in the host tests. `tools/build.py` stops on it too (`lost_returns`). The cure: write the
condition or the call another way.

## The two chips: effects on the PRUs

The C6748 has two small processors beside the DSP (PRUs: 186 MHz, 4 KB of code and 512 bytes of data each, whole numbers, no
multiply). Enaga doesn't use them while an app runs. EasyDAW runs three effects there (`app/chips.*`, `tools/pru/*.S`): the song's
reverb on the first, DUB and the voices' FLOU on the second. **Measured in the emulator**, on the copies of one build script:
everything on 84.8 to 78.2 %, a real song 58.5 to 55.1 %, another 59.3 to 55.7 %. The emulator doesn't imitate the PRUs and the
DSP getting in each other's way in the main RAM. On one unit (25 Dec 2026): both answered to the end, at each opening so far, and a song that reads
28.8 % in the emulator read 29 % there; 3 blocks were lost at a change of song.

- **Only effects added to the sound.** What goes there comes back later (here 5.3 ms, FLOU 10.7): fine for a reverb, repeats, a
  blur beside the dry voice; not for a filter. Always the same lateness, never "when it is ready". A delay can read its line earlier by as much,
  so its repeats stay on time (DUB).
- **A long delay costs memory, not time.** DUB goes up to a bar (5.3 s): a ring of 131072 frames a song (1 MB, main RAM), its place on 17 bits, the
  delay sent as 16.16 less a base of 0, 1 or 2 times 32768 frames. Same load as a half note in the emulator (everything on). The megabyte is
  emptied a quarter at a time (mode song, `ChipDub::rinse`), and a repeat longer than the silence known to be in it is reached as the time goes by
  (`Dub::reach_of`), so nothing old comes back. Past 127 the byte kept in a song is negative (`Dub::byte_of`): an older version reads it as off.
- **Ask for work well before it is needed.** FLOU first had 5.3 ms like the others, but four jobs of a voice are computed in a row: the DSP
  waited for the chip, and the song cost more than before (56.5 to 64.1 %). Count the waits (`Report`), not only the load.
- **The caches.** The PRU sees the RAM, not the DSP's L2: write a block back before asking for it (L2WIBAR), drop the block to read
  (L2IBAR, whole 128-byte lines of its own). These registers are Enaga's too, from its interrupt: interrupts off, wait for the
  last operation's count to reach 0 first. The count has 16 bits: 65535 words at most.
- **A write has landed when a read after it comes back**: the program reads its last sample again before it says it is done.
- **Multiplying**: 12 steps of shift and add, a value biased by 1 << 28 while it is shifted (there is no signed shift). A
  coefficient that is a sum of a few powers of two costs a third of it.
- **The on-chip shared RAM** (128 KB at 0x80000000) is much quicker for them than the main one: the reverb's lines are there. Neither Enaga 1.0
  nor its audio uses it while an app runs (only its switch to the original firmware does), and it is on from the reset (PSC1 31). Checked at the start; if
  it doesn't answer, no chip is used. smpltrek-re's emulator only has it if the script maps it: `cpu.map(0x80000000, 0x20000, 7)`.
- **The same sums in C**, bit for bit: the tests and the web page run them, and at the start the app compares a click through each
  program with them. 1,500 jobs compared in the emulator: the same. Put the program's whole state back to 0 after such a try.
- **Woken once the app is open, never in `init()`.** Started there, the first version froze a unit on Enaga's opening screen (24 Dec; the
  cause isn't known: no such freeze in the emulator, and the same chips woken later work on the same unit). `wake_chips` (app.cpp) does it
  2.5 s after the first screen, the song stopped and nothing left in the reverb, DUB or a FLOU. `PUCES.BIN` on the card is 1 meanwhile,
  0 once it is over, whether they answered or not. Found at 1, the unit froze: they are left asleep, said once on the screen (the file
  becomes 2). Delete the file to try again.
- **The sound must not use them while they are tried** (`awake()`): `audio()` interrupts `start()`, its jobs mixed with the trial's and the
  answers were wrong. Playing as they woke was enough to lose both chips (the trial version, reproduced in the emulator).
- **Take nothing for granted at the start**: another app may have left them on, running, their memories full. Both are held before the
  shared RAM is tried. TAILLE and TON are sent again once they are awake.
- **Two songs at once** (mode song: the one that left rings on, `Groove::ring_out`): every effect is there twice, a set for each groove
  (`ChipQueue::set`), so nothing is handed over at the bar; `rinse()` clears a set the chip has finished with. The second groove is made
  after the chips wake: `ChipQueue::init` tells them its memory itself (left out, the chip read from a wild address). Two reverbs take about
  86 % of the first chip and all the shared RAM; two DUBs and six FLOUs about 56 % of the second (982 of its 1024 words, worked out from one set
  measured in the emulator): no room left for a delay.
- **A chip that doesn't answer** within 3 ms is stopped and given up until the next start: the groove goes back to its own effects.
  Cut in the middle of a loaded song in the emulator: no block lost. The journal's `U` line says it (`EVEIL`: 1 woken, 2 no answer, 3 left asleep; `ECHEC`: where `start()` stopped, chips.hpp; `MUET`: 1 the reverb, 2 DUB, 3-5 a voice's FLOU;
  `ATTENTES`, `MAX_US`: the times the DSP waited, the longest). Stop both when the app leaves: they go on by themselves.
- r30 and r31 are the PRU's pins: never use them as registers.

Assembling needs GNU binutils built with `--target=pru` and Enaga's `tools/pru_asm.py`; the words are committed (`app/chips_code.inc`).

## Clicks and bursts: what moves a setting while it sounds

Found by turning every setting, one at a time, on a held note (the engine built for the PC, the third difference of the
wave compared with the steady sound's) and by automations' far jumps:

- An effect turned on or off: fade from the sound without it over one block (`cross_in`, `app/lift.hpp`). Its
  memories start at zero and its level is not the dry one's: at once, it is a step. Off: one block more, faded out.
- An amount that moves by blocks: compute the block with the last amount and with the new one, fade between them, only
  while it moves (`squeezed`, CORPS). The steady sound stays the same to the bit, and costs the same.
- A resonant filter's coefficients must go together. `g` and `a = 1 / (1 + g (g + k))` glided straight, each on its own,
  are far apart half way when the cutoff jumps by octaves in a block: the filter is unstable there, and a burst at full
  level comes out (ENV FILTRE did, even at +16). Cut the block in pieces when the cutoff jumps by more than 1.5
  (`filter_jump`). The burst also shows as a volume dip: the limiter holds everything down after it.
- A level measured to bring a drive back must follow at once while the drive moves: slower, it lets a peak through.
- An automation is a value a step (a 16th). A filter that jumps at each step is heard as a staircase, and gliding only over
  the first milliseconds is not enough: GLOBAL's FILTRE glides all along each step, and only a real jump stays a jump.
- A drum's own step movements are read once, at its hit, and kept: read every block they were 30 more lines of the cache.
- A wah on a bass: its filter jumped 3.6 octaves at once at every note, worst on glided ones. Opened in about 5 ms, its cutoff
  and its mix glided, the click at the note's change went down by 28 dB.
- A comb moved to another note: fade from one delay to the other, don't slide.
- Recording over an automation: write the hand's value on the step to come too (`keep_ahead`), before the audio reads it.

A voice hit again while it still sounds: carrying its last value on and fading that to 0 (3 ms) takes the jump away, but
adds a thump under 150 Hz. Nothing on a kick; on a hat, a cymbal, a triangle, which have no lows to hide it, it is a click (30 of
EasyDAW's 48 drums, up to 28 dB over the sound's own lows). Carry the sound itself: work out its next 5 ms at the new hit,
fade them, play them under it (`DrumVoice::let_go`). Keep that buffer out of the voice, which every block reads.

## Who gets a voice when notes pile up

- A note played again keeps the one before it ringing, and lets older ones of the same pitch go in 10 ms: two voices a note at most,
  whatever its release. Nobody hears the third.
- Repeats (a MIDI echo) are never worth a real note: a repeat of a note still sounding always plays, another note's only while few voices
  sound on all the tracks, and it never takes a voice. They all still go out by MIDI. Worst case, everything on: 88.0 -> 84.7 %.

## Distortions that keep the bass

A distortion on the whole sound muddies the lows, and the limiter behind it then dips at every kick. All of EasyDAW's now work the
same way (`easydaw_overdrive`, `easydaw_fuzz`, `easydaw_bass_amp`, `easydaw_saturate_tube` in `app/loops.ti.c`):

- Split with one one-pole: the lows, and *what the one-pole leaves* (`v = x - low`). Added back together they are the
  sound again, in phase. Only `v` is driven. The split sits at 130 Hz (fuzz), 180 (overdrive) or 250 (the master's tube).
- A round curve without a corner, `u / (1 + k |u|)`: cheap (one reciprocal), and it folds little back at 48 kHz. A different `k`
  above and below zero gives even harmonics, a tube's; the same one, an overdrive's.
- Some of the clean `v` always goes through, then a one-pole takes the harshest highs off.
- The level of `v` before and after is measured in the same loop, and the gain that evens them glides over the next block. Loud or
  soft, the knob adds grain, not volume. While the knob moves, fade from the last block's curve to the new one.
- A fuzz: divide by the sound's own level first, so that a soft note is pushed as hard as a loud one.

The tube on the master: 15 dB less distortion under 250 Hz than the clipper it replaced, for no more processor.

## A setting changes the sound, not its level

A resonance brought 17 dB, a choir's hardness 11, a hat's noise 9: every knob was a volume knob too, and the limiter behind paid
for it. Two ways, both at the source (`app/level.hpp`, `Groove::tamed`): measure the energy before and after the stage and even it
(`SameLevel`), or, for a setting whose effect on the level is always the same, measure it once on a PC and keep a small table.
No limiter behind the synthesis: it would only hide it.

## The microphone: what the input does, and a clean take

- **Open the input early.** Switching it (`enaga::system::input`) gives 10 ms of silence and then noise for about 0.3 s. Opened at REC, that is the
  start of every take. EasyDAW opens it when it starts and when the headphones come or go, never during a take.
- The built-in microphone is only heard with headphones plugged in (`enaga::system::headphones()`); without, INPUT R.
- A hand on the unit is a rumble under 70 Hz: cut for the built-in microphone only.
- **Where the sound starts and ends** (`sound_start`, `sound_end` in `app/recorder.cpp`): energies of short pieces above 150 Hz, compared with
  the strongest 80 ms, so a knock is never taken for the sound. When not sure, nothing is cut; where the player can move the start
  and end afterwards, only the markers are placed and the whole take is kept.
- **The room's hiss** piles up when loops are stacked. A soft gate (14 dB, not silence), its threshold set by the room's own level,
  opened a little *ahead* of each sound: easy, since a take is worked on after it is recorded. The length never changes.
- **A take played along to the music comes back late** by everything between the ear and the memory: our loops came back
  6.7 ms late (322 frames) until the input's and the output's buffers and the player's own start were counted. To measure it, send a tone
  to the input in the emulator at a known instant and look where it is played: 0.02 ms now (the unit's converters not included).
- **Enaga 1.0 gives `audio()` the wrong half of the input when its interrupt is a little late** (a loop that can't be interrupted, a busy
  processor): it takes the buffer the DMA isn't in *at that moment*, so a block is left out or given twice, with no lost block counted and
  nothing wrong in the sound that plays. Takes made while seven tracks played had 67 blocks given twice and 111 breaks, on the 64-frame grid.
  `app/mic.hpp` reads the DMA's two buffers itself as one ring, always 20 frames behind it: no break, up to 38 frames late. It leaves the
  input as Enaga gives it when it recognises neither buffer (USB, silence while the input changes, another Enaga). To check a take:
  record noise and look for identical blocks and for jumps on the grid.
- For a looper, let the microphone run in a ring all the time and cut the takes out of it afterwards: a take can start on a
  beat that has just gone by, and the next one follows without a gap (`app/takes.*`).

## Time stretch and pitch shift, worked out off line

`app/reshape.*`: 25 to 400 %, two octaves each way, on a sound of up to 16 s. Done live it would have cost a voice's worth of processor
at every note. Worked out once when a knob is turned, always from the recording and never from a result, then played as any sound, it
costs nothing while playing.

- It runs in the main context in small steps (`Reshaper::step`), and no step keeps it over half a millisecond or so without letting the
  sound's jobs go on (`rest()`): no block lost in the emulator, a loaded song playing. 6 s of sound take under 1 s.
- Playing, wait until the knob has been still for 0.2 s before beginning: the values turned past are never worked out.
- One method is not enough. Hits are copied as they are and only the silence between them stretched; chords and held notes keep
  their attacks from the recording and stretch the rest; a voice goes by its own periods.
- A trap: the emulator doesn't know SPMASKR / SPKERNELR, which cl6x uses for a loop within a loop. Put the inner one in a function of its own.

## Encoders: one detent an event, accelerate by the time between detents

What Enaga sends (measured on the unit with EasyDAW's journal, December 2026): `on_encoder(encoder, delta)` comes
with `delta` = +1 or -1, **one event per detent**, even on a fast spin; a careful turn leaves 60-200 ms between
detents, a flick 4-12 ms. So the speed of the hand is the time between events (`enaga::event_ms()`), not the size of
`delta`. EasyDAW's method is in `app/knob.hpp`, plain C++ without a clock or Enaga's headers, to take as it is: `Contacts` (the pins
to detents), `Detents` (from `audio()` to `update()`), `Knob` (the filter and the acceleration); `app/tests/knob.cpp` plays real
gestures again. All the measures below come from **one unit**, and one hand: record yours before trusting the numbers.

**Below about 7 ms a detent, readings are lost.** Enaga polls the pins once a main-loop pass (about 750 times a second)
and a detent goes through 4 phases: in the emulator, 20 detents at 10 ms read 20, at 5 ms 15-20, at 4 ms 0-20, at
2 ms some come in backwards. A flat-out spin can't be counted, only followed.

**Under load it is much worse, so EasyDAW reads the pins itself.** A pass of the main loop that computes sound lasts
several blocks: with everything on, 16 detents at 7 ms read 7 to 9 (emulator), and the gaps between those left look
like a slow hand, so the acceleration fails. `audio()` runs every 1.33 ms whatever the load: it reads the two GPIO
input registers (`read_contacts`, the pins of `hal/encoders.c`), follows each knob's four positions (`Contacts`) and
files the detents with their time (`Detents`) for `update()`. Same test: 16 of 16 down to 5 ms. `on_encoder` then only
serves a knob whose pins haven't moved (Enaga's remote control). Detents filed while `update()` wasn't called (Enaga's
menu open) are dropped.

**The contacts bounce, some knobs' far more than others'.** Recorded on the unit by a small app reading the pins
every 0.4 us (December 2026): in 7 s of turning, A's contacts changed 400 to 700 times, B's, C's and D's 6,000 to 13,000. Adding
up quarters of a detent, one bounce puts out the detents after it: about 70 of 1,200 came in backwards on those three. `Contacts`
starts each detent afresh at rest and reads its way on the two sides of the middle (both contacts low): about 7 of 1,200 on the same
signals, 6 % more detents found, still one reading every 1.33 ms. Reading more often without a filter is worse (up to 163 for 231).
With it on the unit, in the app's journal: none of 1,007 detents went through backwards, 557 of them less than 30 ms after the one before.

**To record your own unit: ENCOTEST** (`tools/encotest`), a small app that reads the pins about 2.7 million times a second.
`python3 $SDK/tools/build_app.py tools/encotest`, the `APP.ENA` in `ENAGA/APPS/ENCOTEST/`, press OK and turn the knob named on the screen
(A to D, 7 s to the right, 7 s to the left). `ENAGA/DATA/ENCOTEST/SIGNALS.BIN` then holds every change with its time;
`python3 -B tools/encotest/read.py SIGNALS.BIN` says how much each knob bounces. To try a reader, take the contacts from the file every
1.33 ms and feed it: since each step has one known way, any detent the other way is a mistake (or the hand going back
to turn again: A shows 4). Try every offset within the 1.33 ms: the count changes a lot from one to the next.

- **The first detent of a turn always moves by 1.** A careful touch never jumps.
- **The step follows the pace**, the time between detents smoothed over the last few (`pace = (2 * pace + gap) / 3`):
  about 80 ms between detents = x1, 40 = x2, 20 = x4, 10 = x8, up to x16, growing a little while the turn lasts.
  Slow stays 1 by 1; medium 2-8; a flick of the fingers crosses 0-127 in about half a turn.
- **Small ranges accelerate less**: the step is capped at a range's eighth (16 for anything over 64), so a setting
  with 8 choices never skips one.
- **A reversed reading is judged by the pace.** Slow (over 60 ms a detent): applied at once. Turning, within 60 ms of the last
  detent onward: held back until those 60 ms are over. The spin's way again = the reader's mistake, dropped; nothing, or more
  of the same = the hand really turned back, all of them applied. No hand turned back sooner than 62 ms out of a spin in the
  journals, so a real turn waits for nothing; nearly all the mistakes are under 30 ms a detent, a lone detent is never one. On the recorded signals: about 1 detent the wrong way of 1,200 (6 without it).
- **Spun flat out, a knob goes to the end**: from the 4th detent at 8 ms or less (where the curve is at its x16), each
  detent is worth a third of the setting, until the pace falls past 15 ms. Six readings cross 0-127, so left-right in
  time works on any setting. Logged as `x99`.

## A journal on the card instead of photos

Asking a tester for photos of a screen is slow and loses what happened just before. EasyDAW keeps a small text
journal in RAM (24 KB ring, about 5 minutes: each encoder reading with its gap and step, the load of each track and
effect every 2 s with its peak and the clicks, each track's settings not at their default; and apart, so that nothing
pushes it out, a P line each time blocks were lost: when, how many, the song, the screen) and writes it whole to
`DEBUG.TXT` in the app's folder on the SD card, **only while the music is stopped** (a card write during play could
cost a click) and at most every 5 s; the journals of the two sessions before stay beside it (`DEBUG1.TXT`, `DEBUG2.TXT`),
so that opening the app again loses nothing. The tester plays, stops, and hands over the card; the file tells you what the
hand did and what the processor felt. Cost: a few integer-to-text copies per event, nothing in the audio path. See
`lg`, `log_save`, `log_load` in `app/app.cpp` and `save_debug` in `app/storage.cpp`.

## Measuring: the emulator reproduces the unit

The journal on the card (here: `DEBUG.TXT`, C lines, written at STOP) or `enaga::audio_load_average()` / `audio_load_max()` tell you there is a problem. To
find it, run the app in the SmplTrek emulator ([smpltrek-re](https://github.com/seawaffle/smpltrek-re),
`emulator/`), driven by Enaga's `tools/emulate.py` (Enaga's repository at your SDK's tag, with the SDK's
`runtime/prebuilt` copied in so the DSP library is the real one):

- `emu.cache_start()` turns on its cache model; `emu.cpu.cache_model_stats()` gives the misses by code address and
  by interrupt (8 is the audio); `cache_report.estimate()` prices them in cycles as measured on a unit. **Unit load
  = emulator cycles + that estimate.** Sample it block by block (run 496,000 cycles at a time): the average hides
  the block that clicks.
- Skip the first blocks after `cache_start()` (empty caches), and start after any splash screen.
- For the data side, the same engine built for the PC under `valgrind --tool=lackey --trace-mem=yes`, a marker
  written at each block: count the distinct 128-byte lines a block touches and which tables they belong to.
- Make the app start a busy song by itself for these runs (a scratch copy, not committed).

### Refreshing `tools/hot_text.txt`

After moving or adding audio functions, the list may name sections that no longer exist (harmless) or miss new
ones (they work, from farther away). To refresh: build, run the busy song in the emulator, take every app code
address the audio interrupt touched, map it to its section with `app/build/app.map`; sections seen in most blocks
go to `[hot]`, the others to `[step]` between `easydaw_step_first` and `easydaw_step_last`, plus every note-start
function of instruments the song does not play.

## Two songs in a row without a gap (mode song)

- Two whole engines (`Decks`, `app/decks.hpp`). One plays; the other is filled in the background from RAM (the "shelf" in `storage.*`: a
  song's files as they are on the card, read once before PLAY). At the bar, the ticks simply go to the other one, counted from its own start:
  nothing is copied or converted at that moment. Filling one takes many updates; nothing of it is in the audio path.
- Both computed at once is more than the unit can do (106 to 117 % with two full songs). So the leaving one's tracks fade over the last 5 ms before
  the bar, and after it only its delay, DUB and reverb go on (`Groove::ring_out`), until silent.
- Steps are sequenced 5 jobs ahead, so the new engine is silent for its first 5 jobs: the old one's last notes are computed in exactly that time.
- Each engine reads its own clock (`set_clock_view`): Enaga's has one position and one tempo. The tempo itself is set by the main context just after.
- A stopped song's tail is let go in 27 ms, never dropped: a buffer thrown away is a click.
- What the song does to the sound (volume, filter, DUB, cuts) is worked out once a job from its places and automations (`chain::over_at`,
  `app/chain.hpp`), no Enaga in it, so the host test `chain` covers it.
