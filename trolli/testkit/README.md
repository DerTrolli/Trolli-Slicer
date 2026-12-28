# Trolli Slicer test kit

All projects of our speed tests, every single measured run, and a small program that slices the projects with **your** slicer and puts your numbers next to ours.

- **1,404 projects** (`.3mf`), from one small cube to a bunny with 3.4 million triangles, 25 copies of it, or 100 Benchies
- **more than 6,500 measured runs** of Trolli Slicer, Snapmaker Orca, OrcaSlicer, Bambu Studio, PrusaSlicer and Cura
- the matched settings for each slicer

**Download:** [trolli-testkit.zip](https://github.com/DerTrolli/Trolli-Slicer/releases/tag/testkit-1) (about 560 MB, 3.5 GB unpacked). This folder of the repository holds the programs and the results, the projects are only in the ZIP.

## Test your slicer

You need Python 3.8 or newer, nothing else. Linux, Windows and macOS.

```
python3 kit.py run --slicer "/path/to/your/slicer"
```

This slices four projects twice (about a minute) and prints a table: your time, your memory use, our numbers. All single runs go to `results.csv`.

| More | |
|---|---|
| Two slicers in turns | `kit.py run --slicer a=/path/one --slicer b=/path/two` |
| Everything we compared with other slicers | `--set comparison` (36 projects) |
| Every setting on its own | `--set showcase` (661 projects, Trolli Slicer and Snapmaker Orca only) |
| Only some projects | `--only t-sup s-top_shell` (names, or how they begin) |
| Like a smaller computer | `--cores 2` (Linux and Windows) |
| Only write the project files | `kit.py get g-1-5-standard --out projects` |
| What is there | `kit.py list` |
| Trolli Slicer as a Flatpak | `--slicer "flatpak run --command=snapmaker-orca io.github.Snapmaker.Snapmaker_Orca" --temp ~/kit-temp` (create the folder first) |

**A fair test:** close other programs, plug in the laptop, and compare two slicers on the *same* computer. Our own numbers come from a laptop with an Intel i9-9880H (8 cores, 30 GB), so on another computer only the *ratio* between two slicers can be compared with ours. "Same as ours" in the last column means: your Trolli Slicer or Snapmaker Orca wrote exactly the same printer commands as ours.

**What is measured:** the time from the start of the program until the G-code file is finished, and the highest memory use, both without the window. If a run is repeated, the fastest counts.

**Other slicers:** OrcaSlicer, Bambu Studio and PrusaSlicer work with the set `comparison`. CuraEngine needs its own way of starting; the script we used is [`grid_run.py`](https://github.com/DerTrolli/Trolli-Slicer/blob/main/trolli/tools/showcase/grid_run.py), the settings are in `settings/`, and `kit.py stl 0` writes the model as an STL.

## What is inside

| Folder | |
|---|---|
| `index.json`, `parts/` | the projects; every model is stored once, `kit.py` puts them together |
| `reference.json` | our best numbers per project, slicer and number of cores |
| `results/trolli-results.sqlite` | every single run, for any SQLite program |
| `results/*.csv` | the same as tables |
| `settings/` | the settings for PrusaSlicer and Cura |

### The four sets of projects

| Set | Projects | What for |
|---|---|---|
| `comparison` | 36, each as a version for Trolli Slicer and Snapmaker Orca, for OrcaSlicer and for Bambu Studio, plus 12 without settings for the others | `g-<level>-<copies>-<kind>`: level 0 to 3 = 53,000, 211,000, 843,000 or 3.4 million triangles; 1, 5 or 25 copies; `standard`, `supports` or `strong` |
| `showcase` | 661 + 3 | `a-` one thing changed at a time (triangles, copies, size), `s-` every setting, `t-` difficult models, `o-` and `c-` plates and colours |
| `difficult` | 145 + 3 | the first series: many copies, holes, supports, tilted models |
| `development` | 469 | small projects used to check that a change keeps the G-code the same; many with colour gradients |

### The results

| Table | One row is | Note |
|---|---|---|
| `comparison_runs` | one run of one of the six slicers | `trolli` = 0.5.2, `trolli053` = 0.5.3, `original` = Snapmaker Orca 2.4.3 |
| `showcase_runs` | one run of 0.5.2 or the original | `phase`: `timed` = 8 cores, `cores1` to `cores16`, `same` = only to compare the G-code, times not usable (several ran side by side) |
| `difficult_runs` | one run of 0.5.0, 0.5.1 or 0.5.2 | |
| `version_runs` | one run of each version | the same four projects |
| `*_steps` | seconds per step (walls, supports, ...) | `run` = the `id` of the run |

`exit` 0 = went well, `layers` empty = no G-code, `message` says why. `-99` = over the time limit, `-98` = not started, because an easier project was already over it.

## How the numbers were made

Every program ran alone, one after another and in turns, with a fixed number of cores and without a network. The versions: Snapmaker Orca 2.4.3, OrcaSlicer 2.5.5, Bambu Studio 02.09.02.65; PrusaSlicer 2.9.8, CuraEngine 5.14.1. More in [COMPARISON-0.5.2.md](https://github.com/DerTrolli/Trolli-Slicer/blob/main/trolli/docs/performance/COMPARISON-0.5.2.md). There you also find what can **not** be compared, for example that each slicer has its own idea of tree supports.

The finished G-code (over 300 GB) is not here. `kit.py run` makes it again, and `md5` in the results tells whether it is the same.

`make_kit.py` built this folder from the test server. The scripts of the series: [`trolli/tools/showcase`](https://github.com/DerTrolli/Trolli-Slicer/tree/main/trolli/tools/showcase), [`trolli/tools/bench`](https://github.com/DerTrolli/Trolli-Slicer/tree/main/trolli/tools/bench).

Found a mistake, or have numbers of your own? Open an [issue](https://github.com/DerTrolli/Trolli-Slicer/issues) with your `results.csv`.

---

## Kurz auf Deutsch

Alle Testprojekte, alle Messungen und ein kleines Programm, das die Projekte mit **deinem** Slicer schneidet und deine Zahlen neben unsere stellt. Du brauchst nur Python 3.8 oder neuer:

```
python3 kit.py run --slicer "C:/Program Files/OrcaSlicer/orca-slicer.exe"
```

Vergleiche immer zwei Slicer auf **demselben** Computer. Unsere Zahlen stammen von einem Laptop mit i9-9880H.
