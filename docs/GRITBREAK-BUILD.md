# Build and verify GRITBREAK

This repository retains the Granularity runtime and adds an opt-in GRITBREAK mode. The optional standalone Windows target uses the native CUDA solver and a compact GDI front end; no Vulkan SDK or shader compiler is required for that target. No binary is committed. Start from [the upstream source build guide](SOURCE.txt) and [Windows controls and memory profile](WINDOWS.txt). The upstream engine pin is cbdf62260417525539e553c23d2a40378c68aca9.

## Standalone Windows game (CUDA)

Use the x64 Developer PowerShell, CUDA Toolkit (the DevRig build uses 12.8.93), CMake 3.29+ and Ninja. Set CUDA toolkit/bin and the compiler environment on PATH. A GTX 1650 Super targets SM75; choose the architecture appropriate for other GPUs. The standalone executable does not change the editor entry point.

```powershell
cmake -S tests/native -B build-grit-play -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_ARCHITECTURES=75 -DCUDAToolkit_ROOT=<local-toolkit>
cmake --build build-grit-play --target gritbreak-play
.\build-grit-play\gritbreak-play.exe
```

Enter starts or pauses, WASD or arrows drive, Shift temporarily increases throttle from 24% to full, Space brakes, E raises and Q lowers the ram, Tab toggles survey camera, R restores the scene paused, 1 / 2 / 3 select Sluice Vault / Catchhouse / Tailings Lock, Esc closes. Keep the ram at precision throttle when approaching the receiver. The HUD uses real tagged-particle containment, fracture count and dwell, with progress visible from the overhead camera. A successful deposit requires backing away after seating the entire cargo. The display follows the same authored, linked-particle scene as the Vulkan mode, not a separate scripted simulation. GDI draws all actual solver samples; no render-only or invented debris. The driven ball is still kinematic, not a rigid-body force integrator.

Catchhouse uses an elevated kinematic ram and a 15% precision drive so the player can shunt the linked gold salvage gently off the shelf. An actual linked, corner-pinned cloth sheet deforms beneath it. The steel rim rails have an open bottom, so falling through the missing fabric cannot count as a catch. Wait until every cargo particle is within the fabric catch volume, physically supported by measured nearby fabric, slow, and the ram is withdrawn. The HUD reads actual net sag. Press 1 to return to Sluice without changing its authored geometry.

The native `--catch-witness` comparison is a separate no-window mode with the same cargo, shelf and rim but without fabric as the negative control. It saves actual `catch-start.bmp`, `catch-mid.bmp`, `catch-result.bmp`, `catch-no-net.bmp`, `catch-survey.bmp` and `catch-witness.txt` in its current directory. This is a scripted input receipt, not evidence of manual keyboard play.

The same executable supports a no-window `--witness` mode that builds real before/after scene frames from the native solver, attempts a controlled shunt, checks receiver and reset state and contrasts a full-throttle attempt, and writes `grit-start.bmp`, `grit-fracture.bmp`, `grit-result.bmp`, `grit-full-throttle.bmp`, and `grit-view-witness.txt` in its current directory. Use an isolated writable output directory. It is a scripted control witness, not a substitute for actual manual play. A nonzero exit means the expected successful deposit or reset was not observed. On Windows wait for the GUI-subsystem process to exit when invoking from a shell.

Tailings Lock (3) puts a real packed cohesive Mud bed beside a narrow steel guide. Use precision drive along the marked clean lane, break the brittle lip, and seat all gold in the teal receiver; stay clear while it settles and keep the receiver at or below 100 tagged tailings centers. Crossing the bed drives physical material into the bay and can block completion. The HUD counts actual tailings, not a simulated dirt counter. The ram is kinematic: no claim of native mud reaction force on the ram. The matching dry control uses the exact same seeds, particle identities and geometry, changing only the native catalogue material.

Use `--tail-witness` in an isolated writable directory for a clean wet route, contaminated wet shunt, and the same shunt with dry grains. The mode runs actual CUDA, verifies no bad particles, finite stock, clean deposit, contaminated negative, matched material response, exact reset and all three level selections, then saves actual start/mid/result BMPs and `tail-witness.txt`. This is scripted native control evidence, not foreground manual play.

## Hydraulic recovery control
Hold E to raise the native swept ram up to 34 cm above its ordinary working height, and Q to lower it. The normal drive still shunts material at ground (or shelf) height. Raising the ram lets the player reposition across low stock without sweeping it sideways, then lower on the useful side of an obstruction. It does not grab cargo, teleport, remove grains, or alter the scoring predicate. Brake and lift can be used together. Reset and level selection return the ram to ordinary height. Lift is bounded; high walls still interact with the actual collider. Use oblique view to see height and the projected footprint; the survey HUD reports actual lift.

`--lift-witness` is a native Tailings Lock same-input comparison: take a short out-and-back traverse at raised versus ordinary height after a settling interval. It checks actual cargo movement, fracture, reset, and bad-particle counts, then separately attempts the normal clean-side deposit after the lifted traverse. Report `followup_deposited` independently of the lift comparison; it remains subject to the original strict whole-stock/dwell gate. Saves `lift-crossing.bmp`, `lift-ground-control.bmp`, `lift-deposit.bmp`, and receipt. This is a scripted physical utility witness, not manual play or a proof of rescuing every possible jam.

## Windows native baseline

- Visual Studio 2022 C++/Windows SDK, CMake 3.29+, Ninja, Vulkan SDK with glslc, and suitable current GPU driver.
- NVIDIA: CUDA Toolkit 13.2 from the upstream guide. Build from an x64 Developer PowerShell. The stock local default is SM 89; do not assume that runs on the GTX 1650 Super (SM 75). Use an explicit architecture in a fresh build directory, or use the upstream release script which sets its own architecture list.
- AMD: Windows HIP SDK/ROCm 7+ per the upstream instructions; set HIP_PATH and use the separate AMD build directory.
- Four dependencies are pinned Git submodules with absolute upstream URLs. From a fresh clone, run `git submodule update --init --recursive`. Retain the pinned versions unless a documented build fix requires changing one.

Example NVIDIA local configure for Turing (use the appropriate CUDA compiler path if CMake does not locate it):

```powershell
git submodule update --init --recursive
cmake -S . -B build-gritbreak-sm75 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_ARCHITECTURES=75
cmake --build build-gritbreak-sm75
ctest --test-dir build-gritbreak-sm75 --output-on-failure -R "fracture|colliders|viewer-timeline"
.\build-gritbreak-sm75\bin\sand-sim.exe --gritbreak 1 --low-memory 1
```

These native commands are proposed verification steps, not certification that this repo's setup has been compiled on that GPU. Keep GPU test scope targeted; viewer tests may require Vulkan and some tests actually execute GPU kernels. A compile alone is not proof of a playable room.

## Sluice Vault qualification

First run `bash scripts/check-gritbreak-host.sh` (Linux with a C++20 compiler). It compiles the same controller and authored scene that the viewer uses, checks real seed topology and source tags, and exercises receiver logic using synthetic GPU readback samples. It does not execute the GPU kernels or prove a winnable room.

On native Windows, confirm that the game opens separately from the editor and that its HUD and minimap track the actual ram and cargo. Ram through the amber mortar; fragments should fall where the actual solver carries them. Push the gold cargo fully into the teal bay. Back the ram out and let the cargo settle; only then should the receiver register success. In a second run, block the cargo or push it out of bounds; it should not score. Retry and verify the original geometry, timer, and cargo are restored. Launch without the option and confirm the editor still opens.

Record the hardware, driver, resolution, memory mode, involved simulated grains (do not substitute render-only particles), frame time and simulation time at rest and during fracture/cargo recovery. Capture the winning attempt and any failed line before tuning. See the [milestone journal](GRITBREAK-JOURNAL.md).

## Reading the receiver feedback

The yellow bar measures actual wholly seated cargo; the green bar measures uninterrupted eligibility dwell. NEXT names the first unmet physical interlock (lip fracture, whole-stock seating, actual fabric support, tailings contamination, ram withdrawal, cargo slow state, then securing). If cargo is fully seated but the HUD still says WAIT FOR SETTLE, the native all-particle speed threshold has not been met. Ram clearance is horizontal; raising alone does not bypass it. The short floor marker follows current horizontal ram velocity, not a promised safe path. The active vault tab matches 1/2/3. Keep the bay clear and allow settling rather than hitting the cargo again. Catchhouse has an observed intermittent strict settling problem even after full native seating; see the 08:08 journal. No all-vault win guarantee.

## Catchhouse settling diagnostic

From a scratch output directory, run the standalone build with `--catch-settle-diagnostic`. It runs one native loaded catch, without a window or rendering, with the existing receiver scoring unchanged. It writes `catch-settle.csv` and `catch-settle-summary.txt`. Gate numbers: 0 open lip, 1 seat cargo, 2 fabric contact, 3 contamination, 4 withdraw, 5 settle, 6 dwell. CSV rows are actual 10 Hz observations, not every simulation tick. The local net velocity measures net samples within .20 m horizontally of the current cargo centroid; it is not a measured force. The ordinary t900 point is retained if reached; the trial then continues to its real terminal result or deadline. Do not report this as a no-net control, a manual playtest, or deterministic qualification. See the journal for the successful native sample and earlier intermittent hold.

## Arcade Yard (draft)

In the standalone game press **4** for the paused Arcade Yard. Enter starts/pauses, WASD or arrows drive, Shift boosts, Space brakes, E/Q raise/lower the ram, Tab surveys, R restores the selected mode and F resets to the alternating timed/free-smash mode. Legacy and default editor launch remain as before. The contract lasts 90 simulated seconds: at least 24% (42,178) of 175,739 tagged native target bonds, at least two damaged walls, and at least 100 original target grains displaced by more than 8 cm. A single straight low pass may be insufficient. Native 10 Hz scoring reads the actual broken-link bitmap and original 1-based particle identities; duplicates, unknown tags, invalid observations and healed links are rejected. All 7,500 original loose grains are counted but don't grant fracture score. HUD moving count means sampled velocities above .15 m/s, not internal solver active-set size. No fake render fragments.

Run `gritbreak-play.exe --arcade-witness` in a clean output directory. This matched native scripted witness uses ordinary game input, no injected fracture or pose, and saves start/impact/aftermath/contract GDI BMPs and `arcade-witness.txt`. Verify idle, normal and boost trials at t300, no false credit, retained loose stock and reset, then a separate contract with reverse, lift and offset sweeps. See the journal for actual native evidence and limitations. Native witness is not human play. Host synthetic score tests include expiry and free-smash behavior; they are not GPU evidence.

## Arcade rig roster

While in Arcade Yard, 5 selects Heavy Ram, 6 Broad Roller, 7 High Striker. Each different rig selection restores the paused authored yard with zero score, preserving free-smash/contract mode; R preserves rig selection, F resets with opposite mode, 1–3 Legacy are always the original ram, and reselecting 4 defaults to it. These are honest kinematic sphere proxies, not tracked articulated chassis, genuine wheel dynamics or reciprocal forces. The displayed sphere uses the same radius as the continuously swept native ball, with distinct color and live rig label. Radius/speed cap/lift travel are Ram .155m/2.6m/s/.34m, Roller .255m/1.35m/s/.12m, Striker .105m/2.1m/s/.72m; native solver safety limit may reduce the speed cap. The broad roller trades speed and lift travel for width; the striker trades brute force and sweeping stock for focused elevated contact. E/Q work on all rigs; no unsafe runtime collider resizing or hidden impulses.

`gritbreak-play.exe --roster-witness` runs two matched ordinary-input pairs (ground ram/roller and raised ram/striker) against the same unchanged arena, reports actual native target fracture, original displaced target/upper/stock grains (>8cm from seed), sampled peak moving grains, retained stock and bad-particle counts. It tests reset and selection, writes a receipt and four offscreen GDI frames. See journal for result; no claim of human play or guaranteed superiority on every seed.

## Experimental second arena: Transfer Works

Press 8 for the new isolated paused free-smash arena; 4 restores original Arcade Yard, 1–3 Legacy. The three native rigs remain available (5–7) with each room's original seed. High Striker (7), raise fully before engaging carrier, then boost; lower trays are separated vertically from the raised collider. Broad Roller (6) directly strikes the lower receiver while leaving elevated carrier intact. The standard destruction contract can be selected with F, but has not been qualified in this new arena; use free-smash. `--transfer-witness` performs a targeted native held/low/raised comparison, captures actual fracture, stock crossing below .45m, peak sampled motion and observed first upper/lower fracture times. Exit 0 refers to the first-release acceptance only; the receipt explicitly prints `secondary_fracture_qualified` independently. Do not describe this as a completed chained structural collapse if secondary qualification is zero.


### Tripworks — independently selectable chained contact (9)

Select 9, then 7 for the narrow raised striker. Enter starts; raise to about 53 cm (roughly 0.63 s; use the actual lift HUD), release E, then drive across the carrier. Lower strikes need not release the upper load. This variant replaces only the distal lower tray with three opposed-support notched tiles; the original 8 is unchanged. It starts in free-smash, and 4 / 1–3 still restore earlier arenas. F's timed contract is not yet qualified for this arena.

`--tripworks-witness` is a separate offscreen native comparison: untouched/low roller/carrier-only high strike/identical high strike with carrier pins held. Four actual GDI images and `tripworks-witness.txt` are written to an isolated working directory. It reports physical per-target bonds, sampled near-surface distance and downward motion, sampled striker clearance, and timing of >100 broken bonds in distinct target groups. Exit 0 requires the indirect outcome and clean negative controls; failing intermittent outcomes remain failures, not waived. The near-surface check is position-based, not a direct native solver impulse receipt. Source, no public binary, and prior editor and Legacy contracts remain intact.


### Twin Bins (0) — larger independent dual-load arena

Press 0, 7, Enter, and E until lift reads about 53 cm; release E. Boost towards the bins using the normal controls. Brake early to leave the second bin intact, or continue through both. Key 0 starts in free-smash and resets its own 51,906-particle authored scene; 1–4 and 8/9 preserve the earlier choices. F remains an unqualified optional timed contract here. `--twinbins-witness` writes four GDI frames and `twinbins-witness.txt` in the current isolated directory. It records true per-group native fracture, peak sampled original A/B stock below .48m (by original x), moving count, retained finite stock, invalid particles and total elapsed loop cost. It compares untouched, early brake, continued charge and the same continued charge with only the second carrier pinned. Exit 0 means selective dual-load acceptance, not manual play or a guaranteed second-load-driven fracture of the lower tiles.


### Silo Spill (B) — breach a vertical retainer

Press **B**, **6** (Broad Roller), **Enter**. Raise briefly with E (about 8 cm lift), use Shift+A to roll left from the open apron toward the retainer, then reverse/withdraw. The raised silo holds 22,000 finite native loose grains behind a red brittle gate. Its physically breached wall lets actual grains spill into the lower, marked apron; the HUD's APRON STOCK is a count of current original loose-stock identities at x > -0.10 m and y < 0.21 m, not a scripted score or an animation. Two independent breakable tile slabs remain as targets. B starts free-smash; F's timed contract is not yet qualified for Silo Spill, and the roller is kinematic, not a reciprocally force-coupled machine.

Run `gritbreak-play.exe --silo-witness` from a disposable working directory for the actual three-arm GPU/GDI comparison: idle, struck/shattered gate, identical input with only the gate pinned. The witness saves three offscreen frames and `silo-witness.txt`; exit 0 requires genuine gate fracture preceding bulk spill, at least 150 loose grains in the apron, quiet idle and a much smaller held-gate spill, all 22,000 identities retained, zero bad particles, consistent HUD measurement and reset. There is no claim that the stock caused the tile damage (the roller itself can touch them). Use 1–4/8/9/0 to retain all earlier arenas.

### Scrap Bank (N) — plough or bypass the actual moving stock

Press N, 5, Enter. Use boosted direct travel through the central bank or steer up/down around either fixed flank, then drive along the open edge. Brake/withdraw and try another line, and Tab for a clear top view. N starts free-smash; F's timed contract remains unqualified here. The new STOCK LOAD indicator is directional and local: the latest actual native loose-grain snapshot is sampled over a finite forward patch at the current sphere height. It increases horizontal drag only in Scrap Bank, with a lower coefficient for Broad Roller. Moving away or raising above the bank avoids irrelevant grains. No stock is deleted, score granted, or collision force invented. Legacy spheres remain unmodified by the load feature.

Run `gritbreak-play.exe --bank-witness` from an isolated directory for three native arms, same exact initial scene: direct full Heavy Ram drive, identical drive with only sampled feedback disabled, and lower shoulder bypass. Exit 0 requires materially different progress, valid actual stock fingerprints/count, true sampled post-settlement grain displacement on the direct approach relative to the bypass, and reset. This is a scripted native GDI witness, not a foreground player or real-world kinetic model.


### Cantilever Hall (M) — tip a linked tower onto two native trays

Press **M**, **5** (Heavy Ram), **Enter**. Approach the low gold stem with boosted D/right, brake well before the green trays and withdraw left. The upper overhang is part of the same real tower lattice, while the two independently shouldered trays share no links with it. Its fall can damage both without striking them directly. The HUD reports the three true target bond counts. M starts free-smash; F is optional and not yet qualified for this arena.

Run `gritbreak-play.exe --cantilever-witness` from an isolated directory for the three-arm native comparison, idle, stem strike and same input with only tower pinned. Exit 0 requires substantial native tower fall and sequential tray fracture with >100 broken bonds each; idle and pinned controls remain quiet, sample-based ram-tray clearance stays positive, all 5,000 finite stock identities retain, zero bad particles and reset. Actual GDI screenshots are saved locally; this is a native scripted witness, not a human playthrough or contact-impulse export.


### Press Hall native validation (P)

Run the ordinary standalone compact native evaluator; P selects Press Hall, initially paused and free-smash. Use Enter, Q to lower and E to raise; release either to hold. F resets into the existing timed destruction contract. The broad head's actual native grip replaces the mouse-ball collider only in this arena; ordinary roster selection remains available on returning to driving arenas. R restores the pressed specimens and grip top position. Head particles are not eligible score targets. 

Focused native witness: `gritbreak-play.exe --press-witness`. Four arms on the exact same authored scene: idle contract, full-stroke contract, short-stroke contract that never touches beams, and full-stroke/retract free-smash. Exit 0 and `valid 1` require intact controls, real independent beam breakage and exact native grip travel, finite original stock, native bad count zero, unchanged ordinary score threshold, contract win, free-smash return to top and reset. Actual GDI offscreen images are produced; this is not simulated input performance or a foreground playtest.


## Custom native arenas (draft)
Copy `examples/gritbreak/relay-yard.arena` and edit the copy in any text editor, then launch `gritbreak-play.exe --arena "path to your file.arena"`. The quoted path may be absolute. The layout opens paused in free-smash. Enter starts, R restores the exact loaded seed, 5/6/7 select machines, F toggles the ordinary experimental contract and C returns to the loaded arena from an older room. Reopen the program after changing the file; R intentionally restores the original loaded copy rather than silently re-reading it mid-play. The original editor and all built-in arenas remain available.

The v1 text grammar (space-separated integer fields; comments begin with #, all lines end with newline):
- `GRITARENA 1`, followed by one `seed` record (0–4294967295).
- `solid target material support seam x y z nx ny nz`: target 0–2 chooses one scored independent group, or -1 for fixed hardware. Material 1 brittle masonry, 2 stronger concrete, 3 fixed pinned rail (target -1 only). Support 0 unsupported, 1 pinned bottom row, 2 all pinned (fixed hardware only), 3 two pinned side shoulders at each Z edge. Seam is 20–100 percent of native material break threshold across lattice subdivisions; x/y/z are centre in centimetres; nx/ny/nz are counts of 2 cm lattice particles, not centimetres.
- `stock count minX baseY minZ maxX maxZ`: exact finite loose grain count over the stated centimetre footprint.
- `end` closes the file. Comments or blank lines can follow.

At most 64 objects and 60,000 simulated grains; no initial overlapping bounding volumes, no obstruction within the widest rig's starting clearance, no geometry outside the established bay, no unknown version or record, and at least two scored groups. A supported geometry can still fail physically, so authored stability, contract attainability and human-play quality need native testing. The core constructs real native position/phase/source/link vectors with original scoring identity, not display sprites. This first authoring tranche is file-based, not a new interactive level editor. Host contracts check canonical descriptor write/read, exact deterministic original particles and links, stock and eligible target identity, edit response and rejection cases. Relay Yard has passed native CUDA for the unchanged stock, targets and normal score threshold; new edited layouts and foreground play remain unqualified.

From an isolated working directory, run `gritbreak-play.exe --arena-witness "path to relay-yard.arena"` for the focused stock Relay Yard acceptance diagnostic. It opens the actual parsed native layout, compares identical initial idle and boosted driving starts, switches into the ordinary destruction contract, then checks reset, roster and older arena return. It records true native bond/target identities, displacement, stock, bad-particle count, elapsed loop time (not FPS), and GDI frames. Exit 0 and `qualified 1` require meaningful scored physical changes above the matched quiet control, contract clearance at the unchanged threshold and no lost stock. This is designed for the supplied Relay Yard, not a guarantee that every user-authored layout can clear with the same input.

### Arena Workshop (Stage F playable authoring)
Press **T** in the native Windows evaluator to pause and open a staged Arena Workshop. The initial layout is Relay Yard (or the currently loaded custom arena). Up/Down selects the world seed or an object; Left/Right selects its field; +/− adjusts the selected field (Shift multiplies by five; stock count increments by 100). I inserts a solid, O inserts finite loose stock, Delete removes an object. A/D moves the selected whole object along X; W/X along Z; Q/E along Y. Each press shifts the complete descriptor 1 cm (Shift 5 cm). F creates one copy of the selected solid or finite stock parcel, preserving every authored property except its horizontal placement; candidates are ordered by shortest Euclidean horizontal offset on a bounded 5 cm grid. No legal placement, budget overflow, or blocked move leaves the last valid descriptor, selection and history untouched. The duplicate becomes selected. Existing S save and L reopen are unchanged; these commands do not affect active simulation or the ordinary driving keys outside Workshop. The plan and height views show actual native starting grains and selected bounds; invalid edits retain the last valid preview. Z undoes and Y redoes the most recent valid staged edit (including insert, removal and reopen), with a 32-edit descriptor history and restored selection. Invalid or unchanged edits preserve redo; a divergent valid edit starts a new branch. History is local to this Workshop session, never the running world or another saved file. S saves to a new numbered .arena file in the evaluator working directory without replacing existing files. PgUp/PgDn select existing numbered workshop copies in the evaluator working directory, including earlier sessions (newest numbered copy selected initially); L loads the selected copy into the staged preview without applying it. Invalid, missing and noncanonical copies never overwrite valid staged edits. S still always creates a new copy. Enter applies the current staged draft as the custom arena paused at tick zero; Esc or T discards without changing the prior run. Start any saved arena on a later launch via the existing --arena option. Existing roster keys and R reset remain unchanged outside Workshop. The --workshop-witness offscreen Windows diagnostic uses ordinary Workshop commands and emits receipts and preview/application BMPs. Native runtime qualification is separate from CPU authoring tests.

### Optional arcade chain bonus

The bottom HUD shows live chain length, best chain length and run-local bonus. Break at least 10% (rounded up) of eligible bonds in a target group to qualify it once. Qualifying a different target within 3 simulated seconds extends the chain (+50 for the second, +100 for the third). Simultaneous qualifications form a burst; the score does not claim a cascade order. The normal win target (24% eligible bonds, damage to at least two groups and 100 displaced target grains) is unchanged. Free-smash shows practice chains without earning contract bonus; F and R reset the chain. Not a persistent ranking. The CPU host contract tests score semantics; the amended `--arena-witness` exposes actual native readback separately when run on Windows/CUDA.

#### Orthographic picking and quarter-turn

Click the projected authored bounds in either native-particle preview. The selection highlight and inspector use the same bounds/projection as the hit test; overlapping candidates cycle in descriptor order. Clicking blank space leaves the selected object unchanged, and clicking an inspector row selects only the field. Keyboard selection remains unchanged. R in the workshop performs an atomic footprint-axis swap around the existing centre; the integer-centimetre stock format rejects a half-centimetre result rather than drifting the centre. Invalid overlap, reserved start, envelope or grain budget rejected by the same native validator. No valid change means no new history. A successful edit rebuilds the native scene, resets redo, and supports ordinary save/apply/history. Support and seam settings stay in their authored local axes; this is not a rigid-body transform of live debris, nor an arbitrary-angle CAD tool.

Targeted native witness: `gritbreak-play.exe --workshop-pick-witness` in an isolated empty working directory, same executable as play. It exercises the production layout-to-selection method (1120x760 and 800x540), actual overlap cycle, field selection, refusal and valid turn, exact undo/redo descriptor restoration, apply to the ordinary paused custom arena and six CUDA steps followed by reset. It records `workshop-pick-witness.txt` and an offscreen native GDI `workshop-pick-turn.bmp`. Not a Windows foreground human interaction claim.

### Pointer drag in Arena Workshop

Drag selected authored bounds in either projection. The cyan outline is a provisional extent, not a passing validator or physical movement. Release inside the same panel commits an ordinary validated starting-descriptor translation, at 1 cm resolution, with one history entry. Esc cancels the drag (press it again to discard the Workshop); focus loss, resize, release in another pane and loss of capture cancel. An ordinary click still cycles overlap and makes no history entry. Run --workshop-drag-witness for the production layout helper and native CUDA apply witness; no physical mouse/foreground claim.

### Persistent Workshop copy shelf

The Workshop discovers ordinary `workshop-1.arena` through `workshop-999.arena` files in its working directory. PgUp/PgDn select an older/newer numbered copy; L stages the selected copy; S saves a new numbered copy without overwriting any older one. The selected filename appears above the inspector. A malformed file fails transactionally and does not destroy undo/redo or affect the current run. Enter still explicitly applies the validated native scene.

### Optional two-stage demolition tour

Press G to start Press Hall -> Arcade Yard; Enter begins each room, normal controls drive the real machine. H banks only the native timed-contract clear, advances once, and stages a fresh paused next room. R retries the current stage retaining any banked prior stage; after completion R/G starts over. F exits to ordinary free-smash; selecting another room exits; discarded Workshop edits do not affect the tour. Progress is intentionally session-local. Run `gritbreak-play.exe --tour-witness` in an isolated directory for targeted native progression, short-stroke refusal, exact per-stage native clear, retry, duplicate refusal and Legacy return evidence.


### Silo salvage job (K)
K stages the original 46,336-grain Silo Spill scene with the Broad Roller and starts paused. Enter to run; hold E for roughly 8 cm lift, Shift+A to breach the gate, then Shift+D to retreat, Space to brake. The blue apron exit begins at x=.55 m. Within 12 simulated seconds, the observed native gate must have lost at least 10% of its tagged bonds, at least 100 original loose grains must be currently held under the existing half-second recovery observer (a prior badge alone cannot count), and the rig must be inside the exit moving at no more than .08 m/s. All 22,000 finite stock identities must remain and invalid native observations fail. This is a separate job; no destruction-score thresholds, chain bonuses, solver or other arenas are changed. R restarts; K restages; F returns to ordinary timed demolition; direct arena selection exits the job. G retains the distinct two-stage tour. Roster is fixed to Broad Roller in this job.

Run the hidden native executable with --salvage-witness from an isolated directory, which drives the usual controls on the production scene and compares retreat, no retreat, and pinned gate. It verifies actual fracture and retained native stock, expires both negative controls, confirms reset and ordinary arena exit, and writes three GDI captures plus salvage-witness.txt. See the journal for measured results; scripted engine inputs are not foreground human play.


## Isolation Works — selective demolition

Key I selects a new paused native arena, not a replacement for an older room. Its authored seed has 13,644 actual particles, including 3,400 finite loose stock grains, and 78,173 native links. Two separately tagged brittle flank walls, a breakable concrete service core and two pinned side rails use the existing arena builder. Green marks the core. Destroy at least 10% of the eligible bonds **in each** of the two flanks and displace at least 50 original movable grains in each by more than 8 cm before 45 simulated seconds. The protected core must remain below both the rounded-up 5% eligible fracture limit and the rounded-up 10% movable-grain displacement limit. A collateral breach wins precedence over simultaneous flank completion. The core cannot grant the chain bonus; free practice remains unranked and can destroy everything. The existing native link/identity observation stream supplies the measurements; there are no scripted fractures.

Host qualification: the full repository CPU contract passed at this increment. It exercises exact seed positions, actual topology/eligible denominators, idle, both-flanks success, excessive damage to one flank, no displacement in the second, simultaneous collateral, intact displacement-only collateral, just-below-limit boundaries, expiry, free practice, invalid identities and reset. These are synthetic readback samples, not evidence of CUDA settling behavior, interactive usability or successful native demolition. Windows/GDI compilation, idle stability of the core and ordinary-input play qualification remain necessary before merge: use both flanks as the positive and impact the core as the negative, confirm F/R and avoid re-routing existing rooms unless affected.


## Authored timed contracts (experimental version 2)

The Arena Workshop first row contains Seed / contract settings: Left/Right or click to select fields; plus/minus changes values, Shift increases the step, and the displaced-grain field changes in tens. Set Custom contract (0/1) to 1 and choose the fracture percentage (1–100%), distinct damaged target groups (2–3), required original nonpinned target grains moved more than 8 cm (1–60,000, bounded by the scene's actual movable stock), and time limit (5–300 simulated seconds). Group count must exist in authored breakable solids; missing groups and unreachable moved counts are refused, including on later geometry edits. Settings are part of the same staged undo/redo and copy-shelf transaction; they cannot silently alter particle positions, source identities, materials, links or stock.

A modified rule tuple writes a `GRITARENA 2` file with one required line after the seed, for example:

```text
GRITARENA 2
seed 73
contract 1 5 3 250 20
# existing solid/stock descriptors...
end
```

That tuple starts a timed contract requiring 5% of eligible native target links, at least one broken eligible bond in each of three distinct target groups, 250 distinct original nonpinned target grains actually moved, before 20 simulated seconds. All predicates are simultaneous at one native observation; a late observation cannot claim a win. It is not a simulation or score hack. The same valid staged layout remains available in free-smash after F; free-smash cannot earn a ranked clear, and retry retains the authored rules. Enabling a profile is explicit: v1 and default settings preserve ordinary free-smash starts and legacy standard 24%/two-group/100-grain/90-second scoring. An unmodified v1 file round-trips canonically as v1. Authored rule limits and supported native structure do not promise every arbitrary configuration is winnable. Native Windows GUI/solver play qualification remains outstanding; host tests are synthetic snapshots against real seed data, not native fracture execution.

### Selective authored contracts (version 3)

The seventh field on the first Workshop row is Protect (0=off,1-3). It designates one existing breakable source group, not a particular solid if multiple solids share that group. The corresponding v3 line is `contract enabled percent groups displaced seconds protectedGroup`, e.g. `contract 1 1 2 50 20 3` in `examples/gritbreak/selective-relay-yard.arena`. Restoring protection to zero saves a canonical v1 or v2 file depending on the remaining options. Disabled contracts can retain the setting while remaining ordinary free-smash; enable only after their required groups/stock fit.

In the timed selective mode, the selected group remains physically destructible. Its particles are green in the ordinary Workshop and play views, with exact broken-bond and moved-grain loss limits in the HUD. Fracturing ceil(5% of its eligible bonds) or moving ceil(10% of its original nonpinned grains) more than 8 cm fails, including at an otherwise-clearing observation. Only unprotected groups count toward the aggregate fracture denominator, damaged-group count, moved-grain total and chain bonuses. Both collision and authored geometry stay identical. As with the existing Isolation Works, the displacement condition uses currently observed original particles, not a claim about unobserved transient motion. Free practice records no timed completion or bonus; F/R restore the authored scene. A protected group must actually exist, and two distinct unprotected groups and sufficient unprotected movable grain count must remain. A version 2 recipe cannot silently accept the new sixth rule value. The sample config is a proposed playable challenge, not qualified native CUDA attainability.

Host qualification covers the real Relay Yard source lattice, unchanged seed and stock, explicit version-3 roundtrip, impossible settings refusal, undo/redo, exact collateral boundaries, simultaneous loss prioritization and exclusion of protected damage/movement from positive goals. Actual Windows GDI compilation, rendering and CUDA play qualification remain open. Use the normal evaluator to try the new sample; do not infer physical attainability from the synthetic host observations.


### Workshop target-group arrangement

Select any breakable target solid, then **G** toggles target group move. The existing W/X (depth), A/D (side), Q/E (height), Shift-step and pointer drag move the entire group atomically. Cyan outlines show all matching target sections; the primary selection remains gold. With group scope active, **R** turns all matching sections +90° in plan about the selected member's centre; **Shift+R** turns −90°. The selected centre remains fixed, other member centres orbit it, and every section swaps its X/Z cell dimensions without changing its height, material, target tag or seam percentage. Cyan bounds follow the rebuilt native lattice. The existing authoring validator rejects the complete turn if any section collides or leaves the legal bounds. Directional Z-shoulder support (support 3) is refused for grouped turns because the current recipe cannot express that axis after rotation. Axis-defined seam patterns are regenerated by the ordinary native lattice builder, not individually rotated bonds. Turn off G to retain the existing single-object R footprint action. Stock, fixed rails, field edits, insert, clone and remove remain single-object operations. Selecting a non-target exits group scope. Z/Y undo/redo restores the whole transaction; Enter applies the ordinary paused native scene. An invalid member rejects the whole edit, nothing is partially moved. This is an authoring transform, not an active physics force, a grouped solver body, or a new recipe version.

Try the supplied `examples/gritbreak/switchyard.arena` via the ordinary `--arena` path. It has two offset sections in target group 1, a separate target bank, a protected service core, and 4,200 finite stock grains. In Workshop select the first section, G then R four times: each orientation has a valid native starting geometry and the fourth returns the exact original seed. Shift+R reverses one turn. This recipe has passed CPU geometry/retention and round-trip checks, but no physical clearance / winnability or Windows UI claim is made yet.

Focused Windows witness: `gritbreak-play.exe --workshop-group-witness`, from an isolated writable working directory. It exercises the actual Workshop key/pointer path, renders a ghosted group preview, then applies and checks stock and original particle identities during six native CUDA steps and reset. No foreground window is required.
