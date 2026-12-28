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

Each change is measured alone against the one before (8 cores, middle of three runs, `trolli/tools/profile/chain.sh`) and gives the same G-code in 112 of 113 projects every time; the last one has random walls and is different in every run. Seven more projects of the series are refused by every version.

| Change | 53,000 triangles | 835,000 | 3.4 million | Four Benchies |
|---|---|---|---|---|
| Start (0.5.2 with the new top/bottom options) | 1.20 s | 3.89 s | 9.60 s | 7.49 s |
| Polygon library: one walk per step instead of several, crossings sorted in an array, repeated points found with a table | -7.2 % | -8.7 % | -5.1 % | -2.6 % |
| Walls: outline of the layer below once instead of three times | -1.8 % | -3.6 % | -2.8 % | +0.6 % |
| Support check: sizes first, the expensive test last | -1.7 % | -1.8 % | -1.7 % | -0.5 % |
| Loading: points and triangles read directly, not by the XML parser | -5.2 % | -21.7 % | -32.2 % | -2.4 % |
| Loading: unpacked on a second core meanwhile, checksum eight bytes at a time | -1.9 % | -7.2 % | -12.7 % | +2.7 % |
| Seam: the model is simplified faster and with half the memory | -2.4 % | -3.4 % | -9.9 % | +1.8 % |
| Seam: the part that only needs the model runs while slicing | -2.5 % | -4.5 % | -10.2 % | -1.0 % |
| Loading: convex hull and figures of the model at the same time | 0 | -2.0 % | -5.5 % | -0.6 % |
| Seam part only after the cutting (memory) | +2.0 % | +0.1 % | +0.6 % | -0.7 % |
| Cutting: compact edge numbers on all cores, model not copied | -0.2 % | -1.6 % | -2.8 % | -1.4 % |
| Freed memory goes back to the system (Linux only) | -0.2 % | +0.1 % | +2.7 % | -0.9 % |

The last one is for the memory: 588 -> 505 MB with 3.4 million triangles, 337 -> 294 MB with 835,000, 548 -> 523 MB with four Benchies.

Differences below about 2 % are within the spread of the runs.

Separate checks: 280,000 random shapes for the polygon library (`trolli/tools/tests/clipper`), 60,000 files (18,000 of them damaged) for the reader, 2,000 meshes each for neighbours and edge numbers and 400 for the simplification (`trolli/tools/tests/edgetest`).

Tried and taken out again: outlines for the top/bottom search grown once per layer. Same G-code, but at most 0.5 % faster.

**Old bugs found on the way**
- With two level edges in a row that change direction, the polygon library read places that were never set, and could crash or invent points. OrcaSlicer's copy has the same code. Fixed.
- In models with doubled or turned triangles several cores wrote the neighbours of a triangle at the same time. The seam could be somewhere else each time the same model was sliced. Now it is always what a single core gives.

**"Smoother slopes" (off by default):** the heights along the slopes are now worked out once per line instead of up to three times, and on all cores. Same G-code. Seconds before and after, 8 cores:

| Project (set `development` of the test kit) | Before | After |
|---|---|---|
| s-zaa_enabled-1 (set `showcase`) | 15.5 | 7.7 |
| zshift-v-wallzaa | 13.7 | 8.8 |
| zshift-r2-shapes-iron | 2.48 | 1.35 |
| zshift-shapes-classic | 2.41 | 1.27 |

Projects without the switch: 0 to 2.5 % faster, within the spread.

Open: memory of the program itself (about 80 MB).
