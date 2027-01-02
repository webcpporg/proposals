# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""COV-004/006. Isolate each executable and retain all reported source coordinates."""

import argparse
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
import contextlib
import csv
import hashlib
import json
import os
from pathlib import Path
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory

import trie_outcomes

ROOT = Path(__file__).resolve().parents[1]
HEADERS = ROOT / 'source/include/webcpp'
sys.path.insert(0, str(ROOT))
import verify

EXTRA = {'trie_edges', 'bucket_extremes', 'trie_height', 'succinct_images',
         'dictionary_outcomes', 'compressed_outcomes'}
FOCUSED = EXTRA | {'radix', 'radix_tree', 'prefix', 'compressed_sparse', 'bit_vector',
                   'bucket_tree', 'bucket_allocation', 'succinct', 'succinct_allocation'}
SPECIAL = 'succinct_limits64'
SUPPLEMENT = {'review_outcomes', 'review_views', 'review_walk', SPECIAL}


def verify_names(expected, observed):
    if not expected or set(observed) != expected or len(observed) != len(expected):
        raise ValueError(f'wrong profile set {set(observed) ^ expected}')


def unseen(counts):
    return [key for key, value in zip(('true', 'false'), counts, strict=True) if not value]


def inputs():
    tests, indexed = verify.unit_targets()
    units = defaultdict(list)
    for source, target in indexed.items():
        units[target].append(ROOT / 'source/test' / source)
    if 2 * len(units) != len(tests):
        raise ValueError('incomplete Jamfile inventory')
    for name in EXTRA | {'sequence_outcomes', 'sparse_outcomes', 'walk_outcomes',
                         'forest_outcomes'} | SUPPLEMENT:
        if name in units:
            raise ValueError(f'duplicate {name}')
        units[name].append(ROOT / 'controls' / (name + '.cpp'))
    return dict(units)


def examples():
    clients = {f'example_{p.stem}': [p] for p in (ROOT / 'source/example').rglob('*.cpp')}
    verify_names({name.replace('/', '_') for name, kind in verify.executables().items()
                  if kind == 'example'}, list(clients))
    return clients


def check_output(program, actual):
    if actual != program.with_suffix('.expected').read_bytes():
        raise ValueError(f'wrong example output for {program.name}')


def manifest(units):
    paths = {path for group in units.values() for path in group}
    for folder in (HEADERS, ROOT / 'source/example', ROOT / 'source/test'):
        paths.update(folder.rglob('*.hpp'))
    paths.update((ROOT / 'source/example').rglob('*.expected'))
    paths.update([ROOT / 'source/example/Jamfile', ROOT / 'source/test/Jamfile',
                  ROOT / 'verify.py', ROOT / 'controls/install_check.py', Path(__file__).resolve(),
                  ROOT / 'controls/trie_outcomes.py', ROOT / 'coverage_report.py'])
    return ''.join(f'{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(ROOT)}\n'
                   for p in sorted(paths))


def run(args, wd, **options):
    return subprocess.run(args, cwd=wd, check=True, timeout=180, stdout=subprocess.PIPE,
                          **options).stdout


def production_records(name, entries):
    """LLVM can return the entire export if no filename matches a path filter."""
    if not entries:
        raise ValueError(f'empty LLVM export for {name}')
    records = {}
    for entry in entries:
        path = Path(entry['filename']).resolve()
        if not path.is_relative_to(HEADERS):
            continue
        key = path.relative_to(HEADERS).as_posix()
        if key in records:
            raise ValueError(f'duplicate header {key}')
        records[key] = entry['branches']
    # The configuration test only evaluates macros. The digest adapter lives in example/.
    if not records and name not in ('config', 'digest'):
        raise ValueError(f'no production headers for {name}')
    return records


def profile(name, sources, compiler, options, output):
    with TemporaryDirectory(dir=output) as tmp:
        wd = Path(tmp)
        objects = []
        for index, source in enumerate(sources):
            obj = f'{name}_{index}.o'
            run([*compiler, *options, '-c', source, '-o', obj], wd)
            objects.append(obj)
        shim = output / 'shim.o'
        if compiler[0] == 'g++':
            run([*compiler, '--coverage', *objects, shim, '-o', 'check'], wd)
            result = run(['./check'], wd)
            run(['gcov', '-b', '-c', '-j', *wd.glob('*.gcno')], wd)
            reports = list(wd.glob('*.gcov.json.gz'))
            if len(reports) != len(objects):
                raise ValueError(f'missing gcov reports for {name}')
            for report in reports:
                report.rename(output / report.name)
        else:
            run([*compiler, '--ld-path=/usr/bin/ld', *objects, shim,
                 '-Wl,-u,__llvm_profile_runtime', os.environ['PROFILE_RT'],
                 '-ldl', '-lpthread', '-o', 'check'], wd)
            result = run(['./check'], wd, env=dict(os.environ, LLVM_PROFILE_FILE='one.profraw'))
            run(['llvm-profdata', 'merge', '-sparse', 'one.profraw', '-o', 'one.profdata'], wd)
            data = json.loads(run(['llvm-cov', 'export', '--skip-functions',
                                   '-instr-profile=one.profdata', './check', HEADERS], wd))
            records = production_records(name, data['data'][0]['files'])
            (output / (name + '.json')).write_text(json.dumps(records))
        if name.startswith('example_'):
            check_output(sources[0], result)
        if name == SPECIAL:
            if result.count(b'guards=intact') != 5:
                raise ValueError('missing boundary cases')
            (output / 'limits.log').write_bytes(result)
        print(compiler[0], name, 'pass', flush=True)
        return name


def gcc_subset(directory, names, filename, examples_only=False):
    # Each gcov file is named after its object and has an explicit TU ordinal.
    with TemporaryDirectory(dir=directory) as folder:
        for name in names:
            reports = list(directory.glob(f'{name}_[0-9]*.gcov.json.gz'))
            if not reports:
                raise ValueError(f'no counters for {name}')
            for source in reports:
                (Path(folder) / source.name).symlink_to(source)
        flags = ['--examples'] if examples_only else []
        (directory / filename).write_bytes(run(
            [sys.executable, '-B', ROOT / 'coverage_report.py', folder, *flags], ROOT))


def gcc_report(directory):
    original = sys.argv
    try:
        sys.argv = ['coverage_report.py', str(directory)]
        with (directory / 'gcc.csv').open('w') as stream, contextlib.redirect_stdout(stream):
            counts = runpy.run_path(str(ROOT / 'coverage_report.py'))['counts']
    finally:
        sys.argv = original
    with (directory / 'gcc-missing.txt').open('w') as stream:
        for filename, (lines, hits, *_) in sorted(counts.items()):
            text = (HEADERS / filename).read_text().splitlines()
            for pos in sorted(lines - hits):
                print(filename, pos, text[pos - 1].strip(), file=stream)
    print((directory / 'gcc.csv').read_text().splitlines()[-1])


def llvm_report(directory, names, filename, focused):
    records = defaultdict(list)
    selected = {'intrusive/' + n for n in trie_outcomes.HEADERS}
    for name in sorted(names):
        for path, counts in json.loads((directory / (name + '.json')).read_text()).items():
            if not focused or path in selected:
                records[path].extend(counts)
    if focused:
        verify_names(selected, list(records))
    found = total = 0
    with (directory / filename).open('w') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow(['header', 'line', 'column', 'end_line', 'end_column',
                         'true_count', 'false_count'])
        for path, rows in sorted(records.items()):
            if not rows:
                continue
            for coord, counts in sorted(trie_outcomes.group(rows).items()):
                total += 2
                found += 2 - len(unseen(counts))
                writer.writerow([path, *coord, *counts])
    if not total:
        raise ValueError('empty LLVM campaign')
    print(filename, found, total, 'missing', total - found)


def main(tool, directory, jobs):
    units = inputs()
    clients = examples()
    if units.keys() & clients.keys():
        raise ValueError('duplicate unit and example name')
    programs = units | clients
    directory = directory.resolve()
    directory.mkdir()
    before = manifest(programs)
    (directory / 'inputs.sha256').write_text(before)
    web = Path(os.environ['WEBROOT']).resolve()
    compiler = (['g++'] if tool == 'gcc' else
                ['clang++', '--target=x86_64-linux-gnu', '--sysroot=/', '--gcc-toolchain=/usr'])
    flags = ['-std=c++23', '-O0', '-Wall', '-Wextra', '-Werror', '-fno-exceptions',
             '-isystem', os.environ['BOOST_INCLUDE'], '-I' + str(HEADERS.parent),
             '-I' + str(ROOT / 'source/example')]
    flags += ['-I' + str(web / 'libs' / name / 'include') for name in ['config', 'secure', 'hash']]
    run([*compiler, *flags, '-c', web / 'tools/throw_exception.cpp', '-o', 'shim.o'], directory)
    flags += ['--coverage'] if tool == 'gcc' else ['-fprofile-instr-generate', '-fcoverage-mapping']
    print(run([*compiler, '--version'], directory).decode().splitlines()[0], flush=True)
    with ThreadPoolExecutor(jobs) as pool:
        work = [pool.submit(profile, name, programs[name], compiler, flags, directory)
                for name in sorted(programs, key=lambda s: (s not in SUPPLEMENT, s not in FOCUSED, s))]
        verify_names(set(programs), [future.result() for future in work])
    if before != manifest(programs):
        raise ValueError('sources changed during the run')
    if tool == 'gcc':
        regular = {n for n, group in units.items() if group[0].parent == ROOT / 'source/test'}
        gcc_subset(directory, regular, 'units.csv')
        gcc_subset(directory, set(units) - SUPPLEMENT, 'extended.csv')
        gcc_subset(directory, units, 'supplemented.csv')
        gcc_subset(directory, regular | clients.keys(), 'examples.csv', True)
        gcc_report(directory)
    else:
        llvm_report(directory, FOCUSED, 'prefix.csv', True)
        llvm_report(directory, FOCUSED | {SPECIAL}, 'prefix64.csv', True)
        llvm_report(directory, set(units) - SUPPLEMENT, 'extended.csv', False)
        llvm_report(directory, FOCUSED | SUPPLEMENT, 'prefix-plus.csv', True)
        llvm_report(directory, units, 'supplemented.csv', False)
        llvm_report(directory, programs, 'all.csv', False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('tool', choices=['gcc', 'clang'])
    parser.add_argument('directory', type=Path)
    parser.add_argument('-j', '--jobs', type=int, default=2)
    main(**vars(parser.parse_args()))
