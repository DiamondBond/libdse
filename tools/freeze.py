#!/usr/bin/env python3
"""Build an offline comparison suite from the original host renderer only.

Usage: python3 tools/freeze.py path/to/q2-pod unused-output-directory
Never writes to an existing suite. The library is neither built nor loaded.
"""

from pathlib import Path
import ctypes as C
import hashlib
import importlib.util
import json
import platform
import subprocess as sp
import sys
import tempfile
import zlib

import numpy as np

REV = "6c5e2c73a7ae782ab1ee6506c2177f6e96729292"
RATES = (44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000)
READS = (1, 511, 17, 1024, 4037, 4096, 177, 2048, 3)
FLAGS = {0: 0, 1: 1, 2: 2, 3: 18424, 4: 504, 5: 18424}
NAMES = {
    0: "bypass",
    1: "feed-low",
    2: "feed-medium",
    3: "spatial",
    4: "studio",
    5: "direct",
}
EQ = (
    "Preamp: -7.5 dB\nFilter 1: ON LS Fc 98 Hz Gain 4.5 dB Q 0.71\n"
    "Channel: R\nFilter: ON PK Fc 2200 Hz Gain -3.25 dB Q 2.3\n"
    "Channel: L\nFilter: ON HSC Fc 9000 Hz Gain 1.5 dB Q 0.6\n"
)

# The original driver's initialization and stereo loop, plus the original
# filter, post-EQ tap and end-of-stream trimming. No host volume or packing.
DRIVER = r"""
#include "peq.h"
FINISH_REFLECTIONS
int trace(float *a, float *tap, int n, int rate, int id, int setting, unsigned block,
          const char *text, float gain, int finish) {
    stereo_dsp d;
    stereo_reset(&d, rate);
    d.cut = 1 - gain;
    if (id >= 3) {
        d.room = room_prepare(room_key(rate, id));
        if (!d.room) return -1;
        setting |= FEED_SURROUND | (id << ROOM_SHIFT);
    }
    peq_preset p;
    peq_dsp eq;
    if (*text) {
        if (!peq_parse(text, strlen(text), &p, 0)) return -2;
        peq_reset(&eq, rate, 2, &p);
    }
    unsigned sizes[] = {1, 511, 17, 1024, 4037, 4096, 177, 2048, 3};
    for (unsigned i = 0; n; ++i) {
        unsigned m = block ? block : sizes[i % (sizeof sizes / sizeof *sizes)];
        if (m > (unsigned)n) m = n;
        if (*text) peq_process(&eq, a, m);
        memcpy(tap, a, 8 * m);
        stereo_run(&d, a, m, setting);
        n -= m;
        a += 2 * m;
        tap += 2 * m;
    }
    unsigned tail, direct = room_delay(&d, &tail);
    unsigned frames = finish && d.room ? direct + tail : 0;
    if (frames) {
        if (*text) peq_process(&eq, a, frames);
        stereo_run(&d, a, frames, setting);
        af_data data = { .audio = a, .len = 8 * frames, .rate = rate };
        if (tail) finish_reflections(&data, direct);
        frames = data.len / 8;
    }
    free(d.room);
    return frames;
}
"""


def digest(data):
    return hashlib.sha256(data).hexdigest()


def freeze(q2, out):
    if sys.byteorder != "little":
        raise SystemExit("Capture on a little-endian host")
    out.mkdir()
    patch = q2 / "patch"
    spec = importlib.util.spec_from_file_location("rooms", q2 / "test/rooms.py")
    rooms = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(rooms)
    (q2 / "etc").symlink_to(rooms.ASSETS)
    original = rooms.compile_filter(q2)
    finish = (
        (patch / "peq_player.c")
        .read_text()
        .split("static void finish_reflections(", 1)[1]
    )
    driver = DRIVER.replace(
        "FINISH_REFLECTIONS",
        "static void finish_reflections(" + finish.split("\n}", 1)[0] + "\n}",
    )
    files = ("room_loader.c", "stereo.c", "surround.c", "crossfeed.c", "peq.c")
    flags = ["-O2", "-shared", "-fPIC", "-ffp-contract=off", "-DPEQ_HOST"]
    sp.run(
        [
            "cc",
            *flags,
            f'-DPEQ_ROOT="{q2}"',
            "-I",
            patch,
            *(patch / f for f in files),
            "-xc",
            "-",
            "-lm",
            "-pthread",
            "-o",
            q2 / "trace.so",
        ],
        input=driver,
        text=True,
        check=True,
    )
    trace = C.CDLL(str(q2 / "trace.so")).trace
    pcm = np.ctypeslib.ndpointer(np.float32, ndim=2, flags="C_CONTIGUOUS")
    trace.argtypes = [
        pcm,
        pcm,
        C.c_int,
        C.c_int,
        C.c_int,
        C.c_int,
        C.c_uint,
        C.c_char_p,
        C.c_float,
        C.c_int,
    ]
    sources = [
        patch / f
        for f in (
            *files,
            "peq.h",
            "peq_player.c",
            "width.h",
            "studio.inc",
            "spatial.inc",
            "contrast.inc",
        )
    ] + [q2 / "test/rooms.py"]
    sources += sorted(rooms.ASSETS.glob("s*-48000.wav"))
    sources = [p for p in sources if not p.name.startswith("surround-")]
    cases = []
    manifest = dict(
        suite="host-3",
        specification="1.0.2",
        origin=REV,
        scope=f"Q2 Pod 2.1.8 ({REV[:9]}) host C, float32 LE stereo",
        machine=platform.machine(),
        libc=platform.libc_ver(),
        numpy=np.__version__,
        compiler=sp.check_output(["cc", "--version"], text=True).splitlines()[0],
        flags=flags,
        files={str(p.relative_to(q2)): digest(p.read_bytes()) for p in sources},
        cases=cases,
    )

    def save(data):
        blob = data.tobytes()
        name = digest(blob)
        path = out / (name + ".z")
        if not path.exists():
            path.write_bytes(zlib.compress(blob, 9))
        return name

    def capture(
        name, x, rate, mode, block=128, eq="", finish=False, flags=None, gain=1
    ):
        flags = FLAGS[mode] if flags is None else flags
        x = np.ascontiguousarray(x, dtype="<f4")
        y = np.pad(x, ((0, rate // 3), (0, 0)))
        tap = np.empty_like(x)
        tail = trace(
            y, tap, len(x), rate, mode, flags, block, eq.encode(), gain, finish
        )
        assert 0 <= tail <= rate // 3
        if mode not in (1, 2):
            ref = original(tap, rate, mode, flags, block, 1 - gain)
            assert ref.tobytes() == y[: len(x)].tobytes(), name
        y = y[: len(x) + tail]
        assert np.isfinite(y).all()
        i = np.argmax(abs(y[:, 0]))
        cases.append(
            dict(
                id=name,
                rate=rate,
                mode=NAMES[mode],
                frames=len(x),
                reads=[block] if block else READS,
                events=[dict(frame=0, renderer=mode, flags=flags, eq=eq, gain=gain)],
                drain=finish,
                tail=int(tail),
                input=save(x),
                tap=save(tap),
                output=save(y),
                first_block=digest(y[:128].tobytes()),
                peak_frame_left=int(i),
                peak_bits=[f"{w:08x}" for w in y[i].view("<u4")],
            )
        )
        print(name, len(y), cases[-1]["output"][:16], "peak", i, flush=True)

    noise = np.random.default_rng(129).uniform(-0.1, 0.1, (48000, 2)).astype("<f4")
    capture("first-second", noise, 48000, 3, 1024)
    capture("first-second-128", noise, 48000, 3)
    capture("studio-44100", noise[:44100], 44100, 4, 0)
    capture("neutral", noise[:16001], 48000, 0, 0)
    capture("preamp", noise[:16001], 48000, 0, 1, "Preamp: -12 dB")
    capture("peq", noise[:16001], 48000, 0, 0, EQ)
    capture("peq-spatial", noise[:16001], 48000, 3, 128, EQ, True)
    capture(
        "peq-studio",
        noise[:16001],
        44100,
        4,
        0,
        EQ.replace("Preamp: -7.5 dB\n", ""),
        True,
    )
    for feed in (1, 2):
        capture(NAMES[feed], noise[:16001], 48000, feed, 0)
    for rate in RATES:
        x = np.zeros((max(4097, rate // 25) + 23, 2), dtype="<f4")
        x[0] = 0.5
        for mode in (3, 4, 5):
            capture(
                f"{NAMES[mode]}-{rate}-pulse", x, rate, mode, 0, finish=True, flags=0
            )
        if rate > 48000:
            continue
        # Smart Width should recognize a moving double, while isolated
        # clicks should not make an unrelated backing sound narrower.
        i = np.arange(24576)
        t = i / rate
        signal = noise[: len(i)].astype(np.float64)
        bins = np.fft.rfftfreq(len(i), 1 / rate)

        def band(lo, hi):
            spectrum = np.fft.rfft(signal, axis=0)
            spectrum[(bins < lo) | (bins > hi)] = 0
            wave = np.fft.irfft(spectrum, axis=0)
            return wave / wave.std(axis=0)

        mid, other = .025 * band(1300, 3750).T
        delay = (.002 + .0002 * np.sin(8 * np.pi * t)) * rate
        side = .35 * np.interp(i - delay, i, mid)
        x = np.column_stack((mid + side, mid - side))
        x[:, 0] += .03 * np.sin(2 * np.pi * 4687.5 * t)
        capture(f"spatial-{rate}-moving", x.astype("<f4"), rate, 3)

        x = np.column_stack((mid + .4 * other, mid - .4 * other))
        x[775::1024] += .2
        capture(f"studio-{rate}-clicks", x.astype("<f4"), rate, 4, 0)

        # Spatial Auto sees a soft and a strong treble attack on a steady
        # note near the edge of the detector's frequency range.
        envelope = .09 * ((i >= 6144) & (i < 7680)) + .17 * (
            (i >= 18432) & (i < 19968)
        )
        x = .18 * np.sin(2 * np.pi * 3550 * t[:, None])
        x = x + envelope[:, None] * band(6500, 14500)
        capture(f"spatial-{rate}-treble", x.astype("<f4"), rate, 3)

        # Use the firmware's own signals. The first second includes settling
        # and several beats, with a separate high-frequency backing.
        for hz, chord, _ in rooms.layered_notes(rate):
            if hz in (80, 450):
                for mode in (3, 4):
                    capture(
                        f"{NAMES[mode]}-{rate}-notes-{hz}",
                        chord[:rate],
                        rate,
                        mode,
                        0,
                    )

        # The burst starts at 200 ms. Presets Off isolates the direct path.
        times, _, hit = rooms.splash(rate, (2500, 4500))
        attack = .18 * np.sin(2 * np.pi * 1100 * times[:, None]) + .09 * hit
        for mode in (3, 5):
            capture(
                f"{NAMES[mode]}-{rate}-upper", attack[: rate // 2], rate, mode
            )

        x = noise[:8193].copy()
        x[0] = (0.5, 0)
        x[100:200, 1] *= -1
        x[500:1300, 1] = x[493:1293, 0]
        x[3000:3900] *= 61
        x[-1] = (0, -0.8)
        for mode in (3, 4, 5):
            capture(f"{NAMES[mode]}-{rate}-tail", x, rate, mode, 1, finish=True)
            capture(f"{NAMES[mode]}-{rate}-gain", x, rate, mode, 4096, gain=0.5)
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    repo, target = map(Path, sys.argv[1:])
    with tempfile.TemporaryDirectory() as folder:
        archive = sp.check_output(
            [
                "git",
                "-C",
                repo,
                "archive",
                REV,
                "patch",
                "test/rooms.py",
                "assets/surround",
            ]
        )
        sp.run(["tar", "-C", folder, "-xf", "-"], input=archive, check=True)
        freeze(Path(folder), target)
