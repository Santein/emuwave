// SPDX-License-Identifier: GPL-3.0-only
// Run the installed cartridge in the app's audio worklet, with no writes to the user's saves.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { runInThisContext } from 'node:vm';
import { changedSectors, packSectors } from '../../app/engine/persistence.js';

const file = path => readFileSync(new URL('../../app/' + path, import.meta.url));
const bytes = path => Uint8Array.from(file(path)).buffer;
const cart = JSON.parse(file('library.json')).carts.find(item => item.id === 'voltsquad');
assert.equal(cart.version, '2.4');
let Processor, processor, lcd, fault;
globalThis.sampleRate = 44100;
globalThis.AudioWorkletProcessor = class {
  port = { postMessage(message) {
    if (message.type === 'error') fault = message.message;
    if (message.halted) fault = 'firmware halted';
    if (message.lcd) lcd = message.lcd;
  }};
};
globalThis.registerProcessor = (_, ctor) => { Processor = ctor; };
runInThisContext(file('engine/worklet.js').toString());
const out = [new Float32Array(128), new Float32Array(128)];
const flash = name => new Uint8Array(processor.x.memory.buffer, processor.x[name](),
  processor.x.fm1_flash_len()).slice();

function run(ms) {
  let peak = 0;
  const deadline = processor.x.fm1_ms() + ms;
  for (let n = 0; processor.x.fm1_ms() < deadline; n++) {
    assert.ok(n < ms * 5 + 500, 'stalled clock');
    processor.process([], [out]);
    assert.ifError(fault);
    for (const channel of out) for (const sample of channel) peak = Math.max(peak, Math.abs(sample));
  }
  assert.ok(Number.isFinite(peak));
  return peak;
}
async function boot(seq, sectors) {
  processor = new Processor();
  await processor.port.onmessage({data: {type: 'boot', seq, sectors, wasm: bytes('engine/fm1_web.wasm'),
    package: bytes(cart.package), script: bytes(cart.script), mhz: 200, jit: true, chip: 'p25q80'}});
  assert.ifError(fault);
  run(3400);
}
function key(id, down) { processor.x.fm1_key(id, down); return run(75); }
function tap(id) { return Math.max(key(id, 1), key(id, 0)); }
function turn(id, delta) { processor.x.fm1_enc(id, delta); run(115); }

function chord(a, b) { key(a, 1); tap(b); key(a, 0); }
function save() {
  tap(9);
  run(650);
  const data = Buffer.from(flash('fm1_flash'));
  const at = data.indexOf('VLT3', 0xea000);
  assert.ok(at >= 0xea000, 'missing project bank');
  return data.subarray(at, at + data.readUInt32LE(at - 8));
}
const counts = bank => Array.from({length: 5}, (_, i) => bank[19 + 322 * i]);
const scene = () => lcd.slice(240 * 20, 240 * 208);
const header = () => lcd.slice(0, 240 * 18).join(',');
await boot(1, bytes(cart.flash));
const opening = header();
const positions = new Set();
for (let i = 0; i < 20; i++) {
  positions.add(header());
  const peak = tap(21);
  assert.ok(peak > .001, 'silent voice ' + i);
  turn(0, 1);
}
assert.equal(positions.size, 20);
assert.equal(header(), opening);
for (const encoder of [1, 6]) {
  const values = new Set();
  for (let i = 0; i < 20; ++i) {
    turn(encoder, 1);
    values.add(lcd.slice(215 * 240, 233 * 240).join(','));
    if (encoder === 1) assert.ok(tap(21) > .001);
  }
  assert.equal(values.size, 20);
}
chord(8, 11); // manual
tap(7);
run(1850);
assert.notEqual(header(), opening, 'fusion failed');
assert.equal(run(300), 0, 'unrequested backing in SymphoTron');
const forms = new Set();
for (let i = 0; i < 20; i++) {
  forms.add(header());
  turn(0, 1);
}
assert.equal(forms.size, 20);
tap(13);
run(1630);
const before = scene();
for (let i = 0; i < 8; ++i) {
  tap(21 + i);
  run(90);
}
assert.notDeepEqual(before, scene());
run(1600);
const stored = save();
assert.ok(counts(stored).every(n => n > 0), 'missing routed events ' + counts(stored));
console.log('Recorded', counts(stored));
tap(7);
run(3450);
assert.equal(header(), opening, 'four-beat disassembly');
assert.ok(run(3400) > .01, 'loops did not continue after separation');
const snapshot = packSectors(changedSectors(flash('fm1_flash_base'), flash('fm1_flash')));
await boot(2, snapshot.buffer);
assert.deepEqual(save(), stored);
tap(12);
assert.ok(run(3400) > .01, 'missing loops after reboot');
chord(11, 13);
const cleared = counts(save());
assert.equal(cleared[0], 0);
assert.deepEqual(cleared.slice(1), counts(stored).slice(1));
console.log('Volt Squad passed the panel, fusion, multitrack loop, save and reboot checks.');
