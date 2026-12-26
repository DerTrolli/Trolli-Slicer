# Where Trolli Slicer 0.5.0 spends time and memory

Measured on 2026-12-26 on the laptop server (Core i9-9880H, 8 cores, no graphics card). The interactive flame graphs, the layer map and the RAM split are in [flame-graphs-0.5.0.html](flame-graphs-0.5.0.html). The recorder and all scripts are in `trolli/tools/profile`.

The test build is branch `speed-proof`. It is not part of any release.

## Built and measured in the test version

| Saves | What | Applies to | Details |
|---|---|---|---|
| 3.7 s | Three changes together: your plate is ready in 12.5 instead of 16.2 seconds | G-code identical in 38 projects; Gradient prints gain most; Not installed yet | Average of three runs each on the server. Little changes for other prints: big gradient Benchy with tree supports 10.3 to 10.1 s, six small cubes 1.62 to 1.59 s, ball with 2 million triangles 16.3 to 16.2 s. GCode.cpp:4975, PrintObjectSlice.cpp:2725, bbs_3mf.cpp:4870. |
| 1.5 to 2 s | No more waiting when the program closes | G-code identical in 38 projects; Measured on the command line only | From 1.5 to 2 s down to less than 0.1 s, after the file is finished. Whether the window also closes faster was not measured. TimeoutMap.hpp. |
| 10 to 40 MB | Free the raw layer outlines earlier | G-code identical in 38 projects; Small gain | Highest memory use: four Benchies 723 to 714 MB, ball with 2 million triangles 832 to 794 MB. PrintObjectSlice.cpp:848. |

## Next: waiting time, checked in the code

| Saves | What | Applies to | Details |
|---|---|---|---|
| 0.6 s | Plan the gradient on all cores | G-code should stay the same; Effort: small; Gradient prints | PrintObjectSlice.cpp:4371-4701. 827 ms on one core for the four Benchies, 0.6 to 0.7 s of that can go. |
| 0.7 s | Reuse the seam check for equal models | G-code should stay the same; Effort: small; Plates with copies | SeamPlacer.cpp:808, 1707. 0.23 s per copy, if the copies have exactly the same rotation and size. Nothing for a single model. |
| 0.5 s | Prepare the colour areas before writing | G-code should stay the same; Effort: medium; Gradient prints | GCode.cpp:6345-6507 and 4469-4494. 576 ms on the core that everything waits for. |
| 0.5 s | Rewrite the finished file with fewer copies | G-code should stay the same; Effort: small to medium; Every print | GCodeProcessor.cpp:4460-4958. 0.20 to 0.25 s for the preheat search and 0.25 to 0.35 s for the rest, of 0.88 s. |
| 0.4 s | Faster settings and text output while writing | G-code should stay the same; Effort: small; Mostly gradient prints | GCode.cpp:5916, 7303, 7815, 9009, 9540. Lookup up to 0.17 s, text 0.10 to 0.15 s, gradient heights calculated once instead of twice 0.08 to 0.15 s. |
| 0.4 s | Share the branches of one big tree support | G-code should stay the same; Effort: medium; Tree supports | TreeSupport3D.cpp:3849, 4003. Up to 0.4 s of 9.4 s for the big Vyper Benchy, 0.13 s for the big gradient Benchy. |
| 0.3 s | Tree supports: skip outlines nobody reads | G-code should stay the same; Effort: small; All tree supports | TreeSupport.cpp:1246 and following. 0.25 to 0.3 s of 9.4 s. |
| 0.4 s | Supports off: shorten the warning check | G-code should stay the same; Effort: small; Very detailed models | TreeSupport.cpp:882-892, Model.cpp:3814. 0.4 s for the ball with 2 million triangles, about 0.05 s for a Benchy. |
| 0.4 s | Do not copy the filament library at every start | G-code should stay the same; Effort: small; Every start | PresetUpdater.cpp:1423. File times on your disk confirm it: 0.43 s at the last start. |

## Next: RAM, checked in the code

| Saves | What | Applies to | Details |
|---|---|---|---|
| 200 MB | Slimmer tables for the preview | G-code should stay the same; Effort: medium; Every sliced plate | PathData.cpp:446-655. 109 + 71 + 22 MB, calculated from the sizes of the entries. |
| 110 MB | Free preview tables that are already on the graphics card | G-code should stay the same; Effort: small; Every sliced plate | PathData.cpp:325, 504. Works together with the item above. |
| 75 MB | Smaller entry per movement | G-code should stay the same; Effort: medium; Every print | GCodeProcessor.hpp:152. For big models the peak drops by up to 113 MB, because the list doubles its size while it grows. |
| 99 MB | Free letter pictures and copies of the presets after the start | G-code should stay the same; Effort: small; Always, even with an empty plate | ImGuiWrapper.cpp:2792, MainFrame.hpp:410. 55 + 16 + 29 MB. |
| 70 MB | Drop unused tables | G-code should stay the same; Effort: small; Always | MeshUtils and AABBMesh: 36 MB for four Benchies. GCodeViewer.cpp:547: 34 MB. |
| 250 MB | Load detailed models without five empty texts per triangle | G-code should stay the same; Effort: small; Very detailed models | bbs_3mf.cpp:3706-3711. Lowers the hump while loading from 559 to about 310 MB and saves about 0.2 s. The peak of a whole slice comes later and stays the same. |

## Bigger steps, or not proven

| Saves | What | Applies to | Details |
|---|---|---|---|
| Open | A newer polygon library (Clipper2) | G-code changes; Effort: large; Everything | 14.7 of 43 s of computing for the four Benchies. Only makes sense together with the move to Snapmaker Orca 2.5, followed by test prints. |
| Open | Better compiler settings | Must be compared; Effort: small to try; Everything | Link-time optimisation. Settings for one processor type (-march) are out: they can change the G-code. |
| 0.45 s | Build unused pages only when needed | G-code should stay the same; Effort: medium; Risk of crashes | MainFrame.cpp:1293, 1317. Also about 56 MB. Many places expect these pages to exist, so one missed place would crash the program. |

## Results that are not always the same

`h-off` and `zshift-shapes-raft` switch between two G-codes when 0.5.0 slices them again (order of some infill lines). The test build gives the same two. The cause is not known yet. Comparisons must allow for this. The object number in comments of non-Klipper printers is a memory address and changes every time.

## All checked suggestions

### Compute seam visibility once for equal models instead of once per object (export-seam-visibility-reuse)

- Where: src/libslic3r/GCode/SeamPlacer.cpp:1707 (SeamPlacer::init, one object after the other), :808 (compute_global_occlusion), :126 (raycast_visibility), :740 (OcclusionMeshCache::load compares mesh_ptr(), i.e. the address of the mesh)
- Change: Keep the finished samples and visibility values of the last few models. Compare by content: bytes of the reduced and transformed triangle_set, negative_volumes_start_index and seam_position. The samples use a fixed random seed (TriangleSetSampling.cpp:31), so the result depends only on these inputs. Also compare the mesh content in OcclusionMeshCache::load. Optional second step: keep the result in Print (a new GCode object is made for every export, Print.cpp:2914), so that slicing again after a settings change skips it as well.
- Verdict of the checker: holds with changes. Code and numbers confirmed. SeamPlacer.cpp:1707 loops objects serially; OcclusionMeshCache::load (:740) compares mesh_ptr(), and its_short_edge_collpase costs 140 ms for four against 30 ms for one (c-vy-benchy), so the cache misses. raycast_visibility is 5925 ms CPU / 762 ms wall for four, 1448 ms CPU for one. 30000 samples x 25 rays = 750,000 is right. Inputs to the result are only the transformed triangle_set, negative_volumes_start_index and seam_position; sampling uses a fixed seed (TriangleSetSampling.cpp:31) and the parallel loops write independent slots, so an exact-byte key gives identical output. trafo_centered() (Print.hpp:389) has no XY plate position, so copies at different places can match. NOT proven: that the four Benchies have bit-equal rotation/scale and bit-equal meshes; the project file is not on this PC. If arrange rotated one copy, that copy gets no hit. The wall tree in the JSON says 940/1050 ms, the txt 932/1040; same within one sample.
- Realistic saving: Ceiling 3/4 x 940 ms = 0.70 s wall on the first slice of mybenchies if all three copies hit; 0 s if transforms differ. Per hit about 0.23 s. Second-slice variant (keep in Print): at most 0.94 s, unproven and needs invalidation rules.
- Test: Slice mybenchies and base, compare with the hashes in flame/run1.txt (mybenchies 8f8e568c, base d5d20448). Log hits: 3 expected for mybenchies. Also test one copy rotated, one scaled, one with a negative part and one with painted seams.

### Prepare the masks and gradient data of each layer on all cores before the G-code generator (export-prepare-masks)

- Where: src/libslic3r/GCode.cpp:6345-6507 (masks inside process_layer), :4469-4494 (LocalZGradient constructor with diff_ex), :7248-7250 (constructed for each pass and filament); src/libslic3r/Print.cpp:183-272 (collect_local_z_wipe_tower_passes calculates the same compensated masks in parallel and drops them)
- Change: Move the mask part of LocalZLayerContext into a function that only reads the plan, and run it per layer in a parallel_for or a parallel pipeline stage before the generator. Store m_uniform, the boxes and the surfaces per SubLayerPlan at the same time; m_clearance_z stays per call. Let the tower planning use the same prepared masks. This supplies the masks for the path cutting that is already being prototyped and does not replace it.
- Verdict of the checker: holds with changes. Numbers match the JSON exactly: directly under serial process_layer local_z_compensate_masks 125 + union_ex 75 + diff_ex 57, plus LocalZGradient constructor 319 (299 in diff_ex) = 576 ms CPU. Code confirmed: GCode.cpp:6345-6507 reads only the plan, the layer list and three settings; the constructor at :4469 is built again for every pass and filament (:7248) and its only expensive part is the area(diff_ex(...)) test for m_uniform, which depends on the plan alone. Print.cpp:183-272 computes the same compensated masks with a byte-identical helper (Print.cpp:77 vs GCode.cpp:4875) and drops them. Clipper is deterministic, so identity is plausible. Changes: (1) the cheapest step is not named: remember m_uniform, boxes and surfaces per SubLayerPlan inside the serial code, which removes the repeats without any threading; how often a plan repeats was not measured. (2) Keeping the tower masks alive from the wipe-tower step into export adds memory and an invalidation rule. (3) 576 ms is 58 samples, about +/-13 %.
- Realistic saving: Ceiling 576 ms of generator time; with about 6 idle cores about 0.1 s of it remains, so at most about 0.48 s wall for mybenchies, 0.02 s for base. The generator really is the wall-time bottleneck here (about 1.0 core busy), so CPU saved there counts as wall.
- Test: Hashes in flame/run1.txt (mybenchies 8f8e568c, base d5d20448), once with 1 core and once with 8. Add a check to ORCA_LOCAL_Z_VALIDATE that compares prepared and freshly calculated masks.

### Stop copying every line when the preheat commands are inserted (export-preheat-backtrace)

- Where: src/libslic3r/GCode/GCodeProcessor.cpp:4460-4520 (ExportLines::insert_lines), :4884-4958 (process_line_T, the line replacer returns a copy of each line); src/libslic3r/GCodeReader.hpp:86 (extract_cmd copies the whole line to read its first word)
- Change: Read the command as a string_view, compare it without locale and without a copy, and let the replacer change only lines that really are M104 with a cooldown comment, in place. All other lines stay untouched.
- Verdict of the checker: holds. Confirmed in code and data. insert_lines (GCodeProcessor.cpp:4460) walks back line by line; each step calls extract_cmd, which copies the whole line into a temporary GCodeLine (GCodeReader.hpp:86), and line_replacer, which returns a full copy of every line that is not a cooldown M104 (:4948). 300 of 880 ms (mybenchies), 170 of 425 (fl-bigu1), 130 of 280 (base), 440 of 990 (g1 slice phase, background thread) are all in the JSON; 3.9 of 7.6 million allocations are in insert_lines. The G-code on this PC has 929 T lines and preheat lines with 'time: 30s'. About 2,300 lines per backtrace x 929 = about 2.1 million visits with two allocations each fits the count. Nits: the walk itself, the deque insert and the line-map update stay; boost::iequals uses the global locale, an ASCII compare is identical only for ASCII-safe locales (it is for C). The test note is right: the run1.txt hashes skip comment lines and would not see a wrong '; removed M104'.
- Realistic saving: Realistic 0.20-0.25 s of the 0.30 s for mybenchies (one core, pure wall), about 0.12 s for fl-bigu1, about 0.1 s for base. 300 ms is 30 samples, +/-18 %.
- Test: Compare the complete file including comments, except date lines, for mybenchies, base and fl-bigu1. The hashes in run1.txt leave out all lines starting with a semicolon and would miss a wrong '; removed M104'.

### Measure overhangs of the walls on all cores before writing (idea of pull request 16050) (export-overhang-ahead)

- Where: src/libslic3r/GCode.cpp:9276-9330 (call inside _extrude); src/libslic3r/GCode/ExtrusionProcessor.hpp:47-190 (estimate_points_properties), :309-317 (search trees per layer); src/libslic3r/GCode/ExtrusionProcessor.cpp:5
- Change: Upstream does this in a parallel pipeline stage (16050, merged; not in our code). It cannot be taken over as it is: our gradient walls are cut first, and whole loops are opened at the seam in the serial part. Start with the cut walls (multi paths and paths), whose points are final after the cutting, and calculate their distances right after it. Loops stay serial, or only the distances of their original points are prepared. The smallest useful distance depends on speed and filament and has to be known in advance.
- Verdict of the checker: holds with changes. Numbers confirmed: estimate_extrusion_quality 504 ms (326 multi path, 128 loop, 50 path), 494 of it in estimate_points_properties; 320 ms in fl-hipoly etc. as quoted. Code confirmed at GCode.cpp:9291-9341. Problems the finding only half names: the geometric part takes two parameters that depend on the final speed (max_line_length 2.0 or -1 and smallest_distance_with_lower_speed, ExtrusionProcessor.cpp:52-63), and that speed comes from serial state in _extrude (first layer, small-perimeter speed, volumetric cap, resonance avoidance, scarf). Recomputing it earlier duplicates logic and can drift. Byte identity is only safe if the precomputed result is stored with its key (points, width, the two parameters, object) and the serial code falls back to computing when the key differs. prev_layer_boundaries[current_object] uses operator[] on an unordered_map, which may insert and is not safe for parallel readers; use find. Loops cannot be done ahead because the seam choice is serial. The pull request diff was not read by the author or by me.
- Realistic saving: mybenchies: at most 376 ms on cut walls -> about 0.31 s wall with 6 cores, only where the key matches; loops (128 ms) stay. fl-hipoly 320 ms and vy-benchy 43 ms are almost all loops/paths without gradients, so the first step gives them nothing. Large effort for about 0.3 s.
- Test: Calculate both ways in a test build and compare all points bit for bit. Then hashes of mybenchies, base, vy-benchy (c0874d15) and fl-bigu1 (626382b9).

### Calculate the heights along a gradient line once instead of twice (export-gradient-heights-once)

- Where: src/libslic3r/GCode.cpp:4409-4446 (PathHeights::measure), :4513-4562 (LocalZGradient::subdivide, new lists for every segment), :9540-9565 (extrude_gradient_segment calls subdivide again)
- Change: First give the lists 'ends' and 'steps' a reusable buffer. Then let measure keep its pieces per segment and use them again while writing. This is valid only where the path keeps its original segments (branch !variable_speed, line 9577). With variable speed the overhang check inserts new points, there the second calculation stays.
- Verdict of the checker: holds with changes. measure -> subdivide twice is confirmed (GCode.cpp:9009 then :9540; same segments and the same EPSILON skip in the !variable_speed branch at :9577). JSON: measure 245 ms (205 subdivide) + 162 ms subdivide while writing. But the buffer part is not supported by the CPU data: all 367 ms of subdivide are self time with no allocator frames below it, so the cost is the height maths (surface_at, nozzle_z, flow_height), not the vectors 'ends' and 'steps'. The 2.8 million allocations are real but cheap. Reuse is limited to paths that take the !variable_speed branch; the 162 ms also contains calls from the variable-speed branch (:9838), where new points are inserted and nothing can be reused. path_heights_flow_ratio (:8254) is a third measure call with adaptive pressure advance. LocalZGradient is stateless between the two calls, so stored pieces give identical output.
- Realistic saving: Below 162 ms wall for mybenchies, realistically 0.08-0.15 s (16 samples, +/-25 %); about 0.03 s for base. Reusable buffers: not measurable.
- Test: Complete file comparison including the ;HEIGHT lines (344,459 in mybenchies, they control the preview) for mybenchies and base, plus one project with smoother slopes.

### Rewrite the finished file in blocks instead of line by line (pull request 16167) (export-rewrite-without-copies)

- Where: src/libslic3r/GCode/GCodeProcessor.cpp:4237-5058 (run_post_process), :4437-4456 (append_line), :4524-4572 (write), :4224-4235 (update_lines_ends_and_out_file_pos goes through all characters again)
- Change: Keep pointers into larger text blocks instead of one string per line, look at the first character before comparing up to eight commands, and note the line ends while searching for them. Pull request 16167 does this upstream; the per-line code it removes is still in our tree. Our code already reuses line buffers, so a part of its gain is already taken.
- Verdict of the checker: holds with changes. Code as described: every line goes through update() with up to 7 cmd_is calls (:4398), then process_total_layer, process_placeholders, process_used_filament, is_temporary_decoration and up to 5 more cmd_is, then append_line copies it into a deque entry and write() copies it again into the output string; update_lines_ends_and_out_file_pos scans all bytes once more. Numbers confirmed (880, 425, 370, 280, 190, 30 ms; 80 and 50 ms sub-items). 580 ms is correctly called a ceiling. Reading, one scan and writing 75 MB will stay, I estimate 0.15-0.25 s. Most of the gain is available with two low-risk steps (dispatch on the first character before the string compares; record line ends while copying) without the block rewrite that touches preview line numbers. The remaining 580 ms is spread over many 20-50 ms items, each only 2-5 samples.
- Realistic saving: Realistic 0.25-0.35 s wall for mybenchies after the preheat fix, 0.1-0.15 s for fl-bigu1, 0.15-0.2 s for fl-bigtree. Not more than 580 / 255 / 370 ms.
- Test: Complete file comparison, plus comparison of lines_ends and moves[].gcode_id between old and new for mybenchies, base, vy-benchy and a file with G2/G3 arcs.

### Copy object settings directly instead of searching each one by name (pull requests 16026 and 16028) (export-config-by-pointer)

- Where: src/libslic3r/GCode.cpp:5916, :7303 and :7815 (apply_only with all object settings); src/libslic3r/Config.cpp:463; model to follow: GCode.cpp:8632 (apply_region_config with bindings). src/libslic3r/PrintConfig.cpp:7953 (get_config_idx, up to three searches by name per call)
- Change: Use the same binding table for PrintObjectConfig as for the region settings, or skip the copy when the same object was applied last and nothing changed in between. For get_config_idx keep pointers to its few options in GCode. 16026 (typed apply) and 16028 (cached lookups) are not in our tree, but our region bindings and the single lookup per call in _extrude and travel_to already cover a part of them.
- Verdict of the checker: holds with changes. Confirmed: apply_only with all object keys at GCode.cpp:5916, :7303, :7815, each key looked up by name twice (Config.cpp:463); get_config_idx does two to three name lookups per call (PrintConfig.cpp:7953); the binding model exists at GCode.cpp:8632. JSON: apply_only 158 ms (124 of it optptr), get_config_idx 69 ms (49 optptr). The saving is overstated: only the lookups go away, the value copies and the function bodies stay. Also set_accel_and_jerk calls get_value_at twice per emitted line, which is a further get_config_idx user. The binding table is safe against the temporary change at :7309 as stated. 16 and 7 samples: +/-25-40 %.
- Realistic saving: About 124 + 49 = 0.17 s wall for mybenchies as the ceiling of the lookup part (not 227 ms); about 0.05 s for base.
- Test: Hashes of mybenchies and base, plus one plate with different settings per object.

### Write height tags and acceleration commands without the slow text functions (pull request 16108) (export-number-text)

- Where: src/libslic3r/GCode.cpp:9550-9554 and :9423-9428 (sprintf with %g for ;HEIGHT); src/libslic3r/GCodeWriter.cpp:381-440 (set_accel_and_jerk through a stream)
- Change: Write the fixed part of the text directly. Whole-number accelerations can use to_chars. Keep the last few height texts in a small table, because the same rounded heights probably return often. Pull request 16108 has the same aim and is not in our tree: streams are still used in GCodeWriter.cpp:123, :151 and :176, but those places are rarely called.
- Verdict of the checker: holds with changes. Numbers confirmed: _IO_sprintf 109 ms inside _extrude, set_accel_and_jerk 121 ms (89 in ostream number output). Line counts confirmed on a G-code of this plate: 345,918 ;HEIGHT and 115,018 SET_VELOCITY_LIMIT. Two corrections. (1) The 'small table of height texts' is refuted by the file: 190,149 different height values among 345,918 lines; the three most common cover only 10 %. An exact %g replacement is needed instead; std::to_chars(double, general, 6) is specified to match printf %.6g, to be proven by the random test the finding names. (2) ACCEL_TO_DECEL is a double written with stream formatting, not a whole number; but the file shows only two alternating lines (ACCEL=500/250 and 10000/5000), so remembering the last few finished lines keyed by acceleration, factor and jerk hits nearly always and is trivially identical. sprintf 109 ms also covers role, width and adaptive-PA tags, not only heights.
- Realistic saving: Realistic 0.10-0.15 s wall for mybenchies (about 80 ms of the accel lines, 40-70 ms of sprintf); 230 ms is not reachable because formatting does not become free. About 0.03 s for base.
- Test: Compare old and new text for some million random heights and jerk values, then complete file comparison including comments for mybenchies and base.

### Smaller list of printer moves and line numbers (export-smaller-move-list)

- Where: src/libslic3r/GCode/GCodeProcessor.hpp:152-190 (MoveVertex: arc centre and a vector of arc points in every move); GCodeProcessor.cpp:5077-5099 (store_move_vertex), :4361 and :4397 (m_gcode_lines_map with two 64-bit numbers per line, grows by doubling)
- Change: Keep the arc centre and arc points in a separate table and only a 4-byte index in the move. For the line list use two 32-bit numbers (gcode_id is 32 bits wide already) and reserve the known number of lines (m_line_id) at the start.
- Verdict of the checker: holds. MoveVertex (GCodeProcessor.hpp:152) is 104 bytes: 60 bytes of fields, path type, 12 bytes arc centre, padding, 24-byte vector. 2^21 x 104 = 218 MB matches the heap tree (process_buffer 244 MB incl. other lists) and the 218 MB still alive in g1 after slicing. The G-code has 2.02 million G0-G3 lines, so the list is about 97 % full and shrink_to_fit would not help; the record itself has to shrink. m_gcode_lines_map is vector<pair<size_t,size_t>> (:4361) pushed once per line: 2.77 M x 16 B = 44 MB, 67 MB capacity, 34 + 67 = 101 MB during the last doubling, which is what the peak tree shows under run_post_process. The author's own limits (heap peak only -24 MB from the line list alone) are honest. Additions: 'first' of each pair is just the running line number, so it can be dropped entirely (11 MB instead of 22). This file has 1,444 G2/G3 lines although arc fitting is off, so the arc side table is used and must be tested here. Resident-memory effect is not proven.
- Realistic saving: Moves: 75-84 MB of heap for mybenchies, also while the preview is open. Line list: 101 -> 11-22 MB during post-processing, but heap peak only about -24 MB unless both are done. No time gain claimed, none proven.
- Test: Compare the preview of a file with G2/G3 arcs and one without. Compare moves[].gcode_id before and after. Memory measurement of mybenchies. The G-code hashes must not change.

### Plan the gradient passes of all layers on all cores (slicing-gradient-passes-parallel)

- Where: src/libslic3r/PrintObjectSlice.cpp:4329 add_gradient_passes(), the loop `for (size_t layer_id = 0; layer_id < print_object.layer_count(); ++layer_id)` (about 4375-4701); called from plan_mixed_layers() at 5006
- Change: Compute each layer in a tbb::parallel_for into its own result (interval, layer_plans, main filaments, counters). Afterwards one short serial loop in layer order sets first_sublayer_idx, appends plans and intervals, fills whole_layer_filaments and adds up the counters. By reading, one layer needs nothing from another: the shared inputs (masks, courses, stock plans, wall_bridges) are only read, and MixedGradient.hpp has no static or mutable state.
- Verdict of the checker: holds. Code read in full (PrintObjectSlice.cpp:4371-4701): each layer only reads masks, courses, stock plans and wall_bridges, and writes its own interval/layer_plans; the only cross-layer writes are plans/intervals/whole_layer_filaments/counters, which a serial merge in layer order reproduces. MixedGradient.hpp and LocalZOrderOptimizer::turns_for_ranked_order have no static or mutable state. Numbers check: 1666 - 760 (debug) - 79 (parallel) = 827 ms serial (diff_ex 358, lambda 249, union_ex 190, rest 30). Core timeline shows four 1.0-core stretches of 300-400 ms.
- Realistic saving: mybenchies about 0.6-0.7 s of 15.5 s (827 ms serial; 7/8 = 0.72 s is the ceiling, small Clipper tasks usually scale 6-7x). base about 0.02 s. Zero extra if objects are later sliced side by side (same gap).
- Test: Slice mybenchies, base and fl-bigu1 five times each, compare the G-code without comments with 0.5.0, and compare the log line 'Gradient plan built' (split, tilted, whole and bridge layers).

### Tree supports: share out the branches of one big tree (slicing-tree-branches-one-tree)

- Where: src/libslic3r/Support/TreeSupport3D.cpp:3666 organic_draw_branches(): first parallel_for over trees (inner loop `for (const Branch &branch : tree.branches)` with slice_mesh, diff_clipped, intersection) and second parallel_for over trees (union_ for each slice). Also the serial safe_union loop at the end of each layer in create_layer_pathing(), 2450
- Change: Second loop: run over all slices of all trees instead of over trees, as every slice is independent. First loop: compute the branches of a tree in parallel into one result per branch, then merge them into tree.slices in the original branch order. Optional: compute safe_union per element in parallel and append in the old order.
- Verdict of the checker: holds. Code confirmed (TreeSupport3D.cpp:3849 and 4003): both loops hand a whole tree to one thread; loop 2 does one union_ per slice with no dependence between slices; loop 1 appends per branch into tree.slices, so a per-branch result plus merge in branch order keeps the point order. Timeline confirmed: bigtree steps 63-68 = 3.92, 2.21, 2.0, 2.0, 1.42, 2.96 cores; bigu1 steps 70-72 = 5.98, 3.62, 3.14. Main thread: 436 ms syscall + 107 ms sched_yield waiting. Which of the two loops causes the dip was not recorded; loop 2 (union_ 2040 ms CPU, the largest piece) is a ten-line change and should go first.
- Realistic saving: bigtree up to 0.4 s of 9.4 s (1450 CPU-ms in 600 ms; at 7.5 cores 190 ms). bigu1 up to 0.13 s (1270 CPU-ms in 300 ms; 170 ms at 7.5 cores). safe_union at most 0.07 / 0.06 s. Loop 2 alone probably gives most of it; not provable how much.
- Test: Slice fl-bigtree, fl-bigu1 and vy-tree five times each with 8 cores and once with 1 core; G-code without comments must match 0.5.0. Then check that the timeline no longer drops to 2 cores.

### Tree supports: leave out unneeded offsets and overlap the running outline (slicing-overhang-detect-supports-on)

- Where: src/libslic3r/Support/TreeSupport.cpp: 1246 lower_layer_expanded (offset of every layer, used only if the layer has sharp tails); 836 check_polygon_node (outlines_below_eroded, used only in the else-if branch); OverhangCluster::push_back_if_intersects (same region offset again for each cluster); 882-892 layer_outlines_below
- Change: (a) Compute lower_layer_expanded only if sharp_tails_height is not empty. (b) Compute outlines_below_eroded only inside the branch that reads it. (c) Offset a region once per search and reuse it for all clusters. (d) Build the chain layer_outlines_below in one background task while the parallel overhang loop and the grouping run, because only the later loop over the clusters reads it.
- Verdict of the checker: holds with changes. (a), (b), (c) confirmed in code: lower_layer_expanded (TreeSupport.cpp:1246) is read only inside the loop over sharp_tails_height; outlines_below_eroded only in the else-if; push_back_if_intersects offsets the same region again per cluster. All three drop unread or repeated results, so exact. Corrections: (b) is one offset per non-small cluster, so near zero; in (c) the cluster constructor offsets with offset 0 (member default), so the cached shape must not be reused there. (d) is safe by reading (the chain reads only lslices) but overlaps with (a)-(c): once the grouping offsets are gone, little serial work is left to hide the 210 ms chain behind; during the 128-135 ms parallel loop all cores are already busy. So the parts do not add up to 0.35 s. With several objects detect_overhangs already runs once per object in parallel.
- Realistic saving: (a)+(c): at most 0.14 s (bigtree) / 0.16 s (bigu1). (d): about 0.1-0.2 s instead of 0.2 s. Together about 0.25-0.3 s of 9.4 / 9.2 s, not 0.35 s.
- Test: fl-bigtree, fl-bigu1, vy-tree, plus one project each with painted enforcers, with blockers and with a sharp tail; G-code without comments equal to 0.5.0.

### Supports off: the warning check should skip work it never uses (slicing-support-check-supports-off)

- Where: src/libslic3r/PrintObject.cpp:4716 is_support_necessary() -> src/libslic3r/Support/TreeSupport.cpp:882-892 (layer_outlines_below is built before `if (check_support_necessity) return;` and read only after it); 906-907 -> PrintObject.cpp:4918 project_and_append_custom_facets() -> Model.cpp:3814 get_facets_strict() builds a full TriangleSelector twice even with nothing painted
- Change: Build layer_outlines_below only if check_support_necessity is false. In project_and_append_custom_facets skip a volume if FacetsAnnotation::has_facets() (Model.cpp:3829, reads only the paint data) finds nothing of that type. The second change also helps with supports on (20 ms in bigtree and bigu1).
- Verdict of the checker: holds. Confirmed: layer_outlines_below is built at TreeSupport.cpp:882-892, `if (check_support_necessity) return;` comes before both readers (deep_part and check_polygon_node). get_facets_strict (Model.cpp:3814) builds a full TriangleSelector per call, twice per volume (enforcer, blocker). Enforcers do feed the overhangs in this path, so skipping is only exact when no facet of that type exists; has_facets(m_data, type) reads only the paint data. Numbers match: hipoly facets 210, union_ex 130; vy-benchy union_ex 30.
- Realistic saving: hipoly up to 0.4 s of 14.7 s (210 + 130 + 56 ms, one core). mybenchies up to 0.06 s, vy-benchy up to 0.05 s (2-3 samples each, noisy).
- Test: hipoly, mybenchies, vy-benchy: G-code without comments equal. Also one part with a floating region and one with a long cantilever: the same warning must appear. One project with painted supports: the supports must be the same.

### Trim the two busiest loops of the polygon library (slicing-clipper-inner-loop)

- Where: deps_src/clipper/clipper.cpp (compiled through src/libslic3r/clipper.cpp and clipper_z.cpp): 88-105 FRound/Round, 349 TopX, 2458 BuildIntersectList, 2587 ProcessEdgesAtTopOfScanbeam, 1103 ExecuteInternal (m_Scanbeam heap)
- Change: (a) At line 2622 keep the Curr.x that is already stored and set only Curr.y. (b) Round with a direct conversion to integer plus a correction of 1, keeping today's guard for very large values. (c) Optional, measure first: put the fields that are used together next to each other in TEdge.
- Verdict of the checker: holds with changes. (a) checked against every write of Curr in clipper.cpp (lines 434, 794, 982, 990, 2423, 2469, 2622): between BuildIntersectList(topY) and line 2622 nothing changes Curr.x of an edge that reaches that branch, and no edge enters the active list in between, so the second TopX gives the stored value. Exact. (b) only with the range guard: for out-of-range values the truncate-and-correct form wraps differently from floor. (c) has no evidence. Quoting errors: main-thread figures are right (1.54, 2.18, 2.02, 2.90 s), but the all-thread figures in the tables are 2.9+3.3 s (mybenchies), 5.8+5.8 (bigu1), 6.4+5.8 (bigtree), 8.7+8.8 (hipoly), and __adjust_heap in hipoly is 3.7 s, not 2.7 s. The share of TopX/floor inside these functions was not measured.
- Realistic saving: Not provable from the data. Ceiling = own main-thread time (1.5-2.9 s); these loops are mostly list walking, so a realistic guess is a few percent of that, about 0.05-0.3 s per slice. Measure before promising.
- Test: First a comparison run of old and new library on millions of recorded and random polygons (same points in the same order), then all six measured projects byte for byte, then time them five times each.

### Run the curled-edge estimate next to the infill step (slicing-curled-estimate-overlap)

- Where: src/libslic3r/PrintObject.cpp:688 estimate_curled_extrusions(); src/libslic3r/Support/SupportSpotsGenerator.cpp:141 estimate_malformations(); called in src/libslic3r/Print.cpp between the loops for make_perimeters() and infill()
- Change: Compute the estimate as a plain background task over all objects while prepare_infill/infill run, and wait for it before the supports and the export. Only curled_lines is written, and only the export reads it. The step bookkeeping (set_started) allows one active step at a time, so the task must not call it itself.
- Verdict of the checker: holds with changes. Numbers confirmed (hipoly 634 ms, one core, six 1.0-core steps). The layer chain is real (prev_layer_lines). My search agrees: infill/prepare_infill do not write perimeters or lslices; curled_lines is read only in GCode/ExtrusionProcessor.hpp:316. Note set_done(posEstimateCurledExtrusions) is already commented out (PrintObject.cpp:715), so the step bookkeeping is unusual today. Lower-risk variant that keeps one step at a time: inside one layer, compute the per-extrusion part (estimate_points_properties, 294 of 634 ms, reads only the previous layer) on all cores and merge in order.
- Realistic saving: Background task: hipoly up to 0.55 s of 14.7 s, bigtree up to 0.16 s, vy-benchy 0.04 s. In-layer variant: roughly 0.25 s on hipoly. U1 projects: 0.
- Test: vy-benchy, fl-bigtree, hipoly five times each, G-code without comments equal; cancel in the middle and slice again; change only the infill and slice again; one run with a thread checker.

### Do not store five empty texts for every triangle when loading (slicing-3mf-paint-strings)

- Where: src/libslic3r/Format/bbs_3mf.cpp:743-748 (Geometry), 3689 _handle_start_triangle(), 5371-5376 (ObjectImporter), readers at 4830, 4889-4900 and 5018; checksum in deps_src/miniz/miniz.c mz_crc32()
- Change: Store a paint text only if the attribute is there and not empty, as a list of (triangle number, text), and look it up by number when the volumes are made. Reserve nothing for unpainted models. Optional: replace the byte-by-byte checksum with a faster routine that gives the same value.
- Verdict of the checker: holds with changes. Code confirmed (bbs_3mf.cpp:3706-3711, 5371-5376): five strings pushed per triangle, read back only if not empty. Heap confirmed: 361 MB below _handle_start_triangle of the 559 MB loading peak. Two corrections. 1) Same change as ram-load-strings: count once. 2) Of the 360 ms, 161 ms is the attribute search (bbs_get_attribute_value_charptr), which stays unless the attributes are scanned once per triangle. RAM is only the loading hump: the real peak comes later (export: 308 MB heap plus 382 MB in the other allocator, 924 MB resident), as the finding says.
- Realistic saving: Time: hipoly about 0.2 s (0.36 s only with a single attribute scan) plus up to 0.2 s from a faster mz_crc32 (240 ms today), of 3.2 s loading. mybenchies about 0.05-0.1 s. RAM: hipoly loading hump 559 -> about 310 MB; highest resident memory unchanged.
- Test: Load and save projects with colours, seams, supports and fuzzy skin painted, with one and with several volumes: the saved paint data must be equal. Slice mybenchies, base and hipoly and compare byte for byte. Measure the memory while loading hipoly.

### Faster sorting of triangle edges before cutting the model (slicing-edge-sort)

- Where: src/libslic3r/TriangleMesh.cpp:521-560 EdgeToFace / create_edge_map() (std::sort at the end), 567 its_face_edge_ids_impl(); used by src/libslic3r/TriangleMeshSlicer.cpp:1900 slice_mesh()
- Change: For meshes above a size limit use a counting sort by the lower vertex number, or tbb::parallel_sort with a complete order (vertex_low, vertex_high, face, edge). Keep std::sort for small meshes such as support branches. In a clean mesh each edge has two triangles and both get the same number whichever comes first, so the result is the same.
- Verdict of the checker: holds. Code confirmed (TriangleMesh.cpp:521-611): operator< compares only (low, high), so ties are ordered by std::sort internals. For an edge with exactly two entries both get the same number whichever comes first, and numbers are handed out in (low, high) order, so the result is equal. Only groups of three or more can differ. A concrete rule keeps the old result: after the new sort, if any group has more than two entries, redo with std::sort. Numbers match: hipoly 270 ms (introsort 160 + final insertion sort), mybenchies 118 ms, vy-benchy 30 ms.
- Realistic saving: hipoly up to 0.19 s of 14.7 s, mybenchies up to 0.07 s of 15.5 s, vy-benchy 0.02 s.
- Test: Compare the edge numbers of old and new for all test models plus some damaged meshes, then G-code of hipoly, mybenchies and vy-benchy byte for byte.

### Vertical shells: calculate two helper shapes only when they are needed (slicing-vertical-shells-lazy)

- Where: src/libslic3r/PrintObject.cpp:1840 discover_vertical_shells(), third parallel loop: object_volume (intersection of the layer below and above) and internal_volume (closing of polygonsInternal), read only inside the remove_if for pieces below the area limits
- Change: Create object_volume and internal_volume on first use inside the remove_if, or only if at least one piece is smaller than the larger area limit. Order and content stay the same.
- Verdict of the checker: holds. Code confirmed (PrintObject.cpp:2201-2227): object_volume is read only when the area is between the two limits, internal_volume only when the first condition is true; both are pure results of unchanged data, so lazy creation is exact. The CPU figures quoted match the trees (intersection 1304 / 2307 / 708 / 394 ms). How often tiny pieces occur was not recorded, so only the closing part is certain.
- Realistic saving: Certain: about 0.02-0.03 s. Ceiling: bigu1 0.21 s, hipoly 0.33 s, bigtree 0.11 s, mybenchies 0.07 s. Real value in between, not provable without a counter.
- Test: All six measured projects byte for byte; count how often the shapes are really built and compare the time of the step.

### Slim down the preview's per-move and per-path tables (ram-preview-tables)

- Where: src/slic3r/GUI/PathData.hpp:47-51 (MoveNodeGroup), 72-92 (LegacyPathRecord); src/slic3r/GUI/PathData.cpp:150-183 (AddNode, AddMoveNodeGroup), 446-505 (AssembleSteps), 605-665 (BuildLegacyPaths), 670-750 (ComputeSliderEndpoints)
- Change: (a) LegacyPathRecord: the seven matching floats are only needed for the run that is still open, so keep them in one local variable. Replace the start/end positions by one bit 'connected to the previous travel', computed when the next travel record opens. 64 -> 12 bytes. (b) MoveNodeGroup: the node numbers of a group are always consecutive, so store only the first node number (count = next group minus this one) instead of a small vector per move. 32 -> 8 bytes and about 2 million fewer tiny memory requests. (c) Reserve groups, nodes and steps from the known number of moves per layer.
- Verdict of the checker: holds. Heap figures confirmed in g1 idle2 (BuildFromResult 341 MB: AssembleSteps 191, BuildLegacyPaths 134). Code confirmed: the seven floats are read only through LegacyPathMatches on the last record; the chain test compares a travel record with the previous travel record only, and Eigen isApprox is symmetric, so one bit per travel record gives the same chains. AddNode is the only place that adds nodes, always to the group being built, so node numbers per group are consecutive. Largest RAM item in the list.
- Realistic saving: About 200 MB of the 1195 MB slicer heap after slicing mybenchies (109 + 71 + 8 + 14, calculated). Resident likely about 50 MB more, because each 4-byte list occupies 32 bytes (calculated, not measured).
- Test: For mybenchies and a print with arcs, write ComputeSliderEndpoints of all layers and all GPU table bytes to a file, before and after, for several view types and with travels on and off. The files must be equal. Then repeat the heap recording.

### Free preview tables once they are on the graphics card (ram-preview-upload)

- Where: src/slic3r/GUI/PathData.cpp:271-316 (UploadTables), 185-215 (RefreshVisibleSteps), 230-268 (RefreshMoveAttributes); PathData.hpp:113-114 (record counts); users in PathRenderer.cpp:402 and 440
- Change: After a successful upload release _nodes, _attributeRecords, _pathStepRecords and _markerStepRecords of that layer. PathStepRecordCount and MarkerStepRecordCount then use the size of the sid lists, which stay (9.3 MB).
- Verdict of the checker: holds. Confirmed: _nodesDirty is set only in Reset and AssembleSteps (PathData.cpp:325, 504), so nodes upload once; _attributeRecords and the step records are rebuilt from _groups/_steps on every view or visibility change; the record counts can come from the sid lists (one sid per record). Figures match idle2 (RefreshMoveAttributes 32 MB, RefreshVisibleSteps 47 MB incl. 9 MB sids).
- Realistic saving: About 112 MB (42.7 + 31.6 + 37.9), for layers drawn at least once; adds to ram-preview-tables.
- Test: Switch through all view types, hide and show travels and single filaments, move both sliders, load a second plate and come back. Compare screenshots before and after, then repeat the heap recording.

### Smaller entry per G-code move (104 to 68 bytes) (ram-moves)

- Where: src/libslic3r/GCode/GCodeProcessor.hpp:152-185 (MoveVertex); GCodeProcessor.cpp:5059-5107 (store_move_vertex); about 45 lines in GCodeViewer.cpp and PathData.cpp:173-175 read interpolation_points
- Change: Step 1 (small): drop arc_center_position; it is written but I found no reader. 104 -> 88 bytes. Step 2 (medium): keep the arc points in a side list of the result and store only a 4-byte index per move. About 68 bytes, and the entry becomes plain data that is cheaper to move when the list grows.
- Verdict of the checker: holds. Struct layout checked: 104 bytes today, 88 without arc_center_position, 68 with a 4-byte index instead of the vector. arc_center_position is written only by position in store_move_vertex (GCodeProcessor.cpp:5097) and has no reader in src. 218 MB confirmed in h-mybenchies and still alive in g1 idle2; the doubling hump (412 MB) is in the heap timeline.
- Realistic saving: Step 1: about 34 MB (2^21 x 16 bytes). Both steps: about 75 MB kept. Peak: bigu1 up to 113 MB at the doubling moment, mybenchies up to 75 MB. Calculated.
- Test: Compare G-code of the reference projects byte by byte, including one project with arc fitting on. Compare the preview of an arc project in both preview methods. Repeat the h-mybenchies and h-fl-bigu1 recordings.

### Store paint text per triangle only where there is paint (ram-load-strings)

- Where: src/libslic3r/Format/bbs_3mf.cpp:743-748 (lists), 3706-3711 and 5371-5376 (filling), 4830-4834, 4889-4900, 5018-5022, 5057-5065 (reading); deps_src/admesh/stl.h:171-175 and 245-251 (FaceProperty, get_property)
- Change: Keep (triangle number, text) pairs only for non-empty texts. Also leave its.properties empty when no triangle has a special property: get_property already fills it on demand.
- Verdict of the checker: holds with changes. Same change and same 336 MB as slicing-3mf-paint-strings; do not count twice. Extra part checked: its.properties is read only at bbs_3mf.cpp:7176 (guarded by size) and get_property fills it on demand, so leaving it empty is safe. As stated, no measured project gets a lower overall peak.
- Realistic saving: Only the extra part is new: about 14 MB kept for four Benchies (16 bytes per triangle, calculated). Loading hump: hipoly about 250 MB, mybenchies up to about 168 MB (calculated). Highest resident memory unchanged.
- Test: Load projects with painted supports, seams, colours and fuzzy skin plus one with several parts per object, save them again and compare the saved files. Compare the sliced G-code byte by byte.

### Build the full model for the preview shell only when it is drawn (ram-shells)

- Where: src/slic3r/GUI/GCodeViewer.cpp:3372-3489 (load_shells); src/slic3r/GUI/3DScene.cpp:947-1052 (load_object_volume), 808-850 (choice of detail), 1361 (is_initialized check), 620; src/slic3r/GUI/GLModel.cpp:480-515, 897-956
- Change: In load_object_volume remember only the shared mesh and its bounding box. Create the full GLModel in the branch that draws it in full detail. The shell stays visible exactly as now.
- Verdict of the checker: holds with changes. Confirmed: load_object_volume always calls v.model.init_from (3DScene.cpp around 995) and the full model is drawn only in the fallback branch; 76 MB from load_shells stays alive through the idle2, orbit and device phases. But the saving exists only while the simplified models are drawn, which depends on window size and zoom and was seen only in the test window. GLModel is a value member that other code asks for bounding box, triangle count and is_initialized; I did not check those places one by one, so the risk is higher than a plain lazy init.
- Realistic saving: Up to 95 MB (75.7 + 18.9) and up to 116 ms window time after slicing; 0 when zoomed in on a large screen. Not provable for the owner's screen.
- Test: Prepare and Preview: zoom far out and close in, click on objects, make the thumbnails, use painted and unpainted copies. Compare screenshots and repeat the heap recording.

### Line tables: right size at once, and only one copy (ram-lines)

- Where: src/libslic3r/GCode/GCodeProcessor.cpp:4390 (m_gcode_lines_map), 4422 (push_back), 4227-4235 (lines_ends); src/slic3r/GUI/GCodeViewer.cpp:540-547 and GCodeViewer.hpp:655 (second copy)
- Change: Line map: use two 32-bit numbers (gcode_id is already 32 bit) and reserve the known number of lines. lines_ends: reserve, then share one read-only table between result and viewer through a shared_ptr.
- Verdict of the checker: holds. Confirmed: m_gcode_lines_map is vector<pair<size_t,size_t>> (16 bytes per line) pushed without reserve; GCodeWindow::load_gcode copies lines_ends (GCodeViewer.cpp:547). Heap: run_post_process 34 MB kept in idle2, viewer copy 22 MB.
- Realistic saving: Kept in the window: about 34 MB. Command-line peak: about 24 MB alone. Small.
- Test: Compare G-code byte by byte. In the preview compare the shown G-code text at the first, a middle and the last line. Start a new slice while the G-code window is open. Repeat the h-mybenchies recording.

### Font pictures and profile copies that stay after the start (ram-start-leftovers)

- Where: src/slic3r/GUI/ImGuiWrapper.cpp:2748-2802 (init_font); deps_src/imgui/imgui_draw.cpp:1997 (ClearTexData); src/slic3r/GUI/MainFrame.hpp:410, MainFrame.cpp:250; src/slic3r/GUI/UnsavedChangesDialog.cpp:2157-2190, 2213-2262; Tab.cpp:6913
- Change: (a) Call io.Fonts->ClearTexData() right after glTexImage2D; no other reader of these pixels was found. (b) Optionally free only the font file bytes. (c) Create the compare window on first use and skip update_presets while it does not exist; show() already refreshes its copies each time.
- Verdict of the checker: holds. Heap confirmed in idle1 and idle2 (GetTexDataAsRGBA32 58 MB, ImFileLoadToMemory 16 MB, DiffPresetDialog 29 MB). Checked the one trap: in this ImGui (1.83) IsBuilt() depends on the pixel pointers, but nothing in src or deps_src calls it, and GetTexDataAs* is called only in init_font, so ClearTexData after the upload is safe. diff_dialog is a value member of MainFrame with four users; show() refreshes its copies.
- Realistic saving: About 55 + 16 + 28.6 = 99 MB kept, plus up to 67 ms at start.
- Test: Check texts and icons in the 3D view, change language and screen scale so that the font is built again, use the text tool. Open 'Compare presets' twice, transfer a setting, save a profile while it is open and while it was never opened.

### Remove two unused tables from every click-search tree (ram-aabb-dead)

- Where: src/libslic3r/AABBMesh.hpp:33-34, 135-136; src/libslic3r/AABBMesh.cpp:75-108; created per object in src/slic3r/GUI/3DScene.cpp:1026-1028
- Change: Delete m_vfidx and m_fnidx and their two access functions. The tree itself (67 MB) stays.
- Verdict of the checker: holds. Confirmed by search over src: m_vfidx and m_fnidx are only constructed and copied; vertex_face_index() and face_neighbor_index() have no caller. Heap: AABBMesh 103 MB, VertexFaceIndex 25, its_face_neighbors 11.
- Realistic saving: 36 MB for four Benchies and about 50 ms on the window thread when opening the project.
- Test: Full compile. Click, measure, cut, place on face and paint on several objects. Compare G-code of a project that uses SurfaceContour byte by byte.

### Put the temporary G-code on the disk instead of the RAM disk (ram-temp-files)

- Where: src/Snapmaker_Orca.cpp:1084-1085 (temp folder of the system); src/libslic3r/Model.cpp:1112-1130 (backup folder below it); src/libslic3r/GCode/GCodeProcessor.cpp:4246 (second file .postprocess); scripts/flatpak/io.github.Snapmaker.Snapmaker_Orca.yml finish-args
- Change: Add --env=TMPDIR=/var/tmp to the Flatpak settings. It can be tried first with a Flatpak override, without a new build.
- Verdict of the checker: not provable. Not observed: the program was not running, and nothing in the recordings shows where the file lies. What I could confirm: the temp folder comes from wxFileName::GetTempDir (Snapmaker_Orca.cpp:1084), which follows TMPDIR; /tmp and /run/user/1000 are RAM disks here; the Flatpak settings set no TMPDIR. The check is one look at the file location with a plate sliced. Value is small on this PC (31 GB RAM, RAM-disk pages can be swapped out). One real point in favour: /run/user/1000 holds only 3.2 GB.
- Realistic saving: If confirmed: about 75 MB per sliced plate outside the program's own memory number, about 150 MB for the moment when both files exist. No time gain; export may get slightly slower.
- Test: With the program open and a plate sliced, look where the .gcode file lies and compare the used size of the RAM disk before and after the change. Check export, upload to the printer and project recovery after a forced stop. Measure the export time in both cases.

### Shared filament library is deleted and copied again at every start (window-filament-library-recopy)

- Where: src/slic3r/Utils/PresetUpdater.cpp:1423 (OrcaFilamentLibrary inserted into the install list unconditionally), :1340-1372 (remove_all and re-copy), :303-314; src/libslic3r/utils.cpp:852 (fdatasync per file)
- Change: Copy the library only when the resource content differs from what is installed: keep a stamp of the resource version plus the Trolli build ID (or a file list with sizes and hashes), and copy when the stamp or the installed files do not match.
- Verdict of the checker: holds. Code confirmed: PresetUpdater.cpp:1423 always inserts OrcaFilamentLibrary, :1466 always calls install_bundles_rsrc, which does remove_all and a full copy (:1340-1372) with fdatasync per file (utils.cpp:852). g1: 410 ms in both the CPU and the wall tree. I checked the owner's disk (read only): the installed library files carry modification times from 22:24:20.281 to 22:24:20.707 on 12-25, the log folder changed at 22:24:25, while Snapmaker.json is from 12-24. So the copy ran at the last start and took about 0.43 s on the real disk. That is one start, the code says every start. Safest form: compare each resource file with the installed one byte for byte (1.1 MB, a few ms), copy only differing files and remove extras; this keeps today's self-repair and needs no version stamp.
- Realistic saving: About 0.4 s per window start (0.41 s measured in the recording, about 0.43 s read from file times on the owner's disk).
- Test: Start twice and confirm the second start leaves the files' timestamps unchanged. Change one resource preset in a test build and confirm it is re-copied. Delete one installed file and confirm it is restored. Slice a project that uses a library filament and compare the G-code.

### Text atlas for the 3D view: about 21,000 Chinese characters drawn and compressed on the main thread at the first frame (window-font-atlas)

- Where: src/slic3r/GUI/ImGuiWrapper.cpp:524 (init_font(true)), :2673 (always adds GetGlyphRangesDefault, even for English), :2748 and :2792-2793 (DXT5 upload); deps_src/imgui/imgui_draw.cpp:2853-2863 (that range includes 0x4E00-0x9FAF)
- Change: 1) Call init_font(false) so the atlas is uploaded uncompressed. 2) Optionally rasterise the atlas on a worker thread during start-up and only upload on the main thread. Keep all glyphs, so Chinese and Japanese names still display.
- Verdict of the checker: holds with changes. Code confirmed: new_frame calls init_font(true) (ImGuiWrapper.cpp:524); GetGlyphRangesDefault in this tree includes 0x4E00-0x9FAF (imgui_draw.cpp:2861) and is always added (:2673); DXT5 upload at :2792. g1: init_font 1110 ms on the main thread, 719 ms in libgallium, 380 ms rasterising. The 719 ms is the software GPU stand-in compressing the texture and must not be claimed for the owner's PC; on a real driver the compression also runs on the CPU inside the driver, but how long is unknown. The 380 ms is real but only moved to a worker, and ImGui 1.83 builds the atlas inside the global ImFontAtlas, so a worker build needs a separate atlas object. Uncompressed upload costs about 58 MB of graphics memory instead of about 15 MB. The finding misses the RAM side: the pixel data is never released (see missed).
- Realistic saving: On the owner's PC proven: 0 s. Possible: up to 0.38 s if rasterising is moved off the main thread, plus an unmeasured driver share. 1.1 s applies only to the measuring machine. Needs one timing of init_font on the real PC before any work.
- Test: Time init_font before and after on the owner's PC. Check the labels, icons and a Chinese object name in the 3D view in the test window.

### Bambu pages, Calibration and the compare window are built at every start although the U1 never shows them (window-unused-pages)

- Where: src/slic3r/GUI/MainFrame.cpp:1293 (MonitorPanel), :1317 (CalibrationPanel), :1385-1396 (removed again), :1340-1372 (show_device already creates both if null); :250 (diff_dialog built as a member); :1313 and Project.cpp:54 (hidden Project page creates a web view); StatusPanel.cpp:1053-1056 (camera player and web view)
- Change: Do not create MonitorPanel and CalibrationPanel at start; let the existing show_device(true) path create them for Bambu printers. Create diff_dialog on first Compare click. Create the Project page's web view on first show. Add null checks at the direct users (MainFrame.cpp:2385, 2448; HMSPanel.cpp:124; CalibrationWizardCaliPage.cpp:173; MultiMachineManagerPage.cpp:22, and others).
- Verdict of the checker: holds with changes. Confirmed: MonitorPanel and CalibrationPanel are built in init_tabpanel (MainFrame.cpp:1293, :1317), show_device(false) removes them again, show_device(true) already creates them when null; diff_dialog is a value member (MainFrame.hpp:410, .cpp:250). g1: CalibrationPanel 275 ms, MonitorPanel 109 ms CPU / 219 ms wall, DiffPresetDialog 67 ms; heap 18 + 9 + 29 MB still alive after slicing. Risk is understated: grep finds 35 uses of m_monitor/m_calibration in MainFrame.cpp alone, more in other files, and diff_dialog as a value member is used by bind_diff_dialog at construction, so making it lazy changes the binding code too. A missed null check is a crash, and the Device page was already a trouble spot in 0.3.5. The Project web view and the 160 MB WebKit figure are not backed by a measurement (ProjectPanel shows 9 ms).
- Realistic saving: About 0.45 s CPU / up to 0.56 s wall per start and about 56 MB heap for non-Bambu printers. Widget construction is ordinary CPU work, so it applies to the owner's PC. Web-process memory: not provable.
- Test: Start with the U1, switch to a Bambu preset and back, open Device and Calibration, use Compare presets, load and save a project, and change theme and screen scaling.

### A full copy and analysis of every model is made only to learn its outer box (window-lod-bounds)

- Where: src/slic3r/GUI/3DScene.cpp:449 (TriangleMesh originMesh(*itsCopy)), :454-475 (only stats().min and max are used); TriangleMesh.cpp:45-69 (the constructor runs fill_initial_stats: volume, neighbours, parts)
- Change: Take the bounding box from the source mesh's existing stats (or compute only min and max) and capture those two points in the worker thread instead of a whole TriangleMesh.
- Verdict of the checker: holds. Confirmed: 3DScene.cpp:449 builds TriangleMesh originMesh(*itsCopy) on the main thread, whose constructor runs fill_initial_stats (volume, face neighbours, patches, open edges; TriangleMesh.cpp:45-69), and only stats().min/max are read in the worker (:472-473). The lambda captures originMesh by value, which is one more full copy. Called twice per volume (:1015, :1020). g1: 145 ms wall and CPU, 91 ms in fill_initial_stats. The bounding box computed by update_bounding_box alone gives the same two points, so the accept/reject decision is unchanged.
- Realistic saving: Up to 0.145 s main-thread time when opening the 4-Benchy project (15 samples, +/-25 %) plus two temporary mesh copies per volume.
- Test: Open the project, zoom far out and in, and check the simplified models still appear (log lines 'LOD simplify: completed').

### While opening a project, the outline shape of each object is computed one after another (window-hull-parallel)

- Where: src/libslic3r/Format/bbs_3mf.cpp:2119 (object loop), :4852 and :4870 (add_volume, then calculate_convex_hull)
- Change: Beyond the prototype that removes the second computation: compute the remaining hulls of all volumes in a parallel loop before the objects are assembled, keeping the same order of results.
- Verdict of the checker: holds with changes. Confirmed: bbs_3mf.cpp:4852 add_volume computes the hull in the ModelVolume constructor, :4870 computes it again; 480 + 450 ms wall in the command line, 500 + 483 ms in the window. One Benchy costs 240 ms for both (c-vy-benchy), so mybenchies really is four equal volumes of about 120 ms each; the author's unconfirmed assumption holds. Qhull 8.0.1 through orgQhull::Qhull keeps its state per instance, so parallel hulls are safe in principle. A simpler variant with the same gain is not named: the four meshes come through the non-shared branch but are equal, so reusing the hull for a mesh with identical bytes needs no threads and no reordering. The hull only feeds arrange, collision and sequential-print checks; Qhull is deterministic, so the result is the same either way.
- Realistic saving: After the prototype 480 ms remain; parallel or reuse saves at most about 0.36 s wall for mybenchies, 0 for one object. fl-hipoly (570 ms for one mesh) gains nothing.
- Test: Open and slice the 4-Benchy and 6-cube projects before and after and compare the G-code; compare arrange results.

### After slicing, the preview builds its tables on the window thread and keeps a large list with spare room (window-preview-tables)

- Where: src/slic3r/GUI/PathData.cpp:333-351 (BuildFromResult), :446 onwards (AssembleSteps, one loop per layer), :613-668 (BuildLegacyPaths, push_back without trimming)
- Change: Run AssembleSteps as a parallel loop over layers. Call shrink_to_fit on _legacyPaths (or count first and reserve). Check which record fields the readers need before shrinking the record itself.
- Verdict of the checker: holds with changes. Numbers confirmed: load_toolpaths_gpu 421 ms main thread, BuildFromResult 314 ms; heap alive after slicing AssembleSteps 191 MB, BuildLegacyPaths 134 MB, BuildLayers 16 MB. AssembleSteps (PathData.cpp:446) works per layer with a seam cursor found by lower_bound per layer and writes only into its own layer, so a parallel loop looks safe. _legacyPaths is grown by push_back without reserve (:655). 134 MB = 2^21 records of 64 B is the author's inference; with 2.03 million moves and heights changing on almost every gradient move the list may be nearly full, so the RAM gain can be close to zero. The larger table (AssembleSteps, 191 MB) is not addressed. BuildFromResult timing here is ordinary CPU, not the software GPU.
- Realistic saving: Time: at most about 0.1 s (120 ms over the busy cores). RAM: 0-67 MB, fill level not measured; log size and capacity first.
- Test: Compare the slider end numbers, seam markers and view modes before and after on the mybenchies plate; log the size and capacity of _legacyPaths.

### Mouse-picking search structures are built one by one for every object while loading (window-picking-trees)

- Where: src/slic3r/GUI/3DScene.cpp:1027 (MeshRaycaster per displayed volume); MeshUtils.hpp:161-167 (builds the tree and normals immediately)
- Change: In reload_scene, build the raycasters of all new volumes in a parallel loop, and share one when two volumes use the same mesh. Building them only on first use is the other option (upstream PR 1266, which we do not have), but mouse hover would probably trigger it at once in the Prepare view.
- Verdict of the checker: holds with changes. Confirmed: MeshRaycaster is built per displayed volume at 3DScene.cpp:1027 and its constructor builds the AABB tree and normals at once (MeshUtils.hpp:161-167). g1: AABBMesh 250 ms main thread, 103 MB alive at the end of start, slice and idle2. Building is pure CPU and can run in parallel, but load_object_volume is called one volume at a time from reload_scene, so the loop has to be split. Sharing by mesh pointer will not hit for this project (four separate meshes, see hull finding); sharing by equal content would. Lazy building only saves RAM until the first hover, as the author says.
- Realistic saving: Parallel: at most about 0.19 s when opening mybenchies. RAM: up to 77 MB (three of four trees) only with content-based sharing, which the finding did not propose; lazy building: no dependable figure.
- Test: Time the project load; check hover highlight, selection, painting and face measuring.

### 9.7 GB of development test folders sit in the slicer's cache on this PC (window-disk-test-leftovers)

- Where: ~/.var/app/io.github.Snapmaker.Snapmaker_Orca/cache/ (not part of the source code)
- Change: Ask the owner, then delete these named test folders and scripts only. Keep the normal cache folders (mesa_shader_cache, nvidia, snapmaker-orca unless checked). Point future tests at a folder outside the app's data.
- Verdict of the checker: holds. Checked on this PC with du (read only): app data 9.9 GB; cache/gpu-timing-repeat-1798069639 5.0 GB, orca-cli-test 3.4 GB, gpu-timing-final-1798070060 864 MB, gpu-bench-1798067377 147 MB, orca-vtest-* 40 + 58 + 81 + 98 MB, two orca-gltest-zink folders 4.3 MB each. The normal folders (snapmaker-orca 52 MB, mesa_shader_cache 7.5 MB) are small. Nothing was deleted. Permanent deletion needs the owner's yes and a look into the timing folders first.
- Realistic saving: About 9.7 GB of disk (5.0 + 3.4 + 0.86 + 0.15 + 0.28). No speed or RAM effect.
- Test: du before and after; start the slicer and open a project.

### 29,175 old debug pictures remain after debug output is switched off (window-disk-debug-svgs)

- Where: ~/.var/app/io.github.Snapmaker.Snapmaker_Orca/config/Snapmaker_Orca/SVG/ (written by export_local_z_plan_debug, called from src/libslic3r/PrintObjectSlice.cpp)
- Change: Once, with the owner's yes, delete only files named local-z-plan-*; optionally have the fixed build remove files with exactly that pattern on first start.
- Verdict of the checker: holds. Checked on this PC: config/Snapmaker_Orca/SVG is 160 MB with 29,176 entries: 29,108 local-z-plan-obj-N-layer-N-pass-N.svg, 67 local-z-plan-obj-N.json, 1 emboss-mixed. The writer is export_local_z_plan_debug (PrintObjectSlice.cpp:2725, called at :4165 and :4705). Nothing was deleted. An automatic clean-up at first start is a new behaviour and should be labelled; a one-time manual delete with the owner's yes is enough.
- Realistic saving: 160 MB and 29,175 files. No speed effect.
- Test: Count files before and after; slice a gradient project and confirm nothing new appears.
