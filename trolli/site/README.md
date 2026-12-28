# The public page

`page.html` (texts in English and German, looks, the race) and `versions.js` (what each version brought) become `index.html`:

```
python3 trolli/site/build.py <grid.db of all slicers> <grid.db of the new version> <versions.json> [folder]
```

- `versions_run.py` measures the same projects with every version on one day (build server) and writes `versions.json`.
- `tests-0.5.2.html` is the older page with every single test, without the font from Google.
- The page loads nothing from other servers and sets no cookies. Keep it that way.
- Numbers in running texts that do not come from the data: the four groups under "Where the time went" (sums of the steps in `trolli/docs/performance/OTHER-SLICERS-RESULTS.md`), the 113 projects, and the texts in `versions.js`. Check them with every new version.
