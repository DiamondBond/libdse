## Corresponding source {#sources}

Contains the Diamond Sound Engine (DSE) by Diamond Bond, <https://github.com/DiamondBond/libdse>

The [libdse @VERSION@ source archive](../downloads/@ARCHIVE@) includes the public header, implementation, Wasm bindings, example host, build instructions and checks. This standalone adaptation of [Q2 Pod 2.1.8, commit 6c5e2c73a](https://github.com/DiamondBond/q2-pod/tree/6c5e2c73a7ae782ab1ee6506c2177f6e96729292) adds in-memory room preparation, independent stream state and host bindings. [Browse the library source](https://github.com/DiamondBond/libdse) or [view the player source](https://github.com/DiamondBond/dse).

## Software {#software}

The engine and player use [GPL-3.0-only](../assets/GPL-3.0.txt). Preserve the [DSE additional notice](../rooms/dse-notice.txt) and identify changes. Crossfeed incorporates the MIT-licensed work of Boris Mikhaylov, Xin and the m1plus-mod contributors. See the [complete Crossfeed notice](../rooms/crossfeed-notice.txt).

## Measurement credits {#rooms}

The front and reflection responses adapt Jon Francombe’s [IoSR Listening Room Multichannel BRIR dataset](https://doi.org/10.15126/surreydata.00813511), Institute of Sound Recording, University of Surrey, UK, 2017. The measurements and adaptations are licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Read the [Studio](../rooms/studio-notice.txt) and [Spatial](../rooms/spatial-notice.txt) notices for the changes to each response.

## WebAssembly runtime {#wasm}

The WebAssembly module links selected routines from [wasi-libc](https://github.com/WebAssembly/wasi-libc) supplied with the wasm32-wasip1 toolchain. See the [musl copyright and permission notices](../assets/musl-COPYRIGHT.txt) and [wasi-libc licensing information](https://github.com/WebAssembly/wasi-libc/blob/main/LICENSE). The player ships no device firmware, decoder or user audio.
