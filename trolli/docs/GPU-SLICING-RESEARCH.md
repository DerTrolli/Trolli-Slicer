# GPU slicing for Trolli Slicer: research result

2026-12-24. Information only: no code was changed for this.

# 1. Ranked shortlist and checks

**VERDICT**
- **No existing GPU option is worth porting to make slicing faster.** I tried to disprove this and could not.
- The three agents missed or misjudged two better CPU options:
  1. **A small fix (PR 16113) that one agent said to skip.** The timing data suggests it would save about 9% on the user's own real project.
  2. **Snapmaker has already moved to Clipper2** in its public v2.5.0-alpha (17 Dec 2026). The largest general speed-up can therefore come with a base update instead of a 60-file port.
- I built and timed nothing. The gains for this user are estimates from the timing study.

Fork paths below refer to branch `wip/0.3.0-first-attempt`.

## Ranked shortlist

**1. PR 16113: skip the unused "curled wall" estimate. YES, do first.**
- **What:** the fork runs this single-threaded step whenever overhang speed is on (src/libslic3r/PrintObject.cpp:684-707). Its result is only read when "slow down for curled perimeters" is on (GCode/ExtrusionProcessor.cpp:69, GCode.cpp:8670).
- **Why the earlier advice was wrong:** it relied on the program default, which is on (PrintConfig.cpp, from line 1301). All 21 Snapmaker process profiles that mention the option set it to "0", including the U1 ones (submodules/Profiles/Snapmaker/process). It is also "0" in the five test projects I opened, including the user's real one and the gradient cube.
- **Gain (measured time of the step that would disappear):**

| Model | Saving | Share of slice |
|---|---|---|
| names_nt (real project) | 2.20 of 24.8 s | about 9% |
| bunny_normal | 0.70 of 20.2 s | about 3.5% |
| benchy_big | 0.39 of 26.8 s | about 1.5% |
| gradient cube | almost nothing | - |

- **Effort:** very small, by hand. Add the second condition and clear old curled lines in the `else` branch. The fork reads settings through `get_value_at`, so the patch will not apply as is.
- **Risk:** low. It was merged upstream on 4 Oct 2026, and a reviewer called the G-code byte-identical. Snapmaker's 2.5.0-alpha lacks it.
- https://github.com/OrcaSlicer/OrcaSlicer/pull/16113

**2. Small CPU fixes: PR 16183, Bambu PR 13817, PR 16733. YES, after item 1.**
- **16183** (stops copying settings): its author reports 1.7 to 4.7%. The part I read only turns copies into references.
- **13817** (many small islands per layer): 1,916 to 1,163 s over 53 projects, which is 39%. However, 30 of the 53 changed by 1 s or less, and the big wins are reliefs and HueForge panels. Expect little on ordinary models.
  - The old code and the helper functions it needs are all in the fork (ClipperUtils.hpp:320-322 and 435; Fill.cpp around 1294; PrintObject.cpp:2142).
  - It is still open and unreviewed. A loop may start at a different point.
- **16733** (objects with thousands of parts): 101.8 to 20.1 s on a 6,948-part map. It is irrelevant to normal models.
- **Effort:** small. **Risk:** low, medium for 13817.
- https://github.com/bambulab/BambuStudio/pull/13817, https://github.com/OrcaSlicer/OrcaSlicer/pull/16183, https://github.com/OrcaSlicer/OrcaSlicer/pull/16733

**3. Clipper2, by moving to Snapmaker 2.5.0. LATER, when it is stable. Do not port PR 15969 separately.**
- **Evidence:** the v2.5.0-alpha source uses Clipper2 2.0.1 with the tbbmalloc patch. 692 of 851 added libslic3r lines from PR 15969 (81%) are present there. Snapmaker's `main` and v2.4.3 do not have it.
- **Gain:**
  - The author measured 35% less time on a **Ryzen 5 5600X**, the same CPU generation as the user's 5800X. A reviewer measured 40% on an i5-13600K.
  - Both timed only the core slicing step, not loading or export. One Arachne plus tree-support case gained only 9%.
  - My estimate for the real project is 25 s down to roughly 19 to 22 s, if Clipper itself becomes 1.5 to 3x faster.
- **Effort:** large.
  - The fork changed 64 source and build files. Of the 62 code files I compared, 42 also changed between Snapmaker 2.4.3 and the alpha.
  - The heaviest overlaps are Plater.cpp, MixedFilament.cpp, PrintObjectSlice.cpp and GCode.cpp, which is where the gradient work lives.
- **Risk:** medium to high. It is an alpha and lacks one commit from 2.4.3. Upstream 2.5.0 had a case that took 30 minutes or more (one large flat part among many small ones), fixed in 2.5.3 by PR 17967. I did not check whether the alpha is affected.
- https://github.com/OrcaSlicer/OrcaSlicer/pull/15969, https://github.com/Snapmaker/OrcaSlicer/releases/tag/v2.5.0-alpha, https://www.orcaslicer.com/wiki/releases/release_2_5_3.html

**4. Tree-support PRs 17250 and 17248. LATER, only if non-organic tree supports are used often.**
- **Gain:** 17250 took a bunny from 720.7 to 159.4 s (Tree Strong) and from 194.5 to 90.9 s (Tree Hybrid). 24 of its 29 projects showed only noise.
- **Caveat:** measured on a Clipper2 build, so do this after item 3. Neither is in the alpha.
- **Effort:** small to medium. **Risk:** low to medium, because outlines change very slightly.
- https://github.com/OrcaSlicer/OrcaSlicer/pull/17250

**5. GPU: OrcaSlicer draft PR 14943 (also Extreme-Slicer and Bambu PR 12989). NO.**
- **Gain:** none. Making its targets completely free gives at most about x1.006 in the timing study, and its author saw no significant improvement.
- **Effort:** medium. **Risk:** new driver and build dependencies for no benefit.
- https://github.com/OrcaSlicer/OrcaSlicer/pull/14943

**Left off the list**
- **PR 15985 (painted models): later at best.**
  - The first report missed the most relevant test, a Ryzen 5 5600X: three colour-painted models gained only 8% and 20 ordinary models 2%. The huge gains are on extreme relief plates.
  - It also changes the colours of some painted areas, a poor trade for gradient prints. https://github.com/OrcaSlicer/OrcaSlicer/pull/15985
- **PR 17335 (objects in parallel): not now.** The real project has one object per plate, so it would gain almost nothing.
- **libvgcode: a separate project, for preview only.** It is a real GPU improvement but does not speed up slicing. It is not in Snapmaker's alpha either.

## Claims checked

| Claim | Result |
|---|---|
| PR 14943 cannot win because the CPU computes everything first | **Confirmed for infill** (GpuBatchSafety.hpp, `dispatch_checked_vertical_batch`). **Partly wrong for trees:** there the CPU re-checks only the GPU's rejections, afterwards. The conclusion stands. |
| PR 14943 is an open draft with no proven speed-up | **Confirmed** |
| "Skip 16113, expect nothing" | **Wrong**, see item 1 |
| Clipper2 needs a port or some newer base | **Incomplete:** Snapmaker's own alpha already has it |
| PR 15969 gives 35% less slicing time | **Confirmed**, and independently reproduced by a reviewer |
| PR 13817 gives 39% | **Confirmed as the author's number**, not independently reproduced |
| Elysian Studio on an RTX 4090: CPU 17.0 ms, CUDA 17.3 ms | **Confirmed** in its README (self-reported) |
| CUDA licence conflicts with open-source licences | **Quote confirmed** (https://docs.nvidia.com/cuda/eula/index.html). The legal effect on an AGPL program is **unverifiable** here |
| No GPU library replaces Clipper | **Not disproved.** My searches found only research code and CPU libraries |

## Timing study
- **The Amdahl arithmetic is correct.** I recomputed it from the listed shares. The only difference is Clipper plus Voronoi on bunny_tree: I get x5.0 against its x4.8, from slightly different grouping.
- **The infill figure (0.01 to 0.05%) rests on very few samples.** The conclusion still holds, because all straight-line infill code plus the Clipper work under it is only 0.2 to 2.3%.
- **"Waiting takes 45 to 75% of the machine" overstates the spare capacity.** It counts 16 threads on 8 real cores, and going from 8 to 16 threads gained only 5 to 15%.
- **The per-function shares of 16-thread time are estimates** based on a 1-core profile, as the study says.
- **It timed the curl estimate but did not notice the result was unused** in these projects.

## Search for a missed GPU option
- **"Elegoo Slicer Turbo Slice":** elegooslicer.com claims Vulkan/Metal compute cuts slicing by 30 to 45%. **Not supported.** The site calls itself fan-made. The official repository's 20,142-file list shows no compute shaders, CUDA or Vulkan files, and the eight core files I searched contain no GPU compute code.
- **OpenDRC (GPU chip-layout checker):** open source, but I found no sign that it does polygon offsetting or merging. I did not read its code.
- **A faster memory allocator:** little to gain. Standard memory calls are only 3 to 7% of 1-core CPU time, and Clipper already uses tbbmalloc.

## Suggested order
1. PR 16113, then 16183.
2. PR 13817, with before-and-after G-code checks. Add 16733 only if many-part models matter.
3. Wait for a stable Snapmaker 2.5.0 and move the fork to it.
4. Measure again before considering anything else.

## Not confirmed
- Real gains on the 5800X for any of these changes.
- Whether Snapmaker's Clipper2 version is as fast as upstream's.
- How stable the alpha is for mixed-filament and gradient prints.
- Whether the fork's older installed build behaves exactly like the current branch.

# 2. Existing slicers and pull requests

**Answer:** I found no existing GPU code that would make this fork slice faster. The only slicer GPU code that could be ported (OrcaSlicer PR 14943 and its Bambu Studio twin 12989) cannot win by design. The CPU works out every answer itself before the GPU is asked, then compares the two. The realistic speed-ups are CPU changes already written for OrcaSlicer and Bambu Studio, and almost none of them are in this fork.

**GPU options**
- **PR 14943 / Extreme-Slicer / Bambu PR 12989:** one author and essentially the same code, all still draft.
  - It covers only the crossing arithmetic for straight-line infill (CUDA or Vulkan), plus a Vulkan pre-filter for non-organic tree supports.
  - The author saw no significant speed-up on an RTX 4080 Laptop.
  - It would fit the fork with little work, but there is nothing to gain.
- **Elysian Studio (Rust):** its own RTX 4090 test shows 17.3 ms with CUDA against 17.0 ms on the CPU. That step is under 1% of a slice.
- **Other GPU work:** I found none in pull requests of OrcaSlicer, Bambu Studio, PrusaSlicer, SuperSlicer, CuraEngine, Slic3r or Snapmaker Orca. The other GPU slicer projects I found are for resin printers, are empty, or use the GPU only for display.

**CPU speed-ups worth porting, in my suggested order**
1. **Small and self-contained:** Bambu PR 13817 (reliefs and many small islands, 39% less total time over 53 models; still open and unreviewed) and PR 16733 (objects with thousands of parts). PR 16183 is trivial and saves 2 to 5%.
2. **Tree supports, if used:** PR 17250 (up to 4.5x), PR 17249 (up to 5.2x) and PR 17248 (up to 11x). The large gains are on a few models only.
3. **Painted models:** PR 15985 is the most relevant to painting. It is a big port, and it changes the output of painted models slightly, so gradient prints would need re-checking.
4. **Several different objects on a plate:** PR 17335, about 24% for 32 different-sized objects on a Ryzen 9 5900X. It saves only 0.6 to 2% for one large object or same-size copies.
5. **Largest general gain:** PR 15969 (new clipping library, 35% less slicing time on the author's test set). It is also the largest and riskiest port.

**Already in the fork:** the main part of PR 14166. Snapmaker wrote its own version of that fix.

**How I checked the fork:** I compared the lines each change touches with branch `wip/0.3.0-first-attempt`. "X of Y places fit" means the old code was found there. It is a text match, not a compile, so real effort may be higher.

**Not confirmed**
- Nothing was built or timed on a Ryzen 7 5800X or RTX 4090. All numbers come from the pull request authors or reviewers, and percentages from different pull requests cannot be added together.
- Codeberg refused my searches (rate limit). GitLab and Gitea were searched by project name and description only. GitHub code and private branches were not searched.

#### OrcaSlicer draft PR 14943: CUDA/Vulkan infill intersections and tree-support pre-filter
https://github.com/OrcaSlicer/OrcaSlicer/pull/14943

- **what it does:** Stage 1: in FillRectilinear.cpp, slice_region_by_vertical_lines(), it sends the arithmetic for where infill scan lines cross outline edges to CUDA or Vulkan. The kernel does only a few integer operations per crossing. Stage 2 (Vulkan only): in TreeSupport::drop_nodes(), it rejects tree branches whose bounding box misses every outline box. Walls, clipping, sorting, path building and organic supports stay on the CPU. Why it cannot be faster: dispatch_checked_vertical_batch() in Gpu/GpuBatchSafety.hpp first computes every result on the CPU in 256-bit arithmetic, then runs the GPU, then compares all fields. CUDA calls also sit behind one global lock.
- **maturity:** Open draft, 34 commits, last updated 2026-11-14, and GitHub reports merge conflicts. No maintainer verdict on the approach. Open problems: no full Windows build of the current code, no real-device fault test, occasional CUDA start-up timeouts, and tree-support GPU counters were zero in every recorded run, so that part is unproven.
- **licence fit:** AGPL-3.0, same as the fork. The CUDA runtime library is proprietary NVIDIA code; whether it may be shipped with an AGPL build was not checked. Vulkan avoids that question.
- **integration effort:** Touches 3 existing source files plus a new Gpu folder (about 3,000 lines) and cmake/GpuSlicer.cmake. In the fork, 7 of 9 places fit: all 5 in FillRectilinear.cpp, the CMake one, and 1 of 3 in TreeSupport.cpp. CUDA needs the CUDA toolkit at build time (no NVIDIA card needed to compile) and libcudart shipped in the Flatpak. Vulkan needs only headers, the loader and glslc, and glslc is present in the installed GNOME 49 SDK. libcuda is present in the installed Flatpak NVIDIA extension. Off by default at build time and at run time (SLIC3R_GPU_BACKEND). It falls back to the CPU on errors, though a driver call that hangs cannot be recovered. Results are exact because each one is checked against the CPU.
- **measured gain:** No speed-up. The author reported no significant improvement on a Core Ultra 9 185H with an RTX 4080 Laptop GPU (comment of 2026-07-28, earlier version of the code). No timing exists for the current code.
- **verdict:** Do not port for speed. It is the most portable GPU code found, but its safety design guarantees extra work on top of the CPU path.

#### Extreme-Slicer (mk0000001)
https://github.com/mk0000001/Extreme-Slicer

- **what it does:** The same author's OrcaSlicer fork and the source of PR 14943 (branch agent/vulkan-next). The gpu_geometry.md on that branch describes the same two stages. I found no additional GPU stage.
- **maturity:** 1 star, no releases seen. The main branch dates from 2026-07-23 and the first 20 listed branches were last touched on or before 2026-11-06. A second repository, OrcaVulkanSlicer, is empty.
- **licence fit:** AGPL-3.0, inherited from OrcaSlicer.
- **integration effort:** Same as PR 14943. The fork identifies itself as based on 2.5.0-dev, which is newer than this fork's base. Not every branch was read.
- **measured gain:** none found
- **verdict:** Adds nothing beyond PR 14943.

#### Bambu Studio draft PR 12989
https://github.com/bambulab/BambuStudio/pull/12989

- **what it does:** The same author's GPU code adapted to Bambu Studio: the same Gpu folder and the same two stages.
- **maturity:** Open draft from 2026-11-05, last updated 2026-11-06, no reviews and no comments. The author reports 9 of 10 test groups passing on earlier code, with 3 filament-group checks failing.
- **licence fit:** AGPL-3.0.
- **integration effort:** 8 of 9 places fit the fork (FillRectilinear.cpp 6 of 6, CMake 1 of 1, TreeSupport.cpp 1 of 2), slightly better than the Orca version. Same build needs and same CPU fallback.
- **measured gain:** None. The author claims no speed-up and mentions slower grid-infill GPU results in older tests on another slicer (QIDI).
- **verdict:** Do not port, for the same reason as PR 14943.

#### Elysian Studio GPU contour pass
https://gitea.com/tyler274/elysian-studio

- **what it does:** A Rust rewrite of Bambu Studio. The GPU only cuts triangles with layer planes, through Vulkan or optional CUDA. Joining the pieces, clipping, walls, infill and supports stay on the CPU.
- **maturity:** 0 stars, one main author, last commit 2026-12-18. CUDA matched the CPU on every layer. Vulkan did not: 2,972 of 3,003 layer comparisons differed on one model. Vulkan falls back to the CPU when no adapter exists; CUDA fails with an error instead of falling back.
- **licence fit:** AGPL-3.0-or-later, compatible in principle.
- **integration effort:** High. It is Rust, not C++, and the CUDA path needs a pinned Rust CUDA toolchain. In the fork it would mean a new Rust dependency or a rewrite of the kernel.
- **measured gain:** By its author, RTX 4090 with a 32-thread CPU, 38,414 triangles and 143 layers: CPU 17.0 ms, CUDA 17.3 ms, CUDA Tile 19.6 ms, Vulkan 84.3 ms. Toolpaths take about 3,400 ms, so the step is under 1% of the slice.
- **verdict:** Do not port. It is useful as evidence: on the user's own card model, this stage gains nothing.

#### Other GPU projects found in the wider search
https://github.com/crainpd/gk3-slicer

- **what it does:** gk3-slicer (GPL-3.0) draws resin layers with CUDA for one resin printer. zslice (AGPL-3.0, Zig, https://github.com/beetlebugorg/zslice) is a new FDM slicer whose README mentions Vulkan for its app, not for slicing. DolphinSlicer (https://github.com/Nandaje/DolphinSlicer) advertises OpenGL ES acceleration on Android; its code was not read. GH-CUDA (MIT, https://github.com/buddhi1/GH-CUDA) is a polygon clipping research code, already covered in the earlier findings.
- **maturity:** All small: 0 to 11 stars. Title and description searches for CUDA, OpenCL and GPU acceleration in seven slicer repositories returned only PRs 14943 and 12989.
- **licence fit:** Mixed: GPL-3.0, AGPL-3.0, MIT, and none stated for DolphinSlicer.
- **integration effort:** Not portable to FDM toolpaths without writing new code. Resin slicers produce pixel images, not paths.
- **measured gain:** none found for GPU use in FDM slicing. zslice claims about 0.3 s for a full 3DBenchy slice on 8 cores (self-reported, not a GPU claim).
- **verdict:** Nothing to integrate.

#### CPU: OrcaSlicer PR 15985, faster slicing of heavily painted and fragmented layers
https://github.com/OrcaSlicer/OrcaSlicer/pull/15985

- **what it does:** Works on small neighbourhoods instead of the whole layer, cuts large clipping jobs into tiles, and runs colour separation, surface detection, vertical shells and walls in parallel. Also speeds up seam placement and travel ordering.
- **maturity:** Merged 2026-10-21. A follow-up crash fix, PR 16774, is needed if PR 16291 is also present. Known side effect: painted models come out slightly different. On one city map about 1.5% of the printed area got a different filament, and on another model the first layer's tool order changed.
- **licence fit:** AGPL-3.0, same as the fork.
- **integration effort:** Not in the fork. 17 existing source files, no new dependency. 46 of 69 places fit: PrintObject.cpp 19 of 23, MultiMaterialSegmentation.cpp 8 of 12, ClipperUtils.cpp 0 of 9. OrderingStrategies.cpp does not exist in the fork. The final version assumes Clipper2, while the fork has only Clipper1. The first 15 commits came before the PR's Clipper2 commit and look like the better starting point; I did not test them. The fork's gradient code changes PrintObject.cpp and MultiMaterialSegmentation.cpp too, so conflicts are likely.
- **measured gain:** By the PR author (hardware not stated): painted plate at 0.1 mm with 2000k triangles 1447 s to 587 s; same plate at the default 750k 99.5 s to 85.6 s; unpainted 523 s to 430 s. By a reviewer on an i5-13600K: 7,000-part painted city map 193 s to 102 s.
- **verdict:** Best match for someone who paints models, but plan it as its own project. Port the colour-separation part first and compare gradient prints before and after. At default detail the gain is modest (about 14%).

#### CPU: Bambu Studio PR 13817, models with many small islands per layer
https://github.com/bambulab/BambuStudio/pull/13817

- **what it does:** Skips or shrinks clipping when small islands are compared with the whole layer. Changes ExPolygon::overlaps, Layer::make_fills and discover_vertical_shells.
- **maturity:** Open since 2026-12-21, one commit, no review yet. Comes with 4,032 checks. Output is equal apart from rounding: 4 of 63.3 million overlap results differed, and infill loops may start at another point.
- **licence fit:** AGPL-3.0.
- **integration effort:** Not in the fork. 3 source files, no new dependency. 2 of 3 places fit directly; the third (Fill.cpp line 1294) still has the slow call and needs a small hand edit. It overlaps with PR 15985, so choose one approach for those functions.
- **measured gain:** By the PR author on a 32-core Linux machine, 53 real projects: 1,916 s to 1,163 s in total (39% less). 23 models were 14 to 65% faster; the other 30 changed by 1 s or less.
- **verdict:** Best effort-to-gain ratio found. Good first candidate, with careful testing because nobody has reviewed it yet.

#### CPU: OrcaSlicer PR 15969, switch from Clipper1 to Clipper2
https://github.com/OrcaSlicer/OrcaSlicer/pull/15969

- **what it does:** Replaces the polygon clipping library used by nearly every slicing step, with faster memory allocation and one-pass results.
- **maturity:** Merged 2026-10-02. Later fixes were needed for misplaced holes (commit 651eed3 in PR 15985), and Clipper2 was updated again in PR 18293. PR 17384 builds on it: 1.62x on one mixed-filament project, 1.11x on average over 15 slow projects.
- **licence fit:** AGPL-3.0. Clipper2 itself uses the Boost licence (from general knowledge, not checked here).
- **integration effort:** Not in the fork: deps_src contains only the old clipper, and there is no Clipper2Utils. Very large, about 60 files. 134 of 160 places fit, but the whole Clipper2 library and its wrapper must be added first, and Snapmaker's own mixed-filament code would need checking.
- **measured gain:** By the PR author: 35% less slicing time and 23% less CPU time on the test set. 3DBenchy with classic walls 1,751 ms to 473 ms; Stanford Bunny with classic walls 1,727 ms to 1,244 ms.
- **verdict:** Largest general gain, highest risk. It is more sensible to get it by moving to a newer Snapmaker or OrcaSlicer base than to port it alone.

#### CPU: OrcaSlicer PR 17335, objects processed in parallel
https://github.com/OrcaSlicer/OrcaSlicer/pull/17335

- **what it does:** Runs walls, infill, ironing and other steps for all objects on the plate at once, plus several smaller speed-ups (seams, conflict check, ray casts).
- **maturity:** Merged 2026-11-21 with a detailed review. G-code is byte-identical for a fresh slice in the author's 80 configurations. Related data-race fixes are in PR 17388 (merged) and PR 16061 (still open).
- **licence fit:** AGPL-3.0.
- **integration effort:** Not in the fork: Print::process() (Print.cpp around lines 2512 to 2580) still handles objects one after another, except for supports. 22 of 41 places fit. The conflict-check and PrintBase parts fit fully; the central Print.cpp part fits 0 of 7 and needs hand work. The Clipper2 part does not apply. Mixed-filament code would need checking for thread safety.
- **measured gain:** By a reviewer on Windows with a Ryzen 9 5900X: 32 different-sized objects 26.57 s to 20.02 s; a 5-plate project 32.50 s to 20.37 s; same-size copies or one large object 0.6 to 2%. By the author on an Apple M5 Max: 9.3% over the whole set.
- **verdict:** Worth it only if plates often hold several different objects. Memory use rose about 9% at 32 objects, and heavy painting was not tested.

#### CPU: OrcaSlicer tree-support series (PRs 17248, 17249, 17250, 17251, 17252, 18246)
https://github.com/OrcaSlicer/OrcaSlicer/pull/17250

- **what it does:** Removes repeated or oversized clipping work in the slim, strong and hybrid tree styles. Organic trees use other code and do not benefit.
- **maturity:** All merged between 2026-11-06 and 2026-12-15. The authors say 17248 to 17252 can be merged in any order. 17248, 17249 and 17251 were reported byte-identical, apart from one project with run-to-run noise. 17250 changes outlines slightly (total extrusion within 0.034%).
- **licence fit:** AGPL-3.0.
- **integration effort:** None are in the fork. Mostly one file each, no new dependency. 17250 fits 3 of 3 places, 17248 fits 2 of 3, 17249 fits 1 of 5; 17251, 17252 and 18246 fit 0 directly and need hand porting.
- **measured gain:** By the PR author on 8 cores: 17250 Stanford bunny Tree Strong 720.7 s to 159.4 s; 17249 Wing Tree Hybrid 261.3 s to 50.5 s; 17248 Duct Tree Hybrid 187.7 s to 16.4 s. Most other projects showed no change. Measured on a Clipper2 base, so the fork may differ.
- **verdict:** Good value if non-organic tree supports are used. Start with 17250 and 17248.

#### CPU: OrcaSlicer PRs 16733 and 16741, many-part objects and finely detailed reliefs
https://github.com/OrcaSlicer/OrcaSlicer/pull/16733

- **what it does:** 16733 speeds up deciding which parts of an object touch (for the brim). 16741 speeds up finding which object an extrusion belongs to during export, and internal bridge detection on reliefs.
- **maturity:** Merged 2026-10-21 and 2026-10-22. G-code byte-identical on the tested projects; 16741 names one accepted exception for slivers thinner than about 16 micrometres.
- **licence fit:** AGPL-3.0.
- **integration effort:** Neither is in the fork; the slow doesVolumeIntersect/groupingVolumes code is still in PrintObjectSlice.cpp. 16733: one file, 4 of 5 places fit. 16741: the PrintObject.cpp part fits 4 of 4, but the export part fits 0 of 3 and needs ConnectedBodies.cpp/.hpp, which the fork lacks.
- **measured gain:** By the PR author: 16733 city map with 6,948 parts 101.8 s to 20.1 s (Core Ultra 7 270K Plus) and 265 s to 18.4 s (Apple M5 Max). 16741 relief about 108 s to 54 s (Apple M5 Max) and about 116 s to 65 s (Windows); other projects between no change and about 35 to 40%.
- **verdict:** Port 16733 early: small and safe. Take the bridge-detection part of 16741 if reliefs are printed.

#### CPU: G-code export and small fixes (PRs 16183, 16026, 16028, 16031, 16050, 16108, 16167, 16113, 17547, 18103)
https://github.com/OrcaSlicer/OrcaSlicer/pull/16026

- **what it does:** Many small savings: no repeated copying of the settings (16183), faster settings lookups (16026, 16028), overhang distances computed in parallel (16050), cheaper text writing (16031, 16108, 16167), faster crossing-line infill (17547) and faster grid-style normal supports (18103). 16113 skips an estimate that is unused when 'slow down for curled perimeters' is off.
- **maturity:** All merged between 2026-09-30 and 2026-12-20. PR 18102 (similar) is still open.
- **licence fit:** AGPL-3.0.
- **integration effort:** None are contained as a whole; a few places of 16031, 16108 and 16167 already match. Places that fit: 16183 8 of 8, 18103 9 of 10, 16026 3 of 7, 16050 6 of 20, 16031 6 of 19, 16108 11 of 45, 16028 2 of 17, 16167 1 of 14, 17547 1 of 3. The export ones collide with Snapmaker's changes and the fork's own changes in GCode.cpp.
- **measured gain:** By the PR authors: 16183 1.7 to 4.7% of slice plus export; 16026 7 to 26% of export only; 16050 up to 17% of export only (i5-13600K). 17547 11 to 18% of slicing for single-line patterns (Ryzen 9 5900X). 18103 2 to 16% in four support-heavy cases (Apple M6). 16113 up to 9%, but the fork turns that slowdown on by default (PrintConfig.cpp line 1316), so expect nothing at default settings.
- **verdict:** Take 16183 now (trivial) and 18103 if normal supports are used. Skip 16113. The export patches save fractions of a second per slice in the tested cases, so they are low priority.

#### CPU: OrcaSlicer PR 14166, compile text patterns once
https://github.com/OrcaSlicer/OrcaSlicer/pull/14166

- **what it does:** Stops rebuilding search patterns for every Klipper speed-limit line while the finished G-code is analysed.
- **maturity:** Merged 2026-06-16.
- **licence fit:** AGPL-3.0.
- **integration effort:** The main part is already in the fork in Snapmaker's own form: process_SET_VELOCITY_LIMIT uses static patterns plus a fast parser (GCodeProcessor.cpp from line 3951), added with Snapmaker 2.4.3. Only a rare purge-tag pattern (line 2062) is still rebuilt each time.
- **measured gain:** By the PR author on a 16-core Linux machine with a Klipper profile: 3DBenchy 8.90 s to 5.61 s; 16 Benchys 78.46 s to 27.32 s. The fork should already have most of this gain (not measured).
- **verdict:** Nothing to do.

#### CPU: Karaza slicer patch for the old Clipper library
https://github.com/karazas-group/karazas-slicer

- **what it does:** Two fixes inside Clipper1, the library this fork still uses: it avoids useless spikes when offsetting very finely sampled curves, and it stops re-walking whole outlines to find their lowest point.
- **maturity:** 0 stars, 34 commits, October 2026, one shop's browser slicer based on OrcaSlicer 2.4.2. Author's checks: same filament weight on all test cases, and the second fix gave the same output on 4,000 random clipping jobs.
- **licence fit:** Problem: AGPL-3.0 with extra terms. Any app containing the patch must show 'Slicing by the Karaza slicer (karazas.com), based on OrcaSlicer' next to the slicing results. Writing the same idea independently would avoid that; the author notes that Clipper2 already handles flat corners this way.
- **integration effort:** Not in the fork. All 12 places in clipper.cpp and clipper.hpp fit. No new dependency.
- **measured gain:** By its author in a WebAssembly build on 4 cores: first fix, Benchy 3.7 s to 2.3 s and 28 cases 35.2 s to 28.8 s; second fix, Benchy on one thread 5.3 s to 4.4 s. Not measured as a native Linux app, apart from one offset that was also slow natively (0.48 s).
- **verdict:** Technically the easiest way to speed up clipping without moving to Clipper2, but do not copy the code unless the on-screen notice is acceptable.

# 3. GPU libraries

**Bottom line.** I found no ready-made GPU library that can replace a slicing stage in this fork as-is. The one piece already plugged into an Orca-family slicer is the libvgcode viewer. It speeds up the G-code preview, not slicing. 'Found none' means a limited web and GitHub search, not proof. Nothing was built or run.

Source citations refer to branch wip/0.3.0-first-attempt in <project>/snapmaker-orca-linux-v2.

**By stage**
- **Polygon clipping and offsetting:** no drop-in. The fork uses its own copy of the older Clipper (src/libslic3r/ClipperUtils.hpp:5, deps_src/clipper), not Clipper2, with 64-bit coordinates (src/libslic3r/libslic3r.h:43, :60).
- **Mesh-plane slicing:** only very young or experimental Rust code.
- **Ray and nearest-point queries:** mature libraries exist, but the seam ray test is small. It is 30,000 samples x 25 rays = 750,000 rays (src/libslic3r/GCode/SeamPlacer.hpp:114-117) on meshes decimated toward 16,000 triangles each, already multi-threaded (SeamPlacer.cpp:154). I did not time it.
- **Voxel and distance-field tools:** these work on 3D voxels, while slicer layers are exact 2D polygons. Tree support's OpenVDB path is compiled out (src/libslic3r/Support/TreeSupport3D.cpp:45 defines the newer method). Collision areas are Clipper offsets and unions (TreeModelVolumes.cpp:465, :518).
- **Overhang detection:** 2D distance-to-line queries on the previous layer (GCode/ExtrusionProcessor.hpp:41, :66) plus polygon operations. I found no library worth swapping in.

**Flatpak and the RTX 4090**
- The installed NVIDIA GL extension (620.85.02) contains CUDA (libcuda), OptiX (libnvoptix, rtcore, nvoptix.bin), a Vulkan driver and an OpenCL driver (local listing of ~/.local/share/flatpak/runtime/org.freedesktop.Platform.GL.nvidia-620-85-02).
- The GNOME 49 runtime adds those libraries to the load path (its metadata file) and ships the Vulkan and OpenCL loaders. The manifest already grants --device=all (scripts/flatpak/io.github.Snapmaker.Snapmaker_Orca.yml:12).
- Outside the sandbox, vulkaninfo shows ray query on the 4090. Nothing was tested inside the sandbox.
- One report: CUDA failed to start in Flatpak Blender after reboot (https://github.com/flathub/org.blender.Blender/issues/147).
- The installed app forces OpenGL through Mesa/zink (flatpak info --show-permissions). I expect CUDA-OpenGL buffer sharing would not work that way (inference).

**Building without an NVIDIA card**
- **Vulkan:** yes. The SDK already has glslc.
- **CUDA:** yes in principle. nvcc only warns when it sees no GPU (https://docs.nvidia.com/cuda/cuda-compiler-driver-nvcc/index.html). The toolkit is not in the SDK and would be an extra module. CUDA 13.5 accepts GCC up to 16 (https://docs.nvidia.com/cuda/cuda-installation-guide-linux/), and the SDK has 15.2.
- **OptiX:** needs the headers and a way to produce PTX. I did not confirm a GPU-less OptiX build.

**Licences** (my reading, not legal advice)
- Apache-2.0, MIT, BSD and Boost combine with AGPL-3.0 (https://www.gnu.org/licenses/license-list.html). Vulkan and OpenCL drivers are the cleanest route.
- CUDA and OptiX need care if the fork is ever distributed. The CUDA EULA forbids use that would "cause it to become subject to an open source software license" (https://docs.nvidia.com/cuda/eula/index.html).
- A statically linked CUDA runtime ships with the program, so the GPL system-library exception is doubtful for it. Only copyright holders can add a linking exception, and you cannot add one for upstream Slic3r/Orca code (https://www.gnu.org/licenses/gpl-faq.html).
- Purely private use is unlikely to be affected.

**A relevant precedent.** The Manifold geometry library disabled its CUDA backend; a maintainer said its multi-core CPU (TBB) path was just as fast (https://github.com/elalish/manifold/pull/525). That is a mesh library, not a slicer, and no benchmark table came with the remark.

**What I would do** (judgment): first time real slices per stage. Then consider libvgcode for preview. Treat a GPU distance-field prototype for tree support as the only research-worthy slicing idea, and only if support collision time turns out large.

#### libvgcode (PrusaSlicer's G-code viewer, as ported into OrcaSlicer)
https://github.com/OrcaSlicer/OrcaSlicer/pull/10735

- **what it does:** Replaces the G-code preview renderer and moves more of the preview work onto the GPU through OpenGL 3.2+. It does not speed up slicing.
- **maturity:** Merged into OrcaSlicer main on 6 January 2026; shipped in PrusaSlicer since 2.8. The PR thread lists bugs found during the port and some removed features (tool and colour visibility toggles, OpenGL below 3.2).
- **licence fit:** AGPLv3 or later (header of src/libvgcode/include/Viewer.hpp). Direct fit, no proprietary runtime.
- **integration effort:** Large. 117 files, roughly 19,500 lines added and 6,300 removed. It is not in this fork or in Snapmaker's main branch (raw URL for src/libvgcode returns 404). My dry run (git apply --check of the PR diff against the saved branch, using a scratch index) failed on 25 of the 117 files, including GCodeViewer.cpp/.hpp, GCodeProcessor, GLCanvas3D and Plater. It needs a hand port that keeps Snapmaker-specific preview features. OpenGL only, so buildable on the laptop.
- **measured gain:** None found. The PR gives no numbers, only a reviewer saying the improvement is very noticeable.
- **verdict:** Best ready-made GPU integration, for preview only. If the complaint is preview memory rather than speed, there are smaller open CPU-side PRs written for Snapmaker: https://github.com/Snapmaker/OrcaSlicer/pull/1264 (its author measured 12.84 GB to 10.83 GB on macOS), also /pull/1263 and /pull/1266.

#### GH-CUDA (GPU polygon clipping)
https://github.com/buddhi1/GH-CUDA

- **what it does:** Research code that runs parts of Greiner-Hormann/Foster clipping of large polygons on CUDA. No offsetting and no Clipper-style interface.
- **maturity:** Paper companion code. Last commit December 2023. Block sizes are compile-time constants tuned per dataset (lib/constants.h).
- **licence fit:** MIT code, but needs the CUDA runtime (see summary).
- **integration effort:** Not a library. Would need a new multi-polygon, fill-rule and integer-coordinate layer to serve the fork's Clipper calls (a rough grep finds about 140 polygon-operation calls in libslic3r .cpp files).
- **measured gain:** Paper authors: 3x to 51x on real-world polygon pairs, Quadro RTX 5000 against sequential clipping on a Xeon Silver 4210R, I/O excluded (https://www.cs.mu.edu/~satish/papers/GH_GPU_Camera_ready.pdf). Not compared with Clipper.
- **verdict:** Not usable. Searches also turned up lanl/polyclip (clipping of polygon cells, a different problem) and the PolygonTailor paper for chip layouts (no code or GPU use confirmed). No GPU offsetting library found.

#### RayJoin (polygon overlay on ray-tracing hardware)
https://github.com/pwrliang/RayJoin

- **what it does:** Uses OptiX to find segment intersections and point-in-polygon results for joining two large maps, with its own handling of precision. Input is CDB format: chains with a left and right face.
- **maturity:** Academic code. Last commit August 2024. Targets OptiX 8, CUDA 12.3+, driver 530+.
- **licence fit:** MIT code, but depends on proprietary OptiX and CUDA.
- **integration effort:** High. No offsetting and no fill-rule union of self-overlapping outlines; it solves a GIS map-overlay problem. I infer layer polygons would need pre-processing into planar maps.
- **measured gain:** Authors' README: 3.0x to 28.3x over other overlay solutions, millions of polygons in under 460 ms. I did not check their hardware.
- **verdict:** Solves a different problem. Interesting only as proof that RT cores can do exact-enough 2D intersection.

#### PBA+ and cuCIM (exact GPU distance transform)
https://github.com/orzzzjq/Parallel-Banding-Algorithm-plus

- **what it does:** Computes, for every pixel of a layer image, the distance to the nearest set pixel. Thresholding one result gives offsets for any radius, which suits tree-support collision areas that need many radii per layer (my inference).
- **maturity:** PBA+ is reference code, last commit 2020. cuCIM carries a maintained CUDA port of its kernels but is Python-first (https://github.com/rapidsai/cucim).
- **licence fit:** PBA+ is MIT and cuCIM's port is Apache-2.0. Both need CUDA.
- **integration effort:** New pipeline: rasterise polygons, transform, then trace outlines back to polygons. I found no ready-made piece for the last step on GPU. Results are limited to pixel accuracy, unlike Clipper's.
- **measured gain:** PBA+ authors on a GTX 1080Ti: about 3 to 5 ms at 4096x4096 and 12 to 18 ms at 8192x8192 (https://www.comp.nus.edu.sg/~tants/pba.html). No CPU or slicer comparison.
- **verdict:** The most plausible building block for a GPU tree-support experiment, not a finished option. Per-layer cost over a thousand or more layers would add up to seconds.

#### OpenCV (already vendored): OpenCL morphology
https://raw.githubusercontent.com/opencv/opencv/4.6.0/modules/imgproc/src/morph.dispatch.cpp

- **what it does:** Image dilate and erode have an OpenCL path, which amounts to pixel-based offsetting. distanceTransform has no OpenCL path in 4.6.0.
- **maturity:** Mature library; the fork builds 4.6.0.
- **licence fit:** Apache-2.0, no proprietary SDK.
- **integration effort:** Change deps/OpenCV/OpenCV.cmake: line 48 sets WITH_OPENCL=OFF (CUDA is also off, line 33); imgproc is already built (line 70). Then the same rasterise and retrace pipeline as above.
- **measured gain:** None found.
- **verdict:** Cheapest way to try raster offsetting on the GPU. Large radii cost large kernels and accuracy is pixel-bound.

#### Embree (CPU comparison)
https://github.com/RenderKit/embree

- **what it does:** Fast CPU ray tracing kernels. Its GPU support is Intel only, so it gives nothing on NVIDIA.
- **maturity:** Very mature, version 4.5.0, actively pushed.
- **licence fit:** Apache-2.0.
- **integration effort:** Moderate: add as a dependency (no Embree headers in the GNOME SDK) and swap the ray calls in SeamPlacer.cpp. Builds anywhere.
- **measured gain:** None found against the fork's own AABB tree.
- **verdict:** If seam ray casting ever shows up in profiles, try this before any GPU library.

#### cuBQL
https://github.com/NVIDIA/cuBQL

- **what it does:** Mostly header-only CUDA/C++ BVH building and traversal, including closest-point queries, templated over dimension so 2D is possible. Some host-side builders.
- **maturity:** Actively developed (pushed December 2026).
- **licence fit:** Apache-2.0 code; CUDA runtime caveat.
- **integration effort:** Moderate as a library, but queries have to be batched and .cu files compiled with nvcc.
- **measured gain:** Author: BVH over 10 million random points built in under 13 ms (GPU not named). No query timings read.
- **verdict:** Good library if a large batch of nearest-point queries appears. I found no such hot spot so far.

#### OptiX (optix-dev headers)
https://github.com/NVIDIA/optix-dev

- **what it does:** Ray tracing on the RT cores. Usable for visibility and ray queries.
- **maturity:** Mature, vendor supported. Driver libraries are present in the Flatpak GL extension.
- **licence fit:** Proprietary. Most headers, including optix.h, are marked NVIDIA proprietary; optix_stubs.h is BSD-3. The SDK licence restricts distribution (LICENSE.txt). Poor fit for a distributed AGPL program.
- **integration effort:** High: PTX build step, pipeline setup, runtime loading.
- **measured gain:** None found for this kind of workload. I found no Embree-versus-OptiX figure on a 4090.
- **verdict:** Not worth it for 750,000 rays.

#### Vulkan ray queries
https://registry.khronos.org/vulkan/specs/latest/man/html/VK_KHR_ray_query.html

- **what it does:** Hardware ray traversal from compute shaders, on any vendor that supports it.
- **maturity:** Standard Khronos extension; the 4090 driver reports it (local vulkaninfo, outside the sandbox).
- **licence fit:** Open API and headers with the driver supplied by the system. Cleanest GPU route for AGPL.
- **integration effort:** It is an API, not a ready library: device, buffers, acceleration structure and shader code must be written. glslc is already in the SDK.
- **measured gain:** None found.
- **verdict:** Right choice if GPU ray work is ever justified and distribution matters; more code than CUDA or OptiX.

#### tinybvh
https://github.com/jbikker/tinybvh

- **what it does:** Header-only CPU BVH with GPU traversal kernels for OpenCL, Vulkan, OpenGL compute and DirectX 12.
- **maturity:** Actively developed, about 1,300 stars.
- **licence fit:** MIT, and needs no CUDA.
- **integration effort:** Low for the CPU part (single header). GPU use needs host code; OpenCL headers are not in the SDK.
- **measured gain:** Author: up to 5 billion rays per second on an RTX 5080 laptop GPU in the Sponza scene. He also reports faster single rays on CPU than Embree and calls that preliminary.
- **verdict:** Most attractive ready-made ray library on licence and build grounds. The workload is still too small to matter.

#### NVIDIA Warp
https://github.com/NVIDIA/warp

- **what it does:** Python framework that compiles kernels for CPU or CUDA, with mesh, BVH and volume support.
- **maturity:** Very active, about 7,500 stars. Needs driver R580+ for CUDA.
- **licence fit:** Apache-2.0, with bundled CUDA components under NVIDIA's licence.
- **integration effort:** Poor match for a C++ slicer: it is Python-first and I found no documented public C++ API.
- **measured gain:** None found.
- **verdict:** Prototyping tool only.

#### cuBVH (cubvh)
https://github.com/ashawkey/cubvh

- **what it does:** CUDA mesh BVH for ray hits and signed or unsigned distance, used from PyTorch.
- **maturity:** About 300 stars, last push August 2026.
- **licence fit:** MIT, needs CUDA.
- **integration effort:** Needs PyTorch and Python. Not embeddable in this slicer.
- **measured gain:** None found.
- **verdict:** Solves a machine-learning pipeline problem. Skip.

#### NanoVDB GPU tools (MeshToGrid, DilateGrid)
https://arxiv.org/html/2611.08665

- **what it does:** CUDA operators on sparse 3D voxel grids: mesh to unsigned distance field, dilate, prune.
- **maturity:** New. MeshToGrid.cuh exists in OpenVDB v14.0.0 and not in v13.0.0.
- **licence fit:** Apache-2.0 code; CUDA runtime caveat.
- **integration effort:** High. The fork builds an old OpenVDB snapshot (deps/OpenVDB/OpenVDB.cmake:20) and uses it for resin hollowing, not for any live FDM stage I checked.
- **measured gain:** NVIDIA authors: mesh to distance field 2.30 s against 23.87 s for OpenVDB, on a 2.8-million-triangle mesh (Threadripper PRO 7965WX, RTX PRO 6000 Blackwell Max-Q). Dilation 76x over OpenVDB's multi-threaded CPU at their largest size (same paper).
- **verdict:** Fast, but solves a 3D voxel problem an FDM slicer mostly does not have. The distance is unsigned and voxel-bound.

#### fVDB
https://github.com/openvdb/fvdb-core

- **what it does:** Sparse 3D deep-learning framework built as a PyTorch extension.
- **maturity:** Active.
- **licence fit:** Apache-2.0; needs CUDA.
- **integration effort:** Requires PyTorch. Not realistic.
- **measured gain:** None found for slicing tasks.
- **verdict:** Wrong problem. Skip.

#### MeshLib (MRCuda)
https://github.com/MeshInspector/MeshLib

- **what it does:** Mesh library with CUDA versions of distance maps, winding numbers and related operations.
- **maturity:** Actively developed commercial product.
- **licence fit:** Not compatible: its LICENSE is a non-commercial and education licence.
- **integration effort:** Ruled out by licence.
- **measured gain:** None checked.
- **verdict:** Do not use.

#### crater-mesh (GPU plane slicing via wgpu)
https://docs.rs/crater-mesh/latest/crater/gpu_slice/index.html

- **what it does:** Rust mesh engine with a GPU plane-slice module that uses f32 estimates with error bounds and rechecks doubtful triangles in f64 on the CPU.
- **maturity:** Very young: version 1.0.0 with 8 downloads on crates.io, repository UverseLabs/crater.
- **licence fit:** MIT.
- **integration effort:** Rust plus wgpu inside a C++ build; a new toolchain and a bridge layer. It returns segments for one plane, so layer batching would need checking.
- **measured gain:** None found.
- **verdict:** The only ready GPU slicing module found, and not mature enough. Slicing is also a small stage: a Cura contributor put it near 3% of engine time (https://github.com/Ultimaker/Cura/issues/10950). An open Rust PR with Vulkan/CUDA slicing also exists (https://github.com/ricosjp/truck/pull/142), unmerged.

# 4. Where the slicing time goes on this computer

# Slicing timing study (finished; key runs repeated)

## Bottom line
- **The two things existing projects move to the GPU are too small to matter here.** Triangle slicing made free gives at most x1.01-1.06. Infill line intersection plus tree branch checks (OrcaSlicer draft PR 14943) made free gives about x1.00-1.01.
- **Clipper (polygon clipping and offsetting) is the only single target with a real ceiling.** Free Clipper would give x1.6-4.7 on the large models and x1.2-1.3 on small ones. The earlier papers research found no proven GPU replacement for it.
- **Several of the slowest stages use only 1-2 cores.** On average 4-9 of 16 threads are busy.

## How it was measured
- **Machine:** Ryzen 7 5800X. "8 cores" means CPUs 0-7, one thread per physical core. "All" means 16 threads.
- **Program:** the installed Flatpak, branch `trolli`, slicing without a window.
- **Noise:** the first study ran while compilers were active, which spoiled some 8-core runs (names_nt took 28, 37 and 47 s). All rows marked "repeat" had no local compiler running. Normal desktop load remained.
- **Who ran what:** the cut-off agent's repeat batch was still running when I started. I let it finish and used it. I re-ran bunny_normal's profile (it had crashed at start-up), and added a bunny_classic profile and all the gradcube repeats.
- **Times below** are the slicer's own log span. The full command adds about 1-2 s, much of it idle at exit.
- **Hot functions:** `perf` samples with full call stacks on 1 core. Functions were named by matching the binary against local object files.

| Model | What it is |
|---|---|
| bunny_normal / bunny_tree | Stanford Bunny x1.6 (190 mm tall, 52,716 triangles), 0.12 mm layers, Arachne walls, normal or tree supports |
| bunny_classic | same as bunny_normal, with classic walls |
| benchy_big | 3DBenchy x3 (225,154 triangles), 0.12 mm, normal supports |
| names_nt | real multi-plate project, 0.2 mm, prime tower off (with it on, the run exited with code 155) |
| benchy | 3DBenchy x1, 0.2 mm, no supports |
| gradcube | the user's gradient cube |

## 1. Total time (measured; median seconds)
| Model | 1 core (repeat / first) | 8 cores | All 16 threads | All vs 1 core | Threads busy of 16 |
|---|---|---|---|---|---|
| bunny_normal | 118.5 / 118.5 | 23.1 | 20.2 | x5.9 | 8.3 |
| bunny_tree | 157.6 / 160.6 | 30.8 | 27.6 | x5.7 | 8.5 |
| benchy_big | 89.0 / 82.4 | 28.1 | 26.8 | x3.3 | 4.0 |
| names_nt | 125.4 / 123.8 | 28.6 | 24.8 | x5.0 | 7.2 |
| benchy | 8.1 / 7.6 | 2.0 | 1.75 | x4.6 | 5.6 |
| gradcube | 0.97 / 1.49 | 0.59 | 0.59 | x1.6 | 2.5 |
| bunny_classic | not run | not run | 15.7 (first study, 2 runs) | - | 6.9 |

- Repeats are 3 runs each for 8 cores and all threads. 1 core is a single repeat run, except gradcube (3).
- "Threads busy" is user CPU time divided by span, so waiting takes roughly 45-75% of the machine on the larger models.
- Going from 8 cores to 16 threads gains only about 5-15%.

## 2. Time per stage, all 16 threads (measured)
Each cell is seconds, share of total, and speed-up over 1 core.

| Stage | bunny_normal | bunny_tree | benchy_big | names_nt | benchy |
|---|---|---|---|---|---|
| Loading | 0.13, 1% | 0.13, 0% | 0.64, 2% | 1.55, 6% | 0.64, 36% |
| Mesh to polygons | 0.18, 1%, x7 | 0.18, 1%, x7 | 0.31, 1%, x7 | 0.90, 4%, x6 | 0.10, 6%, x5 |
| Walls | 5.26, 26%, x9 | 5.16, 19%, x10 | 1.66, 6%, x11 | 6.52, 26%, x8 | 0.19, 11%, x11 |
| Curl estimate | 0.70, 3%, **x1.0** | 0.70, 3%, **x1.0** | 0.39, 1%, **x1.1** | 2.20, 9%, **x1.0** | 0.05, 3%, **x1.1** |
| Prepare infill | 1.29, 6%, x9 | 1.22, 4%, x10 | 0.78, 3%, x9 | 2.66, 11%, x7 | 0.11, 6%, x8 |
| Infill paths | 3.12, 15%, x10 | 3.02, 11%, x10 | 0.80, 3%, x11 | 1.64, 7%, x7 | 0.20, 11%, x7 |
| Supports: overhangs, top contacts, tree build | 0.90, 4%, x3 | **11.55, 42%, x4** | 0.80, 3%, x3 | 1.37, 6%, x5 | - |
| Supports: bottom contacts, projection | **3.80, 19%, x1.6** | - | **15.78, 59%, x2.0** | 0.70, 3%, x2 | - |
| Supports: rest | 0.57, 3%, x9 | 0.84, 3%, x3 | 1.09, 4%, x9 | 0.25, 1%, x9 | - |
| Seam placement | 0.28, 1%, x7-9 | 0.28, 1%, x6-9 | 0.31, 1%, x6-9 | 1.31, 5%, x7-8 | 0.22, 13%, x6-10 |
| G-code writing | 2.63, 13%, **x1.7** | 2.88, 10%, **x1.7** | 3.35, 13%, **x1.3** | 4.72, 19%, **x1.6** | 0.19, 11%, **x1.5** |
| G-code post-processing | 0.86, 4%, **x1.0** | 1.09, 4%, **x1.0** | 0.54, 2%, **x1.0** | 0.54, 2%, **x1.2** | 0.03, 2%, **x1.1** |

## 3. Share per hot function group
Each cell is share of CPU on 1 core (measured) / share of 16-thread wall time. The second figure is an estimate: measured stage time multiplied by the measured 1-core mix within that stage.

| Group | bunny_normal | bunny_tree | benchy_big | names_nt | benchy |
|---|---|---|---|---|---|
| Clipper, everything beneath it included | 47 / 49% | 59 / 60% | 72 / 79% | 46 / 37% | 33 / 21% |
| Voronoi + Arachne | 45 / 28% | 33 / 20% | 17 / 6% | 36 / 21% | 25 / 12% |
| Triangle slicing, without Clipper | 0.1 / 0.1% | 0.1 / 0.1% | 0.4 / 0.2% | 0.6 / 0.5% | 1.0 / 0.9% |
| Infill own code | 0.7 / 0.4% | 0.5 / 0.3% | 0.6 / 0.2% | 0.5 / 0.4% | 0.9 / 0.6% |
| Supports own code | 0.3 / 0.3% | 1.1 / 1.5% | 1.0 / 0.6% | 0.1 / 0.1% | 0 |
| Seam ray casting | 0.8 / 0.5% | 0.6 / 0.4% | 2.2 / 0.7% | 5.0 / 3.0% | 24 / 11% |
| Point-to-line distances (curl + overhang speed) | 1.1 / 5.2% | 0.8 / 3.5% | 1.2 / 3.1% | 4.5 / 19% | 1.4 / 5% |
| G-code text, cooling, processing | 3.1 / 14% | 2.7 / 12% | 3.0 / 7% | 2.2 / 10% | 3.2 / 10% |

- Supports and infill look tiny as "own code" because nearly all their time is spent inside Clipper. Support stages are 93-100% Clipper. Infill paths are 60-80% Clipper, and most of the rest is Voronoi/Arachne.
- Classic walls (bunny_classic) shift the CPU mix to 70% Clipper and 16% Voronoi/Arachne.
- gradcube is mostly G-code writing (about 55% of wall time).
- An independent 16-thread profile from the first study gives similar Clipper shares (44, 58, 67, 43, 34%).

## 4. What kind of work each slow stage is
Line numbers are from `wip/0.3.0-first-attempt` (8476d1ee7c), under `src/libslic3r/`. The timed program is the older installed build, so details may differ slightly.

| Stage | Type | Uses all cores? |
|---|---|---|
| Mesh to polygons | Triangle maths suits a GPU, but 83-87% of the stage is the Clipper cleanup afterwards | Yes (TriangleMeshSlicer.cpp:521, 940, 2021) |
| Walls | Exact-arithmetic Voronoi plus Arachne graph work (74-82%), Clipper (17-26%). Branchy, a poor GPU fit | Yes, per layer (PrintObject.cpp:391) |
| Prepare infill | Clipper, 98-99% | Yes |
| Infill paths | Clipper plus Voronoi/Arachne | Yes |
| Normal supports, bottom contacts | Clipper, about 100%. Each layer needs the result of the layer above | **No**, 2-3 tasks at a time (SupportMaterial.cpp:2612-2735) |
| Tree supports | Clipper, 96%. The branch-drop step goes top-down layer by layer | Partly (TreeSupport.cpp:2841 serial loop; 2987, 3084 parallel inside a layer) |
| Curl estimate | Numeric distance queries, GPU-suitable within a layer, but each layer uses the previous one | **No**, plain loop (Support/SupportSpotsGenerator.cpp:150) |
| Seam ray casting | Classic GPU-suitable numeric work | Yes (GCode/SeamPlacer.cpp:154) |
| G-code writing | Sequential logic. In names_nt about half is numeric distance queries for overhang speed | **No**, every pipeline step is `serial_in_order` (GCode.cpp:3709-3796) |
| G-code post-processing | Sequential text processing | **No** (measured x1.0-1.2) |

## 5. Upper bound for the whole slice (Amdahl)
These are estimates built from measured shares. They assume zero GPU transfer, start-up and checking cost, so real gains would be lower.

| Made free | bunny_normal | bunny_classic | bunny_tree | benchy_big | names_nt | benchy | gradcube |
|---|---|---|---|---|---|---|---|
| (a) triangle maths only | x1.001 | x1.001 | x1.001 | x1.002 | x1.005 | x1.009 | x1.001 |
| (a) whole mesh-to-polygon stage, Clipper cleanup included | x1.009 | x1.012 | x1.007 | x1.012 | x1.038 | x1.058 | x1.004 |
| (b) infill intersections + tree checks | x1.000 | x1.000 | **about x1.006** | x1.000 | x1.000 | x1.000 | x1.000 |
| (c) all Clipper | **x1.96** | **x2.59** | **x2.52** | **x4.66** | **x1.59** | **x1.27** | **x1.16** |
| Clipper + Voronoi/Arachne | x4.3 | x3.3 | x4.8 | x6.2 | x2.4 | x1.5 | x1.2 |
| All plainly GPU-suitable numeric work (triangles, seam rays, distances) | x1.06 | x1.07 | x1.04 | x1.04 | x1.29 | x1.21 | x1.03 |

**Detail on (b):**
- Infill: the whole function the draft patches (`slice_region_by_vertical_lines`) is 0.01-0.05% of CPU. Even all rectilinear-fill code plus the Clipper work it calls is only 0.2-2.3%.
- Two extra variants were tried to favour the draft: bunny_treegrid (40% grid infill, hybrid tree) and bunny_treeslim. The infill function stayed at 0.02-0.04%.
- Tree: the branch-versus-contour check (`is_line_cut_by_contour`, TreeSupport.cpp:2864) is 0.27-0.41% of CPU, or about 0.15 s of 27.6 s. It rests on 53-65 samples per run, so treat it as roughly +/-15%. The draft only rejects some of these checks early, so its real saving is smaller.
- This fits the draft author's own report of no significant improvement on an RTX 4080 Laptop: https://github.com/OrcaSlicer/OrcaSlicer/pull/14943
- What the draft moves: https://raw.githubusercontent.com/OrcaSlicer/OrcaSlicer/refs/pull/14943/head/docs/HLSD/gpu_geometry.md

**Detail on (c):** if Clipper sits entirely on the critical path in the poorly threaded stages, the bound rises slightly (benchy_big x5.1, bunny_tree x2.7).

## 6. What this suggests (my inference, not tested)
- CPU threading looks like the better first target: the bottom-contact support pass (59% of benchy_big), the curl estimate, and the overhang distance queries during G-code writing (about 19% of names_nt for the last two together). The support pass is hard to split because each layer depends on the one above.
- Settings matter more than options (a) or (b): classic walls cut the bunny from 20.2 to 15.7 s (measured), though they change the print.

## Not confirmed
- No GPU code was run. Everything here is a ceiling, not a GPU benchmark.
- 1-core figures have one repeat run each, and benchy_big differed by 8% between studies.
- Organic tree supports were not timed. The logs show the non-organic tree code ran in bunny_tree.
- The slicer's own `STAGE_intersection_ln` counter is unreliable (it printed 4294967295 once), so I did not use it.

## Files (nothing deleted, source tree untouched)
- Results, 864 MB with raw profiles: `~/.var/app/io.github.Snapmaker.Snapmaker_Orca/cache/gpu-timing-final-1798070060/` (`final.txt`, `last.txt`, `cgan1.txt`)
- Repeat batch, about 1.8 GB of profiles: `~/.var/app/io.github.Snapmaker.Snapmaker_Orca/cache/gpu-timing-repeat-1798069639/`
- First study: `~/.var/app/io.github.Snapmaker.Snapmaker_Orca/cache/gpu-bench-1798067377/`
- All three folders can be removed once the numbers are accepted. No benchmark processes are left running.
