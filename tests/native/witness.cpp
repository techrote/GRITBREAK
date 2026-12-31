#include "gritbreak.h"
#include <algorithm>
#include <iostream>
#include <vector>
using namespace gritbreak;
int main() {
    Scene s=sluiceVault(); Sim sim; sim.load(s,true);
    Driver d;
    d.cargoCount=std::count(s.source.begin(),s.source.end(),cargoId);
    SimParams p; p.boxMin=s.boxMin;p.boxMax=s.boxMax;
    std::copy(std::begin(s.mat),std::end(s.mat),std::begin(p.mat));
    p.dt=1.f/60/s.substeps;
    std::vector<ParticleSample> samples;
    auto obs=[&](float dt) { sim.snapshot(samples); d.observe(samples,dt,sim.stats().brokenLinks); };
    auto step=[&](float x,float z,bool brake) { d.step(p,x,z,brake,1.f/60,s.substeps);sim.step(p,s.substeps); };
    obs(0);
    std::cout<<"starting cargo "<<d.cargoCount<<" x="<<d.cargo.x<<"\n";
    for(int t=0;t<750 && d.result==Result::Playing;t++){
        float target=.90f;
        float x=t<60?0: t<350?std::clamp((target-d.position.x)*3.f,-.24f,.24f):t<410?-.5f:0;
        bool brake=t<60||(t>=410)||(t<350&&t>=60&&fabsf(target-d.position.x)<.018f);
        step(x,0,brake);
        if(t%6==0){obs(.1f);}
        if(t%24==0 || d.result!=Result::Playing)std::cout<<"tick="<<t<<" ram="<<d.position.x<<" cargo="<<d.cargo.x<<","<<d.cargo.y<<","<<d.cargo.z<<" breaks="<<d.breaks<<" dwell="<<d.dwell<<" bad="<<sim.stats().badParticles<<std::endl;
    }
    std::cout<<"result="<<int(d.result)<<std::endl;
    sim.reset(); sim.snapshot(samples); unsigned count=0; double x=0; for(auto&g:samples)if(g.source==cargoId){count++;x+=g.position.x;}
    std::cout<<"reset cargo "<<count<<" x="<<x/count<<"\n";
}


