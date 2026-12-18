#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Run the two b2 Emscripten all.test builds in real Chromium and Firefox."""

import argparse
import hashlib
import json
import shlex
import subprocess
from importlib.metadata import version
from pathlib import Path

from playwright.sync_api import Error, sync_playwright

ORIGIN = "http://127.0.0.1/"
PAGE = """<!doctype html><meta charset="utf-8"><title>Bencode integration</title>
<script>
window.testReport = {stdout: [], stderr: [], exit: null, error: null, finished: false};
const report = window.testReport;
const fail = reason => { report.error = String(reason); };
window.addEventListener("error", event => fail(event.message));
window.addEventListener("unhandledrejection", event => fail(event.reason));
var Module = {
    print: line => report.stdout.push(line),
    printErr: line => report.stderr.push(line),
    onAbort: fail,
    onExit: status => { report.exit = status; },
    postRun: [() => {
        // b2 uses EXIT_RUNTIME=0. Emscripten sets EXITSTATUS from main even
        // when its runtime stays alive and onExit is never called.
        if (typeof EXITSTATUS === "number") report.exit = EXITSTATUS;
        if (!Number.isInteger(report.exit)) fail("Missing Emscripten exit status");
        report.finished = true;
    }]
};
</script>
<script src="all.js"></script>"""


def builds(root):
    """Reject missing or ambiguous builds instead of silently skipping a mode."""
    result = {}
    for js in sorted(root.rglob("all.js")):
        mode = "off" if "exception-handling-off" in js.relative_to(root).parts else "on"
        if mode in result:
            raise ValueError(f"More than one all.js for exception handling {mode}")
        payload = {f.name: f.read_bytes() for f in (js, js.with_suffix(".wasm"))}
        if not payload["all.js"] or not payload["all.wasm"].startswith(b"\x00asm"):
            raise ValueError(f"Missing JavaScript or invalid WebAssembly pair at {js}")
        result[mode] = (str(js.relative_to(root)), payload)
    if set(result) != {"on", "off"}:
        raise ValueError(f"Expected both exception modes under {root}, found {sorted(result)}")
    return result


def digests(payload):
    return {name: hashlib.sha256(blob).hexdigest() for name, blob in payload.items()}


def web_builds(programs, args):
    """Relink original objects for browsers when b2 used Node-only NODERAWFS."""
    inputs = {}
    if not args.emxx:
        return programs, inputs
    web = {}
    for mode, (script, payload) in programs.items():
        relative = Path(script)
        objects = [(args.all_test / relative).with_suffix(".o")]
        if mode == "off":
            # b2 builds the WebCPP throw hook under bin/<same variant>.
            objects.append(args.all_test.parents[3] / relative.parent / "throw_exception.o")
        output = args.web_dir / mode / "all.js"
        output.parent.mkdir(parents=True, exist_ok=True)
        flags = ["-fwasm-exceptions" if mode == "on" else "-fno-exceptions",
                 "-O0", "-g0", "-m32", "-sENVIRONMENT=web", "-sEXIT_RUNTIME=1"]
        inputs[mode] = {
            "script": script,
            "b2_sha256": digests(payload),
            "objects_sha256": digests({obj.name: obj.read_bytes() for obj in objects}),
            "link_flags": flags,
        }
        command = [str(args.emxx), *flags, *map(str, objects), "-o", str(output)]
        print(shlex.join(command), flush=True)
        subprocess.run(command, check=True)
        web[mode] = (str(output.relative_to(args.web_dir)),
                     {f.name: f.read_bytes() for f in (output, output.with_suffix(".wasm"))})
    return web, inputs


def run(browser, payload, timeout):
    """Serve unmodified artifacts from memory. No network server is needed."""
    fetched = set()
    errors = []

    def respond(route):
        url = route.request.url
        if url == ORIGIN:
            route.fulfill(content_type="text/html", body=PAGE)
        elif url in (ORIGIN + "all.js", ORIGIN + "all.wasm"):
            name = url.rsplit("/", 1)[-1]
            fetched.add(name)
            mime = "text/javascript" if name == "all.js" else "application/wasm"
            route.fulfill(content_type=mime, body=payload[name])
        else:
            route.abort()

    page = browser.new_page()
    try:
        page.on("pageerror", lambda exc: errors.append(str(exc)))
        page.route("**/*", respond)
        page.goto(ORIGIN, timeout=timeout)
        page.wait_for_function("testReport.finished || testReport.error !== null", timeout=timeout)
        report = page.evaluate("window.testReport")
    finally:
        page.close()
    if errors:
        report["error"] = "; ".join(errors)
    if fetched != set(payload):
        report["error"] = report["error"] or "The page did not request both artifacts"
    if "No errors detected." not in report["stdout"] + report["stderr"]:
        report["error"] = report["error"] or "Missing Boost.Test success output"
    report["passed"] = report["finished"] and report["exit"] == 0 and report["error"] is None
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("all_test", type=Path, help="b2 bin/libs/bencode/test/all.test directory")
    parser.add_argument("--chromium", type=Path, help="Local Chromium executable")
    parser.add_argument("--firefox", type=Path, help="Local Playwright Firefox executable")
    parser.add_argument("--emxx", type=Path, help="Relink b2 Node objects with this em++")
    parser.add_argument("--web-dir", type=Path, help="Write browser pairs here when relinking")
    parser.add_argument("--output", type=Path, required=True, help="Machine-readable results")
    parser.add_argument("--timeout-ms", type=int, default=120000)
    args = parser.parse_args()
    if args.timeout_ms <= 0:
        parser.error("--timeout-ms must be positive")
    if bool(args.emxx) != bool(args.web_dir):
        parser.error("Supply --emxx and --web-dir together")
    args.all_test = args.all_test.resolve()
    try:
        programs, inputs = web_builds(builds(args.all_test), args)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    report = {"test": "all", "playwright": version("playwright"), "runs": []}
    if args.emxx:
        report["b2_inputs"] = inputs
        report["emxx"] = subprocess.check_output(
            [str(args.emxx), "--version"], text=True).splitlines()[0]
    with sync_playwright() as pw:
        for engine in ("chromium", "firefox"):
            executable = getattr(args, engine)
            try:
                browser = getattr(pw, engine).launch(executable_path=executable, headless=True)
            except Error as exc:
                report["runs"].append({"browser": engine, "passed": False, "error": str(exc)})
                continue
            try:
                for mode in ("on", "off"):
                    script, payload = programs[mode]
                    row = {"browser": engine, "version": browser.version, "exceptions": mode,
                           "script": script, "sha256": digests(payload)}
                    try:
                        row.update(run(browser, payload, args.timeout_ms))
                    except Error as exc:
                        row.update(passed=False, error=str(exc))
                    report["runs"].append(row)
                    print(json.dumps(row), flush=True)
            finally:
                browser.close()
    report["passed"] = len(report["runs"]) == 4 and all(r["passed"] for r in report["runs"])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if not report["passed"]:
        raise SystemExit(f"Browser verification failed. See {args.output}")


if __name__ == "__main__":
    main()
