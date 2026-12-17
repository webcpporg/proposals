# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Run prebuilt native benchmarks and keep the output location explicit."""
import argparse
import csv
import hashlib
import os
from io import StringIO
from pathlib import Path
import platform
from statistics import median
import subprocess
import time


def output(*args):
    return subprocess.check_output(args, text=True)


def sample(programs, rounds, dest):
    """Rotate the first executable. Keep every run and check allocation repeatability."""
    fields = ('case operation bytes batch median_ns p95_ns ops_s bytes_s '
              'new_calls peak_requested_bytes').split()
    samples = {}
    with (dest / 'rounds.csv').open('w', newline='') as f:
        writer = csv.writer(f, lineterminator='\n')
        writer.writerow(['round', 'order', *fields])
        for i in range(rounds):
            first = i % len(programs)
            seen = set()
            for order, prog in enumerate(programs[first:] + programs[:first], 1):
                rows = csv.reader(StringIO(output(prog)))
                counts = csv.reader(StringIO(output(str(prog) + '-heap')))
                for row, memory in zip(rows, counts, strict=True):
                    key = tuple(row[:2])
                    if len(row) != 8 or len(memory) != 4 or row[:2] != memory[:2] or key in seen:
                        raise ValueError('invalid or duplicate benchmark result')
                    seen.add(key)
                    entry = row + memory[2:]
                    writer.writerow([i + 1, order, *entry])
                    previous = samples.setdefault(key, [])
                    if previous and (entry[2:4] != previous[0][2:4] or
                                     entry[8:] != previous[0][8:]):
                        raise ValueError(f'input, batch or heap measurements changed for {key}')
                    previous.append(entry)
    with (dest / 'native.csv').open('w', newline='') as f:
        writer = csv.writer(f, lineterminator='\n')
        writer.writerow(fields)
        for key, trials in samples.items():
            if len(trials) != rounds:
                raise ValueError(f'incomplete measurements for {key}')
            typical = [median(float(t[i]) for t in trials) for i in range(4, 8)]
            writer.writerow([*trials[0][:4], *typical, *trials[0][8:]])


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("bin", type=Path)
    ap.add_argument("dest", type=Path)
    ap.add_argument("--peers", action="store_true")
    ap.add_argument("--workloads", action="store_true",
                    help="also measure fragment sizes and one-field lookups")
    ap.add_argument("--rounds", type=int, default=1,
                    help="number of passes with rotating program order")
    opt = ap.parse_args()
    if opt.rounds < 1:
        ap.error("--rounds must be positive")
    opt.dest.mkdir(parents=True, exist_ok=True)
    exe = opt.bin.resolve() / 'webcpp'
    programs = [exe]
    if opt.peers:
        programs += [exe.with_name(name) for name in ('libtorrent', 'fbdtemme')]
    metadata = [platform.platform(), platform.python_version(),
                output("g++", "--version").splitlines()[0]]
    metadata += [s for s in Path('/proc/cpuinfo').read_text().splitlines()
                 if s.startswith("model name")][:1]
    metadata += ['allowed CPU numbers ' + ','.join(map(str, sorted(os.sched_getaffinity(0))))]
    metadata += ['load average before sampling ' + Path('/proc/loadavg').read_text().strip()]
    for prog in programs:
        metadata.append(f'{prog.name} executable bytes {prog.stat().st_size}')
        for binary in (prog, prog.with_name(prog.name + '-heap')):
            metadata.append(
                f'{binary.name} SHA256 {hashlib.sha256(binary.read_bytes()).hexdigest()}')
    if opt.workloads:
        for name in ("workloads", "workloads-heap"):
            binary = exe.with_name(name)
            metadata.append(f'{name} SHA256 {hashlib.sha256(binary.read_bytes()).hexdigest()}')
    cold = []
    for i in range(31):
        start = time.perf_counter_ns()
        subprocess.run([exe, '--cold'], check=True)
        cold.append((i, time.perf_counter_ns() - start))
    with (opt.dest / 'process.csv').open('w', newline='') as f:
        csv.writer(f, lineterminator='\n').writerows([('trial', 'process_ns'), *cold])
    (opt.dest / 'sizes.csv').write_text(output(exe, '--sizes'))
    metadata.append(f'rounds {opt.rounds}, first executable rotates each round')
    sample(programs, opt.rounds, opt.dest)
    if opt.workloads:
        extra = opt.dest / "workloads"
        extra.mkdir(exist_ok=True)
        sample([exe.with_name("workloads")], opt.rounds, extra)
    metadata += ['load average after sampling ' + Path('/proc/loadavg').read_text().strip()]
    (opt.dest / 'machine.txt').write_text('\n'.join(metadata) + '\n')


if __name__ == '__main__':
    main()
