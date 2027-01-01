// GPL-3.0-only. Optional arcade session tour; never changes native clear criteria.
#pragma once
#include "gritbreak.h"
#include <array>
#include <cmath>
namespace gritbreak {
struct ContractTour {
    static constexpr std::array<int,2> rooms{14,4};
    std::array<float,2> seconds{};
    int completed=0;
    bool active=false;
    void begin(){ *this={}; active=true; }
    void cancel(){ *this={}; }
    bool finished()const{return active&&completed==int(rooms.size());}
    int room()const{return active&&!finished()?rooms[size_t(completed)]:0;}
    float totalSeconds()const{return seconds[0]+seconds[1];}
    // Only the actual native observer's cleared timed contract can bank a stage.
    // Free-smash, expiry, wrong room, malformed time and duplicate acceptance refuse.
    bool accept(int level,const ArcadeScore& score,float elapsed){
        if(!active||finished()||level!=room()||score.freeSmash||
           score.result!=ArcadeResult::Cleared||!std::isfinite(elapsed)||elapsed<=0)return false;
        seconds[size_t(completed++)]=elapsed;
        return true;
    }
};
// Read-only first-game presentation. Completion always comes from the actual
// observer and explicit ContractTour::accept, never from HUD arithmetic.
enum class ShiftState { Hidden, Ready, Working, Paused, AwaitBank, Retry, Complete };
enum class ShiftNext { Begin, Resume, TouchGroups, Fracture, Displace, Observe, Bank, Retry, NewShift };
struct ShiftGoal {
    unsigned current=0, required=0;
    bool met()const{return required>0&&current>=required;}
};
struct ShiftBrief {
    ShiftState state=ShiftState::Hidden;
    ShiftNext next=ShiftNext::Begin;
    int stage=0, banked=0;
    bool press=false;
    std::array<ShiftGoal,3> goals{}; // fracture, target groups touched, displaced target grains
    std::array<float,2> seconds{};
    float remaining=0;
    bool visible()const{return state!=ShiftState::Hidden;}
};
inline ShiftBrief firstShiftBrief(const ContractTour& tour,int level,const ArcadeScore& score,
                                  bool paused,float elapsed){
    ShiftBrief b;
    if(!tour.active)return b;
    b.banked=tour.completed;b.seconds=tour.seconds;
    if(tour.finished()){
        b.stage=2;b.state=ShiftState::Complete;b.next=ShiftNext::NewShift;
        return b;
    }
    if(level!=tour.room()||score.freeSmash||score.isolation)return b;
    b.stage=tour.completed+1;b.press=level==ContractTour::rooms.front();
    unsigned groups=0;
    for(unsigned i=0;i<arcadeTargetCount;++i)
        if(int(i)!=score.protectedIndex()&&score.brokenBonds[i]>0)++groups;
    b.goals={ShiftGoal{score.broken,score.required},
             ShiftGoal{groups,unsigned(score.contract.enabled?score.contract.groups:2)},
             ShiftGoal{score.displacedTargets(),unsigned(score.contract.enabled?score.contract.displaced:100)}};
    const float deadline=score.contract.enabled?float(score.contract.seconds):arcadeDuration;
    b.remaining=std::isfinite(elapsed)?std::clamp(deadline-elapsed,0.f,deadline):0.f;
    if(score.result==ArcadeResult::Cleared){b.state=ShiftState::AwaitBank;b.next=ShiftNext::Bank;}
    else if(score.result!=ArcadeResult::Active){b.state=ShiftState::Retry;b.next=ShiftNext::Retry;}
    else if(paused){
        b.state=elapsed>0?ShiftState::Paused:ShiftState::Ready;
        b.next=elapsed>0?ShiftNext::Resume:ShiftNext::Begin;
    }else{
        b.state=ShiftState::Working;
        b.next=!b.goals[1].met()?ShiftNext::TouchGroups:
               !b.goals[0].met()?ShiftNext::Fracture:
               !b.goals[2].met()?ShiftNext::Displace:ShiftNext::Observe;
    }
    return b;
}
}
