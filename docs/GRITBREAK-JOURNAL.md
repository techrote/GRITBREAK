# GRITBREAK development journal

## 2026-12-30 · Sluice Vault source checkpoint

- Wired the opt-in game loop to the existing native player, using the simulator’s swept kinematic collider for the ram. The ram regulates its own momentum; contact moves grains through the native solver but does not apply reciprocal forces to ram steering. The editor remains the default viewer mode.
- Authored a pinned vault shell and receiver, a linked brittle panel with staggered weaker mortar, permanently linked gold cargo, and loose scree. Host inspection measured 18,006 grains, 124,441 native seed bonds, 9,918 weaker mortar bonds, and 925 cargo grains.
- Objective checks only the tagged cargo’s actual particle positions and speed, plus native link fracture, a clear ram position and sustained receiver dwell. Loose debris does not substitute for cargo. Retry loads the original native scene rather than replaying an animation.
- The host contract passed for seed topology, controls, reset, physical sample classification, fracture/settle interlocks, and cargo-loss/timeout rejection. The objective’s host fixture feeds controlled samples rather than executing the GPU solver.
- Next: compile and run the Windows CUDA/Vulkan evaluator, verify that the stock room can be won, then tune jamming and fracture readability from actual play. Time the existing snapshot readback during busy moments before adjusting cadence. Magnetic tow, reciprocal controller feedback, and further chambers are deliberately not part of this checkpoint.
