// SPDX-License-Identifier: GPL-3.0-only
// Off-thread bindings. Only the C renderer and its preallocated views are
// needed on the audio thread. A new instance starts an independent stream.
export const rooms = ['spatial-48000.wav', 'spatial-room-48000.wav',
                      'studio-48000.wav', 'studio-room-48000.wav'];
export const profiles = { spatial: 3, studio: 4, direct: 5, bypass: 0 };

export function defaults(mode = 3) {
  return {
    mode, smart: mode ? 2 : 0, width: !mode ? 100 : mode === 3 ? 130 : 115,
    dynamics: mode === 3 || mode === 5 ? 3 : 0,
    contrast: mode === 3 || mode === 5 ? 1 : 0,
    crossfeed: 0, gain: 1,
    eq: { enabled: true, auto: false, preamp: 0, balance: 0, bands: [] },
  };
}

const encoder = new TextEncoder();
const decoder = new TextDecoder();

export class Engine {
  constructor(module) {
    this.module = module;
    const e = this.exports = new WebAssembly.Instance(module).exports;
    e.__wasm_call_ctors();
    const heap = e.memory.buffer;
    this.bytes = new Uint8Array(heap);
    this.config = new Float64Array(heap, e.config(), 162);
    this.audio = new Float32Array(heap, e.audio(), 32768);
    this.tap = new Float32Array(heap, e.tap(), 32768);
    this.version = this.string(e.version());
  }

  string(p) {
    return decoder.decode(this.bytes.subarray(p, this.bytes.indexOf(0, p)));
  }

  check(code) {
    if (code < 0) throw new Error(this.string(this.exports.error(code)));
    return code;
  }

  load(files) {
    const e = this.exports;
    if (files.length !== 4) throw new Error('Four room files required');
    files.forEach((file, i) => {
      if (file.byteLength !== (i % 2 ? 163896 : 8248)) throw new Error('Wrong room size');
      this.bytes.set(new Uint8Array(file), e.asset(i));
    });
  }

  write(s) {
    const {eq} = s;
    if (eq.bands.length > 30) throw new Error('At most 30 bands');
    this.config.set([s.mode, s.smart, s.width, s.dynamics, s.contrast, s.crossfeed,
      s.gain, +eq.enabled, +eq.auto, eq.bands.length, eq.preamp, eq.balance]);
    eq.bands.forEach((b, i) => {
      this.config.set([b.enabled === false ? 0 : b.channel, b.type, b.hz, b.db, b.q], 12 + 5*i);
    });
  }

  parse(text) {
    const e = this.exports;
    const data = encoder.encode(text);
    if (data.length > 16384) throw new Error('Preset exceeds 16,384 bytes');
    this.bytes.set(data, e.text());
    if (e.parse(data.length)) {
      throw new Error(`Line ${e.errorLine()} · ${this.string(e.errorReason())}`);
    }
    const v = this.config;
    const bands = Array.from({length: v[9]}, (_, i) => {
      const at = 12 + i*5;
      return { enabled: v[at] !== 0, channel: v[at] || 1, type: v[at+1],
               hz: v[at+2], db: v[at+3], q: v[at+4] };
    });
    return {enabled: true, auto: !!v[8], preamp: v[10], balance: v[11], bands};
  }

  response(eq, rate, frequencies = []) {
    const e = this.exports;
    if (frequencies.length > 384) throw new Error('At most 384 response points');
    this.write({...defaults(), eq});
    new Float64Array(this.bytes.buffer, e.hz(), 384).set(frequencies);
    this.check(e.response(rate, frequencies.length));
    return { suggested: this.config[10],
             pairs: new Float64Array(this.bytes.buffer, e.curves(), 2*frequencies.length).slice() };
  }

  init(settings, rate, enabled = true, match = false) {
    this.write(settings);
    this.check(this.exports.init(rate, +enabled, +match));
  }

  snapshot() {
    const e = this.exports;
    if (!e.stateSize()) throw new Error('Prepare DSE before taking a snapshot');
    return this.bytes.slice(e.state(), e.state()+e.stateSize());
  }

  packet(settings, rate) {
    const e = this.exports;
    this.write(settings);
    this.check(e.compile(rate));
    return this.bytes.slice(e.packet(), e.packet()+e.packetSize());
  }
}
