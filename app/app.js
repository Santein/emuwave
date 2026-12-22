// Emuwave: the M-VAVE FM-1 in the browser (fm1-emu's emulator core, MIT), running M-VAVE's stock firmware or
// fm1-dock with any synth of its catalog installed, played from an Akai MPK Mini.
import { changedSectors, packSectors } from "./engine/persistence.js";

const $ = (id) => document.getElementById(id);
const stored = (k, d = null) => { try { return localStorage.getItem(k) ?? d; } catch { return d; } };
const store = (k, v) => { try { localStorage.setItem(k, v); } catch { /* private mode */ } };
const status = $("status");

// ------------------------------------------------------------------ library
const lib = await (await fetch("library.json")).json();
const entries = [lib.stock, ...lib.carts];
const byId = new Map(entries.map((e) => [e.id, e]));
// ?play=<id> (each instrument's own repository links here) opens on that instrument
const asked = byId.get(new URLSearchParams(location.search).get("play"));
let current = asked || byId.get(stored("emuwave.cart")) || byId.get("cs1");
if (asked) store("emuwave.cart", asked.id);

// ------------------------------------------------------------------ the panel (drawn by the emulator's own wasm)
const wasm = await (await fetch("engine/fm1_web.wasm")).arrayBuffer();
const ui = (await WebAssembly.instantiate(wasm, { env: { fm1_jit_compile: () => 0 } })).instance.exports;
ui.panel_board(0);
const W = ui.panel_width(), H = ui.panel_height();
const canvas = $("panel"), ctx = canvas.getContext("2d");
canvas.width = W; canvas.height = H;

const themeSel = $("theme");
{
  const names = [];
  for (let i = 0; i < ui.panel_theme_count(); i++) {
    const p = ui.panel_theme_name(i);
    const mem = new Uint8Array(ui.memory.buffer);
    let e = p;
    while (mem[e]) e++;
    names.push(new TextDecoder().decode(mem.subarray(p, e)));
    themeSel.add(new Option(names[i], i));
  }
  themeSel.value = stored("emuwave.theme", String(Math.max(0, names.indexOf("Black"))));
  ui.panel_theme(Number(themeSel.value));
  themeSel.onchange = () => { ui.panel_theme(Number(themeSel.value)); store("emuwave.theme", themeSel.value); };
}

// FM-1 ids: buttons 0..13, keys 14..40 (F3..G5, 21 = C4); encoders SELECT 0, ALGORITHM 1, KNOB1-4 2..5, PRESETS 6
const BUTTON_IDS = { "OCT-": 0, "OCT+": 1, FX: 2, SCL: 3, ENV: 4, LFO: 5, EDIT: 6, GLO: 7, HOME: 8, SAVE: 9, ARP: 10, SEQ: 11, PLAY: 12, REC: 13 };
const ENC_IDS = { SELECT: 0, ALGORITHM: 1, KNOB1: 2, KNOB2: 3, KNOB3: 4, KNOB4: 5, PRESETS: 6 };
const encPanel = new Map();                // machine encoder id -> the panel's index (for the drawn knob turning)
for (let i = 0; i < 7; i++) encPanel.set(ui.panel_enc_id(i), i);

let node = null, ac = null, frame = null;
const down = new Uint8Array(64), holds = new Uint8Array(64), encClicks = new Int32Array(8), turning = new Uint32Array(9);
const POT_REST = 900;
let pot = Number(stored("emuwave.pot", POT_REST));

const send = (m) => node && node.port.postMessage(m);
function setKey(id, on) {
  if (down[id] === (on ? 1 : 0)) return;
  down[id] = on ? 1 : 0;
  send({ type: "key", id, down: on });
}
function press(id) { if (holds[id]++ === 0) setKey(id, true); }
function unpress(id) { if (holds[id] && --holds[id] === 0) setKey(id, false); }
function turnPanel(i, clicks) {           // by the panel's index
  encClicks[i] += clicks; turning[i] = 10;
  send({ type: "enc", enc: ui.panel_enc_id(i), clicks });
}
function turnEnc(id, clicks) { turnPanel(encPanel.get(id) ?? 0, clicks); }
function setPot(v) {
  pot = Math.max(0, Math.min(1023, Math.round(v)));
  turning[7] = 10;
  send({ type: "pot", value: pot });
  store("emuwave.pot", pot);
}

function draw() {
  const mem = () => ui.memory.buffer;
  if (frame) {                             // (the pointers first: getting one can grow the memory, which detaches its buffer)
    const lcd = ui.panel_lcd(), leds = ui.panel_leds();
    if (frame.lcd) { new Uint16Array(mem(), lcd, 240 * 240).set(frame.lcd); frame.lcd = null; }
    new Float32Array(mem(), leds, 41).set(frame.leds);
  }
  for (let i = 0; i < 64; i++) ui.panel_set(0, i, down[i]);
  for (let i = 0; i < 8; i++) ui.panel_set(1, i, encClicks[i]);
  ui.panel_set(2, 0, pot);
  for (let i = 0; i < 9; i++) { ui.panel_set(3, i, turning[i]); if (turning[i]) turning[i]--; }
  const p = ui.panel_draw();
  ctx.putImageData(new ImageData(new Uint8ClampedArray(mem(), p, W * H * 4), W, H), 0, 0);
  requestAnimationFrame(draw);
}
requestAnimationFrame(draw);

// pointer on the panel: keys and buttons held, knobs dragged or scrolled, MASTER as a pot
const at = (e) => { const r = canvas.getBoundingClientRect(); return [(e.clientX - r.left) * (W / r.width), (e.clientY - r.top) * (H / r.height)]; };
const pointers = new Map();
canvas.addEventListener("pointerdown", (e) => {
  const [, y] = at(e);
  const p = { grab: ui.panel_hit(...at(e)), lastY: y, acc: 0, held: -1 };
  pointers.set(e.pointerId, p);
  canvas.setPointerCapture(e.pointerId);
  if (p.grab >= 100 && p.grab < 200) { p.held = p.grab - 100; press(p.held); }
});
canvas.addEventListener("pointermove", (e) => {
  const p = pointers.get(e.pointerId);
  if (!p || p.grab < 0) return;
  const [, y] = at(e);
  if (p.held >= 14 && p.held < 41) {
    const h = ui.panel_hit(...at(e));
    if (h >= 114 && h < 141 && h - 100 !== p.held) { unpress(p.held); p.held = h - 100; press(p.held); }
  } else if (p.grab >= 0 && p.grab < 7) {
    p.acc += p.lastY - y;
    while (p.acc >= 12) { p.acc -= 12; turnPanel(p.grab, 1); }
    while (p.acc <= -12) { p.acc += 12; turnPanel(p.grab, -1); }
  } else if (p.grab === 7) setPot(pot + (p.lastY - y) * 4);
  p.lastY = y;
});
const release = (e) => { const p = pointers.get(e.pointerId); if (!p) return; if (p.held >= 0) unpress(p.held); pointers.delete(e.pointerId); };
for (const t of ["pointerup", "pointercancel", "lostpointercapture"]) canvas.addEventListener(t, release);
let wheelAcc = 0;
canvas.addEventListener("wheel", (e) => {
  const h = ui.panel_hit(...at(e));
  if (h < 0 || h > 7) return;
  e.preventDefault();
  if (h === 7) { setPot(pot - e.deltaY * 0.5); return; }
  wheelAcc -= e.deltaY;
  while (wheelAcc >= 40) { wheelAcc -= 40; turnPanel(h, 1); }
  while (wheelAcc <= -40) { wheelAcc += 40; turnPanel(h, -1); }
}, { passive: false });

// computer keyboard
const PIANO = "awsedftgyhujkolp;'";
const KEYBTN = { z: 0, x: 1, " ": 12, "shift ": 13, 1: 2, 2: 3, 3: 4, 4: 5, 5: 6, 6: 7, 7: 8, 8: 9, 9: 10, 0: 11 };
const ENC_KEYS = { ArrowLeft: [0, -1], ArrowRight: [0, 1], ArrowDown: [1, -1], ArrowUp: [1, 1], ",": [2, -1], ".": [2, 1] };
const heldKeys = new Map();
const DOMENICA_KEYS = "qwertasdfgzxc\nyuiophjklvbnm";              // Domenica Sportiva: two players, 13 keys each
// Ibiscus: 1-4 the chord's type, 5-8 what is added to it (as on its panel), 9 the page, 0 KEY mode, Space the loop
const IBISCUS_KEYS = { 1: 4, 2: 5, 3: 6, 4: 7, 5: 10, 6: 11, 7: 12, 8: 13, 9: 2, 0: 3, " ": 8, "shift ": 9 };
const SHIFTED = { "!": 1, "@": 2, "#": 3, $: 4, "%": 5, "^": 6, "&": 7, "*": 8 };
const keyId = (key, shift) => {
  const k = key.toLowerCase();
  if (current.id === "ibiscus") {
    const id = IBISCUS_KEYS[k === " " && shift ? "shift " : SHIFTED[k] ?? k];
    if (id !== undefined) return id;
  }
  if (current.id === "domenica") {
    const i = k === "enter" ? 13 : k.length === 1 ? DOMENICA_KEYS.indexOf(k) : -1;
    if (i >= 0) return 14 + i;
    if (k === "-") return 0;
    if (k === "+" || k === "=") return 1;
  } else {
    const i = PIANO.indexOf(k);
    if (i >= 0) return 21 + i;
  }
  return (k === " " && shift ? KEYBTN["shift "] : undefined) ?? KEYBTN[k] ?? -1;
};
const typing = (e) => e.target instanceof HTMLInputElement || e.target instanceof HTMLSelectElement;
addEventListener("keydown", (e) => {
  if (e.metaKey || e.ctrlKey || typing(e)) return;
  if (ENC_KEYS[e.key]) {
    e.preventDefault();
    const [index, clicks] = ENC_KEYS[e.key];
    if (["voltsquad", "pendolo", "domenica", "ibiscus"].includes(current.id)) turnEnc([0, 1, 6][index], clicks);
    else turnPanel(index, clicks);
    return;
  }
  const id = keyId(e.key, e.shiftKey);
  if (id < 0 || e.repeat) return;
  e.preventDefault();
  heldKeys.set(e.code, id);
  setKey(id, true);
});
addEventListener("keyup", (e) => {
  const id = heldKeys.get(e.code) ?? keyId(e.key, e.shiftKey);
  heldKeys.delete(e.code);
  if (id >= 0) setKey(id, false);
});

// ------------------------------------------------------------------ saves: what each synth wrote to flash, per synth
const db = await new Promise((res, rej) => {
  const r = indexedDB.open("emuwave", 1);
  r.onupgradeneeded = () => r.result.createObjectStore("flash");
  r.onsuccess = () => res(r.result);
  r.onerror = () => rej(r.error);
});
const idb = (mode, fn) => new Promise((res, rej) => {
  const t = db.transaction("flash", mode), r = fn(t.objectStore("flash"));
  t.oncomplete = () => res(r?.result);
  t.onerror = () => rej(t.error);
});
const loadSave = (id) => idb("readonly", (s) => s.get(id)).catch(() => null);
const writeSave = (id, bytes) => idb("readwrite", (s) => s.put(bytes, id));
const dropSave = (id) => idb("readwrite", (s) => s.delete(id));
// A save holds the whole flash, the synth's module as it was then too. A cart boots with its own module as published
// now, and from the save only what the player wrote (fm1-dock's flash map, dock.c): the settings' sector and what is
// above the modules' area (the preset banks). A record: the sector's offset (u32), its 4096 bytes.
const RECORD = 4 + 4096, SETTINGS_AT = 0x95000, MODULES_END = 0xe0000;
function crc32(bytes) {
  let c = ~0;
  for (const b of bytes) { c ^= b; for (let k = 0; k < 8; k++) c = c & 1 ? (c >>> 1) ^ 0xedb88320 : c >>> 1; }
  return ~c >>> 0;
}
// The settings' sector (dock.c st_t) naming the cart's synth as the one to start, over the player's own settings if
// there are any. So fm1-dock starts it at once, and once: a SELECT sent after the boot started it a second time.
const ST_MAGIC = 0x53425248, ST_LEN = 2016;
function settingsFor(entry, saved) {
  const rec = new Uint8Array(RECORD).fill(0xff), body = rec.subarray(4), v = new DataView(rec.buffer, 4);
  if (saved) body.set(saved.subarray(4));
  if (v.getUint32(0, true) !== ST_MAGIC || v.getUint32(4, true) !== ST_LEN || v.getUint32(8, true) !== crc32(body.subarray(12, ST_LEN))) {
    body.fill(0xff).fill(0, 0, ST_LEN);
    v.setUint32(0, ST_MAGIC, true);
    v.setUint32(4, ST_LEN, true);
  }
  // a module's key: the CRC of its name, 23 characters at most (the sine is the host's own, "(built in)")
  v.setUint32(12, crc32(new TextEncoder().encode(entry.id === "sine" ? "(built in)" : entry.module).subarray(0, 23)), true);
  v.setUint32(8, crc32(body.subarray(12, ST_LEN)), true);
  new DataView(rec.buffer).setUint32(0, SETTINGS_AT, true);
  return rec;
}
function bootFlash(entry, cart, saved) {
  const keep = [];
  let settings = null;
  if (saved) {
    const view = new DataView(saved.buffer, saved.byteOffset, saved.byteLength);
    for (let o = 0; o + RECORD <= saved.byteLength; o += RECORD) {
      const at = view.getUint32(o, true);
      if (at === SETTINGS_AT) settings = saved.subarray(o, o + RECORD);
      else if (at >= MODULES_END) keep.push(saved.subarray(o, o + RECORD));
    }
  }
  keep.push(settingsFor(entry, settings));
  const out = new Uint8Array(cart.byteLength + keep.length * RECORD);
  out.set(new Uint8Array(cart));
  keep.forEach((r, i) => out.set(r, cart.byteLength + i * RECORD));
  return out.buffer;
}

// ------------------------------------------------------------------ the machine
let seq = 0, running = null;               // running: { seq, entry, base }
const waiters = new Map();
const files = new Map();
async function bytesOf(url) {
  if (!files.has(url)) {
    const r = await fetch(url);
    if (!r.ok) throw new Error(`${url}: HTTP ${r.status}`);
    files.set(url, await r.arrayBuffer());
  }
  return files.get(url);
}

function onWorklet(e) {
  const m = e.data;
  if (m.type === "error") {
    const w = waiters.get(m.seq);
    if (w) { waiters.delete(m.seq); w.reject(new Error(m.message)); }
    if (m.seq === seq) status.textContent = `${current.title}: ${m.message}`;
    return;
  }
  if (m.type === "booted") {
    const w = waiters.get(m.seq);
    running = { seq: m.seq, entry: w?.entry, base: m.base };
    if (w) { waiters.delete(m.seq); w.resolve(); }
    return;
  }
  if (m.type === "snapshot") {
    if (m.flash && running && m.seq === running.seq) persist(running, m.flash);
    const w = waiters.get(`snap${m.request}`);
    if (w) { waiters.delete(`snap${m.request}`); w.resolve(); }
    return;
  }
  if (m.type !== "frame" || m.seq !== seq) return;
  if (!m.lcd && frame?.lcd) m.lcd = frame.lcd;
  frame = m;
  meter(m);
}

async function persist(session, flash) {
  try {
    const sectors = changedSectors(session.base, flash);
    if (sectors.length) await writeSave(session.entry.id, packSectors(sectors));
  } catch (err) { console.warn("save failed", err); }
}

let snapReq = 0;
function snapshot(pause) {
  if (!running) return Promise.resolve();
  const request = ++snapReq;
  return new Promise((resolve) => {
    waiters.set(`snap${request}`, { resolve, reject: resolve });
    send({ type: "snapshot", seq: running.seq, request, pause });
    setTimeout(() => { if (waiters.delete(`snap${request}`)) resolve(); }, 2500);
  });
}

let bootChain = Promise.resolve();
function boot(entry) {
  const task = async () => {
    await snapshot(true);                   // keep what the synth playing now saved
    const my = ++seq;
    frame = null;
    down.fill(0); holds.fill(0); encClicks.fill(0);
    status.textContent = `booting ${entry.title}…`;
    const pkg = await bytesOf(entry.package);
    const saved = await loadSave(entry.id);
    const cart = entry.flash ? await bytesOf(entry.flash) : null;      // (the stock firmware: none, its save as it is)
    const sectors = cart ? bootFlash(entry, cart, saved) : saved?.slice().buffer ?? null;
    const mhz = Number($("mhz").value);
    const ready = new Promise((resolve, reject) => {
      waiters.set(my, { resolve, reject, entry });
      setTimeout(() => { if (waiters.delete(my)) reject(new Error("boot timed out")); }, 30000);
    });
    send({ type: "boot", seq: my, wasm: wasm.slice(0), package: pkg.slice(0), sectors, syx: null, script: null, mhz, jit: true, chip: "p25q80" });
    await ready;
    if (pot !== POT_REST) send({ type: "pot", value: pot });
    status.textContent = `${entry.title} · ${mhz} MHz${saved ? " · your saves restored" : ""}`;
  };
  bootChain = bootChain.then(task, task).catch((err) => { status.textContent = `${entry.title}: ${err.message}`; });
  return bootChain;
}

async function power() {
  if (node) return;
  ac = new AudioContext({ sampleRate: 44100, latencyHint: "interactive" });
  if (!ac.audioWorklet) throw new Error("open Emuwave from http://localhost (run.command), not as a file");
  await ac.audioWorklet.addModule("engine/worklet.js");
  node = new AudioWorkletNode(ac, "fm1", { numberOfInputs: 0, outputChannelCount: [2] });
  node.connect(ac.destination);
  node.port.onmessage = onWorklet;
  await ac.resume();
  $("splash").hidden = true;
  $("powerled").classList.add("on");
  midiOpen();
  await boot(current);
}
$("power").onclick = () => power().catch((err) => { status.textContent = `audio did not start: ${err.message}`; });
$("mhz").value = stored("emuwave.mhz", "200");
$("mhz").onchange = () => { store("emuwave.mhz", $("mhz").value); if (node) boot(current); };
$("reset").onclick = async () => {
  if (!confirm(`Erase what ${current.title} saved in this browser and boot it fresh?`)) return;
  await bootChain;
  running = null;                          // (so the boot does not save it again first)
  await dropSave(current.id);
  if (node) boot(current);
};
// Panic: All Notes Off and sustain off on every channel, and, as not every firmware honours CC 123 (M-VAVE's stock
// one does not), a note-off for each of the 128 notes on every channel a note was played on (MIDI IN runs at 31250
// baud: 384 bytes, about 0.12 s a channel).
const playedOn = new Set();                // MIDI channels (0..15) note-ons went out on
function panic() {
  for (let ch = 0; ch < 16; ch++) send({ type: "midi", bytes: [0xb0 | ch, 123, 0, 0xb0 | ch, 64, 0] });
  for (const ch of playedOn) {
    const off = [];
    for (let n = 0; n < 128; n++) off.push(0x80 | ch, n, 0);
    send({ type: "midi", bytes: off });
  }
  playedOn.clear();
  for (let i = 0; i < 64; i++) if (down[i]) { holds[i] = 0; setKey(i, false); }
}
$("panic").onclick = panic;
addEventListener("pagehide", () => snapshot(false));
document.addEventListener("visibilitychange", () => { if (document.visibilityState === "hidden") snapshot(false); });

// the load meter: the audio thread's time the emulator takes
let lastMeter = 0;
function meter(m) {
  const now = performance.now();
  if (now - lastMeter < 500 || !m.quanta) return;
  lastMeter = now;
  const audioMs = (m.quanta * m.frames) / 44.1;
  const load = Math.round((100 * m.busy) / audioMs);
  $("loadbar").style.width = `${Math.min(100, load)}%`;
  $("loadbar").classList.toggle("hot", load > 85);
  $("loadtxt").textContent = `${load}%`;
  if (m.halted) status.textContent = `${current.title}: the emulated CPU halted`;
}

// ------------------------------------------------------------------ library UI
const KINDS = ["all", "stock", "analog", "digital", "keys", "ambient", "utility"];
let kind = "all";
$("libcount").textContent = `${entries.length} instruments`;
for (const k of KINDS) {
  const b = document.createElement("button");
  b.className = `chip${k === kind ? " on" : ""}`;
  b.textContent = k;
  b.onclick = () => { kind = k; for (const c of $("chips").children) c.classList.toggle("on", c === b); renderCards(); };
  $("chips").append(b);
}
$("search").oninput = renderCards;
function renderCards() {
  const q = $("search").value.trim().toLowerCase();
  $("cards").replaceChildren(...entries
    .filter((e) => (kind === "all" || e.kind === kind) && (!q || `${e.title} ${e.by} ${e.description} ${e.more || ""} ${(e.tags || []).join(" ")}`.toLowerCase().includes(q)))
    .map((e) => {
      const c = document.createElement("button");
      c.className = `card${e === current ? " on" : ""}`;
      c.style.setProperty("--accent", e.accent);
      c.title = e.description;
      const shot = document.createElement("div");
      shot.className = `shot${e.shot ? "" : " stock"}`;
      if (e.shot) shot.style.backgroundImage = `url(${e.shot})`; else shot.textContent = e.id === "stock" ? "FM-1" : e.title;
      c.append(shot);
      c.insertAdjacentHTML("beforeend", `<span class="k">${e.kind}</span><span class="t"></span><span class="b"></span>`);
      c.querySelector(".t").textContent = e.title;
      c.querySelector(".b").textContent = e.by;
      c.onclick = () => select(e);
      return c;
    }));
}
function showAbout() {
  $("now-name").textContent = current.title;
  $("now-by").textContent = current.by ? `by ${current.by}${current.version ? ` · ${current.version}` : ""}` : "";
  const a = $("about");
  a.replaceChildren();
  const img = document.createElement(current.shot ? "img" : "div");
  if (current.shot) { img.src = current.shot; img.alt = ""; } else { img.className = "card"; img.innerHTML = '<div class="shot stock">FM-1</div>'; }
  const txt = document.createElement("div");
  const p = (cls, html) => { const el = document.createElement("p"); if (cls) el.className = cls; el.innerHTML = html; txt.append(el); };
  const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
  p("", esc(current.description));
  if (current.more) p("", esc(current.more));
  if (current.voices) p("meta", `<b>Voices</b> ${esc(current.voices)}`);
  if (current.save) p("meta", `<b>Saving</b> ${esc(current.save)}`);
  if (current.id !== "stock") p("meta", `<b>Also inside</b> CS-1, Scintilla, OberVave, SINE · <b>Effects</b> ${lib.effects.join(", ")} (HOME → OPTIONS → EFFECT)`);
  if (current.original) p("meta", `<b>Original</b> <a href="${esc(current.original)}" target="_blank" rel="noopener" style="color:var(--blue)">${esc(current.original)}</a> · ${esc(current.license)}`);
  if (current.midiChannel) p("meta", `<b>MIDI</b> listens on channel ${current.midiChannel}: your MPK's keys are moved there automatically (KEYS CH: Auto).`);
  a.append(img, txt);
}
const KEY_HELP = $("keyhelp").innerHTML;
const IBISCUS_HELP = `Hold a chord button and press a key: <b>1 2 3 4</b> DIM MIN MAJ SUS · <b>5 6 7 8</b> add 6, m7, maj7, 9 ·
  <b>A W S E D F T G Y H U J K O L P</b> play · the panel's seven lowest keys are chord pads too · <b>↑ ↓</b> voicing · <b>← →</b> bass voicing · <b>, .</b> sound · <b>9</b> knob page ·
  <b>0</b> KEY mode · <b>Z</b> loop (hold: undo) · <b>Space</b> loop play / stop · <b>X</b> beat (hold: drums) · <b>Shift+Space</b> save`;
const showHelp = () => { $("keyhelp").innerHTML = current?.id === "ibiscus" ? IBISCUS_HELP : KEY_HELP; };
function select(e) {
  current = e;
  store("emuwave.cart", e.id);
  renderCards(); showAbout(); renderMpk(); showHelp();
  if (node) boot(e);
}
renderCards(); showAbout(); showHelp();

// ------------------------------------------------------------------ the MPK Mini
// Factory program 1 of the MPK mini (mk3, also the mk2 / Play / IV defaults): keys on channel 1, pads on channel 10
// (bank A notes 36-43, bank B 44-51), knobs CC 70-77. As fm1-emu's own profile for it (crates/fm1-map).
const TARGETS = [
  ...Object.keys(ENC_IDS), "MASTER", ...Object.keys(BUTTON_IDS),
  "KEYS MODE", "PANIC", "PREV SYNTH", "NEXT SYNTH", "NONE",
];
const DEFAULT_MAP = {
  knobs: [["cc", 1, 70, "KNOB1"], ["cc", 1, 71, "KNOB2"], ["cc", 1, 72, "KNOB3"], ["cc", 1, 73, "KNOB4"],
    ["cc", 1, 74, "SELECT"], ["cc", 1, 75, "PRESETS"], ["cc", 1, 76, "ALGORITHM"], ["cc", 1, 77, "MASTER"]],
  // pads by physical place, bottom row first (as the MPK numbers them): A1..A8, B1..B8
  pads: [["note", 10, 36, "PLAY"], ["note", 10, 37, "REC"], ["note", 10, 38, "SEQ"], ["note", 10, 39, "ARP"],
    ["note", 10, 40, "FX"], ["note", 10, 41, "ENV"], ["note", 10, 42, "LFO"], ["note", 10, 43, "GLO"],
    ["note", 10, 44, "OCT-"], ["note", 10, 45, "OCT+"], ["note", 10, 46, "KEYS MODE"], ["note", 10, 47, "PANIC"],
    ["note", 10, 48, "SCL"], ["note", 10, 49, "EDIT"], ["note", 10, 50, "SAVE"], ["note", 10, 51, "HOME"]],
};
// Ibiscus: the pads are its chord buttons, the types on the upper row; a pad the player has set keeps what it was given
const IBISCUS_PADS = ["ARP", "SEQ", "PLAY", "REC", "ENV", "LFO", "EDIT", "GLO", "OCT-", "OCT+", "KEYS MODE", "PANIC", "SCL", "FX", "SAVE", "HOME"];
const padTo = (i) => current?.id === "ibiscus" && map.pads[i][3] === DEFAULT_MAP.pads[i][3] ? IBISCUS_PADS[i] : map.pads[i][3];
let map = (() => { try { return JSON.parse(stored("emuwave.map")) || structuredClone(DEFAULT_MAP); } catch { return structuredClone(DEFAULT_MAP); } })();
const saveMap = () => store("emuwave.map", JSON.stringify(map));
let bank = "A", learning = null;           // learning: ["knobs" | "pads", index]

function controlEl(group, i) {
  const [type, ch, num] = map[group][i], to = group === "pads" ? padTo(i) : map[group][i][3];
  const el = document.createElement("div");
  el.className = group === "knobs" ? "knob" : "pad";
  el.dataset.group = group; el.dataset.i = i;
  if (group === "knobs") el.append(Object.assign(document.createElement("div"), { className: "cap" }));
  el.insertAdjacentHTML("beforeend", `<span class="name"></span><span class="src"></span>`);
  el.querySelector(".name").textContent = to;
  el.querySelector(".src").textContent = `${group === "knobs" ? "K" : bank}${(i % 8) + 1} · ${type === "cc" ? "CC" : "N"}${num} ch${ch}`;
  el.title = "Click, then move a control on your MPK to learn it. Right-click to choose what it does.";
  el.onclick = () => { learning = learning?.[0] === group && learning[1] === i ? null : [group, i]; renderMpk(); };
  el.oncontextmenu = (ev) => { ev.preventDefault(); choose(group, i); };
  if (learning?.[0] === group && learning[1] === i) el.classList.add("learning");
  return el;
}
function renderMpk() {
  $("mpk-knobs").replaceChildren(...map.knobs.map((_, i) => controlEl("knobs", i)));
  // the pads: top row 5-8 over the bottom row 1-4, as on the MPK
  const base = bank === "A" ? 0 : 8;
  $("mpk-pads").replaceChildren(...[4, 5, 6, 7, 0, 1, 2, 3].map((o) => controlEl("pads", base + o)));
}
for (const b of document.querySelectorAll("[data-bank]")) b.onclick = () => {
  bank = b.dataset.bank;
  for (const x of document.querySelectorAll("[data-bank]")) x.classList.toggle("on", x === b);
  renderMpk();
};
$("mapreset").onclick = () => { map = structuredClone(DEFAULT_MAP); saveMap(); renderMpk(); };
function choose(group, i) {
  const sel = $("pick-to");
  sel.replaceChildren(...TARGETS.map((t) => new Option(t, t)));
  sel.value = map[group][i][3];
  $("pick-src").textContent = group === "knobs" ? `KNOB ${i + 1}` : `PAD ${i < 8 ? "A" : "B"}${(i % 8) + 1}`;
  $("pick").onclose = () => { if ($("pick").returnValue === "ok") { map[group][i][3] = sel.value; saveMap(); renderMpk(); } };
  $("pick").showModal();
}
$("pick-to").ondblclick = () => { $("pick").close("ok"); };
renderMpk();

function flash(group, i, rot) {
  const el = document.querySelector(`[data-group="${group}"][data-i="${i}"]`);
  if (!el) return;
  if (rot !== undefined) el.querySelector(".cap")?.style.setProperty("--rot", `${rot}deg`);
  el.classList.add("lit");
  clearTimeout(el._t);
  el._t = setTimeout(() => el.classList.remove("lit"), group === "pads" ? 9e9 : 150);
}
const unflash = (group, i) => document.querySelector(`[data-group="${group}"][data-i="${i}"]`)?.classList.remove("lit");

// keys: to MIDI IN (each firmware's own MIDI), or pressing the FM-1's keys
const keysSel = $("keysmode"), chSel = $("keysch"), knobSel = $("knobmode");
for (let c = 1; c <= 16; c++) chSel.add(new Option(String(c), c));
keysSel.value = stored("emuwave.keys", "midi");
chSel.value = stored("emuwave.keysch", "auto");
knobSel.value = stored("emuwave.knobmode", "abs");
keysSel.onchange = () => store("emuwave.keys", keysSel.value);
chSel.onchange = () => store("emuwave.keysch", chSel.value);
knobSel.onchange = () => store("emuwave.knobmode", knobSel.value);
const lastCC = new Map();                  // absolute knobs: the value last seen, for the clicks to turn
const panelNote = new Map();               // note -> the panel key it pressed

function knobClicks(key, v) {
  if (knobSel.value === "rel64") return v - 64;
  if (knobSel.value === "rel2c") return v < 64 ? v : v - 128;
  const last = lastCC.get(key);
  lastCC.set(key, v);
  if (last === undefined) return 0;
  // at the ends of an absolute knob's travel, keep turning that way
  if (v === last && (v === 0 || v === 127)) return v ? 1 : -1;
  return v - last;
}

function act(to, on, value) {
  if (to in BUTTON_IDS) { if (on) press(BUTTON_IDS[to]); else unpress(BUTTON_IDS[to]); return; }
  if (!on) return;
  if (to === "KEYS MODE") { keysSel.value = keysSel.value === "midi" ? "panel" : "midi"; keysSel.onchange(); status.textContent = `MPK keys → ${keysSel.selectedOptions[0].text}`; }
  else if (to === "PANIC") panic();
  else if (to === "PREV SYNTH" || to === "NEXT SYNTH") {
    const i = entries.indexOf(current) + (to === "NEXT SYNTH" ? 1 : -1);
    select(entries[(i + entries.length) % entries.length]);
  }
}

function midiMessage(e) {
  const d = [...e.data];
  if (!d.length) return;
  pulse();
  const st = d[0] & 0xf0, ch = (d[0] & 0x0f) + 1;
  if (d[0] >= 0xf0) return;                  // clock / sysex: not forwarded (fm1-dock takes its own SysEx only)
  // learning: the first knob or pad message takes the control
  if (learning && (st === 0xb0 || (st === 0x90 && d[2] > 0))) {
    const [group, i] = learning;
    map[group][i] = [st === 0xb0 ? "cc" : "note", ch, d[1], map[group][i][3]];
    learning = null; saveMap(); renderMpk();
    return;
  }
  if (st === 0xb0) {
    const k = map.knobs.findIndex(([t, c, n]) => t === "cc" && c === ch && n === d[1]);
    const pd = k < 0 ? map.pads.findIndex(([t, c, n]) => t === "cc" && c === ch && n === d[1]) : -1;
    if (k >= 0) {
      const to = map.knobs[k][3];
      flash("knobs", k, -135 + (d[2] / 127) * 270);
      if (to === "MASTER") setPot((d[2] / 127) * 1023);
      else if (to in ENC_IDS) { const c = knobClicks(`${ch}:${d[1]}`, d[2]); if (c) turnEnc(ENC_IDS[to], c); }
      else act(to, d[2] > 63);
      return;
    }
    if (pd >= 0) { act(padTo(pd), d[2] > 63); return; }
  }
  if (st === 0x90 || st === 0x80) {
    const on = st === 0x90 && d[2] > 0;
    const p = map.pads.findIndex(([t, c, n]) => t === "note" && c === ch && n === d[1]);
    if (p >= 0) {
      if (on) flash("pads", p); else unflash("pads", p);
      const to = padTo(p);
      if (to in ENC_IDS) { if (on) turnEnc(ENC_IDS[to], 1); }
      else act(to, on);
      return;
    }
    if (keysSel.value === "panel") {
      if (on) {
        let n = d[1];
        while (n < 53) n += 12;              // into the FM-1's own keys, F3..G5
        while (n > 79) n -= 12;
        const id = n - 53 + 14;
        panelNote.set(d[1], id);
        press(id);
      } else if (panelNote.has(d[1])) { unpress(panelNote.get(d[1])); panelNote.delete(d[1]); }
      return;
    }
  }
  // everything else (keys, joystick, sustain, aftertouch) into the FM-1's MIDI IN jack
  const want = chSel.value === "auto" ? current.midiChannel || 0 : Number(chSel.value);
  if (want) d[0] = (d[0] & 0xf0) | (want - 1);
  if ((d[0] & 0xf0) === 0x90) playedOn.add(d[0] & 0x0f);
  send({ type: "midi", bytes: d });
}

let midi = null, ledOff = 0;
function pulse() {
  $("midiled").classList.add("on");
  clearTimeout(ledOff);
  ledOff = setTimeout(() => $("midiled").classList.remove("on"), 90);
}
$("midiled").classList.add("blue");
function midiConnect() {
  if (!midi) return;
  const sel = $("midiin"), want = stored("emuwave.midiin", "*");
  const names = [...midi.inputs.values()].map((i) => i.name);
  for (const o of [...sel.options]) if (o.value !== "*" && !names.includes(o.value)) o.remove();
  for (const n of names) if (![...sel.options].some((o) => o.value === n)) sel.add(new Option(n, n));
  sel.value = [...sel.options].some((o) => o.value === want) ? want : "*";
  for (const input of midi.inputs.values()) input.onmidimessage = sel.value === "*" || sel.value === input.name ? midiMessage : null;
  const mpk = names.find((n) => /mpk/i.test(n));
  $("midiname").textContent = mpk ? `${mpk} found` : names.length ? `${names.length} MIDI input${names.length > 1 ? "s" : ""} (no MPK found)` : "no MIDI input: plug in your MPK";
}
$("midiin").onchange = () => { store("emuwave.midiin", $("midiin").value); midiConnect(); };
async function midiOpen() {
  if (midi) return midiConnect();
  if (!navigator.requestMIDIAccess) { $("midiname").textContent = "this browser has no Web MIDI: use Chrome or Edge"; return; }
  try {
    midi = await navigator.requestMIDIAccess();
    midi.onstatechange = midiConnect;
    midiConnect();
  } catch { $("midiname").textContent = "MIDI access was not given"; }
}

// for the console and tests: emuwave.midi([0x90, 60, 100]) plays as if it came from the MPK
window.emuwave = { midi: (bytes) => midiMessage({ data: Uint8Array.from(bytes) }), select: (id) => select(byId.get(id)), lib, get node() { return node; }, get ac() { return ac; }, get current() { return current; } };
