#!/usr/bin/env python3
"""Build the static library site and measured figures from reviewed local inputs."""

import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import shutil
import struct
import zlib

import markdown

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
SUITE = ROOT / "conformance/host-3"
MANIFEST = json.loads((SUITE / "manifest.json").read_bytes())
CASES = MANIFEST["cases"]
SPEC = MANIFEST["specification"]
DATE = "1 January 2027"
VERSION = re.search(
    r'#define DSE_VERSION "([^"]+)"', (ROOT / "include/dse.h").read_text()
)[1]
ORIGIN = "https://diamondbond.github.io/libdse/"
PLAYER = "https://diamondbond.github.io/dse/"
ARCHIVE = "libdse-" + VERSION + ".tar.gz"


def page(section, title, lead, label, actions, body, toc=False):
    root = "../" if section else "./"
    folder = DOCS / section
    here = ORIGIN + (section + "/" if section else "")
    links = ""
    for key, name in [("spec", "Specification"), ("publications", "Publications")]:
        active = ' aria-current="page"' if key == section else ""
        links += f'<a href="{root}{key}/"{active}>{name}</a>'
    actions = "".join(
        f'<a class="button{" primary" if not i else ""}" href="{url}"{" download" if url.endswith((".pdf", ".gz")) else ""}>{name}</a>'
        for i, (name, url) in enumerate(actions)
    )
    if toc:
        entries = "".join(
            f'<a href="#{anchor}">{heading}</a>'
            for anchor, heading in re.findall(r'<h2 id="([^"]+)">([^<]+)</h2>', body)
        )
        body = f'<div class="layout"><nav class="toc" aria-label="On this page"><strong>On this page</strong>{entries}</nav><article>{body}</article></div>'
    html = f"""<!doctype html>
<html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="color-scheme" content="light dark"><meta name="description" content="{lead}">
<title>{title} · libdse</title>
<link rel="canonical" href="{here}">
<link rel="icon" href="{root}assets/mark.svg?v=4" type="image/svg+xml"><link rel="stylesheet" href="{root}assets/site.css?v=4">
</head><body><div class="wrapper">
<header class="mast"><a class="brand" href="{root}"><img src="{root}assets/diamond.svg?v=3" alt="">libdse</a>
<nav class="links" aria-label="Main">{links}<a class="primary" href="{PLAYER}">Try DSE</a></nav></header>
<main><div class="banner"><p class="kicker">{label}</p><h1>{title}</h1>
<p class="lead">{lead}</p><div class="actions">{actions}</div></div>
{body}</main>
<footer class="foot"><span>DSE {SPEC} · libdse {VERSION}</span>
<nav aria-label="Project"><a href="{root}api/">API</a><a href="{root}conformance/">Conformance</a>
<a href="{root}benchmarks/">Benchmarks</a><a href="{root}#downloads">Downloads</a>
<a href="{root}notices/">Notices</a><a href="https://github.com/DiamondBond/dse">Player source</a></nav></footer>
</div></body></html>
"""
    folder.mkdir(exist_ok=True)
    if section == "spec":
        # Use the same edition and test suite in print as on screen.
        labels = f"""<style>@page {{
  @top-right {{ content:"SOUND SPECIFICATION     ·     {SPEC}" }}
  @bottom-left {{ content:"{DATE}     /     Suite {SUITE.name}" }}
}}</style>"""
        html = html.replace("</head>", labels + "\n</head>")
    (folder / "index.html").write_text(html)
    if section == "spec":
        # Preserve existing bookmarks and section fragments at the current edition.
        for alias in ("0.1.html", "1.0.html"):
            (folder / alias).write_text(html)


def chart():
    """Measure peaks in non-overlapping 0.25 ms windows, preserving time origin."""

    def data(mode):
        case = next(c for c in CASES if c["id"] == mode + "-48000-pulse")
        raw = zlib.decompress((SUITE / (case["output"] + ".z")).read_bytes())
        assert sha256(raw).hexdigest() == case["output"]
        left = [abs(x) for x, _ in struct.iter_unpack("<ff", raw)]
        assert left.index(max(left)) == 1428
        return [max(left[i : i + 12]) for i in range(0, min(len(left), 48 * 200), 12)]

    import math

    svg = [
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 880 334" role="img" aria-labelledby="title desc">',
        '<title id="title">Centred impulse at 48 kHz</title><desc id="desc">Spatial and Studio have the same direct arrival at 29.75 ms. Spatial has a stronger, longer reflection.</desc>',
        '<style>',
        ':root{--paper:#f6f8fb;--ink:#536071;--grid:#d2dbe6;--studio:#1757ac;--spatial:#596b82}',
        '@media screen and (prefers-color-scheme:dark){:root{--paper:#101216;--ink:#d3d9e0;--grid:#353941;--studio:#8baee1;--spatial:#d3d9e0}}',
        '</style>',
        '<rect width="880" height="334" rx="12" fill="var(--paper)"/>',
        '<g fill="var(--ink)" font-family="system-ui,sans-serif" font-size="16"><text x="27" y="35" font-weight="600">Left peak · dBFS</text>',
    ]
    for db in range(0, -101, -20):
        y = 64 - 2 * db
        svg.append(
            f'<path d="M82 {y}H842" stroke="var(--grid)"/><text x="69" y="{y+5}" text-anchor="end">{db}</text>'
        )
    for ms in range(0, 201, 25):
        x = 82 + 3.8 * ms
        svg.append(
            f'<path d="M{x} 64V264" stroke="var(--grid)"/><text x="{x}" y="288" text-anchor="middle">{ms}</text>'
        )
    svg.append('<text x="462" y="318" text-anchor="middle">Time from input · ms</text>')
    paths = {}
    for mode, offset in [("studio", 555), ("spatial", 700)]:
        colour = f"var(--{mode})"
        dash = ' stroke-dasharray="7 5"' if mode == "spatial" else ""
        path = " ".join(
            f"{82+i*.95:.2f},{64-40*math.log10(max(1e-5,v)):.2f}"
            for i, v in enumerate(data(mode))
        )
        paths[mode] = path
        svg.append(
            f'<path d="M{offset} 30h29" stroke="{colour}" stroke-width="2.5"{dash}/><text x="{offset+39}" y="35" fill="{colour}" font-weight="600">{mode.title()}</text><polyline points="{path}" fill="none" stroke="{colour}" stroke-width="1.7" stroke-linejoin="round"{dash}/>'
        )
    svg.append("</g></svg>")
    (DOCS / "assets/impulse.svg").write_text("\n".join(svg) + "\n")

    # The README has its own colour scheme and legend order.
    banner = ROOT / "assets/readme-banner.svg"
    text = banner.read_text()
    for mode, points in paths.items():
        label = f'>{mode.title()}</text><polyline points="'
        text, count = re.subn(re.escape(label) + '[^"]+', label + points, text)
        assert count == 1, f"Missing {mode} trace in README banner"
    banner.write_text(text)


def article(src):
    content = (
        src.read_text().replace("@ARCHIVE@", ARCHIVE).replace("@VERSION@", VERSION)
    )
    return markdown.markdown(
        content, extensions=["tables", "attr_list", "fenced_code", "toc"]
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--partial", action="store_true", help="Allow editing one page at a time"
    )
    args = parser.parse_args()
    chart()
    (DOCS / ".nojekyll").touch()
    shutil.copytree(ROOT / "assets/rooms", DOCS / "rooms", dirs_exist_ok=True)
    shutil.copyfile(ROOT / "include/dse.h", DOCS / "api/dse.h")
    shutil.copyfile(ROOT / "LICENSE", DOCS / "assets/GPL-3.0.txt")
    shutil.copyfile(SUITE / "manifest.json", DOCS / "conformance/manifest.json")
    for name in ["native", "wasm", "scalar", "clang/native", "spatial", "studio"]:
        result = ROOT / "build" / (name + ".json")
        if result.exists():
            report = json.loads(result.read_bytes())
            assert (
                report["suite_sha256"]
                == sha256((SUITE / "manifest.json").read_bytes()).hexdigest()
            )
            expected = [
                c
                for c in CASES
                if not report["profile"]
                or (
                    c["mode"] == report["profile"]
                    and not c["events"][0]["eq"]
                    and c["rate"] in (44100, 48000)
                )
            ]
            assert [c["id"] for c in report["cases"]] == [
                c["id"] for c in expected
            ] and all(c["result"] == "exact" for c in report["cases"])
            shutil.copyfile(
                result, DOCS / "conformance" / (name.replace("/", "-") + ".json")
            )
    page(
        "publications",
        "Publications",
        "Read the research papers, inspect the measurements and download the sound specification.",
        "DSE",
        [
            ("Research", "#research"),
            ("Specification", "#standard"),
            ("Validation", "#reports"),
        ],
        (DOCS / "publications/list.html").read_text(),
    )
    for section, title, lead, kicker, links in [
        (
            "spec",
            "DSE Sound Specification",
            "How to reproduce and test DSE Spatial and DSE Studio from the first stereo frame through the last reflection.",
            f"Version {SPEC} · {DATE} · Suite {SUITE.name}",
            [
                ("Download PDF", "dse.pdf"),
                ("Run the tests", "../conformance/"),
                ("Source", "source.md"),
            ],
        ),
        (
            "api",
            "C API",
            "Prepare a stereo stream, schedule settings at an exact frame, inspect the active processing and drain the last reflection.",
            f"libdse {VERSION} · ABI 1",
            [
                ("Public header", "dse.h"),
                ("Download source", "../downloads/" + ARCHIVE),
            ],
        ),
        (
            "conformance",
            "Conformance",
            "Compare an implementation with frozen Q2 Pod host renders. Locate the first changed sample, channel or frame count.",
            f"Suite {SUITE.name} · Specification {SPEC}",
            [
                ("Download test suite", f"../downloads/{SUITE.name}.tar.gz"),
                ("Manifest", "manifest.json"),
                ("Specification", "../spec/"),
            ],
        ),
        (
            "benchmarks",
            "Benchmarks",
            "Inspect render times, memory and the playback checks completed on this release.",
            f"libdse {VERSION} · Local results",
            [("Test methods", "#methods"), ("Conformance", "../conformance/")],
        ),
        (
            "notices",
            "Sources and notices",
            "Download the code, read the licences and see how the room measurements were adapted.",
            "DSE",
            [
                ("Source archive", "../downloads/" + ARCHIVE),
                ("GPL v3", "../assets/GPL-3.0.txt"),
            ],
        ),
        (
            "",
            f"DSE {SPEC}",
            "Headphone processing and parametric EQ in portable C.",
            f"libdse {VERSION} · Stable release",
            [
                ("Try DSE", PLAYER),
                ("C API", "api/"),
                ("Specification", "spec/"),
                ("Publications", "publications/"),
            ],
        ),
    ]:
        src = DOCS / section / "source.md"
        if args.partial and not src.exists():
            continue
        page(section, title, lead, kicker, links, article(src), True)


if __name__ == "__main__":
    main()
