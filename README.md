# libdse

Headphone processing and parametric EQ in portable C.

[Try DSE](https://diamondbond.github.io/dse/) · [Release](https://diamondbond.github.io/libdse/#downloads) · [API](https://diamondbond.github.io/libdse/api/) · [Specification](https://diamondbond.github.io/libdse/spec/) · [Publications](https://diamondbond.github.io/libdse/publications/) · [Changelog](CHANGELOG.md)

![Measured impulse response of Studio and Spatial at 48 kHz](docs/assets/impulse.svg)

A centred pulse arrives at frame 1,428 in both rooms. The lines show peak left-channel amplitude in 0.25 ms windows. Data come from the frozen Q2 Pod host renders, with width, contrast and dynamics disabled.

## Render your first stream

Build with GCC or Clang, Make, Python 3 and a POSIX host. The [C example](examples/render.c) reads interleaved stereo 48 kHz float32. It applies a −12 dB preamp, a 3 dB peak at 125 Hz and Spatial, then drains the final reflections.

```sh
make check
build/render assets/rooms < input.f32 > output.f32
```

1. Select a room with `dse_defaults`. Call `dse_parse` to load EQ text, then `dse_compile` to prepare settings.
2. Query the aligned storage size with `dse_query`. Supply the four original room WAVs to `dse_init`. The [example loader](examples/rooms.h) handles file ownership.
3. Call `dse_process` on each block. A separate post-EQ tap can drive an aligned bypass.
4. At the end call `dse_drain` until it writes zero frames. Dispose the context before releasing storage.

## Build WebAssembly

Use Clang with wasm-ld, a wasm32-wasi libc.a and Node.js 22 or newer. The Makefile looks for the WASI SDK or the wasm32-wasip1 runtime. Set `WASI_LIBC` to override the archive path.

```sh
make check-wasm check-scalar
node tools/bench.mjs
```

The [player](https://github.com/DiamondBond/dse) pins the tested SIMD module. The binding prepares a fixed-size arena outside the audio callback. No firmware, file system or browser is needed by the native renderer.

## Check your build

Run `python3 conformance/run.py --profile spatial` or `--profile studio` after building the adapter. Read the [test protocol](https://diamondbond.github.io/libdse/conformance/) and [benchmark methods](https://diamondbond.github.io/libdse/benchmarks/). This development snapshot tests Q2 Pod host output. Device qualification remains open.

## Credits

Contains the Diamond Sound Engine (DSE) by Diamond Bond, https://github.com/DiamondBond/q2-pod

Modified standalone version under [GPL-3.0-only](LICENSE) with the [DSE notice](assets/rooms/dse-notice.txt) and [MIT Crossfeed terms](assets/rooms/crossfeed-notice.txt). Jon Francombe’s 2017 University of Surrey IoSR measurements and the [Studio](assets/rooms/studio-notice.txt) and [Spatial](assets/rooms/spatial-notice.txt) adaptations use CC BY 4.0. See [runtime notices](assets/musl-COPYRIGHT.txt).
