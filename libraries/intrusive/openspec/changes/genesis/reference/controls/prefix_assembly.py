# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""PFX-007. Emit and compare real x86-64 instructions in checked C++ probes."""

import csv
import os
import re
import shlex
import subprocess
import tempfile
from itertools import zip_longest
from pathlib import Path
from layout_assembly import FLAGS, INCLUDE, ROOT, analyze, bodies, reachable

CASES = ('child_link', 'read_index', 'compare_prefix', 'lookup_radix')
VERSION = ('direct', 'configured')


def lines(body):
    for row in body.splitlines()[1:]:
        fields = row.split('\t')
        yield ' '.join(fields[2:]).strip()


def compare(webcpp, boost, output):
    output.mkdir(parents=True, exist_ok=True)
    source = ROOT / 'controls/prefix_assembly.cpp'
    assert source.is_file()
    with (output / 'summary.csv').open('w') as stream:
        table = csv.writer(stream, lineterminator='\n')
        table.writerow(('compiler','operation','variant','bytes','instructions','calls','jumps',
                        'conditions','relocations','body_sha256','listing_sha256','local_bytes',
                        'indirect_calls','memory_operands','stack_operands','stack_reservation'))
        for compiler, env, default in [('gcc','GXX','g++'), ('clang','CLANGXX','clang++')]:
            driver = shlex.split(os.getenv(env,default))
            flags = [*driver,*FLAGS,'-I',INCLUDE,'-I',webcpp / 'libs/config/include','-isystem',boost]
            outputs = []
            text = [subprocess.check_output([*driver,'--version'],text=True).splitlines()[0],
                    ' '.join(FLAGS)]
            with tempfile.TemporaryDirectory() as tmp:
                exe = Path(tmp)/'probe'
                subprocess.run([*flags, '-DWEBCPP_TEST_DRIVER', source,
                                webcpp / 'tools/throw_exception.cpp', '-o', exe],check=True)
                samples = subprocess.check_output([exe],text=True)
                assert samples.count("\n") == 45 and len({r.split(",")[-1] for r in samples.splitlines()[1:]}) == 1
                (output/f'{compiler}-prefix.csv').write_text(samples)
                for variant in VERSION:
                    obj = Path(tmp)/'unit.o'
                    extra = ['-DWEBCPP_TEST_DIRECT'] if variant == 'direct' else []
                    subprocess.run([*flags,*extra,'-c',source,'-o',obj],check=True)
                    listing = subprocess.check_output([os.getenv('OBJDUMP','objdump'),'-drw','-Mintel',obj],text=True)
                    assert 'elf64-x86-64' in listing
                    units = bodies(listing)
                    outputs.append(units)
                    for name in CASES:
                        body = units[name]
                        details = analyze(body,name)
                        size = sum(analyze(units[s],s)[0] for s in reachable(units,name))
                        indirect = len(re.findall(r'\bcall\s+(?![0-9])\w+',body))
                        reservation = sum(int(m,16) for m in re.findall(r'sub\s+rsp,0x(\w+)',body))
                        table.writerow((compiler,name,variant,*details,size,indirect,body.count('['),
                                        body.count('[rsp'),reservation))
            for name in CASES:
                left, right = (list(lines(u[name])) for u in outputs)
                text.extend(['',name,'direct'.ljust(58)+' | configured'])
                text.extend(f'{a:58} | {b}' for a,b in zip_longest(left,right,fillvalue=''))
                for variant, units in zip(VERSION,outputs):
                    for helper in reachable(units,name):
                        if helper != name:
                            text.extend(['',variant+' helper '+helper,*lines(units[helper])])
            (output / f'{compiler}.txt').write_text('\n'.join(s.rstrip() for s in text)+'\n')


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ('webcpp', 'boost', 'output'):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    compare(args.webcpp, args.boost, args.output)
