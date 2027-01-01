// GPL-3.0-only. The game controller commands the native push ball; it does not
// simulate a rigid-body response to impacts.
#pragma once
#include "sim.h"
#include <array>
#include <algorithm>
#include <span>
#include <iosfwd>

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
enum class Rig { HeavyRam, BroadRoller, HighStriker };
struct RigProfile { float radius, acceleration, speed, brakeDrag, liftRate, liftReach, precision; };
inline constexpr RigProfile profile(Rig r){
    return r==Rig::BroadRoller?RigProfile{.255f,3.1f,1.35f,18.f,.28f,.12f,.65f}:
           r==Rig::HighStriker?RigProfile{.105f,6.4f,2.1f,12.f,.84f,.72f,.38f}:
           RigProfile{ballRadius,5.1f,2.6f,15.f,liftSpeed,liftTravel,.32f};
}
struct Driver {
    Rig rig=Rig::HeavyRam;
    void chooseRig(Rig type){
        rig=type;position=start;position.y=profile(type).radius;velocity={};
    }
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
    void step(SimParams&, float x, float z, bool brake, float dt, int substeps, float lift=0.f,float stockLoad=0.f);
    void observe(std::span<const ParticleSample>, float dt, uint32_t broken);
};
Scene sluiceVault();
Scene catchhouseVault(bool withNet=true);
Scene tailingsVault(bool wet=true);

// Arcade has its own observable contract. These authored source tags separate
// three target walls from arena boundaries and loose stock.
inline constexpr uint32_t arcadeTargetFirst=20, arcadeTargetCount=3, arcadeStockId=23;
inline constexpr float arcadeMovedDistance=.08f, arcadeDuration=90.f;
inline constexpr unsigned arcadeTargetPercent=24;
// Optional arcade bonus: first 10% fracture in each eligible target group,
// within 3 simulated seconds of the preceding qualification. No causal claim.
inline constexpr float arcadeChainWindow=3.f;
inline constexpr unsigned arcadeChainUnit=50;
// Silo Spill optional recovery badge; not a destruction score or required win.
inline constexpr unsigned siloRecoveryGoal=100;
inline constexpr float siloRecoveryDwell=.5f, siloRecoverySpeed=.15f, siloRecoveryMaxGap=.20f;
inline constexpr unsigned chainThreshold(unsigned bonds){return bonds/10u+(bonds%10u!=0);}
enum class ArcadeResult { Active, Cleared, Expired, Invalid, Collateral };
// Isolation Works: independently demolish both flanks without sacrificing the core.
inline constexpr unsigned isolationMovedEach=50;
inline constexpr float isolationDuration=45.f;
inline constexpr unsigned isolationDamageLimit(unsigned bonds){return bonds/20u+(bonds%20u!=0);}
inline constexpr unsigned isolationMoveLimit(unsigned grains){return grains/10u+(grains%10u!=0);}
// Optional authored destruction rules. Disabled means ordinary v1 arcade
// behavior and a free-smash start, not an alternate physics simulation.
struct ArenaContract {
    int enabled=0, percent=24, groups=2, displaced=100, seconds=90;
    // 0 = no protected group; 1-3 correspond to source groups 0-2.
    int protectedGroup=0;
    bool operator==(const ArenaContract&)const=default;
};
struct ArcadeScore {
    std::array<unsigned,arcadeTargetCount> totalBonds{}, brokenBonds{}, targetGrains{}, movedGrains{};
    unsigned total=0, broken=0, moving=0, stock=0, required=0;
    // The mask can gain each target bit only once per reset. Practice tracks
    // the same events but cannot earn destruction contract bonus points.
    unsigned chainGroups=0, chainLength=0, bestChain=0, chainBonus=0;
    float lastChainTime=0.f,lastObservation=0.f;
    bool freeSmash=false, isolation=false;
    ArenaContract contract{};
    bool siloRecoveryEnabled=false, siloRecoveryCleared=false;
    unsigned siloRecovered=0, siloBestRecovered=0;
    // Per original particle identity: time of first contiguous qualifying sample (-1 = absent).
    std::vector<float> siloRecoverySince;
    ArcadeResult result=ArcadeResult::Active;
    int protectedIndex()const {return contract.enabled&&contract.protectedGroup>=1&&contract.protectedGroup<=3?contract.protectedGroup-1:-1;}
    unsigned displacedTargets()const {
        unsigned n=0;for(unsigned i=0;i<arcadeTargetCount;++i)if(int(i)!=protectedIndex())n+=movedGrains[i];return n;
    }
    void reset(const Scene&,bool free,bool siloRecovery=false,bool isolationMode=false,const ArenaContract& authored={});
    // The native bit vector is indexed exactly as Scene::links (not spatial order).
    // One link/identity is counted at most once, regardless of repeated observations.
    void observe(const Scene&,std::span<const ParticleSample>,std::span<const uint32_t>,float elapsed);
};
Scene arcadeYard();
Scene transferWorks(bool downstream=false,bool heldCarrier=false);
Scene twinBins(bool heldSecond=false);
Scene siloSpill(bool heldGate=false);
Scene scrapBank();
Scene cantileverHall(bool heldTower=false);
Scene pressHall();
Scene isolationWorks();
// A versioned, integer-centimetre authoring format builds ordinary native
// Scene data, never a render-only proxy. Parsing rejects unsafe inputs.
struct ArenaSolid {
    int target, material, support, seam, x,y,z, nx,ny,nz;
};
struct ArenaStock { int count,x,y,z,hiX,hiZ; };
struct ArenaSpec {
    unsigned seed=7;
    ArenaContract contract;
    std::vector<ArenaSolid> solids;
    std::vector<ArenaStock> stock;
};
ArenaSpec readArena(std::istream&);
void writeArena(std::ostream&,const ArenaSpec&);
Scene authoredArena(const ArenaSpec&);
inline constexpr uint32_t pressHeadId=24;
inline constexpr float pressTop=.76f, pressBottom=.13f, pressRate=.48f;
inline float pressHeight(float height,float input,float dt){return std::clamp(height+std::clamp(input,-1.f,1.f)*pressRate*dt,pressBottom,pressTop);}
float stockResistance(Rig rig,Vec3 position,float x,float z,std::span<const ParticleSample> grains);
inline bool inSiloApron(const ParticleSample& p){return p.source==arcadeStockId&&p.position.x>-.10f&&p.position.y<.21f;}
}
