# Selective Relay native qualification — 2027-01-01 10:08 developer slice

Base: draft #9 exact `1558d16cb13fd87c12827fea7c7562186198ab17` (main-based). No solver, scene, scoring, source format, authored recipe, existing journal or earlier circuit changes.

New hidden `gritbreak-play --selective-witness` reads the shipped v3 example from a repository-root working directory, round-trips each authored variant, runs normal Heavy Ram forward input on the real CUDA solver and ordinary 10 Hz score observation, renders start/result GDI frames, checks stock, invalid-particle count, collateral limits and retry. The witness intentionally distinguishes the original modest 1% example from a stricter optional authored 20% challenge; group 3 protected in both. Negative uses the same 20% challenge with group 1 protected and identical input. Only the parameters already exposed by Workshop change; this is not a score override. The stronger positive additionally requires real fracture in each target at the existing 10%-chain threshold and at least 50 displaced grains in **each** target.

Fresh x64 MSVC 17.14.40 / CUDA 12.8 toolkit SM75 DevRig build completed. Existing native host contract executable passed the inherited v1/v2/v3, Workshop, replay, salvage, tour, chain, Isolation Works, and original arena checks. GPU/GDI was hidden/offscreen using the shared same-session capture mutex held only during actual GPU runs. Three repetitions of the new test exited 0; no invalid particles and 3,400 finite stock retained in all arms; actual native identity 13,626 particles and 77,301 links. No foreground interaction or claim of cross-session exclusion.

| Repeat | Arm | ticks | result | per-target broken bonds | per-target moved grains | aggregate broken / required |
|---|---|---:|---|---|---|---|
| 0 | 1%, preserve #3 | 42 | Clear | 7067, 1, 0 | 2119, 0, 0 | 7068 / 453 |
| 0 | 20%, preserve #3 | 48 | Clear | 7429, 3088, 0 | 2206, 1962, 0 | 10517 / 9054 |
| 0 | 20%, preserve #1 | 30 | Collateral | 6425, 0, 0 | 1182, 0, 0 | 0 / 10695 |
| 1 | 1%, preserve #3 | 48 | Clear | 7447, 3205, 0 | 2190, 1966, 0 | 10652 / 453 |
| 1 | 20%, preserve #3 | 48 | Clear | 7591, 2834, 0 | 2143, 1982, 0 | 10425 / 9054 |
| 1 | 20%, preserve #1 | 30 | Collateral | 6442, 0, 0 | 1225, 0, 0 | 0 / 10695 |
| 2 | 1%, preserve #3 | 48 | Clear | 7469, 4042, 0 | 2210, 1716, 0 | 11511 / 453 |
| 2 | 20%, preserve #3 | 48 | Clear | 7237, 3871, 0 | 2261, 1766, 0 | 11108 / 9054 |
| 2 | 20%, preserve #1 | 30 | Collateral | 6702, 0, 0 | 1154, 0, 0 | 0 / 10695 |

Protected group #3 limits 1,453 eligible bonds / 372 moved grains; actually zero in all clear arms. Protected group #1 limits 1,043 / 266, exceeded before ordinary clear; its destruction contributes **zero** aggregate demolition. Exact same ordinary input thus genuinely changes outcome when protection is authored differently. Original 1% example permits a nominal second group's single broken bond and zero movement; it is a modest encounter, not a meaningful two-target destruction guarantee. This slice does not silently revise the rules or fixture. An exploratory 50% authored challenge failed with actual group-3 collateral at tick 60 (7,649 / 3,782 / 2,877 broken, 2,201 / 3,024 / 1,141 moved), so it is not claimed as playable. 20% is a genuinely more destructive optional example than 1%, selected below that overreach; three measured passes, not a universal deterministic guarantee. A stricter per-group gameplay contract or authored recipe change would be a separate design decision.

No full CI, merge, Ready or remote mutation performed by this worker. GDI captures and raw logs retained locally; this is a headless native-control witness, not interactive human play.
