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
inline constexpr uint32_t netId = 5;
inline constexpr Vec3 catchStart{-.92f,.55f,0};
inline constexpr Vec3 netMin{.08f,.085f,-.455f}, netMax{1.36f,.60f,.455f};
inline constexpr float netHeight=.30f;
inline constexpr uint32_t tailingsId=6;
inline constexpr Vec3 tailStart{-.92f,ballRadius,-.32f};
inline constexpr Vec3 tailMin{1.06f,0,-.50f}, tailMax{1.487f,.32f,.40f};
inline constexpr uint32_t tailLimit=100;
inline constexpr float liftSpeed=.44f, liftTravel=.34f;
inline constexpr float deadline = 90, requiredDwell = .45f;
enum class Result { Playing, Deposited, Lost, Expired };
enum class ReceiverGate { OpenLip, SeatCargo, FabricContact, Contamination, Withdraw, Settle, Dwell };
struct Driver {
    Vec3 position = start, velocity{};
    Vec3 cargo{};
    float elapsed = 0, dwell = 0;
    uint32_t cargoCount = 0, breaks = 0, seated = 0;
    bool catchhouse = false, netContact = false;
    bool cargoSlow = false, ramClear = false;
    ReceiverGate receiverGate() const;
    float netSag = 0;
    bool tailings=false;
    unsigned tailInCatch=0, tailInBed=0;
    float tailMeanX=0;
    Result result = Result::Playing;
    void step(SimParams&, float x, float z, bool brake, float dt, int substeps, float lift=0.f);
    void observe(std::span<const ParticleSample>, float dt, uint32_t broken);
};
Scene sluiceVault();
Scene catchhouseVault(bool withNet=true);
Scene tailingsVault(bool wet=true);
}
