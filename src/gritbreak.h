// GPL-3.0-only. The game controller commands the native push ball; it does not
// simulate a rigid-body response to impacts.
#pragma once
#include "sim.h"
#include <span>

namespace gritbreak {
inline constexpr uint32_t cargoId = 2;
inline constexpr float ballRadius = .155f;
inline constexpr Vec3 start{-.92f, ballRadius, 0};
inline constexpr Vec3 bayMin{-1.36f,0,-.68f}, bayMax{1.55f,1.10f,.68f};
inline constexpr Vec3 catchMin{1.08f,0,-.33f}, catchMax{1.487f,.29f,.33f};
inline constexpr float deadline = 90, requiredDwell = .45f;
enum class Result { Playing, Deposited, Lost, Expired };
struct Driver {
    Vec3 position = start, velocity{};
    Vec3 cargo{};
    float elapsed = 0, dwell = 0;
    uint32_t cargoCount = 0, breaks = 0;
    Result result = Result::Playing;
    void step(SimParams&, float x, float z, bool brake, float dt, int substeps);
    void observe(std::span<const ParticleSample>, float dt, uint32_t broken);
};
Scene sluiceVault();
}
