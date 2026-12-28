# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Check the tree tests and examples in Chromium after a debug Emscripten build.

Run from the superproject root. Give the B2 webcpp/bin directory and
a separate output directory. See own-lanes.md for the build and options.
"""
import argparse
import asyncio
import hashlib
import json
import os
import re
import subprocess
from collections import Counter
from datetime import datetime, timezone
from importlib.metadata import version
from pathlib import Path

ROOT = Path.cwd()
HASH = ROOT / 'libs/hash'
EMXX = Path(os.environ.get('EMXX') or ROOT / '.local/emsdk/upstream/emscripten/em++').resolve()
CHROME = Path(os.environ.get('CHROME') or '/usr/bin/chromium').resolve()
EXECUTE = """
// Executed once per isolated page. Emscripten calls main only when requested.
(async modulePath => {
    const stdout = [], stderr = [], exits = [], aborts = [];
    const { default: createModule } = await import(modulePath);
    const instance = await createModule({
        print: line => stdout.push(String(line)),
        printErr: line => stderr.push(String(line)),
        onAbort: reason => aborts.push(String(reason)),
        onExit: code => exits.push(code),
    });
    const status = instance.callMain([]);
    return { agent: navigator.userAgent, stdout, stderr, exits, aborts, status };
})
"""


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def files(paths):
    return {str(path): digest(path) for path in paths}


def write(path, data):
    draft = path.with_suffix('.tmp')
    draft.write_text(json.dumps(data, indent=2) + '\n')
    draft.replace(path)


def inputs(base):
    """Mirror the hash-run variants and examples, without linking unrelated objects."""
    tests = re.findall(r'^hash-run (trees\w*) : (trees\w*_test)\.cpp\b',
                       (HASH / 'test/Jamfile').read_text(), re.M)
    examples = re.findall(r'^webcpp\.example (trees_\w+)\.cpp\b',
                          (HASH / 'example/Jamfile').read_text(), re.M)
    require(len(tests) == len(set(tests)) == 11, 'Expected 11 hash-run programs')
    require(len(examples) == len(set(examples)) == 19, 'Expected 19 examples')
    require({p.stem for p in (HASH / 'example').glob('trees_*.expected')} == set(examples),
            'Example set differs from expected-output files')
    programs = {}
    variants = [(name + suffix, src, 'test') for name, src in tests
                for suffix in ('', '_no_exceptions')]
    variants += [(name, name, 'example') for name in examples]
    for name, source, kind in variants:
        prefix = base / 'libs/hash' / kind
        if kind == 'test':
            prefix /= name + '.test'
        off = name.endswith('_no_exceptions')
        sub = 'exception-handling-off/' if off else ''
        pattern = 'emscripten-*/debug/address-model-32/cxxstd-23-iso/' + sub
        matches = list(prefix.glob(pattern + 'link-static/target-os-none/' + source + '.o'))
        require(len(matches) == 1, f'Expected exactly one {name} object in {prefix}, got {matches}')
        obj = matches[0]
        build = obj.parent.relative_to(prefix)
        objects = [obj]
        if off:
            objects.append(base / build / 'throw_exception.o')
        if source == 'trees_backends_test':
            library = Path(str(build).replace('cxxstd-23-iso/', ''))
            objects.append(base / 'third_party' / library / 'libbearssl.a')
        expected = HASH / 'example' / (name + '.expected') if kind == 'example' else None
        key = kind + '--' + name
        args = [str(EMXX), '-o', str(OUT / (key + '.mjs')),
                '-Wl,--start-group', *map(str, objects), '-Wl,--end-group',
                '-std=c++23', '-O0', *([] if off else ['-fwasm-exceptions']),
                '-sENVIRONMENT=web', '-sMODULARIZE=1', '-sEXPORT_ES6=1',
                '-sINVOKE_RUN=0', '-sEXIT_RUNTIME=1', '-sEXPORTED_FUNCTIONS=_main',
                '-sEXPORTED_RUNTIME_METHODS=callMain']
        programs[key] = dict(kind=kind, name=name, exceptions=not off, args=args,
                             inputs=files(objects),
                             expected=expected.read_text() if expected else None)
    require(len(programs) == 41, 'Duplicate or missing programs')
    return programs


def modules(programs):
    return files(OUT / (key + ext) for key in programs for ext in ('.mjs', '.wasm'))


def relink(programs):
    OUT.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, EMCC_CORES='1', BINARYEN_CORES='1')
    for key, entry in programs.items():
        print('Linking', key, flush=True)
        subprocess.run(entry['args'], cwd=output, env=env, check=True, timeout=120)
    write(MANIFEST, dict(programs=programs, modules=modules(programs)))


async def exercise(browser, key, entry, result):
    # As in libs/data_formats/test/browser/run.mjs, fulfill every request in memory.
    base = 'https://trees.invalid/'
    html = b'<!doctype html><meta charset="utf-8"><link rel="icon" href="data:,">'
    resources = {
        base: ('text/html', html),
        base + key + '.mjs': ('text/javascript', (OUT / (key + '.mjs')).read_bytes()),
        base + key + '.wasm': ('application/wasm', (OUT / (key + '.wasm')).read_bytes()),
    }
    seen = Counter()
    errors = result['errors']

    async def respond(route):
        url = route.request.url
        if url not in resources or route.request.method != 'GET':
            errors.append('Unexpected request ' + url)
            await route.abort()
            return
        mime, body = resources[url]
        seen[url] += 1
        await route.fulfill(status=200, content_type=mime, body=body)

    context = await browser.new_context(service_workers='block')
    try:
        await context.route('**/*', respond)
        page = await context.new_page()
        page.on('pageerror', lambda exc: errors.append(str(exc)))
        page.on('console', lambda msg: errors.append(msg.text) if msg.type == 'error' else None)
        await page.goto(base)
        data = await page.evaluate(EXECUTE, '/' + key + '.mjs')
        result.update(data)
        require('Chrome/' in data['agent'], 'Expected a Chromium user agent')
        require(seen == Counter(resources.keys()), f'Unexpected module requests {seen}')
        require(type(data.get('status')) is int and data['status'] == 0
                and data['exits'] == [0] and not data['aborts'],
                'Expected one successful C++ main and clean shutdown')
        if entry['kind'] == 'example':
            stdout = ''.join(line + '\n' for line in data['stdout'])
            require(stdout == entry['expected'] and not data['stderr'], 'Unexpected example output')
        else:
            require(data['stdout'] + data['stderr'] == ['No errors detected.'],
                    'Expected the Boost.Core success marker')
    finally:
        await context.close()


async def run(programs):
    from playwright.async_api import async_playwright

    manifest = json.loads(MANIFEST.read_text())
    require(manifest == dict(programs=programs, modules=modules(programs)),
            'Stale inputs. Relink first.')
    report = dict(started=datetime.now(timezone.utc).isoformat(), status='incomplete',
                  manifest=digest(MANIFEST), driver=digest(Path(__file__)),
                  executable=str(CHROME), playwright=version('playwright'), results={})
    write(RESULT, report)
    async with async_playwright() as playwright:
        browser = await playwright.chromium.launch(executable_path=str(CHROME), headless=True,
                                                   timeout=30000)
        try:
            report['chromium'] = browser.version
            for key, entry in programs.items():
                row = dict(name=entry['name'], kind=entry['kind'],
                           exceptions=entry['exceptions'], errors=[])
                try:
                    await asyncio.wait_for(exercise(browser, key, entry, row), timeout=90)
                except Exception as exc:
                    row['errors'].append(f'{type(exc).__name__}: {exc}')
                row['main_status'] = row.pop('status', None)
                row['status'] = 'fail' if row['errors'] else 'pass'
                report['results'][key] = row
                print(key, row['status'], *row['errors'], flush=True)
                write(RESULT, report)
        finally:
            await browser.close()
    passed = Counter(row['kind'] for row in report['results'].values() if row['status'] == 'pass')
    report.update(passed=passed, finished=datetime.now(timezone.utc).isoformat(),
                  status='pass' if passed == {'test': 22, 'example': 19} else 'fail')
    write(RESULT, report)
    print('Chromium', report['chromium'], 'passed', dict(passed), flush=True)
    require(report['status'] == 'pass', f'Check {RESULT}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('check', 'relink', 'run', 'all'))
    parser.add_argument('bin', type=Path, help='B2 webcpp/bin directory')
    parser.add_argument('output', type=Path, help='Dedicated directory for generated artifacts')
    options = parser.parse_args()
    output = options.output.resolve()
    OUT = output / 'modules'
    MANIFEST = output / 'linked.json'
    RESULT = output / 'chromium.json'
    programs = inputs(options.bin.resolve())
    require(os.access(EMXX, os.X_OK) and os.access(CHROME, os.X_OK), 'Missing em++ or CHROME')
    print('Inputs checked', options.bin, Counter(p['kind'] for p in programs.values()),
          'Playwright', version('playwright'), flush=True)
    if options.action in ('all', 'relink'):
        relink(programs)
    if options.action in ('all', 'run'):
        asyncio.run(run(programs))
