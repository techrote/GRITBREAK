// GPL-3.0-only. Fictional arcade domino job: separate from ordinary scoring.
#pragma once
#include "gritbreak.h"
#include <cmath>
namespace gritbreak {
enum class DominoResult { Active, Cleared, Expired, Intervened, WrongOrder, Invalid };
inline constexpr float dominoLine=-.32f,dominoStrikeReach=-.78f,dominoPark=-.85f,dominoStop=.08f,dominoDuration=15.f;
inline constexpr unsigned dominoFallenGoal=500,dominoBreakGoal=101;
struct DominoEvidence {
    std::array<unsigned,3> first{};
    unsigned peakFallen=0,stock=0,bad=0;
    float maxX=start.x, clearance=10.f, x=start.x,speed=0.f;
};
inline bool dominoOrdered(const DominoEvidence& e){
    return e.first[0]&&e.first[1]>e.first[0]&&e.first[2]>=e.first[1];
}
inline bool dominoCompleted(const DominoEvidence& e){
    return dominoOrdered(e)&&e.peakFallen>=dominoFallenGoal&&
        e.stock==5000&&!e.bad&&std::isfinite(e.maxX)&&e.maxX<=dominoLine&&e.maxX>=dominoStrikeReach&&
        std::isfinite(e.clearance)&&e.clearance>0&&std::isfinite(e.x)&&e.x<=dominoPark&&
        std::isfinite(e.speed)&&e.speed>=0&&e.speed<=dominoStop;
}
struct DominoJob {
    bool active=false;
    DominoResult result=DominoResult::Active;
    DominoEvidence evidence{};
    std::array<unsigned,3> broken{};
    unsigned lastTick=0;
    void begin(){*this={};active=true;}
    void cancel(){*this={};}
    void reset(){if(active)begin();}
    void drive(Vec3 position,Vec3 velocity,float elapsed){
        if(!active||result!=DominoResult::Active)return;
        evidence.x=position.x;evidence.speed=std::hypot(velocity.x,velocity.z);
        if(!std::isfinite(position.x)||!std::isfinite(evidence.speed)||!std::isfinite(elapsed)){
            result=DominoResult::Invalid;return;
        }
        evidence.maxX=std::max(evidence.maxX,position.x);
        // A painted centreline restriction, never an invisible collider.
        if(position.x>dominoLine)result=DominoResult::Intervened;
        else if(elapsed>dominoDuration)result=DominoResult::Expired;
    }
    void observe(const Scene& scene,const ArcadeScore& ar,std::span<const ParticleSample> particles,
                 const Driver& driver,unsigned tick,unsigned bad){
        if(!active||result!=DominoResult::Active||!tick||tick<=lastTick)return;
        lastTick=tick;evidence.stock=ar.stock;evidence.bad=bad;
        if(!ar.freeSmash||ar.result!=ArcadeResult::Active||driver.rig!=Rig::HeavyRam||
           bad||ar.stock!=5000||particles.size()!=scene.pos.size()){
            result=DominoResult::Invalid;return;
        }
        unsigned fallen=0;
        for(const auto& g:particles){
            // Production ArcadeScore already validates exact particle identity and source.
            if(!g.id||g.id>scene.pos.size()||g.source!=scene.source[g.id-1]||
               !std::isfinite(g.position.x)||!std::isfinite(g.position.y)||!std::isfinite(g.position.z)){
                result=DominoResult::Invalid;return;
            }
            if(g.source==arcadeTargetFirst&&scene.pos[g.id-1].y>.70f&&g.position.y<.56f)++fallen;
            if(g.source==arcadeTargetFirst+1||g.source==arcadeTargetFirst+2){
                const auto& p=driver.position;
                const float clearance=std::hypot(g.position.x-p.x,g.position.y-p.y,g.position.z-p.z)-g.radius-profile(driver.rig).radius;
                evidence.clearance=std::min(evidence.clearance,clearance);
            }
        }
        evidence.peakFallen=std::max(evidence.peakFallen,fallen);
        broken=ar.brokenBonds;
        for(unsigned i=0;i<3;++i)if(!evidence.first[i]&&broken[i]>=dominoBreakGoal)evidence.first[i]=tick;
        if(evidence.clearance<=0){result=DominoResult::Intervened;return;}
        if((evidence.first[0]&&evidence.maxX<dominoStrikeReach)||
           (evidence.first[1]&&(!evidence.first[0]||evidence.first[1]<=evidence.first[0]))||
           (evidence.first[2]&&(!evidence.first[1]||evidence.first[2]<evidence.first[1]))){
            result=DominoResult::WrongOrder;return;
        }
        if(dominoCompleted(evidence))result=DominoResult::Cleared;
        else if(driver.elapsed>=dominoDuration)result=DominoResult::Expired;
    }
};
}
