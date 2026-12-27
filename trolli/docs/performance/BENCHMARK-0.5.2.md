# 145 difficult projects: 0.5.0, 0.5.1 and 0.5.2

Measured on 2026-12-27 on the laptop server (Core i9-9880H, 8 cores, no graphics card), without the window. Every project was sliced at least twice with every version; the fastest run counts. All raw values: [benchmark-0.5.2.db](benchmark-0.5.2.db) (SQLite: `tests`, `runs`, `steps`, `compared`; the version `original` is Snapmaker Orca 2.4.3, `0.5.2pkg` the finished package) and [benchmark-0.5.2.csv](benchmark-0.5.2.csv). The scripts are in `trolli/tools/bench/`.

The 0.5.2 column was measured a few hours after the other two, on a server that was a little slower by then. Six infill tests, one with adaptive layers and one with a modifier were therefore repeated with 0.5.1 and 0.5.2 in turns: the difference was 0 to 1 %. So the infill and support tests, where 0.5.2 looks a little slower, are really the same.

## Time

138 projects that all three versions can slice. Sum of the fastest runs.

| Group | Tests | 0.5.0 | 0.5.1 | 0.5.2 | Less than 0.5.0 |
|---|---|---|---|---|---|
| Anycubic Vyper | 5 | 36 s | 33 s | 34 s | 7 % |
| Everything at once | 2 | 31 s | 21 s | 22 s | 28 % |
| Fuzzy skin | 9 | 46 s | 41 s | 42 s | 9 % |
| Infill pattern | 31 | 193 s | 173 s | 182 s | 6 % |
| Layer height | 6 | 28 s | 21 s | 20 s | 27 % |
| Many copies | 9 | 796 s | 499 s | 285 s | 64 % |
| Mechanical parts | 14 | 286 s | 146 s | 106 s | 63 % |
| Rotation | 6 | 20 s | 15 s | 15 s | 27 % |
| Several materials | 9 | 29 s | 26 s | 26 s | 9 % |
| Size, gradient | 6 | 56 s | 33 s | 32 s | 43 % |
| Size, one color | 6 | 32 s | 28 s | 27 s | 14 % |
| Supports | 20 | 130 s | 108 s | 110 s | 15 % |
| Very detailed | 3 | 150 s | 69 s | 65 s | 57 % |
| Walls and seams | 12 | 43 s | 31 s | 30 s | 30 % |
| **All** | 138 | 1877 s | 1243 s | 997 s | 47 % |

## Compared with the original

22 projects without gradients, because the original has none. The original Snapmaker Orca 2.4.3 and the finished 0.5.2 package were run in turns, twice each, on the same server. The original had been measured twice more shortly before; the fastest run counts.

| Test | Snapmaker Orca 2.4.3 | Trolli Slicer 0.5.2 | Less time | Memory |
|---|---|---|---|---|
| t-size-1 | 2.0 s | 1.6 s | 21 % | 207 → 195 MB |
| t-size-4 | 8.6 s | 7.0 s | 19 % | 489 → 419 MB |
| t-sizes-mix | 12.1 s | 9.7 s | 20 % | 591 → 460 MB |
| t-layer-0.12 | 3.8 s | 3.0 s | 22 % | 302 → 285 MB |
| t-wall-classic | 2.8 s | 1.7 s | 40 % | 244 → 212 MB |
| t-wall-arachne | 3.6 s | 2.4 s | 33 % | 268 → 238 MB |
| t-fill-cubic | 5.6 s | 4.8 s | 14 % | 332 → 301 MB |
| t-fill-gyroid | 7.0 s | 6.3 s | 10 % | 580 → 509 MB |
| t-sup-bunny-grid | 5.0 s | 4.5 s | 12 % | 299 → 275 MB |
| t-sup-bunny-strong | 11.4 s | 10.3 s | 10 % | 579 → 528 MB |
| t-sup-bunny-organic | 6.5 s | 5.6 s | 14 % | 472 → 457 MB |
| t-multi-stripes | 9.2 s | 7.9 s | 14 % | 450 → 416 MB |
| t-mech-plate | 27.8 s | 18.9 s | 32 % | 881 → 819 MB |
| t-mech-helical | 7.6 s | 2.3 s | 70 % | 261 → 237 MB |
| t-mech-lattice | 6.4 s | 4.6 s | 28 % | 376 → 308 MB |
| t-mech-tower | 4.0 s | 2.7 s | 34 % | 241 → 208 MB |
| t-mech-gears9 | 27.1 s | 12.3 s | 55 % | 813 → 663 MB |
| t-detail-ball | 16.7 s | 14.5 s | 13 % | 782 → 680 MB |
| t-vyper-benchy | 2.6 s | 2.2 s | 17 % | 268 → 256 MB |
| q-s1 | 2.1 s | 1.6 s | 21 % | 198 → 188 MB |
| q-s10 | 5.3 s | 3.2 s | 39 % | 470 → 381 MB |
| q-s100 | 44.5 s | 20.0 s | 55 % | 2983 → 2226 MB |
| **All 22** | 222 s | 147 s | 34 % | 12.1 → 10.3 GB |

The G-code of the two is not the same on purpose: Trolli Slicer has other fixes and shorter ways. The original is also not always the same as itself: of 31 projects sliced two to four times, 8 gave different files (among them simple ones in one color). 0.5.2 gave the same file every time in the 22 projects above.

## One, ten and a hundred Benchies

| Plate | 0.5.0 | 0.5.1 | 0.5.2 |
|---|---|---|---|
| 1 Benchy, one color | 2.0 s | 1.7 s | 1.6 s |
| 10 equal ones | 5.2 s | 4.5 s | 3.2 s |
| 100 equal ones | 44.7 s | 40.0 s | 20.0 s |
| 1 Benchy with a gradient | 4.0 s | 2.2 s | 2.1 s |
| 10 equal ones with a gradient | 17.3 s | 8.1 s | 5.7 s |
| 100 equal ones with a gradient | 211.5 s | 124.1 s | 48.1 s |
| 10 equal ones in one color, loaded from ten separate files (`q-d10`) | 15.9 s | 10.2 s | 10.1 s |
| 10 different ones: 3 in one color each, 7 with their own gradient (`q-m10`) | 29.9 s | 16.4 s | 14.9 s |
| 100 different ones: 3 in one color each, 97 with their own gradient (`q-m100`) | 465.9 s | 291.6 s | 179.5 s |

Equal models (same mesh, same turn, same settings and colors) are cut into layers only once. Only writing the G-code, the brim and the check for collisions are done for every copy. Models that differ in anything, even only in the color, are sliced one by one. Equal models from separate files are not recognised as equal either: ten of them take 10.1 instead of 3.2 s. So copy a model inside the slicer instead of loading its file again.

## Where the time goes

Sum over the same 138 projects.

| Step | 0.5.0 | 0.5.1 | 0.5.2 | Less than 0.5.0 |
|---|---|---|---|---|
| load | 92 s | 79 s | 36 s | 60 % |
| cut into layers | 108 s | 44 s | 44 s | 59 % |
| walls | 213 s | 214 s | 221 s | -3 % |
| infill | 212 s | 197 s | 208 s | 2 % |
| bridges | 19 s | 18 s | 19 s | 3 % |
| supports | 162 s | 100 s | 102 s | 37 % |
| tower and brim | 37 s | 34 s | 14 s | 61 % |
| seams and G-code | 1030 s | 553 s | 348 s | 66 % |
| end | 3 s | 3 s | 3 s | 13 % |

## Memory

Sum of the highest memory use of each project.

| Group | Tests | 0.5.0 | 0.5.1 | 0.5.2 | Less than 0.5.0 |
|---|---|---|---|---|---|
| Anycubic Vyper | 5 | 2778 MB | 2440 MB | 2394 MB | 14 % |
| Everything at once | 2 | 1911 MB | 1571 MB | 1566 MB | 18 % |
| Fuzzy skin | 9 | 3324 MB | 2910 MB | 2832 MB | 15 % |
| Infill pattern | 31 | 13390 MB | 11595 MB | 11422 MB | 15 % |
| Layer height | 6 | 1870 MB | 1688 MB | 1660 MB | 11 % |
| Many copies | 9 | 23781 MB | 18393 MB | 17859 MB | 25 % |
| Mechanical parts | 14 | 6880 MB | 6032 MB | 5953 MB | 13 % |
| Rotation | 6 | 1710 MB | 1502 MB | 1486 MB | 13 % |
| Several materials | 9 | 2042 MB | 1881 MB | 1812 MB | 11 % |
| Size, gradient | 6 | 2631 MB | 2185 MB | 2154 MB | 18 % |
| Size, one color | 6 | 2219 MB | 1864 MB | 1840 MB | 17 % |
| Supports | 20 | 8367 MB | 8034 MB | 7928 MB | 5 % |
| Very detailed | 3 | 2816 MB | 2514 MB | 2430 MB | 14 % |
| Walls and seams | 12 | 3427 MB | 2891 MB | 2832 MB | 17 % |
| **All** | 138 | 77146 MB | 65500 MB | 64168 MB | 17 % |

## Is the G-code the same?

Everything is compared, commands and comments, except the date, the estimated times and internal object numbers.

| G-code 0.5.0 and 0.5.1 | Tests |
|---|---|
| identical | 106 |
| supports or brim | 10 |
| random on purpose (fuzzy skin) | 10 |
| supports or brim (random in 0.5.0) | 10 |
| no G-code | 7 |
| lightning infill (random before 0.5.2) | 2 |

| G-code 0.5.1 and 0.5.2 | Tests |
|---|---|
| identical | 63 |
| last digit | 58 |
| random on purpose (fuzzy skin) | 10 |
| only 0.5.2 finishes | 5 |
| some inner walls start elsewhere | 5 |
| lightning infill (random before 0.5.2) | 2 |
| no G-code | 2 |

- **Supports or brim:** every line of the model itself is the same. The reasons are in the changelog of 0.5.1.
- **Fuzzy skin** is random on purpose. With fixed random numbers on one core 0.5.0 and 0.5.1 give the same G-code in all nine fuzzy tests; in `t-all-bunny` only lines of the support interface differ. 0.5.2 differs from 0.5.1 only in the last digit.
- **Lightning infill** was different each time in 0.5.0 and 0.5.1. In 0.5.2 it is always the same.
- **Last digit:** a few lines in the file differ by at most 0.002 mm, from the repair of the inner seams.
- **Inner walls:** on walls that fold back on themselves the inner wall starts somewhere else. It is the same wall with the same amount of filament.
- **Only 0.5.2 finishes:** with these five projects, the older versions never came to an end (see the changelog of 0.5.2).
- **No G-code:** two mistakes in the tests themselves (`t-detail-ball2`, `t-multi-byobject`).
- The speed changes of 0.5.2 alone, without its repairs, change nothing: same G-code in all projects compared.

## Where more could be saved

Not done. From the measurements and from open changes for OrcaSlicer:

- Gradients: cutting the lines at the color borders is still the largest part of gradient plates.
- Run the steps of different models side by side (OrcaSlicer PR 17335, up to 24 % there).
- Very detailed models and pictures in relief (OrcaSlicer PR 16741, up to twice as fast there), plates with thousands of parts (PR 16733).
- Equal models with other colors could share cutting and walls. Equal models loaded from separate files could be recognised (about 10 to 3 s for ten Benchies).
- With 100 copies, the brim and the check for collisions take 1.6 to 3.4 s, and more than twice as long with twice as many.
- Placing seams runs on one core. On a model with many painted patches that is 18 % of the time.

## All tests

`q-` tests: s = one color, g = gradient, d = one color but separate files, m = all different; the number is the number of models. "-" means no G-code.

| Test | Objects | Triangles | 0.5.0 | 0.5.1 | 0.5.2 | Less than 0.5.0 | G-code 0.5.0 = 0.5.1 | G-code 0.5.1 = 0.5.2 |
|---|---|---|---|---|---|---|---|---|
| t-vyper-benchy | 1 | 225,154 | 2.58 s | 2.19 s | 2.20 s | 15 % | identical | identical |
| t-vyper-bunny | 1 | 52,716 | 5.19 s | 4.79 s | 4.83 s | 7 % | identical | identical |
| t-vyper-figure | 1 | 52,716 | 6.37 s | 5.61 s | 5.92 s | 7 % | supports or brim | identical |
| t-vyper-scarf | 1 | 12,234 | 2.62 s | 1.97 s | 2.00 s | 24 % | identical | identical |
| t-vyper-plate | 1 | 37,632 | 19.51 s | 18.33 s | 18.63 s | 5 % | identical | identical |
| t-all-bunny | 1 | 52,716 | 21.21 s | 14.66 s | 15.43 s | 27 % | random on purpose (fuzzy skin) | random on purpose (fuzzy skin) |
| t-all-plate | 7 | 388,738 | - | - | 39.21 s |  | no G-code | only 0.5.2 finishes |
| t-all-figure | 1 | 52,716 | 9.95 s | 6.81 s | 7.00 s | 30 % | supports or brim | last digit (up to 0.001 mm) |
| t-fuzzy-classic | 1 | 52,716 | 5.48 s | 5.02 s | 5.04 s | 8 % | random on purpose (fuzzy skin) | random on purpose (fuzzy skin) |
| t-fuzzy-perlin | 1 | 52,716 | 5.59 s | 5.09 s | 5.40 s | 3 % | random on purpose (fuzzy skin) | random on purpose (fuzzy skin) |
| t-fuzzy-billow | 1 | 52,716 | 5.63 s | 5.21 s | 5.42 s | 4 % | random on purpose (fuzzy skin) | random on purpose (fuzzy skin) |
| t-fuzzy-ridgedmulti | 1 | 52,716 | 5.69 s | 5.18 s | 5.44 s | 4 % | random on purpose (fuzzy skin) | random on purpose (fuzzy skin) |
| t-fuzzy-voronoi | 1 | 52,716 | 6.05 s | 5.21 s | 5.61 s | 7 % | random on purpose (fuzzy skin) | random on purpose (fuzzy skin) |
| t-fuzzy-allwalls | 1 | 225,154 | 3.06 s | 2.62 s | 2.57 s | 16 % | random on purpose (fuzzy skin) | random on purpose (fuzzy skin) |
| t-fuzzy-arachne | 1 | 225,154 | 2.91 s | 2.46 s | 2.45 s | 16 % | random on purpose (fuzzy skin) | random on purpose (fuzzy skin) |
| t-fuzzy-painted | 1 | 52,716 | 7.66 s | 7.59 s | 7.91 s | -3 % | random on purpose (fuzzy skin) | random on purpose (fuzzy skin) |
| t-fuzzy-gradient | 1 | 225,154 | 4.00 s | 2.37 s | 2.24 s | 44 % | random on purpose (fuzzy skin) | random on purpose (fuzzy skin) |
| t-fill-zigzag | 1 | 52,716 | 5.11 s | 4.69 s | 5.08 s | 1 % | identical | identical |
| t-fill-crosszag | 1 | 52,716 | 5.24 s | 4.76 s | 5.13 s | 2 % | identical | identical |
| t-fill-line | 1 | 52,716 | 5.28 s | 4.78 s | 5.14 s | 3 % | identical | identical |
| t-fill-triangles | 1 | 52,716 | 5.45 s | 4.89 s | 5.26 s | 3 % | identical | identical |
| t-fill-tri-hexagon | 1 | 52,716 | 5.54 s | 5.00 s | 5.33 s | 4 % | identical | identical |
| t-fill-adaptivecubic | 1 | 52,716 | 5.32 s | 4.83 s | 5.15 s | 3 % | identical | identical |
| t-fill-quartercubic | 1 | 52,716 | 5.43 s | 4.94 s | 5.26 s | 3 % | identical | identical |
| t-fill-supportcubic | 1 | 52,716 | 5.18 s | 4.68 s | 5.08 s | 2 % | identical | identical |
| t-fill-lightning | 1 | 52,716 | 5.27 s | 4.80 s | 5.18 s | 2 % | lightning infill (random before 0.5.2) | lightning infill (random before 0.5.2) |
| t-fill-honeycomb | 1 | 52,716 | 6.62 s | 5.95 s | 6.26 s | 5 % | identical | identical |
| t-fill-3dhoneycomb | 1 | 52,716 | 5.97 s | 5.48 s | 5.71 s | 4 % | identical | identical |
| t-fill-lateral-honeycomb | 1 | 52,716 | 5.18 s | 4.73 s | 5.12 s | 1 % | identical | identical |
| t-fill-crosshatch | 1 | 52,716 | 5.66 s | 5.18 s | 5.49 s | 3 % | identical | identical |
| t-fill-tpmsd | 1 | 52,716 | 8.97 s | 8.30 s | 8.54 s | 5 % | identical | identical |
| t-fill-tpmsfk | 1 | 52,716 | 16.91 s | 14.94 s | 15.13 s | 11 % | identical | identical |
| t-fill-gyroid | 1 | 52,716 | 6.85 s | 6.40 s | 6.67 s | 3 % | identical | identical |
| t-fill-concentric | 1 | 52,716 | 7.29 s | 6.53 s | 6.92 s | 5 % | identical | identical |
| t-fill-archimedeanchords | 1 | 52,716 | 7.86 s | 7.24 s | 7.40 s | 6 % | identical | identical |
| t-fill-octagramspiral | 1 | 52,716 | 5.33 s | 4.92 s | 5.25 s | 2 % | identical | identical |
| t-fill-dense | 1 | 52,716 | 15.75 s | 14.50 s | 14.67 s | 7 % | identical | identical |
| t-fill-solid | 1 | 52,716 | 3.35 s | 2.92 s | 2.92 s | 13 % | identical | last digit (up to 0.001 mm) |
| t-fill-iron | 1 | 52,716 | 5.30 s | 4.83 s | 5.20 s | 2 % | identical | identical |
| t-fill-combine | 1 | 52,716 | 5.25 s | 4.73 s | 5.11 s | 3 % | identical | identical |
| t-fill-ggyroid | 1 | 52,716 | 4.04 s | 2.97 s | 3.06 s | 24 % | identical | identical |
| t-fill-gadaptivecubic | 1 | 52,716 | 3.83 s | 2.74 s | 2.86 s | 25 % | identical | identical |
| t-fill-glightning | 1 | 52,716 | 3.87 s | 2.80 s | 2.91 s | 25 % | lightning infill (random before 0.5.2) | lightning infill (random before 0.5.2) |
| t-fill-lockedzag | 1 | 52,716 | 5.29 s | 4.78 s | 5.15 s | 3 % | identical | identical |
| t-fill-grid | 1 | 52,716 | 5.43 s | 4.88 s | 5.24 s | 3 % | identical | identical |
| t-fill-cubic | 1 | 52,716 | 5.56 s | 5.01 s | 5.32 s | 4 % | identical | identical |
| t-fill-lateral-lattice | 1 | 52,716 | 5.29 s | 4.70 s | 5.11 s | 3 % | identical | identical |
| t-fill-hilbertcurve | 1 | 52,716 | 6.05 s | 5.39 s | 5.83 s | 4 % | identical | identical |
| t-layer-0.08 | 1 | 225,154 | 4.85 s | 3.99 s | 4.11 s | 15 % | identical | last digit (up to 0.001 mm) |
| t-layer-0.12 | 1 | 225,154 | 3.61 s | 3.03 s | 3.09 s | 14 % | identical | last digit (up to 0.001 mm) |
| t-layer-0.28 | 1 | 225,154 | 2.41 s | 2.01 s | 2.00 s | 17 % | identical | last digit (up to 0.001 mm) |
| t-layer-gadaptive | 1 | 225,154 | 5.33 s | 3.26 s | 3.16 s | 41 % | identical | last digit (up to 0.001 mm) |
| t-layer-g0.12 | 1 | 225,154 | 6.11 s | 3.06 s | 2.81 s | 54 % | identical | last digit (up to 0.001 mm) |
| t-layer-adaptive | 1 | 52,716 | 5.96 s | 5.32 s | 5.33 s | 11 % | identical | identical |
| q-s1 | 1 | 225,154 | 1.97 s | 1.65 s | 1.64 s | 17 % | identical | last digit (up to 0.001 mm) |
| q-s10 | 10 | 2,251,540 | 5.21 s | 4.49 s | 3.24 s | 38 % | identical | last digit (up to 0.001 mm) |
| q-s100 | 100 | 22,515,400 | 44.71 s | 39.95 s | 19.97 s | 55 % | identical | last digit (up to 0.001 mm) |
| q-g1 | 1 | 225,154 | 3.98 s | 2.19 s | 2.08 s | 48 % | supports or brim (random in 0.5.0) | last digit (up to 0.001 mm) |
| q-g10 | 10 | 2,251,540 | 17.33 s | 8.11 s | 5.71 s | 67 % | identical | last digit (up to 0.001 mm) |
| q-g100 | 100 | 22,515,400 | 211.50 s | 124.14 s | 48.08 s | 77 % | identical | last digit (up to 0.001 mm) |
| q-d10 | 10 | 2,251,540 | 15.86 s | 10.15 s | 10.05 s | 37 % | identical | last digit (up to 0.001 mm) |
| q-m10 | 10 | 2,251,540 | 29.91 s | 16.39 s | 14.87 s | 50 % | identical | last digit (up to 0.001 mm) |
| q-m100 | 100 | 22,515,400 | 465.93 s | 291.55 s | 179.53 s | 61 % | identical | last digit (up to 0.001 mm) |
| t-mech-plate | 1 | 37,632 | 26.37 s | 24.58 s | 19.16 s | 27 % | identical | last digit (up to 0.001 mm) |
| t-mech-gear | 1 | 5,120 | 1.33 s | 1.25 s | 1.23 s | 8 % | identical | identical |
| t-mech-helical | 1 | 124,928 | 7.46 s | 2.35 s | 2.35 s | 68 % | identical | identical |
| t-mech-lattice | 1 | 25,280 | 5.71 s | 4.74 s | 4.69 s | 18 % | identical | last digit (up to 0.002 mm) |
| t-mech-tol | 1 | 15,518 | 0.57 s | 0.52 s | 0.50 s | 12 % | identical | identical |
| t-mech-string | 1 | 6,100 | 0.51 s | 0.45 s | 0.45 s | 12 % | identical | last digit (up to 0.001 mm) |
| t-mech-tower | 1 | 103,914 | 3.77 s | 2.69 s | 2.67 s | 29 % | identical | last digit (up to 0.001 mm) |
| t-mech-ksr | 1 | 12,234 | 2.76 s | 2.02 s | 1.91 s | 31 % | identical | last digit (up to 0.001 mm) |
| t-mech-strong | 1 | 37,632 | 30.71 s | 29.70 s | 19.65 s | 36 % | identical | some inner walls start elsewhere |
| t-mech-gears9 | 8 | 520,192 | 26.04 s | 12.39 s | 12.72 s | 51 % | identical | identical |
| t-mech-negative | 1 | 12,246 | 2.76 s | 2.04 s | 2.05 s | 26 % | identical | last digit (up to 0.001 mm) |
| t-mech-glattice | 1 | 25,280 | 22.23 s | 10.64 s | 6.64 s | 70 % | identical | last digit (up to 0.002 mm) |
| t-mech-gplate | 1 | 37,632 | 150.17 s | 47.33 s | 26.64 s | 82 % | identical | last digit (up to 0.001 mm) |
| t-mech-modifier | 1 | 52,728 | 5.54 s | 5.03 s | 5.48 s | 1 % | identical | identical |
| t-rot-z17 | 1 | 225,154 | 2.36 s | 1.98 s | 1.97 s | 17 % | identical | last digit (up to 0.001 mm) |
| t-rot-side | 1 | 225,154 | 2.28 s | 1.91 s | 1.92 s | 16 % | identical | last digit (up to 0.001 mm) |
| t-rot-back | 1 | 225,154 | 2.44 s | 2.03 s | 2.03 s | 17 % | identical | identical |
| t-rot-tilt | 1 | 225,154 | 2.97 s | 2.53 s | 2.51 s | 15 % | identical | last digit (up to 0.001 mm) |
| t-rot-upside | 1 | 225,154 | 2.48 s | 2.08 s | 2.01 s | 19 % | identical | last digit (up to 0.001 mm) |
| t-rot-gtilt | 1 | 225,154 | 7.58 s | 4.33 s | 4.25 s | 44 % | identical | last digit (up to 0.001 mm) |
| t-multi-beamoff | 1 | 24 | 0.20 s | 0.17 s | 0.18 s | 10 % | identical | identical |
| t-multi-beam | 1 | 24 | 0.59 s | 0.53 s | 0.53 s | 10 % | identical | identical |
| t-multi-beambig | 1 | 24 | 3.98 s | 3.50 s | 3.48 s | 13 % | identical | last digit (up to 0.001 mm) |
| t-multi-beamturn | 1 | 24 | 1.29 s | 1.19 s | 1.17 s | 9 % | identical | last digit (up to 0.001 mm) |
| t-multi-beambenchy | 1 | 225,166 | 3.40 s | 2.98 s | 2.97 s | 13 % | identical | last digit (up to 0.001 mm) |
| t-multi-cube | 1 | 44,606 | 1.36 s | 1.25 s | 1.25 s | 8 % | identical | identical |
| t-multi-cubes6 | 6 | 267,636 | 7.58 s | 7.19 s | 7.56 s | 0 % | identical | identical |
| t-multi-stripes | 1 | 52,716 | 8.93 s | 8.35 s | 8.03 s | 10 % | identical | some inner walls start elsewhere |
| t-multi-patches | 1 | 52,716 | - | - | 39.54 s |  | no G-code | only 0.5.2 finishes |
| t-multi-split | 1 | 52,716 | - | - | 37.80 s |  | no G-code | only 0.5.2 finishes |
| t-multi-depth | 1 | 52,716 | - | - | 23.48 s |  | no G-code | only 0.5.2 finishes |
| t-multi-notower | 1 | 225,154 | - | - | 5.27 s |  | no G-code | only 0.5.2 finishes |
| t-multi-byobject | 6 | 20,484 | - | - | - |  | no G-code | no G-code |
| t-multi-gradbeam | 1 | 24 | 1.27 s | 0.94 s | 0.94 s | 26 % | identical | identical |
| t-gsize-0.5 | 1 | 225,154 | 2.14 s | 1.28 s | 1.24 s | 42 % | identical | last digit (up to 0.001 mm) |
| t-gsize-1 | 1 | 225,154 | 3.79 s | 2.17 s | 2.05 s | 46 % | identical | last digit (up to 0.001 mm) |
| t-gsize-2 | 1 | 225,154 | 6.38 s | 4.03 s | 3.88 s | 39 % | identical | identical |
| t-gsize-3 | 1 | 225,154 | 9.71 s | 6.39 s | 6.46 s | 33 % | identical | identical |
| t-gsizes-mix | 6 | 1,350,924 | 16.95 s | 9.98 s | 9.09 s | 46 % | identical | some inner walls start elsewhere |
| t-gsizes-tilt | 4 | 900,616 | 16.58 s | 9.55 s | 8.91 s | 46 % | identical | last digit (up to 0.001 mm) |
| t-size-0.5 | 1 | 225,154 | 1.30 s | 1.05 s | 1.05 s | 19 % | identical | last digit (up to 0.001 mm) |
| t-size-1 | 1 | 225,154 | 1.93 s | 1.61 s | 1.60 s | 17 % | identical | last digit (up to 0.001 mm) |
| t-size-2 | 1 | 225,154 | 3.50 s | 2.97 s | 2.93 s | 16 % | identical | identical |
| t-size-3 | 1 | 225,154 | 5.54 s | 4.77 s | 4.71 s | 15 % | identical | identical |
| t-size-4 | 1 | 225,154 | 8.33 s | 7.20 s | 7.08 s | 15 % | identical | identical |
| t-sizes-mix | 7 | 1,576,078 | 11.23 s | 10.42 s | 10.12 s | 10 % | identical | some inner walls start elsewhere |
| t-sup-bunny-grid | 1 | 52,716 | 4.83 s | 4.51 s | 4.70 s | 3 % | supports or brim (random in 0.5.0) | last digit (up to 0.001 mm) |
| t-sup-bunny-snug | 1 | 52,716 | 5.71 s | 5.28 s | 5.51 s | 4 % | supports or brim | last digit (up to 0.001 mm) |
| t-sup-bunny-slim | 1 | 52,716 | 6.63 s | 6.26 s | 6.50 s | 2 % | supports or brim (random in 0.5.0) | last digit (up to 0.001 mm) |
| t-sup-bunny-strong | 1 | 52,716 | 11.29 s | 10.37 s | 10.49 s | 7 % | supports or brim (random in 0.5.0) | last digit (up to 0.001 mm) |
| t-sup-bunny-hybrid | 1 | 52,716 | 7.57 s | 6.65 s | 6.82 s | 10 % | supports or brim (random in 0.5.0) | last digit (up to 0.001 mm) |
| t-sup-bunny-organic | 1 | 52,716 | 6.35 s | 5.59 s | 5.89 s | 7 % | supports or brim | last digit (up to 0.001 mm) |
| t-sup-table-grid | 1 | 60 | 0.30 s | 0.27 s | 0.27 s | 10 % | supports or brim | identical |
| t-sup-table-snug | 1 | 60 | 0.24 s | 0.20 s | 0.21 s | 12 % | identical | identical |
| t-sup-table-slim | 1 | 60 | 1.25 s | 1.12 s | 1.15 s | 8 % | supports or brim (random in 0.5.0) | identical |
| t-sup-table-strong | 1 | 60 | 2.31 s | 2.16 s | 2.16 s | 6 % | supports or brim (random in 0.5.0) | identical |
| t-sup-table-hybrid | 1 | 60 | 0.35 s | 0.30 s | 0.30 s | 14 % | supports or brim (random in 0.5.0) | identical |
| t-sup-table-organic | 1 | 60 | 1.83 s | 1.47 s | 1.49 s | 19 % | identical | identical |
| t-sup-bunnytilt | 1 | 52,716 | 9.37 s | 8.19 s | 8.28 s | 12 % | supports or brim | last digit (up to 0.001 mm) |
| t-sup-benchyside | 1 | 225,154 | 4.59 s | 3.90 s | 4.01 s | 13 % | supports or brim | last digit (up to 0.001 mm) |
| t-sup-interface | 1 | 52,716 | 6.69 s | 5.88 s | 6.21 s | 7 % | supports or brim | last digit (up to 0.001 mm) |
| t-sup-raft | 1 | 12,234 | 2.70 s | 2.45 s | 2.44 s | 10 % | supports or brim | last digit (up to 0.001 mm) |
| t-sup-painted | 1 | 52,716 | 43.52 s | 32.37 s | 32.41 s | 26 % | supports or brim (random in 0.5.0) | last digit (up to 0.001 mm) |
| t-sup-gradient | 1 | 225,154 | 5.70 s | 3.40 s | 3.37 s | 41 % | supports or brim | last digit (up to 0.001 mm) |
| t-sup-lattice | 1 | 25,280 | 7.50 s | 6.57 s | 6.57 s | 12 % | identical | last digit (up to 0.002 mm) |
| t-sup-many | 7 | 420 | 1.12 s | 0.95 s | 0.96 s | 14 % | identical | identical |
| t-detail-ball | 1 | 1,998,000 | 15.89 s | 13.96 s | 14.42 s | 9 % | identical | identical |
| t-detail-ball2 | 1 | 1,998,000 | - | - | - |  | no G-code | no G-code |
| t-detail-gball | 1 | 1,998,000 | 109.22 s | 33.43 s | 28.85 s | 74 % | identical | identical |
| t-detail-ballsup | 1 | 1,998,000 | 25.03 s | 21.27 s | 21.50 s | 14 % | supports or brim (random in 0.5.0) | identical |
| t-wall-classic | 1 | 12,234 | 2.61 s | 1.74 s | 1.67 s | 36 % | identical | some inner walls start elsewhere |
| t-wall-arachne | 1 | 12,234 | 3.44 s | 2.43 s | 2.43 s | 29 % | identical | last digit (up to 0.001 mm) |
| t-wall-1wall | 1 | 12,234 | 2.88 s | 1.92 s | 1.93 s | 33 % | identical | identical |
| t-wall-8walls | 1 | 12,234 | 3.63 s | 2.79 s | 2.61 s | 28 % | identical | last digit (up to 0.001 mm) |
| t-wall-outerfirst | 1 | 12,234 | 3.37 s | 2.51 s | 2.43 s | 28 % | identical | last digit (up to 0.001 mm) |
| t-wall-thin | 1 | 12,234 | 2.58 s | 1.71 s | 1.65 s | 36 % | identical | last digit (up to 0.001 mm) |
| t-wall-scarf | 1 | 12,234 | 3.55 s | 2.60 s | 2.57 s | 28 % | identical | last digit (up to 0.001 mm) |
| t-wall-nearest | 1 | 12,234 | 3.46 s | 2.41 s | 2.42 s | 30 % | identical | last digit (up to 0.001 mm) |
| t-wall-overhang | 1 | 12,234 | 4.12 s | 3.17 s | 3.21 s | 22 % | identical | last digit (up to 0.001 mm) |
| t-wall-garachne | 1 | 12,234 | 6.71 s | 3.34 s | 2.81 s | 58 % | identical | last digit (up to 0.001 mm) |
| t-wall-paintseam | 1 | 52,716 | 5.29 s | 4.85 s | 5.20 s | 2 % | identical | identical |
| t-wall-vase | 1 | 52,716 | 1.39 s | 1.14 s | 1.14 s | 18 % | identical | identical |
