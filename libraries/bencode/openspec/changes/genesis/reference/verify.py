# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Build the reference in an isolated WebCPP superproject and run its XML verdict."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("superproject", type=Path)
    cli.add_argument("boost", type=Path, help="extracted 1.92.0 tree with b2 and boost/version.hpp")
    cli.add_argument("output", type=Path, help="new writable build directory")
    cli.add_argument("--jobs", default=2, type=int)
    cli.add_argument("--exceptions", choices=["on", "off", "both"], default="both")
    opts = cli.parse_args()
    here = Path(__file__).resolve().parent
    root, boost, out = (p.resolve() for p in (opts.superproject, opts.boost, opts.output))
    subprocess.run([sys.executable, str(here / "trace.py")], check=True)
    out.mkdir(parents=True, exist_ok=False)
    (out / "libs").mkdir()
    shutil.copy2(root / "Jamroot", out)
    for leaf in ["tools", "third_party", "libs/config", "libs/secure", "libs/codecs"]:
        if not (root / leaf).is_dir() or not any((root / leaf).iterdir()):
            cli.error(f"Missing checkout {leaf}")
        (out / leaf).symlink_to(root / leaf, target_is_directory=True)
    (out / "libs/bencode").symlink_to(here / "source", target_is_directory=True)
    (out / "user-config.jam").write_text(
        f'using boost : 1.92 : <include>"{boost}" <library>"{boost}/stage/lib" ;\n')
    variants = "on,off" if opts.exceptions == "both" else opts.exceptions
    subprocess.run([str(boost / "b2"), "--user-config=./user-config.jam",
                    f"-sBOOST_SOURCE={boost}", "-a", f"-j{opts.jobs}", "--dump-tests",
                    "--out-xml=native.xml", f"exception-handling={variants}",
                    "libs/bencode/test", "libs/bencode/example"], cwd=out, check=True)
    subprocess.run([sys.executable, "tools/report/report.py", "--lane", "native=native.xml",
                    "--out", "report"], cwd=out, check=True)


if __name__ == "__main__":
    main()
