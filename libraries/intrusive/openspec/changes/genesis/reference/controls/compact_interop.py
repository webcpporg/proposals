# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Exercise the exact sparse interoperability checks with another client arena.

Only substitute the type, scratch and storage declarations in a temporary
translation unit. Refuse a changed source shape rather than dropping a check.
The original parser checks the eight input digests and runs the executable.
"""

import argparse
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile

REFERENCE = Path(__file__).resolve().parents[1]
INTEROP = REFERENCE / "source/test/interop"
ADAPTER = """
    using storage = wi::compressed_sparse_aos<sum, 256, std::uint16_t>;
    using retention = wi::compressed_commitments<wi::MODE, wi::CACHE>;
    using model_type = wi::basic_compressed_sparse_tree<
        sum, wi::materialization<retention>, wi::storage<storage>,
        wi::sparse_empty<zero_table>, wi::sparse_parent<branch>>;
    // A corpus-specific budget. The largest terminal case needs 24,547 slots.
    std::vector<storage::slot_type> slots(count == 10000 ? 24547 : 65535);
    auto limit = wi::compressed_checkpoint_size<256,wi::CACHE>(count);
    if (!limit)
        return false;
    std::vector<wi::compressed_checkpoint<sum>> checkpoints(*limit);
    storage arena{slots, checkpoints};
"""


def specialize(mode, cache):
    text = (INTEROP / "sparse.cpp").read_text()
    start = text.index("    auto limit = wi::sparse_storage_size")
    end = text.index("    zero_table const empty", start)
    changes = [
        ("#include <webcpp/intrusive/sparse.hpp>",
         "#include <webcpp/intrusive/compressed_sparse_tree.hpp>"),
        (text[start:end], ADAPTER.replace("MODE", mode).replace("CACHE", cache)),
        ("    tree model{", "    model_type model{"),
        ("<tree::frame_type,", "<model_type::frame_type,"),
    ]
    for old, new in changes:
        if text.count(old) != 1:
            raise RuntimeError(f"Unexpected interop source near {old!r}")
        text = text.replace(old, new)
    return text


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fixtures", type=Path, help="directory as for test/interop/sparse.py")
    parser.add_argument("compiler", nargs=argparse.REMAINDER, help="C++ command with flags")
    args = parser.parse_args()
    if not args.compiler:
        parser.error("supply a compiler command")
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("sparse", INTEROP / "sparse.py")
    sparse = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(sparse)
    with tempfile.TemporaryDirectory() as temporary:
        unit = Path(temporary) / "compact.cpp"
        exe = Path(temporary) / "compact"
        for mode in ("terminal_paths", "patricia_paths"):
            for cache in ("no_checkpoints", "checkpoint_interval<16>"):
                unit.write_text(specialize(mode, cache))
                subprocess.run([*args.compiler, str(unit), "-o", str(exe)], check=True)
                print(mode, cache, flush=True)
                sparse.run(exe, args.fixtures)


if __name__ == "__main__":
    main()
