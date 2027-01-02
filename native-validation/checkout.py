#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Create a new detached review checkout in a NEW directory, never push or change pins."""
from pathlib import Path
import csv
import re
import shutil
import subprocess
import sys

if len(sys.argv) != 2:
    raise SystemExit("Usage: python checkout.py NEW_SHORT_DIRECTORY")
root = Path(sys.argv[1]).resolve()
with Path(__file__).with_name("commits.csv").open(encoding="utf-8") as f:
    rows = list(csv.DictReader(f))
refs = {(r["repo"], r["branch"]): r["sha"] for r in rows}
expected = set('webcpp hash asio beast codecs crypto data_formats document idna pratt trystero webrtc wire xactor xstate proposals'.split())
if set(refs) != {(name, "clang-tidy-24") for name in expected} | {("proposals", "intrusive-genesis")}:
    raise SystemExit("Unexpected repository manifest")
if len(refs) != len(rows) or not all(re.fullmatch('[a-f0-9]{40}', sha) for sha in refs.values()):
    raise SystemExit("Invalid or duplicate revision")
root.mkdir(exist_ok=False)

def git(where, *args):
    return subprocess.run(["git", "-c", "core.autocrlf=false", "-c", "core.longpaths=true", *args],
                          cwd=where, check=True, text=True, stdout=subprocess.PIPE).stdout.strip()

def checkout(dest, repo, branch="clang-tidy-24", clone=True):
    sha = refs[repo, branch]
    url = f"https://github.com/webcpporg/{repo}.git"
    if clone:
        git(root, "clone", "--no-checkout", "--branch", branch, "-c", "core.autocrlf=false",
            "-c", "core.longpaths=true", url, str(dest))
    else:
        if Path(git(dest, "rev-parse", "--show-toplevel")).resolve() != dest.resolve():
            raise SystemExit(f"Not a submodule checkout: {dest}")
        if git(dest, "status", "--porcelain"):
            raise SystemExit(f"Unexpected modified submodule: {dest}")
        git(dest, "fetch", "--no-tags", url, "refs/heads/" + branch)
    git(dest, "checkout", "--detach", sha)
    if git(dest, "rev-parse", "HEAD") != sha:
        raise SystemExit(f"Wrong revision of {repo}")
    print(repo, branch, sha, flush=True)

w = root / "w"
checkout(w, "webcpp")
checkout(root / "p", "proposals", "intrusive-genesis")
checkout(root / "o", "proposals")
# The site uses SSH. Only the library and third-party trees enter these builds.
git(w, "submodule", "update", "--init", "--depth=1", "--", "libs/", "third_party/")
# Follow the transport-sources step in the pinned library workflow.
git(w / "third_party/libs/libdatachannel", "submodule", "update", "--init", "--",
    "deps/libjuice", "deps/libsrtp", "deps/plog", "deps/usrsctp")
for repo in sorted(expected - {"proposals", "webcpp"}):
    checkout(w / "libs" / repo, repo, clone=False)
ref = root / "p/libraries/intrusive/openspec/changes/genesis/reference"
shutil.copytree(ref / "source", w / "libs/intrusive")
print("Review workspace:", w)
print("Local submodule differences and the Intrusive copy are expected. Do not stage them.")
