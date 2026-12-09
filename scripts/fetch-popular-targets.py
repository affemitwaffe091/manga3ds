#!/usr/bin/env python3
"""Developer-only target matrix; no content retrieval or APK execution."""
import concurrent.futures
import gzip
import json
import pathlib
import subprocess

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "build/keiyoushi/popular"
OUT.mkdir(parents=True, exist_ok=True)
INDEX = OUT / "index.pb"

def fetch(url, path):
    return subprocess.run(
        ["curl", "-fLsS", "--max-time", "35", "--retry", "1",
         "--proto", "=https", "--proto-redir", "=https",
         "--max-filesize", str(8 * 1024 * 1024), url, "-o", str(path)],
        capture_output=True, text=True,
    )

def varint(data, i):
    n = 0
    for shift in range(0, 64, 7):
        if i >= len(data):
            raise ValueError("truncated varint")
        c = data[i]
        i += 1
        n |= (c & 127) << shift
        if c < 128:
            return n, i
    raise ValueError("varint overflow")

def fields(data):
    i = 0
    while i < len(data):
        tag, i = varint(data, i)
        if tag & 7 == 2:
            size, i = varint(data, i)
            if size > len(data) - i:
                raise ValueError("truncated field")
            value = data[i:i+size]
            i += size
        elif tag & 7 == 0:
            value, i = varint(data, i)
        else:
            raise ValueError("unsupported protobuf field")
        yield tag >> 3, value

def main():
    result = fetch("https://raw.githubusercontent.com/keiyoushi/extensions/repo/index.pb", INDEX)
    if result.returncode:
        raise SystemExit(result.stderr)
    with gzip.open(INDEX, "rb") as file:
        data = file.read(2*1024*1024+1)
    if len(data) > 2*1024*1024:
        raise SystemExit("index size limit")
    registry = {}
    for key, value in fields(data):
        if key != 101:
            continue
        for tag, entry in fields(value):
            if tag != 1:
                continue
            row = dict(fields(entry))
            package = row[2].decode()
            registry[package] = row
    targets = []
    for line in (ROOT / "scripts/popular-targets.tsv").read_text().splitlines():
        slug, lang, name, homepage = line.split("\t")
        package = f"eu.kanade.tachiyomi.extension.{lang}.{slug}"
        row = registry.get(package)
        target = dict(slug=slug, package=package, name=name, homepage=homepage)
        if row:
            target.update(version=row[5], warning=row[7], apk=dict(fields(row[3]))[1].decode())
        targets.append(target)

    def download(target):
        url = target.get("apk", "")
        if not url.startswith("https://github.com/keiyoushi/extensions/releases/download/"):
            return dict(target, download="missing/untrusted")
        path = OUT / (target["slug"] + ".apk")
        temp = path.with_suffix(".tmp")
        r = fetch(url, temp)
        if r.returncode:
            temp.unlink(missing_ok=True)
            return dict(target, download="failed", error=r.stderr[-200:])
        temp.replace(path)
        # Site reachability only; 403/429 are reported, not bypassed.
        r = subprocess.run(["curl", "-LsS", "--max-time", "15",
            "--proto", "=https", "--proto-redir", "=https",
            "-o", "/dev/null", "-w", "%{http_code}", target["homepage"]],
            capture_output=True, text=True)
        return dict(target, download="ok", homepage_status=r.stdout or "unknown")

    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        rows = list(pool.map(download, targets))
    (OUT / "matrix.json").write_text(json.dumps(rows, indent=2)+"\n")
    for row in rows:
        print(row["slug"], row["download"], row.get("homepage_status", ""), flush=True)

if __name__ == "__main__":
    main()
