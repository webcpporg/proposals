#!/usr/bin/env python3
# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)
"""Times json_schema, Blaze and ajv over jsonschema-benchmark's schemas; README.md says how.

    run.py [--runs N] [--schemas NAME ...] [--output FILE] [--json-schema NAME] <superproject>

It builds every program, runs each over each schema, and writes the medians, with the machine and
every version, to results.json beside this file. The benchmark is cloned into .local/ and nothing
of it is copied into the repository. b2 reads the superproject's .local/user-config.jam when there
is one, else the file WEBCPP_USER_CONFIG names; WEBCPP_CONTAINERS names the container engine, else
it is docker when there is one, or podman.
"""

import argparse
import datetime
import json
import os
import pathlib
import platform
import re
import shutil
import statistics
import subprocess
import sys
import typing

HERE = pathlib.Path(__file__).resolve().parent
REPOSITORY = 'https://github.com/sourcemeta-research/jsonschema-benchmark'
TIMED = ('cold', 'warm', 'compile', 'parse')
MICRO = ('compile', 'warm')
# The programs that run in the containers' machine, and those that run on this one.
SIDES = (('blaze', 'ajv', 'json_schema-linux'), ('json_schema-native', 'json_schema-wasip2'))
Figures = typing.Dict[str, int]


def pins_of(readme: str) -> 'dict[str, str]':
    """The commits README.md pins, by name."""
    pins = dict(re.findall(r'^(Benchmark|Blaze): ([0-9a-f]{40})$', readme, re.MULTILINE))
    if set(pins) != {'Benchmark', 'Blaze'}:
        raise ValueError('README.md pins no commit of the benchmark, or none of Blaze')
    return pins


def without_formats(schema: typing.Any) -> typing.Any:
    """A schema without its `format` members, as the benchmark's Makefile makes one.

    That one deletes each line `<path>.format = <value>` of the schema written a line a value: so
    a member of that name whose value is an object or an array that holds something, a property
    called format, stays. A schema is not deep, and this recurses.
    """
    if isinstance(schema, list):
        return [without_formats(item) for item in schema]
    if not isinstance(schema, dict):
        return schema
    return {name: without_formats(value) for name, value in schema.items()
            if name != 'format' or (isinstance(value, (dict, list)) and value)}


def figures_of(line: str, names: 'tuple[str, ...]') -> Figures:
    """The nanoseconds a program printed, by name."""
    if not re.fullmatch(r'\d+(,\d+)*\n?', line) or line.count(',') != len(names) - 1:
        raise ValueError(f'expected {",".join(names)}, and the program printed: {line[:200]!r}')
    return dict(zip(names, map(int, line.split(','))))


def medians_of(samples: 'typing.Sequence[Figures | None]') -> 'Figures | None':
    """The median of each figure over the runs, or None when every run failed."""
    made = [sample for sample in samples if sample is not None]
    if not made:
        return None
    if len(made) != len(samples):
        raise ValueError(f'{len(samples) - len(made)} of {len(samples)} runs failed')
    return {name: round(statistics.median(sample[name] for sample in made)) for name in made[0]}


def turns(sides: 'typing.Iterable[tuple[str, ...]]',
          runs: int) -> 'typing.Iterator[tuple[str, bool]]':
    """The programs in the order that a schema's runs take, and whether each run counts.

    The first program after a change of side runs on processors that have not reached their speed,
    up to three times slower. So the programs of a side take their turns among themselves, and the
    first round, which brings the processors there, does not count.
    """
    for side in sides:
        for taken in range(runs + 1):
            for name in side:
                yield name, taken > 0


def said(command: 'list[str]', cwd: 'pathlib.Path | None' = None) -> str:
    """What a command that must succeed writes, its log left on the standard error."""
    print('$', ' '.join(command), file=sys.stderr)
    return subprocess.run(command, check=True, stdout=subprocess.PIPE, text=True, cwd=cwd).stdout


def timed(command: 'list[str]', names: 'tuple[str, ...]') -> 'Figures | None':
    """One run of a program, or None when it fails."""
    ran = subprocess.run(command, capture_output=True, text=True, check=False)
    return figures_of(ran.stdout, names) if ran.returncode == 0 else None


def cloned(root: pathlib.Path, commit: str) -> pathlib.Path:
    """The benchmark at its pinned commit, under .local/, every schema without its formats."""
    clone = root / '.local' / 'jsonschema-benchmark'
    git = ['git', '-C', str(clone), '-c', 'advice.detachedHead=false']
    if not clone.exists():
        said(['git', 'init', '--quiet', str(clone)])
    said([*git, 'fetch', '--quiet', '--depth', '1', REPOSITORY, commit])
    said([*git, 'checkout', '--quiet', '--force', commit])
    for schema in (clone / 'schemas').glob('*/schema.json'):
        made = without_formats(json.loads(schema.read_text(encoding='utf-8')))
        schema.with_name('schema-noformat.json').write_text(json.dumps(made), encoding='utf-8')
    return clone


def staged(root: pathlib.Path, clone: pathlib.Path) -> pathlib.Path:
    """The context of the containers, under bin/: what the Dockerfile copies and no more."""
    context = root / 'bin' / 'json_schema-benchmark' / 'context'
    shutil.rmtree(context, ignore_errors=True)
    for name in ('blaze', 'ajv'):
        shutil.copytree(clone / 'implementations' / name, context / name)
    ours = context / 'json_schema'
    for library in ('json_schema', 'lexical', 'idna', 'document', 'config'):
        shutil.copytree(root / 'libs' / library / 'include', ours / 'include',
                        dirs_exist_ok=True)
    shutil.copy2(HERE / 'implementation' / 'runner.cpp', ours)
    shutil.copy2(root / 'tools' / 'boost_json.cpp', ours)
    return context


def images(root: pathlib.Path, engine: str, clone: pathlib.Path, blaze: str) -> 'dict[str, str]':
    """The three images, built, by the Dockerfile's stage."""
    context = staged(root, clone)
    boost = re.search(r'^sha256=([0-9a-f]{64})$', (
        root / 'tools' / 'ci' / 'actions' / 'boost' / 'install.sh').read_text(encoding='utf-8'),
        re.MULTILINE)
    if boost is None:
        raise ValueError('tools/ci/actions/boost/install.sh gives no checksum of Boost')
    built = {}
    for stage in ('blaze', 'ajv', 'json_schema'):
        built[stage] = f'localhost/webcpp-json-schema-benchmark-{stage}'
        said([engine, 'build', '--quiet', '--target', stage, '--tag', built[stage],
              '--build-arg', f'BLAZE_COMMIT={blaze}', '--build-arg', f'BOOST_SHA256={boost[1]}',
              '--file', str(HERE / 'Dockerfile'), str(context)])
    return built


def linked(root: pathlib.Path, toolset: str) -> 'dict[str, str]':
    """The programs runner and micro, built by b2 in release for a toolset, by name."""
    local = root / '.local' / 'user-config.jam'
    config = str(local) if local.exists() else os.environ.get('WEBCPP_USER_CONFIG')
    directory = root / 'bin' / 'json_schema-benchmark' / toolset
    said(['b2', *([f'--user-config={config}'] if config else []), f'--build-dir={directory}',
          '-d1', f'toolset={toolset}', 'libs/json_schema/benchmark//runner',
          'libs/json_schema/benchmark//micro'], cwd=root)
    programs = {}
    for name in ('runner', 'micro'):
        found = [path for path in directory.rglob(f'{name}*')
                 if path.is_file() and path.name in (name, f'{name}.wasm')]
        if len(found) != 1:
            raise ValueError(f'{directory} holds {len(found)} programs called {name}')
        programs[name] = str(found[0])
    return programs


def machine(engine: str, contained: 'list[str]', image: str) -> 'dict[str, typing.Any]':
    """The machine the programs run on, and what its containers have of it, as the page says."""
    cores, kibibytes = said([*contained, '--entrypoint', 'sh', image, '-c',
                             "nproc; sed -n 's/^MemTotal: *//p' /proc/meminfo"]).split()[:2]
    if sys.platform == 'darwin':
        cpu = said(['sysctl', '-n', 'machdep.cpu.brand_string'])
        memory = int(said(['sysctl', '-n', 'hw.memsize'])) // 2**30
        system = f'macOS {platform.mac_ver()[0]}'
    else:
        cpu = said(['sh', '-c', "sed -n 's/^model name.*: //p' /proc/cpuinfo | head -1"])
        memory = os.sysconf('SC_PAGE_SIZE') * os.sysconf('SC_PHYS_PAGES') // 2**30
        system = f'{platform.system()} {platform.release()}'
    return {'cpu': cpu.strip(), 'cores': os.cpu_count(), 'memory_gib': memory, 'os': system,
            'containers': {'engine': said([engine, '--version']).strip(), 'cores': int(cores),
                           'memory_gib': round(int(kibibytes) / 2**20)}}


def main() -> None:
    """Builds, times and writes."""
    parser = argparse.ArgumentParser(description='README.md, beside this file, says how it times.')
    parser.add_argument('superproject', type=pathlib.Path)
    parser.add_argument('--runs', type=int, default=5)
    parser.add_argument('--schemas', nargs='+', help='only these; every one by default')
    parser.add_argument('--output', type=pathlib.Path, default=HERE / 'results.json')
    parser.add_argument('--json-schema', help="json_schema's commit, when git would not say it")
    given = parser.parse_args()
    root = given.superproject.resolve()
    engine = os.environ.get('WEBCPP_CONTAINERS') or (
        'docker' if shutil.which('docker') else 'podman')
    pins = pins_of((HERE / 'README.md').read_text(encoding='utf-8'))

    clone = cloned(root, pins['Benchmark'])
    built = images(root, engine, clone, pins['Blaze'])
    native, wasm = linked(root, 'clang'), linked(root, 'clang-wasip2')
    schemas = clone / 'schemas'
    contained = [engine, 'run', '--rm', '--network', 'none', '--volume', f'{schemas}:/schemas:ro']
    wasmtime = ['wasmtime', 'run', f'--dir={schemas}::/schemas']
    # Each program, and the directory where it sees the schemas.
    programs = {
        'blaze': ([*contained, built['blaze']], '/schemas'),
        'ajv': ([*contained, built['ajv']], '/schemas'),
        'json_schema-linux': ([*contained, built['json_schema']], '/schemas'),
        'json_schema-native': ([native['runner']], str(schemas)),
        'json_schema-wasip2': ([*wasmtime, wasm['runner']], '/schemas')}

    results = {}
    chosen = given.schemas or sorted(path.name for path in schemas.iterdir())
    for schema in chosen:
        print(schema, file=sys.stderr, flush=True)
        samples = {name: [] for name in programs}
        for name, counts in turns(SIDES, given.runs):
            command, seen = programs[name]
            files = [f'{seen}/{schema}/schema-noformat.json', f'{seen}/{schema}/instances.jsonl']
            # Blaze's program takes the directory, and finds both files in it.
            arguments = [f'{seen}/{schema}'] if name == 'blaze' else files
            sample = timed([*command, *arguments], TIMED)
            print(' ', name, sample if counts else 'not counted', file=sys.stderr, flush=True)
            if counts:
                samples[name].append(sample)
        with open(schemas / schema / 'instances.jsonl', encoding='utf-8') as lines:
            documents = sum(1 for line in lines if line.strip())
        results[schema] = {'documents': documents, 'times': {
            name: medians_of(taken) for name, taken in samples.items()}}

    alone = {'json_schema-native': [native['micro']],
             'json_schema-wasip2': ['wasmtime', 'run', wasm['micro']]}
    micro = {name: medians_of([timed(command, MICRO) for _ in range(given.runs + 1)][1:])
             for name, command in alone.items()}
    lock = json.loads((clone / 'implementations' / 'ajv' / 'package-lock.json').read_text(
        encoding='utf-8'))
    versions = {
        'benchmark': pins['Benchmark'],
        'blaze': pins['Blaze'],
        'ajv': lock['packages']['node_modules/ajv']['version'],
        'node': said([*contained, '--entrypoint', 'node', built['ajv'], '--version']).strip(),
        'json_schema': given.json_schema or said(
            ['git', '-C', str(HERE), 'rev-parse', 'HEAD']).strip(),
        'json_schema-linux': said([*contained, built['json_schema'], '--version']).strip(),
        'json_schema-native': said([native['runner'], '--version']).strip(),
        'json_schema-wasip2': said(['wasmtime', 'run', wasm['runner'], '--version']).strip(),
        'wasmtime': said(['wasmtime', '--version']).strip()}
    document = {'date': datetime.date.today().isoformat(), 'runs': given.runs,
                'machine': machine(engine, contained, built['json_schema']),
                'versions': versions, 'micro': micro, 'results': results}
    given.output.write_text(json.dumps(document, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
