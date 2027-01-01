#!/usr/bin/env python3
"""Reproducible source, conformance and optional binary release archives."""

from pathlib import Path
import argparse
import gzip, hashlib, tarfile, re, json
import platform
import shutil

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument(
    "--release",
    action="store_true",
    help="Stage tested release assets in build/release",
)
args = parser.parse_args()

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "docs/downloads"
OUT.mkdir(exist_ok=True)
version = re.search(
    r'#define DSE_VERSION "([^"]+)"', (ROOT / "include/dse.h").read_text()
)[1]


def pack(name, names, out=OUT):
    paths = []
    for part in names:
        entry = ROOT / part
        paths.extend(entry.rglob("*") if entry.is_dir() else [entry])
    dest = out / (name + ".tar.gz")
    with dest.open("wb") as fd, gzip.GzipFile(
        fileobj=fd, filename="", mode="wb", mtime=0
    ) as gz, tarfile.open(fileobj=gz, mode="w|") as tar:
        for path in sorted(paths):
            if (
                path.is_dir()
                or OUT in path.parents
                or "__pycache__" in path.parts
                or path.name.endswith(".pyc")
            ):
                continue
            relative = path.relative_to(ROOT).as_posix()
            if relative in {
                "docs/spec/0.1.html", "docs/spec/dse-0.1.pdf",
                "docs/spec/1.0.html", "docs/spec/dse-1.0.pdf",
            }:
                continue  # Compatibility URLs are only for the website.
            if relative.startswith("conformance/host-") and SUITE not in path.parents:
                continue  # Each distribution carries only its own reference streams.
            if name == SUITE.name and relative == "conformance/README.md":
                relative = "README.md"
            info = tar.gettarinfo(str(path), name + "/" + relative)
            info.uid = info.gid = info.mtime = 0
            info.uname = info.gname = ""
            info.mode = 0o755 if relative == "build/render" else 0o644
            with path.open("rb") as data:
                tar.addfile(info, data)
    return hashlib.sha256(dest.read_bytes()).hexdigest() + "  " + dest.name + "\n"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


# A rebuild of source packages never relabels the archived benchmark platform.
SUITE = ROOT / "conformance/host-3"
suite_data = json.loads((SUITE / "manifest.json").read_bytes())
spec_pdf = ROOT / "docs/spec/dse.pdf"
reports = {
    k: json.loads((ROOT / "docs/conformance" / (k + ".json")).read_bytes())
    for k in ["native", "clang-native", "wasm", "scalar"]
}
source_files = [
    ROOT / "Makefile",
    *[
        p
        for d in ("include", "src", "wasm", "examples")
        for p in (ROOT / d).rglob("*")
        if p.is_file()
    ],
]
release = dict(
    version=version,
    tag="v" + version,
    upstream=suite_data["origin"],
    suite=suite_data["suite"],
    specification=suite_data["specification"],
    platform=reports["native"]["platform"],
    reference_tools={
        "gcc": "16.2.1",
        "clang": "23.1.5",
        "node": "22.23.5",
        "python": "3.14.10",
    },
    wasm_libc_sha256="1de0721c31519541bea0edf45294cb66aedcb9687e10e2a7e7aa5aef04e19792",
    float_flags=[
        "-ffp-contract=off",
        "-fno-fast-math",
        "-fno-math-errno",
        "-fno-strict-aliasing",
    ],
    binaries={k: r["artifact_sha256"] for k, r in reports.items()},
    rooms={p.name: digest(p) for p in sorted((ROOT / "assets/rooms").glob("*.wav"))},
    sources={p.relative_to(ROOT).as_posix(): digest(p) for p in sorted(source_files)},
    spec_pdf=digest(spec_pdf),
    suite_sha256=digest(SUITE / "manifest.json"),
)
if args.release:
    if (platform.system(), platform.machine()) != ("Linux", "x86_64"):
        raise SystemExit("Build the Linux x86-64 package on Linux x86-64")
    for kind, artifact in [
        ("native", "adapter"),
        ("clang-native", "clang/adapter"),
        ("wasm", "dse.wasm"),
        ("scalar", "scalar.wasm"),
    ]:
        report = reports[kind]
        if (
            not report["implementation"].startswith(f"libdse {version} ")
            or report["specification"] != release["specification"]
            or report["suite_sha256"] != release["suite_sha256"]
            or report["artifact_sha256"] != digest(ROOT / "build" / artifact)
            or [c["id"] for c in report["cases"]]
            != [c["id"] for c in suite_data["cases"]]
            or any(c["result"] != "exact" for c in report["cases"])
        ):
            raise SystemExit(f"Missing or mismatched release results for {kind}")
(ROOT / "docs/release.json").write_text(json.dumps(release, indent=2) + "\n")

full = pack(
    "libdse-" + version,
    [
        "src",
        "include",
        "wasm",
        "assets",
        "examples",
        "conformance",
        "tests",
        "tools",
        "Makefile",
        "README.md",
        "BINARY.md",
        "LICENSE",
        "CONTRIBUTING.md",
        "SECURITY.md",
        "CHANGELOG.md",
        "docs",
    ],
)
suite = pack(SUITE.name, ["conformance", "assets/rooms", "LICENSE"])
study = OUT / "studio-and-spatial.zip"
checksums = full + suite
for archive in sorted(OUT.glob("*.tar.gz")):
    if archive.name not in {f"libdse-{version}.tar.gz", f"{SUITE.name}.tar.gz"}:
        checksums += f"{digest(archive)}  {archive.name}\n"
if study.is_file():
    checksums += f"{digest(study)}  {study.name}\n"
(OUT / "SHA256SUMS").write_text(checksums)

if args.release:
    stage = ROOT / "build/release"
    stage.mkdir(exist_ok=True)
    name = "libdse-" + version
    common = ["assets/rooms", "LICENSE", "BINARY.md", "docs/release.json"]
    sums = pack(
        name + "-linux-x86_64",
        common + ["include/dse.h", "build/libdse.a", "build/render", "examples"],
        stage,
    )
    sums += pack(
        name + "-wasm",
        common
        + [
            "wasm/dse.mjs",
            "build/dse.wasm",
            "build/scalar.wasm",
            "assets/musl-COPYRIGHT.txt",
        ],
        stage,
    )
    for src in [
        OUT / (name + ".tar.gz"),
        OUT / (SUITE.name + ".tar.gz"),
        ROOT / "docs/release.json",
        spec_pdf,
    ]:
        filename = f'dse-{release["specification"]}.pdf' if src == spec_pdf else src.name
        shutil.copyfile(src, stage / filename)
        sums += f"{digest(src)}  {filename}\n"
    (stage / "SHA256SUMS").write_text(sums)
