// GPL-3.0-only. Optional timed recovery job; no ordinary demolition score changes.
#pragma once
#include "gritbreak.h"
#include <cmath>
namespace gritbreak {
enum class SalvageResult { Active, Cleared, Expired, Invalid };
inline constexpr float salvageDuration=12.f, salvageExit=.55f, salvageStop=.08f;
struct SalvageJob {
 bool active=false;
 SalvageResult result=SalvageResult::Active;
 float elapsed=0;
 void begin(){*this={};active=true;}
 void cancel(){*this={};}
 void reset(){if(active)begin();}
 void observe(const ArcadeScore& a,float t,float x,float speed,unsigned bad){
  if(!active||result!=SalvageResult::Active)return;
  if(!std::isfinite(t)||t<elapsed||!std::isfinite(x)||!std::isfinite(speed)||speed<0||bad||
     a.result==ArcadeResult::Invalid||!a.freeSmash||!a.siloRecoveryEnabled||a.stock!=22000){
    result=SalvageResult::Invalid;return;
  }
  elapsed=t;
  if(t>salvageDuration){result=SalvageResult::Expired;return;}
  const unsigned gate=chainThreshold(a.totalBonds[0]);
  if(gate&&a.brokenBonds[0]>=gate&&a.siloRecoveryCleared&&a.siloRecovered>=siloRecoveryGoal&&
     x>=salvageExit&&speed<=salvageStop)result=SalvageResult::Cleared;
  else if(t>=salvageDuration)result=SalvageResult::Expired;
 }
};
}
