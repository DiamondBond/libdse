# Changes

## 1.0.2 · 1 January 2027

* Matched the DSE renderer in [Q2 Pod 2.1.8](https://github.com/DiamondBond/q2-pod/tree/6c5e2c73a7ae782ab1ee6506c2177f6e96729292). It tracks sustained notes in each ear to steady width, reflections and attack gain as notes beat together. Dynamics limits extra lift on strong upper-midrange and treble attacks.
* Retuned Studio’s early reflections. Use the supplied Studio room file with this build. The other three responses, public interfaces, ABI 1 and default controls are unchanged. Auto Width Bias stays at zero.
* Added twelve cases for layered notes and attacks to the 64-case host-3 suite for [DSE Sound Specification 1.0.2](https://diamondbond.github.io/libdse/spec/).

## 1.0.1 · 31 December 2026

* Fixed Smart Width sensitivity to click timing and improved detection of moving stereo doubles. Spatial with Dynamics Auto now reduces extra lift on strong broadband treble attacks while preserving narrow notes.
* Matched [Q2 Pod commit 3337ee95b](https://github.com/DiamondBond/q2-pod/tree/3337ee95bad1cdd0154d9e567ac066df1cc24d82) and added six regression cases in host-2 for Sound Specification 1.0.1. The original specification and host-1 suite remain available.
* Kept ABI 1, the public interfaces, default controls and all four room responses unchanged.

## 1.0.0 · 31 December 2026

* Released the stable C interface with ABI revision 1, a Linux x86-64 package and scalar and SIMD WebAssembly modules.
* Extracted the stereo renderer and parametric EQ from Q2 Pod 2.1.6 with independently owned streams and in-memory rooms.
* Added C and WebAssembly bindings, an offline renderer, host-1 sample comparisons and the DSE Sound Specification 1.0.
