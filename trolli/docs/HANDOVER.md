# Handover: everything needed to continue this project

For a new agent or helper who has only this repository. Last updated: 2026-12-29, version 0.5.3.

## 1. In one minute

Trolli Slicer is a fork of Snapmaker Orca 2.4.3 (which comes from OrcaSlicer, Bambu Studio, PrusaSlicer and Slic3r), AGPL-3.0. It is made for the Snapmaker U1 (four toolheads): smooth colour gradients, plain upload over the home network, no account. Since 0.5.1 it is also about speed. It runs on Linux (Flatpak) and Windows (setup or ZIP).

| You want | Read |
|---|---|
| What it can do, and what is not tested | [README](../../README.md) |
| How each part works, in plain words | [HOW-IT-WORKS.md](HOW-IT-WORKS.md) |
| What changed in which version, and how it was tested | [CHANGELOG.md](../../CHANGELOG.md) |
| Open work and ideas, with sources | [TODO.md](TODO.md) |
| The next version, 0.6 | [PLAN-0.6-TEXTURES.md](PLAN-0.6-TEXTURES.md), newest text on branch `texture-0.6` |
| Speed: results and what was changed | [performance/](performance), start with [COMPARISON-0.5.3.md](performance/COMPARISON-0.5.3.md) and [OTHER-SLICERS-RESULTS.md](performance/OTHER-SLICERS-RESULTS.md) |
| All test projects and all measured runs | [../testkit/](../testkit), projects and raw logs at the release [`testkit-1`](https://github.com/DerTrolli/Trolli-Slicer/releases/tag/testkit-1) |
| The public web page | [../site/](../site) |

## 2. What the owner has decided

**Order of the versions:** 0.5.3 (speed, setup, updates) → 0.6 (the texture tool of OrcaSlicer 2.5.5 as the base, plus fixes and features of CNC Kitchen's BumpMesh). Wishes for 1.0: other printers (Anycubic Vyper, Bambu Lab and others), see TODO.md.

**Rules for the code**
1. Look first whether OrcaSlicer, Bambu Studio, PrusaSlicer, Snapmaker Orca, OrcaSlicer-FullSpectrum or another fork has it already. Port tested code instead of writing new code. Name the source and commit at the code and in the README under Credits. AGPL-3.0, GPL-3.0, MIT, BSD and Apache-2.0 are fine; without a licence, or "non-commercial": ask the owner.
2. Speed work must not change the G-code. One change at a time, measured alone. A change that brings nothing is taken out again.
3. Do not remove something only because it was a nuisance in one test. It may be there for a reason.
4. New special settings go into the *advanced* view. The simple view stays short.
5. New behaviour that changes prints is a switch, off by default, until it has been printed.
6. Only the Snapmaker U1 can be tested on real hardware. Other printers: copy official values unchanged, give source and reason for every difference, and mark them "Not tested on a real printer". Never judge them by the U1.
7. Values for see-through filaments that users voted on (not from the maker) are not shipped, see [FILAMENT-TD.md](FILAMENT-TD.md).
8. Brick layers have no function in the program. Before adding one, read the patent note in [plans-0.5/zshift.md](plans-0.5/zshift.md).

**Rules for working**
- Every build gets a number with three parts, an entry in CHANGELOG.md, a commit and a push. README and HOW-IT-WORKS.md are updated with it.
- Say what was tested and what was not, and always which two things were compared.
- Nothing is sent to other projects (bug reports, pull requests) and nothing new is made public without the owner's yes.
- Never send anything to a real printer in a test. There is a stand-in printer: `trolli/tools/vtest/mock_moonraker.py`.
- Nothing is deleted without asking; move it or make a backup.
- Commits use the GitHub noreply address. No e-mail addresses, local network addresses, names or keys in files.

## 3. Branches

| Branch | |
|---|---|
| `main` | the newest released version |
| `color-core` | work on the next version; becomes `main` with a release |
| `texture-0.6` | the texture tool, written but never compiled into the program |
| `windows-0.4.0` (old name, still in use) and other `windows-*` | a push builds the Windows version |
| `linux-build` and other `linux-*` | a push builds the Linux version |
| `installer-*` | a push tests the setup with small stand-ins |
| `gradient-step-*`, `wp-*`, `speed-proof`, `wintest` | history |

## 4. Build without the owner's computers

Everything can be built on GitHub's machines. Free for a public repository.

- **Windows:** push to `windows-0.4.0`, or Actions > Windows > Run workflow. About 80 minutes. The result has the setup, the ZIP, the tests and pictures of the window. Files: `.github/workflows/windows.yml`, `trolli/tools/build/windows-*`.
- **Linux:** push to `linux-build`, or Actions > Linux > Run workflow. Longer the first time, because all libraries are built. File: `.github/workflows/linux.yml`. **Not proven yet:** the first run (2026-12-29) ran out of memory in the libraries; since then it compiles fewer at once and has swap. Look at the newest run under Actions before you rely on it. The Linux package of 0.5.3 was built on the owner's laptop with the same script. The first push of a new branch may not start a run; push once more or start it by hand.
- **On your own Linux computer:** clone with `--recurse-submodules` into `~/build/trolli-slicer/snapmaker-orca-linux`, then `trolli/tools/build/server-build.sh build`. Needs podman, about 24 GB of memory for 6 parallel compiles (fewer with `MAKEJ=2`) and 60 GB of disk.
- After copying files with `rsync`, `touch` the changed ones, or make may skip them.

The version number is in `version.inc` (`TROLLI_VERSION`) and `src/slic3r/GUI/TrolliVersion.hpp`.

## 5. Test

| What | How |
|---|---|
| Unit tests | targets `trolli_gradient_tests`, `trolli_print_tests` (cmake option `-DTROLLI_TESTS=ON`); the Linux build runs the first one and stops if it fails |
| Same G-code as before | slice the set `development` of the test kit with both versions and compare the files without the lines that start with `;`. Seven projects are refused by every version on purpose (`f-raft`, `tops-chk-sup`, `e-support`, `speed-e-support`, `fin-a-byobj5`, `zshift-v-supzaa`, `zshift-v-paintzaa`), and `zshift-chk-fuzzy` is random on purpose |
| Speed against other slicers | `trolli/testkit/kit.py run`, or the full series with `trolli/tools/showcase` |
| Speed against the last version | in turns, one program at a time, nothing else running. A comparison with times from another hour is off by 5 to 9 % |
| Memory | differs by 10 to 30 % from run to run. Take at least six runs before calling it a change |
| Top and bottom directions | `trolli/tools/tests/layer_direction.py make`, slice, `check` |
| G-code faults (dips into the tower, travels, retractions) | `trolli/tools/tests/gcode` |
| The window without a screen | `trolli/tools/vtest` and `trolli/tools/lab/check/gui` (a virtual screen in a container) |
| The real setup and an update on Windows | push the commit to a branch `update-*`: installs the setup of the last finished Windows build, starts it, shows an update message, uninstalls (`windows-update-test.ps1`, once with a file that does not exist (`windows-tests/update.json`), once as a real update to the newest public release) |
| Every other script of the experiments | `trolli/tools/lab` (kept to trace the numbers, not made for use) |
| Presets of all printers | `trolli/tools/profilecheck` |

Never measure times while something compiles on the same computer.

## 6. Release a version

1. CHANGELOG entry, README, HOW-IT-WORKS, version number in both files.
2. Build Windows and Linux. Compare the G-code of both packages with the last version.
3. Merge into `main` and push.
4. Make a release `vX.Y.Z` with **exactly** these files. The first name is what the updater looks for; the two names without a number are what the web page links to:
   - `Trolli-Slicer-X.Y.Z-Windows-Setup.exe` and the same file as `Trolli-Slicer-Windows-Setup.exe`
   - `Trolli-Slicer-X.Y.Z-Windows.zip`
   - `Trolli-Slicer-X.Y.Z-Linux.flatpak` and the same file as `Trolli-Slicer-Linux.flatpak`
   The text of the release must start with plain sentences and simple `- ` lines, without bold type, headings or tables: the first part of it is what users see in the update message. (To do in 0.6: take the Markdown characters out in `GUI_App::check_github_release`.)
5. It must be marked "latest". A release with test data must **not** be (`gh release create ... --latest=false`), or the updater reads the wrong one.
6. The updater only accepts the setup if GitHub shows a SHA-256 and a size for it, and if the name fits the version. The rules are in `src/slic3r/Utils/ForkUpdate.hpp`.
7. Build the web page again (`trolli/site/README.md`).

## 7. State of 0.5.3 and what comes next

**Released on 2026-12-29, the repository is public since then.** Setup, ZIP and Linux package are at the release `v0.5.3`, all test data at `testkit-1`, the finished web page is in `trolli/site/public` (the owner puts it online on their own domain). Install, a refused download and a real update were tested on a clean Windows computer.

See the end of the 0.5.3 entry in the CHANGELOG for what was tested. Nothing since 0.5.0 has been printed yet.

**0.6, in this order:** merge 0.5.3 into `texture-0.6`; compile; run `trolli_texture_tests`, `trolli_gradient_tests`, `trolli_print_tests`; check that the G-code is the same as 0.5.3 when the tool is not used; look at the tool in a window; replace the small texture dialog of 0.5.0. Details in PLAN-0.6-TEXTURES.md on that branch.

**Known ideas for speed, not started:** a lower memory peak where several steps overlap; single small models, where PrusaSlicer is still ahead; the time to close the program. See OTHER-SLICERS-RESULTS.md.

**Slicing on the graphics card** was looked into and dropped by the owner: [GPU-SLICING-RESEARCH.md](GPU-SLICING-RESEARCH.md).

**Which prints would answer the open questions:** [TEST-PRINTS.md](TEST-PRINTS.md).

**Waiting for people:** a print with 0.5.x on the U1; a print on the Anycubic Vyper (thick seams on flat walls, see TODO.md).

**Bugs found in other projects, not reported yet** (ask the owner first): see "Fixed" in the CHANGELOG where it says "in the original too", and the edge fade of OrcaSlicer's texture tool in PLAN-0.6-TEXTURES.md.

## 8. What only exists on the owner's computers

Nothing needed for the work. For completeness: the finished G-code of the series (over 300 GB, `kit.py run` makes it again), compiled folders of old versions, and backups of the owner's own settings.
