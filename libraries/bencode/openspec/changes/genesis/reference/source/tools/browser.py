#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Run Emscripten B2 tests and examples in Chrome or Chromium, and Firefox."""

import argparse
import hashlib
import json
import re
import shlex
import subprocess
import xml.etree.ElementTree as ET
from dataclasses import dataclass
from importlib import import_module
from importlib.metadata import version
from pathlib import Path
from typing import Optional

# Playwright is installed only where browsers run, so it is imported by name, as the
# superproject's optional plotting modules are.
_sync_api = import_module("playwright.sync_api")
Error = _sync_api.Error
sync_playwright = _sync_api.sync_playwright

SOURCE = Path(__file__).resolve().parents[1]
MODES = ("on", "off")
ORIGIN = "http://127.0.0.1/"
PAGE = """<!doctype html><meta charset="utf-8"><title>Bencode integration</title>
<script>
window.testReport = {stdout: [], stderr: [], exit: null, error: null, finished: false};
const report = window.testReport;
const fail = reason => { report.error = String(reason); };
window.addEventListener("error", event => fail(event.message));
window.addEventListener("unhandledrejection", event => fail(event.reason));
const fixtureBytes = @INPUT@;
let fixtureIndex = 0;
var Module = {
    stdin: () => fixtureBytes[fixtureIndex++] ?? null,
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
<script src="@SCRIPT@"></script>"""


@dataclass(frozen=True)
class Program:
    group: str
    name: str
    mode: str
    script: Path
    objects: tuple[Path, ...]

    @property
    def key(self):
        return f"{self.group}/{self.name}"


def integration(root):
    """Keep the original two-build invocation available without an XML report."""
    seen = set()
    for js in sorted(root.rglob("all.js")):
        relative = js.relative_to(root)
        mode = "off" if "exception-handling-off" in relative.parts else "on"
        if mode in seen:
            raise ValueError(f"More than one all.js for exception handling {mode}")
        seen.add(mode)
        objects = [js.with_suffix(".o")]
        if mode == "off":
            objects.append(root.parents[3] / relative.parent / "throw_exception.o")
        yield Program("test", "all", mode, js, tuple(objects))
    if seen != set(MODES):
        raise ValueError(f"Missing Emscripten variant under {root}")


def required(text: Optional[str], what: str) -> str:
    """The text of an element B2's XML report always writes."""
    if text is None:
        raise ValueError(f"B2's XML report has a target without its {what}")
    return text


def suite(xml, root):
    """Follow the actual link dependencies, including fuzz.cpp and the throw hook."""
    tests = (SOURCE / "test/Jamfile").read_text()
    examples = (SOURCE / "example/Jamfile").read_text()
    names = {
        "test": set(re.findall(r"^webcpp\.run (\w+) :", tests, re.M))
                - set(re.findall(r"^webcpp\.run (\w+) : .* : : native ;", tests, re.M)),
        "example": set(re.findall(r"^webcpp\.example (\w+)\.cpp", examples, re.M)),
    }
    if "all" not in names["test"] or not names["example"]:
        raise ValueError("Incomplete Bencode test or example registrations")
    targets = {}
    for target in ET.parse(xml).findall("targets/target"):
        name = required(target.findtext("name"), "name")
        if not name.endswith((".js", ".o")):
            continue
        folder = Path(required(target.findtext("path"), "path"))
        if not any(part.startswith("emscripten-") for part in folder.parts):
            continue
        mode = "off" if "exception-handling-off" in folder.parts else "on"
        if (mode, name) in targets:
            raise ValueError(f"Multiple configurations for {mode} {name}")
        path = root.parents[4] / folder / name.split("//")[-1]
        dependencies = target.findall("dependencies/dependency")
        edges = [edge for edge in (required(d.text, "dependency") for d in dependencies)
                 if edge.endswith(".o")]
        targets[mode, name] = path, edges
    for mode in MODES:
        for group, stems in names.items():
            for name in sorted(stems):
                script, edges = targets[mode, f"libs/bencode/{group}//{name}.js"]
                objects = tuple(targets[mode, edge][0] for edge in edges)
                if not objects or not script.is_relative_to(root.parents[1] / group):
                    raise ValueError(f"Invalid Emscripten target for {mode} {script}")
                yield Program(group, name, mode, script, objects)


def artifacts(js):
    files = {f.name: f.read_bytes() for f in (js, js.with_suffix(".wasm"))}
    if not files[js.name] or not files[js.with_suffix(".wasm").name].startswith(b"\x00asm"):
        raise ValueError(f"Missing JavaScript or invalid WebAssembly pair at {js}")
    return files


def digests(payload):
    return {name: hashlib.sha256(blob).hexdigest() for name, blob in payload.items()}


def web_build(program, args):
    """Relink original objects for browsers when B2 used Node-only NODERAWFS."""
    root = args.all_test.parents[1] if args.suite else args.all_test
    script = str(program.script.relative_to(root))
    payload = artifacts(program.script)
    if not args.emxx:
        return script, payload, None
    output = args.web_dir / program.mode
    if args.suite:
        output /= program.group
    output /= program.script.name
    output.parent.mkdir(parents=True, exist_ok=True)
    flags = ["-fwasm-exceptions" if program.mode == "on" else "-fno-exceptions",
             "-O0", "-g0", "-m32", "-sENVIRONMENT=web", "-sEXIT_RUNTIME=1"]
    inputs = {
        "script": script,
        "b2_sha256": digests(payload),
        "objects_sha256": digests({obj.name: obj.read_bytes() for obj in program.objects}),
        "link_flags": flags,
    }
    command = [str(args.emxx), *flags, *map(str, program.objects), "-o", str(output)]
    print(shlex.join(command), flush=True)
    subprocess.run(command, check=True)
    return str(output.relative_to(args.web_dir)), artifacts(output), inputs


def run(browser, program, payload, timeout):
    """Serve unmodified artifacts from memory. No network server is needed."""
    fetched = set()
    errors = []
    fixture = (SOURCE / program.key).with_suffix(".input")
    data = fixture.read_bytes() if fixture.is_file() else b""
    html = PAGE.replace("@SCRIPT@", program.script.name).replace("@INPUT@", json.dumps(list(data)))

    def respond(route):
        url = route.request.url
        if url == ORIGIN:
            route.fulfill(content_type="text/html", body=html)
        elif url.removeprefix(ORIGIN) in payload:
            name = url.rsplit("/", 1)[-1]
            fetched.add(name)
            mime = "text/javascript" if name.endswith(".js") else "application/wasm"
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
    if data:
        report["stdin_sha256"] = hashlib.sha256(data).hexdigest()
    if program.group == "example":
        expected = (SOURCE / program.key).with_suffix(".expected").read_text()
        actual = "".join(line + "\n" for line in report["stdout"])
        if actual != expected or report["stderr"]:
            report["error"] = report["error"] or "Example transcript mismatch"
    elif program.name in {"fuzz_smoke", "fuzz_forward_smoke"}:
        # The deterministic fuzz replays print nothing when every input passes.
        if report["stdout"] or report["stderr"]:
            report["error"] = report["error"] or "Unexpected fuzz smoke output"
    elif report["stderr"] != ["No errors detected."]:
        report["error"] = report["error"] or "Missing Boost.Test success output"
    elif program.key == "test/borrowing":
        # The memory probe prints its measurements before Boost.Test reports
        # success. Require the same measurements as B2 captured under Node.
        expected = program.script.with_suffix(".output").read_text().splitlines()
        actual = report["stdout"] + report["stderr"] + ["", "EXIT STATUS: 0"]
        if len(report["stdout"]) != 1 or actual != expected:
            report["error"] = report["error"] or "Borrowing metrics differ from B2"
    elif report["stdout"]:
        report["error"] = report["error"] or "Unexpected test output"
    report["passed"] = report["finished"] and report["exit"] == 0 and report["error"] is None
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("all_test", type=Path, help="b2 bin/libs/bencode/test/all.test directory")
    parser.add_argument("--suite", type=Path, help="B2 XML for all runtime tests and examples")
    parser.add_argument("--chromium", type=Path, help="Local Chrome or Chromium executable")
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
    report = {"test": "suite" if args.suite else "all", "playwright": version("playwright"),
              "executables": {}, "runs": []}
    programs = []
    inputs = {}
    try:
        selected = suite(args.suite, args.all_test) if args.suite else integration(args.all_test)
        for program in list(selected):
            script, payload, sources = web_build(program, args)
            if sources:
                group = inputs.setdefault(program.key, {}) if args.suite else inputs
                group[program.mode] = sources
            programs.append((program, script, payload))
    except (OSError, ValueError, KeyError, ET.ParseError) as exc:
        parser.error(str(exc))
    report["programs_per_mode"] = {
        group: sum(p.group == group and p.mode == "on" for p, _, _ in programs)
        for group in ("test", "example")
    }
    if args.emxx:
        report["b2_inputs"] = inputs
        report["emxx"] = subprocess.check_output(
            [str(args.emxx), "--version"], text=True).splitlines()[0]
    with sync_playwright() as pw:
        for engine in ("chromium", "firefox"):
            executable = getattr(args, engine)
            if executable:
                report["executables"][engine] = subprocess.check_output(
                    [str(executable), "--version"], text=True).strip()
            try:
                browser = getattr(pw, engine).launch(executable_path=executable, headless=True)
            except Error as exc:
                report["runs"].append({"browser": engine, "passed": False, "error": str(exc)})
                continue
            try:
                for program, script, payload in programs:
                    row = {"browser": engine, "version": browser.version,
                           "program": program.key, "exceptions": program.mode,
                           "script": script, "sha256": digests(payload),
                           "bytes": {name: len(data) for name, data in payload.items()}}
                    try:
                        row.update(run(browser, program, payload, args.timeout_ms))
                    except Error as exc:
                        row.update(passed=False, error=str(exc))
                    report["runs"].append(row)
                    print(json.dumps(row), flush=True)
            finally:
                browser.close()
    report["passed"] = (len(report["runs"]) == 2 * len(programs)
                        and all(r["passed"] for r in report["runs"]))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if not report["passed"]:
        raise SystemExit(f"Browser verification failed. See {args.output}")


if __name__ == "__main__":
    main()
