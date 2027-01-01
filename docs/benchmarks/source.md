## Render timing {#results}

Each row measures 20,000 blocks of 128 stereo frames after 2,000 warm-up blocks. Times are in milliseconds on an AMD Ryzen 9 7900X running Linux x86-64 and Node.js 22.23.5. [Download the raw report](timing.json) for module hashes and memory sizes.

| Build | Rate | Median | 95th | 99.9th | Maximum |
|---|---:|---:|---:|---:|---:|
| SIMD | 44.1 kHz | 0.0083 | 0.0574 | 0.0855 | 0.3185 |
| SIMD | 48 kHz | 0.0083 | 0.0573 | 0.0847 | 1.7392 |
| Scalar | 44.1 kHz | 0.0123 | 0.1973 | 0.2564 | 0.3289 |
| Scalar | 48 kHz | 0.0124 | 0.1978 | 0.2555 | 0.3005 |

A block spans 2.90 ms at 44.1 kHz or 2.67 ms at 48 kHz. All observed blocks here finished inside those intervals. These measurements describe one desktop process. They exclude browser scheduling, decoding, device buffers and output hardware.

## Test methods {#methods}

```sh
make check-wasm check-scalar
node tools/bench.mjs
```

The benchmark times planar copies, 30 bands of EQ, DSE, the aligned comparison path and the shared peak check. It changes prepared settings every 173 blocks and switches between Spatial, Studio and Presets Off. Each Wasm instance has a fixed 8 MiB memory. The engine state takes 2,358,912 bytes at 44.1 kHz and 2,366,704 bytes at 48 kHz. The tested module bytes also passed the [sample comparisons](../conformance/).

## Browser coverage {#browser}

Chromium 156 and Firefox 160 on Linux each passed 44 [worklet comparisons](worklet.json) at 44.1 and 48 kHz. The checks include overlapping notes, moving doubles, clicks over stereo backing and sharp attacks. They compare the post-EQ signal, DSE output and final mix with the frozen Q2 Pod results before master volume. [Run the comparisons in your browser](https://diamondbond.github.io/dse/tests/verify.html).

In Chromium, a [five-second continuity check](stress-5.json) at both rates recorded no skipped render blocks, clipping or non-finite samples. These results cover the digital signal during the tested desktop sessions.
