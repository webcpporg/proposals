# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Run WebCPP's native B2 registrations, then check both XML verdicts."""

import csv
import os
from pathlib import Path
import subprocess
import sys

root = Path.cwd()
web = root / "webcpp"
ref = root / "reference"
boost = root / "boost"
compiler = "clang++"
major = subprocess.check_output([compiler, "-dumpversion"], text=True).strip().split(".")[0]
if not major.isdecimal():
    raise SystemExit("Cannot determine Clang version")
system = {"darwin": "darwin", "linux": "linux"}[sys.platform]
lane = f"clang-{system}-{major}"
results = Path(sys.argv[1]).resolve()
b2 = boost / "tools/build/b2"
jobs = min(4, os.cpu_count() or 2)
(web / "libs/bencode").symlink_to(ref / "source", target_is_directory=True)
(web / "user-config.jam").write_text(
    f'using clang : {major} : clang++ ;\n'
    f'using boost : 1.93 : <include>"{boost}" <library>"{boost}/stage/lib" ;\n')
xml = results / "native.xml"
print(f"Building {lane}, exceptions on and off, {jobs} parallel jobs", flush=True)
with (results / "build.log").open("w") as log:
    build = subprocess.run([
        str(b2), "--ignore-site-config", "--user-config=./user-config.jam",
        f"-sBOOST_SOURCE={boost}", f"toolset=clang-{major}", "-a", f"-j{jobs}",
        "--dump-tests", f"--out-xml={xml}", "exception-handling=on,off",
        "libs/bencode/test", "libs/bencode/example"
    ], cwd=web, stdout=log, stderr=subprocess.STDOUT)
if not xml.exists():
    raise SystemExit("B2 produced no XML. See build.log")
report = subprocess.run([sys.executable, "-B", "tools/report/report.py",
                         "--lane", f"{lane}={xml}", "--out", str(results / "report")], cwd=web)
matrix = results / "matrix.csv"
with matrix.open("w") as stream:
    verdict = subprocess.run([sys.executable, "-B", str(ref / "matrix.py"), str(web),
                              "--lane", "native", str(xml)], cwd=web, stdout=stream)
with matrix.open() as stream:
    native = {r["exceptions"]: (r["verdict"], int(r["passed"]), int(r["applicable"]))
              for r in csv.DictReader(stream) if r["target"] == "native"}
for mode, (status, passed, applicable) in native.items():
    print(f"{lane} exceptions {mode} {passed}/{applicable} {status}")
if (build.returncode or report.returncode or verdict.returncode or
        native != {"on": ("pass", 59, 59), "off": ("pass", 60, 60)}):
    raise SystemExit("Incomplete or failed configuration. Check build.log and report/bencode.html.")
print("All 119 registrations passed for " + lane)
