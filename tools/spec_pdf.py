#!/usr/bin/env python3
"""Print the single HTML source with Chromium. Requires chromium and chromedriver."""

import base64
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import time
import tempfile
from urllib.request import Request, urlopen

DOCS = Path(__file__).resolve().parents[1] / "docs"
OUT = DOCS / "spec/dse.pdf"


def main():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        port = s.getsockname()[1]
    url = f"http://127.0.0.1:{port}"

    def call(path, data=None):
        request = Request(
            url + path,
            data=json.dumps(data).encode() if data else None,
            headers={"Content-Type": "application/json"},
        )
        with urlopen(request, timeout=30) as response:
            return json.load(response)["value"]

    proc = subprocess.Popen(
        ["chromedriver", f"--port={port}"], stdout=subprocess.DEVNULL
    )
    try:
        for _ in range(100):
            try:
                call("/status")
                break
            except OSError:
                time.sleep(0.05)
        options = {
            "args": [
                "--headless",
                "--disable-background-networking",
                "--no-first-run",
                "--disable-sync",
                "--disable-component-update",
            ]
        }
        if os.environ.get("CHROMIUM") or shutil.which("chromium"):
            options["binary"] = os.environ.get("CHROMIUM", shutil.which("chromium"))
        session = call(
            "/session",
            {
                "capabilities": {
                    "alwaysMatch": {
                        "browserName": "chrome",
                        "goog:chromeOptions": options,
                    }
                }
            },
        )["sessionId"]
        path = "/session/" + session
        call(path + "/url", {"url": (DOCS / "spec/index.html").as_uri()})
        loaded = call(
            path + "/execute/sync",
            {
                "script": """
        const base=document.querySelector('link[rel=canonical]').href;
        for (const a of document.links) {
          const href=a.getAttribute('href');
          if(!href.startsWith('#')) a.href=new URL(href,base).href;
        }
        return Array.from(document.images).every(i => i.complete && i.naturalWidth);
        """,
                "args": [],
            },
        )
        if not loaded:
            raise RuntimeError("Missing image")
        pdf = call(
            path + "/goog/cdp/execute",
            dict(
                cmd="Page.printToPDF",
                params=dict(
                    printBackground=True,
                    preferCSSPageSize=True,
                    generateTaggedPDF=True,
                    generateDocumentOutline=True,
                    displayHeaderFooter=False,
                ),
            ),
        )
        OUT.write_bytes(base64.b64decode(pdf["data"]))
        with urlopen(Request(url + path, method="DELETE"), timeout=10):
            pass
    finally:
        proc.terminate()
        proc.wait()
    # Chromium can duplicate title text when a heading follows a forced page break.
    # Replace only the affected PDF outline objects, preserving links and tagging.
    raw = json.loads(
        subprocess.check_output(["qpdf", "--json", "--json-key=qpdf", str(OUT)])
    )
    items = raw["qpdf"][1]
    edits = {}
    for key, obj in items.items():
        if not isinstance(obj.get("value"), dict):
            continue
        title = obj.get("value", {}).get("/Title", "")
        half = len(title[2:]) // 2
        if (
            title.startswith("u:")
            and half > 4
            and title[2 : 2 + half] == title[2 + half :]
        ):
            obj["value"]["/Title"] = title[: 2 + half]
            edits[key] = obj
    if edits:
        raw["qpdf"][1] = edits
        with tempfile.TemporaryDirectory() as folder:
            patch = Path(folder) / "outline.json"
            patch.write_text(json.dumps(raw))
            subprocess.run(
                [
                    "qpdf",
                    str(OUT),
                    "--update-from-json=" + str(patch),
                    "--replace-input",
                ],
                check=True,
            )
    subprocess.run(
        [
            "pdftoppm",
            "-png",
            "-singlefile",
            "-scale-to",
            "510",
            str(OUT),
            str(DOCS / "publications/spec-cover"),
        ],
        check=True,
    )
    subprocess.run(["qpdf", "--check", str(OUT)], check=True)
    for alias in ("dse-0.1.pdf", "dse-1.0.pdf"):
        shutil.copyfile(OUT, OUT.with_name(alias))


if __name__ == "__main__":
    main()
