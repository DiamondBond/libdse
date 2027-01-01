## Build and link {#build}

Run `make check` in the [source archive](../downloads/@ARCHIVE@). Link the static library and math library after your object files. Use a C11 compiler with GCC or Clang vector extensions and an IEEE 754 little-endian target. The included example performs the complete lifecycle.

```sh
cc -std=c11 -Iinclude examples/render.c build/libdse.a -lm -o build/example
build/example assets/rooms < stereo-48k.f32 > processed.f32
```

## Prepare a stream {#prepare}

Call these operations away from the audio callback. [dse.h](dse.h) is the full public interface. Every operation returning a result uses zero for success. Pass a negative result to `dse_error` to get a static description.

1. Call `dse_defaults` with `DSE_SPATIAL`, `DSE_STUDIO`, `DSE_DIRECT` or `DSE_BYPASS`. Set your EQ, controls and known downstream linear gain between 0 and 1.
2. Call `dse_compile` for the stream rate to produce a complete immutable `dse_program`. Use only successful packets from this build. Build a new packet for every change.
3. Call `dse_query(rate, 2, max_block, &need)`. The maximum is 1 to 16,384 frames. The eight accepted rates appear in [Table 5](../spec/#timing).
4. Allocate `need.bytes` bytes aligned to `need.alignment` and keep the address fixed. The caller owns this memory until disposal.
5. Call `dse_init` with the four buffers in [Table 3](../spec/#rooms) order. The engine reads the complete WAVs, checks lengths and SHA-256 and prepares the rooms synchronously. Release the file buffers after the call. Prepare a replacement in separate storage before retiring a live context.

## Parse and preview EQ {#eq}

`dse_parse` accepts up to 16,384 bytes of supported Equalizer APO text using the C numeric locale. It writes the entire correction on success. On error inspect the line and static reason. A positive imported preamp is for review only. Choose a non-positive manual value or Auto and set the stored trim to zero before compiling it.

```text
Preamp: -12 dB
Filter 1: ON PK Fc 125 Hz Gain 3 dB Q 1
```

`dse_response` returns left and right dB pairs at frequencies from 0 to Nyquist. The curve excludes preamp and balance. The suggested attenuation uses the combined response with enabled bands. The active trim appears in `dse_status`. The library computes an Auto suggestion even when the bands are bypassed. A host can hold an existing trim by switching to manual with that value.

## Render and change settings {#render}

Use one caller at a time on each context. Separate contexts may run concurrently. `dse_process` replaces interleaved stereo float32 in place. Supply a disjoint buffer for the optional post-EQ tap or pass NULL. Both buffers require two floats per frame. A zero-length call consumes no input. Non-finite samples and magnitudes of at least 10⁶ become zero.

`dse_schedule` copies an entire packet for a given absolute frame. Keep at most 16 distinct future frames in ascending order. At the same frame the last accepted packet wins. Late, out-of-order and full-queue requests return distinct errors and preserve previous events. `dse_status` reports the next input frame, last effective frame, active and target mode, latency, remaining EQ ramp and tail bound.

## Finish or reset {#finish}

* **Continuous join** calls `dse_join` and preserves all history. A pause simply stops submitting frames.
* **Discontinuity** calls `dse_reset` with the new frame origin and prepared program. It clears histories and pending events. A rate change requires a newly prepared context.
* **Offline finish** calls `dse_drain` with positive capacity at most the maximum block until the written count is zero. The first call computes the bounded tail in full. Keep that work outside a real-time callback. Subsequent drains stay empty until reset.
* **Dispose** calls `dse_dispose`, then releases the caller-owned storage. Never reuse a pointer after releasing its arena.

## Compatibility {#compatibility}

libdse @VERSION@ keeps the C API and WebAssembly binding introduced in 1.0.0. Their versions follow [Semantic Versioning](https://semver.org/). A patch can correct the rendered sound. For bit-exact comparisons, use the specification edition and suite in the [build manifest](../release.json).

Use all four room files supplied with this release. The Studio reflection response has changed. Smart Width Auto uses the neutral Q2 Pod Auto Width Bias of zero. The API exposes no separate bias control.

Build the header, binding and engine together. ABI revision 1 uses fixed-width control fields with native C layout. Prepared values and memory snapshots are local to the exact build and rate. Do not serialize them across revisions. The WebAssembly binding transfers an initialized arena only between matching instances at the identical linear-memory address.
