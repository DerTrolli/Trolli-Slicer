<p align="center"><img src="resources/images/Snapmaker_Orca_192px.png" width="128" alt="Trolli Slicer logo"></p>

# Trolli Slicer

A free slicer for Linux and Windows, based on [Snapmaker Orca](https://github.com/Snapmaker/OrcaSlicer) 2.4.3 and made for the Snapmaker U1 with its four toolheads. It prints smoother colour gradients, sends files straight to the printer on the home network, and needs no Snapmaker account or cloud.

Not affiliated with Snapmaker. Licensed under AGPL-3.0, like the projects it is based on. This version was modified in December 2026.

- **How it works, in plain words:** [trolli/docs/HOW-IT-WORKS.md](trolli/docs/HOW-IT-WORKS.md)
- **What changed in every version, what was tested, what is still wrong:** [CHANGELOG.md](CHANGELOG.md)
- Moving your settings between builds: [MIGRATION.md](MIGRATION.md)
- **All test projects and results, and a program to test your own slicer:** [trolli/testkit](trolli/testkit)
- To continue the work (rules, build, test, release): [trolli/docs/HANDOVER.md](trolli/docs/HANDOVER.md)
- To-do list and research: [trolli/docs](trolli/docs)
- Build and test scripts: [trolli/tools](trolli/tools)

**Status:** a hobby project in active development. Downloads are under [Releases](https://github.com/DerTrolli/Trolli-Slicer/releases). It is used with one real printer, a Snapmaker U1, and nothing from 0.5.0 on has been printed on it yet. Read [what is not tested](#not-tested-known-limits) before you print, and stay next to the printer the first time.

---

## What is different from Snapmaker Orca 2.4.3

"New" was not in the original. "Changed" was there and works differently now. "Fixed" was a fault. Where code or an idea came from another project, it is named; the links and licences are under [Credits](#credits-for-ported-code-and-ideas).

### Gradients and colour

The original can already mix filaments and print a simple gradient. That part comes from the Full Spectrum family of slicers. This fork builds on it.

- **Changed: one smooth gradient without bands.** The thickness of the two colour passes follows the gradient. What one layer cannot show is spread over the neighbouring layers.
- **Changed: pure ends.** New gradients start and end with one filament alone. Before, they ran from 80 % to 20 %. (The pure stretch around each colour is an idea from Snapmaker Orca 2.5.0-alpha.)
- **Changed: 2 to 4 filaments in one gradient**, and painted and assigned gradients print the same way.
- **New: circular gradients** that blend back to the first colour, and **"Repeat every ... mm"**.
- **New: the gradient turns with the model.** Lay the model on its side and the colours stay where they are on it. "Always keep gradient from bottom up" switches this off, and "Re-align gradient to the bed" resets it. (The limit for the slope of a pass comes from OrcaSlicer-FullSpectrum.)
- **New: every painted line has its own start and end**, so three stripes each run through all colours.
- **New: top and bottom faces show the gradient.** Neighbouring lines change filament at different places.
- **New: a gradient painted on a flat face runs across it.** Before, such a face had one colour. The walls of the first layer follow it too.
- **New: the infill and the solid layers inside follow the gradient**, so that a wrong colour shines through less.
- **New: gradients know how see-through a filament is** (transmission distance, TD). A more see-through filament gets a larger share. Values for Snapmaker's Full Spectrum colours are built in, and there is a field for other filaments. (Idea: OrcaSlicer-FullSpectrum.)
- **New: quiet colour hints.** After slicing, a short note says when another colour will show through a wall or a face, and what helps. It can be switched off. (The estimate comes from Kromacut.)
- **New in 0.4.0: "Solid body inside (experimental)"**, off by default. It prints a closed body in one filament, for example white, inside the model, so that neither the infill nor the colour of the other side shines through. It costs more filament changes, time and plastic.
- **New in 0.5.0: bridges in one colour.** Where a gradient wall crosses open air, like the beam over the front window of the Benchy, it is printed in one filament and one full layer, with solid ground at both ends. Two colours cannot meet in the air. Always on.
- **New in 0.5.0: "Plan top and bottom layers of gradients together"**, off by default. The visible layer and those behind it are planned as a stack of see-through sheets, so that clean bands take the place of random stripes. It also avoids nearly all retractions on such faces. Calculated, not printed yet.
- **New in 0.5.0: "Solid layers in the color of the face"**, off by default. A yellow top over magenta sides keeps yellow below it for as many layers as you set.
- **New in 0.5.0: "Surface texture (experimental)"**, off by default. A pattern or a picture becomes a real relief on the surface, everywhere or only on one painted colour. (In the style of CNC Kitchen's texture tool.)
- **New: gradients are visible before slicing**, on the model in the 3D view and while painting.
- **Changed: larger mixing window.** It can be resized, remembers its size, shows a scale in mm, and lets you drag filaments into order.
- **Fixed in 0.5.0:** a U1 project with fewer than four filaments got wrong colour mixes when another printer was selected while it was opened.
- **Fixed:** an identical copy of an object with a gradient printed stripes; a gradient could print with the wrong tool.

### Print quality

- **Changed: far fewer stops on visible gradient walls.** A wall no longer ends where its filament stays the same, and an uncut wall stays a closed loop. In the six test cubes the stops on the visible wall fell from 16,248 to 1,012, measured against our own version 0.3.5, not against the original. (Keeping such loops is an idea from OrcaSlicer-FullSpectrum.)
- **Changed: hidden line ends.** Where the colour really changes, the outer wall begins and ends on the inner wall behind it. It needs at least two walls.
- **Changed in 0.4.0: inner and outer wall in one go.** The rest of the inner wall is printed directly before its outer wall, without a retraction or a way back in between.
- **Fixed: the nozzle no longer dips into the fresh prime tower** on its way to a thin gradient pass. In the test print file with six cubes: 182 dips with the original, 0 with 0.3.9.
- **Fixed in 0.4.0: internal bridges** get the anchor area they were meant to have. (OrcaSlicer 16056)
- **New switches in 0.5.0, all off by default:** retract after outer wall (OrcaSlicer), hidden wall after the seam (Bambu Studio), top surface expansion under raised text (OrcaSlicer), slower short support lines (OrcaSlicer), pull back when crossing the tower (idea: OrcaSlicer 18464).
- **New in 0.5.0: "Smoother slopes (experimental)"**, off by default. On flat slopes, domes and rounded tops the nozzle follows the model within a layer, so the steps get smaller. Not together with colour mixing on one plate. Not printed yet. (Ported from OrcaSlicer.)
- **Fixed in 0.5.0: "No sparse layers" on the prime tower with a raft or gradients.** The nozzle printed parts too high and dipped into the tower, up to 0.85 mm.
- **Fixed in 0.5.0: leaving an outer wall without pulling back** in gradients and mixes, 26 times in one test, now 4 very short ones.
- **Fixed: the skirt** could be missing when a layer began with another filament than planned.

### Speed and fewer tool changes

- **Changed: the upper gradient walls print together with the infill of the same filament.** That saves two tool changes per layer with three colours. In the six test cubes: 809 to 541 colour changes, compared with our own version before this change, not with the original.
- **New in 0.5.0: "Fewer tool changes in gradients"**, off by default. With three filaments most layers need three instead of four changes. Six cubes: 541 to 408 changes, 30 minutes less. A small mark is possible where the middle filament is pure.
- **Changed: each filament finishes walls and infill on one object** before it moves to the next object. This wins back part of the extra trips through open air that gradients cause, see the limits below.
- **Changed: infill in a gradient is never split into two thin passes.** That only cost tool changes and is not visible.
- **Changed in 0.4.0: straight way over the prime tower.** After a tool change the raised nozzle goes straight over the tower instead of around it. (Reported as Snapmaker/OrcaSlicer issue 1363.)
- **Fixed in 0.4.0: the object nearest to the prime tower is printed last**, so the way to the next change is shorter. The original read the position of the tower wrongly. This also counts for prints without gradients. (Same fix as in EdgeSlicer.)
- **Changed: colours that are not painted anywhere are skipped** when slicing. How much time that saves was not measured.
- **Changed in 0.4.0: less work and memory while slicing.** (OrcaSlicer 16065, 16113, 16137 and 16183; one check switched off as in OrcaSlicer-FullSpectrum.) 0.5.0 slices the plate with four Benchies about 10 % faster again.
- **New in 0.5.1: twice as fast on gradients, less memory, the same G-code.** Four gradient Benchies need 8.0 instead of 16.7 seconds and 550 instead of 730 MB on an 8-core computer without the window; a one-color Benchy 1.55 instead of 1.87 seconds. The preview needs about a quarter of the memory. See the [measurements](trolli/docs/performance/PERFORMANCE-0.5.1.md).
- **A third less slicing time than the original** (0.5.2 against Snapmaker Orca 2.4.3, 641 projects: middle value 34 % less, each 6 to 76 % less, slower in none).
- **Against other slicers** (same bunny model, matched settings, 144 combinations of triangles, copies, print type and cores, 0.5.3): with 5 or 25 copies on the plate it was the fastest in all 96, with a single model in 33 of 48; there PrusaSlicer (11) or Cura (4) was faster. Cura often needs less memory for a single model. See the [comparison](trolli/docs/performance/COMPARISON-0.5.3.md).
- **New in 0.5.3: much faster with large models, the same G-code.** One model with 3.4 million triangles needs 3.6 instead of 8.9 seconds, with 843,000 triangles 2.1 instead of 3.6. See [what was changed](trolli/docs/performance/OTHER-SLICERS-RESULTS.md).
- **New in 0.5.2: faster with many copies and many holes.** 100 equal Benchies with a gradient need 48 instead of 124 seconds (0.5.0: 212), a plate with 256 holes and a gradient 27 instead of 47 (0.5.0: 150). See the [145 test projects](trolli/docs/performance/BENCHMARK-0.5.2.md).

### Printer connection and privacy

- **New: plain Moonraker upload.** Files go straight to the printer over the home network. (Moonraker is the network interface of Klipper printers such as the U1.)
- **New: send one plate or all plates.** Files are only uploaded, nothing is started on the printer.
- **New: uploads survive a weak Wi-Fi.** The slicer waits and tries again, up to 4 times, and never sends a file twice that may already be printing.
- **Fixed: the connection test ends** after about 30 seconds at the latest.
- **Changed: the Device tab shows the printer's own web page** (Fluidd or Mainsail), also with NVIDIA graphics cards, and tries again after a failed load.
- **Changed: "Sync Filament Information"** reads the loaded filaments directly from the printer. It only reads.
- **Fixed: honest upload percentage.** The original showed random numbers with newer systems (curl 8).
- **Changed: no contact with Bambu Lab at the start, no log upload and no preset download from Snapmaker.**
- **Fixed: security.** A project file that brings its own commands asks first. Foreign web pages cannot control the slicer or read your files through it. The printer's API key goes only to the address it was entered for. A certificate file that was entered is really checked. Downloads cannot land outside their folder.

### Interface

- **New: "Export each plate as G-code"** writes one file per plate, named after the project and the plate.
- **Changed: simple Home page** with new project, open project and recent files.
- **Changed: one title bar on Linux**, drawn by the desktop, so moving and maximizing work.
- **Changed: print pictures show the gradient** on the printer's screen, in Fluidd and in the project file.
- **Changed: own name, icon, build plate logo and version number**, and a splash screen that can be dark.
- **New: updates.** The program asks this page on GitHub at the start whether there is a newer version; Preferences > Updates has a switch for it and a button to check now. The Windows version from the setup then updates itself with one click. The ZIP and the Linux version open the download page.

### Other printers and filaments

- **New: 46 Bambu Lab filaments for the U1**, with Bambu Lab's 331 official colours by name. Filament values and colours come from Bambu Studio, the printer-specific values from Snapmaker's presets.
- **Changed: the sync button recognises Bambu Lab spools** that are set on the printer.
- **New in 0.4.0: filaments of many makers in the setup assistant** for printers that are not from Snapmaker (Polymaker, Overture, SUNLU, eSUN, Bambu Lab and others).
- **Fixed in 0.4.0: Anycubic Vyper, Raise3D Pro3 Plus and Wanhao D12** could not be sliced at all.
- **Fixed in 0.4.0: Anycubic Vyper** waits for the nozzle to heat up, has the right bed size and a PLA preset of its own after Anycubic's manual.
- **Fixed in 0.5.0:** some Flashforge, Dremel and Folgertech presets wait for the hot nozzle before the priming line; Dremel 3D40 and 3D45 and Anycubic Kobra 2, Max and Plus can be sliced again; 25 presets print the first layer slower.
- **New in 0.5.0: every other printer says "Not tested on a real printer"** below its name.

### Robustness

- **Fixed in 0.5.0: the same project gives the same G-code every time.** Before, two slices could differ, in the original too. Since 0.5.1 this also holds for rafts and for all kinds of tree supports, on every computer, and since 0.5.2 for lightning infill. Only fuzzy skin is random, on purpose.
- **Fixed in 0.5.2: slicing could go on forever** with "Staggered inner seams" at walls that fold back on themselves, for example on models painted in patches. The original has this too.
- **Fixed in 0.5.1: adaptive pressure advance** (off by default) could leave a wrong value in the printer after a filament change. The original has this too.
- **Fixed in 0.5.1: tiny crumbs of plastic in concentric infill**, by chance in about one of 100 slicings, in the original too.
- **Fixed in 0.5.0: opening the setup assistant again** no longer empties the filament list, which happened with two printers, in the original too.
- **Fixed: a raft under an object in a mixed colour** crashed the slicer.
- **Fixed: cancelling a single object** at the printer also stops the walls of its gradients.
- **Fixed: opening a file while the slicer is open** hands it to the open window instead of crashing.
- **Fixed: undo and redo after filaments were deleted, merged or added** keep the right colours.
- **Fixed: adding a filament or deleting a mix** no longer moves objects to another filament. Merging filaments moves manual filament changes only once (not tested by hand).
- **Fixed: the "height weighted" mix setting** could change the wrong mix after another mix had been deleted.
- **New in 0.5.0: painting stays when a model changes.** Colours, supports, seams and fuzzy skin stay when you cut, split, simplify, subdivide, replace or reload a model. A message says so if less than 98 % could be kept.
- **Fixed: damaged project files** with huge or false mix lists are cut to a sensible size.
- **Fixed in 0.4.0: the prime tower could go missing** when a whole plate had the same gradient.
- **Fixed in 0.4.0: slicing again after a change of the walls** gives the same result as a fresh slice. (OrcaSlicer 17335)
- **Changed: a spiral vase with a gradient is refused** with a message. It cannot work, because a gradient changes the filament within the layer.

## Removed on purpose

- Snapmaker login, account and cloud pages
- The "Multi-device" and "Project" tabs, and Snapmaker's own device page
- "Upload and Print": the slicer uploads, you start the print yourself
- Preset updates from Snapmaker's server: presets come with a new version of the slicer
- Log upload to Snapmaker, and requests to Bambu Lab at the start
- Polymaker in the filament list of the U1 (replaced by Bambu Lab)

"Removed" means hidden or switched off in the code. The changelog does not record a check with a network monitor.

## Not tested, known limits

- **Only the Snapmaker U1 is used for real prints.** Other printers, including the repaired ones, are not tested on a real printer.
- **0.5.0 and 0.5.1 on the real printer:** no print yet. All new switches of 0.5.0 are off until they are proven on a print. 0.5.1 gives the same G-code as 0.5.0, apart from some supports, rafts and pressure advance values. In 0.5.2 a few lines differ in the last digit, some inner walls start elsewhere, and lightning infill is new.
- **Borders painted by hand over open air** stay where they are; only gradients and mixes keep bridges in one colour. The filling of a bridge keeps its own filament.
- **Windows:** tested only on a rented Windows computer without a graphics card: setup, opening, slicing, same amounts as on Linux. Not yet on a normal PC, and nothing was sent to a printer from it.
- **None of the Bambu Lab presets** is recorded as test-printed.
- **Gradients take long and need a lot of filament** for the prime tower.
- **More trips through open air than the original:** 3,508 against 2,283 in the six cubes with 0.3.9. That can leave strings.
- **Infill colour could get into the walls**, because infill can now print before the upper walls of the next colour. Look for it in your prints.
- **The colour estimates are not checked with a print**: neither the shares by TD nor the hints. For Snapmaker's gray the sources disagree (8.8 or 6.5).
- **About 9 % of the printed length in the gradient cubes is only 0.04 mm high.** Whether thicker passes look better needs a test print.
- **Short repeats look coarse on top and bottom faces**, most of all on the bottom.
- **Layers of 0.30 mm and more** give coarser gradients. Bridges and ironing stay in one filament.
- **Paint on two parts that touch counts as two lines.** Assign the parts to the gradient if they should share one.
- **Gradients saved before 0.3.0** keep their 80 % to 20 % ends until you open the mix once and press OK.
- **Device tab:** checked with a copy of the printer's page and a simulated printer; a check of the current version with the real one is not recorded. Buttons there that talk to the slicer, such as upload and download in Fluidd, may do nothing.
- **Some message boxes** still say "Snapmaker Orca".

Every version's own list is in the [changelog](CHANGELOG.md).

---

## Install on Windows

Download `Trolli-Slicer-<version>-Windows-Setup.exe` from [Releases](https://github.com/DerTrolli/Trolli-Slicer/releases) and start it. It needs no administrator, and later versions install themselves from inside the program. An installed Snapmaker Orca is left alone.

Windows warns at the first start because the program has no paid signature: "More info", then "Run anyway". Only do this with a file from this page.

Without installation: unpack the whole ZIP file and start `Trolli Slicer.exe` in it. It keeps its settings in the folder `data_dir` next to the program and does not update itself. See [trolli/docs/WINDOWS.txt](trolli/docs/WINDOWS.txt).

## Install on Linux

Download the `.flatpak` file from [Releases](https://github.com/DerTrolli/Trolli-Slicer/releases). It needs the GNOME 49 runtime from Flathub. Then, with the name of the downloaded file:

```
flatpak install --user trolli-slicer.flatpak
flatpak run --branch=trolli io.github.Snapmaker.Snapmaker_Orca
```

It keeps the app ID and the settings folder of Snapmaker Orca on purpose, so your presets and projects carry over. Both programs then share the same settings: **back up the settings folder first**, see [MIGRATION.md](MIGRATION.md).

macOS is not built or tested here. For it, use [Snapmaker's own releases](https://github.com/Snapmaker/OrcaSlicer/releases).

## Build

Clone with the printer profiles, which are a submodule:

```
git clone --recurse-submodules https://github.com/DerTrolli/Trolli-Slicer ~/build/trolli-slicer/snapmaker-orca-linux
cd ~/build/trolli-slicer/snapmaker-orca-linux
trolli/tools/build/server-build.sh test     # checks the build container only
trolli/tools/build/server-build.sh build    # writes ~/build/trolli-slicer/out/trolli-slicer.flatpak
```

- It needs Linux with rootless `podman`, `git`, `rsync` and `python3`. The compiler and all libraries are in the container.
- The script expects the folder names above. Set `BASE` for another place, and `JOBS`, `MAKEJ`, `MEM` and `CPUS` to tune it. The default memory limit is 24 GB.
- The automatic gradient tests run during the build, and a failing test stops it.
- The first build takes well over an hour.

**Windows:** a push to a branch named `windows-...` builds the ZIP on GitHub's Windows machines, slices two test projects there, compares them with the Linux results and takes pictures of the window (`.github/workflows/windows.yml`). Snapmaker's crash reports and connection program are left out.

The upstream build scripts (`build_flatpak.sh`, `build_linux.sh`, `build_release_macos.sh`, `build_release_vs2022.bat`) are still here, but are not used or tested for this fork. The GitHub Actions workflows from upstream are parked in `.github/workflows-upstream-disabled/` so that they do not run on this repository.

### Note for other Klipper printers

It is recommended to have this in `printer.cfg`:

```
# Enable object exclusion
[exclude_object]

# Enable arcs support
[gcode_arcs]
resolution: 0.1
```

---

## Where it comes from

Trolli Slicer is a fork of [Snapmaker Orca](https://github.com/Snapmaker/OrcaSlicer) by Snapmaker, which is based on [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) by SoftFever. OrcaSlicer is forked from [Bambu Studio](https://github.com/bambulab/BambuStudio) by Bambu Lab and was first known as BambuStudio-SoftFever. Bambu Studio is forked from [PrusaSlicer](https://github.com/prusa3d/PrusaSlicer) by Prusa Research, which is from [Slic3r](https://github.com/Slic3r/Slic3r) by Alessandro Ranellucci and the RepRap community. OrcaSlicer also has many features from SuperSlicer by supermerill.

By far the largest part of this program is their work.

### Credits for ported code and ideas

What this fork took over on top of Snapmaker Orca 2.4.3:

| Project | Licence | What |
|---|---|---|
| [OrcaSlicer-FullSpectrum](https://github.com/ratdoux/OrcaSlicer-FullSpectrum) | AGPL-3.0 | Ideas: uncut gradient walls stay loops, slope limit of tilted passes, shares weighed by TD, a costly check only on request |
| [Snapmaker Orca 2.5.0-alpha](https://github.com/Snapmaker/OrcaSlicer/tree/release_2.5.0) | AGPL-3.0 | Idea: a pure stretch around every colour of a gradient |
| [EdgeSlicer](https://github.com/aceRage/EdgeSlicer) | AGPL-3.0 | Same fix: position of the prime tower in the object order |
| Kromacut | AGPL-3.0 | How much of the plastic behind shows through, and the blending for it |
| [OrcaSlicer](https://github.com/OrcaSlicer/OrcaSlicer) | AGPL-3.0 | Retract after outer wall, top surface expansion, slower small support lines, the idea to pull back over the tower ([18464](https://github.com/OrcaSlicer/OrcaSlicer/pull/18464)), staying high after a change when printing by object ([18153](https://github.com/OrcaSlicer/OrcaSlicer/pull/18153)); fixes from the numbers [16056](https://github.com/OrcaSlicer/OrcaSlicer/pull/16056), 16065, [16113](https://github.com/OrcaSlicer/OrcaSlicer/pull/16113), 16137, 16183 and [17335](https://github.com/OrcaSlicer/OrcaSlicer/pull/17335) |
| [Bambu Studio](https://github.com/bambulab/BambuStudio) | AGPL-3.0 | Values and official colours of Bambu Lab's filaments; the hidden wall after the seam |
| [Snapmaker/OrcaSlicer issue 1363](https://github.com/Snapmaker/OrcaSlicer/issues/1363) | (report only) | The detour around the prime tower; the code here is our own |

The changes in this fork were written with an AI assistant (Claude) and tried out on a real Snapmaker U1.

## Questions, bugs, security

Please use the [issues of this project](https://github.com/DerTrolli/Trolli-Slicer/issues), not those of Snapmaker or OrcaSlicer: they cannot help with changes made here. Security problems: see [SECURITY.md](SECURITY.md).

## License

Trolli Slicer is licensed under the GNU Affero General Public License, version 3, see [LICENSE.txt](LICENSE.txt). It is based on Snapmaker Orca by Snapmaker.

Snapmaker Orca is licensed under the GNU Affero General Public License, version 3. Snapmaker Orca is based on Orca Slicer by SoftFever.

Orca Slicer is licensed under the GNU Affero General Public License, version 3. Orca Slicer is based on Bambu Studio by BambuLab.

Bambu Studio is licensed under the GNU Affero General Public License, version 3. Bambu Studio is based on PrusaSlicer by PrusaResearch.

PrusaSlicer is licensed under the GNU Affero General Public License, version 3. PrusaSlicer is owned by Prusa Research. PrusaSlicer is originally based on Slic3r by Alessandro Ranellucci.

Slic3r is licensed under the GNU Affero General Public License, version 3. Slic3r was created by Alessandro Ranellucci with the help of many other contributors.

The GNU Affero General Public License, version 3 ensures that if you use any part of this software in any way (even behind a web server), your software must be released under the same license.

Orca Slicer includes a pressure advance calibration pattern test adapted from Andrew Ellis' generator, which is licensed under GNU General Public License, version 3. Ellis' generator is itself adapted from a generator developed by Sineos for Marlin, which is licensed under GNU General Public License, version 3.

The Bambu networking plugin is based on non-free libraries from BambuLab. It is optional to the Orca Slicer and provides extended functionalities for Bambulab printer users. This fork neither loads nor downloads it at the start.
