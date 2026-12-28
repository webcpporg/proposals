# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""GEN-050. Check the audit against isolated copies with bad evidence."""
import csv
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

    inventory = ref / 'utr-sources.csv'
    saved = inventory.rename(root / inventory.name)
    check(ref, 'missing inventory')
    saved.rename(inventory)
    for filename, field, bad_value, diagnostic in [
            ('utr-sources.csv', 'applicable_cases', '', 'invalid count'),
            ('utr-sources.csv', 'execution_status', 'not_run', 'unprocessed vector group'),
            ('utr-sources.csv', 'sha256', '123', 'invalid digest'),
            ('utr-sources.csv', 'test_target', 'unknown', 'unknown vector target'),
            ('traceability.csv', 'test_name', '', 'missing test'),
            ('traceability.csv', 'test_target', 'unknown', 'unknown test target'),
            ('traceability.csv', 'requirement_id', 'GEN-001', 'requirement mismatch')]:
        path = ref / filename
        saved = path.read_bytes()
        with path.open() as stream:
            rows = list(csv.DictReader(stream))
        rows[0][field] = bad_value
        with path.open('w') as stream:
            writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator='\n')
            writer.writeheader()
            writer.writerows(rows)
        check(ref, diagnostic)
        path.write_bytes(saved)
    original = inventory.read_text()
    header, first, rest = original.split('\n', 2)
    inventory.write_text(header + '\n' + rest)
    check(ref, 'inventory size')
    inventory.write_text(original.replace(first.split(',')[0], rest.split(',')[0], 1))
    check(ref, 'duplicate suite')
    inventory.write_text(original)
    print('Rejected incomplete or contradictory scenario and vector evidence')

    # A valid guide may use one group anchor in addition to each overload.
    rendered = root / 'index.html'
    rendered.write_text('<h2 id="hash-trees">Trees</h2>')
    check(ref, 'missing rendered section', '--rendered', rendered)
    rendered.write_text('<div id="hash-trees"></div><div id="hash-trees"></div>')
    check(ref, 'duplicate rendered anchor', '--rendered', rendered)
    rendered.write_text('<a href="#hash-trees">Trees</a>')
    check(ref, 'unresolved local link', '--rendered', rendered)
    sections = [line[2:-1] for line in (checkout / 'doc/trees.adoc').read_text().splitlines()
                if line.startswith('[#hash-trees') and line.endswith(']')]
    rendered.write_text(''.join(f'<h2 id="{name}"></h2>' for name in sections))
    check(ref, 'rendered declaration mismatch', '--rendered', rendered)
    print('Rejected missing, duplicate and unresolved guide and reference anchors')
