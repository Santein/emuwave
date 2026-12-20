// SPDX-License-Identifier: GPL-3.0-only
// Run the installed cartridge in the app's audio worklet, with no writes to the user's saves.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { runInThisContext } from 'node:vm';
import { changedSectors, packSectors } from '../../app/engine/persistence.js';

const file = path => readFileSync(new URL('../../app/' + path, import.meta.url));
const bytes = path => Uint8Array.from(file(path)).buffer;
const cart = JSON.parse(file('library.json')).carts.find(item => item.id === 'domenica');
assert.equal(cart.version, '3.0');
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
function mode(delta) { key(8, 1); turn(0, delta); key(8, 0); }
function save() {
  tap(9);
  run(750);
  const data = Buffer.from(flash('fm1_flash'));
  const at = data.indexOf('DOM3', 0xea000);
  assert.ok(at >= 0xea000);
  return data.subarray(at, at + 1972);
}
await boot(1, bytes(cart.flash));
const opening = lcd.slice();
mode(1); // Flow -> Studio
run(1800);
for (const encoder of [0, 1, 6]) {
  const values = new Set();
  for (let i = 0; i < 20; i++) {
    turn(encoder, 1);
    values.add(lcd.slice(224 * 240, 235 * 240).join(','));
    if (encoder === 1) assert.ok(tap(14) > .001, 'silent instrument ' + i);
  }
  assert.equal(values.size, 20, 'encoder ' + encoder);
}
tap(7); turn(6, 1); turn(1, 1); turn(2, 1); tap(8);
tap(13); tap(14); tap(18); tap(21); run(4200);
tap(6); turn(1, 1); tap(13); tap(28); tap(32); tap(35); run(4200);
turn(1, 1); // recorded timbre should survive a live edit
const project = save();
assert.equal(project[15], 3);
assert.equal(project[48], 1); // kit
assert.equal(project[49], 3);
assert.equal(project[49 + 961], 3);
assert.equal(project[49 + 961 + 3], 5);
assert.equal(project[23], 6);
const snapshot = packSectors(changedSectors(flash('fm1_flash_base'), flash('fm1_flash')));
await boot(2, snapshot.buffer);
assert.equal(run(300), 0);
tap(12);
assert.ok(run(4800) > .01, 'missing replay');
assert.deepEqual(save(), project);
mode(1); tap(22); run(400); // Match
assert.notDeepEqual(lcd, opening);
assert.equal(save()[15], 0);
mode(1); tap(19); assert.equal(save()[15], 1); // Live
mode(1); tap(17); assert.equal(save()[15], 2); // Flow
key(11, 1); tap(13); key(11, 0);
const cleared = save();
assert.equal(cleared[49], 3);
assert.equal(cleared[49 + 961], 0);
console.log('Domenica passed all four modes, 60 encoder values, kits, recording, save, reboot and clear.');
