#!/usr/bin/env python3
"""Reproducible source and standalone conformance archives."""
from pathlib import Path
import gzip, hashlib, tarfile, re

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/"docs/downloads"
OUT.mkdir(exist_ok=True)
version=re.search(r'#define DSE_VERSION "([^"]+)"',(ROOT/"include/dse.h").read_text())[1]

def pack(name, names):
    paths=[]
    for part in names:
        entry=ROOT/part
        paths.extend(entry.rglob("*") if entry.is_dir() else [entry])
    dest=OUT/(name+".tar.gz")
    with dest.open("wb") as fd, gzip.GzipFile(fileobj=fd,filename="",mode="wb",mtime=0) as gz, tarfile.open(fileobj=gz,mode="w|") as tar:
        for path in sorted(paths):
            if path.is_dir() or "__pycache__" in path.parts or path.name.endswith(".pyc"):
                continue
            info=tar.gettarinfo(str(path),name+"/"+path.relative_to(ROOT).as_posix())
            info.uid=info.gid=info.mtime=0
            info.uname=info.gname=""
            info.mode=0o644
            with path.open("rb") as data:
                tar.addfile(info,data)
    return hashlib.sha256(dest.read_bytes()).hexdigest()+"  "+dest.name+"\n"

full=pack("libdse-"+version,["src","include","wasm","assets","examples","conformance","tests","tools","Makefile","README.md","LICENSE","docs/spec/source.md","docs/api/source.md","docs/conformance/source.md"])
suite=pack("host-1",["conformance","assets/rooms","LICENSE","docs/conformance/source.md"])
(OUT/"SHA256SUMS").write_text(full+suite)
