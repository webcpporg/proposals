# SPDX-License-Identifier: BSL-1.0
"""Match the audited header, exported symbol inventory and local build manifest."""
from pathlib import Path
import hashlib, json, re, subprocess, sys
root=Path(__file__).resolve().parent
pin='f0de87f040621468b956f01f526a43a010310501'
digest='d682bfdacdf972914922385047f64f32369b7dcc01c3dc4d993dc24b833cb438'
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
def inspect(header,library):
    if sha(header)!=digest:
        raise ValueError('wrong bitcoinkernel.h, rebuild v32.1 at '+pin)
    expected=set(re.findall(r'`(btck_[a-z0-9_]+)`',(root.parent/'backend-api-map.md').read_text()))
    exported=set(re.findall(r'\b(btck_[a-z0-9_]+)\b',subprocess.check_output(['nm','-D','--defined-only',library],text=True)))
    if len(expected)!=136 or exported!=expected:
        raise ValueError(f'wrong kernel symbols, rebuild {pin}: {sorted(exported^expected)}')
    return dict(pin=pin,header=sha(header),library=sha(library),symbols=len(exported))
def verify(manifest,actual):
    if manifest!=actual:
        raise ValueError('kernel manifest mismatch, rebuild both headers and library at '+pin)
if __name__=='__main__':
    mode,header,lib,manifest=sys.argv[1:]
    actual=inspect(Path(header),Path(lib))
    if mode=='record':
        Path(manifest).write_text(json.dumps(actual,indent=2)+'\n')
    elif mode=='verify':
        verify(json.loads(Path(manifest).read_text()),actual)
        try:verify(dict(actual,library='different'),actual)
        except ValueError:pass
        else:raise AssertionError('wrong binary hash accepted')
    else:raise ValueError(mode)
    print('PASS',mode,'136 exports, header and binary manifest')
