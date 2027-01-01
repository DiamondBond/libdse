# libdse 1.0.2

Both packages include DSE 1.0.2. The Studio and Spatial responses are in `assets/rooms`.
Keep the four WAV files together. Their order and digests are part of the
[sound specification](https://diamondbond.github.io/libdse/spec/#rooms).

## Linux x86-64

Include `include/dse.h` and link `build/libdse.a` followed by `-lm`.
The example renderer uses glibc 2.34 or later. It reads raw stereo
48 kHz float32 PCM, applies the example EQ and Spatial settings and
writes raw PCM including the final reflections.

```sh
build/render assets/rooms < input.f32 > output.f32
```

See [the C API](https://diamondbond.github.io/libdse/api/) and
`examples/render.c` to integrate the library into your own application.

## WebAssembly

Use `build/dse.wasm` for SIMD or `build/scalar.wasm` for the scalar build.
Both use `wasm/dse.mjs`. This example runs from the extracted directory
in Node.js with ES modules.

```js
import { readFileSync } from 'node:fs'
import { Engine, defaults, rooms } from './wasm/dse.mjs'

const engine = new Engine(new WebAssembly.Module(readFileSync('build/dse.wasm')))
engine.load(rooms.map(name => readFileSync('assets/rooms/' + name)))
engine.init(defaults(), 48000)
console.log(engine.version)
```

## Source and credits

Contains the Diamond Sound Engine (DSE) by Diamond Bond, https://github.com/DiamondBond/libdse

This standalone adaptation of [Q2 Pod commit 6c5e2c73a](https://github.com/DiamondBond/q2-pod/tree/6c5e2c73a7ae782ab1ee6506c2177f6e96729292) adds independent streams,
in-memory room loading and WebAssembly bindings. The
[corresponding source](https://github.com/DiamondBond/libdse/releases/download/v1.0.2/libdse-1.0.2.tar.gz)
includes the build instructions, examples and tests.

See `LICENSE` for GPL-3.0-only and `assets/rooms` for the DSE and MIT
Crossfeed notices. The Studio and Spatial responses adapt Jon Francombe’s
University of Surrey measurements under CC BY 4.0. The WebAssembly
package also includes `assets/musl-COPYRIGHT.txt`.
