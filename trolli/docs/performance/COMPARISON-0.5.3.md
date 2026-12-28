# Speed comparison of 0.5.3 (28 December 2026)

The same 144 combinations as in [COMPARISON-0.5.2.md](COMPARISON-0.5.2.md): one bunny model in four triangle counts, 1, 5 or 25 copies, three kinds of print, 1, 2, 4 or 8 cores, on the build server (Core i9-9880H, 8 cores, 32 GB), one program at a time, without a window. Tables: `trolli/tools/showcase/report.py`. Raw numbers: `comparison-0.5.3-grid.db.gz` (new), `comparison-0.5.2-grid.db.gz` (the other slicers).

**Is that comparable?** The other slicers were not run again. As a check, 0.5.2 was run again with 1 and 8 cores in 72 combinations: on average 0.4 % less time and 1.7 % less memory than in the first series. The code measured is the one of 0.5.3 before the last change (smoother slopes, off in all of these tests).

**Same G-code?** In all 72 combinations that both versions sliced in this series, 0.5.3 wrote exactly the same G-code as 0.5.2.

## One model, normal print, 8 cores

| One model, 8 cores | 53,000 | 211,000 | 843,000 | 3.4 million |
|---|---|---|---|---|
| **Trolli Slicer 0.5.3** | 0.92 s, 174 MB | 1.34 s, 217 MB | 2.08 s, 290 MB | 3.64 s, 502 MB |
| Trolli Slicer 0.5.2 | 1.13 s, 175 MB | 1.84 s, 234 MB | 3.64 s, 325 MB | 8.87 s, 593 MB |
| Snapmaker Orca 2.4.3 | 1.42 s, 179 MB | 2.32 s, 252 MB | 4.70 s, 385 MB | 11.74 s, 1233 MB |
| OrcaSlicer 2.5.5 | 1.45 s, 314 MB | 2.16 s, 368 MB | 4.29 s, 491 MB | 11.53 s, 1259 MB |
| Bambu Studio 2.9.2 | 1.70 s, 247 MB | 2.72 s, 310 MB | 5.27 s, 397 MB | 13.37 s, 1248 MB |
| PrusaSlicer 2.9.8 | 1.03 s, 143 MB | 1.63 s, 198 MB | 3.16 s, 255 MB | 8.40 s, 726 MB |
| CuraEngine 5.14.1 | 0.84 s, 97 MB | 1.41 s, 141 MB | 2.33 s, 222 MB | 4.15 s, 769 MB |

## All combinations

How much less Trolli Slicer 0.5.3 needs, middle value (smallest to largest), number of combinations that both could finish within 5 minutes. A minus means that it needs more.

| Time | 1 copy | 5 copies | 25 copies |
|---|---|---|---|
| Trolli Slicer 0.5.2 | 27 % (15 % to 59 %), 48 | 22 % (9 % to 51 %), 48 | 11 % (3 % to 28 %), 48 |
| Snapmaker Orca 2.4.3 | 39 % (25 % to 69 %), 48 | 34 % (23 % to 65 %), 48 | 29 % (17 % to 57 %), 48 |
| OrcaSlicer 2.5.5 | 28 % (7 % to 68 %), 48 | 48 % (37 % to 76 %), 48 | 73 % (63 % to 86 %), 48 |
| Bambu Studio 2.9.2 | 48 % (35 % to 73 %), 48 | 61 % (53 % to 78 %), 48 | 72 % (65 % to 83 %), 48 |
| PrusaSlicer 2.9.8 | 10 % (-9 % to 57 %), 48 | 72 % (60 % to 79 %), 48 | 86 % (74 % to 92 %), 43 |
| CuraEngine 5.14.1 | 15 % (-23 % to 62 %), 48 | 79 % (56 % to 94 %), 47 | 88 % (72 % to 97 %), 27 |

| Memory | 1 copy | 5 copies | 25 copies |
|---|---|---|---|
| Trolli Slicer 0.5.2 | 7 % (-3 % to 26 %), 48 | 5 % (-14 % to 19 %), 48 | 9 % (-5 % to 25 %), 48 |
| Snapmaker Orca 2.4.3 | 19 % (-1 % to 66 %), 48 | 24 % (-1 % to 64 %), 48 | 35 % (25 % to 42 %), 48 |
| OrcaSlicer 2.5.5 | 49 % (36 % to 67 %), 48 | 56 % (45 % to 67 %), 48 | 67 % (52 % to 73 %), 48 |
| Bambu Studio 2.9.2 | 46 % (9 % to 66 %), 48 | 68 % (57 % to 80 %), 48 | 82 % (75 % to 87 %), 48 |
| PrusaSlicer 2.9.8 | -3 % (-26 % to 42 %), 48 | 32 % (0 % to 67 %), 48 | 53 % (30 % to 73 %), 43 |
| CuraEngine 5.14.1 | -29 % (-123 % to 45 %), 48 | 45 % (-64 % to 81 %), 47 | 56 % (13 % to 91 %), 27 |

## Where it is the best

| | Trolli Slicer 0.5.3 | 0.5.2 | Otherwise |
|---|---|---|---|
| Fastest, one copy | 33 of 48 | 0 of 48 | PrusaSlicer 11, Cura 4 |
| Fastest, 5 or 25 copies | 96 of 96 | 96 of 96 | |
| Least memory, one copy | 12 of 48 | | Cura 32, PrusaSlicer 4 |
| Least memory, 5 or 25 copies | 91 of 96 | | Cura 5 |

Where another one is faster, it is mostly with one small model: Cura up to 23 % (53,000 triangles, strong print, 8 cores), PrusaSlicer up to 9 % (843,000 triangles, strong print, 1 core). PrusaSlicer works with coarser outlines (0.0125 instead of 0.0025 mm). Of Cura only the engine was measured, without the program around it.

## About the memory numbers

The highest memory use of the same program with the same project differs from run to run, because it depends on which steps happen to overlap: five small models on one core took 219 to 273 MB in 22 runs of eleven versions, and the strong print 500 to 650 MB in 30 runs of six versions. The smallest of one or two runs counts here, so single differences below about 15 % mean little.
