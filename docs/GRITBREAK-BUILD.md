# Build and verify GRITBREAK

This repository retains the Granularity runtime and adds an opt-in GRITBREAK mode. No native GRITBREAK binary is attached to this milestone. Start from [the upstream source build guide](SOURCE.txt) and [Windows controls and memory profile](WINDOWS.txt). The upstream engine pin is cbdf62260417525539e553c23d2a40378c68aca9.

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
