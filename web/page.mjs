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

/* ---- every control, where it sits on the unit: centre and size measured on Sonicware's own picture of it,
   708 by 836, its empty edges cut so that the keys come out larger ---- */
const LEFT = 10, TOP = 14, WIDTH = 688, HEIGHT = 792;
const HOLD = ["Clic droit : elle reste tenue, puis ", "Right click keeps it held, then "];
/* number in Enaga, keyboard key (by place, any layout), x, y, face, print below, what it does */
const FKEYS = [
  [19, "ShiftLeft", 231, 397, "", "FUNC", ["Tenue avec une autre touche : son raccourci. Au clavier, garde Maj.", "Held with another key: its shortcut. On the keyboard, keep Shift down."]],
  [26, "Semicolon", 313, 397, "rec", "REC", ["Enregistre les pads et les boutons pendant la lecture.", "Records the pads and knobs while it plays."]],
  [20, "KeyO", 395, 397, "list", ["AIDE", "HELP"], ["F3. L'aide en haut de l'écran. Reste appuyé : le manuel.", "F3. Help at the top of the screen. Keep it pressed: the manual."]],
  [27, "KeyP", 477, 397, "home", ["MORCEAUX", "SONGS"], ["F4. Les morceaux ; encore pour revenir. Reste appuyé, musique arrêtée : le mode simple, pour apprendre (FUNC + cette touche, 3 secondes : en sortir).", "F4. The songs; again to go back. Keep it pressed, music stopped: the simple mode, for learning (FUNC + this key for 3 seconds: leave it)."]],
  [22, "Space", 231, 455, "play", "PLAY", ["Lancer la musique.", "Start the music."]],
  [29, "Space", 313, 455, "stop", "STOP", ["Arrêter la musique.", "Stop the music."]],
  [21, "KeyK", 395, 455, "mixer", "GLOBAL", ["F7. Tout le morceau et ses effets ; encore pour revenir (une piste choisie : d'abord GLOBAL). Reste appuyé : les automations de toutes les pistes.", "F7. The whole song and its effects; again to go back (a track chosen: GLOBAL first). Keep it pressed: every track's automations."]],
  [28, "KeyL", 477, 455, "pencil", ["SON", "SOUND"], ["F8. Choisir l'instrument de la piste ; encore pour revenir.", "F8. Choose the track's instrument; again to go back."]],
];
const ICONS = {                                         // 16 by 16
  rec: '<circle cx="8" cy="8" r="4.5" fill="#ff5b66"/>', play: '<path d="M4 2.5v11l9-5.5z"/>', stop: '<path d="M3.5 3.5h9v9h-9z"/>',
  list: '<path d="M2 2h12v12H2zM5 5.5h6M5 8h6M5 10.5h6" fill="none" stroke="currentColor" stroke-width="1.4"/>',
  home: '<path d="M8 2 1.5 8H4v6h3v-4h2v4h3V8h2.5z"/>', pencil: '<path d="m2 14 1-4 8-8 3 3-8 8z"/>',
  mixer: '<path d="M4 2v12M8 2v12M12 2v12M2.3 9.5h3.4M6.3 5h3.4M10.3 10.5h3.4" fill="none" stroke="currentColor" stroke-width="1.5"/>',
};
const KEYS = [                                          // number, key, class, x, y, w, h, face, what it does
  [8, "Digit9", "bar", 313, 350, 60, 14, "", ["Mesure d'avant (GLOBAL : le bloc). Avec FUNC : la doubler avant.", "Previous bar (GLOBAL: the block). With FUNC: double it before."], ["Touche gauche sous l'écran", "Left key under the screen"]],
  [9, "Digit0", "bar", 395, 350, 60, 14, "", ["Mesure d'après. Sur une mesure vide, OK l'ajoute. Avec FUNC : la doubler après.", "Next bar. On an empty one, OK adds it. With FUNC: double it after."], ["Touche droite sous l'écran", "Right key under the screen"]],
  [17, "ArrowUp", "arrow up", 107, 378, 36, 40, "", ["La ligne du dessus. Avec FUNC : copier la mesure.", "The line above. With FUNC: copy the bar."], "▲"],
  [24, "ArrowLeft", "arrow left", 66, 419, 40, 36, "", ["La note d'avant. Avec FUNC : doubler la mesure avant.", "The note before. With FUNC: double the bar before."], "◀"],
  [18, "ArrowRight", "arrow right", 149, 419, 40, 36, "", ["La note d'après. Avec FUNC : doubler la mesure après.", "The next note. With FUNC: double the bar after."], "▶"],
  [25, "ArrowDown", "arrow down-arrow", 107, 460, 36, 40, "", ["La ligne du dessous. Avec FUNC : coller la mesure.", "The line below. With FUNC: paste the bar."], "▼"],
  [30, "Backspace", "orange", 562, 436, 50, 50, "CLR", ["Une fois : efface ce qui est choisi. Reste appuyé : tout ce que montre l'écran. Tenu, avec un bouton, un STEP ou un pad : cette chose-là seulement.", "Once: clears what is chosen. Keep it pressed: all that the screen shows. Held with a knob, a STEP or a pad: only that."]],
  [23, "Enter", "orange", 638, 401, 50, 50, "OK", ["Valider, ou sortir du menu ouvert. Avec FUNC : refaire (et FUNC + CLR : annuler).", "Confirm, or leave the open menu. With FUNC: redo (and FUNC + CLR: undo)."]],
  [16, "Period", "oct", 43, 672, 36, 42, "", ["Les pads une octave plus bas.", "The pads an octave lower."], ["OCTAVE −", "OCTAVE −"]],
  [31, "Slash", "oct right", 666, 672, 36, 42, "", ["Les pads une octave plus haut.", "The pads an octave higher."], ["OCTAVE +", "OCTAVE +"]],
];
const TRACKS = [["BATTERIE", "DRUMS"], ["BASSE", "BASS"], "PIANO", ["NAPPE", "PAD"], "SPLIT", "KEY", "LOOPER"];
const STEPS = [..."12345678"].map((n) => "Digit" + n).concat([..."QWERTYUI"].map((c) => "Key" + c));
const UPPER = [..."ASDFGHJ"].map((c) => "Key" + c);
const LOWER = [..."ZXCVBNM"].map((c) => "Key" + c).concat("Comma");
const KNOBS = [[0, "A", 486, 208], [1, "B", 570, 208], [2, "C", 486, 307], [3, "D", 570, 307], [4, "VALUE", 655, 306]];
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
function place(cls, x, y, w, h, tag = "span", text = "") {
  const el = document.createElement(tag);
  el.className = cls;
  if (text) el.textContent = text;
  el.style.cssText = `left:${100 * (x - LEFT) / WIDTH}%;top:${100 * (y - TOP) / HEIGHT}%;` + (w ? `width:${100 * w / WIDTH}%;height:${100 * h / HEIGHT}%` : "");
  unit.append(el);
  return el;
}
const prints = [];                                      // words printed on it: element, text, keyboard key
const print = (x, y, text, code) => prints.push([place("print", x, y), text, code]);
function make(cls, x, y, w, h, c, face = "") {
  const el = place("k " + cls, x, y, w, h, "button");
  el.type = "button";
  el.tabIndex = -1;
  el.innerHTML = face;                                  // (this file's own icons and numbers)
  control(c, el);
  return el;
}
/* Drawn only, to find one's way: microphone and VOL. The large screen (index.html) covers the unit's own, 1.5 inch, and
   what is beside it: SYNC's jacks, the speaker, L and R (simon). */
print(653, 180, "VOL");
for (const [x, y] of [[606, 117], [655, 207]]) place("dial", x, y, 34, 34);
place("lamp", 565, 102, 16, 16);
place("grill", 654, 84, 32, 32);
place("name", 552, 48, 0, 0, "strong", "EasyDAW");
place("disc", 107, 419, 128, 128); place("frame", 231, 405, 78, 62); place("capsule", 600, 418.5, 150, 66);

for (const [id, code, cls, x, y, w, h, face, does, name] of KEYS) make(cls, x, y, w, h, { id, code, does, name: name || face }, face);
for (const [id, code, x, y, icon, name, does] of FKEYS) {
  make("pill", x, y, 58, 28, { id, code, does, name }, icon ? `<svg viewBox="0 0 16 16" fill="currentColor">${ICONS[icon]}</svg>` : "");
  print(x, y + 25, name, code);
}
STEPS.forEach((code, i) => make("step", 67 + 81.9 * (i % 8), i < 8 ? 522 : 598, 50, 50, { id: STEP1 + i, code, name: "STEP " + (i + 1),
  does: ["Pose ou enlève une note. " + HOLD[0] + "tourne A-D ou ▲ ▼ pour régler cette note seule.", "Places or removes a note. " + HOLD[1] + "turn A-D or press ▲ ▼ to set this note alone."] }, `<b>${i + 1}</b>`));
UPPER.forEach((code, i) => {
  make("pad", 108 + 81.9 * i, 678, 60, 60, { pad: true, id: 2 * i + 1, code, name: "TRK " + (i + 1),
    does: ["Choisit la piste. Encore : ses menus. Reste appuyé puis lâche : solo.", "Chooses the track. Again: its menus. Keep it pressed, then let go: solo."] }, "<kbd></kbd>");
  print(108 + 81.9 * i, 637, TRACKS[i]);
});
LOWER.forEach((code, i) => {
  make("pad", 67 + 81.7 * i, 759, 60, 62, { pad: true, id: 2 * i, code, name: "PAD " + (i + 1),
    does: ["Joue le son. " + HOLD[0] + "▲ ▼ changent sa note, STOP la coupe.", "Plays the sound. " + HOLD[1] + "▲ ▼ change its note, STOP mutes it."] }, "<kbd></kbd>");
  print(67 + 81.7 * i, 718, String(i + 1));
});
for (const [i, name, x, y] of KNOBS) {
  make("knob" + (i === 4 ? " value" : ""), x, y, 42, 42, { id: i, knob: i, name, does: i === 4 ? VALUE_HINT : KNOB_HINT }, "<i></i>");
  print(x, y - 28, name);
}

const kbd = (code) => Object.assign(document.createElement("kbd"), { textContent: keyName(code) });
function names() {
  for (const c of controls) {
    c.el.setAttribute("aria-label", t(c.name));
    const old = c.el.querySelector("kbd");
    if (old) old.textContent = keyName(c.code);
    else if (c.id >= STEP1 && !c.pad) c.el.append(kbd(c.code));
  }
  for (const [el, text, code] of prints) el.replaceChildren(t(text), ...(code ? [" ", kbd(code)] : []));
}

/* ---- the line that says what a key does, or what is held ---- */
let over = null;
function hint(c) {
  over = c;
  const held = locked(), box = $("hint"), b = document.createElement("b");
  if (held.length) {
    b.textContent = held.map((h) => t(h.name)).join(" + ") + t([" tenue. ", " held. "]);
    box.replaceChildren(b, t(["Touche autre chose, puis reclique dessus (ou Échap) pour lâcher.", "Press something else, then click it again (or Esc) to let go."]));
  } else if (c) {
    b.textContent = t(c.name) + (c.code && keyName(c.code) ? ` (${keyName(c.code)}) ` : " ");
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
    c.el.style.setProperty("--lit", top ? colour : "");
    c.el.style.setProperty("--glow", top ? `0 0 ${(top * .16).toFixed(1)}cqw ${(top * .04).toFixed(2)}cqw ${colour}` : "");
    c.el.classList.toggle("lit", top > 3);
    if (c.pad) c.el.style.background = top ? `color-mix(in srgb, ${colour} ${Math.round(100 * Math.min(1, .3 + top / 13))}%, #e9e6e2)` : "";
  }
  playing = Math.max(...leds.subarray(3 * (LED_KEY + PLAY), 3 * (LED_KEY + PLAY) + 3)) > 3;   // 2 stopped, 4 to 10 playing
}

/* ---- the words beside it ---- */
const TRY = [
  ["pad", ["Tape les <b>8 pads du bas</b> : la batterie répond.", "Tap the <b>8 lower pads</b>: the drums answer."]],
  ["step", ["Clique des ronds <b>1 à 16</b> : ils posent le dernier son touché dans la mesure.", "Click the round keys <b>1 to 16</b>: they place the last sound you hit in the bar."]],
  ["play", ["Appuie sur <b>PLAY</b> (barre d'espace), et continue à poser des sons.", "Press <b>PLAY</b> (space bar), and go on placing sounds."]],
  ["track", ["Passe à la <b>BASSE</b>, au <b>PIANO</b> ou à la <b>NAPPE</b>, et recommence.", "Move to <b>BASS</b>, <b>PIANO</b> or <b>PAD</b>, and do the same."]],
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
  [["Avec le clavier", "With the keyboard"], ["Garde la touche du clavier enfoncée (elle est écrite en petit sur la machine) et clique l'autre à la souris.", "Keep the keyboard key down (it is written small on the machine) and click the other one."]],
  [["À la souris seule", "With the mouse alone"], ["<b>Clic droit</b> sur une touche : elle reste tenue. Reclique dessus pour la lâcher.", "<b>Right click</b> a key: it stays held. Click it again to let go."]],
];
const MOVES = [
  [["FUNC + CLR", "FUNC + CLR"], ["annuler (FUNC + OK : refaire)", "undo (FUNC + OK: redo)"]],
  [["CLR + A-D", "CLR + A-D"], ["enlever l'automation de ce bouton", "take that knob's automation away"]],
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
const fetched = load("app.wasm");
fetched.catch(() => {});                              // said once a start is asked for
async function start(which) {
  lang = which;
  words();
  $("fr").disabled = $("en").disabled = true;
  $("message").textContent = t(["Chargement…", "Loading…"]);
  try {
    const audio = new AudioContext({ sampleRate: 48000, latencyHint: "interactive" });
    audio.resume();
    const [wasm] = await Promise.all([fetched, audio.audioWorklet.addModule("worklet.mjs")]);
    const files = [{ path: new TextEncoder().encode("/ENAGA/DATA/TEST/LANGUE.BIN"), data: Uint8Array.of(lang) }];   // no other file: an empty song
    const made = new AudioWorkletNode(audio, "easydaw", { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { wasm: wasm.buffer, files } });
    made.port.onmessage = ({ data }) => {
      if (data.canvas) { if (!node) { node = made; document.body.classList.remove("off"); } show(data); }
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
  document.body.classList.add("off");
  $("fr").disabled = $("en").disabled = false;
  $("message").textContent = t(["Ça n'a pas marché : ", "It didn't work: "]) + why;
}
$("fr").onclick = () => start(0);
$("en").onclick = () => start(1);
Object.assign(window, { easydaw: { controls } });                         // for the page's test
