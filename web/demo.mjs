/* SPDX-License-Identifier: MIT */
/* The try page's starting song, web/song.json (its card files, base64), played into the app key by key: node web/demo.mjs, after web/build.py.
 * Make it again when the song's format changes (kSongVersion). */
import { readFileSync, writeFileSync } from "node:fs";
import { Engine } from "./engine.mjs";

const here = (name) => new URL(name, import.meta.url), DATA = "/ENAGA/DATA/TEST/";
const K = { A: 0, B: 1, SL: 8, SR: 9, RIGHT: 18, LEFT: 24, OK: 23, STOP: 29 };
const engine = new Engine(new WebAssembly.Module(readFileSync(here("app.wasm"))));
const wait = (ms) => { for (let i = 0; i < ms * 48 / 64; i++) engine.block(); };
const down = (k) => { engine.key(K[k] ?? 31 + +k, true); wait(40); };
const up = (k) => { engine.key(K[k] ?? 31 + +k, false); wait(100); };
const tap = (k, ms = 60) => { down(k); wait(ms); up(k); };             // a key's name, or a STEP's number
const press = (pad, ms = 60) => { engine.pad(pad, 100); wait(ms); engine.pad(pad, 0); wait(100); };
const track = (n, ms) => press(2 * n - 1, ms);
const turn = (knob, by) => { for (let i = 0; i < by; i++) { engine.turn(knob, 1); wait(100); } };
const line = (pad, steps) => { press(2 * pad); for (const n of steps) tap(n); };
const long = (pad, step, length) => {
  line(pad, [step]);
  down(step);
  wait(500);
  for (let i = 1; i < length; i++) tap("RIGHT", 30);
  up(step);
};

engine.start();
wait(3000);
tap("LEFT");                                                             // French
wait(500);
press(0);
/* TRK 1, a bar of drums */
line(0, [1, 8, 11]); line(1, [5, 13]); line(3, [1, 3, 5, 7, 9, 11, 13, 15]); line(4, [16]); line(7, [4, 12]);
/* TRK 2, 4 and 3, two bars: SR then OK adds the second */
track(2); tap("SR"); tap("OK");
line(2, [1, 4, 7, 11]); line(1, [15]); tap("SL"); line(0, [1, 4, 7, 11]); line(1, [15]);
track(4); tap("SR"); tap("OK"); tap("SL");
for (const pad of [0, 1, 3]) long(pad, 1, 16);
tap("SR");
for (const pad of [2, 5, 6]) long(pad, 1, 16);
track(3); tap("SR"); tap("OK"); tap("SL");
line(4, [3, 9]); line(6, [6]); line(5, [12]); tap("SR"); line(3, [3, 9]); line(5, [6, 14]);
/* Their reverb and delay: PISTE, group B */
track(3); track(3); track(3); tap("B"); turn(0, 30); turn(1, 45); track(3, 900);
track(4); track(4); turn(0, 40); track(4, 900);
track(1); tap("STOP"); wait(6000);

const path = new TextEncoder().encode(DATA + "MUSIQUE.BIN\0"), x = engine.x, at = x.web_alloc(path.length);
new Uint8Array(x.memory.buffer).set(path, at);
const bytes = x.web_get_file(at);
if (bytes < 0) throw new Error("no song written");
writeFileSync(here("song.json"), JSON.stringify({ "MUSIQUE.BIN": Buffer.from(engine.bytes(x.web_file(), bytes)).toString("base64") }) + "\n");
console.log(`web/song.json: a song of ${bytes} bytes`);
