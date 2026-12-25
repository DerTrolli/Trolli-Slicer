# Slice with changed code, without building the slicer

`slicemain.cpp` opens a project and slices plate 1 like the command line of the slicer. Linked with the unchanged library of 0.3.5 it gives the same G-code as the installed 0.3.5 (only the time stamp differs). Only the changed part of `libslic3r` is compiled (about 4 minutes, one file about 20 s).

On the build server, in `~/lab/build/snapmaker-orca/` (`check/src` = sources to test, `state/build/Snapmaker_Orca-20` = finished build of 0.3.5):

- `st_build.sh [file ...]` compiles the files in `recompile.txt` (or only the named ones) and links `check/stobj/slice_new`; `st_old.sh` links `slice_old`. After a header change make `recompile.txt` again: every .cpp in libslic3r that includes the header, directly or not.
- `slicetest/slice2.sh <old|new> <name>` slices `slicetest/proj/<name>.3mf` into `slicetest/out/<old|new>-<name>/`.
- `check3.sh` runs the tests of the gradient maths, of the wall pieces and `surf_test.cpp` (the heights in `GCode.cpp`; needs `struct GCode::PathHeights` and `struct GCode::LocalZGradient` copied out into `gradient_struct.inc`).

Smoother slopes:

- `zshift.py make <template.3mf> <folder>` writes projects with known surfaces, `zshift.py check <file.gcode>` compares the nozzle height with them.
- `zmap.cpp` replays any file on a height map of 0.1 mm cells and measures how deep the middle, the opening and the flat tip of the nozzle go into plastic that is already there.

On the PC, in a folder with `out/old-<name>` and `out/new-<name>`: `python3 compare.py <name>` (wall ends, tool changes, filament per colour, lowest nozzle) and `python3 cells.py <name>` (plastic per 1 mm cell and colour, moves below printed plastic).
