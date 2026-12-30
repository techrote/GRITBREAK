#!/bin/sh
# CPU-only authoring/controller check. Does not build the CUDA/Vulkan viewer.
set -eu
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'rmdir "$out" 2>/dev/null || true' EXIT
"${CXX:-c++}" -std=c++20 -O2 -Isrc src/gritbreak.cpp src/scene.cpp tests/gritbreak_contract.cpp -o "$out/contract"
"$out/contract"
rm -- "$out/contract"
