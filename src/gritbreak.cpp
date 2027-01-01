// GPL-3.0-only.
#include "gritbreak.h"
#include <algorithm>
#include <cmath>

namespace gritbreak {
void Driver::step(SimParams& p, float x, float z, bool brake, float dt, int substeps, float lift,float stockLoad) {
    const auto cfg=profile(rig);
    const Vec3 from = position;
    if (result == Result::Playing) {
        const float n = std::max(1.f, std::hypot(x,z));
        const float limit = std::min(cfg.speed, speedLimit(substeps,.01f)*.5f);
        // Optional arena-local dissipative travel load, sampled from real loose stock.
        const float load=std::clamp(stockLoad,0.f,1.f);
        const float drag = std::exp(-(brake?cfg.brakeDrag:(x||z?.8f:1.2f)+load*18.f)*dt);
        velocity.x = velocity.x*drag + (brake?0:x/n)*cfg.acceleration*dt;
        velocity.z = velocity.z*drag + (brake?0:z/n)*cfg.acceleration*dt;
        const float s = std::max(1.f,std::hypot(velocity.x,velocity.z)/limit);
        velocity.x /= s; velocity.z /= s;
        const float nx = position.x + velocity.x*dt, nz = position.z + velocity.z*dt;
        position.x = std::clamp(nx,bayMin.x+cfg.radius,bayMax.x-cfg.radius);
        position.z = std::clamp(nz,bayMin.z+cfg.radius,bayMax.z-cfg.radius);
        if (nx!=position.x) velocity.x=0;
        if (nz!=position.z) velocity.z=0;
        const float restHeight=catchhouse?catchStart.y:cfg.radius;
        position.y=std::clamp(position.y+std::clamp(lift,-1.f,1.f)*cfg.liftRate*dt,restHeight,restHeight+cfg.liftReach);
        elapsed += dt;
    }
    p.ball = true;
    p.ballRadius = cfg.radius;
    p.ballFrom = from; p.ballTo = position;
}

float stockResistance(Rig rig,Vec3 position,float x,float z,std::span<const ParticleSample> grains){
    const float magnitude=std::hypot(x,z);
    if(magnitude<.0001f)return 0;
    x/=magnitude;z/=magnitude;
    const float r=profile(rig).radius;
    unsigned count=0;
    // Only current loose stock ahead, spanning the actual swept height and width.
    for(const auto& g:grains){
        if(g.source!=arcadeStockId)continue;
        const float dx=g.position.x-position.x,dz=g.position.z-position.z;
        const float ahead=dx*x+dz*z, lateral=std::abs(dx*z-dz*x);
        if(ahead>=r*.15f&&ahead<=r+.15f&&lateral<=r+g.radius&&
           std::abs(g.position.y-position.y)<=r+g.radius)++count;
    }
    // Broad Roller is geared for load; other rigs lose more rate for the same density.
    const float density=float(count)/std::max(1.f,(r+.15f)*r*r*4000.f);
    return std::clamp(density*(rig==Rig::BroadRoller?.55f:1.f),0.f,1.f);
}

ReceiverGate Driver::receiverGate() const {
    if(tailings && tailInCatch>tailLimit) return ReceiverGate::Contamination;
    if(!catchhouse && !breaks) return ReceiverGate::OpenLip;
    if(!cargoCount || seated!=cargoCount) return ReceiverGate::SeatCargo;
    if(catchhouse && !netContact) return ReceiverGate::FabricContact;
    if(!ramClear) return ReceiverGate::Withdraw;
    if(!cargoSlow) return ReceiverGate::Settle;
    return ReceiverGate::Dwell;
}

void Driver::observe(std::span<const ParticleSample> grains, float dt, uint32_t broken) {
    if (result != Result::Playing) return;
    breaks = broken;
    Vec3 center{};
    uint32_t found=0; seated=0;
    float bottom=10;
    bool lost=false, slow=true;
    for (const auto& g : grains) {
        if (g.source != cargoId) continue;
        const auto [x,y,z] = g.position;
        const float r=g.radius;
        ++found;
        center.x+=x; center.y+=y; center.z+=z;
        if (!(x>=bayMin.x-.28f && x<=bayMax.x+.28f && y>=-.10f && y<=bayMax.y+.3f &&
              z>=bayMin.z-.28f && z<=bayMax.z+.28f)) lost=true;
        const auto lo=tailings?tailMin:catchhouse?netMin:catchMin, hi=tailings?tailMax:catchhouse?netMax:catchMax;
        if (x-r>=lo.x && x+r<=hi.x && z-r>=lo.z &&
            z+r<=hi.z && y+r<=hi.y && (!catchhouse || y-r>=lo.y)) ++seated;
        bottom=std::min(bottom,y-r);
        slow &= std::hypot(g.velocity.x,g.velocity.y,g.velocity.z) < .18f;
    }
    if (lost || found!=cargoCount || !found) { result=Result::Lost; return; }
    cargo={center.x/found,center.y/found,center.z/found};
    // Requiring the ram to back away rejects a cargo merely held against the pocket.
    ramClear=std::hypot(position.x-cargo.x,position.z-cargo.z) > ballRadius+.145f;
    cargoSlow=slow;
    netContact=false;
    netSag=0;
    if(catchhouse){
        // Native cloth must actually underlie the retained cargo. Floor catches do not count.
        for(const auto& g:grains) if(g.source==netId){
            netSag=std::max(netSag,netHeight-g.position.y);
            if(std::hypot(g.position.x-cargo.x,g.position.z-cargo.z)<.10f &&
               g.position.y+g.radius>=bottom-.035f && g.position.y<=bottom+.055f)
                netContact=true;
        }
        if(bottom<.055f && cargo.y<.12f && !netContact){result=Result::Lost;return;}
    }
    if(tailings){
        tailInCatch=tailInBed=0;
        tailMeanX=0;
        unsigned n=0;
        for(const auto& g:grains) if(g.source==tailingsId){
            const auto [x,y,z]=g.position;
            ++n; tailMeanX+=x;
            if(x>=tailMin.x && x<=tailMax.x && z>=tailMin.z && z<=tailMax.z && y>=tailMin.y && y<=tailMax.y)++tailInCatch;
            if(x>=.12f && x<=.72f && std::abs(z)<.14f)++tailInBed;
        }
        if(n)tailMeanX/=n;
    }
    dwell = receiverGate()==ReceiverGate::Dwell ? dwell+dt : 0;
    if (dwell >= requiredDwell) result=Result::Deposited;
    else if (elapsed >= deadline) result=Result::Expired;
}

void ArcadeScore::reset(const Scene& scene,bool free,bool siloRecovery,bool isolationMode,const ArenaContract& authored) {
    *this=ArcadeScore{};
    freeSmash=free;isolation=isolationMode;contract=authored;
    siloRecoveryEnabled=siloRecovery;
    if(siloRecoveryEnabled)siloRecoverySince.assign(scene.pos.size(),-1.f);
    for(size_t i=0;i<scene.source.size();++i){
        const auto tag=scene.source[i];
        if(tag>=arcadeTargetFirst&&tag<arcadeTargetFirst+arcadeTargetCount&&
           !(scene.phase[i]&kFlagPinned))++targetGrains[tag-arcadeTargetFirst];
    }
    for(const auto& link:scene.links){
        const auto tag=scene.source[link.a];
        if(tag>=arcadeTargetFirst&&tag<arcadeTargetFirst+arcadeTargetCount&&
           scene.source[link.b]==tag&&scene.mat[link.material].linkBreak>0&&
           !((scene.phase[link.a]&kFlagPinned)&&(scene.phase[link.b]&kFlagPinned))) {
            ++totalBonds[tag-arcadeTargetFirst];
            if(int(tag-arcadeTargetFirst)!=protectedIndex())++total;
        }
    }
    required=isolation?chainThreshold(totalBonds[0])+chainThreshold(totalBonds[1]):(total*unsigned(contract.enabled?contract.percent:arcadeTargetPercent)+99)/100;
}
void ArcadeScore::observe(const Scene& scene,std::span<const ParticleSample> sample,
                          std::span<const uint32_t> bits,float elapsed) {
    if(result!=ArcadeResult::Active)return;
    const int protectedGroup=protectedIndex();
    if(bits.size()!=(scene.links.size()+31)/32||sample.size()!=scene.pos.size()||!required||
       !std::isfinite(elapsed)||elapsed<lastObservation||
       (contract.enabled&&(contract.protectedGroup<0||contract.protectedGroup>3))||
       (protectedGroup>=0&&(!totalBonds[protectedGroup]||!targetGrains[protectedGroup]))||
       (isolation&&(!totalBonds[0]||!totalBonds[1]||!totalBonds[2]||!targetGrains[2]))){
        result=ArcadeResult::Invalid;return;
    }
    std::vector<uint8_t> seen(scene.pos.size());
    decltype(movedGrains) moved{};
    unsigned active=0, loose=0;
    for(const auto& g:sample){
        if(!g.id||g.id>scene.pos.size()||seen[g.id-1]++||g.source!=scene.source[g.id-1]||
           !std::isfinite(g.position.x)||!std::isfinite(g.position.y)||!std::isfinite(g.position.z)||
           !std::isfinite(g.velocity.x)||!std::isfinite(g.velocity.y)||!std::isfinite(g.velocity.z)){
            result=ArcadeResult::Invalid;return;
        }
        active+=std::hypot(g.velocity.x,g.velocity.y,g.velocity.z)>.15f;
        loose+=g.source==arcadeStockId;
        if(g.source>=arcadeTargetFirst&&g.source<arcadeTargetFirst+arcadeTargetCount&&
           !(scene.phase[g.id-1]&kFlagPinned)){
            const auto& o=scene.pos[g.id-1];
            moved[g.source-arcadeTargetFirst]+=std::hypot(g.position.x-o.x,g.position.y-o.y,g.position.z-o.z)>arcadeMovedDistance;
        }
    }
    decltype(brokenBonds) damaged{};
    unsigned count=0;
    for(size_t i=0;i<scene.links.size();++i){
        if(!(bits[i/32]&(1u<<(i%32))))continue;
        const auto& link=scene.links[i];const auto tag=scene.source[link.a];
        if(tag>=arcadeTargetFirst&&tag<arcadeTargetFirst+arcadeTargetCount&&
           scene.source[link.b]==tag&&scene.mat[link.material].linkBreak>0&&
           !((scene.phase[link.a]&kFlagPinned)&&(scene.phase[link.b]&kFlagPinned))) {
            ++damaged[tag-arcadeTargetFirst];
            if(int(tag-arcadeTargetFirst)!=protectedGroup)++count;
        }
    }
    // A stale/reset/corrupt mask cannot silently reduce a running contract.
    for(unsigned i=0;i<arcadeTargetCount;++i)if(damaged[i]<brokenBonds[i]){
        result=ArcadeResult::Invalid;return;
    }
    // Only a newly crossed physical, eligible group threshold qualifies. A
    // simultaneous observation is a burst, not evidence of sequential contact.
    // Validated elapsed time and monotone native fracture counts prevent replays
    // of old observations from creating credit. No dependence on sample order.
    if(chainLength&&elapsed-lastChainTime>arcadeChainWindow)chainLength=0;
    for(unsigned i=0;i<arcadeTargetCount;++i){
        if((isolation&&i==2)||int(i)==protectedGroup)continue; // protected structure cannot earn bonus
        const unsigned bit=1u<<i;
        if(!totalBonds[i]||(chainGroups&bit)||damaged[i]<chainThreshold(totalBonds[i]))continue;
        chainGroups|=bit;
        if(!freeSmash)chainBonus+=arcadeChainUnit*chainLength;
        ++chainLength;
        lastChainTime=elapsed;
        bestChain=std::max(bestChain,chainLength);
    }
    // Recovery is optional and specific to the original Silo's actual apron.
    // Only validated native original stock, observed below the gate and slow
    // continuously, can qualify. The original seed starts behind/above it.
    if(siloRecoveryEnabled){
        const bool gateOpen=totalBonds[0]&&damaged[0]>=chainThreshold(totalBonds[0]);
        const bool gap=elapsed-lastObservation>siloRecoveryMaxGap+1e-5f;
        siloRecovered=0;
        for(const auto& g:sample){
            auto& since=siloRecoverySince[g.id-1];
            const auto& initial=scene.pos[g.id-1];
            const bool originallyOutside=initial.x<=-.10f||initial.y>=.21f;
            const bool withinBay=g.position.x<=scene.boxMax.x&&g.position.y>=scene.boxMin.y&&
                g.position.z>=scene.boxMin.z&&g.position.z<=scene.boxMax.z;
            const bool settled=gateOpen&&originallyOutside&&withinBay&&inSiloApron(g)&&
                !(scene.phase[g.id-1]&kFlagPinned)&&
                std::hypot(g.velocity.x,g.velocity.y,g.velocity.z)<=siloRecoverySpeed;
            if(!settled)since=-1.f;
            else {
                if(since<0||gap)since=elapsed;
                siloRecovered+=elapsed-since+1e-5f>=siloRecoveryDwell;
            }
        }
        siloBestRecovered=std::max(siloBestRecovered,siloRecovered);
        siloRecoveryCleared|=siloRecovered>=siloRecoveryGoal;
    }
    lastObservation=elapsed;
    movedGrains=moved;brokenBonds=damaged;broken=count;moving=active;stock=loose;
    if(!freeSmash&&isolation){
        // Fail first if one observation both clears the flanks and damages the core.
        if(damaged[2]>=isolationDamageLimit(totalBonds[2])||
           moved[2]>=isolationMoveLimit(targetGrains[2]))result=ArcadeResult::Collateral;
        else if(elapsed>=isolationDuration)result=ArcadeResult::Expired;
        else if(damaged[0]>=chainThreshold(totalBonds[0])&&damaged[1]>=chainThreshold(totalBonds[1])&&
                moved[0]>=isolationMovedEach&&moved[1]>=isolationMovedEach)result=ArcadeResult::Cleared;
    }else if(!freeSmash){
        const auto displaced=displacedTargets();
        unsigned engaged=0;for(unsigned i=0;i<arcadeTargetCount;++i)
            if(int(i)!=protectedGroup&&damaged[i]>0)++engaged;
        // A protected structure is real and destructible. Collateral failure
        // wins over simultaneous completion and never contributes to score.
        if(protectedGroup>=0&&(damaged[protectedGroup]>=isolationDamageLimit(totalBonds[protectedGroup])||
           moved[protectedGroup]>=isolationMoveLimit(targetGrains[protectedGroup])))result=ArcadeResult::Collateral;
        else if(contract.enabled&&elapsed>=float(contract.seconds))result=ArcadeResult::Expired;
        else if(broken>=required&&engaged>=unsigned(contract.enabled?contract.groups:2)&&
                displaced>=unsigned(contract.enabled?contract.displaced:100))result=ArcadeResult::Cleared;
        else if(!contract.enabled&&elapsed>=arcadeDuration)result=ArcadeResult::Expired;
    }
}
}
