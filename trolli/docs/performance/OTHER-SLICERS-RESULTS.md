# Why are other slicers sometimes faster? Results

Recorded on 2026-12-27 and 28: 36 projects x 6 slicers x 1 and 8 cores = 432 runs, with logs and memory curves (plan: [OTHER-SLICERS-PLAN.md](OTHER-SLICERS-PLAN.md)). The versions are the ones of [COMPARISON-0.5.2.md](COMPARISON-0.5.2.md); "Trolli" is 0.5.2.

## Where the time goes: one model, 1 core, seconds

| | Trolli 0.5.2 | OrcaSlicer | PrusaSlicer |
|---|---|---|---|
| **53,000 triangles**, walls | 1.12 | 0.64 | 0.65 |
| top/bottom search | 0.41 | 0.24 | 0.30 |
| vertical shells | 0.61 | 0.50 | 0.58 |
| infill | 1.29 | 1.10 | 1.02 |
| all | 5.75 | 5.59 | 4.62 |
| **835,000 triangles**, cutting into layers | 1.12 | 0.74 | 0.99 |
| walls | 3.31 | 2.54 | 1.45 |
| top/bottom search | 1.46 | 0.90 | 0.71 |
| vertical shells | 1.37 | 1.19 | 1.13 |
| infill | 1.87 | 1.59 | 1.46 |
| all | 14.35 | 12.81 | 9.47 |

One run each. With several copies of a model Trolli Slicer is the fastest and smallest of all six.

## Causes

1. **More points.** PrusaSlicer simplifies the outlines of the layers to 0.0125 mm, Bambu Studio, OrcaSlicer and this fork to 0.0025 mm. Every later step has more points to go through. Coarser outlines would change the G-code, so that is at most an option.
2. **The polygon library** (Clipper 1) takes about 60 % of the time with 835,000 triangles.
3. **Work done twice.** Outlines of the layer below for three line widths although only one is read, outlines for the top/bottom search made twice per layer, an expensive test before a cheap one in the check "does this need supports?".

## Changes for 0.5.3

Each change is measured alone against the one before, and has to give the same G-code in the whole test series. The numbers follow when the measurements are done.

| Change | Same G-code |
|---|---|
| Polygon library: one walk per step instead of several, crossings sorted in an array, repeated points found with a table | yes, 112 of 113 projects; the last one has random walls and is different every time. Also 280,000 random shapes (`trolli/tools/tests/clipper`) |
| Walls: outline of the layer below once | being checked |
| Support check: sizes first | being checked |
| Top/bottom search: outlines grown once | being checked |

**Old bug found on the way:** with two level edges in a row that change direction, the polygon library read places that were never set, and could crash or invent points. OrcaSlicer's copy has the same code. Fixed.

Open: loading of big files (Cura needs half the time with 3.4 million triangles), "Smoother slopes" on one core, memory of the program itself (78 of 173 MB).
