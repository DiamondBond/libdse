# Contributing to libdse

Start with an [issue](https://github.com/DiamondBond/libdse/issues) describing the expected signal, actual result, platform and build. Report sensitive problems using [private reporting](SECURITY.md).

## Verify a change

1. Run `make check profiles`. Use `make check-wasm check-scalar` for the Wasm releases and `make asan` and `make tsan` with Clang where available.
2. Keep the measured input, gain, channel order and frame positions fixed. Save a regression test for a corrected defect. Compare `build/native.json`, `build/wasm.json` and `build/scalar.json` against the same host-3 manifest.
3. Run `make bench` on the same machine before and after a performance change. Include the toolchain, flags and reports in the pull request.

The control layer in `src/dse.c` owns state, event order and stream lifetime. The renderer and PEQ operate on already prepared data. Keep file access, allocation, waits and user interface code outside audio processing. Preserve attribution and mark changes to imported code.

## Documents and archives

The specification source is `docs/spec/source.md`. Run `make site` with Python Markdown installed. Run `make pdf` with Chromium, ChromeDriver, Poppler, qpdf and the Lato fonts. Inspect the tables and bookmarks. Build the source and conformance archives with `make package`. A sound change needs a new reference version, measurement notes and a separate suite. Keep published editions, suites and downloads intact.

## Prepare release assets

On Linux x86-64, run the following from a clean checkout of the release tag.
These commands use the published PDF, benchmark measurements and conformance
reports. Use the toolchain in `docs/release.json` to reproduce the tested bytes.

```sh
make check profiles check-wasm check-scalar
make CC=clang BUILD=build/clang CFLAGS="-O2 -fno-vectorize -fno-slp-vectorize" check
python3 tools/package.py --release
(cd build/release && sha256sum -c SHA256SUMS)
```

The binary packages include the room files, licences and [usage notes](BINARY.md).
