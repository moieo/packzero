#!/usr/bin/env python3
"""Merge repeated benchmark runs into median CSV and metadata."""
import csv
import statistics
import sys
from pathlib import Path

out_csv = Path(sys.argv[1])
meta_txt = Path(sys.argv[2])
runs = [Path(p) for p in sys.argv[3:]]
data = {}
order = []
meta = []
for idx, path in enumerate(runs):
    for line in path.read_text().splitlines():
        parts = line.split(',')
        if len(parts) == 5 and parts[0] not in ('RESULT_HEADER',):
            try:
                float(parts[2])
            except ValueError:
                pass
            else:
                key = (parts[0], parts[1])
                if key not in data:
                    data[key] = []
                    order.append(key)
                data[key].append((float(parts[2]), float(parts[3]), float(parts[4])))
                continue
        if idx == 0 and parts[0] in ('INFO', 'VALIDATION', 'MEM', 'LAYOUT'):
            if not line.startswith('MEM'):
                meta.append(line)
with out_csv.open('w', newline='') as f:
    w = csv.writer(f)
    w.writerow(['library', 'scenario', 'ns_per_op_median', 'ops_per_sec_median', 'mb_per_sec_median'])
    for key in order:
        vals = data[key]
        w.writerow([key[0], key[1],
                    f'{statistics.median(v[0] for v in vals):.3f}',
                    f'{statistics.median(v[1] for v in vals):.1f}',
                    f'{statistics.median(v[2] for v in vals):.2f}'])
meta_txt.write_text('\n'.join(meta) + '\n')
