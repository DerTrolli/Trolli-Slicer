# Moving your data to a newer Trolli Slicer (or a later public fork)

## Where everything lives (Flatpak build)

`~/.var/app/io.github.Snapmaker.Snapmaker_Orca/config/Snapmaker_Orca/`

- `Snapmaker_Orca.conf`: app settings, recent projects, which printer is selected
- `user/default/{machine,filament,process}/`: your own presets, including the printer preset with the Moonraker address (`host_type`, `print_host`)
- `printers/`, `system/`, `cache/`, `log/`: downloaded or generated, safe to leave behind

Your projects (`.3mf`) and G-code files are wherever you saved them and are not touched by the app.

## What stays the same on purpose

Trolli Slicer keeps the Snapmaker Orca app ID (`io.github.Snapmaker.Snapmaker_Orca`), the settings folder name (`Snapmaker_Orca`), the profile compatibility version (`2.4.3`) and the 3MF `Application` tag. So a new Trolli Slicer build finds your existing settings and presets without any step, and projects saved by it open in stock Snapmaker Orca and the other way around.

## If a later public fork gets its own app ID

The settings folder then changes to `~/.var/app/<new app id>/config/<new key>/`. To carry everything over:

1. Close both apps.
2. Copy `Snapmaker_Orca.conf` and the whole `user/` folder from the old folder into the new one (copy, never move; keep the old folder as a backup).
3. Start the new app once. It rebuilds `system/`, `cache/` and `log/` itself.

A small script for these steps will be added when the new ID is decided. Back up the settings folder before switching builds.

## Keeping up with newer slicer versions

- Presets and projects stay compatible as long as the internal compatibility version (`Snapmaker_VERSION`) is changed on purpose and in step with the upstream profile bundles.
- Our changes are the commits on top of the upstream tag in this repository; when upstream releases a new version, port our changes onto it (see the open-source reuse notes in `trolli/docs/FORK-PLAN.md`, section 7.1).
