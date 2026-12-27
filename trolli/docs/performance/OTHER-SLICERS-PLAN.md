# Why are other slicers sometimes faster? Plan

Asked for by the owner on 2026-12-27. Goal: with every model at least as fast and as small in memory as the best other slicer, without changing the G-code or losing functions.

## What is recorded

| What | Where on the server (`show/`) | When |
|---|---|---|
| Time, CPU time, highest memory, filament per line type | `grid.db`, `results.db` | every run |
| Log of every run | `logs/` | from the stage after `grid1`; round 2 repeats every six-slicer run |
| G-code, once per project and slicer | `gcode/` | round 2 |
| Look inside: every log line on one clock; memory (own data and program files apart), CPU, threads and disk every 20 ms | `peek/` (`peek.py`) | after all timing, 36 projects x 6 slicers x 1 and 8 cores = 432 runs |

The logs of the first round (`grid1`) and of the stage `basics` were not kept, only their numbers.

## First look: one bunny, 53,000 triangles, standard, 1 core (one run each, so only a hint)

| Step | Trolli 0.5.2 | PrusaSlicer |
|---|---|---|
| Walls | 1.10 s | 0.53 s (plus 0.12 s for extra walls) |
| Solid surfaces and shells | 0.92 s | 0.81 s |
| Lines of the infill | 1.32 s | 1.04 s |
| Check for supports | 0.40 s | 0.20 s |
| All | 5.7 s | 4.6 s |

OrcaSlicer 2.5.5 needs 0.65 s for the same step "Generating perimeters" (ours 1.10 s) and 1.10 s for the infill lines, 5.5 s in all. It is the nearest relative of our code, so its walls are the first place to look for code to take over. Check first whether that comes from Clipper2, which changes the G-code.

Highest memory with 8 cores: Trolli 173 MB = 94 own data + 78 program files; PrusaSlicer 144 = 90 + 55; Cura 98 = 80 + 18.

## Questions

1. Per project: which step makes the difference, and does it grow with polygons, copies or cores?
2. Does the other slicer do the same work? Compare the G-code (number of lines, walls, overhang handling, small details). Faster because it leaves something out is no model for us.
3. Memory: which step sets the highest point, how much of it is program files, what stays although nobody needs it any more?
4. Fewer cores: why does the lead shrink?

## Rules for improvements

- One change at a time, each measured alone, with the same G-code as before in the whole test series.
- Prefer code that is faster everywhere. Two ways with a switch only where a measurement shows that each one wins somewhere; the switch depends on the model (size, copies), never on the speed of the computer, so that every computer gives the same G-code.
- Take existing code first, with its source and licence in the changelog.
- A different result is only an option the user can turn on, never a silent change.
