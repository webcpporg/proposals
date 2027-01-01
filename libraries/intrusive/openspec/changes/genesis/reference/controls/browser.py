# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Replay local Emscripten outputs in headless Chromium, without a live server."""
import argparse
import csv
import hashlib
from pathlib import Path
import sys

from playwright.sync_api import sync_playwright

REF = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REF))
import verify


SITE = "https://intrusive.invalid/"
PAGE = """<!doctype html><meta charset="utf-8"><link rel="icon" href="data:,">
<script>
globalThis.webcppTest = {out: [], err: [], code: null, done: false};
addEventListener('error', event => {
    webcppTest.err.push(event.message);
    webcppTest.done = true;
});
addEventListener('unhandledrejection', event => {
    webcppTest.err.push(String(event.reason));
    webcppTest.done = true;
});
var Module = {
    print: text => webcppTest.out.push(text),
    printErr: text => webcppTest.err.push(text),
    onAbort: reason => { webcppTest.err.push(String(reason)); webcppTest.done = true; },
    postRun: [() => { webcppTest.code = EXITSTATUS; webcppTest.done = true; }]
};
</script>
<script src="program.js"></script>
"""


def check(condition, info):
    if not condition:
        raise RuntimeError(info)


def execute(browser, source, expected):
    page = browser.new_page(service_workers="block")
    failures = []
    page.on("pageerror", lambda exc: failures.append(str(exc)))
    files = {
        SITE: ("text/html", PAGE.encode()),
        SITE+"program.js": ("application/javascript", source.read_bytes()),
        SITE+source.with_suffix(".wasm").name: ("application/wasm", source.with_suffix(".wasm").read_bytes()),
    }

    def serve(route):
        if route.request.url not in files:
            failures.append(route.request.url)
            return route.abort()
        media, body = files[route.request.url]
        route.fulfill(body=body, content_type=media)

    page.route("**/*", serve)
    try:
        page.goto(SITE)
        try:
            page.wait_for_function("webcppTest.done", timeout=30000)
        except Exception as problem:
            raise RuntimeError((source.name, failures, page.evaluate("webcppTest"))) from problem
        actual = page.evaluate("webcppTest")
        check(not failures and actual["code"] == 0, (source.name, failures, actual))
        if expected:
            golden_file, = (REF / "source/example").glob("intrusive/examples/*/" + source.stem + ".expected")
            golden = golden_file.read_text()
            check(actual["out"] == golden.splitlines(), (source.name, actual["out"]))
        return hashlib.sha256(source.with_suffix(".wasm").read_bytes()).hexdigest()
    finally:
        page.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("chromium", type=Path)
    parser.add_argument("--lanes", type=Path, default=REF / "evidence/lanes.csv")
    args = parser.parse_args()
    with args.lanes.open() as stream:
        rows = [row for row in csv.DictReader(stream)
                if row["target"] == "emscripten" and row["kind"] in ("run", "example")]
    wanted = {r["name"]: r["kind"] for r in rows if r["result"] == "pass"}
    check(len(wanted) == len(rows) and wanted == verify.executables(),
          "Incomplete, duplicated or failed Node program")
    scripts = sorted(args.build.rglob("*.js"))

    def identity(script):
        prefix = "example/" if "example" in script.relative_to(args.build).parts else ""
        return prefix + script.stem

    verify.check_executables([identity(script) for script in scripts])
    output = csv.writer(sys.stdout, lineterminator="\n")
    output.writerow(("chromium", "kind", "program", "exit", "wasm_sha256"))
    with sync_playwright() as tools:
        browser = tools.chromium.launch(executable_path=args.chromium, headless=True)
        for src in scripts:
            kind = wanted[identity(src)]
            fingerprint = execute(browser, src, kind == "example")
            output.writerow((browser.version, kind, src.stem, 0, fingerprint))
            sys.stdout.flush()
        browser.close()


if __name__ == "__main__":
    main()
