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

**[libdse @VERSION@](https://github.com/DiamondBond/libdse/releases/tag/v@VERSION@)** tracks sustained notes in each ear to steady the stereo image and limits extra gain on sharp attacks. Both binary packages include the retuned Studio reflections. Read the [Studio and Spatial study](publications/studio-and-spatial.html) for measurements on music.

* [Download C and Wasm source](downloads/@ARCHIVE@)
* [Linux x86-64 library and renderer](https://github.com/DiamondBond/libdse/releases/download/v@VERSION@/libdse-@VERSION@-linux-x86_64.tar.gz) · [WebAssembly modules and JavaScript binding](https://github.com/DiamondBond/libdse/releases/download/v@VERSION@/libdse-@VERSION@-wasm.tar.gz)
* [Build manifest](release.json) · [Source checksums](downloads/SHA256SUMS) · [Release checksums](https://github.com/DiamondBond/libdse/releases/download/v@VERSION@/SHA256SUMS)
* [Download the offline test suite](downloads/host-3.tar.gz)
* [Read the specification](spec/) or [download the PDF](spec/dse.pdf)
* [Read the publications](publications/) and [review performance measurements](benchmarks/)
* [Library repository](https://github.com/DiamondBond/libdse) · [Releases](https://github.com/DiamondBond/libdse/releases) · [Player releases](https://github.com/DiamondBond/dse/releases)

[Licences and credits](notices/)
