"""Convert raw CSV from bench.cpp into medians and inclusive quartiles."""
import csv
import statistics
import sys
from collections import defaultdict

groups = defaultdict(list)
for row in csv.DictReader(sys.stdin):
    groups[int(row['n']), row['container'], row['case']].append(
        int(row['nanoseconds']) / int(row['operations']))
writer = csv.writer(sys.stdout, lineterminator='\n')
writer.writerow(['n','container','case','samples','q1_ns','median_ns','q3_ns'])
for key, samples in sorted(groups.items()):
    values = statistics.quantiles(samples, n=4, method='inclusive')
    writer.writerow([*key, len(samples), *(f'{v:.3f}' for v in values)])
