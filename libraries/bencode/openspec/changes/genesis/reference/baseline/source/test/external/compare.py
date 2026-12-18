# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Compare canonical round trips in the common ASCII domain of four codecs."""

import argparse
import json
import pathlib
import resource
import subprocess


def run(args, batch, work):
    p = subprocess.run(args, cwd=work, input=batch, text=True, timeout=30, check=True,
                       capture_output=True)
    return p.stdout.splitlines()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("observe", type=pathlib.Path)
    parser.add_argument("drivers", type=pathlib.Path)
    opt = parser.parse_args()
    work = opt.drivers.resolve()
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    common = ["i0e", "i42e", "i-42e", "0:", "5:hello", "le", "de", "li1ei2ei3ee",
              "d1:ai1e1:bi2ee", "d4:infod4:name1:xee", "d0:0:e", "d2:aai1e1:bi0ee"]
    for i in range(48):
        v = str(i - 21)
        common.append(f"d1:ali{v}e{len(v)}:{v}e1:bi{i}ee")
    rejected = ["i03e", "i-0e", "03:abc", "4:abc", "i1ei2e", "d1:bi1e1:ai2ee", "d1:ai1e1:ai2ee"]
    wide = ["i9007199254740993e", "i9223372036854775808e"]
    samples = common + rejected + wide
    batch = "\n".join(samples) + "\n"
    native = run([opt.observe.resolve()], batch, work)
    lt = run(["./probe-libtorrent"], batch, work)[1:]
    js = run(["node", "webtorrent.mjs"], batch, work)[:-2]
    if not len(native) == len(lt) == len(js) == len(samples):
        raise SystemExit("Truncated observations")
    exceptions = []
    for s, observed, torrent, javascript in zip(samples, native, lt, js):
        proc = subprocess.run(["./probe-fbdtemme", "dom", s], cwd=work,
                              capture_output=True, timeout=5, text=True)
        dom = proc.stdout.strip() if proc.returncode == 0 else f"exit {proc.returncode}"
        if s in common:
            if (observed != "accept " + s or dom != s or
                not torrent.endswith(" encoded=" + s) or
                not javascript.endswith(" encoded " + s)):
                raise SystemExit(
                    f"Common-domain mismatch: {s}, {observed}, {dom}, {torrent}, {javascript}")
        else:
            if (s in rejected and not observed.startswith("reject ")) or (
                    s in wide and observed != "accept " + s):
                raise SystemExit("Unexpected reference result for " + s)
            exceptions.append(dict(input=s, bencode=observed, libtorrent=torrent,
                                   fbdtemme=dom, webtorrent=javascript))
    print(json.dumps({"equal_in_common_domain": len(common), "outside_common_domain": exceptions},
                     indent=2))

if __name__ == "__main__":
    main()
