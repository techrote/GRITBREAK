// GPL-3.0-only. Session-local replay records, scoped to the exact authored recipe.
#pragma once
#include "gritbreak.h"
#include <sstream>
#include <string>
namespace gritbreak {
struct ReplayRecord {
    unsigned finishes=0, clears=0;
    unsigned bestTicks=0;
};
struct AuthoredReplay {
    std::string identity;
    std::array<ReplayRecord,3> records{};
    bool recorded=false, newBest=false;
    void select(const ArenaSpec& arena){
        std::ostringstream stream;writeArena(stream,arena);
        if(stream.str()!=identity){identity=stream.str();records={};}
        reset();
    }
    void reset(){recorded=false;newBest=false;}
    ReplayRecord const& record(Rig rig)const{return records.at(static_cast<size_t>(rig));}
    void finish(Rig rig,const ArcadeScore& score,unsigned ticks){
        if(recorded||score.freeSmash||!score.contract.enabled||!ticks||score.result==ArcadeResult::Active)return;
        recorded=true;
        auto& r=records.at(static_cast<size_t>(rig));
        ++r.finishes;
        if(score.result==ArcadeResult::Cleared){
            ++r.clears;
            if(!r.bestTicks||ticks<r.bestTicks){r.bestTicks=ticks;newBest=true;}
        }
    }
};
}
