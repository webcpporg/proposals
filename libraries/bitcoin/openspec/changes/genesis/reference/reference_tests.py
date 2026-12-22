# SPDX-License-Identifier: BSL-1.0
"""Negative controls for declarations, provenance, the build and reporting."""
from pathlib import Path
import os, re, subprocess, tempfile
from check_pin import inspect,verify
root=Path(__file__).resolve().parent
src=root/'source'
gen=root.parent
work=Path(os.environ['WORK'])
header=work/'bitcoin-32.1/src/kernel/bitcoinkernel.h'
lib=work/'build/lib/libbitcoinkernel.so'
def require(condition,label):
    if not condition:
        raise RuntimeError(label)
    print('PASS',label)
def refused(action,why):
    try: action()
    except ValueError as e:
        require(why in str(e),why)
        return
    raise RuntimeError('unexpected acceptance: '+why)
def compile_probe(body):
    cmd=['g++','-std=c++20','-fsyntax-only','-x','c++','-I'+str(src/'include'),
         '-I'+os.environ['WEBCPP']+'/libs/config/include','-isystem',os.environ['BOOST_INCLUDE'],
         '-I'+str(header.parent),'-']
    return subprocess.run(cmd,input=body,capture_output=True,text=True,timeout=30)
prefix='#include <webcpp/bitcoin/kernel.hpp>\nusing namespace webcpp::bitcoin;\n'
require(compile_probe(prefix+'auto amount=money::constant<0>();').returncode==0,'live API positive control')
def correct_failure(test,needle):
    return test.returncode!=0 and needle in test.stderr and 'fatal error:' not in test.stderr
for body,needle in [
    ('auto amount=money::constant<-1>();','money outside satoshi range'),
    ('auto amount=money::constant<money::limit+1>();','money outside satoshi range'),
    ('auto h=header::parse(std::array<byte,79>{});','deleted function'),
    ('void f(transaction t){checked_transaction x(t,nullptr);}','private within this context')]:
    require(correct_failure(compile_probe(prefix+body),needle),body)
broken=compile_probe('#include "missing-unit-test-include.hpp"\n'+prefix+'auto amount=money::constant<-1>();')
require(not correct_failure(broken,'money outside satoshi range'),'unrelated missing include does not count')
with tempfile.TemporaryDirectory() as d:
    modified=Path(d)/'bitcoinkernel.h'
    modified.write_bytes(header.read_bytes().replace(b'btck_logging_disable()',b'btck_logging_disable(int)'))
    refused(lambda:inspect(modified,lib),'wrong bitcoinkernel.h')
    binary=Path(d)/'different.so'
    binary.write_bytes(lib.read_bytes()+b'changed-build')
    refused(lambda:verify(inspect(header,lib),inspect(header,binary)),'kernel manifest mismatch')
require('status: draft' in (gen/'.openspec.yaml').read_text() and '- [x]' not in (gen/'tasks.md').read_text(),
        'draft snapshot does not certify integration')
require('test_clock' not in (src/'include/webcpp/bitcoin/kernel.hpp').read_text() and
        'test_clock' not in (src/'include/webcpp/bitcoin.hpp').read_text(),'test clock is opt-in')
require('bitcoinkernel' not in (src/'include/webcpp/bitcoin.hpp').read_text(),'portable umbrella')
scenarios=re.findall('^#### Scenario: (.+)$',(gen/'specs/bitcoin/spec.md').read_text(),re.M)
matrix=(root/'acceptance.md').read_text()
require(len(scenarios)==32 and all('| '+x+' |' in matrix for x in scenarios),'complete 32-scenario index')
