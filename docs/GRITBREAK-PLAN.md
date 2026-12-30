# GRITBREAK project plan

## Player contract

**Survey → build speed → break → recover → deposit → retry or move on.** Make it fun within one small, legible chamber before increasing world size or particle count. The player controls the sphere continuously and lives with the geometry it leaves behind. Strike placement and retained momentum should matter more than count of impacts. The clean strike is usually not the biggest strike.

Sluice Vault is a compact chamber with a dark loading bay, a clear turn-in pocket, a low brittle strut and a higher section that obscures the cargo. A player can break low to make a passable opening or hit high to open a longer, messier line. Use a distinctive object first, not mass collection or a sprawling inventory. The receiver checks the specific cargo, within its actual boundary at low relative speed for a short measured dwell after release. Entering the trigger with only the sphere or loose rubble must not score. Failed recoveries are immediately readable and retry returns the same complete start. Do not reward fake collapse, invisible author hints, or an objective that clears merely on impact.

## Inherited physics versus proposed gameplay

| Existing Granularity code | GRITBREAK work to implement and prove |
|---|---|
| Simple moving sphere collision via sim.h and the mouse-ball path; mesh colliders and collider impulse readback also exist. | Implement bounded acceleration, coast, brake and visible speed with a kinematically commanded sphere initially. Do not imply the existing mouse ball gains real momentum from impacts or read unrelated mesh impulses as ball feedback. Evaluate a verified reaction-force path separately. |
| Physical linked-particle solids with strain break, cloth and granular materials. | Author the partition, braces and rough edges as actually simulated stock. Witness link break and debris motion; no mesh swap or script kill volume. Use support geometry that holds at rest, not gravity-off. |
| Existing grips pin and move tagged particles exactly; grip slots are limited. Stock Grab is an editor tool. | First prove cargo coupling/release can be cleanly bounded without pinning the whole chamber. A game magnet has a limited radius, valid target, visible latch state and a breakable or speed-limited tow; never teleport the target into the receiver. If using a scripted kinematic prototype, label it and test that it cannot clip through a wall or bypass the real passage. |
| Native mud, dry grains, cloth constraints and renderer upres. | Use only measured gameplay reactions; the net must truly intercept something, and mud must actually behave differently from dry stock. If movement is kinematic, don't claim particles automatically drag the sphere; prove any game-side feedback as a scoped rule before shipping it. Upres never feeds gameplay or score. |
| VFX scene/project controls and timeline views. | Add a separate game entry/mode with objectives and fast reset. Do not claim timeline scrubbing rewinds a live run. Normal editor, Blender tooling and project behavior stay intact. |

## Roadmap and acceptance

1. **Playable native Sluice Vault.** Trace the existing wall/fracture and moving-sphere code. Use a fixed, independently editable authored chamber and ordinary player inputs: directional motion, throttle/brake, optional magnet and instant retry. Meter collision speed within the solver's substep/radius limits. Give the default camera enough elevation to read height and enough side view to see the strike; avoid strobing and keep exit and sphere in frame. Restore solver state, links, grips, cart/cargo state, timers, objective and camera together on retry. Prove intentional win and at least one meaningful failed attempt in the native app; verify the untouched editor still opens.
2. **Material and recovery tuning.** Add Catchhouse and Tailings Lock as materially different problems, not reskins. Use constrained cloth catch geometry and dry/mud controls. Make a bad strike create recoverable complications, not random instant failure. Verify indirect falls, dropped/off-bounds cargo, a legitimate non-optimal recovery, magnet release, and no score duplication when cargo remains in the receiver.
3. **Short coherent campaign.** Introduce one control at a time, revisit mechanics in distinct layouts, keep stable authored room starts, and add optional efficiency recognition only after the primary goal is satisfying. Prioritize responsive control, physical legibility and attractive lighting. Consider more advanced dynamic sphere coupling if measured evidence shows an actual gameplay benefit, not as a prerequisite for shipping the first playable.
4. **Portable evaluation.** Provide exact source identity, Windows launch instructions, controls and a repeatable native performance snapshot on the GTX 1650 Super-class target. Show one normal-scale gameplay capture per genuinely different room. Test only changed or directly affected behavior. Keep CTest results separate from actual play evidence.

## Handoff per productive wake

Work from the current repo checkpoint in an isolated checkout. One focused implementer owns the whole next runnable milestone; continue a still-active reservation instead of duplicating it. Check in a dated receipt with exact build/commit, what the player can now do, controls, performance evidence with particle budget and hardware, known limitation and next concrete task. Keep all independently useful work reviewable in one project draft; avoid forcing merges or closing the remaining design space.
