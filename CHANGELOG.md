# Changes

## 1.0.1 · 31 December 2026

* Fixed Smart Width sensitivity to click timing and improved detection of moving stereo doubles. Spatial with Dynamics Auto now reduces extra lift on strong broadband treble attacks while preserving narrow notes.
* Matched [Q2 Pod commit 3337ee95b](https://github.com/DiamondBond/q2-pod/tree/3337ee95bad1cdd0154d9e567ac066df1cc24d82) and added six regression cases in host-2 for Sound Specification 1.0.1. The original specification and host-1 suite remain available.
* Kept ABI 1, the public interfaces, default controls and all four room responses unchanged.

## 1.0.0 · 31 December 2026

* Released the stable C interface with ABI revision 1, a Linux x86-64 package and scalar and SIMD WebAssembly modules.
* Extracted the stereo renderer and parametric EQ from Q2 Pod 2.1.6 with independently owned streams and in-memory rooms.
* Added C and WebAssembly bindings, an offline renderer, host-1 sample comparisons and the DSE Sound Specification 1.0.
