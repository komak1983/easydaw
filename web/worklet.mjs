/* SPDX-License-Identifier: MIT */
/* EasyDAW on the browser's audio thread, after Enaga's website/static/try/worklet.mjs: a call of process() is 128 frames,
 * two of Enaga's blocks. Input arrives as messages; the screen and the lights go back the same way. */
import { AppStopped, BLOCK, Engine } from "./engine.mjs";

const TURN_BLOCKS = 15;   // 20 ms between two detents: a mouse sends them in bunches, the app reads their pace (knob.hpp)
const TURN_MOST = 10;     // waiting at most: the knob stops soon after the hand

class EasyDaw extends AudioWorkletProcessor {
  constructor({ processorOptions: { wasm, files } }) {
    super();
    this.engine = null;
    this.turns = [0, 0, 0, 0, 0];
    this.wait = [0, 0, 0, 0, 0];
    this.guard(() => {
      const engine = new Engine(new WebAssembly.Module(wasm));
      for (const { path, data } of files) engine.putFile(path, data);
      engine.start();
      this.engine = engine;
    });
    this.port.onmessage = ({ data: [call, ...args] }) => {
      if (call === "turn") {
        const [i, by] = args, all = this.turns[i] * by < 0 ? by : this.turns[i] + by;
        this.turns[i] = Math.max(-TURN_MOST, Math.min(TURN_MOST, all));
      } else if (call === "off") this.engine = null;
      else this.guard(() => this.engine && this.engine[call](...args));
    };
  }

  guard(f) {
    try { f(); } catch (e) {
      this.engine = null;
      this.port.postMessage({ stopped: e instanceof AppStopped ? e.message : String(e.message) });
    }
  }

  process(inputs, [out]) {
    this.guard(() => {
      for (let at = 0; this.engine && at < out[0].length; at += BLOCK) {
        for (let i = 0; i < 5; i++) {
          if (this.wait[i] > 0) this.wait[i]--;
          else if (this.turns[i]) {
            const way = Math.sign(this.turns[i]);
            this.turns[i] -= way;
            this.wait[i] = TURN_BLOCKS;
            this.engine.turn(i, way);
          }
        }
        const block = this.engine.block(), right = out[1] || out[0];
        for (let i = 0; i < BLOCK; i++) { out[0][at + i] = block[2 * i]; right[at + i] = block[2 * i + 1]; }
      }
      const frame = this.engine && this.engine.frame();
      if (frame) this.port.postMessage(frame, [frame.canvas.buffer, frame.leds.buffer]);
    });
    return this.engine !== null;
  }
}
registerProcessor("easydaw", EasyDaw);
