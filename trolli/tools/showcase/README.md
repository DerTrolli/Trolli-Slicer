# Showcase: how fast is Trolli Slicer, setting by setting and against other slicers

Everything runs on the build server in `~/lab/build/snapmaker-orca/show`, one program at a time. `make.py` and `list.py` come from `../bench` and have to lie beside these files there.

| File | Does |
|---|---|
| `plates.py` | writes 661 test plates with Snapmaker's official 0.20 mm profile: one thing changed at a time (`a-`), base plates (`c-`), one of five Benchies different (`o-`), every setting (`s-`), difficult projects (`t-`) |
| `run.py` | slices them with the original and 0.5.2 in turns, writes `results.db` |
| `grid.py`, `setup.sh`, `curaset.py` | the 36 projects for all six slicers and the matched settings |
| `grid_run.py` | polygons x copies x kind of print x cores, all six slicers, writes `grid.db` |
| `peek.py` | looks inside every slicer while it works: log lines on one clock, memory, CPU and threads every 20 ms, into `peek/` (`stamp.cpp` puts times into OrcaSlicer's log); started by `after.sh` when `go.sh` is through |
| `go.sh` | the whole series in order; finished runs are skipped, so it can be started again |
| `same.py` | compares the G-code of 0.5.0 (before the speed work) and 0.5.2, and the printed filament per line type where lines moved |
| `export.py`, `build.py`, `page.html` | turn the results into the interactive page |

## Why the timing runs go one after another

Measured on 2026-12-27 (8 real cores, 16 threads; five bunnies, seconds alone and side by side):

| Side by side | Trolli | OrcaSlicer | PrusaSlicer |
|---|---|---|---|
| 8 x 1 core | 6.95 -> 7.87 (+13 %) | 12.98 -> 15.1 (+16 %) | 22.9 -> 25.9 (+13 %) |
| 2 x 4 cores | 2.42 -> 2.65 (+10 %) | 4.46 -> 5.34 (+20 %) | 7.06 -> 7.3 to 7.8 (+3 to 11 %) |
| 3 x 4 cores (shared real cores) | 2.42 -> 4.72 (+95 %) | | 7.06 -> 8.7 and 9.8 |
| 8 + 4 cores (shared real cores) | 1.75 -> 2.30 (+31 %) | | 7.06 -> 7.8 |

So only checks without times run side by side. To save time, the second round leaves out runs that took more than 20 s, except the one with 8 cores that keeps the G-code: two runs of that length differ by 0.6 % (at most 3.2 %, 14 pairs).

Results of 2026-12-28: `trolli/docs/performance/COMPARISON-0.5.2.md`.
