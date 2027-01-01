<p align="center">
  <a href="https://diamondbond.github.io/libdse/"><img src="assets/readme-banner.svg" width="100%" alt="libdse. DSE in portable C. Measured impulse responses of Studio and Spatial at 48 kHz."></a>
</p>

<p align="center">
  <a href="https://diamondbond.github.io/dse/"><img src="assets/badges/try-dse.svg" alt="Try DSE" height="26"></a>
  <a href="https://github.com/DiamondBond/libdse/releases/latest"><img src="assets/badges/release.svg" alt="Release" height="26"></a>
  <a href="https://diamondbond.github.io/libdse/api/"><img src="assets/badges/api.svg" alt="API" height="26"></a>
  <a href="https://diamondbond.github.io/libdse/spec/"><img src="assets/badges/specification.svg" alt="Specification" height="26"></a>
  <a href="https://diamondbond.github.io/libdse/publications/"><img src="assets/badges/publications.svg" alt="Publications" height="26"></a>
  <a href="CHANGELOG.md"><img src="assets/badges/changelog.svg" alt="Changelog" height="26"></a>
</p>

**Measured response at 48 kHz.** A centred pulse arrives at frame 1,428 in both rooms. The lines show peak left-channel amplitude in 0.25 ms windows. Data come from the frozen Q2 Pod host renders, with width, contrast and dynamics disabled.

[libdse 1.0.2](https://github.com/DiamondBond/libdse/releases/tag/v1.0.2) provides DSE 1.0.2 as C source, a Linux x86-64 static library and renderer, and WebAssembly modules with the JavaScript binding. Both binary packages include the room responses.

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

[DSE player 1.0.3](https://github.com/DiamondBond/dse/releases/tag/v1.0.3) pins the tested SIMD module. The binding prepares a fixed-size arena outside the audio callback. No firmware, file system or browser is needed by the native renderer.

## Check your build

Run `python3 conformance/run.py --profile spatial` or `--profile studio` after building the adapter. Read the [test protocol](https://diamondbond.github.io/libdse/conformance/) and [benchmark methods](https://diamondbond.github.io/libdse/benchmarks/). The host-3 suite compares 64 synthetic signals and settings with frozen [Q2 Pod 2.1.8](https://github.com/DiamondBond/q2-pod/releases/tag/2.1.8) host renders. Read the [Studio and Spatial study](https://diamondbond.github.io/libdse/publications/studio-and-spatial.html) for measurements on music.

## Help

* **Room preparation fails.** Pass the directory containing the four original WAVs. Run `sha256sum -c SHA256SUMS` from that directory.
* **Wasm will not link.** Check the target archive and the Clang path. Set `WASI_LIBC` to the target library and rebuild.
* **A comparison fails.** Check the rate, control word, gain and first differing sample. Keep floating-point contraction disabled.

## Versions

libdse follows [Semantic Versioning](https://semver.org/) for its [C API](include/dse.h) and [WebAssembly binding](wasm/dse.mjs). Patches fix existing behaviour, minor releases add compatible features or deprecations, and major releases can break compatibility. Version 1.0.2 retains ABI 1.

A fix can change individual samples. For exact reproduction, match the [sound specification](https://diamondbond.github.io/libdse/spec/) and suite listed in the [build manifest](docs/release.json).

## Support and contributions

[Report a problem](https://github.com/DiamondBond/libdse/issues) · [Private security reporting](SECURITY.md) · [Contribution guide](CONTRIBUTING.md) · [Changes](CHANGELOG.md)

## Credits

Contains the Diamond Sound Engine (DSE) by Diamond Bond, https://github.com/DiamondBond/libdse

Modified standalone version under [GPL-3.0-only](LICENSE) with the [DSE notice](assets/rooms/dse-notice.txt) and [MIT Crossfeed terms](assets/rooms/crossfeed-notice.txt). Jon Francombe’s 2017 University of Surrey IoSR measurements and the [Studio](assets/rooms/studio-notice.txt) and [Spatial](assets/rooms/spatial-notice.txt) adaptations use CC BY 4.0. See [runtime notices](assets/musl-COPYRIGHT.txt).
