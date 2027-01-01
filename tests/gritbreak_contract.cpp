// GPL-3.0-only. CPU checks for authored geometry and game rules, not GPU physics.
#include "gritbreak.h"
#include "gritbreak_replay.h"
#include "gritbreak_workshop.h"
#include "gritbreak_tour.h"
#include "gritbreak_salvage.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <fstream>
#include <sstream>

using namespace gritbreak;
static void require(bool ok,const char* why) {
    if (!ok) { std::cerr << why << '\n'; std::exit(1); }
}
static void groupCloneCheck() {
    ArenaSpec a;a.seed=73;a.contract={1,1,2,50,20,0};
    a.solids={{0,1,1,65,10,6,-20,4,6,4},{0,2,0,80,10,19,-20,4,4,4},
              {1,1,1,80,90,10,25,5,10,5},{-1,3,2,100,20,2,-64,12,2,2}};
    a.stock={{100,-30,0,-25,-10,-5}};
    ArenaWorkshop edit(a);edit.row=2;
    const auto before=edit.preview;
    auto encode=[](const ArenaSpec& s){std::ostringstream out;writeArena(out,s);return out.str();};
    const auto original=encode(a);
    require(!edit.duplicateGroup()&&edit.undoCount()==0&&encode(edit.draft)==original,"group clone requires explicit G scope");
    require(edit.toggleGroupMove()&&edit.duplicateGroup(),"complete assembly cloned into vacant tag");
    require(edit.draft.solids.size()==a.solids.size()+2&&edit.undoCount()==1&&edit.redoCount()==0,"one atomic history entry for two clones");
    require(edit.row==a.solids.size()+2&&edit.movementRows()==std::vector<size_t>{5,6}&&edit.groupMoving(),"selected copied member and independent group scope");
    const auto& c=edit.draft.solids[4];const auto& d=edit.draft.solids[5];
    require(c.target==2&&d.target==2&&c.x==20&&d.x==20&&c.z==-20&&d.z==-20,"nearest legal grid offset independent tag; 5cm and diagonal overlaps excluded");
    require(c.y==a.solids[0].y&&d.y==a.solids[1].y&&c.material==1&&d.material==2&&c.support==1&&d.support==0&&c.seam==65&&d.seam==80&&c.nx==4&&c.ny==6&&c.nz==4&&d.nx==4&&d.ny==4&&d.nz==4,"full heterogeneous assembly descriptors retained");
    require(edit.draft.contract==a.contract&&edit.draft.stock.size()==1&&edit.draft.stock.front().count==100,"contract and finite stock unchanged");
    const auto cloned=edit.preview;
    constexpr size_t cells=4*6*4+4*4*4;
    require(cloned.pos.size()==before.pos.size()+cells,"actual native cells added only for cloned assembly");
    const size_t originalSolids=before.pos.size()-100;
    auto eq=[](auto v,auto w){return v.x==w.x&&v.y==w.y&&v.z==w.z&&v.w==w.w;};
    for(size_t i=0;i<originalSolids;++i)require(eq(before.pos[i],cloned.pos[i])&&before.phase[i]==cloned.phase[i]&&before.source[i]==cloned.source[i],"old solid exact native coordinates and identities");
    for(size_t i=0;i<cells;++i){
        const auto v=before.pos[i],w=cloned.pos[originalSolids+i];
        require(std::abs(w.x-v.x-.10f)<1e-6f&&w.y==v.y&&w.z==v.z&&w.w==v.w&&(before.phase[i]&0xffffu)==(cloned.phase[originalSolids+i]&0xffffu)&&cloned.source[originalSolids+i]==arcadeTargetFirst+2,"actual new cell positions, phases, fresh source ID");
    }
    for(size_t i=0;i<100;++i){const auto q=cloned.pos[originalSolids+cells+i];require(cloned.source[originalSolids+cells+i]==arcadeStockId&&q.x>=-.30f&&q.x<=-.10f&&q.z>=-.25f&&q.z<=-.05f,"finite original stock parcel remains in authored bounds");}
    ArcadeScore score;score.reset(cloned,false,false,false,edit.draft.contract);
    require(score.totalBonds[0]>0&&score.totalBonds[0]==score.totalBonds[2]&&score.targetGrains[0]==score.targetGrains[2],"clone opens distinct actual eligible fracture group with matching lattice census");
    const auto saved=encode(edit.draft);
    std::istringstream in(saved);const auto reopened=authoredArena(readArena(in));
    require(reopened.pos.size()==cloned.pos.size()&&reopened.phase==cloned.phase&&reopened.source==cloned.source&&reopened.links.size()==cloned.links.size(),"cloned recipe exact native census reopen");
    for(size_t i=0;i<cloned.pos.size();++i)require(eq(reopened.pos[i],cloned.pos[i]),"saved native cell exact reopen");
    require(!edit.duplicateGroup()&&edit.undoCount()==1&&encode(edit.draft)==saved,"no free tag refusal preserves staged data");
    require(edit.undo()&&encode(edit.draft)==original&&edit.row==2&&edit.redoCount()==1,"undo whole group as transaction");
    require(edit.redo()&&encode(edit.draft)==saved&&edit.row==6,"redo restores exact independent assembly");
    require(edit.nudge(0,0,10)&&edit.draft.solids[0].z==-20&&edit.draft.solids[1].z==-20&&edit.draft.solids[4].z==-10&&edit.draft.solids[5].z==-10,"new group's future movement does not affect original");
    std::cout<<"Workshop independent assembly clone PASS: "<<before.pos.size()<<" -> "<<cloned.pos.size()<<" grains, "<<before.links.size()<<" -> "<<cloned.links.size()<<" bonds, 100 retained loose grains, fresh target 3\n";
}
static void workshopBudgetCheck(){
    std::ifstream f("examples/gritbreak/switchyard.arena");
    require(bool(f),"Switchyard available for actual start census");
    ArenaWorkshop w(readArena(f));
    const auto orig=w.draft;
    const auto before=w.preview;
    w.row=2;w.field=5;
    w.openContractBudget();require(bool(w.contractBudget),"open read-only budget");
    const auto b=*w.contractBudget;
    ArcadeScore score;score.reset(before,false,false,false,orig.contract);
    require(b.custom&&b.protectedIndex==2&&b.bonds==score.totalBonds&&b.movable==score.targetGrains&&b.eligibleBonds==score.total&&b.requiredBonds==score.required,"exact live score reset census");
    require(b.eligibleGroups==2&&b.eligibleMovable==b.movable[0]+b.movable[1]&&b.requiredGroups==2&&b.requiredMoved==100&&b.seconds==60&&b.looseStock==4200&&b.feasible,"protected group excluded, authored time/groups and counted stock");
    // Independent native census from actual source/pin and material eligibility.
    std::array<unsigned,3> movable{},links{};
    for(size_t i=0;i<before.pos.size();++i)if(before.source[i]>=arcadeTargetFirst&&before.source[i]<arcadeTargetFirst+3&&!(before.phase[i]&kFlagPinned))++movable[before.source[i]-arcadeTargetFirst];
    for(const auto& l:before.links){const auto tag=before.source[l.a];if(tag>=arcadeTargetFirst&&tag<arcadeTargetFirst+3&&before.source[l.b]==tag&&before.mat[l.material].linkBreak>0&&!((before.phase[l.a]&kFlagPinned)&&(before.phase[l.b]&kFlagPinned)))++links[tag-arcadeTargetFirst];}
    require(movable==b.movable&&links==b.bonds,"independent native position and link census");
    require(b.protectedBondLoss==(links[2]+19)/20&&b.protectedMoveLoss==(movable[2]+9)/10&&b.requiredBonds==((links[0]+links[1])*12+99)/100,"independent exact rounded failure and required thresholds");
    w.closeContractBudget();
    require(!w.contractBudget&&w.row==2&&w.field==5&&w.undoCount()==0&&w.redoCount()==0&&w.preview.pos.size()==before.pos.size(),"close preserves exact editor selection/history");
    std::ostringstream a,z;writeArena(a,orig);writeArena(z,w.draft);require(a.str()==z.str(),"inspection never changes recipe");
    auto standard=orig.contract;standard.enabled=0;
    auto s=workshopContractBudget(before,standard);require(!s.custom&&s.protectedIndex==-1&&s.eligibleGroups==3&&s.eligibleBonds==links[0]+links[1]+links[2]&&s.requiredBonds==(s.eligibleBonds*24+99)/100&&s.requiredMoved==100&&s.seconds==90&&s.protectedBondLoss==0,"standard timed optional thresholds ignore inactive custom guard");
    auto impossible=orig.contract;impossible.groups=3;auto bad=workshopContractBudget(before,impossible);
    require(!bad.feasible&&bad.requiredGroups==3&&bad.eligibleGroups==2,"warning uses actual available independent groups");
    auto tooMany=orig.contract;tooMany.displaced=60000;require(!workshopContractBudget(before,tooMany).feasible,"impossible moved upper bound warning");
    // Explicit contract change, undo and reopen recompute from fresh preview.
    auto changed=w.draft;changed.contract.percent=20;
    require(w.replace(changed),"ordinary staged contract edit");
    w.openContractBudget();require(w.contractBudget->requiredBonds==(b.eligibleBonds*20+99)/100,"changed requirement visible");w.closeContractBudget();
    require(w.undo(),"ordinary history untouched by inspection");
    w.openContractBudget();require(w.contractBudget->requiredBonds==b.requiredBonds,"undo visible in reopened inspector");w.closeContractBudget();
    std::cout<<"Workshop contract census PASS: "<<b.requiredBonds<<"/"<<b.eligibleBonds<<" bonds, "<<b.requiredMoved<<"/"<<b.eligibleMovable<<" movable, protected loss "<<b.protectedBondLoss<<" bonds or "<<b.protectedMoveLoss<<" grains, "<<b.looseStock<<" loose stock\n";
}
static void firstShiftCheck(){
    ContractTour t; ArcadeScore score;
    require(!firstShiftBrief(t,1,score,true,0).visible(),"legacy remains outside shift");
    t.begin();
    const Scene press=pressHall();score.reset(press,false);
    auto b=firstShiftBrief(t,14,score,true,0);
    require(b.state==ShiftState::Ready&&b.stage==1&&b.banked==0&&b.press&&b.remaining==arcadeDuration,"first shift paused press brief");
    require(b.goals[0].required==score.required&&b.goals[1].required==2&&b.goals[2].required==100&&!b.goals[0].met(),"actual press goal numbers");
    require(!t.accept(14,score,1)&&!firstShiftBrief(t,4,score,false,1).visible(),"no fake stage bank/wrong room");
    std::vector<ParticleSample> sample;
    for(size_t i=0;i<press.pos.size();++i){const auto q=press.pos[i];sample.push_back({uint32_t(i+1),{q.x,q.y,q.z},{},q.w,press.phase[i]&255u,press.source[i]});}
    std::vector<uint32_t> bits((press.links.size()+31)/32);
    auto hit=[&](unsigned group,unsigned limit){
        const auto tag=arcadeTargetFirst+group;unsigned count=0;
        for(size_t i=0;i<press.links.size()&&count<limit;++i){
            const auto& l=press.links[i];
            if(press.source[l.a]==tag&&press.source[l.b]==tag&&press.mat[l.material].linkBreak>0&&
               !((press.phase[l.a]&kFlagPinned)&&(press.phase[l.b]&kFlagPinned))){
                bits[i/32]|=(1u<<(i%32));++count;
            }
        }
        return count;
    };
    require(hit(0,1)==1,"actual eligible first beam link");
    score.observe(press,sample,bits,1);
    b=firstShiftBrief(t,14,score,false,1);
    require(b.state==ShiftState::Working&&b.next==ShiftNext::TouchGroups&&b.goals[1].current==1&&!b.goals[1].met()&&b.remaining==89,"actual first target feedback");
    b=firstShiftBrief(t,14,score,true,1);
    require(b.state==ShiftState::Paused&&b.next==ShiftNext::Resume,"pause preserves gate identity");
    require(hit(1,1)==1,"actual second beam link");
    score.observe(press,sample,bits,2);
    b=firstShiftBrief(t,14,score,false,2);
    require(b.next==ShiftNext::Fracture&&b.goals[1].met()&&!b.goals[0].met(),"actual two targets, fracture still incomplete");
    hit(0,score.totalBonds[0]);hit(1,score.totalBonds[1]);
    score.observe(press,sample,bits,3);
    b=firstShiftBrief(t,14,score,false,3);
    require(b.next==ShiftNext::Displace&&b.goals[0].met()&&!b.goals[2].met()&&!t.accept(14,score,3),"fracture alone cannot bank");
    unsigned moved=0;
    for(size_t i=0;i<sample.size()&&moved<100;++i)if(press.source[i]>=arcadeTargetFirst&&press.source[i]<arcadeTargetFirst+arcadeTargetCount&&!(press.phase[i]&kFlagPinned)){
        sample[i].position.y+=arcadeMovedDistance+.01f;++moved;
    }
    require(moved==100,"actual target identity displacement fixture");
    score.observe(press,sample,bits,4);
    b=firstShiftBrief(t,14,score,false,4);
    require(score.result==ArcadeResult::Cleared&&b.state==ShiftState::AwaitBank&&b.next==ShiftNext::Bank&&b.banked==0,"native observer clear, not yet banked");
    require(t.accept(14,score,4)&&!t.accept(14,score,4),"first stamp committed once");
    const Scene yard=arcadeYard();score.reset(yard,false);
    b=firstShiftBrief(t,4,score,true,0);
    require(b.stage==2&&!b.press&&b.banked==1&&b.seconds[0]==4&&b.goals[0].required==score.required&&b.goals[0].current==0,"fresh yard with press stamp retained");
    require(b.goals[0].required==42178&&b.goals[1].required==2&&b.goals[2].required==100,"exact authored yard goals");
    score.result=ArcadeResult::Expired;
    b=firstShiftBrief(t,4,score,false,90);
    require(b.state==ShiftState::Retry&&b.next==ShiftNext::Retry&&b.banked==1&&!t.accept(4,score,90),"expiry cannot bank and earlier stamp survives");
    score.reset(yard,false);
    score.broken=score.required;score.brokenBonds={score.required/2,score.required/2,0};score.movedGrains={100,0,0};
    b=firstShiftBrief(t,4,score,false,7);
    require(b.next==ShiftNext::Observe&&b.state==ShiftState::Working&&!t.accept(4,score,7),"HUD arithmetic cannot award native clear");
    score.result=ArcadeResult::Cleared;
    b=firstShiftBrief(t,4,score,false,7);
    require(b.state==ShiftState::AwaitBank&&b.banked==1,"real cleared-state presentation before final stamp");
    require(t.accept(4,score,7)&&!t.accept(4,score,7),"final bank once");
    b=firstShiftBrief(t,4,score,true,7);
    require(b.state==ShiftState::Complete&&b.next==ShiftNext::NewShift&&b.banked==2&&b.seconds[0]==4&&b.seconds[1]==7,"complete receipt exact accepted times");
    t.cancel();require(!firstShiftBrief(t,4,score,true,7).visible(),"ordinary sandbox mode unaffected");
    std::cout<<"First Shift contract presentation PASS: real authored press/yard goals, 20+ state and observer checks; no GPU\n";
}
int main(int argc,char** argv) {
    if(argc==2&&std::string_view(argv[1])=="--first-shift"){firstShiftCheck();return 0;}
    if(argc==2&&std::string_view(argv[1])=="--contract-budget"){workshopBudgetCheck();return 0;}
    workshopBudgetCheck();
    groupCloneCheck();
    if(argc==2&&std::string_view(argv[1])=="--group-clone")return 0;
    {
        SalvageJob j; ArcadeScore a; a.freeSmash=true;a.siloRecoveryEnabled=true;a.stock=22000;
        a.totalBonds[0]=1000;a.brokenBonds[0]=100;a.siloRecoveryCleared=true;a.siloRecovered=100;
        j.begin();j.observe(a,1,.5f,0,0);require(j.result==SalvageResult::Active,"recovered not withdrawn");
        j.observe(a,2,.6f,.2f,0);require(j.result==SalvageResult::Active,"withdrawn but moving");
        a.siloRecovered=99;j.observe(a,3,.6f,0,0);require(j.result==SalvageResult::Active,"badge alone insufficient");
        a.siloRecovered=100;a.brokenBonds[0]=99;j.observe(a,4,.6f,0,0);require(j.result==SalvageResult::Active,"gate threshold enforced");
        a.brokenBonds[0]=100;j.observe(a,5,.6f,0,0);require(j.result==SalvageResult::Cleared,"actual stock and stopped exit clear");
        j.observe(a,13,.6f,0,0);require(j.result==SalvageResult::Cleared,"terminal result stable");
        j.reset();j.observe(a,13,.6f,0,0);require(j.result==SalvageResult::Expired,"late clear refused");
        j.reset();j.observe(a,1,.6f,0,1);require(j.result==SalvageResult::Invalid,"bad native particles invalidate");
        j.cancel();require(!j.active,"exit clears job");
        std::cout<<"Silo salvage 9 checks passed\n";
    }
    {
        ContractTour t; ArcadeScore s;
        require(!t.accept(14,s,10),"inactive tour refuses");
        t.begin();require(t.room()==14&&t.completed==0,"tour starts Press");
        require(!t.accept(14,s,10),"active contract cannot bank");
        s.result=ArcadeResult::Cleared;s.freeSmash=true;
        require(!t.accept(14,s,10),"free-smash cannot bank");
        s.freeSmash=false;
        require(!t.accept(4,s,10)&&!t.accept(14,s,0)&&!t.accept(14,s,std::numeric_limits<float>::infinity()),"wrong room or invalid time refuses");
        require(t.accept(14,s,1.5f)&&t.room()==4&&t.completed==1,"first stage accepted once");
        require(!t.accept(14,s,1.5f)&&t.totalSeconds()==1.5f,"repeat cannot inflate");
        s.result=ArcadeResult::Expired;require(!t.accept(4,s,90),"expired contract cannot bank");
        s.result=ArcadeResult::Invalid;require(!t.accept(4,s,2),"invalid contract cannot bank");
        s.result=ArcadeResult::Cleared;require(t.accept(4,s,12.5f)&&t.finished()&&t.totalSeconds()==14.f,"second stage commits exact total");
        require(!t.accept(4,s,12.5f)&&t.totalSeconds()==14.f,"completed tour cannot duplicate");
        t.cancel();require(!t.active&&t.completed==0&&t.totalSeconds()==0,"exit clears only tour receipt");
        std::cout<<"Optional two-stage contract tour state passed\n";
    }
    {
        const Scene arena=isolationWorks(), repeat=isolationWorks();
        ArcadeScore score;score.reset(arena,false,false,true);
        require(arena.pos.size()==repeat.pos.size()&&arena.links.size()==repeat.links.size()&&arena.source==repeat.source,
                "isolation deterministic native topology");
        std::vector<ParticleSample> seed;
        std::array<std::vector<size_t>,3> links;
        for(size_t i=0;i<arena.pos.size();++i){
            const auto q=arena.pos[i]; const auto r=repeat.pos[i];
            require(q.x==r.x&&q.y==r.y&&q.z==r.z,"exact isolation seed");
            require(q.x-q.w>=bayMin.x-.002f&&q.x+q.w<=bayMax.x+.002f&&q.z-q.w>=bayMin.z-.002f&&q.z+q.w<=bayMax.z+.002f&&q.y-q.w>=-.002f&&q.y+q.w<=bayMax.y+.002f,"isolation native grains inside bay");
            seed.push_back({uint32_t(i+1),{q.x,q.y,q.z},{},q.w,arena.phase[i]&255u,arena.source[i]});
        }
        for(size_t i=0;i<arena.links.size();++i){
            const auto l=arena.links[i];const auto tag=arena.source[l.a];
            if(tag<arcadeTargetFirst||tag>=arcadeTargetFirst+3)continue;
            require(tag==arena.source[l.b],"independent isolation groups");
            if(arena.mat[l.material].linkBreak>0&&!((arena.phase[l.a]&kFlagPinned)&&(arena.phase[l.b]&kFlagPinned)))
                links[tag-arcadeTargetFirst].push_back(i);
        }
        for(size_t g=0;g<3;++g)require(links[g].size()==score.totalBonds[g]&&score.targetGrains[g]>1000,"substantial breakable targets/core");
        auto sample=seed;
        std::vector<uint32_t> broken((arena.links.size()+31)/32);
        auto hit=[&](unsigned group,unsigned n){
            for(unsigned i=0;i<n;++i){auto l=links[group][i];broken[l/32]|=1u<<(l%32);}
        };
        auto move=[&](unsigned group,unsigned n){
            for(auto& g:sample)if(n&&g.source==arcadeTargetFirst+group&&!(arena.phase[g.id-1]&kFlagPinned)){
                g.position.x=seed[g.id-1].position.x-.09f;--n;
            }
            require(n==0,"sufficient movable identities");
        };
        auto reset=[&](bool free=false){
            score.reset(arena,free,false,true);sample=seed;std::fill(broken.begin(),broken.end(),0u);
        };
        auto observe=[&](float t){score.observe(arena,sample,broken,t);};
        observe(0);require(score.result==ArcadeResult::Active&&score.stock==3400,"isolation idle/no fictitious score and stock conserved");
        hit(0,score.totalBonds[0]);move(0,100);observe(1);
        require(score.result==ArcadeResult::Active,"over-demolishing one flank cannot substitute for other");
        hit(1,chainThreshold(score.totalBonds[1]));observe(2);
        require(score.result==ArcadeResult::Active,"second flank must actually displace");
        move(1,50);observe(3);require(score.result==ArcadeResult::Cleared&&score.brokenBonds[2]==0,"two independently demolished flanks clear");
        reset();hit(0,chainThreshold(score.totalBonds[0]));hit(1,chainThreshold(score.totalBonds[1]));move(0,50);move(1,50);
        hit(2,isolationDamageLimit(score.totalBonds[2]));observe(1);
        require(score.result==ArcadeResult::Collateral&&!(score.chainGroups&4),"collateral beats simultaneous apparent success");
        reset();move(2,isolationMoveLimit(score.targetGrains[2]));observe(1);
        require(score.result==ArcadeResult::Collateral&&score.brokenBonds[2]==0,"intact core displacement is still failure");
        reset();hit(2,isolationDamageLimit(score.totalBonds[2])-1);move(2,isolationMoveLimit(score.targetGrains[2])-1);observe(1);
        require(score.result==ArcadeResult::Active,"strictly below both collateral thresholds remains active");
        observe(isolationDuration);require(score.result==ArcadeResult::Expired,"45 second deadline");
        reset(true);hit(2,score.totalBonds[2]);move(2,1000);observe(90);
        require(score.result==ArcadeResult::Active&&score.chainBonus==0&&!(score.chainGroups&4),"practice is unranked and can destroy core");
        reset();sample[0].id=sample[1].id;observe(1);
        require(score.result==ArcadeResult::Invalid,"invalid identity cannot award score");
        reset();require(score.result==ArcadeResult::Active&&score.broken==0&&score.chainBonus==0,"retry clears collateral state");
        std::cout<<"Isolation Works: "<<arena.pos.size()<<" native grains, "<<arena.links.size()<<" native links; host selective-demolition contracts passed\n";
    }
    std::ifstream fixture("examples/gritbreak/relay-yard.arena");
    require(bool(fixture),"editable fixture missing");
    const auto author=readArena(fixture);
    std::ostringstream saved;writeArena(saved,author);
    std::istringstream reopened(saved.str());
    const auto custom=authoredArena(author), customReopen=authoredArena(readArena(reopened));
    require(custom.pos.size()==customReopen.pos.size()&&custom.source==customReopen.source&&custom.phase==customReopen.phase&&custom.groupStart==customReopen.groupStart,"authored arena roundtrip identity");
    for(size_t i=0;i<custom.pos.size();++i){
        auto p=custom.pos[i],q=customReopen.pos[i];
        require(p.x==q.x&&p.y==q.y&&p.z==q.z&&p.w==q.w,"authored positions must roundtrip");
        require(p.x-p.w>=bayMin.x-.0001f&&p.x+p.w<=bayMax.x+.0001f&&p.y-p.w>=-.001f&&p.y+p.w<=bayMax.y+.0001f&&p.z-p.w>=bayMin.z-.0001f&&p.z+p.w<=bayMax.z+.0001f,"custom original grains outside bay");
    }
    require(std::count(custom.source.begin(),custom.source.end(),arcadeStockId)==3400,"exact authored finite stock");
    require(custom.links.size()==customReopen.links.size(),"custom link count drift");
    for(size_t i=0;i<custom.links.size();++i){const auto l=custom.links[i],r=customReopen.links[i];
        require(l.a==r.a&&l.b==r.b&&l.rest==r.rest&&l.material==r.material&&l.weaker==r.weaker,"custom links must roundtrip");
        require(custom.source[l.a]==custom.source[l.b],"independent authored solids cannot link by proximity");
    }
    ArcadeScore customScore;customScore.reset(custom,false);
    require(customScore.totalBonds[0]>0&&customScore.totalBonds[1]>0&&customScore.totalBonds[2]>0&&customScore.broken==0,"custom contract actual target denominators");
    {
        // v1 remains byte-canonical; v2 contract settings are source-only
        // authoring data and must not modify native geometry or stock.
        ArenaWorkshop rules(author);
        require(saved.str().starts_with("GRITARENA 1\n")&&rules.fields()==7,"v1 canonical and staged world fields");
        rules.field=1;require(rules.change(1)&&rules.draft.contract.enabled==1,"enable authored timed contract");
        rules.field=2;require(rules.change(-19),"author 5 percent");
        rules.field=3;require(rules.change(1),"author three distinct groups");
        rules.field=4;require(rules.change(15),"author 250 displaced original target grains");
        rules.field=5;require(rules.change(-70),"author 20 second limit");
        const auto authored=rules.draft.contract;
        require(authored==ArenaContract{1,5,3,250,20},"exact staged custom rules");
        require(rules.preview.pos.size()==custom.pos.size()&&rules.preview.source==custom.source&&
                rules.preview.links.size()==custom.links.size(),"authoring rules preserve native stock and topology");
        require(!rules.change(-20)&&rules.draft.contract==authored&&rules.undoCount()==5,"out-of-range time refused without history");
        require(rules.undo()&&rules.draft.contract.seconds==90&&rules.redo()&&rules.draft.contract==authored,
                "contract settings undo and redo together with authoring data");
        std::ostringstream file;rules.exportTo(file);
        require(file.str().starts_with("GRITARENA 2\nseed 73\ncontract 1 5 3 250 20\n"),"explicit canonical v2 rule line");
        std::istringstream reopen(file.str());
        auto rebuilt=readArena(reopen);const auto scene=authoredArena(rebuilt);
        require(rebuilt.contract==authored&&scene.source==custom.source&&scene.links.size()==custom.links.size(),"v2 reload exact contract and finite native stock");
        for(size_t i=0;i<scene.pos.size();++i){
            const auto q=scene.pos[i],r=custom.pos[i];require(q.x==r.x&&q.y==r.y&&q.z==r.z&&q.w==r.w,"rules do not regenerate different seed geometry");
        }
        auto invalidRule=[&](std::string line){
            auto raw=file.str();const auto start=raw.find("contract ");const auto end=raw.find('\n',start);
            raw.replace(start,end-start+1,line);std::istringstream input(raw);
            try{(void)readArena(input);return false;}catch(const std::runtime_error&){return true;}
        };
        require(invalidRule("")&&invalidRule("contract 1 5 3 250 20\ncontract 1 5 3 250 20\n")&&
                invalidRule("contract 1 0 3 250 20\n")&&invalidRule("contract 1 5 3 60000 20\n")&&
                invalidRule("contract 1 5 4 250 20\n")&&invalidRule("contract 1 5 3 250 301\n"),
                "malformed or unattainable version-2 contracts refused");
        auto missingGroup=rebuilt;for(auto& o:missingGroup.solids)if(o.target==2)o.target=1;
        bool refused=false;try{(void)authoredArena(missingGroup);}catch(const std::runtime_error&){refused=true;}
        require(refused,"three groups cannot be required on two-group native seed");
        std::vector<ParticleSample> sample;
        for(size_t i=0;i<scene.pos.size();++i){const auto q=scene.pos[i];sample.push_back({uint32_t(i+1),{q.x,q.y,q.z},{},q.w,scene.phase[i]&255u,scene.source[i]});}
        const auto seed=sample;std::vector<uint32_t> bits((scene.links.size()+31)/32);
        std::array<std::vector<size_t>,3> eligible;
        for(size_t i=0;i<scene.links.size();++i){
            const auto l=scene.links[i];const auto tag=scene.source[l.a];
            if(tag>=arcadeTargetFirst&&tag<arcadeTargetFirst+3&&tag==scene.source[l.b]&&scene.mat[l.material].linkBreak>0&&
               !((scene.phase[l.a]&kFlagPinned)&&(scene.phase[l.b]&kFlagPinned)))eligible[tag-arcadeTargetFirst].push_back(i);
        }
        auto breakN=[&](unsigned group,unsigned n){for(unsigned i=0;i<n;++i){auto b=eligible[group].at(i);bits[b/32]|=1u<<(b%32);}};
        auto displace=[&](unsigned n){for(auto& g:sample)if(n&&g.source==arcadeTargetFirst&&!(scene.phase[g.id-1]&kFlagPinned)){g.position.x=seed[g.id-1].position.x+.09f;--n;}require(!n,"enough real source particles");};
        ArcadeScore score;auto reset=[&](bool free=false){score.reset(scene,free,false,false,authored);sample=seed;std::fill(bits.begin(),bits.end(),0u);};
        auto tick=[&](float seconds){score.observe(scene,sample,bits,seconds);};
        reset();require(score.required==(score.total*5+99)/100&&score.contract==authored,"configured threshold and deadline reach score");
        tick(0);require(score.result==ArcadeResult::Active&&score.stock==3400,"idle no score and exact finite stock");
        breakN(0,score.required);breakN(1,1);displace(250);tick(1);
        require(score.result==ArcadeResult::Active,"fracture and movement cannot replace third group");
        breakN(2,1);sample=seed;displace(249);tick(2);
        require(score.result==ArcadeResult::Active,"249 displaced cannot satisfy authored 250 threshold");
        displace(250);tick(3);require(score.result==ArcadeResult::Cleared&&score.stock==3400,"authored all-group contract clears with exact original stock");
        reset();breakN(0,score.required);breakN(1,1);breakN(2,1);displace(250);tick(20);
        require(score.result==ArcadeResult::Expired,"simultaneous late clear refused at configured deadline");
        reset(true);breakN(0,score.required);breakN(1,1);breakN(2,1);displace(250);tick(30);
        require(score.result==ArcadeResult::Active&&score.stock==3400&&score.chainBonus==0,"free practice cannot award custom timed clear");
        reset();tick(0);require(score.result==ArcadeResult::Active&&score.broken==0&&score.stock==3400&&score.contract==authored,
                "retry preserves rules and native stock, clears score");
        std::cout<<"Authored contracts v2: exact rule roundtrip, native seed and finite stock, timed positive/negative, practice and reset passed\n";
        // A third real authored target may instead be designated for protection.
        auto selective=rebuilt;selective.contract={1,5,2,250,20,3};
        std::ifstream selectiveFixture("examples/gritbreak/selective-relay-yard.arena");
        require(bool(selectiveFixture),"shipped playable selective Relay recipe");
        const auto selectiveExample=readArena(selectiveFixture);
        require(selectiveExample.contract==ArenaContract{1,1,2,50,20,3},"explicit example contract");
        const auto selectiveScene=authoredArena(selectiveExample);
        require(selectiveScene.source==scene.source&&selectiveScene.links.size()==scene.links.size(),
                "protected role does not change real native geometry or stock");
        for(size_t i=0;i<scene.pos.size();++i){
            const auto q=scene.pos[i],r=selectiveScene.pos[i];
            require(q.x==r.x&&q.y==r.y&&q.z==r.z&&q.w==r.w,"protection never changes initial grain positions");
        }
        ArenaWorkshop selectiveWorkshop(selective);
        selectiveWorkshop.field=6;
        require(selectiveWorkshop.value(6)==3&&selectiveWorkshop.fieldName(6)==std::string("Protect (0=off,1-3)"),
                "selectable protected group setting");
        require(!selectiveWorkshop.change(1)&&selectiveWorkshop.undoCount()==0,"invalid protection cannot corrupt history");
        require(selectiveWorkshop.change(-1)&&selectiveWorkshop.draft.contract.protectedGroup==2&&
                selectiveWorkshop.undo()&&selectiveWorkshop.draft.contract.protectedGroup==3&&selectiveWorkshop.redo()&&
                selectiveWorkshop.draft.contract.protectedGroup==2&&selectiveWorkshop.undo(),"stage and exact reversible protected-role edit");
        std::ostringstream v3; selectiveWorkshop.exportTo(v3);
        require(v3.str().starts_with("GRITARENA 3\nseed 73\ncontract 1 5 2 250 20 3\n"),"canonical explicit version-3 file");
        std::istringstream v3in(v3.str());auto reopenedProtection=readArena(v3in);
        require(reopenedProtection.contract==selective.contract,"v3 reopens full contract");
        auto invalidV3=[&](const std::string& line){
            auto str=v3.str();auto from=str.find("contract ");auto to=str.find('\n',from);
            str.replace(from,to-from+1,line);std::istringstream input(str);
            try{(void)readArena(input);return false;}catch(const std::runtime_error&){return true;}
        };
        require(invalidV3("contract 1 5 2 250 20 0\n")&&invalidV3("contract 1 5 2 250 20 4\n")&&
                invalidV3("contract 1 5 2 250 20\n")&&invalidV3("contract 1 5 3 250 20 3\n"),
                "invalid or impossible protection profile refused");
        auto absent=selective;for(auto& o:absent.solids)if(o.target==2)o.target=1;
        refused=false;try{(void)authoredArena(absent);}catch(const std::runtime_error&){refused=true;}
        require(refused,"missing designated protected group refused");
        auto unprotect=selective;unprotect.contract.protectedGroup=0;
        std::ostringstream v2;writeArena(v2,unprotect);
        require(v2.str().starts_with("GRITARENA 2\nseed 73\ncontract 1 5 2 250 20\n"),
                "existing no-protection profiles retain canonical version 2");
        auto selectiveReset=[&](bool free=false){score.reset(scene,free,false,false,selective.contract);sample=seed;std::fill(bits.begin(),bits.end(),0u);};
        auto moveGroup=[&](unsigned group,unsigned n){
            for(auto& g:sample)if(n&&g.source==arcadeTargetFirst+group&&!(scene.phase[g.id-1]&kFlagPinned)){
                g.position.x=seed[g.id-1].position.x+.09f;--n;
            }
            require(!n,"enough real group grains");
        };
        selectiveReset();
        require(score.total==score.totalBonds[0]+score.totalBonds[1]&&score.protectedIndex()==2&&
                score.required==(score.total*5+99)/100,"protected bonds excluded from both numerator and denominator");
        const auto groupDamage=isolationDamageLimit(score.totalBonds[2]);
        const auto moveLimit=isolationMoveLimit(score.targetGrains[2]);
        require(groupDamage>1&&moveLimit>1,"fixture has meaningful physical protected limits");
        breakN(0,score.required);breakN(2,groupDamage-1);moveGroup(0,250);tick(1);
        require(score.result==ArcadeResult::Active&&score.broken==score.required&&score.brokenBonds[2]==groupDamage-1,
                "sub-limit collateral does not qualify a missing demolition group");
        breakN(1,1);tick(2);
        require(score.result==ArcadeResult::Cleared&&score.stock==3400,"selective contract clears with protected group below limits");
        selectiveReset();breakN(0,score.required);breakN(1,1);breakN(2,groupDamage);moveGroup(0,250);tick(1);
        require(score.result==ArcadeResult::Collateral,"simultaneous clearance and protected bond limit loses");
        selectiveReset();breakN(0,score.required);breakN(1,1);moveGroup(2,moveLimit);tick(1);
        require(score.result==ArcadeResult::Collateral&&score.displacedTargets()==0,"protected grain movement cannot earn points and triggers loss");
        selectiveReset();breakN(0,score.required);breakN(1,1);moveGroup(0,249);moveGroup(2,1);tick(1);
        require(score.result==ArcadeResult::Active&&score.displacedTargets()==249,"even sub-limit protected movement cannot satisfy demolition displacement");
        selectiveReset(true);breakN(2,score.totalBonds[2]);moveGroup(2,moveLimit);tick(25);
        require(score.result==ArcadeResult::Active&&score.broken==0&&score.displacedTargets()==0&&score.chainGroups==0&&score.chainBonus==0,
                "practice permits learning but protection never earns demolition or chain credit");
        selectiveReset();tick(0);
        require(score.result==ArcadeResult::Active&&score.broken==0&&score.stock==3400&&score.protectedIndex()==2,
                "retry restores original stock and protected role");
        std::cout<<"Authored selective v3 contracts: native geometry, parsing, undo, positive / collateral / practice controls passed\n";

    }
    // Actual workshop edits use the same native scene builder as gameplay.
    ArenaWorkshop workshop(workshopStarter());
    require(workshop.preview.pos.size()==custom.pos.size()&&workshop.preview.source==custom.source,"workshop starter equals shipped Relay Yard");
    workshop.selectRow(1);workshop.selectField(1);workshop.selectField(1);workshop.selectField(1);
    require(workshop.fieldName(3)==std::string("Seam %")&&workshop.change(5)&&workshop.value(3)==70,"workshop seam edit");
    require(workshop.preview.links.size()==custom.links.size(),"seam edit retains geometry");
    auto seamChanged=false;
    for(size_t i=0;i<custom.links.size();++i)seamChanged|=workshop.preview.links[i].weaker!=custom.links[i].weaker;
    require(seamChanged,"workshop seam changes native bond settings");
    auto initialCount=workshop.preview.pos.size();
    require(workshop.add(true)&&workshop.preview.pos.size()==initialCount+100,"new stock creates finite native grains");
    auto staged=workshop.draft;
    require(!workshop.change(1000)&&workshop.preview.pos.size()==initialCount+100&&workshop.draft.stock.back().count==100,"invalid edit leaves valid preview intact");
    std::ostringstream workshopSaved;workshop.exportTo(workshopSaved);
    require(workshop.change(1)&&workshop.preview.pos.size()==initialCount+200,"count edit changes native stock");
    std::istringstream workshopReopen(workshopSaved.str());
    require(workshop.import(workshopReopen)&&workshop.preview.pos.size()==initialCount+100,"workshop reopen restores saved edit");
    std::istringstream invalid("GRITARENA 2\nseed 1\nend\n");
    require(!workshop.import(invalid)&&workshop.preview.pos.size()==initialCount+100,"bad import does not touch staged scene");
    require(workshop.remove()&&workshop.preview.pos.size()==initialCount,"remove loose stock returns exact native count");
    require(workshop.add(false)&&workshop.preview.pos.size()==initialCount+4*5*4,"workshop adds actual native solid");
    require(workshop.remove()&&workshop.preview.pos.size()==initialCount,"removing solid is reversible");
    workshop.row=1;workshop.field=4;
    require(!workshop.change(-100)&&workshop.draft.solids[0].x==staged.solids[0].x,"obstructed spawn edit is transactional");
    // History rebuilds exact real Scene data, rather than restoring just label/count.
    auto identicalScene=[](const Scene& a,const Scene& b){
        if(a.pos.size()!=b.pos.size()||a.source!=b.source||a.phase!=b.phase||
            a.groupStart!=b.groupStart||a.links.size()!=b.links.size())return false;
        for(size_t n=0;n<a.pos.size();++n){const auto x=a.pos[n],y=b.pos[n];
            if(x.x!=y.x||x.y!=y.y||x.z!=y.z||x.w!=y.w)return false;}
        for(size_t n=0;n<a.links.size();++n){const auto x=a.links[n],y=b.links[n];
            if(x.a!=y.a||x.b!=y.b||x.rest!=y.rest||x.material!=y.material||x.weaker!=y.weaker)return false;}
        return true;
    };
    ArenaWorkshop history(workshopStarter());
    require(!history.undo()&&!history.redo()&&identicalScene(history.preview,custom),"empty history no change");
    history.row=1;history.field=3;
    require(history.change(5)&&history.undoCount()==1&&history.redoCount()==0,"history seam edit recorded");
    auto modified=history.preview;
    require(!identicalScene(modified,custom),"seam change is actual native bond difference");
    require(history.add(true)&&history.undoCount()==2,"history insertion recorded");
    const auto added=history.preview;
    require(history.undo()&&history.row==1&&history.field==3&&identicalScene(history.preview,modified),"undo stock insertion restores seam and selection exactly");
    require(history.undo()&&identicalScene(history.preview,custom)&&history.redoCount()==2,"undo seam restores exact original native scene");
    require(!history.change(1000)&&history.redoCount()==2&&history.undoCount()==0,"invalid edit preserves both histories");
    require(history.change(0)&&history.redoCount()==2&&history.undoCount()==0,"no-op edit preserves redo");
    require(history.redo()&&identicalScene(history.preview,modified)&&history.redoCount()==1,"redo seam exact");
    require(history.redo()&&identicalScene(history.preview,added)&&history.row==history.rows()-1,"redo insertion exact including selection");
    require(history.remove()&&identicalScene(history.preview,modified),"remove returns to prior real geometry");
    require(history.undo()&&identicalScene(history.preview,added),"undo removal restores unique finite stock");
    require(history.redo()&&identicalScene(history.preview,modified),"redo removal restores old native scene");
    const auto beforeInvalid=history.undoCount();
    std::istringstream badHistory("GRITARENA 2\nseed 1\nend\n");
    require(!history.import(badHistory)&&history.undoCount()==beforeInvalid&&identicalScene(history.preview,modified),"invalid import does not change history");
    std::istringstream goodHistory(saved.str());
    require(history.import(goodHistory)&&identicalScene(history.preview,custom),"valid import becomes staged edit");
    require(history.undo()&&identicalScene(history.preview,modified),"undo import restores previous geometry");
    require(history.redo()&&identicalScene(history.preview,custom),"redo import restores loaded geometry");
    require(history.undo(),"return to seam-edited state before divergent edit");
    history.row=1;history.field=3;
    require(history.change(1)&&history.redoCount()==0&&!history.redo(),"new successful divergent edit clears redo only");
    history.row=0;history.field=0;
    for(size_t n=0;n<ArenaWorkshop::historyLimit+2;n++)require(history.change(1),"bounded history seed edit");
    require(history.undoCount()==ArenaWorkshop::historyLimit,"bounded history no unlimited snapshots");
    for(size_t n=0;n<ArenaWorkshop::historyLimit;n++)require(history.undo(),"retained history reverses");
    require(!history.undo()&&history.redoCount()==ArenaWorkshop::historyLimit,"oldest evicted entry cannot be undone");
    // Group movement in the Workshop operates on all solids with the selected
    // source group, and neither stock nor fixed or other target groups.
    {
        auto scene=workshopStarter();
        scene.solids.push_back({0,1,0,65,-3,82,-20,4,5,4});
        ArenaWorkshop group(scene);
        const auto before=group.preview;
        const auto last=scene.solids.size();
        require(!group.toggleGroupMove()&&!group.groupMoving(),"group mode refuses seed row");
        group.row=last;group.field=5;
        require(group.toggleGroupMove()&&group.groupMoving()&&group.movementRows()==std::vector<size_t>{1,last},
            "target-group selection includes separate authored section");
        require(group.nudge(5,0,0)&&group.undoCount()==1&&group.draft.solids[0].x==scene.solids[0].x+5&&
            group.draft.solids[last-1].x==scene.solids[last-1].x+5,"group nudge moves both sections atomically");
        const auto changed=group.preview;
        const size_t firstCount=scene.solids[0].nx*scene.solids[0].ny*scene.solids[0].nz;
        const size_t upperCount=scene.solids.back().nx*scene.solids.back().ny*scene.solids.back().nz;
        const size_t upper=before.pos.size()-3400-upperCount;
        require(changed.pos.size()==before.pos.size()&&changed.links.size()==before.links.size()&&
            changed.phase==before.phase&&changed.source==before.source,"group movement preserves finite identities, stock and link counts");
        for(size_t i=0;i<before.pos.size();++i){
            const auto a=before.pos[i],b=changed.pos[i];
            const bool selected=i<firstCount||(i>=upper&&i<upper+upperCount);
            require(std::abs(b.x-a.x-(selected?.05f:0.f))<1e-5f&&b.y==a.y&&b.z==a.z&&b.w==a.w,
                "both selected sections move and every nonselected grain stays put");
        }
        require(group.undo()&&identicalScene(group.preview,before)&&group.redoCount()==1,
            "one undo restores whole group scene and keeps redo");
        // Upper selected object alone would be valid at x=-53,y=82. The lower
        // group member would enter the reserved starting lane. Refuse all.
        ArenaWorkshop lone(scene);lone.row=last;
        require(lone.nudge(-50,0,0),"negative control: upper section alone permits move");
        require(!group.nudge(-50,0,0)&&identicalScene(group.preview,before)&&!group.undoCount()&&group.redoCount()==1,
            "invalid move of one member rejects entire group without consuming redo");
        require(group.redo()&&identicalScene(group.preview,changed),"redo restores grouped placement exactly");
        require(group.nudge(0,0,0)&&group.undoCount()==1,"no-op group move does not allocate history");
        require(group.undo(),"return to original group positions");
        require(group.beginDrag(true,-.03f,.82f)&&group.movementRows()==std::vector<size_t>{1,last}&&
            group.dragTo(true,-.01f,.84f),"front drag moves entire target group");
        const auto ghost0=group.dragBounds(1),ghost1=group.dragBounds(last);
        require(std::abs(ghost0.x0-(group.bounds(1).x0+.02f))<.0001f&&
            std::abs(ghost1.y0-(group.bounds(last).y0+.02f))<.0001f&&
            identicalScene(group.preview,before)&&!group.undoCount()&&group.redoCount()==1,"all ghosts move, but native preview/history do not until release");
        require(group.finishDrag(true,-.01f,.84f)&&group.undoCount()==1&&!group.redoCount()&&
            group.draft.solids[0].x==scene.solids[0].x+2&&group.draft.solids[0].y==scene.solids[0].y+2&&
            group.draft.solids[last-1].x==scene.solids[last-1].x+2&&group.draft.solids[last-1].y==scene.solids[last-1].y+2,
            "pointer release makes one native group placement");
        std::ostringstream savedGroup;group.exportTo(savedGroup);
        std::istringstream reopened(savedGroup.str());
        require(identicalScene(authoredArena(readArena(reopened)),group.preview),"group translation save/reopen exact native geometry");
        require(group.undo()&&identicalScene(group.preview,before)&&group.redoCount()==1,"undo returns complete scene after group drag");
        group.row=4;require(!group.toggleGroupMove()&&!group.groupMoving()&&group.movementRows()==std::vector<size_t>{4},
            "fixed rails cannot activate target grouping");
        group.row=last;require(group.toggleGroupMove(),"reactivate target group");
        group.selectRow(1);require(!group.groupMoving(),"selecting stock exits target group movement");
        require(group.movementRows()==std::vector<size_t>{last+1},"stock remains single parcel");
        std::cout<<"Workshop target-group move: native grain positions, identity, atomic refusal, ghost, undo/redo and reopen passed\n";
    }
    // Rotating a selected multi-section group is one real lattice rebuild.
    {
        auto spec=workshopStarter();
        spec.contract={1,1,2,50,20,3};
        spec.solids[0]={0,1,1,65,30,80,-3,4,5,8};
        spec.solids.push_back({0,2,0,80,47,82,1,5,4,3});
        const auto last=spec.solids.size();
        ArenaWorkshop turn(spec);turn.row=1;turn.field=5;
        const auto before=turn.preview;
        require(turn.toggleGroupMove()&&turn.movementRows()==std::vector<size_t>{1,last},"group turn selects all matching solids");
        require(turn.quarterTurn()&&turn.undoCount()==1&&turn.row==1&&turn.field==5,"group turn is one history entry around active pivot");
        const auto& a=turn.draft.solids[0];const auto& b=turn.draft.solids[last-1];
        require(a.x==30&&a.y==80&&a.z==-3&&a.nx==8&&a.nz==4&&
                b.x==26&&b.y==82&&b.z==14&&b.nx==3&&b.nz==5,"pivot and separated member have exact quarter-turned centres and footprint");
        require(a.support==1&&a.seam==65&&b.support==0&&b.seam==80&&
                a.material==1&&b.material==2&&turn.draft.contract==spec.contract,
                "group turn preserves heterogeneous vertical support, material, seam and contract settings");
        const auto rotated=turn.preview;
        require(rotated.pos.size()==before.pos.size()&&rotated.source==before.source&&
                rotated.phase==before.phase&&rotated.links.size()==before.links.size(),
                "group turn keeps actual source stock, phases and bond count");
        // Check every rotated lattice cell against the independent 90-degree
        // point transform; non-group positions remain bit-identical.
        size_t offset=0;
        for(size_t n=0;n<spec.solids.size();++n){
            const auto o=spec.solids[n];
            const size_t cells=o.nx*o.ny*o.nz;
            if(o.target==0){
                for(int y=0;y<o.ny;++y)for(int z=0;z<o.nz;++z)for(int x=0;x<o.nx;++x){
                    const auto old=before.pos[offset+(y*o.nz+z)*o.nx+x];
                    const auto q=rotated.pos[offset+(y*o.nx+x)*o.nz+(o.nz-1-z)];
                    require(std::abs(q.x-(.30f-(old.z+.03f)))<1e-5f&&
                            std::abs(q.z-(-.03f+(old.x-.30f)))<1e-5f&&q.y==old.y&&q.w==old.w,
                            "rotated native cell positions follow the exact geometrical turn");
                }
            }else for(size_t i=offset;i<offset+cells;++i){
                const auto p=before.pos[i],q=rotated.pos[i];
                require(q.x==p.x&&q.y==p.y&&q.z==p.z&&q.w==p.w,"unselected solid is bit-identical");
            }
            offset+=cells;
        }
        for(size_t i=offset;i<before.pos.size();++i){
            const auto p=before.pos[i],q=rotated.pos[i];
            require(q.x==p.x&&q.y==p.y&&q.z==p.z&&q.w==p.w&&before.source[i]==arcadeStockId,
                    "every original loose-stock grain is unaffected");
        }
        std::ostringstream saved;turn.exportTo(saved);
        std::istringstream reopened(saved.str());
        require(identicalScene(authoredArena(readArena(reopened)),rotated),"rotated v3 recipe reopens exactly");
        require(turn.undo()&&identicalScene(turn.preview,before)&&turn.row==1&&turn.field==5&&
                turn.redo()&&identicalScene(turn.preview,rotated),"exact group turn undo and redo");
        require(turn.quarterTurn(true)&&identicalScene(turn.preview,before),"inverse group turn restores original native lattice");
        for(int n=0;n<4;++n)require(turn.quarterTurn(),"complete rotation has four legal steps");
        require(identicalScene(turn.preview,before),"four quarter turns restore exact native seed");
        // One independently harmless pivot turn versus collision in another member.
        auto blocked=spec;blocked.solids.push_back({1,2,0,100,26,82,14,2,3,2});
        ArenaWorkshop collision(blocked);collision.row=1;
        const auto blockedBefore=collision.preview;
        require(collision.quarterTurn()&&collision.undo(),"single-object turn is clear in matched obstruction case");
        require(collision.toggleGroupMove()&&!collision.quarterTurn()&&collision.status.find("overlapping")!=std::string::npos&&
                identicalScene(collision.preview,blockedBefore)&&!collision.undoCount()&&collision.redoCount()==1,
                "another member's collision rejects entire turn and preserves history");
        auto shoulder=spec;shoulder.solids[last-1].support=3;shoulder.solids[last-1].nz=6;
        ArenaWorkshop unsupported(shoulder);unsupported.row=1;
        const auto shoulderBefore=unsupported.preview;
        require(unsupported.toggleGroupMove()&&!unsupported.quarterTurn()&&
                unsupported.status.find("Z-shoulder")!=std::string::npos&&
                identicalScene(unsupported.preview,shoulderBefore)&&!unsupported.undoCount(),
                "directional Z shoulder cannot be silently reoriented by group turn");
        // Owner-facing recipe exercises a substantially larger grounded
        // construction, with both finite stock parcels and a protected core.
        std::ifstream fixture("examples/gritbreak/switchyard.arena");
        require(bool(fixture),"Switchyard authored recipe available");
        ArenaWorkshop switchyard(readArena(fixture));switchyard.row=1;
        const auto grounded=switchyard.preview;
        const auto targets=switchyard.draft.contract;
        require(switchyard.groupMoving()==false&&switchyard.toggleGroupMove()&&
                switchyard.movementRows()==std::vector<size_t>{1,2},"Switchyard starts with two independent sections in one target tag");
        for(int n=0;n<4;++n){
            require(switchyard.quarterTurn(),"Switchyard admits every orientation around the first member");
            const auto& rebuilt=switchyard.preview;
            require(rebuilt.pos.size()==grounded.pos.size()&&rebuilt.source==grounded.source&&
                    rebuilt.links.size()==grounded.links.size()&&switchyard.draft.contract==targets,
                    "grounded turn preserves native counts and authored challenge");
            require(std::count(rebuilt.source.begin(),rebuilt.source.end(),arcadeStockId)==4200,
                    "Switchyard retains both original stock parcels");
            std::ostringstream save;switchyard.exportTo(save);
            std::istringstream load(save.str());
            require(identicalScene(authoredArena(readArena(load)),rebuilt),"each Switchyard orientation saves and reopens exactly");
        }
        require(identicalScene(switchyard.preview,grounded),"grounded four-turn sequence restores exact native seed");
        std::cout<<"Workshop target-group quarter turns: native lattice, inverse, collision/shoulder refusals and v3 reopening passed; Switchyard "
                 <<grounded.pos.size()<<" grains, "<<grounded.links.size()<<" links, 4200 stock in all four orientations\n";
    }
    // Whole-object transforms are atomic descriptor edits, not live state edits.
    ArenaWorkshop transforms(workshopStarter());
    transforms.row=1;transforms.field=4;
    require(transforms.nudge(2,0,0)&&transforms.draft.solids[0].x==author.solids[0].x+2,
        "solid nudge translates centre in one edit");
    require(transforms.preview.pos.size()==custom.pos.size()&&transforms.preview.links.size()==custom.links.size()&&
        transforms.preview.source==custom.source&&transforms.preview.phase==custom.phase&&
        std::abs(transforms.preview.pos[0].x-custom.pos[0].x-.02f)<1e-5f,
        "solid nudge moves actual native grain positions without changing role/count");
    const auto solidMoved=transforms.preview;
    require(transforms.undo()&&identicalScene(transforms.preview,custom)&&transforms.row==1&&transforms.field==4,
        "solid nudge undo exact");
    require(!transforms.nudge(-100,0,0)&&transforms.redoCount()==1&&identicalScene(transforms.preview,custom),
        "obstructed move preserves redo and valid geometry");
    require(!transforms.nudge(std::numeric_limits<int>::max(),0,0)&&transforms.redoCount()==1,
        "out-of-range move rejected before integer addition");
    require(transforms.redo()&&identicalScene(transforms.preview,solidMoved),"solid nudge redo exact");
    require(transforms.undo(),"restore original before stock move");
    transforms.row=1+author.solids.size();transforms.field=2;
    const auto stockBefore=author.stock[0];
    require(transforms.nudge(2,3,-3),"stock translation in all axes");
    const auto stockMoved=transforms.draft.stock[0];
    require(stockMoved.x==stockBefore.x+2&&stockMoved.hiX==stockBefore.hiX+2&&
        stockMoved.z==stockBefore.z-3&&stockMoved.hiZ==stockBefore.hiZ-3&&stockMoved.y==stockBefore.y+3&&
        stockMoved.count==stockBefore.count,"both stock corners move and finite count/footprint remains");
    const auto stockMovedScene=transforms.preview;
    const size_t firstStock=custom.pos.size()-3400;
    require(stockMovedScene.pos.size()==custom.pos.size()&&stockMovedScene.source==custom.source&&
        std::abs(stockMovedScene.pos[firstStock].x-custom.pos[firstStock].x-.02f)<1e-5f&&
        std::abs(stockMovedScene.pos[firstStock].y-custom.pos[firstStock].y-.03f)<1e-5f&&
        std::abs(stockMovedScene.pos[firstStock].z-custom.pos[firstStock].z+.03f)<1e-5f,
        "stock nudge produces actual shifted native starting positions");
    require(transforms.undo()&&identicalScene(transforms.preview,custom)&&
        transforms.row==1+author.solids.size()&&transforms.field==2,"stock nudge exact undo and selection");
    require(transforms.redo()&&identicalScene(transforms.preview,stockMovedScene),"stock nudge exact redo");
    require(transforms.undo(),"restore original before duplication");
    transforms.row=1;transforms.field=3;const auto oldSolid=author.solids[0];
    require(transforms.duplicate()&&transforms.draft.solids.size()==author.solids.size()+1&&
        transforms.row==transforms.draft.solids.size()&&transforms.field==0,"clone selects appended actual solid");
    const auto clone=transforms.draft.solids.back();
    const auto clonedScene=transforms.preview;
    require(clone.target==oldSolid.target&&clone.material==oldSolid.material&&clone.support==oldSolid.support&&
        clone.seam==oldSolid.seam&&clone.nx==oldSolid.nx&&clone.ny==oldSolid.ny&&clone.nz==oldSolid.nz&&
        clone.y==oldSolid.y&&((clone.x-oldSolid.x)%5==0)&&((clone.z-oldSolid.z)%5==0)&&
        (clone.x!=oldSolid.x||clone.z!=oldSolid.z),"clone retains complete native authoring descriptor at legal offset");
    require(clonedScene.pos.size()==custom.pos.size()+size_t(oldSolid.nx*oldSolid.ny*oldSolid.nz)&&
        clonedScene.links.size()>custom.links.size(),"clone contributes actual grains and native bonds");
    require(transforms.undo()&&identicalScene(transforms.preview,custom)&&transforms.row==1&&transforms.field==3,
        "solid clone undo restores exact native scene and old selection");
    require(transforms.redo()&&identicalScene(transforms.preview,clonedScene)&&
        transforms.row==transforms.draft.solids.size(),"solid clone redo exact");
    require(transforms.undo(),"restore original before stock clone");
    require(transforms.add(true),"create small finite stock parcel");
    const auto smallStock=transforms.draft.stock.back();
    const auto beforeStockClone=transforms.preview;
    require(transforms.duplicate()&&transforms.row==transforms.rows()-1&&
        transforms.preview.pos.size()==beforeStockClone.pos.size()+size_t(smallStock.count)&&
        transforms.preview.links.size()==beforeStockClone.links.size(),"clone finite parcel adds exact count and no links");
    const auto cloneStock=transforms.draft.stock.back();const auto clonedStockScene=transforms.preview;
    require(cloneStock.count==smallStock.count&&cloneStock.y==smallStock.y&&
        cloneStock.hiX-cloneStock.x==smallStock.hiX-smallStock.x&&
        cloneStock.hiZ-cloneStock.z==smallStock.hiZ-smallStock.z,
        "stock clone preserves finite count and full footprint");
    require(transforms.undo()&&identicalScene(transforms.preview,beforeStockClone)&&
        transforms.redoCount()==1,"stock clone undo restores exact native scene");
    transforms.row=0;transforms.field=0;
    require(!transforms.nudge(1,0,0)&&!transforms.duplicate()&&transforms.redoCount()==1,
        "seed is not an object; refusal preserves redo");
    require(transforms.redo()&&identicalScene(transforms.preview,clonedStockScene),"stock clone redo exact");
    auto large=author;large.solids.push_back({0,1,0,65,0,70,0,130,5,60});
    ArenaWorkshop full(large);full.row=full.draft.solids.size();
    auto fullCount=full.preview.pos.size();
    require(!full.duplicate()&&full.preview.pos.size()==fullCount&&full.undoCount()==0&&full.redoCount()==0,
        "clone refuses actual grain budget without modifying staged source");
    std::cout<<"Workshop transforms: actual solid/stock nudge, clone, undo/redo and refusal contracts passed\n";
    {
    // Selection is orthographic and resolves overlap without a geometry/history change.
    ArenaWorkshop pick(workshopStarter());
    require(pick.selectAt(false,-.34f,-.06f)&&pick.row==1,"plan point selects first wall");
    require(!pick.selectAt(false,-1.25f,.54f)&&pick.row==1&&pick.undoCount()==0,"empty click preserves choice and history");
    // Add legal vertically separated copies for a genuinely overlapping top view.
    auto stacked=workshopStarter();stacked.solids[0].ny=5;stacked.solids[0].y=5;
    auto upper=stacked.solids[0];upper.y=70;stacked.solids.push_back(upper);
    ArenaWorkshop overlap(stacked);
    require(overlap.selectAt(false,-.34f,-.06f)&&overlap.row==1,"near projected wall first");
    require(overlap.selectAt(false,-.34f,-.06f)&&overlap.row==stacked.solids.size(),"overlap cycles to upper wall");
    require(overlap.selectAt(false,-.34f,-.06f)&&overlap.row==1&&overlap.undoCount()==0,"overlap wraps without edit");
    require(overlap.selectAt(true,-.34f,.70f)&&overlap.row==stacked.solids.size(),"front distinguishes heights");
    require(!pick.quarterTurn()&&pick.undoCount()==0&&identicalScene(pick.preview,custom),"overlapping rotation refuses");
    require(pick.nudge(0,55,0),"clear elevated authoring position");
    const auto raised=pick.preview;
    require(pick.quarterTurn()&&pick.draft.solids[0].nx==28&&pick.draft.solids[0].nz==5&&
        pick.preview.pos.size()==custom.pos.size()&&pick.preview.source==custom.source,"rotate changes solid footprint preserving count and role");
    const auto turned=pick.preview;
    require(pick.undo()&&identicalScene(pick.preview,raised)&&pick.redo()&&identicalScene(pick.preview,turned),"rotation exact undo redo");
    // A wide rail whose turned footprint protrudes the chamber must refuse.
    pick.row=4;require(!pick.quarterTurn()&&identicalScene(pick.preview,turned)&&pick.undoCount()==2,"invalid turn leaves history intact");
    auto stock=workshopStarter();stock.stock[1]={100,110,0,28,130,38};
    ArenaWorkshop parcel(stock);parcel.row=parcel.rows()-1;
    require(parcel.quarterTurn()&&parcel.draft.stock[1].x==115&&parcel.draft.stock[1].hiX==125&&
       parcel.draft.stock[1].z==23&&parcel.draft.stock[1].hiZ==43&&parcel.draft.stock[1].count==100,"finite non-square stock rotates around exact centre");
    auto odd=stock;odd.stock[1].hiX=131;ArenaWorkshop refused(odd);refused.row=refused.rows()-1;
    require(!refused.quarterTurn()&&!refused.undoCount(),"half-centimetre centre shift refused");
    std::cout<<"Workshop orthographic picking and footprint rotations passed\n";
    }
    {
    require(workshopCopyNumber(L"workshop-1.arena")==1&&workshopCopyNumber(L"workshop-10.arena")==10&&workshopCopyNumber(L"workshop-999.arena")==999,
        "numbered shelf names parsed precisely");
    for(const auto& name:{L"workshop-0.arena",L"workshop-03.arena",L"workshop-1000.arena",L"other.arena",L"workshop-2.arena.bak",L"workshop-3x.arena"})
        require(!workshopCopyNumber(name),"noncanonical shelf name excluded");
    ArenaWorkshop drag(workshopStarter());
    const auto initial=drag.preview;
    const auto before=drag.draft.stock[1];
    auto sameStock=[&](const ArenaStock& a,const ArenaStock& b){
        return a.count==b.count&&a.x==b.x&&a.y==b.y&&a.z==b.z&&a.hiX==b.hiX&&a.hiZ==b.hiZ;
    };
    require(drag.beginDrag(false,.72f,0.f)&&drag.row==6,"stock drag selects authored parcel");
    require(drag.dragTo(false,.74f,.02f)&&drag.dragTo(false,.77f,.04f)&&
        sameStock(drag.draft.stock[1],before)&&identicalScene(drag.preview,initial)&&drag.undoCount()==0,
        "mouse moves are preview only with no native build/history");
    const auto ghost=drag.dragBounds();
    require(std::abs(ghost.x0-(before.x+5)*.01f)<.0001f&&std::abs(ghost.z0-(before.z+4)*.01f)<.0001f,
        "both-view ghost uses centimetre translation");
    require(drag.finishDrag(false,.77f,.04f)&&drag.undoCount()==1&&!drag.drag&&
        drag.draft.stock[1].x==before.x+5&&drag.draft.stock[1].z==before.z+4&&
        drag.draft.stock[1].hiX==before.hiX+5&&drag.draft.stock[1].hiZ==before.hiZ+4&&
        drag.draft.stock[1].count==before.count&&drag.preview.pos.size()==initial.pos.size(),
        "release applies one real validated full parcel translation");
    const auto moved=drag.preview;const auto movedStock=drag.draft.stock[1];
    require(drag.undo()&&identicalScene(drag.preview,initial)&&drag.redoCount()==1,"one undo restores exact scene");
    require(drag.beginDrag(false,.72f,0.f)&&drag.finishDrag(false,.72f,0.f)&&drag.redoCount()==1&&
        !drag.undoCount(),"ordinary click preserves redo");
    require(drag.beginDrag(true,.40f,.26f)&&drag.dragTo(true,.40f,.36f),
        "front drag selects wall and proposes vertical move");
    drag.cancelDrag();
    require(!drag.drag&&identicalScene(drag.preview,initial)&&drag.redoCount()==1,"cancellation retains redo and native geometry");
    require(drag.beginDrag(false,.72f,0.f)&&!drag.finishDrag(true,.72f,0.f)&&drag.redoCount()==1,
        "cross-pane release cancels rather than remapping axes");
    require(drag.beginDrag(false,.72f,0.f)&&!drag.finishDrag(false,1.9f,0.f)&&
        identicalScene(drag.preview,initial)&&drag.redoCount()==1&&!drag.undoCount(),
        "out-of-bounds drag refuses without consuming redo or changing geometry");
    require(drag.redo()&&identicalScene(drag.preview,moved)&&sameStock(drag.draft.stock[1],movedStock),
        "redo deterministically restores dragged stock");
    require(drag.beginDrag(true,.40f,.26f)&&drag.finishDrag(true,.40f,.36f)&&
        drag.draft.solids[1].y==workshopStarter().solids[1].y+10&&drag.undoCount()==2,
        "front-height drag raises actual solid with one transaction");
    require(drag.undo()&&identicalScene(drag.preview,moved),"front drag undo native identity");
    std::cout<<"Workshop transactional pointer drag: preview, full finite stock and height, one edit, cancellation and refusal passed\n";
    }
    auto rejected=[](std::string str){try{std::istringstream in(str);readArena(in);return false;}catch(const std::runtime_error&){return true;}};
    require(rejected(saved.str()+"solid 0 1 1 65 2 2 2 2 2 2\n"),"post-end records rejected");
    require(rejected("GRITARENA 2\nseed 73\nend\n"),"unsupported schema rejected");
    auto overlap=author;overlap.solids[1]=overlap.solids[0];overlap.solids[1].target=1;
    bool bad=false;try{authoredArena(overlap);}catch(const std::runtime_error&){bad=true;}require(bad,"overlap rejected at direct construction");
    auto budget=author;budget.stock[0].count=30000;budget.stock[1].count=30000;
    bad=false;try{authoredArena(budget);}catch(const std::runtime_error&){bad=true;}require(bad,"oversized/overfilled stock rejected");
    auto moved=author;moved.solids[0].x+=3;
    const auto changed=authoredArena(moved);
    require(changed.pos[0].x!=custom.pos[0].x&&changed.source==custom.source,"editing coordinates changes only authored geometry identity");
    std::cout<<"Custom Relay Yard: "<<custom.pos.size()<<" native grains, "<<custom.links.size()<<" links, deterministic editable round trip; host contract passed\n";

    const auto press=pressHall();
    require(press.grips.size()==1&&press.grips[0].center.y==pressTop,"one native press grip");
    unsigned head=0,stock=0;std::array<unsigned,2> coupons{};
    for(size_t i=0;i<press.pos.size();++i){
        const auto tag=press.source[i];
        if(tag==pressHeadId){++head;require((press.phase[i]>>10&15)==1,"all head grains follow native grip");}
        else require((press.phase[i]>>10&15)==0,"press cannot grip targets or stock");
        if(tag==arcadeStockId)++stock;
        if(tag>=arcadeTargetFirst&&tag<arcadeTargetFirst+2)++coupons[tag-arcadeTargetFirst];
    }
    require(head==2448&&stock==2400&&coupons[0]==2880&&coupons[1]==2880,"authored independent finite press stock");
    for(auto l:press.links)require(press.source[l.a]==press.source[l.b],"no press-to-target links; actual contact only");
    require(pressHeight(pressTop,1,.2f)==pressTop&&pressHeight(pressBottom,-1,.2f)==pressBottom&&pressHeight(pressTop,0,.2f)==pressTop,"bounded stroke and idle hold");
    ArcadeScore ps;ps.reset(press,false);
    require(ps.totalBonds[0]>0&&ps.totalBonds[1]>0&&ps.totalBonds[2]==0,"grip hardware does not score");
    std::cout<<"Press Hall: "<<press.pos.size()<<" native grains, "<<press.links.size()<<" links; host contract passed\n";

    const auto tower=cantileverHall(), heldTower=cantileverHall(true);
    require(tower.pos.size()==heldTower.pos.size()&&tower.pos.size()==27396&&tower.links.size()==175368&&tower.source==heldTower.source&&tower.groupStart==heldTower.groupStart,"cantilever exact geometry and identity");
    unsigned changedPins=0,stockTower=0;std::array<unsigned,3> targetTower{};
    for(size_t i=0;i<tower.pos.size();++i){
        const auto& a=tower.pos[i];const auto& b=heldTower.pos[i];const auto tag=tower.source[i];
        require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"held control cannot move starting geometry");
        if(tower.phase[i]!=heldTower.phase[i]){
            require(tag==arcadeTargetFirst&&((tower.phase[i]^heldTower.phase[i])==kFlagPinned),"only tower pins may differ");
            ++changedPins;
        }
        if(tag>=arcadeTargetFirst&&tag<arcadeTargetFirst+3)++targetTower[tag-arcadeTargetFirst];
        if(tag==arcadeStockId)++stockTower;
    }
    for(size_t i=0;i<tower.links.size();++i){
        const auto& a=tower.links[i];const auto& b=heldTower.links[i];
        require(a.a==b.a&&a.b==b.b&&a.material==b.material&&a.rest==b.rest&&a.weaker==b.weaker,"held control cannot alter links");
        require(tower.source[a.a]==tower.source[a.b],"tower and trays communicate only through native contact");
    }
    require(changedPins>5000&&stockTower==5000&&targetTower[0]>10000&&targetTower[1]>1000&&targetTower[2]>1000,"finite tower and separate trays");
    std::cout<<"Cantilever: "<<tower.pos.size()<<" particles, "<<tower.links.size()<<" links, "<<changedPins<<" held-control pin changes; host geometry passed\n";
    const auto scene=sluiceVault(), repeat=sluiceVault();
    require(scene.pos.size()==scene.vel.size() && scene.pos.size()==scene.phase.size() &&
            scene.pos.size()==scene.source.size(),"every grain needs valid identity");
    require(scene.links.size()>1000 && scene.groupStart.back()==scene.links.size(),
            "native link groups absent");
    require(scene.pos.size()<30000 && scene.substeps==24,"unexpected initial budget");
    auto cargo=std::count(scene.source.begin(),scene.source.end(),cargoId);
    require(cargo>500,"missing cargo lattice");
    std::vector<uint32_t> used(scene.pos.size());
    uint32_t weak=0, cargoLinks=0;
    for (size_t g=1;g<scene.groupStart.size();++g) {
        for (auto i=scene.groupStart[g-1];i<scene.groupStart[g];++i) {
            const auto& link=scene.links[i];
            require(link.a<scene.pos.size() && link.b<scene.pos.size() && link.rest>0,
                    "bad link endpoint");
            require(used[link.a]!=g && used[link.b]!=g,"same-grain race in group");
            used[link.a]=used[link.b]=uint32_t(g);
            if (link.material==0 && link.weaker) ++weak;
            if (scene.source[link.a]==cargoId) {
                require(scene.source[link.b]==cargoId && scene.mat[link.material].linkBreak==0,
                        "cargo supposed to stay linked");
                ++cargoLinks;
            }
        }
    }
    require(weak>200 && cargoLinks>1000,"material groups are not authored");
    require(repeat.pos.size()==scene.pos.size() && repeat.source==scene.source &&
            repeat.phase==scene.phase && repeat.links.size()==scene.links.size(),
            "repeat geometry identity differs");

    Driver driver;
    SimParams p;
    driver.step(p,1,0,false,1.f/60,24);
    require(p.ball && p.ballFrom.x==start.x && p.ballTo.x>start.x,"native sphere must sweep");
    for (int i=0;i<120;++i) driver.step(p,1,1,false,1.f/60,24);
    require(p.ballTo.x<=bayMax.x-ballRadius && p.ballTo.z<=bayMax.z-ballRadius &&
            std::hypot(driver.velocity.x,driver.velocity.z)<=2.601f,"driver must be bounded");

    Driver liftDriver;
    for(int i=0;i<120;++i)liftDriver.step(p,0,0,true,1.f/60,24,1);
    require(std::abs(p.ballTo.y-(ballRadius+liftTravel))<.001f && p.ballFrom.y<=p.ballTo.y,"lift must sweep to bounded height");
    for(int i=0;i<120;++i)liftDriver.step(p,0,0,true,1.f/60,24,-1);
    require(std::abs(p.ballTo.y-ballRadius)<.001f,"lift must return to ground");
    const ParticleSample settled{1,{1.25f,.1f,0},{},.01f,1,cargoId};
    auto exercise=[&](ParticleSample sample, uint32_t fractures, bool close=false) {
        Driver d;
        d.cargoCount=1;
        if (close) d.position={1.08f,.15f,0};
        for (int i=0;i<8;++i) d.observe({&sample,1},.0834f,fractures);
        return d.result;
    };
    auto rubble=settled; rubble.source=1;
    auto fast=settled; fast.velocity.x=.4f;
    auto lost=settled; lost.position.z=2;
    require(exercise(settled,1)==Result::Deposited,"settled real cargo should be accepted");
    require(exercise(settled,0)==Result::Playing,"unbroken partition must not score");
    require(exercise(settled,1,true)==Result::Playing,"ram must release cargo");
    require(exercise(fast,1)==Result::Playing,"fast cargo must not score");
    Driver gates; gates.cargoCount=1;
    gates.observe({&settled,1},0,0);
    require(gates.receiverGate()==ReceiverGate::OpenLip,"actual gate: intact lip");
    auto outside=settled;outside.position.x=.75f;
    gates.observe({&outside,1},0,1);
    require(gates.receiverGate()==ReceiverGate::SeatCargo,"actual gate: not all seated");
    gates.position={1.08f,.15f,0};
    gates.observe({&settled,1},0,1);
    require(gates.receiverGate()==ReceiverGate::Withdraw,"actual gate: require clear ram");
    gates.position=start;
    gates.observe({&fast,1},0,1);
    require(gates.receiverGate()==ReceiverGate::Settle,"actual gate: require slow cargo");
    gates.observe({&settled,1},0,1);
    require(gates.receiverGate()==ReceiverGate::Dwell,"actual gate: eligible dwell");
    auto nearRail=settled; nearRail.position.z=.29f;
    require(exercise(nearRail,1)==Result::Deposited,"wider actual bay must admit cargo near rail");
    auto straddling=settled; straddling.position.z=catchMax.z;
    require(exercise(straddling,1)==Result::Playing,"cargo radius still has to fit inside receiver");
    require(exercise(rubble,1)==Result::Lost,"debris must never score");
    require(exercise(lost,1)==Result::Lost,"out-of-bounds cargo fails");
    Driver expired;
    expired.elapsed=deadline; expired.cargoCount=1;
    expired.observe({&settled,1},.1f,1);
    require(expired.result==Result::Expired,"timeout must offer retry");
    // Catchhouse adds physically linked cloth rather than another floor trigger.
    auto catchScene=catchhouseVault(), emptyCatch=catchhouseVault(false);
    require(catchScene.pos.size()>emptyCatch.pos.size(),"net particles missing");
    require(std::count(catchScene.source.begin(),catchScene.source.end(),netId)==67*51,"net grid identity");
    unsigned netLinks=0,pins=0;
    for(size_t i=0;i<catchScene.source.size();++i)
        if(catchScene.source[i]==netId&&(catchScene.phase[i]&kFlagPinned))++pins;
    for(const auto& l:catchScene.links)
        if(catchScene.source[l.a]==netId) {
            require(catchScene.source[l.b]==netId,"net links must remain self-contained");
            ++netLinks;
        }
    require(netLinks>10000&&pins==64,"fabric needs true corner-fixed links");
    require(std::equal(emptyCatch.source.begin(),emptyCatch.source.end(),catchScene.source.begin()),"no-net comparison changes stock identity");
    ParticleSample catchCargo{1,{.65f,.26f,0},{},.01f,1,cargoId};
    ParticleSample catchFabric{2,{.65f,.24f,0},{},.01f,3,netId};
    auto netExercise=[&](bool net,bool floor){
        Driver d;d.catchhouse=true;d.position=catchStart;d.cargoCount=1;
        auto cargo=catchCargo;if(floor)cargo.position.y=.01f;
        ParticleSample trials[]={cargo,catchFabric};
        for(int i=0;i<8;++i)d.observe({trials,size_t(net?2:1)},.0834f,0);
        return d.result;
    };
    require(netExercise(true,false)==Result::Deposited,"actual seated fabric cargo should be accepted");
    require(netExercise(false,false)==Result::Playing,"merely inside net bounds must not score");
    require(netExercise(false,true)==Result::Lost,"fallen cargo cannot score");
    const auto wet=tailingsVault(true),dry=tailingsVault(false);
    require(wet.pos.size()==dry.pos.size() && wet.source==dry.source && wet.phase==dry.phase &&
        wet.links.size()==dry.links.size(),"matched tailings scene identity");
    require(wet.mat[3].model==Model::Mud&&wet.mat[3].yield>0&&wet.mat[3].stick>0&&
        dry.mat[3].model==Model::Standard&&dry.mat[3].stick==0,"actual cohesive native constitutive model");
    require(std::count(wet.source.begin(),wet.source.end(),tailingsId)==1250,"finite stock identity");
    auto dirtyExercise=[&](unsigned n){
        Driver d;d.tailings=true;d.cargoCount=1;d.position=tailStart;
        std::vector<ParticleSample> v(n+1,ParticleSample{2,{1.24f,.02f,.20f},{},.01f,3,tailingsId});
        v[0]=settled;
        for(int i=0;i<8;++i)d.observe(v,.0834f,1);
        return d.result;};
    require(dirtyExercise(0)==Result::Deposited&&dirtyExercise(tailLimit+1)==Result::Playing,
        "clean cargo eligible, actual receiver contamination prevents deposit");
    // Arcade uses the same native links and identity-stable snapshots as the game,
    // with a separate scoring contract. Synthetic samples are host-only evidence.
    for(auto rig:{Rig::HeavyRam,Rig::BroadRoller,Rig::HighStriker}){
        Driver d;d.chooseRig(rig);SimParams p{};const auto cfg=profile(rig);
        require(std::abs(d.position.y-cfg.radius)<.00001f,"rig spawn matches actual contact radius");
        for(int t=0;t<180;++t)d.step(p,1,0,false,1.f/60,24,1.f);
        require(p.ball&&p.ballRadius==cfg.radius&&d.velocity.x<=cfg.speed+.001f,
            "actual swept contact and speed limit use profile");
        require(std::abs(d.position.y-cfg.radius-cfg.liftReach)<.0001f,"rig lift envelope");
        require(d.position.x<=bayMax.x-cfg.radius+.0001f,"rig respects native bound");
    }
    const auto transfer=transferWorks(), transferRepeat=transferWorks();
    require(transfer.pos.size()==transferRepeat.pos.size()&&transfer.links.size()==transferRepeat.links.size(),"transfer seed topology");
    require(std::count(transfer.source.begin(),transfer.source.end(),arcadeStockId)==7500,"transfer stock retained in authored seed");
    ArcadeScore transferScore;transferScore.reset(transfer,true);
    require(transferScore.total>100000&&transferScore.totalBonds[0]>10000&&transferScore.totalBonds[1]>10000&&transferScore.totalBonds[2]>10000,"transfer independent target links");
    // Tripworks uses the same upper carrier and all finite stock. The
    // held comparison changes only carrier pin flags, not positions/links.
    const auto trip=transferWorks(true), tripAgain=transferWorks(true), held=transferWorks(true,true);
    require(trip.pos.size()==tripAgain.pos.size()&&trip.pos.size()==held.pos.size()&&trip.links.size()==held.links.size(),"tripworks matched control topology");
    require(trip.source==held.source&&trip.source==tripAgain.source,"tripworks stock identities");
    require(std::count(trip.source.begin(),trip.source.end(),arcadeStockId)==7500,"tripworks preserves finite stock");
    require(trip.source.size()==trip.phase.size()&&trip.source.size()==held.phase.size(),"tripworks phase/identity count");
    for(size_t i=0;i<trip.pos.size();++i){
        const auto& a=trip.pos[i];const auto& b=held.pos[i];const auto tag=trip.source[i];
        require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"held comparison preserves authored position");
        require(held.phase[i]==(tag==arcadeTargetFirst?(trip.phase[i]|kFlagPinned):trip.phase[i]),"held comparison changes only upper carrier pins");
    }
    ArcadeScore tripScore;tripScore.reset(trip,true);
    require(tripScore.totalBonds[2]>1000&&tripScore.targetGrains[2]>500&&tripScore.totalBonds[0]==transferScore.totalBonds[0],"tripworks separate supported tile target and retained carrier");
    const auto bins=twinBins(), binsHeld=twinBins(true);
    require(bins.pos.size()>50000&&bins.pos.size()==binsHeld.pos.size()&&bins.links.size()==binsHeld.links.size()&&bins.source==binsHeld.source,"twin bins matched 50k+ native seed");
    require(std::count(bins.source.begin(),bins.source.end(),arcadeStockId)==13000,"twin bins finite dual loads");
    for(size_t i=0;i<bins.pos.size();++i){
        const auto& a=bins.pos[i];const auto& b=binsHeld.pos[i];
        require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"held bin preserves authored positions");
        require(binsHeld.phase[i]==(bins.source[i]==arcadeTargetFirst+1?(bins.phase[i]|kFlagPinned):bins.phase[i]),"held control changes only second carrier pins");
        require(a.x-a.w>=bayMin.x-.002f&&a.x+a.w<=bayMax.x+.002f&&a.y-a.w>=-.002f&&a.y+a.w<=bayMax.y+.002f&&a.z-a.w>=bayMin.z-.002f&&a.z+a.w<=bayMax.z+.002f,"twin bins within authored arena");
    }
    ArcadeScore binsScore;binsScore.reset(bins,true);
    require(binsScore.totalBonds[0]>50000&&binsScore.totalBonds[1]>50000&&binsScore.totalBonds[2]>1000,"twin bins independent target groups");
    const auto silo=siloSpill(), siloHeld=siloSpill(true);
    require(silo.pos.size()>45000&&silo.pos.size()==siloHeld.pos.size()&&silo.source==siloHeld.source&&silo.links.size()==siloHeld.links.size(),"Silo Spill matched dense native seeds");
    require(std::count(silo.source.begin(),silo.source.end(),arcadeStockId)==22000,"finite silo stock");
    for(size_t i=0;i<silo.pos.size();++i){
        const auto& a=silo.pos[i];const auto& b=siloHeld.pos[i];
        require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"held gate preserves geometry");
        require(siloHeld.phase[i]==(silo.source[i]==arcadeTargetFirst?(silo.phase[i]|kFlagPinned):silo.phase[i]),"only retainer pins differ");
        require(a.x-a.w>=bayMin.x-.002f&&a.x+a.w<=bayMax.x+.002f&&a.y-a.w>=-.002f&&a.y+a.w<=bayMax.y+.002f&&a.z-a.w>=bayMin.z-.002f&&a.z+a.w<=bayMax.z+.002f,"silo stays within arena");
        if(silo.source[i]==arcadeStockId)require(a.x<-.20f&&a.y>.28f,"stock starts behind raised gate");
    }
    ArcadeScore siloScore;siloScore.reset(silo,true);
    require(siloScore.totalBonds[0]>8000&&siloScore.totalBonds[1]>1000&&siloScore.totalBonds[2]>1000,"gate and apron tiles real independent targets");
    require(inSiloApron({1,{0,.10f,0},{},.01f,0,arcadeStockId})&&!inSiloApron({1,{-.2f,.10f,0},{},.01f,0,arcadeStockId})&&!inSiloApron({1,{0,.30f,0},{},.01f,0,arcadeStockId})&&!inSiloApron({1,{0,.10f,0},{},.01f,0,arcadeTargetFirst}),"only actual low released bulk counted in apron");
    // Actual Silo stock/retainer seed, constructed observer snapshots. No GPU
    // trajectory or reachability claim: the native witness remains independent.
    std::vector<ParticleSample> siloSamples;
    std::vector<size_t> salvageIds;
    for(size_t i=0;i<silo.pos.size();++i){
        const auto& q=silo.pos[i];
        siloSamples.push_back({uint32_t(i+1),{q.x,q.y,q.z},{},q.w,0,silo.source[i]});
        if(silo.source[i]==arcadeStockId&&salvageIds.size()<siloRecoveryGoal*2)salvageIds.push_back(i);
    }
    require(salvageIds.size()==siloRecoveryGoal*2,"enough actual silo identities for disjoint recovery cohorts");
    auto siloBits=std::vector<uint32_t>((silo.links.size()+31)/32);
    auto qualifyGate=[&]{
        unsigned n=0;
        for(size_t i=0;i<silo.links.size()&&n<chainThreshold(siloScore.totalBonds[0]);++i){
            auto l=silo.links[i];
            if(silo.source[l.a]==arcadeTargetFirst&&silo.source[l.b]==arcadeTargetFirst&&
                silo.mat[l.material].linkBreak>0&&!((silo.phase[l.a]&kFlagPinned)&&(silo.phase[l.b]&kFlagPinned))){
                siloBits[i/32]|=1u<<(i%32);++n;
            }
        }
        require(n==chainThreshold(siloScore.totalBonds[0]),"recovery gate opens only with real eligible fracture bitmap");
    };
    auto moveSalvage=[&](unsigned offset,unsigned count,float speed){
        for(unsigned k=0;k<count;++k){
            auto i=salvageIds[offset+k];auto& g=siloSamples[i];
            g.position={.60f,.04f,-.30f+.01f*float(k%60)};
            g.velocity={speed,0,0};
        }
    };
    auto restoreSalvage=[&]{
        for(auto i:salvageIds){const auto& q=silo.pos[i];siloSamples[i].position={q.x,q.y,q.z};siloSamples[i].velocity={};}
    };
    siloScore.reset(silo,true,true);
    for(unsigned k=1;k<=7;++k)siloScore.observe(silo,siloSamples,siloBits,.1f*k);
    require(siloScore.siloRecovered==0&&!siloScore.siloRecoveryCleared,"untouched silo cannot earn salvage");
    moveSalvage(0,siloRecoveryGoal,0);
    for(unsigned k=8;k<=15;++k)siloScore.observe(silo,siloSamples,siloBits,.1f*k);
    require(siloScore.siloRecovered==0&&!siloScore.siloRecoveryCleared,"stock in apron alone without gate damage cannot credit");
    qualifyGate();
    moveSalvage(0,siloRecoveryGoal,.5f);
    for(unsigned k=16;k<=23;++k)siloScore.observe(silo,siloSamples,siloBits,.1f*k);
    require(siloScore.siloRecovered==0&&!siloScore.siloRecoveryCleared,"fast stock in apron does not count as held");
    moveSalvage(0,siloRecoveryGoal,0);
    for(unsigned k=24;k<=27;++k)siloScore.observe(silo,siloSamples,siloBits,.1f*k);
    siloScore.observe(silo,siloSamples,siloBits,2.7f);
    require(siloScore.siloRecovered==0,"short dwell and repeated time cannot credit");
    restoreSalvage();moveSalvage(siloRecoveryGoal,siloRecoveryGoal,0);
    for(unsigned k=28;k<=31;++k)siloScore.observe(silo,siloSamples,siloBits,.1f*k);
    require(siloScore.siloRecovered==0,"different cohort cannot inherit dwell");
    siloScore.observe(silo,siloSamples,siloBits,4.f);
    require(siloScore.siloRecovered==0,"unobserved gap cannot substitute for continuous dwell");
    for(unsigned k=41;k<=45;++k)siloScore.observe(silo,siloSamples,siloBits,.1f*k);
    require(siloScore.siloRecovered==siloRecoveryGoal&&siloScore.siloRecoveryCleared&&
        siloScore.siloBestRecovered==siloRecoveryGoal&&siloScore.result==ArcadeResult::Active&&
        siloScore.chainBonus==0,"genuine stock IDs with sufficient observed dwell earn optional unranked badge");
    restoreSalvage();siloScore.observe(silo,siloSamples,siloBits,4.6f);
    require(siloScore.siloRecovered==0&&siloScore.siloBestRecovered==siloRecoveryGoal&&siloScore.siloRecoveryCleared,
        "actual occupancy drops; one earned badge remains run-local");
    siloScore.reset(silo,false,true);
    require(siloScore.siloRecovered==0&&siloScore.siloBestRecovered==0&&!siloScore.siloRecoveryCleared,"reset clears optional badge");
    moveSalvage(0,siloRecoveryGoal-1,0);
    for(unsigned k=1;k<=7;++k)siloScore.observe(silo,siloSamples,siloBits,.1f*k);
    require(siloScore.siloRecovered==siloRecoveryGoal-1&&!siloScore.siloRecoveryCleared&&siloScore.result==ArcadeResult::Active,
        "partial salvage remains separate from destruction win in timed mode");
    auto wrongSilo=siloSamples;wrongSilo[salvageIds[siloRecoveryGoal-1]]=wrongSilo[salvageIds[0]];
    siloScore.observe(silo,wrongSilo,siloBits,.8f);
    require(siloScore.result==ArcadeResult::Invalid&&!siloScore.siloRecoveryCleared,"duplicate original identity cannot produce badge");
    siloScore.reset(silo,true);
    moveSalvage(0,siloRecoveryGoal,0);
    for(unsigned k=1;k<=7;++k)siloScore.observe(silo,siloSamples,siloBits,.1f*k);
    require(!siloScore.siloRecoveryEnabled&&!siloScore.siloRecoveryCleared&&siloScore.siloRecoverySince.empty(),
        "other modes have no extra recovery state");
    std::cout<<"Silo recovery badge: 12 identity, gate, dwell, mode, negative and reset checks passed\n";
    const auto bank=scrapBank(), bankAgain=scrapBank();
    require(bank.source==bankAgain.source&&bank.pos.size()==bankAgain.pos.size()&&bank.links.size()==bankAgain.links.size(),"Scrap Bank repeatable finite scene");
    require(std::count(bank.source.begin(),bank.source.end(),arcadeStockId)==8000,"Scrap Bank stock");
    std::vector<ParticleSample> obstruction(150,{1,{.24f,.15f,0},{},.01f,0,arcadeStockId});
    require(stockResistance(Rig::HeavyRam,{0,.155f,0},1,0,obstruction)>.1f&&
            stockResistance(Rig::HeavyRam,{0,.155f,0},-1,0,obstruction)==0&&
            stockResistance(Rig::HeavyRam,{0,.7f,0},1,0,obstruction)==0,"only actual ahead contacting stock obstructs in direction");
    for(auto& g:obstruction)g.source=arcadeTargetFirst;
    require(stockResistance(Rig::HeavyRam,{0,.155f,0},1,0,obstruction)==0,"target cells not miscounted as loose bank");
    const auto yard=arcadeYard(), yardRepeat=arcadeYard();
    require(yard.pos.size()>30000 && yard.pos.size()<50000 &&
            yard.pos.size()==yard.source.size() && yard.pos.size()==yard.phase.size() &&
            yard.pos.size()==yard.vel.size() && yard.substeps==24,"arcade native scene budget");
    require(yardRepeat.source==yard.source && yardRepeat.phase==yard.phase &&
            yardRepeat.pos.size()==yard.pos.size() && yardRepeat.links.size()==yard.links.size(),"deterministic arcade seed identity");
    const auto closeVec=[](const Vec4&a,const Vec4&b){return a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w;};
    require(std::equal(yard.pos.begin(),yard.pos.end(),yardRepeat.pos.begin(),closeVec),"exact arcade starting lattice and stock");
    require(std::count(yard.source.begin(),yard.source.end(),arcadeStockId)==7500,"finite arcade stock");
    ArcadeScore arc;arc.reset(yard,false);
    require(arc.total>100000&&arc.required>0,"actual eligible link set");
    const auto targets=arc.targetGrains;
    require(targets[0]>7000&&targets[1]>7000&&targets[2]>6500,"three independent target walls");
    std::array<unsigned,arcadeTargetCount> weakArc{}, pinsArc{};
    for(size_t i=0;i<yard.pos.size();++i){
        auto tag=yard.source[i]; const auto& q=yard.pos[i];
        require(q.x-q.w>=bayMin.x-.002f&&q.x+q.w<=bayMax.x+.002f&&
                q.z-q.w>=bayMin.z-.002f&&q.z+q.w<=bayMax.z+.002f&&
                q.y-q.w>=-.002f&&q.y+q.w<bayMax.y+.002f,"native authored arena within chamber");
        if(tag>=arcadeTargetFirst&&tag<arcadeTargetFirst+arcadeTargetCount && (yard.phase[i]&kFlagPinned))
            ++pinsArc[tag-arcadeTargetFirst];
    }
    std::vector<ParticleSample> samples;
    for(size_t i=0;i<yard.pos.size();++i){
        const auto& q=yard.pos[i];samples.push_back({uint32_t(i+1),{q.x,q.y,q.z},{},q.w,yard.phase[i]&255u,yard.source[i]});
    }
    std::vector<uint32_t> bits((yard.links.size()+31)/32);
    std::vector<size_t> rail,target0,target1,target2;
    for(size_t i=0;i<yard.links.size();++i){
        const auto& l=yard.links[i];const auto tag=yard.source[l.a];
        require(yard.source[l.b]==tag,"no scripted cross-wall link");
        if(tag<arcadeTargetFirst||tag>=arcadeTargetFirst+arcadeTargetCount){rail.push_back(i);continue;}
        weakArc[tag-arcadeTargetFirst]+=l.weaker!=0;
        if(((yard.phase[l.a]&kFlagPinned)&&(yard.phase[l.b]&kFlagPinned)))continue;
        if(tag==arcadeTargetFirst)target0.push_back(i);
        if(tag==arcadeTargetFirst+1)target1.push_back(i);
        if(tag==arcadeTargetFirst+2)target2.push_back(i);
    }
    require(std::all_of(weakArc.begin(),weakArc.end(),[](unsigned n){return n>1000;})&&
            std::all_of(pinsArc.begin(),pinsArc.end(),[](unsigned n){return n>100;}),"grounded seam-bearing independent targets");
    require(target0.size()==arc.totalBonds[0]&&target1.size()==arc.totalBonds[1],"scoring denominator counts authored eligible links");
    arc.observe(yard,samples,bits,0);
    require(arc.broken==0&&arc.moving==0&&arc.stock==7500&&arc.result==ArcadeResult::Active,"intact idle doesn't score");
    for(auto i:rail)bits[i/32]|=1u<<(i%32);
    arc.observe(yard,samples,bits,.1f);
    require(arc.broken==0,"rail and irrelevant bonds cannot score");
    for(size_t i=0;i<target0.size();++i)bits[target0[i]/32]|=1u<<(target0[i]%32);
    for(auto& g:samples)if(g.source==arcadeTargetFirst&&!(yard.phase[g.id-1]&kFlagPinned)){
        g.position.x+=.1f;g.velocity.x=.2f;
    }
    arc.observe(yard,samples,bits,.2f);
    require(arc.broken==target0.size()&&arc.movedGrains[0]==targets[0]&&arc.result==ArcadeResult::Active,
            "one wall is not entire contract even above bond goal");
    arc.observe(yard,samples,bits,.3f);
    require(arc.broken==target0.size(),"repeated observations can't duplicate credit");
    bits[target1[0]/32]|=1u<<(target1[0]%32);
    arc.observe(yard,samples,bits,.4f);
    require(arc.broken==target0.size()+1&&arc.result==ArcadeResult::Cleared,"real multi-wall measured damage can complete");
    arc.reset(yard,true);arc.observe(yard,samples,bits,100);
    require(arc.result==ArcadeResult::Active&&arc.broken>0,"free smash has no contract win or time expiry");
    arc.reset(yard,false);
    require(arc.broken==0&&arc.moving==0&&arc.result==ArcadeResult::Active,"reset clears measured result");
    std::fill(bits.begin(),bits.end(),0);
    arc.observe(yard,samples,bits,arcadeDuration);
    require(arc.result==ArcadeResult::Expired&&arc.broken==0,"timeout needs real target breaks");
    arc.reset(yard,false);
    auto duplicate=samples;duplicate[1]=duplicate[0];
    arc.observe(yard,duplicate,bits,.1f);
    require(arc.result==ArcadeResult::Invalid,"duplicate/missing stable identity invalidates observation");
    arc.reset(yard,false);arc.observe(yard,samples,{},.1f);
    require(arc.result==ArcadeResult::Invalid,"missing native link bitmap cannot score");
    // Optional timed-contract combo credit uses first physical threshold
    // crossings; it does not change the existing win predicate or ranking.
    require(chainThreshold(0)==0&&chainThreshold(1)==1&&chainThreshold(10)==1&&chainThreshold(11)==2,
            "chain threshold rounds upwards, not to zero");
    // Keep native target coordinates unchanged so this arm cannot accidentally
    // clear the normal contract on the way to the three-event score.
    for(auto& g:samples){const auto& q=yard.pos[g.id-1];g.position={q.x,q.y,q.z};g.velocity={};}
    auto fracturePrefix=[&](const std::vector<size_t>& links,unsigned n){
        for(unsigned k=0;k<n;++k){const auto i=links[k];bits[i/32]|=1u<<(i%32);}
    };
    require(target2.size()==arc.totalBonds[2],"third target exact denominator");
    arc.reset(yard,false);std::fill(bits.begin(),bits.end(),0);
    fracturePrefix(target0,chainThreshold(arc.totalBonds[0])-1);
    for(auto i:rail)bits[i/32]|=1u<<(i%32);
    arc.observe(yard,samples,bits,.5f);
    require(arc.chainGroups==0&&arc.bestChain==0&&arc.chainBonus==0,"subthreshold and non-scoring rails no chain");
    fracturePrefix(target0,chainThreshold(arc.totalBonds[0]));
    arc.observe(yard,samples,bits,1.f);
    require(arc.chainGroups==1&&arc.chainLength==1&&arc.bestChain==1&&arc.chainBonus==0,"first target only seeds chain");
    arc.observe(yard,samples,bits,1.f);
    require(arc.chainLength==1&&arc.chainBonus==0,"same-time repeats never duplicate credit");
    fracturePrefix(target0,static_cast<unsigned>(target0.size()));
    arc.observe(yard,samples,bits,2.f);
    require(arc.lastChainTime==1.f&&arc.chainLength==1,"further breakage in an already credited target cannot refresh chain");
    fracturePrefix(target1,chainThreshold(arc.totalBonds[1]));
    arc.observe(yard,samples,bits,4.f);
    require(arc.chainGroups==3&&arc.chainLength==2&&arc.bestChain==2&&arc.chainBonus==50,"inclusive 3s second-target chain");
    arc.observe(yard,samples,bits,7.1f);
    require(arc.chainLength==0&&arc.bestChain==2&&arc.chainBonus==50,"expired window preserves best and earned bonus");
    fracturePrefix(target2,chainThreshold(arc.totalBonds[2]));
    arc.observe(yard,samples,bits,8.f);
    require(arc.chainGroups==7&&arc.chainLength==1&&arc.bestChain==2&&arc.chainBonus==50&&arc.result==ArcadeResult::Active,
            "late third target starts new chain; normal contract still requires movement");
    arc.observe(yard,samples,bits,7.f);
    require(arc.result==ArcadeResult::Invalid&&arc.chainBonus==50,"stale time rejected without new credit");
    arc.reset(yard,false);arc.observe(yard,samples,bits,1.f);
    require(arc.chainGroups==7&&arc.bestChain==3&&arc.chainBonus==150,"simultaneous physical target burst bounded");
    arc.observe(yard,samples,bits,1.1f);
    require(arc.chainBonus==150,"all-on repeated burst cannot multiply score");
    auto reordered=samples;std::reverse(reordered.begin(),reordered.end());
    arc.reset(yard,false);arc.observe(yard,reordered,bits,1.f);
    require(arc.chainGroups==7&&arc.bestChain==3&&arc.chainBonus==150,"sample enumeration cannot influence qualified burst");
    auto clearedBits=bits;std::fill(clearedBits.begin(),clearedBits.end(),0);
    arc.observe(yard,samples,clearedBits,2.f);
    require(arc.result==ArcadeResult::Invalid&&arc.chainBonus==150,"stale fracture mask rejected without score change");
    arc.reset(yard,true);arc.observe(yard,samples,bits,1.f);
    require(arc.chainGroups==7&&arc.bestChain==3&&arc.chainBonus==0&&arc.result==ArcadeResult::Active,"free practice cannot earn contract bonus");
    arc.reset(yard,false);
    require(arc.chainGroups==0&&arc.chainLength==0&&arc.bestChain==0&&arc.chainBonus==0&&arc.lastObservation==0.f,
            "fresh reset clears combo and observation history");
    arc.observe(yard,samples,bits,std::numeric_limits<float>::quiet_NaN());
    require(arc.result==ArcadeResult::Invalid&&arc.chainGroups==0,"nonfinite elapsed rejects scoring");
    std::cout<<"Arcade chain bonus: 17 threshold, timing, monotonicity, uniqueness, mode and reset checks passed\n";
    std::cout<<"Arcade Yard: "<<yard.pos.size()<<" actual starting grains, "<<yard.links.size()
             <<" native links, "<<arc.total<<" eligible target bonds, "<<arc.required
             <<" threshold, "<<targets[0]<<"/"<<targets[1]<<"/"<<targets[2]<<" movable target grains; host contract passed\n";

    {
        std::ifstream input("examples/gritbreak/relay-yard.arena");
        auto recipe=readArena(input);recipe.contract.enabled=1;
        AuthoredReplay replay;replay.select(recipe);
        ArcadeScore score;score.contract=recipe.contract;
        const auto a=Rig::HeavyRam,b=Rig::BroadRoller;
        replay.finish(a,score,12);
        require(replay.record(a).finishes==0,"active not a finished attempt");
        score.result=ArcadeResult::Cleared;replay.finish(a,score,360);replay.finish(a,score,120);
        require(replay.record(a).bestTicks==360&&replay.record(a).clears==1&&replay.newBest,"single terminal record");
        replay.reset();replay.finish(a,score,480);
        require(replay.record(a).bestTicks==360&&replay.record(a).clears==2&&!replay.newBest,"slower retry retains best");
        replay.reset();score.freeSmash=true;replay.finish(a,score,60);
        require(replay.record(a).finishes==2,"practice never ranks");
        replay.reset();score.freeSmash=false;score.result=ArcadeResult::Expired;replay.finish(a,score,900);
        require(replay.record(a).bestTicks==360&&replay.record(a).finishes==3&&replay.record(a).clears==2,"expiry does not set best");
        replay.reset();score.result=ArcadeResult::Cleared;replay.finish(b,score,240);
        require(replay.record(b).bestTicks==240&&replay.record(a).bestTicks==360,"rigs independent");
        replay.select(recipe);require(replay.record(a).bestTicks==360&&!replay.newBest,"identical recipe keeps PB");
        ++recipe.contract.seconds;replay.select(recipe);
        require(!replay.record(a).bestTicks&&!replay.record(b).bestTicks,"rule edit changes identity");
        replay.finish(a,score,180);++recipe.seed;replay.select(recipe);
        require(!replay.record(a).bestTicks,"seed edit clears stale identity");
    }
    std::cout << "Authored replay: 9 identity, result, timing and roster checks passed\n";
    std::cout << scene.pos.size() << " actual starting grains, " << scene.links.size()
              << " native bonds, " << weak << " weakened mortar bonds, " << cargo
              << " cargo grains; CPU contract passed\n";
}
