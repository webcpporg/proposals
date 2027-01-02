# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Run the same checked C++23 client on two header snapshots before comparing machine code."""

import argparse
import csv
import hashlib
import os
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
CLIENT = HERE / 'coverage_codegen.cpp'
OPERATIONS = ('work_words', 'packed_links', 'dense_links', 'ancestor', 'insert_edge',
              'insert_leaf', 'add_history', 'verify_peak', 'verify_cover', 'extend_peak',
              'fold_children', 'paired_indices', 'equal_peaks', 'plan_dictionary')
FLAGS = ['-std=c++23', '-O3', '-DNDEBUG', '-Wall', '-Wextra', '-Werror', '-fno-exceptions',
         '-fno-rtti', '-ffunction-sections', '-fdata-sections']


def run(cwd, *args):
    return subprocess.run(args, cwd=cwd, check=True, stdout=subprocess.PIPE,
                          timeout=120, text=True).stdout


def measure(cwd, name, dest):
    # Keep the entry point AND locally reachable sections, including outlined callees.
    run(cwd, 'ld', '-r', '--gc-sections', '-u', name, 'code.o', '-o', 'entry.o')
    disassembly = run(cwd, 'objdump', '-drw', 'entry.o')
    if f'<{name}>:' not in disassembly:
        raise ValueError(name)
    (dest / (name + '.txt')).write_text(disassembly)
    sizes = run(cwd, 'size', '-A', 'entry.o')
    sections = {line.split()[0]: int(line.split()[1])
                for line in sizes.splitlines() if line.startswith('.text')}
    body = [line.split('\t')[2] for line in disassembly.splitlines()
            if re.match(r'^\s*[0-9a-f]+:\t', line)]
    if not body or not sections.get('.text.' + name):
        raise ValueError(f'unmeasured entry {name}')
    return (sections['.text.' + name], sum(sections.values()), len(body),
            sum(op.startswith('call') for op in body),
            sum(op.startswith('j') for op in body),
            hashlib.sha256(disassembly.encode()).hexdigest())


def build(tool, includes, dest):
    dest.mkdir(parents=True)
    web = Path(os.environ['WEBROOT'])
    clang = ['clang++', '--target=x86_64-linux-gnu', '--sysroot=/', '--gcc-toolchain=/usr']
    compiler = ['g++'] if tool == 'gcc' else clang
    link = [] if tool == 'gcc' else ['--ld-path=/usr/bin/ld']
    flags = [*FLAGS, '-isystem', os.environ['BOOST_INCLUDE'], '-I', includes,
             '-I', web / 'libs/config/include']
    with TemporaryDirectory(dir=dest) as work:
        print(tool, dest.name, run(work, *compiler, '--version').splitlines()[0], flush=True)
        run(work, *compiler, *flags, '-c', CLIENT, '-o', 'code.o')
        run(work, *compiler, *flags, *link, '-DWEBCPP_TEST_DRIVER', CLIENT, 'code.o',
            web / 'tools/throw_exception.cpp', '-o', 'check')
        run(work, './check')
        return {name: measure(work, name, dest) for name in OPERATIONS}


def compare(before, output):
    output.mkdir()
    print(' '.join(FLAGS))
    with (output / 'assembly.csv').open('w') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        fields = ('entry_bytes', 'text_bytes', 'instructions', 'calls', 'jumps', 'listing_sha256')
        writer.writerow(['tool', 'operation', *(s + '_' + f for s in ['before', 'after']
                                               for f in fields), 'same_listing'])
        for tool in ['gcc', 'clang']:
            old = build(tool, before.resolve(), output / tool / 'before')
            new = build(tool, HERE.parent / 'source/include', output / tool / 'after')
            for name in OPERATIONS:
                writer.writerow([tool, name, *old[name], *new[name], int(old[name] == new[name])])
                print(name, old[name][:5], new[name][:5])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path, help='frozen directory containing webcpp/')
    parser.add_argument('output', type=Path, help='fresh output directory')
    compare(**vars(parser.parse_args()))
