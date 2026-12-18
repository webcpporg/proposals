# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Relink the Emscripten b2 test objects for the web and check them in Chromium."""

import argparse
import csv
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

from playwright.sync_api import sync_playwright


ORIGIN = "http://127.0.0.1/"
HTML = """<!doctype html><meta charset="utf-8">
<script>
const log = {out: [], err: [], exit: null, failure: null};
var Module = {
    print: line => log.out.push(line),
    printErr: line => log.err.push(line),
    onExit: status => log.exit = status,
    onAbort: reason => log.failure = String(reason)
};
window.onerror = message => log.failure = String(message);
window.onunhandledrejection = event => log.failure = String(event.reason);
</script>
<script src="run.js"></script>"""


def programs(xml):
    """Follow the object edges of the b2 targets in each exception mode."""
    root = ET.parse(xml).getroot()
    tests = {t.get("name").split("/")[1] for t in root.findall("test")
             if t.get("type") == "RUN" and t.get("name").startswith("bencode/")}
    tests.remove("unit_allocation")  # Declared native-only in the Jamfile.
    examples = {p.stem for p in Path("libs/bencode/example").glob("*.expected")}
    targets = {}
    for target in root.findall("targets/target"):
        name = target.findtext("name")
        path = Path(target.findtext("path"))
        if not name.endswith((".js", ".o")) or "debug" not in path.parts:
            continue
        mode = "off" if "exception-handling-off" in path.parts else "on"
        key = (mode, name)
        if key in targets:
            raise ValueError(f"Duplicate target {key}. Use only one Emscripten debug lane.")
        targets[key] = (path, [d.text for d in target.findall("dependencies/dependency")])
    for mode in ("on", "off"):
        for group, names in (("test", tests), ("example", examples)):
            for name in sorted(names):
                _, dependencies = targets[mode, f"libs/bencode/{group}//{name}.js"]
                objects = [targets[mode, dep][0] / dep.split("//")[1] for dep in dependencies
                           if dep.endswith(".o")]
                if not objects or any(not obj.is_file() for obj in objects):
                    raise ValueError(f"Missing objects for {mode} {name}")
                expected = None
                if group == "example":
                    expected = Path(f"libs/bencode/example/{name}.expected").read_text()
                yield mode, name, objects, expected


def run(browser, folder, expected):
    # Intercept every request. The nominal loopback origin needs no server.
    def serve(route):
        url = route.request.url
        if url == ORIGIN:
            route.fulfill(content_type="text/html", body=HTML)
        elif url == ORIGIN + "run.js":
            route.fulfill(content_type="text/javascript", path=folder / "run.js")
        elif url == ORIGIN + "run.wasm":
            route.fulfill(content_type="application/wasm", path=folder / "run.wasm")
        else:
            route.abort()

    page = browser.new_page()
    try:
        page.route("**/*", serve)
        page.goto(ORIGIN)
        page.wait_for_function("log.exit !== null || log.failure !== null", timeout=120000)
        log = page.evaluate("log")
    finally:
        page.close()
    if log["failure"] is not None or log["exit"] != 0:
        raise RuntimeError(f"{folder}: {log}")
    if expected is not None:
        actual = "".join(line + "\n" for line in log["out"])
        if actual != expected:
            raise RuntimeError(f"{folder}: expected {expected!r}, got {actual!r}")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("xml", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--chromium", help="Chromium executable, defaults to Playwright's")
    args = cli.parse_args()
    jobs = list(programs(args.xml))
    if not jobs:
        cli.error("The XML has no executable programs.")
    args.out.mkdir(parents=True, exist_ok=False)
    with sync_playwright() as pw, (args.out / "browser.csv").open("w", newline="") as stream:
        browser = pw.chromium.launch(executable_path=args.chromium, headless=True)
        rows = csv.writer(stream, lineterminator="\n")
        rows.writerow(["chromium", "exceptions", "program", "exit", "stdout"])
        for mode, name, objects, expected in jobs:
            folder = args.out / mode / name
            folder.mkdir(parents=True)
            flags = ["-fwasm-exceptions"] if mode == "on" else ["-fno-exceptions"]
            if name == "unit_views":
                flags.append("-sALLOW_MEMORY_GROWTH=1")
            subprocess.run(["em++", "-O0", "-g0", "-m32", *flags, "-sENVIRONMENT=web",
                            "-sEXIT_RUNTIME=1", *objects, "-o", folder / "run.js"], check=True)
            run(browser, folder, expected)
            rows.writerow([browser.version, mode, name, 0, "match" if expected is not None else ""])
            stream.flush()
            print(f"{mode} {name} passed", flush=True)
        browser.close()
    print(f"{len(jobs)} browser runs passed")


if __name__ == "__main__":
    main()
