# GRITBREAK

**Unleash arcade-scale demolition with a roster of industrial machines and handcrafted destructible arenas.**

**Development direction (30 Dec 2026):** [Arcade mega-destruction epic and roadmap](docs/GRITBREAK-EPIC.md) · [Tracking issue #2](https://github.com/techrote/GRITBREAK/issues/2). Huge native structural cascades, moving piles, distinct machine handling and repeatable arenas are the next milestones. The working three-vault foundation remains selectable as Legacy. Draft Arcade Yard now has actual native fracture and a destruction contract; three selectable native swept-contact rigs are now available; additional arenas and other machine types remain design goals.

GRITBREAK is a Windows physics puzzle project built on [Granularity](https://github.com/msa206/Granularity). The Sluice Vault milestone includes a compact standalone native CUDA Windows game and an opt-in game mode in the original Vulkan viewer; hands-on qualification of both entry points remains open. Existing downloads in the [Granularity guide](GRANULARITY.md) are for the simulator, not GRITBREAK.

For the standalone game, build and run `gritbreak-play.exe` (see [Build and validation](docs/GRITBREAK-BUILD.md)). **Normal launch starts First Shift**, the existing two-job timed tour: learn Q/E on Press Hall, bank the actual clear with H, then clear the Arcade Yard. The three live gates show required fracture, targets hit and moved debris; bank both jobs to see your total time. R retries the current job without losing accepted work, G restarts the shift, and ordinary arena keys or F leave it for independent play.  Press **Enter** to start/pause; **WASD / arrows** steer at precision throttle, **Shift** enables full impact boost, **Space** brakes, **E / Q** raise/lower the ram, **Tab** switches between oblique and overhead survey views, **R** restores the paused authored vault, and **1 / 2 / 3** select Sluice Vault / Catchhouse / Tailings Lock; **4** selects Arcade Yard and **F** switches between a fresh timed destruction contract and free-smash; **5/6/7** select Heavy Ram, Broad Roller or High Striker (each selection starts a fresh paused run). **8/9/0/B/N** select Transfer Works, Tripworks, Twin Bins, Silo Spill and Scrap Bank respectively. Silo Spill breaches a real vertical retaining wall and counts actual stock reaching the lower apron. The window pauses when it loses focus. The game draws actual CUDA particle positions, not canned fracture effects.

Alternatively, start the source-built original viewer with `sand-sim.exe --gritbreak 1 --low-memory 1`. Use **WASD / arrows** to drive the ram, **Space** to brake, and **R** to retry. Fracture the vault partition, push the gold cargo into the teal receiver, then back off and let it settle. This first room uses shunting, not magnetic towing. Launch without `--gritbreak` for the unchanged editor entry point.

## The game

**Arcade Yard (draft):** Break 42,178 of 175,739 eligible structure bonds (24%), damage at least two independent walls and displace at least 100 original target grains in 90 simulated seconds. A straight low pass leaves upper courses standing; reverse, raise the ram, steer and hit again. Free-smash has no timed objective, counts real fracture and can be resumed after a reset. The yard starts with 32,698 true simulated grains, including 7,500 finite loose grains. A sampled native offscreen trial reached 44,090 broken target bonds and cleared at t744. Human play remains open; three actual different native contact profiles are now selectable. Heavy Ram is the destructive all-rounder; Broad Roller is a slower wider contact that pushes more stock, and High Striker gives a tight elevated strike for localized damage.

In a compact vault, survey the walls, braces, deposit bay and debris traps. Build up speed, make an impact, then steer through what is actually left. A clean low strike drops a gate into a catch net; an eager high strike knocks debris into the only good exit. Reposition the ram with its hydraulic lift, lower on the useful side of the stock, and shunt intact cargo to the receiver. Magnetic towing remains a future experiment. Use the same sphere to smash and recover: this is a driving-and-salvage puzzle, not a fixed launcher or a particle-demo playlist.

- **First playable: Sluice Vault.** One controllable sphere, one strain-breaking partition, one recoverable cargo unit, and a real deposit objective with immediate retry. The standing and demolished versions must both contain understandable physical obstacles.
- **Second room: Catchhouse.** Shunt a linked cargo ball off a high service shelf, breaking its brittle lip, onto real suspended fabric. The open-bottom crib restrains overshoot; the cargo must rest physically on the cloth, not on a floor trigger. Gentler precision throttle rewards controlled recovery. The original Sluice remains selectable.
- **Third room: Tailings Lock.** Take the marked clean guide, break the lip and seat the gold without contaminating the receiver. Native cohesive mud can be driven into the bay by an ill-chosen shunt; its grains really retain and move differently from dry stock. The game does not simulate drag forces on the kinematic sphere.
- **Hydraulic lift (all three standalone rooms).** Raise the physical ram by up to 34 cm to cross low obstacles without shunting them; lower it for normal impact and salvage. The native collider is continuously swept, not teleported.

Game style: dark, work-worn mining infrastructure, hammered metal and visible load-bearing ribs, hard work lights, distinct gold salvage. Keep the target, moving ball and routes readable through the fragments. No multiplayer or release claim at this stage.

[Project plan](docs/GRITBREAK-PLAN.md) · [Build and validation](docs/GRITBREAK-BUILD.md) · [Milestone journal](docs/GRITBREAK-JOURNAL.md) · [Upstream Granularity guide](GRANULARITY.md)

## Foundation and licensing

Seeded from [techrote/Granularity-Hyper](https://github.com/techrote/Granularity-Hyper/tree/cbdf62260417525539e553c23d2a40378c68aca9), preserving source history and the Granularity VFX viewer, worker and Blender tooling. [GPL-3.0-only](LICENSE), [limited linking permission](LICENSING.md), [third-party notices](THIRD_PARTY.txt), and [CC0 examples](examples/CC0-1.0.txt) remain intact.

## Transfer Works (experimental, key 8)

New separately selectable industrial bay starts in free-smash. A real supported upper carrier holds 6,500 elevated loose grains above two separate brittle receiver trays, plus 1,000 ground stock. Choose High Striker (7), raise with E before approaching and strike with boost; native release breaches the carrier and sends stock downward. Broad Roller (6) can directly damage lower trays without releasing the upper load. Native held control remains intact. **First release proven; indirect secondary receiver fracture remains unqualified.** The normal optional contract is available via F but has not been qualified here. Original Yard 4 and Legacy 1–3 remain selectable.

## Tripworks (key 9)

A second, independently resettable transfer experiment leaves the original 8 untouched. It places three actual supported, shouldered brittle tiles in the sampled falling-fragment footprint. Select 7 (High Striker), begin play, use E to lift approximately 53 cm (the height HUD reads actual lift), release E and boost through the carrier rather than the loose stock. Watch the separate carrier, tray and trip-tile bond counts. Native proof observed the carrier fracture first, descending original carrier fragments at the distal receiver, then 338 distal tile bond fractures. Idle, direct low strike and held-carrier high strike showed no distal fracture. This is an offscreen physical comparison, not a guaranteed human-play route or completed timed contract; see the journal for rejected variants and nondeterminism.


## Twin Bins (key 0)

A larger dual-load arena: two independently supported elevated bins with 6,500 finite loose grains each, and six lower brittle tiles. Choose 7, lift about 53 cm in place, and boost across the first carrier. Brake early for a selective first release, or continue through the second bin. The separate A/B fracture tallies report actual native bonds. In the matched DevRig witness the early-stop input fractured only Bin A; full travel fractured A and B, and original stock from B fell into the lower hall. An identical full-travel control with Bin B physically pinned retained that load. The arena defaults to free-smash, not a qualified timed contract or human-play route; see the journal.

## Scrap Bank (key N)

A separate free-smash traversal arena with 8,000 finite loose grains in a central channel and three downstream targets. Select Heavy Ram (5), Enter and drive through the bank or steer around the fixed flanks. The HUD reports actual direction-sensitive stock load based on the latest native particle snapshot. In the matched offscreen native comparison, the direct drive under load remained near the middle while the side approach reached the far end; turning off this arena-specific load response let the direct line pass through and break the first target. The machine is still a kinematic sphere; this is a bounded occupancy-based resistance approximation, not two-way rigid-body force simulation. No legacy scoring or material laws changed.


## Cantilever Hall (key M)

A tall linked cantilever supports its own overhanging mass above two brittle trays. Use Heavy Ram (5) to strike the low stem, brake, then retreat and watch the native tower topple onto both receivers. Matched GPU runs showed meaningful fall and sequential fracture (tower, upper tray, lower tray), with the ram never near either tray in sampled frames and no fractures when the tower was pinned. This is independent of the previous stock-channel arena; every room remains selectable and resets separately. See the journal for actual counts and qualification limits.


## Press Hall (key P)

Operate a separate wide hydraulic platen rather than another rolling sphere. Q lowers and E raises the entire native 2,448-grain gripped head; release to hold its current height. Two independent supported brittle beams below are genuinely crushed by the moving head's contact. Enter toggles pause, Tab surveys, R restores a clean authored setup, F toggles the existing timed destruction contract/free-smash. Press Hall starts as free-smash; select a numbered or lettered arena to return to its normal driving roster. Press hardware is excluded from points. The normal contract cleared in 90 native ticks with 8,142 actual target bond fractures and 3,072 displaced target grains; matched idle and short-stroke controls had zero damage. In free-smash the head can retract and leave the physically broken beams. This is a kinematic industrial grip actuating native contact, not a force-feedback hydraulic simulation or foreground-human playtest. See the journal.


### Editable arcade layouts (draft)
Copy and edit [Relay Yard](examples/gritbreak/relay-yard.arena), then launch the standalone evaluator with `--arena "path.arena"`. See [the versioned format and controls](docs/GRITBREAK-BUILD.md#custom-native-arenas-draft). Relay Yard has now passed the real CUDA idle/drive/timed-contract witness three times. Other edited layouts still need individual native validation. Press T for the transactional in-game Arena Workshop, with actual native starting-particle previews and Z/Y undo/redo of staged edits. Enter applies the validated geometry as a paused custom arena; Esc discards without changing the prior run. Undo/redo is session-local and bounded to 32 descriptors. In Workshop, A/D and W/X move the whole selected object sideways/in depth; Q/E lowers/raises it by 1 cm (Shift 5 cm). F clones the complete selected solid or finite stock parcel to the nearest valid horizontal 5 cm-grid offset. Both stock corners move together, keeping count and footprint intact. Moves and clones are staged, validated, and undoable; this is not live particle teleportation. Native Windows interaction for these new commands is not yet qualified.

### Optional destruction chains (draft)

Arcade arenas now reward distinct target groups whose eligible bond damage reaches 10% within 3 simulated seconds of one another. Chains earn up to 150 run-local bonus points on top of the unchanged destruction contract conditions; free-smash previews chain lengths for practice but earns no contract bonus. The HUD shows the live/best chain. CPU score semantics qualified; Windows/CUDA gameplay and display at this head remain open.

### Silo Spill — optional recovery badge (draft)
In **B / Silo Spill**, breach the retaining gate, move original stock onto the gold apron, and let it settle. The **HELD** counter measures slow original stock that stays in the apron for at least half a simulated second after 10% of the eligible gate bonds are broken. Reach 100 held grains simultaneously to earn a run-local salvage badge and green apron. More stock can leave afterwards; no stock is consumed, respawned, or credited twice. This is optional in both free-smash and timed contracts: the original demolition win conditions are unchanged. CPU observer/negative controls passed; actual playable badge attainment and GDI display remain to be qualified on Windows/CUDA.

### Direct workshop arrangement

Click on a solid or parcel in either the Plan/Depth or Front/Height panel to select its authored projection. When two or more authored bounds overlap in that view, repeated clicks cycle through those objects; the other view can separate them. Click a field in the left inspector to select it for +/- edits. **R** swaps the selected object's X and Z footprint dimensions (a quarter-turn on the integer-centimetre authoring grid); in play, R still resets. Invalid placement or nonrepresentable stock centres leave the staged geometry and history intact. Solid role/material/support/seam settings and finite stock counts are retained; the scene builder regenerates the authored lattice and local support/seam rules rather than rotating an already simulated body. Z/Y reverses or reapplies valid staged turns. No live simulation is moved until Enter applies the staged start.

### Direct transactional pointer drag

Click and drag selected bounds in the Plan/Depth panel to move X/Z, or Front/Height to move X/Y. A cyan outline previews the integer-centimetre translation in both views; the original particles stay put until release. One validated release creates one undoable edit. An out-of-bounds/overlapping placement, release outside the original panel, Escape, focus loss or lost pointer capture cancels without changing the prior arena or history.

### Persistent Workshop copy shelf

The Workshop discovers ordinary `workshop-1.arena` through `workshop-999.arena` files in its working directory. PgUp/PgDn select an older/newer numbered copy; L stages the selected copy; S saves a new numbered copy without overwriting any older one. The selected filename appears above the inspector. A malformed file fails transactionally and does not destroy undo/redo or affect the current run. Enter still explicitly applies the validated native scene.

### Two-stage demolition tour (G)

G begins an optional session-local timed tour: crush Press Hall's two beams, then demolish Arcade Yard with the driving roster. H banks a physically cleared contract and explicitly stages the next room paused; H cannot advance an active, expired, invalid or free-smash contract. R retries the current room while retaining the already banked stage, or starts a fresh tour after completion. F or direct room selection exits the tour; G explicitly starts over. The tour reports two banked stages and total simulated clear duration; it never lowers native score requirements, replaces independent arenas, saves a fake record, or changes Workshop copies.


### Silo salvage job
Press K for a timed material-handling challenge using the Broad Roller in Silo Spill. Breach the gate, allow at least 100 original grains to settle in the apron, then brake in the marked blue zone before 12 simulated seconds. See the build guide for the physical witness. B still opens ordinary Silo Spill; G still starts the demolition tour.


### Isolation Works (experimental precision-demolition room)

Press **I** in the standalone game. Break both masonry flanks independently while keeping the green service core standing: at least 10% of each flank's eligible native bonds and 50 original movable grains in each flank displaced over 8 cm. The contract expires at 45 simulated seconds. Fracturing 5% or displacing 10% of the core's movable grains loses the job, even if both flanks are destroyed in the same observation. The core is physical and breakable, not an invisible shield. Take a wide approach around it and use the narrower striker or controlled ram for precision; the broad roller offers a different risk/reward profile. **F** resets to unranked practice, **R** restores the selected mode, and **5/6/7** switch rig. See the build guide for verification limits.

### Make your own demolition challenge

Inside Arena Workshop (**T**), select the first row, **Seed / contract settings**. Enable the custom timed contract (0/1), then adjust fracture percentage, distinct target groups, moved original target grains, and seconds. The validator rejects impossible group and grain requirements as well as invalid geometry. **S** saves a normal versioned arena; **L** reopens a selected copy; **Enter** applies the draft and starts paused in the configured timed mode. **F** switches to unranked practice and back, **R** retries with the same rules. Unmodified v1 layouts still start in free-smash and retain the original standard timed challenge.

### Authored selective demolition
Set a protected group (1–3, or 0 for none) in the first Workshop row. In timed mode its native grains are green: avoid breaking 5% of its eligible bonds or moving 10% of its original nonpinned grains over 8 cm. These are loss thresholds, rounded up. Only the other groups count towards fracture, displacement, distinct groups and combo rewards. Try the experimental [Selective Relay Yard](examples/gritbreak/selective-relay-yard.arena) using the usual `--arena` launch. F offers unranked practice without collateral loss; R retries. The version 3 recipe preserves real geometry, stock and materials; it does not shield the target or add invisible force. Version 1/2 files still load and save canonically when there is no protected group. Host scoring and native scene generation are qualified, but actual Windows/CUDA selective play and the new GDI cues have not yet been tested.

### Clone an independent target assembly

In Arena Workshop, choose a breakable target member and press **G**, then **Shift+F**. The complete assembly is copied to the nearest legal five-centimetre horizontal offset and receives an unused target group (maximum three). All source roles, dimensions, supports, materials and seams of the copied members are retained; the new group can move independently of the original. If all tags are already used or the assembly cannot fit, nothing is changed. F still clones a single object; Z/Y undo/redo the entire new assembly, and Enter applies the normal staged arena. The existing stock parcel descriptors/counts and contract settings are retained; native particle jitter is deterministically regenerated when the scene grows. No changes to existing arena physics or scoring; native runtime qualification pending.

### Inspect the contract budget before testing

Press **V** in the Arena Workshop to inspect the staged native starting census: the actual eligible breakable bonds, movable target grain counts, total required damage, moved-grain threshold, independent groups, time limit and protected-group loss limits. Loose stock is listed but never counted as target displacement. Custom settings reflect the current staged recipe; with custom mode off the display explains the optional standard timed rules and free-smash default. A permitted census is not proof that a route is physically clearable. **V/Esc** closes the read-only display with selection, recipe, save state, and edit history unchanged.
