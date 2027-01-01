#include "gritbreak_domino.h"
#include <fstream>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace gritbreak;
static void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int main(int argc,char** argv)try{
 require(argc==2,"expected retained exact actual Cantilever native witness");
 const Scene scene=cantileverHall();float near=99;unsigned stock=0,high=0;
 for(size_t i=0;i<scene.pos.size();++i){
    if(scene.source[i]==arcadeTargetFirst+1||scene.source[i]==arcadeTargetFirst+2)
        near=std::min(near,scene.pos[i].x-scene.pos[i].w);
    stock+=scene.source[i]==arcadeStockId;
    high+=scene.source[i]==arcadeTargetFirst&&scene.pos[i].y>.70f;
 }
 require(scene.pos.size()==27396&&scene.links.size()==175368&&stock==5000&&high==7722,"exact existing physical Cantilever stock");
 require(near-(dominoLine+profile(Rig::HeavyRam).radius)>.10f,"painted strike-line centre plus sphere radius clears initial receiver geometry");
 // Real initial scene data through the unchanged production observer.
 std::vector<ParticleSample> samples;
 for(size_t i=0;i<scene.pos.size();++i){const auto p=scene.pos[i];samples.push_back({uint32_t(i+1),{p.x,p.y,p.z},{},p.w,scene.phase[i]&255u,scene.source[i]});}
 std::vector<uint32_t> bits((scene.links.size()+31)/32);
 ArcadeScore ar;ar.reset(scene,true);Driver driver;driver.chooseRig(Rig::HeavyRam);
 DominoJob job;job.begin();ar.observe(scene,samples,bits,.1f);job.observe(scene,ar,samples,driver,6,0);
 require(job.result==DominoResult::Active&&!job.evidence.first[0]&&!job.evidence.peakFallen,"initial real intact scene cannot earn a clear");
 std::ifstream in(argv[1]);require(bool(in),"open archive report");
 std::string line;unsigned reports=0;
 while(std::getline(in,line)){
    unsigned arm=0,grains=0,links=0,broken[3]{},moving=0;float end=0,ms=0;
    DominoEvidence e;
    if(std::sscanf(line.c_str(),"arm %u grains %u links %u breaks %u,%u,%u fallen %u first %u,%u,%u clearance %f moving %u x %f stock %u bad %u wall_ms %f",
       &arm,&grains,&links,&broken[0],&broken[1],&broken[2],&e.peakFallen,&e.first[0],&e.first[1],&e.first[2],&e.clearance,&moving,&end,&e.stock,&e.bad,&ms)!=16)continue;
    require(grains==scene.pos.size()&&links==scene.links.size()&&arm==reports,"actual report identical stock in three arms");
    // Driver is particle-independent on this arena; reproduce exact recorded
    // input schedule through production Driver::step, with no GPU/synthetic collisions.
    Driver d;d.chooseRig(Rig::HeavyRam);SimParams p;e.maxX=d.position.x;float strikeAtTowerFirst=d.position.x;
    for(unsigned t=0;t<270;++t){
        const bool drive=arm&&t>=60&&t<155;
        const bool forward=drive&&t<112&&d.position.x<-.52f;
        const bool reverse=drive&&t>=130;
        d.step(p,forward?1.f:reverse?-1.f:0,0,!(forward||reverse),1.f/60,scene.substeps);
        e.maxX=std::max(e.maxX,d.position.x);
        if(t+1==e.first[0])strikeAtTowerFirst=e.maxX;
    }
    e.x=d.position.x;e.speed=std::hypot(d.velocity.x,d.velocity.z);
    require(std::abs(e.x-end)<.00001f,"exact native logged final ram position reproduced on host");
    require(e.maxX<=dominoLine&&e.clearance>0&&e.stock==5000&&!e.bad,"real report no sampled tray contact, safe zone and stock preserved");
    const bool complete=dominoCompleted(e);
    require(complete==(arm==1),"only actual released-tower native arm qualifies, idle/held controls refuse");
    if(complete){require(broken[0]>=dominoBreakGoal&&broken[1]>=dominoBreakGoal&&broken[2]>=dominoBreakGoal,"actual native fractures across all three targets");require(strikeAtTowerFirst>=dominoStrikeReach,"actual replay reached strike bay by first measured tower fracture");}
    std::cout<<"Domino retained native arm "<<arm<<" first "<<e.first[0]<<","<<e.first[1]<<","<<e.first[2]<<" fallen "<<e.peakFallen<<" max ram x "<<e.maxX<<" x at tower receipt "<<strikeAtTowerFirst<<" sampled tray clearance "<<e.clearance<<" final x "<<e.x<<" speed "<<e.speed<<" eligible "<<complete<<"\n";
    ++reports;
 }
 require(reports==3,"all three native arms accounted");
 // Real over-drive inputs on the unchanged driver, no mocked positions:
 // crossing the marked line refuses this optional job, not physical motion.
 job.reset();Driver d;d.chooseRig(Rig::HeavyRam);SimParams p;
 for(unsigned t=0;t<120&&job.result==DominoResult::Active;++t){
    d.step(p,1,0,false,1.f/60,scene.substeps);job.drive(d.position,d.velocity,d.elapsed);
 }
 require(job.result==DominoResult::Intervened&&d.position.x>dominoLine,"actual excessive ram travel refused");
 job.reset();d.chooseRig(Rig::HeavyRam);d.elapsed=0;
 for(unsigned t=0;t<930&&job.result==DominoResult::Active;++t){
    d.step(p,0,0,true,1.f/60,scene.substeps);job.drive(d.position,d.velocity,d.elapsed);
 }
 require(job.result==DominoResult::Expired,"actual idle driver expires");
 job.reset();require(job.active&&job.result==DominoResult::Active&&!job.evidence.first[0],"retry clears objective");
 job.cancel();require(!job.active,"ordinary mode clear");
 std::cout<<"Domino host report PASS; exact prior CUDA evidence, new live observer/graphics pending\n";
 return 0;
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
