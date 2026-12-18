# Copyright (c) 2026 WebCpp.org
# Distributed under the Boost Software License, Version 1.0.
"""Group Linux CPU sample locations by their innermost Bencode source frame."""
import csv
from collections import Counter, defaultdict
from pathlib import Path
import subprocess, re

rows = list(csv.DictReader(open('raw.csv')))
addresses = sorted({r['pc'] for r in rows if r['image']=='profile'})
trace = subprocess.check_output(['addr2line','-aifCe','./profile'],
                                input='\n'.join(addresses)+'\n',text=True)
by_pc = defaultdict(list)
for line in trace.splitlines():
    if re.fullmatch('0x[0-9a-fA-F]+',line):
        pc = int(line,16)
    else:
        by_pc[pc].append(line)
counts=defaultdict(Counter)
lines=defaultdict(Counter)
for row in rows:
    op=row['fixture'],row['mode']
    n=int(row['samples'])
    if row['image']!='profile':
        label = row['image']
        site = row['symbol'] or row['pc']
    else:
        stack=by_pc[int(row['pc'],16)]
        for fn, loc in zip(stack[::2],stack[1::2]):
            if 'webcpp/bencode/' in loc:
                label = loc.split('webcpp/bencode/')[-1].split(':')[0]
                site = loc.split('webcpp/bencode/')[-1].split(' ')[0]
                break
        else:
            site = Path(stack[1]).name.split(' ')[0]
            label = site.split(':')[0]
    counts[op][label]+=n
    lines[op][site]+=n
with open('summary.csv','w') as out:
    writer=csv.writer(out,lineterminator='\n')
    writer.writerow(['fixture','mode','attribution','samples','total','percent'])
    for op, samples in counts.items():
        total=sum(samples.values())
        for src, n in samples.most_common():
            writer.writerow([*op,src,n,total,round(100*n/total,2)])
        print(*op,total,'samples')
        print(samples.most_common(12))
        print(lines[op].most_common(12))
assert len(counts)==6
with open('sites.csv','w') as out:
    writer=csv.writer(out,lineterminator='\n')
    writer.writerow(['fixture','mode','site','samples','total','percent'])
    for op, samples in lines.items():
        total=sum(samples.values())
        assert total==3000
        for src, n in samples.most_common():
            writer.writerow([*op,src,n,total,round(100*n/total,2)])
