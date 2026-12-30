## Start with a stereo stream {#quick-start}

Use the same renderer in a native application or an AudioWorklet. Choose Spatial for a wider room, Studio for a more focused presentation, or switch the room off while keeping the stereo controls. The preamp and up to 30 bands of headphone correction work independently.

<figure><img src="assets/impulse.svg" alt="Studio and Spatial reach their direct peak at 29.75 ms and differ in the reflected tail."><figcaption>Measured left-channel response to a centred 0.5 pulse at 48 kHz. Each point is the maximum absolute sample in a 0.25 ms window. Source measurements come from the frozen Q2 Pod host renders with width, dynamics and contrast disabled.</figcaption></figure>

## Render a file {#example}

In the extracted source directory, build the C example and run it on 48 kHz stereo, interleaved float32 PCM. The example sets −12 dB preamp and a 3 dB peak at 125 Hz before Spatial. It drains the final reflections at end of input.

```sh
make check
build/render assets/rooms < input.f32 > output.f32
```

Read the [public API](api/) for control changes, streaming and memory ownership. Use the [conformance suite](conformance/) to check identical input against frozen output words.

## Downloads {#downloads}

**libdse @VERSION@** is a development build. The current sound specification is draft 0.1. No stable release has been tagged.

* [Download C and Wasm source](downloads/@ARCHIVE@)
* [Build manifest](release.json) · [Archive checksums](downloads/SHA256SUMS)
* [Download the offline test suite](downloads/host-1.tar.gz)
* [Read the specification](spec/) or [download the PDF](spec/dse-0.1.pdf)
* [Read the publications](publications/) and [review performance measurements](benchmarks/)
* [Library repository](https://github.com/DiamondBond/libdse) · [Releases](https://github.com/DiamondBond/libdse/releases) · [Player source](https://github.com/DiamondBond/dse)

Contains the Diamond Sound Engine (DSE) by Diamond Bond, <https://github.com/DiamondBond/q2-pod>
