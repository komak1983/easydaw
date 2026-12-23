/* SPDX-License-Identifier: MIT */
/* EasyDAW in a page: the machine's keys, pads and knobs, for a mouse, a keyboard or fingers. The app itself is app.wasm
 * (web/build.py), run by worklet.mjs.
 *
 * Two keys at once, the same way everywhere: a key of the keyboard kept down is a finger kept on the machine; a right
 * click leaves any key pressed until it is clicked again (or Esc). */

const $ = (id) => document.getElementById(id);
const unit = $("unit"), ctx = $("screen").getContext("2d"), image = ctx.createImageData(128, 128);
const LED_PAD = 0, LED_VALUE = 19, LED_KEY = 64, LED_MAX = 10;
const FUNC = 19, PLAY = 22, STOP = 29, STEP1 = 32;
let lang = /^fr/i.test(navigator.language) ? 0 : 1, node = null, playing = false;
const t = (pair) => Array.isArray(pair) ? pair[lang] : pair;

/* ---- every control: its number in Enaga, the keyboard's key (by place, any layout), its face, what it does ---- */
const HOLD = ["Clic droit : elle reste tenue, puis ", "Right click keeps it held, then "];
const KEYS = {
  under: [
    [8, "Digit9", "◀", ["Mesure d'avant (GLOBAL : le bloc).", "Previous bar (GLOBAL: the block)."]],
    [9, "Digit0", "▶", ["Mesure d'après. Sur une mesure vide, OK l'ajoute.", "Next bar. On an empty one, OK adds it."]],
  ],
  arrows: [
    [17, "ArrowUp", "▲", ["La ligne du dessus. Avec FUNC : copier la mesure.", "The line above. With FUNC: copy the bar."]],
    [24, "ArrowLeft", "◀", ["La note d'avant. Avec FUNC : doubler la mesure avant.", "The note before. With FUNC: double the bar before."]],
    [18, "ArrowRight", "▶", ["La note d'après. Avec FUNC : doubler la mesure après.", "The next note. With FUNC: double the bar after."]],
    [25, "ArrowDown", "▼", ["La ligne du dessous. Avec FUNC : coller la mesure.", "The line below. With FUNC: paste the bar."]],
  ],
  keys: [
    [19, "ShiftLeft", "FUNC", ["Tenue avec une autre touche : son raccourci. Au clavier, garde Maj.", "Held with another key: its shortcut. On the keyboard, keep Shift down."]],
    [26, "Semicolon", "REC", ["Enregistre les pads et les boutons pendant la lecture.", "Records the pads and knobs while it plays."]],
    [20, "KeyO", ["AIDE", "HELP"], ["L'aide en haut de l'écran. Reste appuyé : le manuel.", "Help at the top of the screen. Keep it pressed: the manual."], "F3"],
    [27, "KeyP", ["MORCEAUX", "SONGS"], ["Les morceaux ; encore pour revenir.", "The songs; again to go back."], "F4"],
    [22, "Space", "PLAY", ["Lancer la musique.", "Start the music."]],
    [29, "Space", "STOP", ["Arrêter la musique.", "Stop the music."]],
    [21, "KeyK", "GLOBAL", ["Tout le morceau et ses effets ; encore pour revenir.", "The whole song and its effects; again to go back."], "F7"],
    [28, "KeyL", ["SON", "SOUND"], ["Choisir l'instrument de la piste ; encore pour revenir.", "Choose the track's instrument; again to go back."], "F8"],
  ],
  round: [
    [30, "Backspace", "CLR", ["Une fois : efface ce qui est choisi. Deux fois : les automations. Reste appuyé : tout l'écran.", "Once: clears what is chosen. Twice: the automations. Keep it pressed: the whole screen."]],
    [23, "Enter", "OK", ["Valider. Avec FUNC : refaire (et FUNC + CLR : annuler).", "Confirm. With FUNC: redo (and FUNC + CLR: undo)."]],
  ],
};
const TRACKS = [["BATTERIE", "DRUMS"], ["BASSE", "BASS"], "PIANO", ["NAPPE", "PAD"], "SPLIT", "KEY", "LOOPER"];
const STEPS = [..."12345678"].map((n) => "Digit" + n).concat([..."QWERTYUI"].map((c) => "Key" + c));
const UPPER = [..."ASDFGHJ"].map((c) => "Key" + c);
const LOWER = [..."ZXCVBNM"].map((c) => "Key" + c).concat("Comma");
const KNOBS = [[0, "A"], [1, "B"], [2, "C"], [3, "D"], [4, "VALUE"]];
const KNOB_HINT = ["Glisse vers le haut ou le bas, ou la molette, pour tourner. Clic : ouvre son groupe. Reste appuyé : valeur de départ.",
  "Drag up or down, or scroll, to turn. Click: opens its group. Keep it pressed: back to its default."];
const VALUE_HINT = ["Le volume de la piste : glisse ou molette. Avec FUNC tenue : le tempo. Clic : le mix.",
  "The track's volume: drag or scroll. With FUNC held: the tempo. Click: the mix."];

/* What each key of the keyboard is called: French or English layout to begin with, then what is really typed. */
const AZERTY = { KeyQ: "A", KeyW: "Z", KeyA: "Q", KeyZ: "W", KeyM: ",", Semicolon: "M", Comma: ";", Period: ":", Slash: "!", Minus: ")", Equal: "=" };
const QWERTY = { Semicolon: ";", Comma: ",", Period: ".", Slash: "/", Minus: "-", Equal: "=" };
const learnt = {};
function keyName(code) {
  const named = { Space: ["Espace", "Space"], Enter: ["Entrée", "Enter"], Backspace: ["Effacer", "Backspace"], ShiftLeft: ["Maj", "Shift"] }[code];
  if (named) return t(named);
  if (/^Arrow/.test(code)) return "";
  return learnt[code] || (lang ? QWERTY : AZERTY)[code] || code.replace(/^(Key|Digit)/, "");
}

/* ---- pressing: a control is down while anything holds it (mouse, finger, keyboard, right click) ---- */
const controls = [], byCode = new Map();
const send = (...call) => node && node.port.postMessage(call);
function hold(c, who, down) {
  if (down === c.by.has(who) || (down && !node)) return;
  const before = c.by.size > 0;
  if (down) c.by.add(who); else c.by.delete(who);
  const now = c.by.size > 0;
  c.el.classList.toggle("down", now);
  c.el.classList.toggle("held", c.by.has("lock"));
  if (now !== before) {
    if (c.pad) send("pad", c.id, now ? 100 : 0);
    else send("key", c.id, now);
    if (now) tried(c);
  }
  if (who === "lock") hint(over);
}
const locked = () => controls.filter((c) => c.by.has("lock"));
const letGo = () => { for (const c of controls) for (const who of [...c.by]) hold(c, who, false); };

function control(c, el) {
  c.by = new Set();
  c.el = el;
  controls.push(c);
  if (c.code && !byCode.has(c.code)) byCode.set(c.code, c);
  el.addEventListener("pointerenter", () => hint(c));
  el.addEventListener("contextmenu", (e) => e.preventDefault());
  if (c.knob !== undefined) return knob(c, el);
  el.addEventListener("pointerdown", (e) => {
    e.preventDefault();
    if (!node) return;
    hint(c);
    if (rightClick(e)) return hold(c, "lock", !c.by.has("lock"));
    if (c.by.has("lock")) return hold(c, "lock", false);
    el.setPointerCapture(e.pointerId);
    hold(c, "p" + e.pointerId, true);
  });
  for (const type of ["pointerup", "pointercancel", "lostpointercapture"]) el.addEventListener(type, (e) => hold(c, "p" + e.pointerId, false));
}
const rightClick = (e) => e.pointerType === "mouse" && (e.button === 2 || (e.button === 0 && e.ctrlKey));

/* A knob: dragged or scrolled it turns; clicked it is pushed; kept pressed without moving, held. */
function knob(c, el) {
  const mark = el.querySelector("i");
  let angle = -120, from = null, moved = false, timer = 0, rolled = 0;
  const turn = (by) => {
    if (!node || !by) return;
    angle += 12 * by;
    mark.style.transform = `rotate(${angle}deg)`;
    send("turn", c.knob, by);
    tried(c, true);
  };
  c.turn = turn;
  el.addEventListener("pointerdown", (e) => {
    e.preventDefault();
    if (!node) return;
    hint(c);
    if (rightClick(e)) return hold(c, "lock", !c.by.has("lock"));
    if (c.by.has("lock")) return hold(c, "lock", false);
    el.setPointerCapture(e.pointerId);
    from = e.clientX - e.clientY;
    moved = false;
    timer = setTimeout(() => { timer = 0; hold(c, "push", true); }, 450);
  });
  el.addEventListener("pointermove", (e) => {
    if (from === null) return;
    const by = Math.trunc((e.clientX - e.clientY - from) / 8);
    if (!by) return;
    from += 8 * by;
    moved = true;
    clearTimeout(timer);
    timer = 0;
    turn(by);
  });
  const end = (e) => {
    if (from === null) return;
    from = null;
    clearTimeout(timer);
    if (c.by.has("push")) hold(c, "push", false);
    else if (!moved && e.type === "pointerup") { hold(c, "push", true); setTimeout(() => hold(c, "push", false), 70); }
  };
  el.addEventListener("pointerup", end);
  el.addEventListener("pointercancel", end);
  el.addEventListener("wheel", (e) => {
    e.preventDefault();
    const by = e.deltaY || e.deltaX;             // Shift (FUNC) turns the wheel sideways
    if (e.deltaMode || Math.abs(by) >= 80) return turn(-Math.sign(by));
    rolled += by;
    const n = Math.trunc(rolled / 30);
    rolled -= 30 * n;
    turn(-n);
  }, { passive: false });
}

/* ---- the machine ---- */
function make(parent, cls, c) {
  const el = document.createElement("button");
  el.type = "button";
  el.className = "k " + cls;
  el.tabIndex = -1;
  parent.append(el);
  control(c, el);
  return c;
}
for (const [box, list] of Object.entries(KEYS))
  for (const [id, code, face, does, f] of list) make($(box), box === "round" ? "round1" : "", { id, code, face, does: f ? [f + ". " + does[0], f + ". " + does[1]] : does });
STEPS.forEach((code, i) => make($("steps"), "step", { id: STEP1 + i, code, face: String(i + 1), name: "STEP " + (i + 1),
  does: ["Pose ou enlève une note. " + HOLD[0] + "tourne A-D ou ▲ ▼ pour régler cette note seule.", "Places or removes a note. " + HOLD[1] + "turn A-D or press ▲ ▼ to set this note alone."] }));
make($("pads"), "oct", { id: 16, code: "Period", face: "OCT −", does: ["Les pads une octave plus bas.", "The pads an octave lower."] });
UPPER.forEach((code, i) => make($("pads"), "pad up", { pad: true, id: 2 * i + 1, code, face: TRACKS[i], name: "TRK " + (i + 1),
  does: ["Choisit la piste. Encore : ses menus. Reste appuyé : solo.", "Chooses the track. Again: its menus. Keep it pressed: solo."] }));
make($("pads"), "oct", { id: 31, code: "Slash", face: "OCT +", does: ["Les pads une octave plus haut.", "The pads an octave higher."] });
LOWER.forEach((code, i) => make($("pads"), "pad", { pad: true, id: 2 * i, code, face: String(i + 1), name: "PAD " + (i + 1),
  does: ["Joue le son. " + HOLD[0] + "▲ ▼ changent sa note, STOP la coupe.", "Plays the sound. " + HOLD[1] + "▲ ▼ change its note, STOP mutes it."] }));
for (const [i, name] of KNOBS) {
  const box = document.createElement("div"), el = document.createElement("button");
  box.className = "knob";
  el.className = "k";
  el.type = "button";
  el.tabIndex = -1;
  el.append(document.createElement("i"));
  box.append(el, name);
  $("knobs").append(box);
  control({ id: i, knob: i, name, face: name, does: i === 4 ? VALUE_HINT : KNOB_HINT }, el);
}

function names() {
  for (const c of controls) {
    const name = t(c.name || c.face);
    c.el.setAttribute("aria-label", name);
    if (c.knob !== undefined) continue;
    const key = c.code ? keyName(c.code) : "";
    c.el.textContent = t(c.face);
    if (key) c.el.append(Object.assign(document.createElement("kbd"), { textContent: key }));
  }
}

/* ---- the line that says what a key does, or what is held ---- */
let over = null;
function hint(c) {
  over = c;
  const held = locked(), box = $("hint"), b = document.createElement("b");
  if (held.length) {
    b.textContent = held.map((h) => t(h.name || h.face)).join(" + ") + t([" tenue. ", " held. "]);
    box.replaceChildren(b, t(["Touche autre chose, puis reclique dessus (ou Échap) pour lâcher.", "Press something else, then click it again (or Esc) to let go."]));
  } else if (c) {
    b.textContent = t(c.name || c.face) + " ";
    box.replaceChildren(b, t(c.does));
  } else box.textContent = t(["Passe sur une touche : son rôle s'affiche ici.", "Point at a key: what it does shows here."]);
}

/* ---- the keyboard ---- */
const RIGHT = { ShiftRight: "ShiftLeft", NumpadEnter: "Enter" };
addEventListener("keydown", (e) => {
  if (!node || e.metaKey || e.altKey || e.ctrlKey) return;
  if (e.target.closest && e.target.closest("a")) return;
  const code = RIGHT[e.code] || e.code;
  if (code === "Escape") return letGo();
  if (code === "Minus" || code === "Equal") { e.preventDefault(); return controls.find((c) => c.knob === 4).turn(code === "Equal" ? 1 : -1); }
  const c = code === "Space" ? controls.find((k) => !k.pad && k.id === (playing ? STOP : PLAY)) : byCode.get(code);
  if (!c) return;
  e.preventDefault();
  if (e.repeat) return;
  if (/^(Key|Semicolon|Comma|Period|Slash)/.test(code) && !e.shiftKey && e.key.length === 1) {
    const typed = e.key.toUpperCase();
    if (typed !== keyName(code)) { learnt[code] = typed; names(); }
  }
  hold(c, code, true);
});
addEventListener("keyup", (e) => {
  const code = RIGHT[e.code] || e.code;
  if (/^(Meta|Control|Alt)/.test(code)) return letGo();      // a Mac says nothing of the keys let go meanwhile
  for (const c of controls) hold(c, code, false);
});
addEventListener("blur", letGo);

/* ---- the screen and the lights ---- */
const light = (v) => Math.round(255 * Math.sqrt(v / LED_MAX));
function show({ canvas, leds }) {
  for (let i = 0; i < canvas.length; i++) {
    image.data.fill(canvas[i] * 17, 4 * i, 4 * i + 3);
    image.data[4 * i + 3] = 255;
  }
  ctx.putImageData(image, 0, 0);
  for (const c of controls) {
    if (c.knob !== undefined && c.knob !== 4) continue;
    const at = 3 * (c.knob === 4 ? LED_VALUE : c.pad ? LED_PAD + c.id : LED_KEY + c.id);
    const rgb = [...leds.subarray(at, at + 3)], key = rgb.join();
    if (key === c.lit) continue;
    c.lit = key;
    const top = Math.max(...rgb), colour = `rgb(${rgb.map(light).join(" ")})`;
    c.el.style.boxShadow = top ? `0 0 ${4 + top}px ${1 + top / 4}px ${colour}` : "";
    if (c.pad) {
      const share = Math.min(1, .35 + top / 14);
      c.el.style.background = top ? `color-mix(in srgb, ${colour} ${Math.round(100 * share)}%, #d8d4ca)` : "";
    }
  }
  playing = Math.max(...leds.subarray(3 * (LED_KEY + PLAY), 3 * (LED_KEY + PLAY) + 3)) > 3;   // 2 stopped, 4 to 10 playing
}

/* ---- the words beside it ---- */
const TRY = [
  ["play", ["Appuie sur <b>PLAY</b> (barre d'espace) : un petit morceau de départ joue.", "Press <b>PLAY</b> (space bar): a small starting song plays."]],
  ["pad", ["Tape les <b>8 pads du bas</b> par-dessus.", "Tap the <b>8 lower pads</b> on top of it."]],
  ["step", ["Clique sur les ronds <b>1 à 16</b> : tu poses ou enlèves des notes du dernier pad touché.", "Click the round keys <b>1 to 16</b>: you place or remove notes of the last pad you hit."]],
  ["track", ["Change de piste avec <b>BASSE</b>, <b>PIANO</b> ou <b>NAPPE</b>.", "Change track with <b>BASS</b>, <b>PIANO</b> or <b>PAD</b>."]],
  ["turn", ["Tourne <b>A, B, C, D</b> : glisse vers le haut ou utilise la molette.", "Turn <b>A, B, C, D</b>: drag up, or use the wheel."]],
];
const done = new Set();
function tried(c, turned) {
  const what = turned ? (c.knob < 4 ? "turn" : "") : c.pad ? (c.id % 2 ? "track" : "pad") : c.id === PLAY ? "play" : c.id >= STEP1 ? "step" : "";
  if (!what || done.has(what)) return;
  done.add(what);
  const li = document.querySelector(`[data-try=${what}]`);
  if (li) li.classList.add("done");
}
const touch = matchMedia("(hover: none)").matches;
const BOTH = touch ? [
  [["Deux touches à la fois", "Two keys at once"], ["Avec deux doigts, comme sur la machine.", "With two fingers, as on the machine."]],
] : [
  [["Avec le clavier", "With the keyboard"], ["Garde la touche du clavier enfoncée (elle est écrite sur chaque bouton) et clique l'autre à la souris.", "Keep the keyboard key down (it is written on each button) and click the other one."]],
  [["À la souris seule", "With the mouse alone"], ["<b>Clic droit</b> sur une touche : elle reste tenue. Reclique dessus pour la lâcher.", "<b>Right click</b> a key: it stays held. Click it again to let go."]],
];
const MOVES = [
  [["FUNC + CLR", "FUNC + CLR"], ["annuler (FUNC + OK : refaire)", "undo (FUNC + OK: redo)"]],
  [["FUNC + VALUE", "FUNC + VALUE"], ["le tempo", "the tempo"]],
  [["FUNC + ▲, puis ▼", "FUNC + ▲, then ▼"], ["copier la mesure, la coller sur une autre", "copy the bar, paste it on another"]],
  [["Un rond 1-16 + ▶", "A round key 1-16 + ▶"], ["allonger cette note", "make that note longer"]],
  [["Un rond 1-16 + A-D", "A round key 1-16 + A-D"], ["changer le son sur cette note seulement", "change the sound on that note only"]],
];
function words() {
  document.documentElement.lang = t(["fr", "en"]);
  document.title = t(["Essayer EasyDAW", "Try EasyDAW"]);
  /* (the page's own fixed texts: nothing from outside is written as HTML) */
  const list = (rows) => "<dl>" + rows.map(([a, b]) => `<dt>${t(a)}</dt><dd>${t(b)}</dd>`).join("") + "</dl>";
  $("side").innerHTML = `<h1>${t(["Essaie EasyDAW ici", "Try EasyDAW here"])}</h1>
    <p>${t(["Une groovebox pour la SmplTrek de Sonicware. C'est le vrai programme qui tourne dans ta page, avec le son.", "A groovebox for Sonicware's SmplTrek. This is the real program running in your page, with sound."])}</p>
    <ol>${TRY.map(([id, text]) => `<li data-try="${id}"${done.has(id) ? ' class="done"' : ""}><span>${t(text)}</span></li>`).join("")}</ol>
    <h2>${t(["Tenir une touche et en toucher une autre", "Hold one key and press another"])}</h2>${list(BOTH)}
    <h2>${t(["Quelques gestes à deux touches", "A few two-key moves"])}</h2>${list(MOVES)}
    <h2>${t(["Ce qui manque ici", "What is missing here"])}</h2>
    <p>${t(["Pas de micro : SPLIT, KEY et LOOPER, qui jouent des sons enregistrés, restent vides. Rien n'est gardé quand tu fermes la page.", "No microphone: SPLIT, KEY and LOOPER, which play recorded sounds, stay empty. Nothing is kept once you close the page."])}</p>`;
  $("foot").innerHTML = t([
    `EasyDAW est gratuit : <a href="https://github.com/komak1983/easydaw">code et téléchargement</a>. Il tourne grâce à <a href="https://github.com/seawaffle/enaga">Enaga</a> de seawaffle (<a href="ENAGA-LICENSE.txt">licence MIT</a>). Projet indépendant, sans lien avec Sonicware.`,
    `EasyDAW is free: <a href="https://github.com/komak1983/easydaw">code and download</a>. It runs thanks to <a href="https://github.com/seawaffle/enaga">Enaga</a> by seawaffle (<a href="ENAGA-LICENSE.txt">MIT licence</a>). Independent project, not affiliated with Sonicware.`]);
  names();
  hint(null);
}
words();

/* ---- starting ---- */
const load = async (file) => {
  const r = await fetch(file);
  if (!r.ok) throw new Error(file + " " + r.status);
  return new Uint8Array(await r.arrayBuffer());
};
const fetched = Promise.all([load("app.wasm"), load("song.json")]);   // the starting song: web/demo.mjs
fetched.catch(() => {});                              // said once a start is asked for
async function start(which) {
  lang = which;
  words();
  $("fr").disabled = $("en").disabled = true;
  $("message").textContent = t(["Chargement…", "Loading…"]);
  try {
    const audio = new AudioContext({ sampleRate: 48000, latencyHint: "interactive" });
    audio.resume();
    const [[wasm, song]] = await Promise.all([fetched, audio.audioWorklet.addModule("worklet.mjs")]);
    const kept = Object.entries(JSON.parse(new TextDecoder().decode(song)));
    const card = [["LANGUE.BIN", Uint8Array.of(lang)], ...kept.map(([name, text]) => [name, Uint8Array.from(atob(text), (c) => c.charCodeAt(0))])];
    const files = card.map(([name, data]) => ({ path: new TextEncoder().encode("/ENAGA/DATA/TEST/" + name), data }));
    const made = new AudioWorkletNode(audio, "easydaw", { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { wasm: wasm.buffer, files } });
    made.port.onmessage = ({ data }) => {
      if (data.canvas) { if (!node) { node = made; unit.classList.remove("off"); } show(data); }
      if (data.stopped) stopped(data.stopped);
    };
    made.onprocessorerror = () => stopped("audio");
    made.connect(audio.destination);
    Object.assign(window.easydaw, { audio, made });
    /* Heard again after a phone call or a locked screen. */
    addEventListener("pointerdown", () => { if (audio.state !== "running") audio.resume(); }, true);
  } catch (e) { stopped(e.message); }
}
function stopped(why) {
  node = null;
  unit.classList.add("off");
  $("fr").disabled = $("en").disabled = false;
  $("message").textContent = t(["Ça n'a pas marché : ", "It didn't work: "]) + why;
}
$("fr").onclick = () => start(0);
$("en").onclick = () => start(1);
Object.assign(window, { easydaw: { controls } });                         // for the page's test
