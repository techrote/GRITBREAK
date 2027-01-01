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
}
