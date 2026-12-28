# Speed comparison of 0.5.2 (27 and 28 December 2026)

697 test files, 4,993 slicing runs on the build server (Core i9-9880H, 8 cores, 32 GB), one program at a time, without a window. The interactive page is built from the same data (`trolli/tools/showcase`, `Slicer-speed-comparison.html`). Raw numbers: `comparison-0.5.2-results.db.gz` (Trolli Slicer, 0.5.0 and the original), `comparison-0.5.2-grid.db.gz` (six slicers).

## Against the other slicers

One bunny model in four polygon counts (53,000 to 3.4 million), 1, 5 or 25 copies, three kinds of print, 1, 2, 4 or 8 cores: 144 combinations. Numbers: how much less time and memory Trolli Slicer needs, middle value (smallest to largest). A minus means that Trolli Slicer needs more.

| Time | 1 copy | 5 copies | 25 copies |
|---|---|---|---|
| Snapmaker Orca 2.4.3 | 17 % (11 % to 24 %), 48 | 18 % (11 % to 31 %), 48 | 21 % (12 % to 41 %), 48 |
| OrcaSlicer 2.5.5 | 0 % (-18 % to 25 %), 48 | 35 % (20 % to 52 %), 48 | 69 % (61 % to 80 %), 48 |
| Bambu Studio 2.9.2 | 29 % (21 % to 40 %), 48 | 49 % (39 % to 62 %), 48 | 68 % (60 % to 76 %), 48 |
| PrusaSlicer 2.9.8 | -21 % (-55 % to 2 %), 48 | 63 % (51 % to 74 %), 48 | 84 % (73 % to 91 %), 43 |
| CuraEngine 5.14.1 | -15 % (-114 % to 48 %), 48 | 72 % (52 % to 93 %), 47 | 87 % (72 % to 97 %), 27 |

| Memory | 1 copy | 5 copies | 25 copies |
|---|---|---|---|
| Snapmaker Orca 2.4.3 | 14 % (0 % to 62 %), 48 | 21 % (2 % to 56 %), 48 | 27 % (10 % to 39 %), 48 |
| OrcaSlicer 2.5.5 | 46 % (34 % to 63 %), 48 | 54 % (39 % to 67 %), 48 | 64 % (42 % to 73 %), 48 |
| Bambu Studio 2.9.2 | 41 % (3 % to 62 %), 48 | 67 % (52 % to 81 %), 48 | 80 % (69 % to 87 %), 48 |
| PrusaSlicer 2.9.8 | -9 % (-29 % to 36 %), 48 | 30 % (3 % to 62 %), 48 | 51 % (17 % to 70 %), 43 |
| CuraEngine 5.14.1 | -40 % (-124 % to 39 %), 48 | 41 % (-63 % to 77 %), 47 | 55 % (17 % to 90 %), 27 |

The last number in each cell is the number of combinations that both could finish within 5 minutes. With several copies Trolli Slicer is the fastest in 96 of 96 combinations. With one copy it is the fastest in 0 of 48; the fastest there: PrusaSlicer 2.9.8 33, CuraEngine 5.14.1 15, OrcaSlicer 2.5.5 0, Bambu Studio 2.9.2 0.

## Against the original Snapmaker Orca 2.4.3

| Tests | Number | Less time | From | To |
|---|---|---|---|---|
| All | 641 | 34 % | 6 % | 76 % |
| One setting changed at a time, five Benchies | 411 | 34 % | 6 % | 39 % |
| 10 to 100 equal Benchies | 4 | 51 % | 41 % | 59 % |
| 0.9 to 4 million triangles | 5 | 34 % | 26 % | 39 % |
| Plates with 64 to 400 holes | 8 | 23 % | 17 % | 36 % |
| Difficult projects | 112 | 20 % | 7 % | 76 % |

Memory: 12 % less (from 11 % more to 53 % less). Slower than the original in none of the 641. All with the smallest savings: `s-interlocking_beam-0` 6 %, `t-sup-table-slim` 7 %, `t-vyper-plate` 7 %, `t-sup-table-strong` 8 %, `t-multi-beamoff` 9 %, `t-vyper-bunny` 11 %, `t-sup-bunny-slim` 12 %, `t-fill-dense` 12 %.

| Cores | 1 | 2 | 4 | 8 | 16 (with second threads) |
|---|---|---|---|---|---|
| Original, sum of 19 projects | 464 s | 285 s | 197 s | 158 s | 150 s |
| Trolli Slicer | 374 s | 218 s | 142 s | 107 s | 101 s |
| Less | 19 % | 23 % | 28 % | 32 % | 33 % |

## Is it still the same G-code?

657 projects sliced with 0.5.0 (before the speed work) and 0.5.2, compared line by line: 104 identical; 416 differ in the last digit of a few lines; 44 have some lines that start elsewhere, with the same amount of filament; in 66 only supports and brims differ, because they depended on chance before (fixed in 0.5.1); 2 with lightning infill (fixed in 0.5.2); 25 with fuzzy skin, random on purpose. All have the same number of layers. 4 projects cannot be sliced in any version because the changed setting contradicts another one.

## What to know about the numbers

- The fastest run counts. In 95 of 100 cases two runs of the same project differ by less than 4 %. Runs of the six slicers over 20 seconds were done once.
- 14 settings exist only in Trolli Slicer. The original ignores them, so these tests are not compared. 2 settings had no effect in our test (`adaptive_layer_height`, `overhang_totally_speed`) and are left out.
- PrusaSlicer crashes with supports, several copies and 843,000 polygons or more, after its G-code file is complete, while it reports a conflict between two objects. The files are whole, so the times count.
- OrcaSlicer uses 3 to 7 % less filament with the same settings: less solid infill inside; walls and sparse infill are the same.
- Cura: only the engine, without the program around it.

## Leads for the next version

- `zaa_enabled` (smoother slopes, only ours) makes the test project take 8 times as long: 15 of 16 seconds are spent while the G-code is written, on one core.
- One model: PrusaSlicer, Cura and with few cores OrcaSlicer are faster. See `OTHER-SLICERS-PLAN.md`.
