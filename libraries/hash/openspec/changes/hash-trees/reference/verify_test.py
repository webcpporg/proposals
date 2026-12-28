# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""GEN-050. Check the audit against isolated copies with bad evidence."""
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

source = Path(__file__).resolve().parents[1]
checkout = Path(sys.argv[1]).resolve()


def check(directory, expected, *args):
    result = subprocess.run([sys.executable, directory / 'verify.py', checkout, *args],
                            capture_output=True, text=True)
    if expected is None:
        if result.returncode:
            raise SystemExit(f'baseline failed: {result.stderr}')
    elif result.returncode != 1 or expected not in result.stderr:
        raise SystemExit(f'expected {expected!r}, received {result.returncode}: {result.stderr}')


with TemporaryDirectory() as tmp:
    root = Path(tmp)
    ref = shutil.copytree(source, root / 'hash-trees') / 'reference'
    check(ref, None)
    for filename in ['verify_lane.py', 'verify_lane_test.py']:
        path = ref / filename
        moved = path.rename(root / filename)
        check(ref, 'missing test GEN-049')
        moved.rename(path)
    print('Rejected missing lane audit and tests')
    for filename, label in [('traceability.csv', 'traceability'), ('headers.csv', 'header matrix'),
                            ('runs.csv', 'emscripten'), ('symbols.csv', 'symbol matrix')]:
        path = ref / filename
        original = path.read_text()
        header, row, rest = original.split('\n', 2)
        path.write_text(header + '\n' + rest)
        check(ref, label + ': missing')
        path.write_text(original + row + '\n')
        check(ref, label + ': duplicate' if filename == 'symbols.csv' else 'duplicated [')
        path.write_text(original)
        print('Rejected missing and duplicate entries in', filename)
    runs = ref / 'runs.csv'
    before = runs.read_bytes()
    runs.write_bytes(before.replace(b',pass,', b',fail,', 1))
    check(ref, 'failed or skipped')
    runs.write_bytes(before)
    (root / 'hash.html').write_text('<html></html>')
    check(ref, 'empty report', '--reports', root)
    if runs.read_bytes() != before:
        raise SystemExit('empty report overwrote the existing evidence')
    print('Rejected failing and empty reports')
