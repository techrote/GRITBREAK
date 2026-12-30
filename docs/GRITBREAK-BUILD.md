# Build and verify GRITBREAK

This seed remains the unmodified Granularity runtime, not a GRITBREAK binary. Start from [the upstream source build guide](SOURCE.txt) and [Windows controls and memory profile](WINDOWS.txt). The upstream engine pin is cbdf62260417525539e553c23d2a40378c68aca9.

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
.\build-gritbreak-sm75\bin\sand-sim.exe --low-memory 1
```

These native commands are proposed verification steps, not certification that this repo's setup has been compiled on that GPU. Keep GPU test scope targeted; viewer tests may require Vulkan and some tests actually execute GPU kernels. A compile alone is not proof of a playable room.

## First gameplay measurement

Start around 50,000 simulated grains, render enhancement off, and note the real GPU/driver, solver substeps, actual simulated grain cap, resolution, frame and simulation timings at rest and during a collapse. Observe the busiest event, not just the empty chamber. Record any video upres or render count separately and use Low memory mode on constrained devices. Tune only what measurably hurts the loop, keeping full-resolution physics where it matters to the puzzle.
