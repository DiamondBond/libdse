#!/usr/bin/env python3
"""Offline host-3 runner. Only the Python standard library is required."""

import argparse
import hashlib
import json
from pathlib import Path
import platform
import struct
import subprocess
import sys
import zlib

ROOT = Path(__file__).resolve().parents[1]
SUITE = ROOT / "conformance/host-3"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def load(key):
    data = zlib.decompress((SUITE / (key + ".z")).read_bytes())
    if sha(data) != key:
        raise ValueError(f"Damaged fixture {key}")
    return data


def compare(want, got, name):
    if want == got:
        return
    size = min(len(want), len(got))
    i = next((j for j in range(size) if got[j] != want[j]), size)
    at = i // 4 * 4

    def word(data):
        return (
            f'0x{struct.unpack_from("<I", data, at)[0]:08x}'
            if at + 4 <= len(data)
            else "EOF"
        )

    raise ValueError(
        f'{name}, frame {at//8}, {"RL"[at%8==0]}, expected {word(want)}, '
        f"observed {word(got)}, bytes {len(want)} / {len(got)}"
    )


def self_test():
    a = struct.pack("<4I", 1, 2, 3, 4)
    for wrong in (bytes([a[0] ^ 1]) + a[1:], bytes(8) + a[:-8], a[:-8], a + b"x"):
        try:
            compare(a, wrong, "mutation")
        except ValueError:
            continue
        raise AssertionError("accepted changed samples or length")


def verify_room(name, data, expected):
    if sha(data) != expected:
        raise ValueError(f"Wrong room {name}")


def run(args):
    self_test()
    raw = (SUITE / "manifest.json").read_bytes()
    manifest = json.loads(raw)
    base = (44100, 48000)
    if args.rate and not args.profile:
        raise ValueError("Select --profile with --rate")
    cases = [
        c
        for c in manifest["cases"]
        if not args.profile
        or (
            c["mode"] == args.profile
            and not c["events"][0]["eq"]
            and c["rate"] in ([args.rate] if args.rate else base)
        )
    ]
    if not cases:
        raise ValueError("No matching cases")
    rates = sorted({c["rate"] for c in cases})
    if args.profile in ("spatial", "studio") and not args.rate and rates != list(base):
        raise ValueError("Missing required base rate")
    checked = {}
    for name, key in manifest["files"].items():
        if name.startswith("assets/"):
            path = args.rooms / Path(name).name
            if args.profile and not path.name.startswith(args.profile + "-"):
                continue
            checked[path.name] = path.read_bytes()
            verify_room(path.name, checked[path.name], key)
    if not args.profile:
        try:
            verify_room(
                "studio-48000.wav",
                checked["spatial-48000.wav"],
                manifest["files"]["assets/surround/studio-48000.wav"],
            )
        except ValueError:
            pass
        else:
            raise AssertionError("accepted swapped room")
    report = {
        "suite": manifest["suite"],
        "suite_sha256": sha(raw),
        "specification": manifest["specification"],
        "implementation": args.version,
        "artifact_sha256": sha(args.artifact.read_bytes()),
        "platform": platform.platform(),
        "profile": args.profile,
        "rates": rates,
        "cases": [],
    }
    for case in cases:
        e = case["events"][0]
        reads = case["reads"]
        values = [
            args.rooms,
            case["rate"],
            e["renderer"],
            e["flags"],
            e["gain"],
            reads[0] if len(reads) == 1 else 0,
            case["frames"],
            int(case["drain"]),
            e["eq"],
        ]
        command = [*args.adapter, *map(str, values)]
        x = load(case["input"])
        result = subprocess.run(
            command, input=x, stdout=subprocess.PIPE, check=True, timeout=30
        )
        tap, output = result.stdout[: len(x)], result.stdout[len(x) :]
        try:
            compare(load(case["tap"]), tap, "post-EQ")
            compare(load(case["output"]), output, "DSE")
            if (
                sha(output[:1024]) != case["first_block"]
                or len(output) != len(x) + 8 * case["tail"]
            ):
                raise ValueError("incorrect first block or tail count")
        except ValueError as exc:
            raise ValueError(f'{case["id"]} {exc}, last event {e}') from exc
        report["cases"].append(
            dict(
                id=case["id"],
                mode=case["mode"],
                eq=bool(e["eq"]),
                rate=case["rate"],
                tail=case["tail"],
                output=sha(output),
                result="exact",
            )
        )
    if not report["cases"]:
        raise ValueError("No matching cases")
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + "\n")
    print(
        f'{args.version} · {len(report["cases"])} cases · all sample words and counts match {manifest["suite"]}'
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rooms", type=Path, default=ROOT / "assets/rooms")
    parser.add_argument("--profile", choices=["spatial", "studio", "direct", "bypass"])
    parser.add_argument(
        "--rate",
        type=int,
        choices=[44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000],
        help="Single-rate diagnostic for a named profile",
    )
    parser.add_argument("--artifact", type=Path, default=ROOT / "build/adapter")
    parser.add_argument("--version", default="libdse 1.0.2 native")
    parser.add_argument("--report", type=Path)
    parser.add_argument("adapter", nargs="*", default=[str(ROOT / "build/adapter")])
    try:
        run(parser.parse_args())
    except (OSError, ValueError, zlib.error, subprocess.SubprocessError) as exc:
        sys.exit(f"FAIL · {exc}")
