# See-through values of filaments (TD)

TD = transmission distance in mm, higher = more see-through. From the data sheets Snapmaker offers for download ("Filament Hex Code & TD Value Table"), collected by the owner on 2026-12-24. Snapmaker: "for reference only and may vary slightly between filament batches and testing conditions".

## PLA Full Spectrum (4 kg, with gray): the set the owner prints with

The U1 reads these colour codes from the spools. The cube project of 2026-12-24 shows the colours of the White Edition instead.

| Colour | Hex | TD (mm) |
|---|---|---|
| Cyan | #08ABFB | 5.5 |
| Magenta | #D93B90 | 5.5 |
| Yellow | #F9ED3D | 9.5 |
| Gray | #9199A4 | 6.5 |

## PLA Full Spectrum White Edition (4 kg)

| Colour | Hex | TD (mm) |
|---|---|---|
| Cyan | #00C3FF | 6.8 ± 2 |
| Magenta | #F54399 | 8 ± 2 |
| Yellow | #FAE727 | 13.5 ± 2 |
| White | #F5F4F2 | 9.7 ± 2 |

## SnapSpeed PLA (1 kg)

| Colour | Hex | TD (mm) |
|---|---|---|
| Pearl White | #E2DEDB | 6 |
| Black | #080A0D | 0.1 |
| Gray | #8C9099 | 1 |
| Blue | #003776 | 0.2 |
| Red | #E72F1D | 1.8 |
| Purple | #6C5BB1 | 0.4 |
| Orange | #F97429 | 3.9 |
| Green | #2D9E59 | 0.6 |
| Yellow | #F4C032 | 4.9 |
| Brown | #6F4C2F | 0.1 |
| Pink | #FFC0CB | 2.2 |
| Cream | #FFF5E0 | 1.7 |
| Cool White | #D9DFE5 | 0.6 |
| Magenta | #F24574 | 2.7 |
| Sky Blue | #5EBDDB | 1.6 |
| Bright Yellow | #F8F81C | 4.5 |
| Olive Green | #AFC33C | 0.1 |
| Blue Gray | #94B7C9 | 0.3 |
| Warm Beige | #C19E86 | 1.1 |
| Cocoa Brown | #674B47 | N/A |

## Matte PLA (1 kg)

| Colour | Hex | TD (mm) |
|---|---|---|
| Ivory White | #FFFFFF | 3.4 |
| Lava Orange | #F78E0E | 2.9 |
| Sunburst Yellow | #F0BE02 | 3.3 |
| Carbon Black | #000000 | 0.2 |
| Moss Mist | #BEC9A5 | 2.6 |
| Pine Green | #519F61 | 0.3 |
| Engine Red | #DE1619 | 1.8 |
| Ash Grey | #485155 | N/A |
| Celestial Blue | #8BD5EE | 1.6 |
| Sakura Pink | #F3D6E5 | 2.3 |
| Watermelon Red | #FC6371 | 2.2 |
| Marine Blue | #0078BF | 0.1 |
| Latte Brown | #D3B7A7 | 0.5 |
| Butter Cream | #FEE5A5 | 3.6 |
| Violet Purple | #6600CC | 0.1 |
| Lavender Purple | #AE96D4 | 0.2 |
| Mocha Brown | #775C50 | 0.1 |
| Lime Green | #D4E458 | 2.2 |
| Olive Green | #68724D | 0.2 |
| Steel Blue | #2E4462 | 0.1 |
| Sky Blue | #56B7E6 | 1.4 |
| Terracotta Red | #D84B2E | 1.3 |
| Periwinkle | #ADB4E6 | 1.3 |

## More values that Snapmaker publishes

Same kind of table, same download folder (`https://s3.us-west-2.amazonaws.com/snapmaker.com/download/manual/`): `Silk+PLA+Hex+Code+Table.pdf` (14 colours), `PETG+HF+Hex+Code+Table.pdf` (13), `SnapSpeed+PLA+CMYK+Lithophane+Filament+Bundle.pdf` (4; its data sheet advises against using it for Full Spectrum mixing). PLA Translucent, PLA-CF and PETG-CF say N/A. Snapmaker's colour file `filaments_colours.json` (snapmaker-profiles on GitHub) has slightly different values for the Full Spectrum sets: 6.4, 5.0, 9.7, 7.65 (gray set) and 7.1, 7.8, 13.3, 9.3 (white set).

## Bambu Lab

No value published by Bambu was found in the data sheets and hex tables that could be opened (2026-12-24; wiki and store pages could not be read, PLA Matte sheets were not checked). Third parties disagree: PLA Basic cyan is 1.7 on one site and 8 on another. Only values with a count of measurements: PLA Basic Jade White 5.6 (4), Black 0.6 (4), PLA Matte Charcoal 0.6 (2), https://3dprintsbyvic.com/filaments. Open data that may hold more: Open Filament Database (MIT, field `transmission_distance`, 16,675 variants), SpoolmanDB (MIT, same field). How many entries have a value was not checked.

### Bambu PLA Matte, voted by users

From https://3dfilamentprofiles.com/filaments/bambu-lab/pla/matte (found by the owner, read 2026-12-24). The value with the most votes of the site's users, not from Bambu (Dark Red: 16 votes). The site turns programs away and its terms were not checked: do not ship this table with the slicer. Charcoal was measured as 0.6 elsewhere.

| Colour | Hex | TD (mm) |
|---|---|---|
| Apple Green (11502) | #C2E189 | 1.2 |
| Ash Gray (11102) | #9B9EA0 | 1 |
| Bone White (11103) | #CBC6B8 | 3 |
| Caramel (11803) | #AE835B | 1.5 |
| Charcoal (11101) | #000000 | 1.5 |
| Dark Blue (11602) | #042F56 | 1 |
| Dark Brown (11801) | #7D6556 | 2 |
| Dark Chocolate (11802) | #4D3324 | 0.1 |
| Dark Green (11501) | #68724D | 1 |
| Dark Red (11202) | #BB3D43 | 0.2 |
| Desert Tan (11401) | #E8DBB7 | 1.1 |
| Grass Green (11500) | #61C680 | 2 |
| Ice Blue (11601) | #A3D8E1 | 3.5 |
| Ivory White (11100) | #FFFFFF | 3.5 |
| Latte Brown (11800) | #D3B7A7 | 2 |
| Lemon Yellow (11400) | #F7D959 | 4 |
| Lilac Purple (11700) | #AE96D4 | 2 |
| Mandarin Orange (11300) | #F99963 | 3.2 |
| Marine Blue (11600) | #0078BF | 2 |
| Nardo Gray (11104) | #757575 | 1.5 |
| Plum (11204) | #950051 | 2 |
| Sakura Pink (11201) | #E8AFCF | 2.4 |
| Scarlet Red (11200) | #DE4343 | 2 |
| Sky Blue (11603) | #56B7E6 | 1 |
| Terracotta (11203) | #B15533 | 0.8 |

The same site for PLA Matte: density 1.31, flow 0.98, at most 22 mm3/s, pressure advance 0.02, nozzle 190-230 C, bed 35-45 C.

## Calculating with TD (research, 2026-12-24)

- TD is measured with light shining THROUGH the plastic. For a print looked at from the front, the distance that hides what is behind is about a tenth of it (Kromacut: `FRONTLIT_TD_SCALE = 0.1`, their own measurement of 8 filaments; AutoForge also uses 0.1). Cyan 5.5 would then hide after about 0.55 mm, yellow 9.5 after about 0.95 mm. To be checked with a test print.
- Layer over layer, from the back to the front, per colour channel in linear light: `T = 0.1 ^ (thickness / hiding distance)`, `colour = own * (1 - T) + behind * T`. Kromacut, AGPL-3.0: can be ported (`src/lib/autoPaintModel.ts`, `calibration.ts`).
- Mixed thin layers on a wall: Prusa's model, MIT (`prusa-fdm-mixer`): per channel in linear light `(sum share * colour ^ (1/3)) ^ 3` plus fitted corrections. No TD in it.
- OrcaSlicer-FullSpectrum, AGPL-3.0 (`FullSpectrumKSPairResidual.cpp`): Kubelka-Munk, share weighted by `TD_ref / TD`, so a more see-through filament counts less.
- Not to be copied: AutoForge (CC BY-NC-SA, non-commercial).
- Nobody found so far calculates lines side by side from TD.
