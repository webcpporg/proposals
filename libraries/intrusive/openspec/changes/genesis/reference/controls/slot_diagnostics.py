# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""REV-008. Assertion exits are diagnostics and must never enter functional profiles."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / 'source/include/webcpp/intrusive/trees/iterator.hpp'
EXPR = 'live_slot.has_value()'


def check(returncode, output, expected_code, expected_output):
    if (returncode, output) != (expected_code, expected_output):
        raise ValueError((returncode, output, expected_code, expected_output))


def main():
    line, = (n for n, text in enumerate(HEADER.read_text().splitlines(), 1)
             if text.strip() == f'BOOST_ASSERT({EXPR});')
    diagnostic = f'assert {EXPR} trees/iterator.hpp {line}\n'
    for bad in ((0, ''), (-6, ''), (86, 'wrong expression'), (86, diagnostic + 'continued')):
        try:
            check(*bad, 86, diagnostic)
        except ValueError:
            continue
        raise ValueError('accepted missing or unexpected assertion')
    print('Rejected normal return, wrong termination, wrong expression and continuation')
    clang = ['clang++', '--target=x86_64-linux-gnu', '--sysroot=/', '--gcc-toolchain=/usr',
             '--ld-path=/usr/bin/ld']
    with TemporaryDirectory() as working:
        for compiler in (['g++'], clang):
            for mode in ('-fexceptions', '-fno-exceptions'):
                executable = Path(working) / 'check'
                subprocess.run([*compiler, '-std=c++23', '-O2', '-Wall', '-Wextra', '-Werror',
                                mode, '-I', ROOT / 'source/include', '-isystem', os.environ['BOOST_INCLUDE'],
                                '-I', Path(os.environ['WEBROOT'])/'libs/config/include',
                                ROOT / 'controls/slot_diagnostics.cpp', '-o', executable], check=True)
                for case, code, text in [('zero', 0, 'zero present\n'), ('absent', 86, diagnostic),
                                         ('released', 86, diagnostic)]:
                    result = subprocess.run([executable, case], capture_output=True, text=True, timeout=10)
                    check(result.returncode, result.stdout + result.stderr, code, text)
                    print(compiler[0], mode, case, code, text.strip())


if __name__ == '__main__':
    main()
