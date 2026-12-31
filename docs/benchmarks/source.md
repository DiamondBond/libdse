## Render timing {#results}

Each row measures 20,000 blocks of 128 stereo frames after 2,000 warm-up blocks. Times are in milliseconds on an AMD Ryzen 9 7900X running Linux x86-64 and Node.js 22.23.5. [Download the raw report](timing.json) for module hashes and memory sizes.

| Build | Rate | Median | 95th | 99.9th | Maximum |
|---|---:|---:|---:|---:|---:|
| SIMD | 44.1 kHz | 0.0087 | 0.0589 | 0.0953 | 0.3478 |
| SIMD | 48 kHz | 0.0088 | 0.0591 | 0.0942 | 2.2626 |
| Scalar | 44.1 kHz | 0.0126 | 0.1988 | 0.2975 | 0.5526 |
| Scalar | 48 kHz | 0.0127 | 0.2009 | 0.2748 | 0.3529 |

A block spans 2.90 ms at 44.1 kHz or 2.67 ms at 48 kHz. All observed blocks here finished inside those intervals. These measurements describe one desktop process. They exclude browser scheduling, decoding, device buffers and output hardware.

## Test methods {#methods}

```sh
make check-wasm check-scalar
node tools/bench.mjs
```

The benchmark times planar copies, 30 bands of EQ, DSE, the aligned comparison path and the shared peak check. It changes prepared settings every 173 blocks and switches between Spatial, Studio and Presets Off. Each Wasm instance has a fixed 8 MiB memory. The tested module bytes also passed the [sample comparisons](../conformance/).

## Browser coverage {#browser}

Chromium 156 and Firefox 160 on Linux each passed eight [worklet comparisons](worklet.json) at 44.1 and 48 kHz. The tests compare the post-EQ signal, DSE output and final mix with the frozen Q2 Pod results before master volume. [Run the comparisons in your browser](https://diamondbond.github.io/dse/tests/verify.html).

In Chromium, a [five-second continuity check](stress-5.json) at both rates recorded no skipped render blocks, clipping or non-finite samples. These checks cover the digital signal inside the browser. Sustained playback, mobile browsers and physical audio output remain unverified.
