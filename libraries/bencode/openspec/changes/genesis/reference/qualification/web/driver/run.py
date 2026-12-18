#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Collect browser-local Bencode operations on shared canonical inputs."""

import argparse
import csv
import hashlib
import json
import platform
import random
import subprocess
from importlib.metadata import version
from pathlib import Path
from urllib.parse import urlparse

from playwright.sync_api import sync_playwright

HERE = Path(__file__).resolve().parent
PEER = "87b77c039e98200e0e7625ddc5bdc55b44c7f2c1"
SEEDS = (193, 311, 572)
ORIGIN = "http://127.0.0.1/"
PAGE = b"""<!doctype html><meta charset="utf-8"><title>Bencode comparison</title>
<script src="/bencode.js"></script>
<script src="/bridge.js"></script>
<script src="/timing.js"></script>"""


def digest(data):
    return hashlib.sha256(data).hexdigest()


def fixtures(repo):
    commit = subprocess.check_output(["git", "-C", repo, "rev-parse", "HEAD"], text=True)
    if commit.strip() != PEER:
        raise ValueError(f"Expected libtorrent {PEER}")

    def row(index, payload):
        return b"d2:idi%de7:payload%d:" % (index, len(payload)) + payload + b"e"

    # These are the three native benchmark inputs, generated independently.
    yield "small", row(42, b"A\x00\xff"), b""
    yield "binary", row(2147483648, (bytes(range(256)) * 1024)[:-4]), b""
    rows = [row(i, b"record-payload-%d" % i) for i in range(1024)]
    yield "records", b"l" + b"".join(rows) + b"e", b""
    node = bytes(range(20))
    yield "ping", b"d1:ad2:id20:" + node + b"e1:q4:ping1:t2:aa1:y1:qe", node
    for label, field in (("large", b"large"), ("v2_hybrid", b"bittorrent-v1-v2-hybrid-test"),
                         ("v2_multiple_files", b"test")):
        path = f"test/test_torrents/{label}.torrent"
        data = subprocess.check_output(["git", "-C", repo, "show", f"{PEER}:{path}"])
        yield label, data, field


def resources(build, cases):
    payload = {"/": ("text/html", PAGE)}
    for name in ("bridge.wasm", "bridge.js", "bencode.js", "timing.js"):
        kind = "application/wasm" if name.endswith(".wasm") else "text/javascript"
        payload["/" + name] = kind, ((HERE if name == "timing.js" else build) / name).read_bytes()
    for label, (wire, _) in cases.items():
        payload[f"/{label}.bin"] = "application/octet-stream", wire

    def handle(route):
        url = route.request.url
        path = urlparse(url).path
        if not url.startswith(ORIGIN) or path not in payload:
            return route.abort()
        content_type, body = payload[path]
        route.fulfill(status=200, body=body, content_type=content_type, headers={
            "Cross-Origin-Opener-Policy": "same-origin",
            "Cross-Origin-Embedder-Policy": "require-corp",
            "Cache-Control": "no-store",
        })

    manifest = {key[1:]: {"bytes": len(data), "sha256": digest(data)}
                for key, (_, data) in payload.items() if key != "/"}
    return handle, manifest


def measure(engine, name, path, seed, handle, cases, jobs, check_only):
    # Fresh process per seed. Navigation and fixture transfers precede every timer.
    browser = engine.launch(headless=True, executable_path=str(path))
    try:
        page = browser.new_page()
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.route("**/*", handle)
        page.goto(ORIGIN)
        info = page.evaluate("() => startStudy()")
        info.update(version=browser.version, agent=page.evaluate("navigator.userAgent"))
        if not info["isolated"] or info["heapBytes"] != 16 * 1024 * 1024:
            raise ValueError(info)
        rows = []
        for idx, (label, operation) in enumerate(jobs):
            wire, field = cases[label]
            result = page.evaluate("spec => measure(spec)", {
                "label": label, "operation": operation, "expected": list(field),
                "seed": seed + 1999 * idx, "checkOnly": check_only,
            })
            if len(result) != (0 if check_only else 45) or errors:
                raise ValueError((label, operation, errors))
            rows.extend((name, browser.version, label, len(wire), operation, seed, *r)
                        for r in result)
        print(name, browser.version, seed, len(jobs), "jobs,", len(rows), "samples", flush=True)
        return info, rows
    finally:
        browser.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for opt in ("build", "libtorrent", "chrome", "firefox", "out"):
        parser.add_argument("--" + opt, type=Path, required=True)
    parser.add_argument("--check", action="store_true", help="Verify results without timing")
    args = parser.parse_args()
    args.out.mkdir(exist_ok=False, parents=True)
    cases = {key: (data, field) for key, data, field in fixtures(args.libtorrent)}
    jobs = [(label, op) for label, (_, field) in cases.items()
            for op in (("extract",) if field else ("decode", "encode", "roundtrip"))]
    handle, manifest = resources(args.build, cases)
    meta = {
        "compiler": (args.build / "compiler.txt").read_text().splitlines()[0],
        "playwright": version("playwright"), "os": platform.system(),
        "kernel": platform.release(), "machine": platform.machine(),
        "artifacts": manifest, "libtorrent": PEER, "browsers": {},
    }
    if Path("/proc/cpuinfo").is_file():
        lines = Path("/proc/cpuinfo").read_text().splitlines()
        meta["cpu"] = next(line.split(":", 1)[1].strip() for line in lines
                           if line.startswith("model name"))
    with sync_playwright() as pw, (args.out / "web-samples.csv").open("w") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(("browser", "version", "input", "bytes", "operation", "seed", "block",
                         "rank", "implementation", "loops", "elapsed_ms"))
        engines = [("chrome", pw.chromium, args.chrome), ("firefox", pw.firefox, args.firefox)]
        for seed in (SEEDS[:1] if args.check else SEEDS):
            order = jobs.copy()
            random.Random(seed).shuffle(order)
            for name, engine, path in engines:
                info, rows = measure(engine, name, path, seed, handle, cases, order, args.check)
                if info != meta["browsers"].setdefault(name, info):
                    raise ValueError(f"Browser changed between runs: {name}")
                writer.writerows(rows)
                stream.flush()
            engines.reverse()
    (args.out / "environment.json").write_text(json.dumps(meta, indent=2) + "\n")


if __name__ == "__main__":
    main()
