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
| `same.py` | compares the G-code of 0.5.0 (before the speed work) and 0.5.2 |
| `export.py`, `build.py`, `page.html` | turn the results into the interactive page |
