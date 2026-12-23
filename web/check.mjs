/* The try page's module, played without a browser (after web/build.py): node web/check.mjs
   A pad must sound, a step placed must play by itself, STOP must bring silence. */
import { readFileSync } from "node:fs";
import { BLOCK, Engine } from "./engine.mjs";

const PLAY = 22, STOP = 29, STEP1 = 32, PAD1 = 0;       // as in page.mjs
const at = (name) => new URL(name, import.meta.url);
const engine = new Engine(new WebAssembly.Module(readFileSync(at("app.wasm"))), {});
engine.putFile(new TextEncoder().encode("/ENAGA/DATA/TEST/LANGUE.BIN"), Uint8Array.of(1));
engine.start();

/* Runs it that long and gives the loudest sample heard. */
function run(ms) {
  let peak = 0;
  for (let n = Math.round(ms * 48 / BLOCK); n > 0; n--) for (const v of engine.block()) peak = Math.max(peak, Math.abs(v));
  return peak;
}
function key(number) { engine.key(number, 1); run(60); engine.key(number, 0); run(60); }
function expect(what, ok) { console.log(ok ? "ok  " : "FAIL", what); if (!ok) process.exitCode = 1; }

run(3000);
expect("silent when it opens", run(500) < 0.001);
engine.pad(PAD1, 100);
const hit = run(300);
engine.pad(PAD1, 0);
expect(`a pad sounds (${hit.toFixed(2)})`, hit > 0.02);
run(3000);
for (const step of [0, 4, 8, 12]) key(STEP1 + step);
run(3000);
key(PLAY);
run(1000);
const heard = [run(2000), run(2000)];                    // the second one: the clock goes on, not only the first step
expect(`the steps play on (${heard.map((v) => v.toFixed(2)).join(", ")})`, Math.min(...heard) > 0.02);
key(STOP);
run(4000);
expect("silent after STOP", run(500) < 0.001);
