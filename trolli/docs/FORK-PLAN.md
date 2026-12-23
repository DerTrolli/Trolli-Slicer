# Fork plan: an offline Snapmaker slicer for Linux (working title)

Status: DRAFT, written 2026-12-23 **before** most of the work and before this repository existed. It is kept for the research in section 7; the current state is in `../../CHANGELOG.md` and `TODO.md`. At the time of writing, nothing in sections 4 to 6 was built unless it says "done".
Base: Snapmaker's OrcaSlicer fork, tag v2.4.3 (AGPL-3.0, itself a fork of OrcaSlicer). 

## 1. Goal

A slicer with all of Snapmaker's presets and slicing functions, but with no Snapmaker account, no login, no cloud, no device screens and no Snapmaker server contact. It talks to printers the way an open Klipper printer is normally used: export G-code, or upload it over the printer's own Moonraker web API on the home network. Linux first (Flatpak), because that is what the owner runs.

## 2. Principles

1. Reuse before writing: if upstream OrcaSlicer or another AGPL fork already has a feature, take that code (section 7).
2. Keep every slicing function and preset. Remove only cloud, login, device and model-selection screens.
3. Every change is small, listed here, backed up as a patch, and tested before it replaces the daily version.
4. Nothing is published, pushed or renamed without the owner's explicit OK.

## 3. What exists today (done)

All of this is built and installed as the separate Flatpak branch `custom` next to the normal version (the desktop icon still opens the normal one):

| Feature | State |
|---|---|
| No login panel; Home shows New/Open Project and "Recently opened" | done, verified on a virtual screen |
| Device and Project tabs hidden (Home, Prepare, Preview remain; Calibration button kept) | done, verified |
| "Export each plate as G-code" (Print dropdown + File > Export) | done; 3 plates exported, plate 1 byte-identical to a normal export |
| Plain Moonraker upload (host type "Moonraker": test = `GET server/info`, upload = `POST server/files/upload`, port 8080 retried) | written and compiled; dialog not seen on screen; NOT tested against a real printer |
| Snapmaker web pages no longer load in the background | done (not separately verified) |
| Native title bar (window manager draws it, move and maximize work) | done in the build; the window requests full decorations (read from the window settings) |
| Dark splash screen | written in source, in the NEXT build |

Test method: a headless compositor with a copy of the settings and no network (scripts in `trolli/tools/vtest/`), so tests never touch the owner's desktop.

## 4. Work order (proposed)

### Step A: next build (small)
- Dark splash (written). Colours: background #2D2D31, title #EFEFF0 when dark mode is on.
- Re-test on the virtual screen, then switch the desktop icon (needs the owner's OK).

### Step B: update checker (small to medium)
Findings from reading the code:
- Today the check runs once per start in `GUI_App::post_init()` and from Help > "Check for Update". It POSTs to `api.snapmaker.com` with the Snapmaker login token and a device id, with a fallback to `meta-cfg.snapmaker.com`. On Linux it does nothing (platform string empty, silent return).
- The "Download" button only opens a browser; nothing is installed in-app on any system.
Plan:
- New `check_github_release()` (reuse upstream OrcaSlicer's GitHub-release parser, notify-only; GitHub allows 60 unauthenticated requests per hour per IP, which a check at start-up never reaches), modelled on the existing `check_new_version_sf`: `GET https://api.github.com/repos/<owner>/<repo>/releases/latest`; version = `tag_name` (strip a leading `v`), link = `html_url`, notes = `body`. Show a non-intrusive notification "Version X is available" with an "Open release page" button. Re-point the two call sites (`GUI_App.cpp` ~1183 and `MainFrame.cpp` ~2486).
- Do NOT send the device id or login token. The shared HTTP helper adds an `X-BBL-Device-ID` header and the OS version to every request; remove those at the source.
- Version rules: bump the numeric version for the fork (`2.4.3-fork1` would sort below 2.4.3), strip `v` from tags, and use semver for the "skip this version" check (the existing string compare breaks at 2.4.10).
- Remove `request_version_from_config` (login token), the force-upgrade path, and Snapmaker's `preset_updater->sync`, which also contacts Snapmaker servers.
- A Flatpak cannot replace itself, so "updater" means: the notice appears, and the update itself is a normal `flatpak update` from a self-hosted Flatpak repository (see Step E). A one-click "copy the update command" button is possible.

### Step C: gradient preview in Color Mixing (medium; direction lock is large)
Findings from reading the code (not yet tested at runtime):
- A gradient is a property of a project-wide mixed-filament row (`MixedFilament`: two component filaments, `gradient_start`, `gradient_end`), not of the paint. Only a direction can be chosen in the dialog (0.8 to 0.2 or 0.2 to 0.8, so the ends are never pure colours).
- The paint is only a per-triangle id. At slice time the gradient is stretched over the lowest to highest layer that carries any paint of that mixed filament on the whole object (gaps between patches included). So painting only a middle stretch gives the full gradient across just that stretch, not per stroke and not the whole part.
- It always runs along the bed's vertical axis (world Z after the model's rotation), by layer index, not millimetres.
- The 3D view shows one averaged colour (50/50, purple for blue + magenta) because the display colour has no gradient branch.
- Layer-height limits (`mixed_lower`/`mixed_upper`, defaults 0.04/0.16) clamp the split, so only a 0.2 mm base layer gives the full 0.8 to 0.2 range; at 0.1 mm it is about 0.4 to 0.6. A preview must apply the same clamp or it will overstate the contrast.
- "Rotate sideways, add gradient, rotate back keeps the direction" is FALSE today, because the axis is recomputed along bed Z at slice time.
Plan:
- Phase C1 (medium): show the real gradient on the model while painting, plus two marker lines for start and end. Per-fragment colour from the world height, a small colour table built on the CPU with the existing mixer function and the clamped ratio, new uniforms for z-min/z-max in the painting shaders and the Prepare-view shader. Files: `mm_gouraud.*` and `gouraud.*` shaders, `GLGizmoPainterBase.cpp`, `3DScene.cpp`, and the ratio formula pulled out into a pure function in `MixedFilament.hpp`. Approximate to about one layer (the exact range exists only after slicing).
- Phase C2 (large, needs a decision): direction lock. Store axis and extent per object in local coordinates in the 3MF, and make the slicer split each layer into bands or dither along that axis. Only worth it if C1 shows the vertical-only limit is a real problem.

### Step D: remove the remaining Snapmaker cloud pieces (medium)
Audit every outgoing request (`api.snapmaker.com`, `meta-cfg.snapmaker.com`, gateway/web pages, device registration, preset sync, "network plugin") and either delete or switch it off, then confirm with a no-network run that nothing breaks and with a capture that nothing is sent.

### Step E: publishing (after the owner approves name and licence)
- New app ID and name (section 7.3), Snapmaker logos replaced, licence notices added (section 7.2).
- Public repository (fork of Snapmaker/OrcaSlicer), README with: what is different, features, install, how to use Moonraker, credits to Snapmaker and OrcaSlicer, licence.
- CI builds the Flatpak and publishes a self-hosted Flatpak repository so `flatpak install` and `flatpak update` work (details in section 7 once researched).
- Releases carry the version number that Step B checks.

## 5. Acceptance checklist for every build
1. Starts; Home shows recent files, no login; tabs are Home/Prepare/Preview.
2. Slice a multi-plate project; "Export each plate" writes one file per plate; plate 1 matches a normal export byte for byte.
3. Window moves, maximizes, one title bar (needs a real desktop check).
4. Printer connect dialog lists Moonraker; Test works against a real printer; Print uploads and (optionally) starts.
5. No network traffic to Snapmaker hosts.

## 6. Open decisions for the owner
1. Name of the fork: a neutral name is safe, "Snapmaker Orca Offline" is risky (section 7.3). Should we ask Snapmaker for written permission first?
2. Switch the desktop icon to the custom build now?
3. Gradient: only the preview (C1), or also the direction lock (C2)?
4. Is the Moonraker upload expected to also start the print, or only upload?
5. Publish publicly now, or after the update checker and the cloud removal (Steps B and D)?
6. Settings: accept a new settings folder under the new app ID (one-time copy), or keep the old ID privately?

## 7. Upstream reuse, naming and licence
Research done 2026-12-23 from the public repositories and docs (links below). Facts only, not legal advice.

### 7.1 What upstream already has (reuse before writing)
Canonical upstream is now https://github.com/OrcaSlicer/OrcaSlicer (AGPL-3.0); Snapmaker's repository lists it as parent and is AGPL-3.0 too.

| Wanted feature | Upstream state | Decision |
|---|---|---|
| Export each plate as its own G-code | No. Issue #9040 asked for it and was closed "not planned" (https://github.com/OrcaSlicer/OrcaSlicer/issues/9040); the open PR #16773 merges all plates into ONE file, the wrong shape. PrusaSlicer 2.9 has "Export all G-codes" (https://help.prusa3d.com/article/multiple-build-plates-on-prusaslicer_823894). | Keep our own implementation (done). A good candidate to offer upstream as a pull request later. |
| Moonraker upload | Yes, in both. Snapmaker's `Utils/MoonRaker.cpp` already has a plain HTTP `Moonraker` class next to a separate `Moonraker_Mqtt` class; upstream `Utils/Moonraker.cpp` uses the same upload endpoint with a `print=true` option and a fallback to `printer/print/start` (https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/main/src/slic3r/Utils/Moonraker.cpp). | TODO: compare our small `MoonrakerHttp` class with upstream's `Moonraker.cpp` and adopt upstream's if it is equal or better (more tested). The reason we wrote our own: Snapmaker's plain class shows Snapmaker's pre-print dialog on "start print". |
| Gradient preview on the 3D model | No. Upstream 2.5 ported mixed filaments with a gradient mode (https://github.com/OrcaSlicer/OrcaSlicer/pull/15347), but the fade is shown in 2D swatches (sidebar, paint gizmo), not shaded on the model. Snapmaker's own guide says gradient-painted regions preview as one colour in Prepare (https://www.snapmaker.com/blog/getting-started-with-full-spectrum-slicing/). The community fork FullSpectrum (AGPL-3.0, https://github.com/ratdoux/OrcaSlicer-FullSpectrum) looks like swatch preview too (not confirmed). | Write it ourselves (Step C1). Reusable: the colour mixing maths (the FilamentMixer library is MIT, https://github.com/justinh-rahb/filament-mixer) and the swatch code. |
| Dark splash screen | Yes in upstream (PR #5257, picks `splash_logo_dark` by theme); Snapmaker's redesign deliberately went back to a fixed white splash (https://github.com/Snapmaker/OrcaSlicer/pull/512). | Our small change is already written. |
| Update check | Upstream parses GitHub-release JSON (`tag_name`, `prerelease`, `html_url`, `body`) and has an overridable URL; newer upstream signs requests and uses macOS Sparkle. Snapmaker's fork replaced it with its own server and a force-upgrade path. | Re-use upstream's GitHub-release parser, point it at our releases, notify only (Step B). |

### 7.2 Licence (AGPL-3.0, Snapmaker's LICENSE.txt is plain AGPL with no extra terms)
A public fork must: keep all copyright notices and the licence (section 4); mark prominently that the work was modified, with a date, release the whole work under AGPL-3.0, and keep legal notices in the interface (section 5); provide the matching source with any binary, by written offer for at least three years or by access (section 6); and, if users interact with a modified version over a network, offer them the source (section 13; marginal for a desktop slicer). Practical to-do: an "About" entry crediting Snapmaker and OrcaSlicer, the LICENSE file, a NOTICE with the modification statement, and the source repository linked from every release.

### 7.3 Name
- Snapmaker's repository has no trademark text, but its Terms of Use reserve the name and logo (sections 8.2 and 8.4, https://www.snapmaker.com/en-US/terms-of-use). A search snippet suggests a registered word mark for SNAPMAKER; that was not verified (the registry page could not be opened).
- Upstream Orca has no trademark policy in its README or contribution guide; forks already carry "Orca" or their own brand names (https://simplyprint.io/articles/orcaslicer-forks-compared). That is precedent, not permission.
- Clearly safest: a neutral descriptive name with neither "Snapmaker" nor "OrcaSlicer" as the product name, plus a factual line "based on Snapmaker Orca and OrcaSlicer, not affiliated with Snapmaker". Risky: "Snapmaker Orca Offline" (implies it is official). Unclear: names that start with "OrcaSlicer".
- Also change: the Flatpak ID `io.github.Snapmaker.Snapmaker_Orca` sits under Snapmaker's namespace, so the fork needs its own (for example `io.github.<owner>.<name>`). A new ID means a new settings folder (`~/.var/app/<new id>`); settings can be copied over once.
- Also replace Snapmaker logos and splash art in the fork.
- Name ideas that avoid both brand names (the owner decides; each needs a quick trademark search): "Beluga Slicer", "Narwhal Slicer", "Offline Slicer for U1" (the printer name used only as a factual description).
- To verify before publishing: the US trademark record, written permission from Snapmaker (the README lists support@snapmaker.com) and the Orca maintainers, which bundled images and printer pictures are Snapmaker assets, and that no non-free Bambu plugin libraries are bundled.

### 7.4 Distribution and updates (Flatpak, outside Flathub)
Per https://docs.flatpak.org/en/latest/hosting-a-repository.html: build with `flatpak-builder --repo=repo --gpg-sign=KEY`, run `flatpak build-update-repo --gpg-sign=KEY --generate-static-deltas --prune repo/`, serve `repo/` from any static host, and publish a `.flatpakrepo` file (and optionally a `.flatpakref` for one-click install). Users then add the remote once and get updates with `flatpak update`. Single-file bundles do not auto-update, which is what Snapmaker's releases use today. GitHub Pages works as the host but is limited to about 1 GB per site, and a build is about 120 MB, so old versions must be pruned. CI: the MIT-licensed `flatpak/flatpak-github-actions` builds bundles; publishing to Pages needs our own extra step (import the signing key from a secret, run `build-update-repo`, deploy). That last step is my inference, not documented.
