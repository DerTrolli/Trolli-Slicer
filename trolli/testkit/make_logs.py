#!/usr/bin/env python3
"""make_logs.py <lab folder> <output folder>: all raw logs of the series as one ZIP (the logs are packed already, so they are only put together)."""
import os, sys, zipfile
R, O = map(os.path.abspath, sys.argv[1:3]); n = 0
with zipfile.ZipFile(O + '/trolli-testlogs.zip', 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    for a, b in (('show/logs', 'logs-0.5.2'), ('show53/logs', 'logs-0.5.3'), ('show/peek', 'inside-every-slicer'), ('flame/step', 'steps-of-0.5.3')):
        for d, _, F in os.walk(R + '/' + a):
            if a == 'flame/step' and d != R + '/' + a: continue      # only the notes, not the G-code
            for f in F:
                p = os.path.join(d, f); n += 1
                z.write(p, 'trolli-testlogs/%s/%s' % (b, os.path.relpath(p, R + '/' + a)), zipfile.ZIP_STORED if f.endswith('.gz') else zipfile.ZIP_DEFLATED)
    z.writestr('trolli-testlogs/README.md', '''# Raw logs of the speed tests
- `logs-0.5.2/`: what each program wrote while slicing. `timed`, `cores1` to `cores16`, `same`: Trolli Slicer 0.5.2, 0.5.0 and Snapmaker Orca 2.4.3 (`<project>-<version>-r<round>`); `grid`: all six slicers (`<project>-<slicer>-<cores>-r<round>`)
- `logs-0.5.3/`: the same for 0.5.3
- `inside-every-slicer/`: log with a clock, and memory, CPU and threads every 20 ms (`use.tsv`); columns: see `trolli/tools/showcase/peek.py`
- `steps-of-0.5.3/`: notes on each single change of 0.5.3
The results as tables are in the test kit (`results/`).
''')
print(n, 'files', os.path.getsize(O + '/trolli-testlogs.zip') // 10**6, 'MB')
