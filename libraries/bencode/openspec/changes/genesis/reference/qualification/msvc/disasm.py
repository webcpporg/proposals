# Copyright (c) 2026 WebCpp.org
#
# Distributed under the Boost Software License, Version 1.0. (See
# accompanying file LICENSE_1_0.txt or copy at
# https://www.boost.org/LICENSE_1_0.txt)

"""Compare the functions of two release programs instruction by instruction.

Only what depends on where the linker placed code and data is normalized:
the symbolic comments, the targets of branches and address computations,
and the low bits of an address that follow its page. Register numbers,
field offsets and every other immediate stay, so two functions compare
equal when they have the same instructions in the same order. Print the
counts and the demangled names of the functions that differ. Needs
llvm-objdump through xcrun.

Usage: disasm.py <base program> <other program>
"""
import re
import subprocess
import sys


def functions(program):
    command = ['xcrun', 'llvm-objdump', '-d', '--no-show-raw-insn', '--no-leading-addr',
               '--demangle', program]
    text = subprocess.run(command, check=True, capture_output=True, text=True).stdout
    result, name, body, page = {}, None, [], None
    for line in text.splitlines():
        head = re.match(r'^(?:[0-9a-f]+ )?<(.*)>:$', line)
        if head:
            if name is not None:
                result[name] = body
            name, body, page = head.group(1), [], None
            continue
        if name is None or not line.strip():
            continue
        insn = re.sub(r'\s*(//|;|<).*$', '', line.strip())
        opcode, _, operands = insn.partition('\t')
        if re.fullmatch(r'b|bl|b\..+|cbn?z|tbn?z|adrp?', opcode):
            operands = re.sub(r'0x[0-9a-f]+$', 'ADDR', operands)
        elif page is not None and re.search(rf'\b{page}\b', operands):
            operands = re.sub(r'#0x[0-9a-f]+', '#LOW', operands)
        page = operands.split(',')[0] if opcode == 'adrp' else None
        body.append(f'{opcode}\t{operands}')
    if name is not None:
        result[name] = body
    return result


base, other = functions(sys.argv[1]), functions(sys.argv[2])
common = base.keys() & other.keys()
changed = sorted(n for n in common if base[n] != other[n])
print(f'base {len(base)} functions, other {len(other)}, common {len(common)}, '
      f'identical {len(common) - len(changed)}, changed {len(changed)}')
for n in sorted(base.keys() - other.keys()):
    print(f'only in base: {n} ({len(base[n])} instructions)')
for n in sorted(other.keys() - base.keys()):
    print(f'only in other: {n} ({len(other[n])} instructions)')
for n in changed:
    print(f'changed: {n} ({len(base[n])} -> {len(other[n])} instructions)')
