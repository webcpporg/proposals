# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check one full hash build against its B2 plan using tools/report/lanes.py."""
import argparse
from collections import Counter
from pathlib import Path

import lanes


def verify(lane, plan):
    """Require exactly one successful build for every scheduled output."""
    expected = Counter(lanes.slashed(line.split(' ', 1)[1].strip()) for line in plan
                       if line.startswith(('**passed** ', 'run-and-compare ')))
    if not expected or any(count != 1 for count in expected.values()):
        raise ValueError('empty plan or duplicate output')
    if lane.outside or lane.unbuilt():
        raise ValueError('failure outside a test or missing library')
    actual = Counter()
    counts = Counter()
    for row in lane.rows.values():
        if row.verdict() is None:
            continue
        if row.library != 'hash' or row.verdict() != lanes.PASS or len(row.builds) != 1:
            raise ValueError(f'{row.id}: expected a single passing hash build')
        build = row.builds[0]
        if row.type in ('run', 'example'):
            calls = [action for action in build.actions if lanes.step(action.name) == 'run']
            if len(calls) != 1 or calls[0].status:
                raise ValueError(f'{row.id}: expected one successful execution')
        failures = [lanes.step(action.name) for action in build.actions if action.status]
        expected_failures = [row.type[:-5]] if row.type.endswith('-fail') else []
        if failures != expected_failures:
            raise ValueError(f'{row.id}: expected {expected_failures}, observed {failures}')
        actual[build.root] += 1
        counts[row.type] += 1
    if expected != actual:
        raise ValueError(f'missing {expected - actual}, unexpected {actual - expected}')
    if not counts['run'] or not counts['example']:
        raise ValueError('full hash lane needs both tests and examples')
    return counts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('lane', choices=lanes.TARGETS)
    parser.add_argument('plan', type=Path)
    parser.add_argument('xml', type=Path)
    args = parser.parse_args()
    try:
        lane = lanes.read_lane(args.lane, args.xml)
        counts = verify(lane, args.plan.read_text().splitlines())
    except (ValueError, OSError, lanes.InputError) as error:
        raise SystemExit(f'{args.lane}: {error}') from None
    print(args.lane, counts.total(), dict(sorted(counts.items())))


if __name__ == '__main__':
    main()
