// SPDX-License-Identifier: GPL-3.0-only
import {readFileSync} from 'node:fs';
import {join} from 'node:path';
import {Engine, defaults, rooms} from '../wasm/dse.mjs';

const [path, dir, rate, id, flags, gain, block, frames, finish, text] = process.argv.slice(2);
const module = new WebAssembly.Module(readFileSync(path));
if (WebAssembly.Module.imports(module).length) throw new Error('Unexpected host imports');
const prepare = new Engine(module);
const settings = defaults(+id < 3 ? 0 : +id);
if (+id < 3) settings.crossfeed = +id;
if (!+flags || +id < 3) {
  settings.dynamics = settings.smart = settings.contrast = 0;
  settings.width = 100;
}
settings.gain = +gain;
if (text) settings.eq = prepare.parse(text);
prepare.load(rooms.map(name => readFileSync(join(dir, name))));
prepare.init(settings, +rate);
// Mirror the browser's transfer of the initialized state to another instance.
const host = new Engine(module), e = host.exports;
host.bytes.set(prepare.snapshot(), e.state());
const input = readFileSync(0);
const tap = Buffer.alloc(input.length);
const out = Buffer.alloc(input.length);
const reads = [1,511,17,1024,4037,4096,177,2048,3];
const view = offset => Buffer.from(e.memory.buffer, offset, 16384*8);
const audio = view(e.audio()), split = view(e.tap());
for (let at = 0, i = 0; at < +frames; ++i) {
  const n = Math.min(+block || reads[i%9], frames-at);
  input.copy(audio, 0, at*8, (at+n)*8);
  host.check(e.render(n));
  split.copy(tap, at*8, 0, n*8);
  audio.copy(out, at*8, 0, n*8);
  at += n;
}
process.stdout.write(tap);
process.stdout.write(out);
if (+finish) {
  for (let n; (n = host.check(e.drain(127))); ) process.stdout.write(Buffer.from(audio.subarray(0, n*8)));
  if (e.drain(127)) throw new Error('Second drain produced frames');
}
if (host.bytes.buffer !== e.memory.buffer) throw new Error('Render grew the heap');
e.dispose();
