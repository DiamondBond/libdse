## 1 · Scope and signal boundary {#scope}

**DSE Spatial** and **DSE Studio** are separately testable stereo rendering profiles for headphones and in-ear monitors. Each profile describes a particular processing history and room response. The [host-3 test suite](../conformance/) checks the output of each profile against the reference renderer.

### 1.1 What crosses the boundary

Suite frame zero is the first pair after a cold start or reset. A host may use an absolute frame offset. Each frame contains a left sample followed by a right sample. Use IEEE 754 binary32, ±1 for nominal full scale. Keep the original sample rate, interleaving, channel order and frame origin through the comparison. The suite encodes words in little-endian order.

| Table 1 · Signal | Location |
|---|---|
| Input | After optional preamp and parametric EQ, before width, dynamics and room processing |
| Output | After the linked DSE peak stage, before listening trims, comparison, master gain or sample packing |
| Optional tap | Exactly the signal entering DSE, one pair per input frame |

### 1.2 What a result covers

An implementation must reproduce every applicable case at **44,100 and 48,000 Hz** for a base profile. State any additional rates separately. Report the actual build, suite revision and tested profile. A result covers only the signals, settings and histories exercised.

The suite uses the host build of the Q2 Pod 2.1.8 renderer at commit 6c5e2c73a. It contains no recordings taken from a physical player. File decoding, system resampling, output devices and listening preference fall outside this comparison.

### 1.3 Reading the specification

Clauses 2 through 7 specify the behaviour to reproduce. Clause 8 defines the test and reporting rules. Exact output words in the versioned suite resolve implementation details for those cases. Some detector equations and transition details remain specific to the [reference source](../downloads/libdse-1.0.2.tar.gz). An adapter may use any language or internal representation.

## 2 · Profiles and controls {#profiles}

### 2.1 Initial settings

Start with empty histories, downstream gain 1, zero preamp, flat EQ, Auto Width Bias at zero and level matching off. A web session selects Spatial before the first frame. A host must prepare its selected response before making the room audible.

| Table 2 · Setting | Spatial | Studio | Presets Off |
|---|---|---|---|
| Renderer ID | 3 | 4 | 5 |
| Front and reflections | Spatial | Studio | None |
| Smart Width | Auto | Auto | Retain selection |
| Untouched manual width | 130% | 115% | 115% |
| Dynamics | Auto | Off | Retain selection |
| Spectral Contrast | Full range | Off | Retain selection |

**Presets Off** keeps analysis, delay, stereo controls, 0.5012 headroom gain and peak protection. Skip room filters, reflections and bass compensation. A fresh room-free program starts with Auto width, Auto dynamics and Full range contrast. A live selection can retain the previous controls.

**DSE Off** in the player selects the aligned post-EQ path. The reference engine continues rendering. In a pure bypass test, select renderer 0, 100% width and no other stereo effects. A bypass with independent Crossfeed is a separate test.

### 2.2 Supported overrides

* **Smart Width** accepts Off, On or Auto. Manual width runs from 50% to 150% in 5-point steps. Off uses the plain width matrix. On applies the adaptive widening above 100%. Auto retains the manual value for later recall.
* **Dynamics** accepts Off, Low, High or Auto. **Spectral Contrast** accepts Off, Full range or Presence only. Contrast requires an active DSE mode.
* Identify the active room and modified controls. An unavailable response must produce an error or leave a previous valid configuration active. A host must distinguish requested and active modes.

### 2.3 Selection and reset

Selecting either room restores its defaults in Table 2. An explicit manual width survives a change of room. Reset DSE restores Spatial, its original manual width and the three default processing choices. Keep the listener’s preamp, EQ, master gain and song position.

## 3 · Room responses {#rooms}

### 3.1 Content and order

Each profile requires its own two files in Table 3. The combined libdse renderer loads all four. Each is a four-channel 48 kHz IEEE float WAVE with a 56-byte header. Front responses hold 512 frames and reflection responses hold 10,240 frames. The channels are **LL, LR, RL, RR**, with the loudspeaker input first and the ear output second. Thus the left ear sums LL from the left input and RL from the right input.

**Table 3 · File identity**  
SHA-256 covers the entire file, including its header. A [plain-text manifest](../rooms/SHA256SUMS) is available for automated checks.

[Spatial front](../rooms/spatial-48000.wav) · 8,248 bytes  
`1fbebe519304652dc45b32410f0745605055ce90b058d4f58e976403474863bc`

[Spatial reflections](../rooms/spatial-room-48000.wav) · 163,896 bytes  
`ff06ff96151480c2121cf73f2791ae835b6da6ea4917861d319fd83523e76fc1`

[Studio front](../rooms/studio-48000.wav) · 8,248 bytes  
`7c7d16ac69ed9071b945c5baa8b735b61f35b9db3ad31009c9fe27b9aabad5dc`

[Studio reflections](../rooms/studio-room-48000.wav) · 163,896 bytes  
`7ef7d02bcfe748176e6d5701138f106e226369edaa6e17b40c64626d16cd82d5`

### 3.2 Preparing the coefficients

For room rate R, multiply each response by the binary32 factor **0.5012 × 44100 / R**, in that order. At 48 kHz keep the stored sample grid. At 44.1 kHz convert all four paths using the same 147:160 kernel. Centre input frame 20 on output frame 19.

For indices i from 0 through 7680, form a Kaiser window with β = 12. Start the series at one and add terms 1 through 24, multiplying the previous term by 36 × (1 − (i/7680)²) / j² at term j. Multiply by sinc(i/160), with exact zeros at non-zero multiples of 160. Sum symmetrically in binary64, then multiply each binary32 coefficient by the binary32 value of 147 divided by that sum.

For output n, sum source samples k in ascending order using coefficient index |160(n − 19) + 147(20 − k)|. Outside either range use zero. Retain the original response buffer length.

The [Studio](../rooms/studio-notice.txt) and [Spatial](../rooms/spatial-notice.txt) adaptations use Jon Francombe’s 2017 IoSR Listening Room measurements, University of Surrey, under CC BY 4.0.

## 4 · Analysis and rendering {#render}

### 4.1 Time and frequency grid

At the room rate, advance a 1,024-frame window by 256 frames. Use a = sin(π(n + 0.5)/1024) / √2 for analysis at sample n. Synthesis uses (8/3)a³ with a normalized inverse. For doubled real spectra and an unscaled inverse, use 4a³/(3 × 1024). The four shifted fourth powers of a sum to 3/8, giving unity overlap. Start with 768 empty frames and clear the first three synthesized hops. Zero magnitudes below 2⁻³⁶ before room windowing. Level detectors use a separate 10⁻¹⁵ floor.

Separate the packed stereo transform into two spectra. The 23 analysis bands have the following half-open bin boundaries at 48 kHz.

```text
0   4   6   8   11   14   18   23   29   36   44   54
65  78  93  111 133  159  190  227  271  324  388  513
```

At 44.1 kHz map every interior boundary k to ceil((2k − 1) × 24000 / 44100). Keep the endpoints at 0 and 513. Tabulate 1 − (1 − a)^(48000/R) at a = i/128 for i from 0 to 128. Store binary32 values, interpolate adjacent entries linearly and return 1 for a ≥ 1.

### 4.2 Front and reflections

Measure left and right power, their complex correlation, stereo movement and attacks before changing either send. Preserve the coherent centre while applying the selected width to the residual. Reduce extra width on strong pans, near mono, wide material and sustained narrow tones. Treat a transient separately from the beating of adjacent notes. Use a shared bass send for the five lowest bands.

To track sustained notes, compare each bin with its value three hops earlier. Stagger the bands over three hops. Smooth the complex cross-products separately in each ear with the rate-adjusted weight 0.07 before summing their magnitudes. Compare that sum with the smoothed power of both windows across neighbouring bands. Use separate entry and release thresholds to steady width, reflections and attack gain through the dips between beats.

Route the resulting front and reflection signals separately. Studio uses the shorter, more focused room return. Spatial allows additional midrange width and a stronger, longer return. Apply bass compensation only with a room selected. Apply the same real contrast gain to each ear of both sends.

### 4.3 Convolution

Use the 512-frame front response and four 512-frame early reflection partitions. The remaining 8,192 reflection frames occupy four 2,048-frame partitions. Preserve their offsets, overlaps and partial blocks across calls. Sum older partitions from newest to oldest, then add the current partition. Combine front + (early + late). Spatial leaves the first 512 reflection taps intact. When the decay trim exceeds 10⁻⁶, multiply the new input to later reflection histories by 1 − trim.

The reference uses radix-4 transforms of twice the partition size and separate binary32 additions and multiplications. Round to nearest, ties to even. A changed grouping, fused operation, approximate transcendental or different subnormal handling can change the result. The acceptance test uses no tolerance.

## 5 · Width, dynamics and contrast {#shape}

### 5.1 Width

From the bin above floor(240 × 1024/R) through the last nonzero taper bin, divide summed (L − R)² by summed L² + R². Floor each hop’s ratio at 10⁻⁷. The fast estimate (weight 0.10) constrains both Smart settings. The slow estimate (1/128) sets Auto width. Adjust both weights for rate. Clear at mean power ≤ 5 × 10⁻¹⁰ per channel and restart the slow estimate at 0.40.

Taper extra width with half-cosines from 190 to 455 Hz and from 12.2 to 17.8 kHz. Apply the room’s treble correction and per-band guards. At zero Auto Width Bias the nominal ceiling is 130%. Spatial allows 20 more points in the midrange. Auto ignores the saved manual width.

Search ±5 ms for delayed copies every fourth hop. After startup, check zero delay, any candidate delay and nearby lags on every eligible frame to limit the effect of isolated clicks. Moving copies require similar mid and side magnitudes and consistent phase rotation across four adjacent bands.

### 5.2 Dynamics

Track mean and peak stereo power over 200 ms and detect drops on a 14 ms scale. Define S(t) = x²(3 − 2x) for x = t clamped to [0, 1]. With r = mean / (peak + 10⁻²⁰), Auto sets attack lift to 0.05 + 0.15 × S((r − 0.025) / 0.135). Low uses 0.2 and High uses 0.4.

Multiply lift by onset strength to obtain b. Let c be the sum of the band’s two 48 kHz bin boundaries in §4.1. For b > 0.05 and c > 64, set e = b − 0.05 and replace b with 0.05 + e / (1 + 18e × S((c − 64) / 64)) before applying band weights.

In Spatial with Dynamics Auto, sum both ears’ one-sided bin powers to obtain P. Sum bins from edge 13 minus 3 up to edge 22 plus 3 (exclusive), then subtract the strongest seven-bin peak centred between edges 13 and 22 to obtain H. Count edges from zero. With T = 0.00125 × 1024² + 0.025P, multiply extra direct lift in bands 13 and above by 1 − S((H − T)/T).

### 5.3 Spectral Contrast

Off has unity gain. Presence only ends at 7,075 Hz. Full range includes both groups of extrema in Table 4. Between successive points interpolate dB with S(t), where t is the fractional log-frequency distance. For the reference log ratio of a to b, use 2v(1 + v²(1/3 + v²/5)) with v = (a − b)/(a + b). Convert dB to linear amplitude by raising 10 to dB/20.

**Table 4 · Frequency in Hz and gain in dB**

```text
2500        0          2674.985  −0.207628    3062.892  +0.194501
3547.329   −0.523423   4004.223  +0.201671    4580.878  −0.751750
5469.824   +0.343      6236.276  −0.806649    6696.937  +0.303810
7075        0          8060       0           8466.968  +0.106297
9270.906   −0.149532  10198.997  +0.128603   11916.422  −0.244928
13028.251  +0.297964  14887.104  −0.251418   15931.087  +0.288258
17398.621  −0.199682  18172.672  +0.013267   20000       0
```

## 6 · Timing and peak protection {#timing}

### 6.1 Reference arrival

Inject 0.5 into both channels at frame zero, followed by zeros. Disable width changes, dynamics and contrast for this measurement. Each of the three DSE modes must put the maximum absolute left sample at the listed frame. This landmark excludes the decoder, audio buffers and device.

| Table 5 · Rate | Direct frame | Delay | Qualification |
|---|---:|---:|---|
| 44.1 kHz | 1,427 | 32.36 ms | Base |
| 48 kHz | 1,428 | 29.75 ms | Base |
| 88.2 kHz | 2,918 | 33.08 ms | Optional |
| 96 kHz | 2,840 | 29.58 ms | Optional |
| 176.4 kHz | 5,744 | 32.56 ms | Optional |
| 192 kHz | 5,588 | 29.10 ms | Optional |
| 352.8 kHz | 11,380 | 32.26 ms | Optional |
| 384 kHz | 11,068 | 28.82 ms | Optional |

At the base rates, allow 768 frames of window history, 512 for rendering, 19 or 20 to the response peak and 128 of lookahead. For integer multiples of 2, 4 or 8, process the room change at the matching base rate. Add that change to the delayed full-rate path, scaled by 0.5012 in Presets Off.

<figure id="figure-1"><img src="../assets/impulse.svg" alt="Spatial and Studio peak together at 29.75 ms. Spatial reflections persist longer."><figcaption><strong>Figure 1.</strong> Left-channel absolute peaks in 0.25 ms windows at 48 kHz. Frozen host-3 pulses, including drain. The display ends each trace at its final frame and floors the plot at −100 dBFS.</figcaption></figure>

### 6.2 Protection

Use linked gain, 8× peak estimation and a −1 dBTP target (0.89125094) after the specified downstream gain. Raw samples may exceed this value when that gain is below unity. Check the final comparison mix once before master volume.

## 7 · Changes, joins and tails {#history}

### 7.1 Frame-addressed changes

Submit complete, validated settings. Frame F takes effect before processing pair F. Split a read at every accepted boundary. Reject past events and events earlier than the latest queued frame. At equal frames the last accepted event wins. A failed request leaves the previous program intact.

At startup apply the selected mode immediately. A change between DSE modes at F sets a target. At stream rate R, start the dip at the first render boundary with at least floor(R/50) pending frames and a fully wet outgoing room. Reselecting that room before handover cancels the change. Later requests wait during handover.

Switch renderers floor(R/50) − 1 frames into the dip. The hold includes this 10 ms fade down, the direct latency with lookahead and a floor(R/200) input ramp. Return over 80 ms. Dip gain is x³(4 − 3x) for normalized level x. Report active room and target separately. The player’s DSE switch uses a separate 10 ms aligned blend.

### 7.2 Optional equalizer

Cascade up to 30 binary64 peaking, low-shelf or high-shelf biquads in order, using RBJ Q coefficients and transposed direct form II. Apply preamp and balance once before rounding to binary32. Each enabled section acts on both, left or right channels. Frequency is 20 to 20,000 Hz, gain −24 to +24 dB and Q 0.1 to 10. The standalone manual preamp spans −60 to 0 dB.

A manual −12 dB trim with no filters gives a multiplier of approximately 0.25119. Auto uses the higher channel peak and limits the cut to 60 dB. Hold the selected attenuation when bypassing bands. Preserve matching histories on edits. Crossfade over 20 ms and retain the latest waiting correction during an active ramp.

### 7.3 End of stream

A continuous join preserves every history. A discontinuity resets filters, detector state, pending events and delays. Empty input has no tail. At an explicit finish discard future events and render zeros for the remaining delay and bounded reflection span.

1. For each live room reserve the direct arrival including lookahead plus floor(R/1000) frames, using the stream rate R. Take the larger delay during a switch.
2. A room with reflections adds up to floor(0.210R) frames, less quiet input already processed. Presets Off adds none. Take the longer remaining reflection span.
3. After the reserved delay, keep through the last frame with either magnitude at least 2⁻¹⁶. If any remain, append at most floor(R/250) frames within the span. Taper the last such 4 ms, shortened to fit the reflection region. From the last sample backwards multiply by i / fadeLength starting at i = 0.
4. Return each retained frame exactly once. Subsequent drains are empty. A live player may clock out the full bounded interval in real time. Compare exact trimmed tails at the offline boundary.

## 8 · Tests and reporting {#tests}

### 8.1 Repeat the comparison

Download the [offline suite](../downloads/host-3.tar.gz) and verify the [manifest](../conformance/manifest.json). It records the original source revision, compile flags, rates, input lengths, block schedules, settings, output digests and tail lengths. For each case, start from rest and repeat the given read sequence, shortening only the last read. Host-3 has one initial event at frame zero per case. Live changes need separate integration tests.

An adapter receives raw interleaved stereo on standard input. Write the full post-EQ tap followed by the rendered stream and any requested drain to standard output. The [protocol](../conformance/#adapter) defines arguments and byte order. The runner reads expected samples from independently frozen data.

**Table 6 · First second of Spatial**  
48,000 stereo frames, gain 1, flat EQ, default controls, 128- or 1,024-frame reads, no drain. The SHA-256 of the 384,000 output bytes is

`bdfd81a635c0c3b8fdb141dea543e7ff35b32555a37868bb40e9d924feb45983`

### 8.2 Pass and failure rules

For a base profile compare all cases of the named mode with empty EQ at both base rates. Report EQ and higher-rate tests separately. Check the tap, first 128 frames, full stream, counts and tails bit for bit. Reject any difference, including shifted, gain-adjusted or tolerance-matched output. Verify that a changed bit, a one-frame shift and exchanged rooms fail. A diagnostic must identify the case and first differing frame, ear, expected and actual words, and the last event.

Report the profile, implementation version, artifact hash, platform, processing rates, specification edition, suite revision and result. Distinguish self-tested builds from results independently verified by the project. State any changes to the sound under a distinct name. A report does not grant rights to the artwork, names or redistribution.

### 8.3 History and sources

**1 January 2027 · Version 1.0.2** uses [Q2 Pod 2.1.8, commit 6c5e2c73a](https://github.com/DiamondBond/q2-pod/tree/6c5e2c73a7ae782ab1ee6506c2177f6e96729292). The 64 host-3 cases cover the revised Studio response, sustained notes and sharp attacks. See the [build reports](../conformance/) and [source and credits](../notices/).

For exact comparisons, pair the suite and specification from the same [release](https://github.com/DiamondBond/libdse/releases). The [publications](../publications/) identify the revisions they measured.
