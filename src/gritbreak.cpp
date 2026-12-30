// GPL-3.0-only.
#include "gritbreak.h"
#include <algorithm>
#include <cmath>

namespace gritbreak {
void Driver::step(SimParams& p, float x, float z, bool brake, float dt, int substeps, float lift) {
    const Vec3 from = position;
    if (result == Result::Playing) {
        const float n = std::max(1.f, std::hypot(x,z));
        const float limit = std::min(2.6f, speedLimit(substeps,.01f)*.5f);
        const float drag = std::exp(-(brake?15.f:(x||z?.8f:1.2f))*dt);
        velocity.x = velocity.x*drag + (brake?0:x/n)*5.1f*dt;
        velocity.z = velocity.z*drag + (brake?0:z/n)*5.1f*dt;
        const float s = std::max(1.f,std::hypot(velocity.x,velocity.z)/limit);
        velocity.x /= s; velocity.z /= s;
        const float nx = position.x + velocity.x*dt, nz = position.z + velocity.z*dt;
        position.x = std::clamp(nx,bayMin.x+ballRadius,bayMax.x-ballRadius);
        position.z = std::clamp(nz,bayMin.z+ballRadius,bayMax.z-ballRadius);
        if (nx!=position.x) velocity.x=0;
        if (nz!=position.z) velocity.z=0;
        const float restHeight=catchhouse?catchStart.y:ballRadius;
        position.y=std::clamp(position.y+std::clamp(lift,-1.f,1.f)*liftSpeed*dt,restHeight,restHeight+liftTravel);
        elapsed += dt;
    }
    p.ball = true;
    p.ballRadius = ballRadius;
    p.ballFrom = from; p.ballTo = position;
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
}
