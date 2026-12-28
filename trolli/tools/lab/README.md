# The lab: every helper script of the experiments

These scripts were written on the build server between 0.3.3 and 0.5.3, many of them for a single question. They are kept so that every number in the documents can be traced. **They are not a tool to start with:** many expect finished program folders (`build-dir`, `build-dir-052`, `flame/build/<name>`) and test projects next to them, in `~/lab/build/snapmaker-orca/`. Things meant for use are [the test kit](../../testkit/README.md) (projects, results, `kit.py`), [showcase](../showcase/README.md) (the series against other slicers), [tests](../tests) and [bench](../bench).

| Folder | What for |
|---|---|
| `flame/` | flame graphs, where time and memory go, and the step-by-step work on the speed of 0.5.1 to 0.5.3. `step.sh keep NAME` keeps a compiled program, `slice NAME "projects"` slices with it, `cmp A B "projects"` compares the G-code, `time` measures in turns. `step-pkg.sh` does the same with the finished package. `ext.list`, `sup.list`, `sty.list`: the project lists |
| `bench/`, `show/`, `show53/` | the series of 0.5.2 and 0.5.3 against other slicers and versions, and views of the running series |
| `slicetest/` | G-code checks: tower (`tower-*`), start height of small areas (`zshift-*`), walls (`walls-*`), stringing, order of the objects, comparisons between versions (`run*.sh`, `cmp*.py`) |
| `check/gui/` | the window on a hidden screen: `start.sh <program folder> <project>`, then small scripts in `cmd/` with `xt click X Y`, `xt type TEXT`, `xt wins`, `shot NAME`. `prep53.py` prepares a new settings folder with an update message (`release-new.json`) or without (`release-same.json`) |
| `check/` | checks of all printer presets |
| `ldtest/` | comparison of Windows and Linux G-code (`num2.py`), search for private data before publishing (`priv*.py`) |
| `*.sh` | `server-build.sh` (the build itself, newest version in [build](../build)), trial builds |

The projects they use are in the test kit under `development/`, `difficult/`, `showcase/` and `comparison/`.
