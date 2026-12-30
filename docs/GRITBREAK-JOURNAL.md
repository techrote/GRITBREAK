# GRITBREAK development journal

## 2026-12-30 · Sluice Vault source checkpoint

- Wired the opt-in game loop to the existing native player, using the simulator’s swept kinematic collider for the ram. The ram regulates its own momentum; contact moves grains through the native solver but does not apply reciprocal forces to ram steering. The editor remains the default viewer mode.
- Authored a pinned vault shell and receiver, a linked brittle panel with staggered weaker mortar, permanently linked gold cargo, and loose scree. Host inspection measured 18,006 grains, 124,441 native seed bonds, 9,918 weaker mortar bonds, and 925 cargo grains.
- Objective checks only the tagged cargo’s actual particle positions and speed, plus native link fracture, a clear ram position and sustained receiver dwell. Loose debris does not substitute for cargo. Retry loads the original native scene rather than replaying an animation.
- The host contract passed for seed topology, controls, reset, physical sample classification, fracture/settle interlocks, and cargo-loss/timeout rejection. The objective’s host fixture feeds controlled samples rather than executing the GPU solver.
- Next: compile and run the Windows CUDA/Vulkan evaluator, verify that the stock room can be won, then tune jamming and fracture readability from actual play. Time the existing snapshot readback during busy moments before adjusting cadence. Magnetic tow, reciprocal controller feedback, and further chambers are deliberately not part of this checkpoint.

## Native headless qualification · same day

DevRig GTX 1650 Super (SM75), CUDA 12.8.93, MSVC 19.44.35228, CMake 4.4.3: exact game sources at b10d1db3830b8dd9132cc59714582e3efa317bc2 compiled and ran using the existing shared CUDA toolkit, no SDK installation. The optional witness in tests/native is intentionally independent of Vulkan. Configure from x64 Developer PowerShell with CUDA and Ninja on PATH: `cmake -S tests/native -B build-witness -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_ARCHITECTURES=75 -DCUDAToolkit_ROOT=<toolkit>`, then build and run witness.exe. Its drive sequence uses the same controller as the viewer. No scripted particle editing.

Fast drive at full input reached x=.974 around frame120, fractured 8,680 bonds, and lost cargo before scoring (failure state 2). A slower input capped at .24 approached x=.90, backed away, and deposited the tagged cargo at frame438 (~7.3 simulation seconds). At scoring: 16,243 actual broken links, cargo centroid (1.34384,.121307,.050862), ram x=-.227368, dwell .5 seconds, bad particles 0. Reset restored 925 tagged cargo grains at x=.55. At frame48 intact wall had no broken links and cargo remained near x=.56. The recorded native test does not establish deterministic repeated playability; variations in granular dynamics are expected. Full Vulkan application compilation, HUD inspection and manual play remain to be qualified.
