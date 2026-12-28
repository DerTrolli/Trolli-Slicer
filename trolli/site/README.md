# The public page

`page.html` (texts in English and German, looks, the race) and `versions.js` (what each version brought) become `index.html`:

```
python3 trolli/site/build.py <grid.db of all slicers> <grid.db of the new version> <versions.json> [folder]
```

- **`public/` is the finished page of the newest version, ready to upload to a web server.** Build it again with every release: `KITSIZE="563 MB" LOGSIZE="116 MB" python3 trolli/site/build.py trolli/docs/performance/comparison-0.5.2-grid.db.gz trolli/docs/performance/comparison-0.5.3-grid.db.gz trolli/docs/performance/versions-0.5.3.json trolli/site/public`
- The result is a folder that any web server can serve, with `index.html`, `cubes.jpg`, `icon.png`, `tests-0.5.2.html` and `data/`. Its address is in `build.py` (`SITE=https://... python3 build.py ...` for another one).
- The download buttons point to `releases/latest/download/Trolli-Slicer-Windows-Setup.exe` and `Trolli-Slicer-Linux.flatpak`, so **every release needs these two files with exactly these names**, next to the ones with the version number (the updater needs those).
- `data/` comes from `trolli/testkit/results/`; the test kit and the logs are at the release `testkit-1`, which must never be marked as "latest".
- `versions_run.py` measures the same projects with every version on one day (build server) and writes `versions.json`.
- `tests-0.5.2.html` is the older page with every single test, without the font from Google.
- The page loads nothing from other servers and sets no cookies. Keep it that way.
- Numbers in running texts that do not come from the data: the four groups under "Where the time went" (sums of the steps in `trolli/docs/performance/OTHER-SLICERS-RESULTS.md`), the 113 projects, and the texts in `versions.js`. Check them with every new version.
