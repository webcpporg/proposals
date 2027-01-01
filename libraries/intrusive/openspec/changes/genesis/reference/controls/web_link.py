# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Link a clean Intrusive B2 Emscripten build for a browser without Node I/O."""
from pathlib import Path
import argparse
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import verify


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("emxx", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    scripts = sorted(args.build.rglob("*.js"))
    throw_object, = args.build.rglob("throw_exception.o")
    verify.check_executables([
        ("example/" if "example" in path.relative_to(args.build).parts else "") + path.stem
        for path in scripts
    ])
    args.output.mkdir(parents=True, exist_ok=False)
    for script in scripts:
        example = "example" in script.relative_to(args.build).parts
        target = args.output / ("example" if example else "test") / script.name
        target.parent.mkdir(exist_ok=True)
        if example:
            # B2 preserves the source subdirectory under the example output directory.
            objects = sorted(script.parent.rglob(script.stem + ".o"))
        else:
            objects = sorted(script.parent.glob("*.o"))
        if len(objects) != (2 if script.stem.startswith("umbrella") else 1):
            raise ValueError(script)
        flags = []
        if "exception-handling-off" in script.parts:
            objects.append(throw_object)
        else:
            flags.append("-fwasm-exceptions")
        subprocess.run([args.emxx, "-o", target, "-Wl,--start-group", *objects,
                        "-Wl,--end-group", "-std=c++23", *flags, "-O0", "-sENVIRONMENT=web"],
                       check=True)


if __name__ == "__main__":
    main()
