# DSE host-3

The [sound specification](https://diamondbond.github.io/libdse/spec/) defines the two independently testable profiles. The host-3 inputs for DSE 1.0.2 are synthetic. They include sustained notes with stereo backing and upper-midrange attacks. The expected streams come from the host renderer at [Q2 Pod commit 6c5e2c73a](https://github.com/DiamondBond/q2-pod/tree/6c5e2c73a7ae782ab1ee6506c2177f6e96729292).

## Run your own build

Extract the suite and change into its top directory. You need Python 3, the included rooms and a command-line adapter. Point both paths in the example to your built program. For a shared library or Wasm module, supply the engine binary as the artifact.

```sh
python3 conformance/run.py --profile spatial --version 'My renderer 1.0' \
  --artifact /path/to/adapter --report spatial.json /path/to/adapter
```

Use `--profile studio` for Studio. Each profile checks 44.1 and 48 kHz without EQ. Omit the selection for all 64 cases. A single-rate run, for example `--profile spatial --rate 96000`, is a diagnostic only.

## Adapter

Read left then right as little-endian float32 from standard input. The runner appends nine arguments to the command.

1. Room directory.
2. Processing rate in Hz.
3. Renderer ID. 0 is bypass, 1 and 2 are Crossfeed, 3 is Spatial, 4 is Studio and 5 is Presets Off.
4. Control flags. Zero selects neutral width, dynamics and contrast. Room defaults use 18424 for Spatial or Direct and 504 for Studio.
5. Downstream gain.
6. Read size. Zero repeats the sequence 1, 511, 17, 1024, 4037, 4096, 177, 2048, 3.
7. Input frame count. Shorten the final read as necessary.
8. Drain flag (1 to finish).
9. Complete EQ text or an empty string.

Start from rest and apply the event before frame zero. Write the full post-EQ tap to standard output, followed by the full rendered stream including any requested tail. Use standard error for diagnostics. Any nonzero exit fails the case.

The files in `conformance/host-3` use zlib compression. Their filenames are SHA-256 hashes of the uncompressed bytes. The manifest records provenance, lengths, events and expected outputs. A mismatch identifies the first differing sample or end of data. Preserve the frozen files when investigating a difference.

The C and JavaScript adapters illustrate the interface. To build them, use the full [libdse source](https://diamondbond.github.io/libdse/#downloads). The runners require no access to a Q2 or the network.
