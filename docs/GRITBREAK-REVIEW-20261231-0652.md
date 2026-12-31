# Twin Bins strict predecessor qualification — 2026-12-31 06:52 UTC

Base 790857fe1e3c5a2d384852412a483a031a862325, predecessor #1; successor #3 untouched. Exact frozen stock 816f2830d2ff011d711a25ab2d2fa8b8cf095f98. DevRig native isolated review, no human play claim.

Eight alternating native pairs: frozen stock 8/8 passed, current Tripworks-aligned candidate 7/8. Candidate pair 5 idle unexpectedly broke one lower receiver bond while all 13,000 stock grains were conserved. Diagnostic-only trace reproduced tick 30, receiver link 76881, ordinary unweakened adjacent lower material cells, driver far from fracture. Room geometry was unchanged by prior Tripworks alignment. Existing CUDA cell-member order is not deterministic for Twin Bins.

Scoped fix: enable existing stable solver ordering for level 10 (Twin Bins) in addition to existing levels 1/2. No geometry, strength, solver thresholds or scoring changes, no diagnostic instrumentation shipped. Exact normalized source 4c622e4f44cabdab61071e6c46c5e704113caa4a.

Four consecutive actual native repetitions passed with identical physical counts across all four (wall clock varied). All 13,000 stock particles conserved, zero bad particles. Full arm releases at ticks 114 and 150, falling counts 101/147. Held arm 94/4 and no second bin release. Idle zero broken bonds. Short/held second receiver gate retained. Lower receiver collateral increases under stable ordering: full 1372 bonds versus prior nondeterministic 145–1084, held 778 versus 4–688. This is real physical variability/order dependence, not suppressed scoring; retain for evaluation. Approx 3.8 ms idle, 5.9–7.1 ms charged ticks in tested run only.

Disposition: narrow correction checkpoint, no Ready/merge. Independently verify exact combined head and applicable release/portable qualification, including changed room and relevant legacy controls, before admission. No force push, successor mutation or public binary.