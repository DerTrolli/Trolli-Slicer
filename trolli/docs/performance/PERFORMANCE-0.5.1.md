# What 0.5.1 saves, step by step

Measured on 2026-12-26 on the laptop server (Core i9-9880H, 8 cores, no graphics card), without the window. Where the ideas come from: [PERFORMANCE-0.5.0.md](PERFORMANCE-0.5.0.md).

## Result

Average of three runs each, taken in turns. Time is until the file is finished.

| Project | 0.5.0 | 0.5.1 | Time | Memory 0.5.0 | Memory 0.5.1 |
|---|---|---|---|---|---|
| Four gradient Benchies (`mybenchies`) | 16.66 s | 8.02 s | -52 % | 729 MB | 548 MB |
| Six gradient cubes (`base`) | 1.64 s | 1.05 s | -36 % | 225 MB | 202 MB |
| Gradient cubes on their edge (`x-lying`) | 1.58 s | 1.09 s | -31 % | 195 MB | 175 MB |
| Large gradient Benchy, tree supports (`fl-bigtree`) | 10.37 s | 8.66 s | -16 % | 816 MB | 709 MB |
| Ball with 2 million triangles (`fl-hipoly`) | 17.15 s | 14.76 s | -14 % | 814 MB | 713 MB |
| Benchy for the Vyper (`vy-benchy`) | 1.87 s | 1.55 s | -17 % | 216 MB | 211 MB |

On the PC of the owner (Ryzen 7 5800X, 16 threads, other programs running), four Benchies: 19.1 to 8.9 s, 780 to 605 MB.

## Steps

| Step | Four Benchies afterwards | G-code |
|---|---|---|
| Gradient lines cut on all cores, no debug pictures, shell shapes once, quick exit | 12.5 s | same |
| Preview tables, fonts, compare window, unused tables | less memory | same |
| File rewritten with fewer copies | 12.3 s | same |
| Gradient plan on all cores | 11.5 s | same |
| Seam check shared by equal models | 10.9 s | same |
| Tree supports: no outline twice, branches side by side | (3 % and more with tree supports) | same |
| Loading: painting text and hulls | 10.5 s | same |
| Lower edges, bridges, gradients prepared for several layers | 9.0 s | same |
| Lines for speed limits, tags | 8.9 s | same |
| Settings found without a search | 8.4 to 8.7 s | same |
| Heights once, edges of a mesh, clipping | 8.0 to 8.2 s | same |

Left out: a search tree for curled edges. Same G-code, but U1 projects got slower (8.29 instead of 8.18 s).

## Faults found on the way

| Fault | Older than this fork | Now |
|---|---|---|
| Limits of the first layer (or first slicing) were kept for rafts and support bases | yes | own values for each layer |
| Slim, strong, hybrid and organic trees, painted automatic supports depended on the order in which the threads finished | yes | fixed order, one core = all cores |
| Two settings without a start value in the concentric infill | yes | start values |
| Adaptive pressure advance: the value set by a filament change was passed on past the pipeline | yes | read from the G-code itself |

## How it was checked

After every step: 182 original print tests, then 54 + 14 (from the masks on also 40) projects sliced and compared with the step before, every command and comment. At the end 109 projects against 0.5.0, all a second time and all on one core. `trolli/tools/profile`: `step.sh` (slice, compare, time), `md5.sh` (many slicings of one project), `pa.py` (is the calculated pressure advance the one in the printer).
