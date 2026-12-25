# Comparison with the original Snapmaker Orca

Slices the same projects with the original 2.4.3 and with Trolli Slicer on the build server and compares time, plastic, travel, retractions and tool changes per project.

- `mkcmp.py`, `mk2.py`: make the test projects
- `sl.sh`, `slr.sh`: slice them (the original as a package, ours from the build folder); `slr.sh` slices again to find results that depend on chance
- `cmpstat.cpp`: reads a G-code file and counts
- `tab.py`: makes the tables from it

The tables for 0.4.0 are in `trolli/docs/plans-0.5/compare.md`. Next version: slice b1, x-plain, c6, c6w3, x4w2, b1mixz, tee and isl and compare with them.
