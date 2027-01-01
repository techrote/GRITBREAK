// GPL-3.0-only. Compact Windows game front end; Granularity CUDA remains the solver.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <optional>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>
#include "gritbreak.h"
#include "gritbreak_workshop.h"
#include "gritbreak_tour.h"
#include "gritbreak_salvage.h"
#include "gritbreak_domino.h"
#include "gritbreak_replay.h"

namespace {
using namespace gritbreak;
constexpr float frameDt=1.f/60.f;
struct Run {
    Scene scene;
    Sim sim;
    SimParams params;
    Driver driver;
    ArcadeScore arcade;
    ContractTour tour;
    SalvageJob salvage;
    DominoJob domino;
    AuthoredReplay replay;
    std::vector<uint32_t> brokenBits;
    std::vector<ParticleSample> sample;
    unsigned ticks=0, seated=0, apronStock=0;
    float stockLoad=0;bool bankFeedback=true;
    float platen=pressTop;
    bool paused=true;
    int level=1;
    std::optional<ArenaSpec> custom;
    Rig rig=Rig::HeavyRam;
    Run(){select(false);}
    void select(bool catchhouse,bool withNet=true){selectLevel(catchhouse?2:1,withNet);}
    bool arcadeMode() const{return level==4||level==8||level==9||level==10||level==11||level==12||level==13||level==14||level==15||level==16;}
    bool playing() const{return domino.active?domino.result==DominoResult::Active:salvage.active?salvage.result==SalvageResult::Active:arcadeMode()?arcade.result==ArcadeResult::Active:driver.result==Result::Playing;}
    float driveGain(bool boost) const{return boost?1.f:(level==2?.15f:level==3?.19f:arcadeMode()?profile(rig).precision:.24f);}
    void selectLevel(int which,bool modifier=true){
        if(which==15&&!custom)return;
        tour.cancel();salvage.cancel();domino.cancel();
        level=which;
        if(level==15)replay.select(*custom);
        rig=Rig::HeavyRam;
        scene=level==16?isolationWorks():level==15?authoredArena(*custom):level==14?pressHall():level==13?cantileverHall(!modifier):level==12?scrapBank():level==11?siloSpill(!modifier):level==10?twinBins(!modifier):level==9?transferWorks(true,!modifier):level==8?transferWorks():arcadeMode()?arcadeYard():level==3?tailingsVault(modifier):level==2?catchhouseVault(modifier):sluiceVault();
        arcade.freeSmash=level==8||level==9||level==10||level==11||level==12||level==13||level==14||(level==15&&!custom->contract.enabled);
        bankFeedback=modifier;
        driver.catchhouse=level==2;
        driver.tailings=level==3;
        sim.load(scene,true);
        brokenBits.clear();
        if(arcadeMode()){
            if(sim.linkCount()!=scene.links.size())throw std::runtime_error("Arcade link identity mismatch");
            brokenBits.resize((scene.links.size()+31)/32);
        }
        params.boxMin=scene.boxMin; params.boxMax=scene.boxMax;
        std::copy(std::begin(scene.mat),std::end(scene.mat),std::begin(params.mat));
        params.dt=frameDt/scene.substeps;
        params.airDrag=level==2?.7f:level==3?.45f:0.f;
        // Exact seat/dwell and twin-bin contact receivers must not depend on GPU cell-scatter arrival order.
        params.reproducible=level==1||level==2||level==10;
        params.gripCount=0;
        reset();
    }
    void startDomino(bool held=false){selectLevel(13,!held);domino.begin();reset();}
    void startSalvage(bool held=false){selectLevel(11,!held);rig=Rig::BroadRoller;salvage.begin();reset();}
    void startTour(){
        selectLevel(ContractTour::rooms.front());tour.begin();
        arcade.freeSmash=false;reset();
    }
    bool bankTour(){
        if(!tour.accept(level,arcade,driver.elapsed))return false;
        if(!tour.finished()){
            const auto committed=tour;selectLevel(tour.room());
            tour=committed;arcade.freeSmash=false;reset();
        }else paused=true;
        return true;
    }
    void retry(){if(tour.finished())startTour();else reset();}
    void toggleFree(){tour.cancel();salvage.cancel();domino.cancel();arcade.freeSmash=!arcade.freeSmash;reset();}
    void selectRig(Rig wanted){if(!domino.active&&!salvage.active&&!tour.finished()&&arcadeMode()&&level!=14&&rig!=wanted){rig=wanted;reset();}}
    void read(float dt){
        // stageBroken precedes the synchronous snapshot on the same stream,
        // so the bits and positions belong to the same completed solver step.
        if(arcadeMode()&&ticks)sim.stageBroken(brokenBits.data());
        sim.snapshot(sample);
        if(arcadeMode()){
            if(ticks){
                if((level==16||arcade.contract.enabled)&&sim.stats().badParticles)arcade.result=ArcadeResult::Invalid;
                else arcade.observe(scene,sample,brokenBits,driver.elapsed);
                if(level==15)replay.finish(rig,arcade,ticks);
                if(level==13&&domino.active)domino.observe(scene,arcade,sample,driver,ticks,sim.stats().badParticles);
            }
            if(level==11){
                apronStock=static_cast<unsigned>(std::count_if(sample.begin(),sample.end(),inSiloApron));
                if(ticks)salvage.observe(arcade,driver.elapsed,driver.position.x,std::hypot(driver.velocity.x,driver.velocity.z),sim.stats().badParticles);
            }
        }else if(driver.result==Result::Playing)driver.observe(sample,dt,sim.stats().brokenLinks);
        seated=driver.seated;
    }
    void reset(){
        if(level==15)replay.reset();
        sim.reset();
        const bool net=driver.catchhouse;
        driver=Driver{}; driver.catchhouse=net;driver.tailings=level==3;
        if(arcadeMode())driver.chooseRig(rig);
        if(level==11)driver.position.x=.90f;
        if(level==10)driver.position.x=bayMin.x+profile(rig).radius+.015f;
        if(net)driver.position=catchStart;
        if(level==3)driver.position=tailStart;
        driver.cargoCount=static_cast<unsigned>(std::count(scene.source.begin(),scene.source.end(),cargoId));
        if(arcadeMode())arcade.reset(scene,arcade.freeSmash,level==11,level==16,level==15?custom->contract:ArenaContract{});
        platen=pressTop;params.gripCount=0;params.ball=false;
        ticks=0; apronStock=0;stockLoad=0; salvage.reset();domino.reset();paused=true; read(0);
    }
    void advance(float x,float z,bool brake,float lift=0){
        if(paused||!playing())return;
        stockLoad=level==12&&bankFeedback?stockResistance(rig,driver.position,x,z,sample):0.f;
        if(level==14){
            platen=pressHeight(platen,lift,frameDt);
            params.ball=false;params.gripCount=1;
            params.grips[0]=scene.grips[0];params.grips[0].center.y=platen;
            driver.elapsed+=frameDt;
        }else driver.step(params,x,z,brake,frameDt,scene.substeps,lift,stockLoad);
        if(domino.active)domino.drive(driver.position,driver.velocity,driver.elapsed);
        sim.step(params,scene.substeps);
        ++ticks;
        // Match the established witness's 10 Hz receiver observation. Render reads faster separately.
        if(ticks%6==0) read(6*frameDt);
        else if(ticks%2==0) sim.snapshot(sample);
    }
};
struct Bitmap {
    HDC dc=nullptr; HBITMAP bitmap=nullptr; HGDIOBJ previous=nullptr;
    uint32_t* px=nullptr; int w=0,h=0;
    Bitmap(int width,int height):w(width),h(height){
        BITMAPINFO info{};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); info.bmiHeader.biWidth=w;
        info.bmiHeader.biHeight=-h; info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32;
        info.bmiHeader.biCompression=BI_RGB;
        dc=CreateCompatibleDC(nullptr);
        bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,reinterpret_cast<void**>(&px),nullptr,0);
        if(!dc||!bitmap||!px)throw std::runtime_error("Could not allocate scene image");
        previous=SelectObject(dc,bitmap);
    }
    ~Bitmap(){if(dc&&previous)SelectObject(dc,previous); if(bitmap)DeleteObject(bitmap); if(dc)DeleteDC(dc);}
    Bitmap(const Bitmap&)=delete;
    void clear(COLORREF c){std::fill_n(px,size_t(w)*h,(uint32_t(GetRValue(c))<<16)|(uint32_t(GetGValue(c))<<8)|GetBValue(c));}
    void fill(int x,int y,int width,int height,COLORREF c){
        RECT r{x,y,x+width,y+height}; auto b=CreateSolidBrush(c); FillRect(dc,&r,b); DeleteObject(b);
    }
    void polygon(std::initializer_list<POINT> p,COLORREF c,COLORREF edge){
        auto b=CreateSolidBrush(c); auto pen=CreatePen(PS_SOLID,1,edge);
        auto oldb=SelectObject(dc,b),oldp=SelectObject(dc,pen);
        Polygon(dc,p.begin(),int(p.size())); SelectObject(dc,oldp); SelectObject(dc,oldb);
        DeleteObject(pen); DeleteObject(b);
    }
    void line(POINT a,POINT b,COLORREF c,int width=1){
        auto pen=CreatePen(PS_SOLID,width,c); auto old=SelectObject(dc,pen);
        MoveToEx(dc,a.x,a.y,nullptr); LineTo(dc,b.x,b.y); SelectObject(dc,old); DeleteObject(pen);
    }
    void text(int x,int y,const std::wstring& s,COLORREF c,int size=16,int weight=FW_NORMAL){
        HFONT font=CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        auto old=SelectObject(dc,font); SetBkMode(dc,TRANSPARENT); SetTextColor(dc,c);
        TextOutW(dc,x,y,s.c_str(),int(s.size())); SelectObject(dc,old); DeleteObject(font);
    }
    void disk(int x,int y,int r,Vec3 color,bool shiny=false){
        if(x+r<0||x-r>=w||y+r<0||y-r>=h)return;
        const float inv=1.f/std::max(1,r);
        for(int v=std::max(-r,-y);v<=std::min(r,h-1-y);++v){
            for(int u=std::max(-r,-x);u<=std::min(r,w-1-x);++u){
                float a=u*inv,b=v*inv,rr=a*a+b*b;if(rr>1)continue;
                float nz=std::sqrt(std::max(0.f,1-rr));
                float light=.47f+.53f*std::max(0.f,(-a-b)*.36f+nz*.86f);
                float gloss=shiny? .43f*std::pow(std::max(0.f,(-a-b)*.38f+nz*.88f),14.f):0;
                auto sat=[&](float f){return uint32_t(std::clamp((f*light+gloss)*255.f,0.f,255.f));};
                px[size_t(y+v)*w+x+u]=(sat(color.x)<<16)|(sat(color.y)<<8)|sat(color.z);
            }
        }
    }
    bool save(const std::string& path){
        GdiFlush();
        BITMAPFILEHEADER file{}; BITMAPINFOHEADER info{};
        info.biSize=sizeof(info);info.biWidth=w;info.biHeight=-h;info.biPlanes=1;info.biBitCount=32;info.biCompression=BI_RGB;
        info.biSizeImage=DWORD(size_t(w)*h*4);
        file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(info);file.bfSize=file.bfOffBits+info.biSizeImage;
        std::ofstream out(path,std::ios::binary);
        out.write(reinterpret_cast<const char*>(&file),sizeof(file));
        out.write(reinterpret_cast<const char*>(&info),sizeof(info));
        out.write(reinterpret_cast<const char*>(px),info.biSizeImage);
        return static_cast<bool>(out);
    }
};
struct Projection {
    int w,h; bool top;
    float scale()const{
        return std::max(1.f,std::min((w-38)/3.98f,(h-204)/(top?1.64f:1.81f)));
    }
    POINT point(Vec3 p)const{
        const float s=scale();
        return {LONG(w*.50f+s*(p.x-.095f+(top?0.f:.55f*p.z))),
            LONG(h*(top?.52f:.58f)+s*(top?p.z:(.63f*p.z-p.y+.18f)))};
    }
    float depth(Vec3 p)const{return top?p.y:(p.z+.6f*p.y-.55f*p.x);}
};
std::wstring decimal(float f){
    wchar_t buf[40]{}; swprintf_s(buf,L"%.1f",f); return buf;
}
const wchar_t* gateLabel(ReceiverGate gate){
    switch(gate){
        case ReceiverGate::OpenLip:return L"BREAK THE LIP";
        case ReceiverGate::SeatCargo:return L"SEAT ALL CARGO";
        case ReceiverGate::FabricContact:return L"NEEDS FABRIC SUPPORT";
        case ReceiverGate::Contamination:return L"CLEAR TAILINGS";
        case ReceiverGate::Withdraw:return L"WITHDRAW RAM";
        case ReceiverGate::Settle:return L"WAIT FOR SETTLE";
        case ReceiverGate::Dwell:return L"SECURING SALVAGE";
    }
    return L"";
}
// First Shift foreground uses the same native score/observer as the existing
// optional tour. Only the explanation and presentation differ from free play.
void renderShiftHeader(Bitmap& b,const ShiftBrief& v){
    const auto aqua=RGB(185,219,215),green=RGB(101,230,174);
    const std::wstring title=v.state==ShiftState::Complete?L"FIRST SHIFT / TWO JOBS SIGNED OFF":
        L"FIRST SHIFT / JOB "+std::to_wstring(v.stage)+L" OF 2: "+(v.press?L"PRESS CERTIFICATION":L"YARD CLEARANCE");
    b.text(20,43,title,green,17,FW_BOLD);
    b.text(20,64,v.state==ShiftState::Complete?L"Both contracts cleared. Beat the total time or choose any arena.":
        v.press?L"Learn the press: crush both beams and move their fragments.":
        L"Finish the shift: fracture two walls, displace debris, bank the job.",aqua,15);
    b.text(20,84,v.state==ShiftState::Complete?L"G / R  New shift   1-4  Choose arena   F  Practice":
        v.press?L"Enter start / pause   Hold Q lower   E lift   Tab survey   H bank   R retry":
        L"Enter start / pause   WASD steer   Shift boost   Q/E lift   H bank   R retry",aqua,14);
    b.text(20,104,L"JOB STAMPS  "+std::to_wstring(v.banked)+L"/2  |  G restart shift   1-4 arenas   F practice   T workshop",
        RGB(205,221,221),13,FW_BOLD);
}
void renderShiftOutcome(Bitmap& b,const ShiftBrief& v,const Run& r,int y){
    const auto green=RGB(101,230,174),gold=RGB(240,194,99),red=RGB(248,112,87),muted=RGB(154,183,185);
    if(v.state==ShiftState::Complete){
        b.text(20,y+8,L"SHIFT COMPLETE - TWO JOBS BANKED",green,20,FW_BOLD);
        b.text(20,y+39,L"PRESS   "+decimal(v.seconds[0])+L" s     YARD   "+decimal(v.seconds[1])+L" s   |   TOTAL   "+
            decimal(v.seconds[0]+v.seconds[1])+L" s",RGB(215,235,236),17,FW_BOLD);
        b.text(20,y+72,L"G or R  Try for a faster shift  /  1-4  Other arenas  /  F  Practice",muted,14);
        return;
    }
    const bool cleared=v.state==ShiftState::AwaitBank,failed=v.state==ShiftState::Retry;
    std::wstring status=cleared?(v.stage==1?L"PRESS PASSED - H TO BANK & UNLOCK YARD":L"YARD PASSED - H TO BANK & FINISH SHIFT"):
        failed?(r.arcade.result==ArcadeResult::Expired?L"TIME UP - R RETRY JOB":L"JOB INVALID - R RETRY"):
        v.state==ShiftState::Ready?L"JOB READY - ENTER TO START":
        v.state==ShiftState::Paused?L"JOB PAUSED - ENTER TO RESUME":L"COMPLETE ALL THREE JOB GATES";
    b.text(20,y+8,status,cleared?green:failed?red:gold,20,FW_BOLD);
    const int clockX=b.w-192, step=(clockX-24)/3, barW=step-12;
    const std::array<const wchar_t*,3> labels{L"FRACTURE",L"TARGETS HIT",L"DEBRIS MOVED"};
    for(int k=0;k<3;++k){
        int x=20+k*step;const auto g=v.goals[size_t(k)];
        b.text(x,y+36,std::wstring(labels[size_t(k)])+L" "+std::to_wstring(g.current)+L"/"+std::to_wstring(g.required),
            g.met()?green:muted,13,FW_BOLD);
        b.fill(x,y+57,barW,6,RGB(48,62,64));
        const auto ratio=g.required?std::clamp(float(g.current)/g.required,0.f,1.f):0.f;
        b.fill(x,y+57,int(barW*ratio),6,g.met()?green:gold);
    }
    b.text(clockX,y+36,L"TIME LEFT "+decimal(v.remaining)+L"s",v.remaining<15?red:muted,14,FW_BOLD);
    b.text(clockX,y+54,L"JOBS "+std::to_wstring(v.banked)+L"/2 BANKED",green,13,FW_BOLD);
    const wchar_t* hint=L"Enter to run the clock.";
    switch(v.next){
        case ShiftNext::Resume:hint=L"Enter to resume your job.";break;
        case ShiftNext::TouchGroups:hint=v.press?L"Hold Q until the press contacts both beams.":L"Steer toward a different wall; use Shift for full impact.";break;
        case ShiftNext::Fracture:hint=v.press?L"Keep lowering the press until the fracture gate is complete.":L"Reverse and line up another impact; lift to reach upper courses.";break;
        case ShiftNext::Displace:hint=v.press?L"Continue crushing or raise and lower the press to move fragments.":L"Push broken target material out of its initial position.";break;
        case ShiftNext::Observe:hint=L"All targets reached; waiting for native result.";break;
        case ShiftNext::Bank:hint=v.stage==1?L"H accepts this real result and opens the next job.":L"H accepts the final result and shows your shift time.";break;
        case ShiftNext::Retry:hint=L"R retries this job; banked work is retained.";break;
        default:break;
    }
    b.text(20,y+77,hint,cleared?green:failed?red:muted,14);
}
void render(Bitmap& b,const Run& r,bool top,bool boost){
    const int w=b.w,h=b.h;
    b.clear(RGB(14,19,23));
    Projection a{w,h,top};auto p=[&](float x,float y,float z){return a.point({x,y,z});};
    auto quad=[&](float x0,float z0,float x1,float z1,COLORREF c,COLORREF ec){
        b.polygon({p(x0,0,z0),p(x1,0,z0),p(x1,0,z1),p(x0,0,z1)},c,ec);
    };
    quad(bayMin.x,bayMin.z,bayMax.x,bayMax.z,RGB(41,46,46),RGB(94,105,105));
    for(float x=-1.2f;x<1.55f;x+=.2f) b.line(p(x,0,bayMin.z),p(x,0,bayMax.z),RGB(53,59,59));
    for(float z=-.6f;z<.67f;z+=.2f) b.line(p(bayMin.x,0,z),p(bayMax.x,0,z),RGB(53,59,59));
    const auto lo=r.driver.tailings?tailMin:r.driver.catchhouse?netMin:catchMin, hi=r.driver.tailings?tailMax:r.driver.catchhouse?netMax:catchMax;
    if(r.driver.tailings){
        quad(-1.18f,-.50f,.96f,-.17f,RGB(45,66,64),RGB(95,132,122));
        quad(.12f,-.14f,.72f,.14f,RGB(77,49,32),RGB(144,99,50));
        for(float x=-1.1f;x<.90f;x+=.16f)b.line(p(x,0,-.35f),p(x+.055f,0,-.30f),RGB(110,142,127),2);
    }
    if(!r.arcadeMode()){
    quad(lo.x,lo.z,hi.x,hi.z,r.driver.catchhouse?RGB(25,56,52):RGB(25,79,70),RGB(72,182,152));
    for(int i=0;i<6;++i){
        float x=lo.x+(hi.x-lo.x)*i/6;
        b.line(p(x,0,lo.z),p(hi.x,0,lo.z+.075f*(i+1)),RGB(44,108,93),2);
    }
    }
    if(r.level==11){
        const bool earned=r.arcade.siloRecoveryCleared;
        quad(-.10f,bayMin.z,bayMax.x,bayMax.z,earned?RGB(32,72,56):RGB(57,52,35),
            earned?RGB(101,230,174):RGB(155,121,62));
        if(r.salvage.active)quad(salvageExit,bayMin.z,bayMax.x,bayMax.z,RGB(35,64,74),RGB(119,205,232));
    }
    if(r.domino.active){
        // The strike/retreat zones are advisory scoring boundaries only.
        quad(bayMin.x,bayMin.z,dominoPark,bayMax.z,RGB(26,63,65),RGB(104,197,201));
        quad(dominoPark,bayMin.z,dominoLine,bayMax.z,RGB(67,54,32),RGB(199,166,82));
        b.line(p(dominoLine,0,bayMin.z),p(dominoLine,0,bayMax.z),RGB(250,166,80),3);
    }
    if(!r.driver.tailings)b.line(p(-1.24f,0,0),p(-.16f,0,0),RGB(120,133,136),2);
    // Lift footprint identifies the horizontal position.
    const auto footprint=p(r.driver.position.x,0,r.driver.position.z);
    const auto elevated=a.point(r.driver.position);
    if(!top&&r.level!=14)b.line(footprint,elevated,RGB(92,144,149),2);
    // Actual drive direction and quarter-second velocity cue (current velocity, not a predicted stopping distance).
    const float vx=r.driver.velocity.x, vz=r.driver.velocity.z;
    if(std::hypot(vx,vz)>.025f){
        const auto end=p(r.driver.position.x+vx*.25f,0,r.driver.position.z+vz*.25f);
        b.line(footprint,end,boost?RGB(243,145,77):RGB(117,211,212),3);
        b.line({end.x-3,end.y-3},{end.x+3,end.y+3},RGB(152,221,221),2);
        b.line({end.x-3,end.y+3},{end.x+3,end.y-3},RGB(152,221,221),2);
    }
    // Actual-particle depth ordering, includes the driven collider as one sprite.
    struct Entry{float depth;const ParticleSample* grain;};
    std::vector<Entry> draw;draw.reserve(r.sample.size()+1);
    for(const auto& g:r.sample)draw.push_back({a.depth(g.position),&g});
    if(r.level!=14)draw.push_back({a.depth(r.driver.position),nullptr});
    std::stable_sort(draw.begin(),draw.end(),[](auto x,auto y){return x.depth<y.depth;});
    GdiFlush();
    for(auto e:draw){
        if(!e.grain){
            auto q=a.point(r.driver.position);
            int rad=std::max(3,int(a.scale()*profile(r.driver.rig).radius+.5f));
            b.disk(q.x,q.y,rad+2,{.52f,.69f,.71f},true);
            b.disk(q.x,q.y,rad,r.driver.rig==Rig::BroadRoller?Vec3{.54f,.39f,.19f}:r.driver.rig==Rig::HighStriker?Vec3{.26f,.55f,.62f}:Vec3{.34f,.43f,.45f},true);
            continue;
        }
        const auto& g=*e.grain;if(g.material>=unsigned(r.scene.matCount))continue;
        auto q=a.point(g.position);
        const auto& c=r.scene.mat[g.material].color;
        const float varied=.87f+.18f*float((g.id*37)%59)/58.f;
        const int protectedGroup=r.arcade.protectedIndex();
        const bool protectedGrain=r.level==15&&protectedGroup>=0&&g.source==arcadeTargetFirst+unsigned(protectedGroup);
        const Vec3 colour=protectedGrain?Vec3{.25f*varied,.79f*varied,.43f*varied}:Vec3{c[0]*varied,c[1]*varied,c[2]*varied};
        b.disk(q.x,q.y,std::max(1,int(a.scale()*g.radius+.65f)),colour,g.source==cargoId);
    }
    const auto ball=a.point(r.driver.position);
    const auto cargo=a.point(r.driver.cargo);
    // Guide lines identify the actual player and cargo without hiding the contact zone.
    if(r.level!=14)b.line({ball.x,ball.y-32},{ball.x,ball.y-52},RGB(141,218,224),2);
    if(!r.arcadeMode())b.line({cargo.x,cargo.y-17},{cargo.x,cargo.y-35},RGB(243,187,71),2);
    b.fill(0,0,w,103,RGB(20,27,32));b.line({0,102},{w,102},RGB(62,82,88));
    const int tabStart=w-335;
    for(int i=1;i<=4;++i){
        int x=tabStart+(i-1)*80;
        b.fill(x,12,74,22,i==r.level?RGB(42,95,91):RGB(35,49,53));
        b.text(x+8,14,i==1?L"1 SLUICE":i==2?L"2 NET":i==3?L"3 MUD":L"4 SMASH",RGB(185,219,215),12,FW_BOLD);
    }
    b.text(20,12,r.arcadeMode()?(r.level==16?L"GRITBREAK  /  ISOLATION WORKS":r.level==15?L"GRITBREAK  /  CUSTOM ARENA":r.level==14?L"GRITBREAK  /  PRESS HALL":r.level==13?L"GRITBREAK  /  CANTILEVER HALL":r.level==12?L"GRITBREAK  /  SCRAP BANK":r.level==11?L"GRITBREAK  /  SILO SPILL":r.level==10?L"GRITBREAK  /  TWIN BINS":r.level==9?L"GRITBREAK  /  TRIPWORKS":r.level==8?L"GRITBREAK  /  TRANSFER WORKS":L"GRITBREAK  /  ARCADE YARD"):r.driver.tailings?L"GRITBREAK  /  TAILINGS LOCK":r.driver.catchhouse?L"GRITBREAK  /  CATCHHOUSE":L"GRITBREAK  /  SLUICE VAULT",RGB(215,235,236),24,FW_BOLD);
    const auto shift=firstShiftBrief(r.tour,r.level,r.arcade,r.paused,r.driver.elapsed);
    if(shift.visible())renderShiftHeader(b,shift);
    else {
    b.text(20,43,r.level==14?L"Q lower / E raise broad hydraulic platen    Tab survey view    Enter pause":L"WASD / arrows  Drive     Shift  Impact boost     Space  Brake     Tab  Survey view",RGB(154,183,185),15);
    b.text(20,64,r.arcadeMode()?L"Q / E  Lift   Enter  Pause   R  Reset   F  Free / contract   1-3 Legacy   4 Arcade":
        L"Q / E  Lower / raise ram     Enter  Pause     R  Restore     1-3 Legacy     4 Arcade     Esc  Exit",RGB(154,183,185),15);
    if(r.arcadeMode())b.text(20,84,r.level==15?L"5/6/7 Rigs / 4 Yard / 1-3 Legacy / C Custom / F free or contract / R restore":r.level==14?L"4 Yard / 1-3 Legacy / F free or contract / P Press Hall / R restore":L"5 Ram / 6 Roller / 7 Striker / 8 Transfer / 9 Tripworks / 0 Twin / B Silo / N Bank / M Tower / P Press",RGB(185,219,215),14);
    if(r.salvage.active)b.text(20,104,L"SALVAGE: breach / settle 100 grains / stop in blue exit within 12s",RGB(101,230,174),13,FW_BOLD);
    else if(r.domino.active)b.text(20,104,L"DOMINO JOB: strike tower from west, retreat to teal bay, watch BOTH trays break",RGB(101,230,174),13,FW_BOLD);
    else if(!r.tour.active)b.text(20,104,L"G: Demolition tour    J: Domino job    K: Silo salvage    I: Isolation Works",RGB(185,219,215),13);
    else {
        const auto count=r.tour.completed;
        const auto label=r.tour.finished()?L"TOUR COMPLETE  2/2  /  "+decimal(r.tour.totalSeconds())+L" s  /  G new tour":
            L"TOUR "+std::to_wstring(count+1)+L"/2  /  "+std::to_wstring(count)+L" banked  /  "+
            (r.arcade.result==ArcadeResult::Cleared?L"H bank & continue":L"R retry stage");
        b.text(20,104,label,RGB(101,230,174),14,FW_BOLD);
    }
    }
    if(r.level==9&&w>=990)b.text(w-515,84,L"Tripworks: lift Striker 53 cm",RGB(185,219,215),13);
    if(r.level==12&&w>=990)b.text(w-280,84,L"Sweep or bypass bank",RGB(185,219,215),13);
    if(r.level==11&&w>=990)b.text(w-320,84,L"Roller: raise slightly, drive left; withdraw",RGB(185,219,215),13);
    if(r.level==10&&w>=990)b.text(w-360,84,L"Twin Bins: lift Striker 53 cm; brake between bins",RGB(185,219,215),13);
    int y=h-100;
    b.fill(0,y,w,100,RGB(20,27,32));b.line({0,y},{w,y},RGB(62,82,88));
    if(shift.visible()){renderShiftOutcome(b,shift,r,y);return;}
    if(r.domino.active){
        const auto& d=r.domino;const auto& e=d.evidence;
        const bool done=d.result==DominoResult::Cleared,failed=d.result!=DominoResult::Active&&!done;
        const wchar_t* status=done?L"DOMINO JOB COMPLETE":d.result==DominoResult::Intervened?L"STRIKE LINE / TRAY CONTACT - RETRY":
           d.result==DominoResult::WrongOrder?L"WRONG COLLAPSE ORDER - RETRY":d.result==DominoResult::Expired?L"TIME UP - RETRY":
           d.result==DominoResult::Invalid?L"INVALID NATIVE STOCK - RETRY":r.paused?L"READY - ENTER TO BEGIN":
           !e.first[0]?L"STRIKE THE GOLD TOWER BASE":!e.first[2]||e.peakFallen<dominoFallenGoal?L"RETREAT - LET PHYSICS BREAK THE TRAYS":L"PARK IN TEAL BAY / SPACE BRAKE";
        b.text(20,y+8,status,done?RGB(101,230,174):failed?RGB(248,112,87):RGB(240,194,99),20,FW_BOLD);
        const wchar_t* names[]={L"TOWER",L"UPPER TRAY",L"LOWER TRAY"};
        const int width=std::max(100,(w-36)/3);
        for(unsigned i=0;i<3;++i){
            const int x=20+int(i)*width;
            b.text(x,y+35,std::wstring(names[i])+L" "+std::to_wstring(d.broken[i])+L"/101",e.first[i]?RGB(101,230,174):RGB(205,221,221),14,FW_BOLD);
            b.fill(x,y+54,width-15,5,RGB(53,65,67));b.fill(x,y+54,int((width-15)*std::min(1.f,d.broken[i]/101.f)),5,e.first[i]?RGB(101,230,174):RGB(240,194,99));
        }
        b.text(20,y+72,L"Fallen tower grains "+std::to_wstring(e.peakFallen)+L"/500   |   "+decimal(r.driver.elapsed)+L"/15s   |   "+
            (done?L"R run again":L"D/Right + Shift strike, A/Left retreat, Space brake; never cross orange line"),RGB(185,219,215),13);
        return;
    }
    if(r.arcadeMode()){
        const auto& ar=r.arcade;
        const auto state=ar.result;
        const bool met=state==ArcadeResult::Cleared, failed=state==ArcadeResult::Expired||state==ArcadeResult::Invalid||state==ArcadeResult::Collateral;
        std::wstring status=met?L"DESTRUCTION CONTRACT CLEARED":state==ArcadeResult::Expired?L"TIME UP / PARTIAL SCORE":
            state==ArcadeResult::Collateral?L"CORE DAMAGED / RETRY":state==ArcadeResult::Invalid?L"INVALID SIMULATION / RESET":r.paused?L"ARCADE READY / PAUSED":
            ar.freeSmash?L"FREE SMASH / UNRANKED":r.level==15?L"DAMAGE AUTHORED TARGET GROUPS":r.level==14?L"CRUSH BOTH TEST BEAMS":r.level==13?L"DEMOLISH TOWER AND TRAYS":r.level==11?L"DEMOLISH GATE AND APRON":(r.level==8||r.level==9||r.level==10||r.level==11)?L"DEMOLISH CARRIER AND RECEIVERS":L"DEMOLISH THREE WALLS";
        if(r.level==16&&!met&&!failed&&!r.paused&&!ar.freeSmash)status=L"BREAK BOTH FLANKS / PROTECT GREEN CORE";
        if(r.level==11&&ar.siloRecoveryCleared&&!failed&&!r.paused)
            status=met?L"CONTRACT + SALVAGE CLEARED":ar.freeSmash?L"FREE SMASH / SALVAGE SECURED":L"SALVAGE SECURED / DEMOLISH";
        if(r.salvage.active)status=r.salvage.result==SalvageResult::Cleared?L"SALVAGE CLEARED":r.salvage.result==SalvageResult::Expired?L"SALVAGE TIME UP":r.salvage.result==SalvageResult::Invalid?L"INVALID SALVAGE / RESET":r.paused?L"SALVAGE READY / PAUSED":L"RECOVER STOCK / WITHDRAW";
        const int protectedGroup=ar.protectedIndex();
        if(r.level==15&&protectedGroup>=0){
            if(state==ArcadeResult::Collateral)status=L"GREEN GROUP DAMAGED / RETRY";
            else if(!met&&!failed&&!r.paused&&!ar.freeSmash)
                status=L"DEMOLISH TARGETS / PROTECT GREEN GROUP "+std::to_wstring(protectedGroup+1);
        }
        if(r.level==15&&r.replay.newBest)status+=L" / NEW BEST";
        b.text(20,y+8,status,(met||(r.salvage.active&&r.salvage.result==SalvageResult::Cleared))?RGB(101,230,174):failed?RGB(248,112,87):RGB(240,194,99),20,FW_BOLD);
        const int bx=std::max(w-300,20);
        b.fill(20,y+39,bx-38,7,RGB(48,62,64));
        const float progress=ar.isolation?.5f*(std::min(1.f,float(ar.brokenBonds[0])/std::max(1u,chainThreshold(ar.totalBonds[0])))+
            std::min(1.f,float(ar.brokenBonds[1])/std::max(1u,chainThreshold(ar.totalBonds[1])))):
            std::clamp(float(ar.broken)/std::max(1u,ar.total),0.f,1.f);
        b.fill(20,y+39,int((bx-38)*progress),7,RGB(224,174,65));
        if(r.level==16)b.text(20,y+50,L"Flanks "+std::to_wstring(ar.brokenBonds[0])+L"/"+std::to_wstring(chainThreshold(ar.totalBonds[0]))+L"  &  "+std::to_wstring(ar.brokenBonds[1])+L"/"+std::to_wstring(chainThreshold(ar.totalBonds[1]))+L"   "+decimal(r.driver.elapsed)+L" / 45 s",RGB(205,221,221),15);
        else b.text(20,y+50,L"Target bonds "+std::to_wstring(ar.broken)+L" / "+std::to_wstring(ar.total)+
            (ar.freeSmash?L"":L"  Goal "+std::to_wstring(ar.required))+L"   "+decimal(r.driver.elapsed)+(ar.contract.enabled?L" / "+std::to_wstring(ar.contract.seconds)+L" s":L" s"),RGB(205,221,221),15);
        if(r.level==16)b.text(20,y+73,L"CORE: "+std::to_wstring(ar.brokenBonds[2])+L" / "+std::to_wstring(isolationDamageLimit(ar.totalBonds[2]))+L" bonds; moved "+std::to_wstring(ar.movedGrains[2])+L"/"+std::to_wstring(isolationMoveLimit(ar.targetGrains[2])),RGB(101,230,174),14);
        else if(r.level==15&&protectedGroup>=0)b.text(20,y+73,L"GREEN "+std::to_wstring(protectedGroup+1)+L": bonds "+
            std::to_wstring(ar.brokenBonds[protectedGroup])+L"/"+std::to_wstring(isolationDamageLimit(ar.totalBonds[protectedGroup]))+
            L"; moved "+std::to_wstring(ar.movedGrains[protectedGroup])+L"/"+std::to_wstring(isolationMoveLimit(ar.targetGrains[protectedGroup]))+
            (ar.freeSmash?L"  (practice)":L"  (loss limits)"),RGB(101,230,174),14);
        else b.text(20,y+73,std::wstring(r.level==14?L"Beam A ":r.level==13?L"Tower ":r.level==11?L"Gate ":r.level==10?L"Bin A ":r.level==9?L"Carrier ":L"Wall 1 ")+std::to_wstring(ar.brokenBonds[0])+
            (r.level==14?L"  /  Beam B ":r.level==13?L"  /  Upper tray ":r.level==11?L"  /  Apron A ":r.level==10?L"  /  Bin B ":r.level==9?L"  /  Tray ":L"  /  2 ")+std::to_wstring(ar.brokenBonds[1])+
            (r.level==14?L"  /  Other ":r.level==13?L"  /  Lower tray ":r.level==11?L"  /  Apron B ":r.level==10?L"  /  Tiles ":r.level==9?L"  /  Trip tiles ":L"  /  3 ")+std::to_wstring(ar.brokenBonds[2])+L"     "+(ar.freeSmash?L"Explore":ar.contract.enabled?L"Hit "+std::to_wstring(ar.contract.groups)+L" targets; move "+std::to_wstring(ar.contract.displaced):L"Hit 2+ targets; move 100 grains"),RGB(135,172,175),14);
        b.text(bx,y+12,std::wstring(r.level==14?L"PLATEN  ":r.rig==Rig::BroadRoller?L"BROAD ROLLER  ":r.rig==Rig::HighStriker?L"HIGH STRIKER  ":L"HEAVY RAM  ")+(r.level==14?decimal(r.platen*100)+L" cm":decimal(std::hypot(r.driver.velocity.x,r.driver.velocity.z))+L" m/s"),RGB(156,218,221),14,FW_BOLD);
        b.text(bx,y+36,((r.level==9||r.level==10||r.level==11)?L"LIFT "+decimal((r.driver.position.y-profile(r.rig).radius)*100)+L"cm  /  MOVING ":L"MOVING >0.15 m/s   ")+std::to_wstring(ar.moving),RGB(205,221,221),14);
        if(r.level==11){
            b.text(bx,y+58,L"APRON "+std::to_wstring(r.apronStock)+L" / HELD "+std::to_wstring(ar.siloRecovered)+L"/"+std::to_wstring(siloRecoveryGoal),
                ar.siloRecoveryCleared?RGB(101,230,174):RGB(205,221,221),14);
        } else if(r.level==16)b.text(bx,y+58,L"FLANKS MOVED "+std::to_wstring(ar.movedGrains[0])+L"/50 & "+std::to_wstring(ar.movedGrains[1])+L"/50",RGB(205,221,221),14);
        else b.text(bx,y+58,r.level==12?L"STOCK LOAD  "+std::to_wstring(int(r.stockLoad*100))+L"%":L"DISPLACED TARGET   "+std::to_wstring(ar.displacedTargets()),RGB(205,221,221),14);
        const auto chainText=ar.freeSmash?L"PRACTICE x"+std::to_wstring(ar.chainLength)+L" BEST "+std::to_wstring(ar.bestChain):
            L"CHAIN x"+std::to_wstring(ar.chainLength)+L" BEST "+std::to_wstring(ar.bestChain)+L" +"+std::to_wstring(ar.chainBonus);
        if(r.level==15&&ar.contract.enabled){
            const auto& record=r.replay.record(r.rig);
            b.text(bx,y+78,L"BEST "+(record.bestTicks?decimal(record.bestTicks*frameDt)+L"s":L"--")+L" / "+std::to_wstring(record.clears)+L" of "+std::to_wstring(record.finishes)+L" clears",RGB(135,172,175),12);
        }else b.text(bx,y+78,L"GRAINS "+std::to_wstring(r.sample.size())+L"  /  "+chainText,
            ar.chainLength>1?RGB(240,194,99):RGB(135,172,175),12,ar.chainLength>1?FW_BOLD:FW_NORMAL);
        return;
    }
    auto state=r.driver.result;
    std::wstring status=state==Result::Deposited?L"SALVAGE SECURED":state==Result::Lost?L"CARGO LOST":state==Result::Expired?L"VAULT TIMEOUT":
        r.paused?L"READY / PAUSED":r.driver.tailings&&r.driver.tailInCatch>tailLimit?L"CONTAMINATED / CLEAR BAY":L"EXCAVATING";
    COLORREF c=state==Result::Deposited?RGB(101,230,174):state==Result::Lost||state==Result::Expired?RGB(255,112,87):RGB(240,194,99);
    b.text(20,y+10,status,c,20,FW_BOLD);
    const int bx=std::max(w-237,20);
    const float ratio=r.driver.cargoCount?float(r.seated)/r.driver.cargoCount:0.f;
    b.fill(20,y+40,bx-39,6,RGB(48,62,64));
    b.fill(20,y+40,int((bx-39)*std::clamp(ratio,0.f,1.f)),6,RGB(224,174,65));
    b.text(20,y+49,L"Cargo "+std::to_wstring(r.seated)+L" / "+std::to_wstring(r.driver.cargoCount)+
        L"    Bonds "+std::to_wstring(r.driver.breaks)+L"    "+decimal(r.driver.elapsed)+L" s",RGB(205,221,221),15);
    b.text(20,y+72,state!=Result::Playing?L"R retry  /  1-3 select vault":r.paused?L"Enter to begin  /  Q E lift  /  Tab survey":
        std::wstring(L"NEXT: ")+gateLabel(r.driver.receiverGate()),RGB(135,172,175),14,FW_BOLD);
    b.fill(bx,y+16,199,7,RGB(48,62,64));
    b.fill(bx,y+16,int(199*std::min(1.f,r.driver.dwell/requiredDwell)),7,RGB(83,211,153));
    const float speed=std::hypot(r.driver.velocity.x,r.driver.velocity.z);
    b.text(bx,y+31,L"LIFT "+decimal((r.driver.position.y-(r.driver.catchhouse?catchStart.y:ballRadius))*100)+L" cm / "+decimal(speed)+L" m/s",RGB(156,218,221),14,FW_BOLD);
    b.text(bx,y+51,r.driver.tailings?L"TAILINGS "+std::to_wstring(r.driver.tailInCatch)+L" / "+std::to_wstring(tailLimit)+L" MAX":r.driver.catchhouse?L"NET SAG "+decimal(r.driver.netSag*100)+L" cm":boost?L"IMPACT BOOST":L"PRECISION DRIVE",boost?RGB(248,139,83):RGB(153,183,186),14);
    b.text(bx,y+72,L"RAM "+std::wstring(r.driver.ramClear?L"CLEAR":L"NEAR CARGO")+L"  /  "+(r.driver.cargoSlow?L"STILL":L"MOVING"),
        r.driver.ramClear&&r.driver.cargoSlow?RGB(101,230,174):RGB(240,194,99),12,FW_BOLD);
}
// Two orthogonal native-particle previews; editor does not advance the solver.
struct WorkshopLayout {
    int w,h,left=360,cw,ph;
    explicit WorkshopLayout(int width,int height):w(width),h(height),cw(w-left-24),ph((h-106)/2){}
    int top(int panel)const{return 56+panel*(ph+20);}
    int fieldStep()const{return std::clamp((h-181-132)/10,14,27);}
    POINT point(int panel,float x,float yz)const{
        const float u=(x-bayMin.x)/(bayMax.x-bayMin.x);
        const float v=panel?1.f-yz/bayMax.y:(yz-bayMin.z)/(bayMax.z-bayMin.z);
        return {left+8+int(u*(cw-16)),top(panel)+26+int(v*(ph-34))};
    }
    struct Pointer {bool front;float x,yz;};
    std::optional<Pointer> pointer(int px,int py)const{
        for(int panel=0;panel<2;++panel){
            const int dx=px-left-8,dy=py-top(panel)-26;
            if(cw<=16||ph<=34||dx<0||dx>cw-16||dy<0||dy>ph-34)continue;
            const float u=float(dx)/(cw-16),v=float(dy)/(ph-34);
            return Pointer{panel!=0,bayMin.x+u*(bayMax.x-bayMin.x),panel?(1.f-v)*bayMax.y:bayMin.z+v*(bayMax.z-bayMin.z)};
        }
        return std::nullopt;
    }
    bool press(ArenaWorkshop& a,int px,int py)const{
        if(auto p=pointer(px,py))return a.beginDrag(p->front,p->x,p->yz);
        click(a,px,py);return false;
    }
    bool move(ArenaWorkshop& a,int px,int py)const{
        if(auto p=pointer(px,py))return a.dragTo(p->front,p->x,p->yz);
        return false;
    }
    bool release(ArenaWorkshop& a,int px,int py)const{
        if(auto p=pointer(px,py))return a.finishDrag(p->front,p->x,p->yz);
        a.cancelDrag();return false;
    }
    bool click(ArenaWorkshop& a,int px,int py)const{
        if(px>=12&&px<345&&py>=131){
            const int f=(py-131)/fieldStep();
            if(f<int(a.fields())){a.field=size_t(f);return true;}
        }
        if(auto p=pointer(px,py))return a.selectAt(p->front,p->x,p->yz);
        return false;
    }
};
void renderWorkshopContractBudget(Bitmap& b,const WorkshopContractBudget& a){
    const auto gold=RGB(242,194,118),muted=RGB(153,181,182),ink=RGB(226,235,232),green=RGB(81,201,114);
    b.clear(RGB(14,19,23));
    b.text(20,16,L"WORKSHOP / CONTRACT BUDGET",gold,25,FW_BOLD);
    b.text(20,50,a.custom?L"Custom timed contract / staged native starting census":L"Standard timed rules / this authored start defaults to free smash",muted,16);
    b.text(20,83,L"Fracture: "+std::to_wstring(a.requiredBonds)+L" of "+std::to_wstring(a.eligibleBonds)+L" eligible bonds",ink,20,FW_BOLD);
    b.text(20,114,L"Displace: "+std::to_wstring(a.requiredMoved)+L" of "+std::to_wstring(a.eligibleMovable)+L" movable target grains",ink,17);
    b.text(20,142,L"Damage "+std::to_wstring(a.requiredGroups)+L" of "+std::to_wstring(a.eligibleGroups)+L" independent groups   |   "+std::to_wstring(a.seconds)+L" simulation seconds",ink,17);
    const int c1=20,c2=b.w*39/100,c3=b.w*66/100;
    b.text(c1,190,L"Target role",muted,15,FW_BOLD);
    b.text(c2,190,L"Eligible bonds",muted,15,FW_BOLD);
    b.text(c3,190,L"Movable grains",muted,15,FW_BOLD);
    for(unsigned i=0;i<arcadeTargetCount;++i){
        const int y=220+int(i)*38;const bool protect=int(i)==a.protectedIndex;
        b.fill(14,y-4,b.w-28,33,RGB(32,43,46));
        b.text(c1,y,L"Group "+std::to_wstring(i+1)+(protect?L" / PROTECT":a.bonds[i]?L" / target":L" / absent"),protect?green:ink,16,FW_BOLD);
        b.text(c2,y,std::to_wstring(a.bonds[i]),ink,16);
        b.text(c3,y,std::to_wstring(a.movable[i]),ink,16);
    }
    if(a.protectedIndex>=0)b.text(20,344,L"COLLATERAL LOSS AT "+std::to_wstring(a.protectedBondLoss)+L" broken bonds OR "+std::to_wstring(a.protectedMoveLoss)+L" moved grains",green,16,FW_BOLD);
    b.text(20,376,L"Loose stock: "+std::to_wstring(a.looseStock)+L" grains (not counted as target displacement)",muted,15);
    b.text(20,407,a.feasible?L"Census permits these thresholds; a successful drive is not guaranteed.":L"WARNING: native census cannot satisfy these thresholds.",a.feasible?ink:RGB(255,166,109),16);
    b.text(20,438,L"Only a physical playtest establishes clearability.",muted,15);
    b.text(20,b.h-37,L"V / Esc: return to exact unchanged staged layout",gold,16,FW_BOLD);
}
void renderWorkshop(Bitmap& b,const ArenaWorkshop& a,const std::wstring& shelf=L""){
    if(a.contractBudget){renderWorkshopContractBudget(b,*a.contractBudget);return;}
    const WorkshopLayout layout(b.w,b.h);const int w=b.w,h=b.h,left=layout.left,cw=layout.cw,ph=layout.ph;
    const auto gold=RGB(242,194,118),muted=RGB(153,181,182),ink=RGB(226,235,232);
    b.clear(RGB(14,19,23));
    b.text(18,12,L"ARENA WORKSHOP",gold,25,FW_BOLD);
    b.text(18,44,L"Click / drag   |   V contract budget",muted);
    b.text(18,61,shelf.empty()?L"PgUp/PgDn copies; L load":shelf,muted,12);
    b.text(left,38,L"Z undo "+std::to_wstring(a.undoCount())+L"   Y redo "+std::to_wstring(a.redoCount()),gold,14);
    const auto moving=a.movementRows();
    if(a.groupMoving())b.text(left+212,38,L"G GROUP: "+std::to_wstring(moving.size())+L" solids",RGB(119,235,231),14,FW_BOLD);
    else b.text(left+212,38,L"G: target group move",muted,14);
    auto ws=[](const std::string& str){return std::wstring(str.begin(),str.end());};
    b.text(18,78,L"Object "+std::to_wstring(a.row+1)+L" / "+std::to_wstring(a.rows()),ink,18,FW_BOLD);
    b.text(18,104,a.row==0?L"Seed / contract settings":a.isSolid()?L"Solid / target "+std::to_wstring(a.draft.solids[a.row-1].target):L"Finite loose stock",gold);
    const int fieldStart=132,fieldStep=layout.fieldStep();
    const int fieldFont=fieldStep<22?12:16;
    for(size_t f=0;f<a.fields();++f){
        const int y=fieldStart+fieldStep*int(f);
        if(f==a.field)b.fill(12,y-1,333,fieldStep-2,RGB(47,67,67));
        b.text(18,y,ws(a.fieldName(f)),f==a.field?gold:ink,fieldFont);
        b.text(255,y,std::to_wstring(a.value(f)),f==a.field?gold:ink,fieldFont);
    }
    b.text(18,h-174,L"W/X A/D Q/E move   G group",muted,14);
    b.text(18,h-151,L"Up/Down object   Left/Right field",muted,14);
    b.text(18,h-128,a.groupMoving()?L"F single / Shift+F new group   I/O insert":L"+/- edit / Shift x5   I/O insert / F clone",muted,14);
    b.text(18,h-105,a.groupMoving()?L"R/Shift+R turn   Del   S save   L load":L"R rotate   Del remove   S save   L load",muted,14);
    b.text(18,h-82,L"Enter apply (paused)   Esc discard",gold,14);
    b.text(18,h-49,ws(a.status),ink,14);
    // Colour by actual source identity; selected authored bounds are overlaid.
    auto colour=[&](uint32_t source){
        const auto protectedGroup=a.draft.contract.protectedGroup;
        if(a.draft.contract.enabled&&protectedGroup>0&&source==arcadeTargetFirst+unsigned(protectedGroup-1))return RGB(81,201,114);
        return source==arcadeStockId?RGB(218,173,91):source==arcadeTargetFirst?RGB(208,108,75):
            source==arcadeTargetFirst+1?RGB(116,186,207):source==arcadeTargetFirst+2?RGB(170,148,214):RGB(85,130,130);
    };
    for(int panel=0;panel<2;++panel){
        const int top=layout.top(panel);
        b.fill(left,top,cw,ph,RGB(32,43,46));
        b.text(left+8,top+4,panel?L"FRONT / HEIGHT":L"PLAN / DEPTH",muted,14,FW_BOLD);
        for(size_t i=0;i<a.preview.pos.size();++i){
            const auto p=a.preview.pos[i];
            const float u=(p.x-bayMin.x)/(bayMax.x-bayMin.x);
            const float v=panel?1.f-p.y/bayMax.y:(p.z-bayMin.z)/(bayMax.z-bayMin.z);
            const int x=left+8+int(u*(cw-16)),y=top+26+int(v*(ph-34));
            const auto c=colour(a.preview.source[i]);
            const auto pixel=(uint32_t(GetRValue(c))<<16)|(uint32_t(GetGValue(c))<<8)|GetBValue(c);
            if(x>=0&&x+1<w&&y>=0&&y+1<h){b.px[size_t(y)*w+x]=pixel;b.px[size_t(y)*w+x+1]=pixel;b.px[size_t(y+1)*w+x]=pixel;b.px[size_t(y+1)*w+x+1]=pixel;}
        }
        auto outline=[&](ArenaWorkshop::Bounds bounds,COLORREF colour,int thickness){
            const float v0=panel?bounds.y0:bounds.z0,v1=panel?bounds.y1:bounds.z1;
            // Clip the proposed extent to the display pane, not to authored geometry.
            const int saved=SaveDC(b.dc);
            IntersectClipRect(b.dc,left+8,top+26,left+cw-8,top+ph-8);
            const auto p0=layout.point(panel,bounds.x0,v0),p1=layout.point(panel,bounds.x1,v0),
                       p2=layout.point(panel,bounds.x1,v1),p3=layout.point(panel,bounds.x0,v1);
            b.line(p0,p1,colour,thickness);b.line(p1,p2,colour,thickness);
            b.line(p2,p3,colour,thickness);b.line(p3,p0,colour,thickness);
            if(saved)RestoreDC(b.dc,saved);
        };
        for(const auto r:moving)outline(a.bounds(r),r==a.row?gold:RGB(119,235,231),2);
        if(a.drag&&(a.drag->dx||a.drag->dy||a.drag->dz))
            for(const auto r:moving)outline(a.dragBounds(r),RGB(119,235,231),3);
    }
    b.text(left,14,std::to_wstring(a.preview.pos.size())+L" grains / "+std::to_wstring(a.preview.links.size())+L" links",ink,17,FW_BOLD);
}
struct Window {
    Run run;
    std::optional<ArenaWorkshop> workshop;
    std::filesystem::path savedWorkshop,workshopDirectory=L".";
    std::vector<std::filesystem::path> shelf;
    void refreshShelf(int delta=0){
        shelf=workshopCopies(workshopDirectory);
        if(shelf.empty()){savedWorkshop.clear();return;}
        auto it=std::find(shelf.begin(),shelf.end(),savedWorkshop);
        int n=it==shelf.end()?int(shelf.size())-1:int(it-shelf.begin())+delta;
        savedWorkshop=shelf[size_t(std::clamp(n,0,int(shelf.size())-1))];
    }
    std::wstring shelfLabel()const{
        return shelf.empty()?L"No saved copies (S saves)":savedWorkshop.filename().wstring()+L"   PgUp/PgDn / L";
    }
    void openWorkshop(){
        release();run.paused=true;
        workshop.emplace(run.custom?*run.custom:workshopStarter());
        refreshShelf();
    }
    void workshopKey(WPARAM k){
        if(!workshop)return;
        auto& a=*workshop;
        if(a.drag){a.cancelDrag();if(k==VK_ESCAPE)return;}
        if(a.contractBudget){if(k==VK_ESCAPE||k=='V')a.closeContractBudget();return;}
        if(k=='V'){a.openContractBudget();return;}
        if(k==VK_ESCAPE||k=='T'){workshop.reset();release();return;}
        if(k==VK_RETURN){run.custom=a.draft;run.selectLevel(15);workshop.reset();release();top=false;return;}
        if(k==VK_UP)a.selectRow(-1);
        if(k==VK_DOWN)a.selectRow(1);
        if(k==VK_LEFT)a.selectField(-1);
        if(k==VK_RIGHT)a.selectField(1);
        const int delta=(GetKeyState(VK_SHIFT)&0x8000)?5:1;
        if(k==VK_ADD||k==VK_OEM_PLUS)a.change(delta);
        if(k==VK_SUBTRACT||k==VK_OEM_MINUS)a.change(-delta);
        if(k=='W')a.nudge(0,0,-delta);
        if(k=='X')a.nudge(0,0,delta);
        if(k=='A')a.nudge(-delta,0,0);
        if(k=='D')a.nudge(delta,0,0);
        if(k=='Q')a.nudge(0,-delta,0);
        if(k=='E')a.nudge(0,delta,0);
        if(k=='F'){if(delta==5)a.duplicateGroup();else a.duplicate();}
        if(k=='G')a.toggleGroupMove();
        if(k=='R')a.quarterTurn(delta==5);
        if(k==VK_DELETE)a.remove();
        if(k=='Z')a.undo();
        if(k=='Y')a.redo();
        if(k=='I')a.add(false);
        if(k=='O')a.add(true);
        if(k==VK_PRIOR||k==VK_NEXT){refreshShelf(k==VK_PRIOR?-1:1);a.status="Selected copy; L loads, Enter applies";return;}
        if(k=='S'){
            std::ostringstream out;a.exportTo(out);const auto data=out.str();
            for(int n=1;n<=999;++n){
                const auto name=workshopDirectory/(L"workshop-"+std::to_wstring(n)+L".arena");
                HANDLE f=CreateFileW(name.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
                if(f==INVALID_HANDLE_VALUE){if(GetLastError()==ERROR_FILE_EXISTS)continue;a.status="Save failed";return;}
                DWORD written=0;const bool ok=WriteFile(f,data.data(),DWORD(data.size()),&written,nullptr)&&written==data.size();
                CloseHandle(f);
                if(!ok){DeleteFileW(name.c_str());a.status="Save failed";return;}
                savedWorkshop=name;refreshShelf();a.status="Saved workshop-"+std::to_string(n)+".arena";return;
            }
            a.status="No unused workshop filename";
        }
        if(k=='L'){
            if(savedWorkshop.empty()){a.status="No saved copies; S saves";return;}
            // Do not follow a copy that vanished or was replaced by a link.
            std::error_code ec; if(!std::filesystem::is_regular_file(std::filesystem::symlink_status(savedWorkshop,ec))||ec){
                a.status="Saved copy unavailable; use PgUp/PgDn";return;
            }
            std::ifstream in(savedWorkshop);
            if(!in){a.status="Could not open saved copy";return;}
            a.import(in);
        }
    }
    bool up=false,down=false,left=false,right=false,boost=false,brake=false,top=false,raise=false,lower=false;
    double carry=0;
    std::chrono::steady_clock::time_point last=std::chrono::steady_clock::now();
    void release(){up=down=left=right=boost=brake=raise=lower=false;}
    void key(WPARAM k,bool held){
        switch(k){case 'W':case VK_UP:up=held;break;case 'S':case VK_DOWN:down=held;break;
        case 'A':case VK_LEFT:left=held;break;case 'D':case VK_RIGHT:right=held;break;
        case 'Q':lower=held;break;case 'E':raise=held;break;case VK_SHIFT:boost=held;break;case VK_SPACE:brake=held;break;}
    }
    void update(){
        auto now=std::chrono::steady_clock::now();const auto elapsed=std::chrono::duration<double>(now-last).count(); last=now;
        if(workshop||run.paused||!run.playing()){carry=0;return;}
        carry+=std::min(.07,elapsed);
        for(int i=0;i<2&&carry>=frameDt;++i,carry-=frameDt){
            const float gain=run.driveGain(boost);
            run.advance((float(right)-float(left))*gain,(float(down)-float(up))*gain,brake,float(raise)-float(lower));
        }
        carry=std::min(carry,double(frameDt));
    }
};
int workshopWitness(){
    auto same=[](const Scene& a,const Scene& b){
        if(a.pos.size()!=b.pos.size()||a.source!=b.source||a.phase!=b.phase||a.groupStart!=b.groupStart||a.links.size()!=b.links.size())return false;
        for(size_t i=0;i<a.pos.size();++i){const auto x=a.pos[i],y=b.pos[i];if(x.x!=y.x||x.y!=y.y||x.z!=y.z||x.w!=y.w)return false;}
        for(size_t i=0;i<a.links.size();++i){const auto x=a.links[i],y=b.links[i];if(x.a!=y.a||x.b!=y.b||x.rest!=y.rest||x.material!=y.material||x.weaker!=y.weaker)return false;}
        return true;
    };
    Window v;const auto before=v.run.level;const auto original=v.run.scene;
    v.openWorkshop();
    if(!v.workshop||!v.run.paused)return 41;
    const auto starter=v.workshop->preview;
    v.workshopKey('Z');v.workshopKey('Y');
    if(!same(starter,v.workshop->preview)||v.workshop->undoCount()||v.workshop->redoCount())return 51;
    v.workshopKey('D');v.workshopKey('F'); // seed row refuses object commands
    if(!same(starter,v.workshop->preview)||v.workshop->undoCount())return 62;
    v.workshopKey(VK_DOWN);v.workshopKey('D');const auto moved=v.workshop->preview;
    if(same(starter,moved)||moved.pos.size()!=starter.pos.size())return 63;
    v.workshopKey('F');const auto duplicate=v.workshop->preview;
    if(duplicate.pos.size()!=starter.pos.size()+5*20*28||v.workshop->row!=v.workshop->draft.solids.size())return 64;
    Bitmap b(1120,760);renderWorkshop(b,*v.workshop);if(!b.save("workshop-clone.bmp"))return 65;
    v.workshopKey('Z');if(!same(v.workshop->preview,moved))return 66;
    v.workshopKey('Z');if(!same(v.workshop->preview,starter))return 67;
    v.workshopKey('Y');v.workshopKey('Y');if(!same(v.workshop->preview,duplicate))return 68;
    v.workshopKey(VK_ESCAPE);
    if(v.workshop||!same(v.run.scene,original))return 69;
    v.openWorkshop();
    for(size_t i=0;i<=v.workshop->draft.solids.size();++i)v.workshopKey(VK_DOWN);
    const auto o=v.workshop->draft.stock.front();v.workshopKey('X');
    const auto n=v.workshop->draft.stock.front();
    if(n.z<=o.z||n.z-o.z!=n.hiZ-o.hiZ||n.count!=o.count||
       v.workshop->preview.pos.size()!=starter.pos.size()||same(v.workshop->preview,starter))return 70;
    v.workshopKey('Z');if(!same(v.workshop->preview,starter))return 71;
    v.workshopKey(VK_ESCAPE);v.openWorkshop();
    v.workshopKey(VK_DOWN);v.workshopKey(VK_RIGHT);v.workshopKey(VK_RIGHT);v.workshopKey(VK_RIGHT);
    v.workshopKey(VK_ADD);const auto seam=v.workshop->preview;
    if(same(starter,seam)||seam.pos.size()!=starter.pos.size())return 52;
    v.workshopKey('O');v.workshopKey('S');
    if(v.savedWorkshop.empty())return 42;
    const auto saved=v.workshop->preview;const auto expected=saved.pos.size();
    if(expected!=starter.pos.size()+100)return 53;
    v.workshopKey(VK_ADD);const auto larger=v.workshop->preview;v.workshopKey('L');
    if(!same(v.workshop->preview,saved))return 43;
    v.workshopKey('Z');if(!same(v.workshop->preview,larger))return 49;
    renderWorkshop(b,*v.workshop);if(!b.save("workshop-undo.bmp"))return 54;
    v.workshopKey('Y');if(!same(v.workshop->preview,saved))return 50;
    renderWorkshop(b,*v.workshop);if(!b.save("workshop-stage.bmp"))return 44;
    v.workshopKey('Z');v.workshopKey('Z'); // undo reopen and extra stock increment
    if(!same(v.workshop->preview,saved)||v.workshop->redoCount()!=2)return 55;
    v.workshopKey(VK_SUBTRACT); // last stock would become empty: rejected
    if(!same(v.workshop->preview,saved)||v.workshop->redoCount()!=2)return 56;
    v.workshopKey(VK_DELETE); // valid divergent edit removes last stock
    if(!same(v.workshop->preview,seam)||v.workshop->redoCount())return 57;
    v.workshopKey('Y');if(!same(v.workshop->preview,seam))return 58;
    v.workshopKey('Z');if(!same(v.workshop->preview,saved))return 59;
    if(!same(v.run.scene,original))return 60;
    v.workshopKey(VK_ESCAPE);
    if(v.workshop||v.run.level!=before||!same(v.run.scene,original))return 45;
    v.openWorkshop();v.workshopKey('L');v.workshopKey(VK_RETURN);
    if(v.workshop||v.run.level!=15||!same(v.run.scene,saved)||!v.run.paused)return 46;
    v.run.reset();if(!same(v.run.scene,saved)||!v.run.paused||v.run.ticks)return 47;
    render(b,v.run,false,false);if(!b.save("workshop-applied.bmp"))return 48;
    std::ofstream receipt("workshop-witness.txt");
    receipt<<"native staged nudge/clone, exact history, discarded transforms, bond-only seam, saved import undo/redo, invalid edit, divergent redo refusal, discard, native apply/reset: exact scene matched; staged grains "<<expected<<" native links "<<v.run.scene.links.size()<<std::endl;
    return receipt?0:61;
}
int workshopShelfWitness(){
    Window writer;writer.openWorkshop();auto& a=*writer.workshop;
    const auto simple=a.preview;writer.workshopKey('S');
    if(writer.savedWorkshop.filename()!=L"workshop-1.arena")return 301;
    writer.workshopKey('O');const auto expanded=a.preview;writer.workshopKey('S');
    if(writer.savedWorkshop.filename()!=L"workshop-2.arena"||expanded.pos.size()!=simple.pos.size()+100)return 302;
    // A later session discovers real older files; unrelated and noncanonical names are ignored.
    {std::ofstream bad("workshop-10.arena");bad<<"invalid copy";}
    {std::ofstream ignored("workshop-03.arena");ignored<<"invalid name";}
    {std::ofstream unrelated("unrelated.arena");unrelated<<"unrelated";}
    writer.workshopKey(VK_ESCAPE);
    Window reader;const auto original=reader.run.scene.pos.size();reader.openWorkshop();
    auto& b=*reader.workshop;if(reader.shelf.size()!=3||reader.savedWorkshop.filename()!=L"workshop-10.arena")return 303;
    const auto start=b.preview.pos.size();reader.workshopKey('L');
    if(b.preview.pos.size()!=start||b.undoCount()||b.redoCount())return 304;
    reader.workshopKey(VK_PRIOR);if(reader.savedWorkshop.filename()!=L"workshop-2.arena")return 305;
    reader.workshopKey('L');if(b.preview.pos.size()!=expanded.pos.size()||b.undoCount()!=1||reader.run.scene.pos.size()!=original)return 306;
    reader.workshopKey(VK_PRIOR);reader.workshopKey('L');
    if(reader.savedWorkshop.filename()!=L"workshop-1.arena"||b.preview.pos.size()!=simple.pos.size()||b.undoCount()!=2)return 307;
    reader.workshopKey('Z');if(b.preview.pos.size()!=expanded.pos.size()||b.redoCount()!=1)return 308;
    reader.workshopKey(VK_NEXT);reader.workshopKey(VK_NEXT);reader.workshopKey('L');
    if(b.preview.pos.size()!=expanded.pos.size()||b.redoCount()!=1)return 309;
    reader.workshopKey(VK_PRIOR);
    Bitmap img(1120,760);renderWorkshop(img,b,reader.shelfLabel());if(!img.save("workshop-shelf.bmp"))return 310;
    reader.workshopKey(VK_RETURN);
    if(reader.workshop||reader.run.level!=15||!reader.run.paused||reader.run.scene.pos.size()!=expanded.pos.size())return 311;
    reader.run.paused=false;for(int i=0;i<6;++i)reader.run.advance(0,0,true);
    const auto stock=std::count_if(reader.run.sample.begin(),reader.run.sample.end(),[](const ParticleSample& p){return p.source==arcadeStockId;});
    if(stock!=3500||reader.run.sim.stats().badParticles)return 312;
    reader.run.reset();if(reader.run.scene.pos.size()!=expanded.pos.size()||reader.run.ticks||!reader.run.paused)return 313;
    std::ofstream out("workshop-shelf-witness.txt");
    out<<"independent copy discovery 1,2,10; malformed refusal and redo retained; native applied "<<expanded.pos.size()<<" grains "<<expanded.links.size()<<" links; stock "<<stock<<" preserved; 6 actual CUDA ticks; reset exact\n";
    return out?0:314;
}
// Actual production pointer mapping, staged rotation, validation, reset and native apply.
int workshopPickWitness(){
    Window v;v.run.selectLevel(4);v.openWorkshop();
    auto& a=*v.workshop;const WorkshopLayout layout(1120,760);
    auto click=[&](int panel,float x,float yz){auto p=layout.point(panel,x,yz);return layout.click(a,p.x,p.y);};
    const auto initial=a.preview.pos.size();
    if(!click(0,-.34f,-.06f)||a.row!=1||a.undoCount())return 101;
    if(!layout.click(a,90,131+7*layout.fieldStep()+3)||a.field!=7)return 102;
    if(!click(1,-.34f,.20f)||a.row!=1)return 103;
    if(!click(0,0,0)||a.row!=5||a.undoCount())return 104;
    if(click(0,-1.25f,.54f)||a.row!=5)return 105;
    if(!click(0,-.34f,-.06f)||a.row!=1)return 106;
    // The low rotated wall conflicts with stock: verify refusal, then raise
    // the editable starting object above the stock before arranging it.
    v.workshopKey('R');if(a.undoCount()||a.draft.solids[0].nx!=5)return 113;
    if(!a.nudge(0,55,0))return 114;
    const auto before=a.draft.solids[0];
    v.workshopKey('R');
    if(a.draft.solids[0].nx!=before.nz||a.draft.solids[0].nz!=before.nx||a.preview.pos.size()!=initial)return 107;
    v.workshopKey('Z');if(a.draft.solids[0].nx!=before.nx||a.redoCount()!=1)return 108;
    v.workshopKey('Y');if(a.draft.solids[0].nx!=before.nz)return 109;
    // The raised/rotated wall and stock overlap in plan, not in elevation.
    if(!click(0,-.18f,-.06f)||a.row!=5)return 115;
    if(!click(0,-.18f,-.06f)||a.row!=1||a.undoCount()!=2)return 116;
    const WorkshopLayout compact(800,540);
    const auto cp=compact.point(1,-.34f,.75f);
    if(!compact.click(a,cp.x,cp.y)||a.row!=1)return 117;
    Bitmap b(1120,760);renderWorkshop(b,a);if(!b.save("workshop-pick-turn.bmp"))return 110;
    const auto expected=a.preview.pos.size();v.workshopKey(VK_RETURN);
    if(v.workshop||v.run.level!=15||!v.run.paused||v.run.scene.pos.size()!=expected||v.run.sample.size()!=expected)return 111;
    auto stockCount=[&](){
        unsigned stock=0;std::vector<bool> seen(expected+1,false);
        for(const auto& g:v.run.sample){
            if(!g.id||g.id>expected||seen[g.id]||v.run.scene.source[g.id-1]!=g.source||
               !std::isfinite(g.position.x)||!std::isfinite(g.position.y)||!std::isfinite(g.position.z))return 0u;
            seen[g.id]=true;stock+=g.source==arcadeStockId;
        }
        return stock;
    };
    const auto initialStock=stockCount();
    v.run.paused=false;for(int t=0;t<6;++t)v.run.advance(0,0,true);
    if(v.run.ticks!=6||initialStock!=3400||stockCount()!=initialStock||
       v.run.arcade.stock!=initialStock||v.run.sample.size()!=expected)return 118;
    v.run.reset();if(!v.run.paused||stockCount()!=initialStock||v.run.ticks)return 119;
    std::ofstream receipt("workshop-pick-witness.txt");
    receipt<<"Native pointer mapping (1120x760 and 800x540), overlap cycle, quarter turn, refusal, undo/redo and apply; grains "<<expected
           <<" links "<<v.run.scene.links.size()<<" stock "<<initialStock<<" preserved through six actual CUDA steps and reset; bad identities 0\n";
    return receipt?0:112;
}
int workshopDragWitness(){
    Window v;v.run.selectLevel(4);v.openWorkshop();
    auto& a=*v.workshop;const WorkshopLayout layout(1120,760);
    const auto initial=a.preview.pos.size();const auto oldStock=a.draft.stock[1];
    const auto p=layout.point(0,.72f,0.f),q=layout.point(0,.77f,.04f);
    if(!layout.press(a,p.x,p.y)||a.row!=6||!a.drag)return 201;
    layout.move(a,q.x,q.y);
    if(a.undoCount()||a.draft.stock[1].x!=oldStock.x||a.preview.pos.size()!=initial)return 202;
    const auto offset=*a.drag;
    if(offset.dx<4||offset.dx>6||offset.dz<3||offset.dz>5||offset.dy!=0)return 203;
    Bitmap b(1120,760);renderWorkshop(b,a);if(!b.save("workshop-drag-preview.bmp"))return 204;
    if(!layout.release(a,q.x,q.y)||a.drag||a.undoCount()!=1)return 205;
    auto stock=a.draft.stock[1];
    if(stock.count!=oldStock.count||stock.x!=oldStock.x+offset.dx||stock.hiX!=oldStock.hiX+offset.dx||
       stock.z!=oldStock.z+offset.dz||stock.hiZ!=oldStock.hiZ+offset.dz||a.preview.pos.size()!=initial)return 206;
    if(!a.undo()||a.draft.stock[1].x!=oldStock.x||a.redoCount()!=1)return 207;
    const auto front=layout.point(1,.40f,.26f),up=layout.point(1,.40f,.40f);
    if(!layout.press(a,front.x,front.y)||a.row!=2)return 208;
    layout.move(a,up.x,up.y);v.workshopKey(VK_ESCAPE);
    if(!v.workshop||a.drag||a.redoCount()!=1||a.undoCount())return 209;
    if(!a.redo()||a.draft.stock[1].x!=stock.x)return 210;
    // Release outside the original pane must not apply or create history.
    const auto fresh=layout.point(0,.77f,.04f);
    if(!layout.press(a,fresh.x,fresh.y)||layout.release(a,15,15)||a.drag||a.undoCount()!=1)return 211;
    renderWorkshop(b,a);if(!b.save("workshop-drag-applied.bmp"))return 212;
    v.workshopKey(VK_RETURN);
    if(v.workshop||v.run.level!=15||!v.run.paused||v.run.scene.pos.size()!=initial)return 213;
    v.run.paused=false;for(int t=0;t<6;++t)v.run.advance(0,0,true);
    size_t count=0;std::vector<bool> seen(initial+1,false);
    for(const auto& g:v.run.sample){
        if(!g.id||g.id>initial||seen[g.id]||v.run.scene.source[g.id-1]!=g.source||
           !std::isfinite(g.position.x)||!std::isfinite(g.position.y)||!std::isfinite(g.position.z))return 214;
        seen[g.id]=true;count+=g.source==arcadeStockId;
    }
    if(v.run.ticks!=6||v.run.sample.size()!=initial||count!=3400||v.run.arcade.stock!=3400)return 215;
    std::ofstream receipt("workshop-drag-witness.txt");
    receipt<<"Native pointer helper drag: dx "<<offset.dx<<" cm dz "<<offset.dz
           <<" cm; ghost held descriptor and preview until release, one undo, cancel and redo preserved; "
           <<initial<<" grains / "<<v.run.scene.links.size()<<" links, "
           <<count<<" original stock preserved six CUDA steps, bad identities 0\n";
    return receipt?0:216;
}
// Actual workshop keys and pointer mapping, staged multi-section translation
// and the ordinary apply/reset path. No foreground or authored score edits.
int workshopGroupWitness(){
    Window v;v.run.selectLevel(4);v.openWorkshop();
    auto& a=*v.workshop;
    auto spec=workshopStarter();spec.solids.push_back({0,1,0,65,-3,82,-20,4,5,4});
    if(!a.replace(spec))return 341;
    const auto initial=a.preview;
    const auto last=spec.solids.size(), history=a.undoCount();
    const WorkshopLayout layout(1120,760);
    const auto p=layout.point(1,-.03f,.82f),q=layout.point(1,-.01f,.84f);
    if(!layout.click(a,p.x,p.y)||a.row!=last)return 342;
    v.workshopKey('G');
    if(!a.groupMoving()||a.movementRows()!=std::vector<size_t>{1,last})return 343;
    const auto before=a.draft;
    v.workshopKey('D');
    if(a.draft.solids[0].x!=before.solids[0].x+1||a.draft.solids[last-1].x!=before.solids[last-1].x+1||
       a.undoCount()!=history+1||a.preview.source!=initial.source)return 344;
    v.workshopKey('Z');
    if(a.draft.solids[0].x!=before.solids[0].x||a.redoCount()!=1)return 345;
    if(a.nudge(-50,0,0)||a.redoCount()!=1||a.draft.solids[last-1].x!=before.solids[last-1].x)return 346;
    if(!layout.press(a,p.x,p.y)||!layout.move(a,q.x,q.y)||a.movementRows().size()!=2||a.undoCount()!=history)return 347;
    const auto offset=*a.drag;
    if(offset.dx<1||offset.dx>3||offset.dy<1||offset.dy>3)return 348;
    Bitmap b(1120,760);renderWorkshop(b,a);if(!b.save("workshop-group-preview.bmp"))return 349;
    if(!layout.release(a,q.x,q.y)||a.undoCount()!=history+1||a.redoCount()||
       a.draft.solids[0].x!=before.solids[0].x+offset.dx||a.draft.solids[last-1].x!=before.solids[last-1].x+offset.dx||
       a.draft.solids[0].y!=before.solids[0].y+offset.dy||a.draft.solids[last-1].y!=before.solids[last-1].y+offset.dy)return 350;
    const auto expected=a.preview.pos.size(),links=a.preview.links.size();
    if(a.preview.source!=initial.source||a.preview.phase!=initial.phase)return 351;
    v.workshopKey(VK_RETURN);
    if(v.workshop||v.run.level!=15||!v.run.paused||v.run.scene.pos.size()!=expected||v.run.scene.links.size()!=links)return 352;
    v.run.paused=false;for(int i=0;i<6;++i)v.run.advance(0,0,true);
    auto stockCount=[&](){
        unsigned stock=0;std::vector<bool> seen(expected+1,false);
        for(const auto& g:v.run.sample){
            if(!g.id||g.id>expected||seen[g.id]||v.run.scene.source[g.id-1]!=g.source||
               !std::isfinite(g.position.x)||!std::isfinite(g.position.y)||!std::isfinite(g.position.z))return 0u;
            seen[g.id]=true;stock+=g.source==arcadeStockId;
        }
        return stock;
    };
    if(v.run.ticks!=6||stockCount()!=3400||v.run.arcade.stock!=3400||v.run.sample.size()!=expected||v.run.sim.stats().badParticles!=0)return 353;
    v.run.reset();if(v.run.ticks||!v.run.paused||stockCount()!=3400)return 354;
    std::ofstream out("workshop-group-witness.txt");
    out<<"Target group moved 2 sections (dx "<<offset.dx<<" cm, dy "<<offset.dy<<" cm), atomic negative, undo, native apply and reset; "
       <<expected<<" grains / "<<links<<" links; 3400 stock, zero bad particles\n";
    return out?0:355;
}
LRESULT CALLBACK proc(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_NCCREATE)SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    auto* v=reinterpret_cast<Window*>(GetWindowLongPtrW(wnd,GWLP_USERDATA));
    if(!v)return DefWindowProcW(wnd,msg,wp,lp);
    try{
        switch(msg){
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            RECT rc{};GetClientRect(wnd,&rc);PAINTSTRUCT ps{};HDC target=BeginPaint(wnd,&ps);
            if(rc.right>=540&&rc.bottom>=350){Bitmap b(rc.right,rc.bottom);if(v->workshop)renderWorkshop(b,*v->workshop,v->shelfLabel());else render(b,v->run,v->top,v->boost);BitBlt(target,0,0,b.w,b.h,b.dc,0,0,SRCCOPY);}
            EndPaint(wnd,&ps);return 0;}
        case WM_GETMINMAXINFO:{auto* m=reinterpret_cast<MINMAXINFO*>(lp);m->ptMinTrackSize={800,540};return 0;}
        case WM_LBUTTONDOWN:
            if(v->workshop){
                if(v->workshop->contractBudget)return 0;
                RECT rc{};GetClientRect(wnd,&rc);
                if(WorkshopLayout(rc.right,rc.bottom).press(*v->workshop,int(short(LOWORD(lp))),int(short(HIWORD(lp)))))SetCapture(wnd);
                InvalidateRect(wnd,nullptr,FALSE);return 0;
            }
            break;
        case WM_MOUSEMOVE:
            if(v->workshop&&v->workshop->drag){
                RECT rc{};GetClientRect(wnd,&rc);
                WorkshopLayout(rc.right,rc.bottom).move(*v->workshop,int(short(LOWORD(lp))),int(short(HIWORD(lp))));
                InvalidateRect(wnd,nullptr,FALSE);return 0;
            }
            break;
        case WM_LBUTTONUP:
            if(v->workshop&&v->workshop->drag){
                RECT rc{};GetClientRect(wnd,&rc);
                WorkshopLayout(rc.right,rc.bottom).release(*v->workshop,int(short(LOWORD(lp))),int(short(HIWORD(lp))));
                if(GetCapture()==wnd)ReleaseCapture();
                InvalidateRect(wnd,nullptr,FALSE);return 0;
            }
            break;
        case WM_CAPTURECHANGED:
        case WM_CANCELMODE:
        case WM_SIZE:
            if(v->workshop&&v->workshop->drag){
                v->workshop->cancelDrag();
                if(GetCapture()==wnd)ReleaseCapture();
                InvalidateRect(wnd,nullptr,FALSE);
            }
            break;
        case WM_TIMER:v->update();InvalidateRect(wnd,nullptr,FALSE);return 0;
        case WM_KEYDOWN:
            if(v->workshop){if(!(lp&(1LL<<30)))v->workshopKey(wp);
                if((!v->workshop||!v->workshop->drag)&&GetCapture()==wnd)ReleaseCapture();
                InvalidateRect(wnd,nullptr,FALSE);return 0;}
            if(wp=='T'&&!(lp&(1LL<<30))){v->openWorkshop();InvalidateRect(wnd,nullptr,FALSE);return 0;}
            v->key(wp,true);
            if(!(lp&(1LL<<30))){
                if(wp==VK_RETURN)v->run.paused=!v->run.paused;
                if(wp==VK_TAB)v->top=!v->top;
                if(wp=='R'){v->run.retry();v->release();}
                if(wp=='G'){v->run.startTour();v->release();v->top=false;}
                if(wp=='I'){v->run.selectLevel(16);v->release();v->top=false;}
                if(wp=='J'){v->run.startDomino();v->release();v->top=false;}
                if(wp=='K'){v->run.startSalvage();v->release();v->top=false;}
                if(wp=='H'&&v->run.bankTour()){v->release();v->top=false;}
                if(wp=='1'||wp=='2'||wp=='3'||wp=='4'||wp=='8'||wp=='9'||wp=='0'){v->run.selectLevel(wp=='0'?10:int(wp-'0'));v->release();v->top=false;}
                if(wp=='C'&&v->run.custom){v->run.selectLevel(15);v->release();v->top=false;}
                if(wp=='P'){v->run.selectLevel(14);v->release();v->top=false;}
                if(wp=='M'){v->run.selectLevel(13);v->release();v->top=false;}if(wp=='N'){v->run.selectLevel(12);v->release();v->top=false;}
                if(wp=='B'){v->run.selectLevel(11);v->release();v->top=false;}
                if(wp>='5'&&wp<='7'&&v->run.arcadeMode()){v->run.selectRig(static_cast<Rig>(wp-'5'));v->release();}
                if(wp=='F'&&v->run.arcadeMode()){v->run.toggleFree();v->release();}
                if(wp==VK_ESCAPE)DestroyWindow(wnd);
            }return 0;
        case WM_KEYUP:v->key(wp,false);return 0;
        case WM_KILLFOCUS:
            if(v->workshop)v->workshop->cancelDrag();
            if(GetCapture()==wnd)ReleaseCapture();
            v->release();v->run.paused=true;return 0;
        case WM_DESTROY:KillTimer(wnd,1);PostQuitMessage(0);return 0;
        }
    }catch(const std::exception& e){MessageBoxA(wnd,e.what(),"GRITBREAK error",MB_OK|MB_ICONERROR);DestroyWindow(wnd);return 0;}
    return DefWindowProcW(wnd,msg,wp,lp);
}
// Ordinary run and controls, same actual Arcade sample/bitset path.
// No foreground window needed. Keep diagnostics to a matched arena/time/line.
int arcadeWitness(){
    Run r;Bitmap b(1120,760);std::ofstream out("arcade-witness.txt");
    if(!out)return 20;
    bool ok=true;
    struct Metrics{unsigned broken,moved,peak,stock,ticks;float averageMs;};
    std::array<Metrics,3> arms{};
    for(unsigned arm=0;arm<3;++arm){
        r.selectLevel(4);r.arcade.freeSmash=true;r.reset();
        if(arm==0){render(b,r,false,false);ok &= b.save("arcade-start.bmp");}
        r.paused=false;
        unsigned samples=0,peak=0;
        double observedMs=0;
        for(unsigned t=0;t<300&&r.playing();++t){
            const bool moving=t>=90&&arm!=0;
            r.advance(moving?r.driveGain(arm==2):0.f,0,!moving);
            peak=std::max(peak,r.arcade.moving);
            if(r.ticks%6==0){observedMs+=r.sim.stats().gpuMs;++samples;}
            if(arm==2&&t==160){render(b,r,false,true);ok &= b.save("arcade-impact.bmp");}
        }
        const auto& a=r.arcade;
        unsigned moved=a.movedGrains[0]+a.movedGrains[1]+a.movedGrains[2];
        uint64_t device=0,host=0;r.sim.memoryUsage(device,host);
        arms[arm]={a.broken,moved,peak,a.stock,r.ticks,float(observedMs/std::max(1u,samples))};
        out<<"arm "<<arm<<" grains "<<r.sample.size()<<" targets "<<a.total<<" broken "<<a.broken
            <<" per-wall "<<a.brokenBonds[0]<<","<<a.brokenBonds[1]<<","<<a.brokenBonds[2]
            <<" displaced "<<moved<<" peak moving "<<peak<<" stock "<<a.stock<<" t "<<r.ticks
            <<" sampled gpu ms "<<arms[arm].averageMs<<" device bytes "<<device<<" host bytes "<<host
            <<" bad "<<r.sim.stats().badParticles<<" state "<<int(a.result)<<std::endl;
        ok &= a.result==ArcadeResult::Active&&r.sim.stats().badParticles==0&&a.stock==7500;
        if(arm==2){render(b,r,true,true);ok &= b.save("arcade-aftermath.bmp");}
        r.reset();ok &= r.paused&&r.ticks==0&&r.arcade.broken==0&&r.arcade.result==ArcadeResult::Active&&r.driver.position.x==start.x;
    }
    ok &= arms[0].broken<100 && arms[2].broken>arms[0].broken+500 &&
          arms[2].moved>arms[0].moved+100 && arms[2].broken>arms[1].broken;
    r.selectLevel(4);r.paused=false;
    for(unsigned t=0;t<900&&r.playing();++t){
        const bool moving=t>=90;
        // Return through intact higher courses, then offset the next sweep; ordinary player inputs only.
        const float x=!moving?0.f:t<300?1.f:t<480?-1.f:t<690?1.f:-1.f;
        const float z=t>=300&&t<330?.48f:t>=480&&t<510?-.48f:0.f;
        const float lift=t>=290&&t<365?1.f:t>=680&&t<740?-1.f:0.f;
        r.advance(x,z,!moving,lift);
    }
    out<<"contract "<<int(r.arcade.result)<<" broken "<<r.arcade.broken<<"/"<<r.arcade.required
       <<" per-wall "<<r.arcade.brokenBonds[0]<<","<<r.arcade.brokenBonds[1]<<","<<r.arcade.brokenBonds[2]
       <<" t "<<r.ticks<<" bad "<<r.sim.stats().badParticles<<std::endl;
    ok &= r.arcade.result==ArcadeResult::Cleared&&r.sim.stats().badParticles==0;
    render(b,r,false,true);ok &= b.save("arcade-contract.bmp");
    r.selectLevel(1);ok &= r.driver.cargoCount==925&&r.paused&&r.ticks==0&&!r.arcadeMode();
    r.selectLevel(4);ok &= r.paused&&r.ticks==0&&!r.arcade.freeSmash&&r.arcade.broken==0;
    out<<"qualified "<<ok<<std::endl;
    return ok?0:24;
}
// Same native contract observer and ordinary machine actions as playable mode.
int tourWitness(){
    Window v;Run& r=v.run;Bitmap b(1120,760);
    std::ofstream out("tour-witness.txt");if(!out)return 320;
    auto assertStep=[&](bool ok,const char* msg){out<<(ok?"PASS ":"FAIL ")<<msg<<std::endl;return ok;};
    bool ok=true;
    r.startTour();
    ok &= assertStep(r.tour.room()==14&&r.level==14&&r.paused&&!r.arcade.freeSmash&&!r.bankTour(),"Press staged; cannot bank before work");
    r.paused=false;
    for(unsigned t=0;t<54&&r.playing();++t)r.advance(0,0,false,t>=30?-1.f:0.f);
    ok &= assertStep(r.arcade.result==ArcadeResult::Active&&!r.bankTour()&&r.tour.completed==0,"short stroke cannot advance");
    r.retry();
    ok &= assertStep(r.platen==pressTop&&r.paused&&r.ticks==0&&r.tour.room()==14,"R resets only current stage");
    r.paused=false;
    for(unsigned t=0;t<210&&r.playing();++t)r.advance(0,0,false,t>=30&&t<125?-1.f:0.f);
    out<<"Press native breaks "<<r.arcade.broken<<" required "<<r.arcade.required<<" stock "<<r.arcade.stock<<" ticks "<<r.ticks<<" bad "<<r.sim.stats().badParticles<<std::endl;
    ok &= assertStep(r.arcade.result==ArcadeResult::Cleared&&r.arcade.stock==2400&&!r.sim.stats().badParticles,"actual Press contract cleared");
    render(b,r,false,false);ok &= b.save("tour-press-clear.bmp");
    if(!r.bankTour()){out<<"FAIL bank press"<<std::endl;return 321;}
    const float saved=r.tour.seconds[0];
    ok &= assertStep(r.level==4&&r.tour.completed==1&&saved>0&&r.paused&&!r.arcade.freeSmash&&r.ticks==0&&r.arcade.broken==0&&!r.bankTour(),"H advances once to fresh Yard");
    r.retry(); ok &= assertStep(r.tour.completed==1&&r.tour.seconds[0]==saved&&r.ticks==0,"retry Yard retains accepted Press");
    render(b,r,false,false);ok &= b.save("tour-yard-start.bmp");
    r.paused=false;
    for(unsigned t=0;t<900&&r.playing();++t){
        const bool moving=t>=90;
        const float x=!moving?0.f:t<300?1.f:t<480?-1.f:t<690?1.f:-1.f;
        const float z=t>=300&&t<330?.48f:t>=480&&t<510?-.48f:0.f;
        const float lift=t>=290&&t<365?1.f:t>=680&&t<740?-1.f:0.f;
        r.advance(x,z,!moving,lift);
    }
    out<<"Yard native breaks "<<r.arcade.broken<<" required "<<r.arcade.required<<" stock "<<r.arcade.stock<<" ticks "<<r.ticks<<" bad "<<r.sim.stats().badParticles<<std::endl;
    ok &= assertStep(r.arcade.result==ArcadeResult::Cleared&&r.arcade.stock==7500&&!r.sim.stats().badParticles,"actual Yard contract cleared");
    ok &= assertStep(r.bankTour()&&r.tour.finished()&&r.tour.completed==2&&r.tour.seconds[0]==saved&&r.tour.totalSeconds()>saved&&!r.bankTour(),"two banked once; aggregate simulated duration");
    render(b,r,false,false);ok &= b.save("tour-complete.bmp");
    r.selectRig(Rig::BroadRoller);ok &= assertStep(r.tour.finished()&&r.arcade.result==ArcadeResult::Cleared&&r.rig==Rig::HeavyRam,"completed receipt immutable until explicit retry or exit");
    r.retry();ok &= assertStep(r.level==14&&r.tour.completed==0&&!r.tour.finished(),"retry complete starts fresh tour");
    r.toggleFree();ok &= assertStep(!r.tour.active&&r.arcade.freeSmash&&!r.bankTour(),"F exits tour to free-smash");
    r.startTour();r.selectLevel(1);
    ok &= assertStep(!r.tour.active&&!r.arcadeMode()&&r.driver.cargoCount==925&&r.paused,"ordinary Legacy selection cancels tour");
    out<<"qualified "<<ok<<std::endl;return ok?0:322;
}
// Hidden native play: actual solver drives the timed Workshop recipe, then retries.
int replayWitness(){
    std::ofstream out("replay-witness.txt");
    if(!out)return 20;
    std::ifstream input("examples/gritbreak/relay-yard.arena");
    auto recipe=readArena(input);recipe.contract={1,1,2,50,10};
    std::stringstream serial;writeArena(serial,recipe);
    Window v;auto& r=v.run;
    r.custom=readArena(serial);r.selectLevel(15);
    const auto stock=static_cast<unsigned>(std::count(r.scene.source.begin(),r.scene.source.end(),arcadeStockId));
    Bitmap b(1120,760);
    bool ok=stock==3400&&r.arcade.contract.enabled&&!r.arcade.freeSmash;
    for(unsigned arm=0;arm<2;++arm){
        r.retry();r.paused=false;
        for(unsigned t=0;t<660&&r.playing();++t){
            const bool drive=arm==0;
            const float x=!drive?0.f:t<210?1.f:t<390?-1.f:1.f;
            r.advance(x,0,!drive);
        }
        const auto rec=r.replay.record(Rig::HeavyRam);
        out<<"arm "<<arm<<" ticks "<<r.ticks<<" result "<<int(r.arcade.result)<<" best "<<rec.bestTicks
           <<" clears "<<rec.clears<<" finishes "<<rec.finishes<<" broken "<<r.arcade.broken
           <<" moved "<<std::accumulate(r.arcade.movedGrains.begin(),r.arcade.movedGrains.end(),0u)
           <<" bad "<<r.sim.stats().badParticles<<std::endl;
        ok &= r.arcade.stock==stock&&!r.sim.stats().badParticles;
        if(arm==0)ok &= r.arcade.result==ArcadeResult::Cleared&&rec.bestTicks==r.ticks&&rec.clears==1&&rec.finishes==1;
        else ok &= r.arcade.result==ArcadeResult::Expired&&rec.bestTicks>0&&rec.clears==1&&rec.finishes==2;
        render(b,r,false,true);ok &= b.save("replay-arm"+std::to_string(arm)+".bmp");
    }
    r.toggleFree();ok &= r.arcade.freeSmash&&r.replay.record(Rig::HeavyRam).finishes==2&&!r.replay.newBest;
    r.toggleFree();ok &= !r.arcade.freeSmash&&r.replay.record(Rig::HeavyRam).finishes==2;
    r.selectRig(Rig::BroadRoller);ok &= !r.replay.record(Rig::BroadRoller).bestTicks;
    r.selectLevel(15);ok &= r.replay.record(Rig::HeavyRam).finishes==2;
    out<<"qualified "<<ok<<std::endl;return ok?0:125;
}
// Hidden CUDA/GDI qualification of the authored selective contract, using ordinary controls.
int selectiveWitness(){
    std::ofstream out("selective-witness.txt");
    if(!out)return 20;
    std::ifstream input("examples/gritbreak/selective-relay-yard.arena");
    if(!input)return 27;
    const auto shipped=readArena(input);
    if(shipped.contract.protectedGroup!=3)return 27;
    Run r; Bitmap b(1120,760);
    bool ok=true;
    for(unsigned arm=0;arm<3;++arm){
        auto recipe=shipped;
        if(arm>0)recipe.contract.percent=20;
        if(arm==2)recipe.contract.protectedGroup=1;
        std::stringstream serial;writeArena(serial,recipe);
        r.custom=readArena(serial);r.selectLevel(15);
        const auto p=r.arcade.protectedIndex();
        ok &= p==(arm==2?0:2)&&std::count(r.scene.source.begin(),r.scene.source.end(),arcadeStockId)==3400&&r.scene.pos.size()==13626&&r.scene.links.size()==77301;
        render(b,r,false,true);ok &= b.save("selective-start"+std::to_string(arm)+".bmp");
        r.paused=false;
        // The same ordinary forward input is appropriate for one role configuration
        // and reckless for the other. Stop on the real timed contract result.
        for(unsigned t=0;t<1200&&r.playing();++t)r.advance(1.f,0.f,false);
        const auto& a=r.arcade;
        out<<"arm "<<arm<<" ticks "<<r.ticks<<" state "<<int(a.result)<<" protected "<<p+1
           <<" broken "<<a.broken<<"/"<<a.required<<" per-target "<<a.brokenBonds[0]<<","<<a.brokenBonds[1]<<","<<a.brokenBonds[2]
           <<" moved "<<a.movedGrains[0]<<","<<a.movedGrains[1]<<","<<a.movedGrains[2]
           <<" limits "<<isolationDamageLimit(a.totalBonds[p])<<","<<isolationMoveLimit(a.targetGrains[p])
           <<" stock "<<a.stock<<" bad "<<r.sim.stats().badParticles<<std::endl;
        ok &= r.sim.stats().badParticles==0&&a.stock==3400;
        const bool collateral=a.brokenBonds[p]>=isolationDamageLimit(a.totalBonds[p])||a.movedGrains[p]>=isolationMoveLimit(a.targetGrains[p]);
        if(arm<2)ok &= a.result==ArcadeResult::Cleared&&!collateral&&a.brokenBonds[0]>0&&a.brokenBonds[1]>0;
        if(arm==1)ok &= a.brokenBonds[0]>=chainThreshold(a.totalBonds[0])&&a.brokenBonds[1]>=chainThreshold(a.totalBonds[1])&&a.movedGrains[0]>=50&&a.movedGrains[1]>=50;
        if(arm==2)ok &= a.result==ArcadeResult::Collateral&&collateral;
        render(b,r,false,true);ok &= b.save("selective-end"+std::to_string(arm)+".bmp");
        r.retry();
        ok &= r.paused&&r.arcade.result==ArcadeResult::Active&&std::count(r.scene.source.begin(),r.scene.source.end(),arcadeStockId)==3400&&r.arcade.protectedIndex()==p&&r.arcade.broken==0;
    }
    out<<"qualified "<<ok<<std::endl;return ok?0:27;
}

int arenaWitness(const std::filesystem::path& path){
    std::ofstream out("arena-witness.txt");
    if(!out)return 20;
    try{
        std::ifstream input(path);
        if(!input)throw std::runtime_error("Could not open authored arena witness");
        auto spec=readArena(input);
        Run r;Bitmap b(1120,760);
        r.custom=spec;r.selectLevel(15);
        const auto original=r.scene;
        const auto expectedStock=static_cast<unsigned>(std::count(original.source.begin(),original.source.end(),arcadeStockId));
        bool ok=expectedStock>0;
        struct Metrics{unsigned broken=0,moved=0;};
        std::array<Metrics,3> arms{};
        for(unsigned arm=0;arm<arms.size();++arm){
            r.selectLevel(15);r.selectRig(Rig::HeavyRam);
            r.arcade.freeSmash=arm!=2;r.reset();
            ok &= r.paused&&r.ticks==0&&r.scene.source==original.source&&r.scene.links.size()==original.links.size();
            if(arm==0){render(b,r,false,false);ok &= b.save("arena-start.bmp");}
            r.paused=false;
            const unsigned duration=arm==2?900:300;
            const auto begun=std::chrono::steady_clock::now();
            for(unsigned t=0;t<duration&&r.playing();++t){
                const bool drive=arm!=0&&t>=90;
                const float x=!drive?0.f:arm==1?1.f:t<300?1.f:t<480?-1.f:t<690?1.f:-1.f;
                const float lift=arm==2&&t>=300&&t<360?1.f:arm==2&&t>=690&&t<750?-1.f:0.f;
                r.advance(x,0,!drive,lift);
            }
            const auto& a=r.arcade;
            auto& m=arms[arm];m.broken=a.broken;m.moved=std::accumulate(a.movedGrains.begin(),a.movedGrains.end(),0u);
            out<<"arm "<<arm<<" ticks "<<r.ticks<<" grain "<<r.sample.size()<<" link "<<r.scene.links.size()
               <<" broken "<<a.broken<<"/"<<a.required<<" per-target "<<a.brokenBonds[0]<<","<<a.brokenBonds[1]<<","<<a.brokenBonds[2]
               <<" moved "<<m.moved<<" stock "<<a.stock<<" bad "<<r.sim.stats().badParticles<<" state "<<int(a.result)
               <<" chain-groups "<<a.chainGroups<<" peak "<<a.bestChain<<" bonus "<<a.chainBonus
               <<" elapsed-ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begun).count()<<std::endl;
            ok &= a.stock==expectedStock&&r.sim.stats().badParticles==0&&r.sample.size()==original.pos.size();
            // Observe the real score readout; don't force a combo in the existing
            // completion fixture, since contact order is nondeterministic.
            ok &= a.bestChain<=arcadeTargetCount&&a.chainBonus<=3*arcadeChainUnit;
            if(arm!=2)ok &= a.chainBonus==0;
            if(arm==0)ok &= a.chainGroups==0&&a.bestChain==0;
            ok &= arm==2?a.result==ArcadeResult::Cleared:a.result==ArcadeResult::Active;
            render(b,r,false,true);ok &= b.save("arena-arm"+std::to_string(arm)+".bmp");
            r.reset();
            ok &= r.paused&&r.ticks==0&&r.arcade.broken==0&&r.driver.position.x==start.x
                &&r.arcade.chainGroups==0&&r.arcade.bestChain==0&&r.arcade.chainBonus==0;
        }
        ok &= arms[1].broken>arms[0].broken+500&&arms[1].moved>arms[0].moved+100&&arms[0].broken<100;
        r.selectRig(Rig::BroadRoller);
        ok &= r.rig==Rig::BroadRoller&&r.driver.rig==Rig::BroadRoller&&r.paused&&r.arcade.broken==0;
        r.selectLevel(1);ok &= !r.arcadeMode()&&r.driver.cargoCount==925;
        r.selectLevel(15);ok &= r.paused&&r.rig==Rig::HeavyRam&&r.scene.source==original.source;
        out<<"qualified "<<ok<<std::endl;
        return ok?0:26;
    }catch(const std::exception& e){out<<"error "<<e.what()<<std::endl;return 26;}
}
int rosterWitness(){
    Run r;Bitmap b(1120,760);std::ofstream out("roster-witness.txt");if(!out)return 20;
    struct Result{unsigned broken=0,moved=0,stockMoved=0,upper=0,peak=0;};
    std::array<Result,4> results{};
    bool ok=true;
    for(unsigned i=0;i<4;++i){
        const Rig rig=i==1?Rig::BroadRoller:i==3?Rig::HighStriker:Rig::HeavyRam;
        const bool high=i>=2;
        r.selectLevel(4);r.selectRig(rig);r.arcade.freeSmash=true;r.reset();r.paused=false;
        ok &= r.driver.rig==rig&&r.ticks==0&&r.arcade.broken==0;
        unsigned peak=0;
        for(unsigned t=0;t<240&&r.playing();++t){
            // Matched ground/raised sweep pairs, using ordinary brake, lift and drive actions.
            const bool drive=t>=90&&t<210;
            r.advance(drive?1.f:0.f,0,!drive,high&&t<90?1.f:0.f);
            peak=std::max(peak,r.arcade.moving);
        }
        const auto& ar=r.arcade;auto& m=results[i];m.broken=ar.broken;m.peak=peak;
        m.moved=ar.movedGrains[0]+ar.movedGrains[1]+ar.movedGrains[2];
        for(const auto& g:r.sample){
            const auto from=r.scene.pos[g.id-1];
            const float d=std::hypot(g.position.x-from.x,g.position.y-from.y,g.position.z-from.z);
            if(d>.08f&&g.source==arcadeStockId)++m.stockMoved;
            if(d>.08f&&g.source>=arcadeTargetFirst&&g.source<arcadeTargetFirst+arcadeTargetCount&&from.y>.50f)++m.upper;
        }
        out<<"arm "<<i<<" rig "<<int(rig)<<" radius "<<profile(rig).radius<<" height "<<r.driver.position.y<<" broken "<<m.broken<<" moved "<<m.moved<<" stockMoved "<<m.stockMoved<<" upper "<<m.upper<<" peak "<<peak<<" stock "<<ar.stock<<" bad "<<r.sim.stats().badParticles<<" state "<<int(ar.result)<<std::endl;
        ok &= ar.result==ArcadeResult::Active&&ar.stock==7500&&r.sim.stats().badParticles==0&&m.broken>0;
        render(b,r,false,false);ok &= b.save("roster-arm"+std::to_string(i)+".bmp");
        r.reset();ok &= r.paused&&r.ticks==0&&r.rig==rig&&r.driver.rig==rig&&r.arcade.broken==0;
    }
    r.selectLevel(1);r.selectRig(Rig::HighStriker);ok &= r.rig==Rig::HeavyRam&&r.driver.rig==Rig::HeavyRam&&r.driver.cargoCount==925;
    r.selectLevel(4);ok &= r.driver.rig==Rig::HeavyRam&&r.arcade.broken==0&&r.paused;
    // Distinct native outcomes, never a skin-only change. No assertion of guaranteed superior demolition.
    ok &= results[0].broken!=results[1].broken&&results[0].stockMoved!=results[1].stockMoved&&results[2].upper!=results[3].upper;
    out<<"qualified "<<ok<<std::endl;return ok?0:25;
}
int transferWitness(bool downstream=false){
    Run r;Bitmap b(1120,760);std::ofstream out(downstream?"tripworks-witness.txt":"transfer-witness.txt");if(!out)return 20;
    bool ok=true,secondaryQualified=false; unsigned highStock=0;
    for(unsigned arm=0;arm<(downstream?4u:3u);++arm){
        r.selectLevel(downstream?9:8,arm!=3);r.selectRig(arm==1?Rig::BroadRoller:Rig::HighStriker);r.arcade.freeSmash=true;r.reset();r.paused=false;
        unsigned peak=0,stockDown=0,stockPeak=0,firstUpper=0,firstLower=0;
        float minClear=10.f; unsigned stockContact=0,carrierContact=0,firstContact=0,firstDownstream=0; float receiverClear=10.f; std::vector<uint8_t> contacted(r.scene.pos.size()); std::vector<uint8_t> crossed(r.scene.pos.size()); std::array<unsigned,80> bins{}; std::array<unsigned,80> fast{}; float minV=0;
        for(unsigned t=0;t<300&&r.playing();++t){
            // Raise while clear of carrier, then use an ordinary controlled strike.
            bool strike=arm!=0&&t>=90&&t<165;
            r.advance(strike?(arm>=2?1.f:.40f):0.f,0,!strike,arm!=1&&t<(downstream?38u:90u)?1.f:0.f);
            if(arm>=2&&t>=90)minClear=std::min(minClear,r.driver.position.y-profile(r.rig).radius-.38f);
            if(downstream&&arm>=2&&r.ticks%2==0&&!firstDownstream){
                for(const auto& target:r.sample)if(target.source==arcadeTargetFirst+2)receiverClear=std::min(receiverClear,std::hypot(target.position.x-r.driver.position.x,target.position.y-r.driver.position.y,target.position.z-r.driver.position.z)-target.radius-profile(r.rig).radius);
            }
            if(downstream&&arm>=2&&r.ticks%2==0&&!firstDownstream&&firstUpper){
                // A sampled near-surface witness, NOT a solver impulse receipt.
                // Locate descending original carrier/stock within summed grain radii
                // plus 4 mm of actual receiver particles before fracture is observed.
                for(const auto& g:r.sample){
                    if(contacted[g.id-1]||g.velocity.y>=-.2f||g.position.y>.43f||g.position.y<.18f)continue;
                    const bool originalStock=g.source==arcadeStockId&&r.scene.pos[g.id-1].y>.78f;
                    const bool originalCarrier=g.source==arcadeTargetFirst;
                    if(!originalStock&&!originalCarrier)continue;
                    for(const auto& target:r.sample){
                        if(target.source!=arcadeTargetFirst+2)continue;
                        if(std::abs(g.position.x-target.position.x)>.025f||std::abs(g.position.z-target.position.z)>.025f||std::abs(g.position.y-target.position.y)>.025f)continue;
                        if(std::hypot(g.position.x-target.position.x,g.position.y-target.position.y,g.position.z-target.position.z)>g.radius+target.radius+.004f)continue;
                        contacted[g.id-1]=1; stockContact+=originalStock;carrierContact+=originalCarrier;
                        if(!firstContact)firstContact=r.ticks;
                        break;
                    }
                }
            }
            if(r.ticks%6==0){
                stockDown=0;for(const auto& g:r.sample)if(g.source==arcadeStockId&&r.scene.pos[g.id-1].y>.78f&&g.position.y<.45f){++stockDown;if(!crossed[g.id-1]&&g.velocity.y<-.1f){crossed[g.id-1]=1;int bx=std::clamp(int((g.position.x+.8f)/.2f),0,9);int bz=std::clamp(int((g.position.z+.8f)/.2f),0,7);++bins[bz*10+bx];if(g.velocity.y<-.7f)++fast[bz*10+bx];minV=std::min(minV,g.velocity.y);}}
                stockPeak=std::max(stockPeak,stockDown);peak=std::max(peak,r.arcade.moving);
                if(!firstUpper&&r.arcade.brokenBonds[0]>100)firstUpper=r.ticks;
                if(!firstLower&&r.arcade.brokenBonds[1]+r.arcade.brokenBonds[2]>100)firstLower=r.ticks;
                if(!firstDownstream&&r.arcade.brokenBonds[2]>100)firstDownstream=r.ticks;
            }
        }
        out<<"arm "<<arm<<" grains "<<r.sample.size()<<" links "<<r.arcade.total<<" broken "<<r.arcade.brokenBonds[0]<<","<<r.arcade.brokenBonds[1]<<","<<r.arcade.brokenBonds[2]<<" first "<<firstUpper<<","<<firstLower<<" falling stock "<<stockPeak<<" moving "<<peak<<" clear "<<minClear<<" receiverClear "<<receiverClear<<" receiverNear "<<carrierContact<<","<<stockContact<<" at "<<firstContact<<" downstreamAt "<<firstDownstream<<" bad "<<r.sim.stats().badParticles<<" state "<<int(r.arcade.result)<<std::endl;
        out<<"footprint minV "<<minV<<std::endl; for(int z=0;z<8;++z){for(int x=0;x<10;++x)out<<bins[z*10+x]<<"/"<<fast[z*10+x]<<" ";out<<std::endl;} ok &= r.sim.stats().badParticles==0&&r.arcade.result==ArcadeResult::Active&&r.arcade.stock==7500;
        if(arm==0)ok &= stockPeak<100&&r.arcade.brokenBonds[1]+r.arcade.brokenBonds[2]<100;
        if(arm==1)ok &= stockPeak<100&&r.arcade.brokenBonds[0]<100;
        if(arm==2){
            highStock=stockPeak;
            ok &= stockPeak>(downstream?50u:500u)&&firstUpper&&minClear>0;
            secondaryQualified=firstUpper&&firstLower>firstUpper&&minClear>0;
            if(downstream)secondaryQualified &= firstDownstream>firstUpper&&firstContact>firstUpper&&firstContact<=firstDownstream&&carrierContact>0&&receiverClear>0;
        }
        if(downstream&&arm==0)ok &= r.arcade.broken==0;
        if(downstream&&arm==1)ok &= r.arcade.brokenBonds[0]==0&&r.arcade.brokenBonds[1]>100&&r.arcade.brokenBonds[2]==0;
        if(arm==3){ok &= r.arcade.broken==0&&minClear>0&&stockPeak<25&&highStock>stockPeak*5;secondaryQualified &= firstLower==0&&r.arcade.brokenBonds[2]==0&&receiverClear>0;}
        render(b,r,false,false);ok &= b.save(std::string(downstream?"tripworks-arm":"transfer-arm")+std::to_string(arm)+".bmp");
        r.reset();ok &= r.paused&&r.arcade.broken==0&&r.ticks==0;
    }
    out<<"first_release_qualified "<<ok<<" secondary_fracture_qualified "<<secondaryQualified<<std::endl;return ok&&(!downstream||secondaryQualified)?0:26;
}

int twinWitness(){
    Run r;Bitmap b(1120,760);std::ofstream out("twinbins-witness.txt");if(!out)return 20;
    bool ok=true;
    std::array<unsigned,4> first{},second{},loA{},loB{},peak{},receiver{};
    for(unsigned arm=0;arm<4;++arm){
        r.selectLevel(10,arm!=3);r.selectRig(Rig::HighStriker);r.reset();r.paused=false;
        auto begin=std::chrono::steady_clock::now();
        for(unsigned t=0;t<360&&r.playing();++t){
            // Same height below initial stock. Idle then two possible charge windows.
            const bool hit=t>=90&&t<(arm==0?90u:arm==1?125u:270u);
            // Held-second comparison must use the same high-input line as full release.
            r.advance(hit?1.f:0.f,0,!hit,t<38?1.f:0.f);
            if(r.ticks%6)continue;
            if(!first[arm]&&r.arcade.brokenBonds[0]>100)first[arm]=r.ticks;
            if(!second[arm]&&r.arcade.brokenBonds[1]>100)second[arm]=r.ticks;
            peak[arm]=std::max(peak[arm],r.arcade.moving);
            unsigned a=0,c=0;
            for(const auto& g:r.sample)if(g.source==arcadeStockId&&g.position.y<.48f){
                if(r.scene.pos[g.id-1].x<.20f)++a;else ++c;
            }
            loA[arm]=std::max(loA[arm],a);loB[arm]=std::max(loB[arm],c);
        }
        receiver[arm]=r.arcade.brokenBonds[2];
        auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
        out<<"arm "<<arm<<" grains "<<r.sample.size()<<" bonds "<<r.arcade.total<<" broken "<<r.arcade.brokenBonds[0]<<","<<r.arcade.brokenBonds[1]<<","<<receiver[arm]<<" first "<<first[arm]<<","<<second[arm]<<" falling "<<loA[arm]<<","<<loB[arm]<<" peak "<<peak[arm]<<" bad "<<r.sim.stats().badParticles<<" stock "<<r.arcade.stock<<" wall-ms/tick "<<elapsed/r.ticks<<std::endl;
        ok &= r.arcade.stock==13000&&r.sim.stats().badParticles==0&&r.playing();
        render(b,r,false,false);ok &= b.save("twinbins-arm"+std::to_string(arm)+".bmp");
        r.reset();ok &= r.paused&&r.ticks==0&&r.arcade.broken==0;
    }
    ok &= first[0]==0&&second[0]==0&&receiver[0]==0&&first[1]>0&&second[1]==0&&first[2]>0&&second[2]>first[2]&&first[3]>0&&second[3]==0&&loB[2]>50&&loB[2]>loB[3]*5&&loB[2]>loB[1]*5;
    out<<"valid "<<ok<<std::endl;return ok?0:26;
}

int salvageWitness(){
    Run r;Bitmap b(1120,760);std::ofstream out("salvage-witness.txt");if(!out)return 20;
    bool ok=true;
    for(unsigned arm=0;arm<3;++arm){
        r.startSalvage(arm==2);r.paused=false;
        for(unsigned t=0;t<780&&r.playing();++t){
            const bool hit=t>=90&&t<146, retreat=arm!=1&&t>=149&&t<205;
            r.advance(hit?-1.f:retreat?1.f:0.f,0,!(hit||retreat),t<17?1.f:0.f);
        }
        out<<"arm "<<arm<<" result "<<int(r.salvage.result)<<" ticks "<<r.ticks<<" gate "<<r.arcade.brokenBonds[0]
           <<" recovered "<<r.arcade.siloRecovered<<" stock "<<r.arcade.stock<<" x "<<r.driver.position.x
           <<" speed "<<std::hypot(r.driver.velocity.x,r.driver.velocity.z)<<" bad "<<r.sim.stats().badParticles<<std::endl;
        ok &= r.arcade.stock==22000&&!r.sim.stats().badParticles;
        ok &= arm==0?r.salvage.result==SalvageResult::Cleared:r.salvage.result==SalvageResult::Expired;
        if(arm==1)ok &= r.arcade.brokenBonds[0]>1000&&r.driver.position.x<salvageExit;
        if(arm==2)ok &= r.arcade.brokenBonds[0]==0;
        render(b,r,false,false);ok &= b.save("salvage-arm"+std::to_string(arm)+".bmp");
        r.retry();ok &= r.salvage.active&&r.salvage.result==SalvageResult::Active&&r.paused&&r.ticks==0;
    }
    r.selectLevel(4);ok &= !r.salvage.active;
    out<<"valid "<<ok<<std::endl;return ok?0:326;
}
int siloWitness(){
    Run r;Bitmap b(1120,760);std::ofstream out("silo-witness.txt");if(!out)return 20;
    bool ok=true; std::array<unsigned,3> exitGate{},spillPeak{},firstGate{},firstBulk{};
    for(unsigned arm=0;arm<3;++arm){
        r.selectLevel(11,arm!=2);r.selectRig(Rig::BroadRoller);r.reset();r.paused=false;
        unsigned peak=0,apronPeak=0,frontPeak=0,first=0,firstSpill=0;
        float endX=0;
        auto begin=std::chrono::steady_clock::now();
        for(unsigned t=0;t<360&&r.playing();++t){
            const bool hit=arm!=0&&t>=90&&t<146;
            const bool withdraw=arm!=0&&t>=149&&t<205;
            r.advance(hit?-1.f:withdraw?1.f:0.f,0,!(hit||withdraw),t<17?1.f:0.f);
            if(r.ticks%6)continue;
            unsigned apron=0,front=0;
            for(const auto& g:r.sample)if(g.source==arcadeStockId){
                front+=g.position.x>-.10f;
                apron+=inSiloApron(g);
            }
            if(!first&&r.arcade.brokenBonds[0]>100)first=r.ticks;
            if(!firstSpill&&apron>100)firstSpill=r.ticks;
            ok &= r.apronStock==apron; peak=std::max(peak,r.arcade.moving);apronPeak=std::max(apronPeak,apron);frontPeak=std::max(frontPeak,front);
            if(t%30==29)out<<"sample "<<arm<<" t "<<r.ticks<<" x "<<r.driver.position.x<<" y "<<r.driver.position.y<<" apron "<<apron<<" front "<<front<<" broken "<<r.arcade.brokenBonds[0]<<std::endl;
        }
        exitGate[arm]=r.arcade.brokenBonds[0];spillPeak[arm]=apronPeak;firstGate[arm]=first;firstBulk[arm]=firstSpill;endX=r.driver.position.x;
        auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
        out<<"arm "<<arm<<" grains "<<r.sample.size()<<" link "<<r.scene.links.size()<<" break "<<r.arcade.brokenBonds[0]<<","<<r.arcade.brokenBonds[1]<<","<<r.arcade.brokenBonds[2]<<" first "<<first<<" spill "<<firstSpill<<" apron "<<apronPeak<<" front "<<frontPeak<<" peak "<<peak<<" endX "<<endX<<" bad "<<r.sim.stats().badParticles<<" stock "<<r.arcade.stock<<" wall_ms "<<elapsed/r.ticks<<std::endl;
        out<<"optional-recovery current "<<r.arcade.siloRecovered<<" best "<<r.arcade.siloBestRecovered
           <<" badge "<<r.arcade.siloRecoveryCleared<<std::endl;
        ok &= r.arcade.siloRecovered<=r.apronStock&&r.arcade.siloBestRecovered<=22000
            &&r.arcade.siloRecoveryCleared==(r.arcade.siloBestRecovered>=siloRecoveryGoal);
        if(arm!=1)ok &= !r.arcade.siloRecoveryCleared&&r.arcade.siloBestRecovered==0;
        ok &= r.arcade.stock==22000&&r.sim.stats().badParticles==0&&r.playing();
        render(b,r,false,false);ok &= b.save("silo-arm"+std::to_string(arm)+".bmp");
        r.reset();ok &= r.paused&&r.ticks==0&&r.arcade.broken==0&&r.apronStock==0
            &&r.arcade.siloRecovered==0&&r.arcade.siloBestRecovered==0&&!r.arcade.siloRecoveryCleared;
    }
    ok &= exitGate[0]==0&&exitGate[1]>1000&&exitGate[2]==0&&spillPeak[0]==0&&spillPeak[1]>=150&&spillPeak[2]<spillPeak[1]/4&&firstBulk[1]>firstGate[1]&&firstGate[1]>0; out<<"valid "<<ok<<std::endl; return ok?0:26;
}
int bankWitness(){
    Run r;Bitmap b(1120,760);std::ofstream out("bank-witness.txt");if(!out)return 20;
    bool ok=true;std::array<float,3> travel{},load{};std::array<unsigned,3> high{},displaced{},fracture{},moving{};
    for(unsigned arm=0;arm<3;++arm){
        r.selectLevel(12,arm!=1);r.selectRig(Rig::HeavyRam);r.reset();
        if(arm==0){render(b,r,false,false);ok &= b.save("bank-start.bmp");}
        r.paused=false;
        std::vector<Vec3> settled(r.scene.pos.size());
        const auto begin=std::chrono::steady_clock::now();
        for(unsigned t=0;t<270&&r.playing();++t){
            // 90 tick settlement, then direct drive or turn around the shoulder.
            const bool move=t>=90;
            const float x=!move?0.f:arm==2&&t<142?0.f:1.f;
            const float z=move&&arm==2&&t<142?1.f:0.f;
            r.advance(x,z,!move);
            if(t==89)for(const auto& g:r.sample)settled[g.id-1]=g.position;
            if(move){high[arm]+=r.stockLoad>.45f;load[arm]=std::max(load[arm],r.stockLoad);}
            if(move&&r.ticks%6==0){
                unsigned changed=0;
                moving[arm]=std::max(moving[arm],r.arcade.moving);
                for(auto& g:r.sample)if(g.source==arcadeStockId){const auto& prev=settled[g.id-1];changed+=std::hypot(g.position.x-prev.x,g.position.z-prev.z)>.08f;}
                displaced[arm]=std::max(displaced[arm],changed);
            }
            if(t==229){render(b,r,false,false);ok &= b.save("bank-arm"+std::to_string(arm)+".bmp");}
        }
        travel[arm]=r.driver.position.x;fracture[arm]=r.arcade.brokenBonds[0];
        out<<"arm "<<arm<<" grains "<<r.sample.size()<<" bonds "<<r.scene.links.size()<<" stock "<<r.arcade.stock<<" x "<<travel[arm]<<" z "<<r.driver.position.z<<" high "<<high[arm]<<" maxload "<<load[arm]<<" displaced_after_settle "<<displaced[arm]<<" peak_moving "<<moving[arm]<<" wall_ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()/r.ticks<<" fracture "<<fracture[arm]<<" bad "<<r.sim.stats().badParticles<<std::endl;
        ok &= r.arcade.stock==8000&&r.sim.stats().badParticles==0&&r.playing();
        r.reset();ok &= r.paused&&r.ticks==0&&r.stockLoad==0&&r.arcade.broken==0;
    }
    ok &= high[0]>10&&high[1]==0&&travel[1]>travel[0]+.10f&&travel[2]>travel[0]+.10f&&high[2]<high[0]&&displaced[0]>displaced[2]+100;
    out<<"valid "<<ok<<std::endl;return ok?0:26;
}
int cantileverWitness(){
    Run r;Bitmap b(1120,760);std::ofstream out("cantilever-witness.txt");if(!out)return 20;
    bool ok=true;std::array<unsigned,3> upper{},lower{},tower{},fallen{},first{},firstUpper{},firstLower{};
    for(unsigned arm=0;arm<3;++arm){
        r.selectLevel(13,arm!=2);r.selectRig(Rig::HeavyRam);r.reset();
        if(arm==0){render(b,r,false,false);ok &= b.save("cantilever-start.bmp");}
        r.paused=false;float clearance=10.f;unsigned moving=0;
        const auto begin=std::chrono::steady_clock::now();
        for(unsigned t=0;t<270&&r.playing();++t){
            const bool drive=arm&&t>=60&&t<155;
            const bool forward=drive&&t<112&&r.driver.position.x<-.52f;
            const bool reverse=drive&&t>=130;
            r.advance(forward?1.f:reverse?-1.f:0,0,!(forward||reverse));
            if(r.ticks%6==0){
                for(const auto& g:r.sample)if(g.source==arcadeTargetFirst+1||g.source==arcadeTargetFirst+2)
                    clearance=std::min(clearance,std::hypot(g.position.x-r.driver.position.x,g.position.y-r.driver.position.y,g.position.z-r.driver.position.z)-g.radius-profile(r.rig).radius);
                unsigned down=0;for(const auto& g:r.sample)if(g.source==arcadeTargetFirst&&r.scene.pos[g.id-1].y>.70f&&g.position.y<.56f)++down;
                fallen[arm]=std::max(fallen[arm],down);
                moving=std::max(moving,r.arcade.moving);
                if(!first[arm]&&r.arcade.brokenBonds[0]>100)first[arm]=r.ticks;
                if(!firstUpper[arm]&&r.arcade.brokenBonds[1]>100)firstUpper[arm]=r.ticks;
                if(!firstLower[arm]&&r.arcade.brokenBonds[2]>100)firstLower[arm]=r.ticks;
            }
            if(t==155||t==269){render(b,r,false,false);ok &= b.save("cantilever-"+std::to_string(arm)+"-"+std::to_string(t)+".bmp");}
        }
        tower[arm]=r.arcade.brokenBonds[0];upper[arm]=r.arcade.brokenBonds[1];lower[arm]=r.arcade.brokenBonds[2];
        out<<"arm "<<arm<<" grains "<<r.sample.size()<<" links "<<r.scene.links.size()<<" breaks "<<tower[arm]<<","<<upper[arm]<<","<<lower[arm]<<" fallen "<<fallen[arm]<<" first "<<first[arm]<<","<<firstUpper[arm]<<","<<firstLower[arm]<<" clearance "<<clearance<<" moving "<<moving<<" x "<<r.driver.position.x<<" stock "<<r.arcade.stock<<" bad "<<r.sim.stats().badParticles<<" wall_ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()/r.ticks<<std::endl;
        ok &= r.arcade.stock==5000&&r.sim.stats().badParticles==0&&r.playing()&&clearance>0;
        r.reset();ok &= r.paused&&r.ticks==0&&r.arcade.broken==0;
    }
    ok &= tower[0]<100&&fallen[0]<100&&tower[1]>100&&fallen[1]>500&&upper[1]>100&&lower[1]>100&&firstUpper[1]>first[1]&&firstLower[1]>=firstUpper[1]&&upper[0]<100&&upper[2]<100&&lower[0]<100&&lower[2]<100&&fallen[2]<100;
    out<<"valid "<<ok<<std::endl;return ok?0:27;
}

// Live qualification of only the new domino objective, when the shared CUDA lease permits.
int dominoWitness(){
    Run r;std::ofstream out("domino-witness.txt");if(!out)return 20;bool ok=true;
    for(unsigned arm=0;arm<3;++arm){
        r.startDomino(arm==2);r.paused=false;
        for(unsigned t=0;t<270&&r.playing();++t){
            const bool drive=arm&&t>=60&&t<155;
            const bool forward=drive&&t<112&&r.driver.position.x<-.52f;
            const bool reverse=drive&&t>=130;
            r.advance(forward?1.f:reverse?-1.f:0,0,!(forward||reverse));
        }
        const auto& e=r.domino.evidence;
        out<<"arm "<<arm<<" result "<<int(r.domino.result)<<" first "<<e.first[0]<<","<<e.first[1]<<","<<e.first[2]<<" fallen "<<e.peakFallen<<" maxX "<<e.maxX<<" clearance "<<e.clearance<<" final "<<e.x<<" speed "<<e.speed<<" stock "<<e.stock<<" bad "<<e.bad<<std::endl;
        ok &= arm==1?r.domino.result==DominoResult::Cleared:r.domino.result==DominoResult::Active;
        ok &= e.stock==5000&&!e.bad&&e.maxX<=dominoLine&&e.clearance>0;
        r.retry();ok &= r.domino.active&&r.domino.result==DominoResult::Active&&!r.domino.evidence.first[0]&&r.paused&&r.ticks==0;
    }
    r.selectLevel(4);ok &= !r.domino.active;out<<"valid "<<ok<<std::endl;return ok?0:27;
}
int pressWitness(){
    Run r;Bitmap b(1120,760);std::ofstream out("press-witness.txt");if(!out)return 20;
    bool ok=true;std::array<unsigned,4> a{},c{},moved{},first{},high{};
    for(unsigned arm=0;arm<4;++arm){
        r.selectLevel(14);r.arcade.freeSmash=arm==3;r.reset();
        if(arm==0){render(b,r,false,false);ok &= b.save("press-start.bmp");}
        r.paused=false;float error=0,minHead=10;
        const auto begin=std::chrono::steady_clock::now();
        for(unsigned t=0;t<(arm==3?240u:210u)&&r.playing();++t){
            const float lift=(arm==1||arm==3)&&t>=30&&t<125?-1.f:arm==2&&t>=30&&t<55?-1.f:t>=145?1.f:0.f;
            r.advance(0,0,false,lift);
            if(r.ticks%6==0){
                unsigned n=0;
                for(const auto& g:r.sample)if(g.source==pressHeadId){
                    const auto& orig=r.scene.pos[g.id-1];++n;
                    error=std::max(error,std::abs(g.position.y-(orig.y+r.platen-pressTop)));
                    minHead=std::min(minHead,g.position.y);
                }
                ok &= n==2448;
                high[arm]=std::max(high[arm],r.arcade.moving);
                if(!first[arm]&&r.arcade.broken>100)first[arm]=r.ticks;
            }
            if(t==100||t==180||!r.playing()){render(b,r,false,false);ok &= b.save("press-"+std::to_string(arm)+"-"+std::to_string(t)+".bmp");}
        }
        a[arm]=r.arcade.brokenBonds[0];c[arm]=r.arcade.brokenBonds[1];
        moved[arm]=r.arcade.movedGrains[0]+r.arcade.movedGrains[1];
        out<<"arm "<<arm<<" grains "<<r.sample.size()<<" links "<<r.scene.links.size()<<" breaks "<<a[arm]<<","<<c[arm]<<" required "<<r.arcade.required<<" moved "<<moved[arm]<<" first "<<first[arm]<<" high "<<high[arm]<<" lowest "<<minHead<<" gripError "<<error<<" result "<<int(r.arcade.result)<<" ticks "<<r.ticks<<" stock "<<r.arcade.stock<<" bad "<<r.sim.stats().badParticles<<" wall_ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()/r.ticks<<std::endl;
        ok &= r.arcade.stock==2400&&r.sim.stats().badParticles==0&&error<.002f&&(arm==1?r.arcade.result==ArcadeResult::Cleared:r.arcade.result==ArcadeResult::Active);
        if(arm==3)ok &= r.platen==pressTop&&a[arm]>100&&c[arm]>100;
        r.reset();ok &= r.paused&&r.ticks==0&&r.arcade.broken==0&&r.platen==pressTop;
    }
    ok &= a[0]<100&&c[0]<100&&a[2]<100&&c[2]<100&&a[1]>100&&c[1]>100&&moved[1]>=100;
    out<<"valid "<<ok<<std::endl;return ok?0:28;
}
int catchSettleDiagnostic(){
    Run r; r.select(true); r.paused=false;
    std::ofstream out("catch-settle.csv");
    if(!out)return 20;
    out<<"tick,gate,seated,contact,ram_clear,slow,dwell,streak,above_018,fast_id,fast_x,fast_y,fast_z,fast_speed,local_net_n,local_net_rms,local_net_peak,net_rms,net_peak,net_sag,result,bad\n";
    unsigned streak=0,best=0,total=0;
    std::array<unsigned,7> gates{};
    // Identical input and receiver cadence to the normal witness; no frames, no score changes.
    for(unsigned t=0;t<5412 && r.driver.result==Result::Playing;++t){
        const float target=.26f;
        float x=t<60?0:t<360?std::clamp((target-r.driver.position.x)*3.f,-.15f,.15f):t<420?-.6f:0;
        bool brake=t<60||t>=420||(t<360&&std::abs(target-r.driver.position.x)<.018f);
        r.advance(x,0,brake);
        if(r.ticks<420||r.ticks%6!=0)continue;
        const auto gate=r.driver.receiverGate();
        ++gates[size_t(gate)];++total;
        streak=gate==ReceiverGate::Dwell?streak+1:0;
        best=std::max(streak,best);
        unsigned above=0,netN=0,localN=0,fastId=0;
        Vec3 fastPos{};
        float fastest=-1,netPeak=0,localPeak=0;
        double netSS=0,localSS=0;
        for(const auto& g:r.sample){
            float speed=std::hypot(g.velocity.x,g.velocity.y,g.velocity.z);
            if(g.source==cargoId){
                above+=speed>=.18f;
                if(speed>fastest){fastest=speed;fastId=g.id;fastPos=g.position;}
            }else if(g.source==netId){
                ++netN;netSS+=double(speed)*speed;netPeak=std::max(netPeak,speed);
                if(std::hypot(g.position.x-r.driver.cargo.x,g.position.z-r.driver.cargo.z)<.20f){
                    ++localN;localSS+=double(speed)*speed;localPeak=std::max(localPeak,speed);
                }
            }
        }
        out<<r.ticks<<','<<int(gate)<<','<<r.seated<<','<<r.driver.netContact<<','<<r.driver.ramClear<<','<<r.driver.cargoSlow
            <<','<<r.driver.dwell<<','<<streak<<','<<above<<','<<fastId<<','<<fastPos.x<<','<<fastPos.y<<','<<fastPos.z<<','<<fastest
            <<','<<localN<<','<<std::sqrt(localSS/std::max(1u,localN))<<','<<localPeak<<','<<std::sqrt(netSS/std::max(1u,netN))<<','<<netPeak
            <<','<<r.driver.netSag<<','<<int(r.driver.result)<<','<<r.sim.stats().badParticles<<'\n';
        if(r.ticks==900)out.flush();
    }
    std::ofstream report("catch-settle-summary.txt");
    report<<"result "<<int(r.driver.result)<<" ticks "<<r.ticks<<" seated "<<r.seated<<"/"<<r.driver.cargoCount
        <<" bad "<<r.sim.stats().badParticles<<" best_streak "<<best<<" observations "<<total<<" gates ";
    for(auto g:gates)report<<g<<' ';
    report<<'\n';
    return r.driver.result==Result::Deposited&&r.sim.stats().badParticles==0?0:21;
}
int catchWitness(){
    Run r; r.select(true); Bitmap b(1120,760);
    render(b,r,false,false); if(!b.save("catch-start.bmp"))return 20;
    std::ofstream out("catch-witness.txt");
    auto trial=[&](bool net){
        r.select(true,net); r.paused=false;
        float maxSag=0;
        for(int t=0;t<900 && r.driver.result==Result::Playing;++t){
            const float target=.26f;
            float x=t<60?0:t<360?std::clamp((target-r.driver.position.x)*3.f,-.15f,.15f):t<420?-.6f:0;
            bool brake=t<60||t>=420||(t<360&&std::abs(target-r.driver.position.x)<.018f);
            r.advance(x,0,brake);
            maxSag=std::max(maxSag,r.driver.netSag);
            if(t%24==0 || r.driver.result!=Result::Playing)
                out<<t<<" ram "<<r.driver.position.x<<" cargo "<<r.driver.cargo.x<<","<<r.driver.cargo.y<<","<<r.driver.cargo.z
                    <<" seated "<<r.seated<<" sag "<<r.driver.netSag<<" contact "<<r.driver.netContact<<" dwell "<<r.driver.dwell<<" state "<<int(r.driver.result)<<std::endl;
            if(net&&t==240){render(b,r,false,false);b.save("catch-mid.bmp");}
        }
        render(b,r,false,false);b.save(net?"catch-result.bmp":"catch-no-net.bmp");
        out<<"net="<<net<<" result="<<int(r.driver.result)<<" seated="<<r.seated<<"/"<<r.driver.cargoCount
            <<" maxSag="<<maxSag<<" bad="<<r.sim.stats().badParticles<<" ticks="<<r.ticks<<std::endl;
        return r.driver.result==Result::Deposited;
    };
    const bool won=trial(true);
    const bool good=won&&r.driver.netContact&&r.sim.stats().badParticles==0;
    out<<"caught grains="<<r.sample.size()<<" links="<<r.scene.links.size()<<" broken="<<r.driver.breaks<<" contact="<<r.driver.netContact<<std::endl;
    render(b,r,true,false);b.save("catch-survey.bmp");
    r.reset();
    const bool reset=r.ticks==0&&r.paused&&r.driver.seated==0&&r.driver.breaks==0&&std::abs(r.driver.cargo.x+.22f)<.001f;
    const bool falseWin=trial(false);
    const bool dropped=r.driver.result==Result::Lost&&r.sim.stats().badParticles==0;
    r.select(false); const bool sluice=r.paused&&r.ticks==0&&r.driver.cargoCount==925&&std::abs(r.driver.cargo.x-.55f)<.001f;
    r.select(true); const bool back=r.paused&&r.driver.cargoCount==257&&r.driver.catchhouse;
    out<<"reset="<<reset<<" dropped="<<dropped<<" sluice="<<sluice<<" back="<<back<<std::endl;
    return good&&!falseWin&&dropped&&reset&&sluice&&back?0:21;
}
int tailWitness(){
    Run r; Bitmap b(1120,760); std::ofstream out("tail-witness.txt");
    bool ok=true;
    unsigned wetBed=0,dryBed=0;
    std::vector<ParticleSample> wetFinal;
    unsigned wetContamination=0,dryContamination=0;
    for(int arm=0;arm<3;++arm){
        bool wet=arm!=2;
        r.selectLevel(3,wet);
        const std::string tag=arm==0?"clean":arm==1?"wet":"dry";
        render(b,r,false,false);ok &= b.save("tail-"+tag+"-start.bmp");
        r.paused=false;
        for(int t=0;t<720&&r.driver.result==Result::Playing;++t){
            const float target=1.14f;
            float x=t<120?0:t<440?std::clamp((target-r.driver.position.x)*3.f,-.16f,.16f):t<515?-.50f:0;
            const float targetZ=arm==0?-.32f:0.f;
            float z=t<60?0:std::clamp((targetZ-r.driver.position.z)*3.f,-.19f,.19f);
            bool brake=t<60||t>=515||(t>=120&&t<440&&std::abs(target-r.driver.position.x)<.018f&&std::abs(targetZ-r.driver.position.z)<.014f);
            r.advance(x,z,brake);
            if(t%30==0||r.driver.result!=Result::Playing)out<<tag<<" t "<<t<<" ram "<<r.driver.position.x<<" cargo "<<r.driver.cargo.x<<","<<r.driver.cargo.y<<","<<r.driver.cargo.z<<" seated "<<r.seated<<" tail "<<r.driver.tailInCatch<<" bed "<<r.driver.tailInBed<<" mean "<<r.driver.tailMeanX<<" fractures "<<r.driver.breaks<<" state "<<int(r.driver.result)<<std::endl;
            if(t==119 && arm==1)wetBed=r.driver.tailInBed;
            if(t==119 && arm==2)dryBed=r.driver.tailInBed;
            if(t==300){render(b,r,false,false);ok &= b.save("tail-"+tag+"-mid.bmp");}
        }
        render(b,r,true,false);ok &= b.save("tail-"+tag+"-result.bmp");
        unsigned stock=0;for(const auto& p:r.sample)if(p.source==tailingsId)++stock;
        out<<tag<<" bad "<<r.sim.stats().badParticles<<" samples "<<r.sample.size()<<" stock "<<stock<<" ticks "<<r.ticks<<" result "<<int(r.driver.result)<<" seated "<<r.seated<<" tail "<<r.driver.tailInCatch<<std::endl;
        ok &= r.sim.stats().badParticles==0 && stock==1250;
        if(arm==0)ok &= r.driver.result==Result::Deposited&&r.seated==r.driver.cargoCount&&r.driver.tailInCatch<=tailLimit&&r.driver.breaks>0;
        if(arm==1){ok &= r.driver.result!=Result::Deposited&&r.driver.tailInCatch>tailLimit; wetFinal=r.sample;wetContamination=r.driver.tailInCatch;}
        if(arm==2){ok &= r.driver.result!=Result::Deposited;dryContamination=r.driver.tailInCatch;
            double movement=0;unsigned matched=0;
            std::vector<Vec3> wetPos(r.scene.pos.size());
            for(auto& p:wetFinal)if(p.source==tailingsId)wetPos[p.id]=p.position;
            for(auto& p:r.sample)if(p.source==tailingsId){auto a=wetPos[p.id];movement+=std::hypot(a.x-p.position.x,a.y-p.position.y,a.z-p.position.z);++matched;}
            out<<"wet_vs_dry same ID mean final distance "<<movement/std::max(matched,1u)<<" matched "<<matched<<std::endl;
            ok &= matched==1250 && movement/matched>.02;
        }
        r.reset();ok &= r.paused&&r.ticks==0&&r.seated==0&&r.driver.tailInCatch==0&&r.driver.tailInBed==1250&&std::abs(r.driver.cargo.x+.50f)<.001f;
    }
    out<<"wet bed before driving "<<wetBed<<" dry "<<dryBed<<" wet contamination "<<wetContamination<<" dry "<<dryContamination<<std::endl;
    ok &= wetBed>=1240&&dryBed+20<wetBed;
    r.select(false);ok &= r.paused&&r.driver.cargoCount==925&&!r.driver.tailings;
    r.select(true);ok &= r.paused&&r.driver.cargoCount==257&&r.driver.catchhouse&&!r.driver.tailings;
    r.selectLevel(3);ok &= r.paused&&r.driver.cargoCount==257&&r.driver.tailings&&!r.driver.catchhouse;
    out<<"reset/stock/matched comparison/selection "<<ok<<std::endl;
    return ok?0:22;
}
int liftWitness(){
    Run r; Bitmap b(1120,760); std::ofstream out("lift-witness.txt");
    bool ok=true;
    float liftedShift=0,groundShift=0;
    for(int arm=0;arm<2;++arm){
        const bool lift=arm==0;
        r.selectLevel(3);r.paused=false;
        Vec3 initial=r.driver.cargo;
        float maxShift=0;unsigned maxBroken=0;
        for(int t=0;t<510 && r.driver.result==Result::Playing;++t){
            float target=t<120?-.92f:t<270?-.10f:-.92f;
            float x=std::clamp((target-r.driver.position.x)*3.f,-.19f,.19f);
            bool brake=std::abs(target-r.driver.position.x)<.014f;
            float up=lift?(t<80?1.f:t>=440?-1.f:0.f):0.f;
            r.advance(x,0,brake,up);
            if(t==119)initial=r.driver.cargo;
            if(t>=120)maxShift=std::max(maxShift,std::hypot(r.driver.cargo.x-initial.x,r.driver.cargo.z-initial.z));
            maxBroken=std::max(maxBroken,r.driver.breaks);
            if(t%30==0)out<<arm<<" t "<<t<<" ram "<<r.driver.position.x<<","<<r.driver.position.y<<" cargo "<<r.driver.cargo.x<<","<<r.driver.cargo.z<<" break "<<r.driver.breaks<<std::endl;
            if(t==260){render(b,r,false,false);ok &= b.save(lift?"lift-crossing.bmp":"lift-ground-control.bmp");}
        }
        out<<"arm "<<arm<<" shift "<<maxShift<<" fractures "<<maxBroken<<" bad "<<r.sim.stats().badParticles<<std::endl;
        ok &= r.sim.stats().badParticles==0;
        if(lift){
            liftedShift=maxShift;
            ok &= maxBroken==0 && maxShift<.03f && std::abs(r.driver.position.y-ballRadius)<.002f;
            for(int t=0;t<720&&r.driver.result==Result::Playing;++t){
                const float target=1.14f;
                float x=t<120?0:t<440?std::clamp((target-r.driver.position.x)*3.f,-.16f,.16f):t<515?-.50f:0;
                bool brake=t<60||t>=515||(t>=120&&t<440&&std::abs(target-r.driver.position.x)<.018f);
                r.advance(x,0,brake);
            }
            render(b,r,true,false);ok &= b.save("lift-deposit.bmp");
            out<<"lift final "<<int(r.driver.result)<<" seated "<<r.seated<<" contamination "<<r.driver.tailInCatch<<" ticks "<<r.ticks<<" bad "<<r.sim.stats().badParticles<<std::endl;
            ok &= r.driver.result!=Result::Lost&&r.driver.tailInCatch<=tailLimit&&r.sim.stats().badParticles==0;
            out<<"followup_deposited "<<(r.driver.result==Result::Deposited)<<std::endl;
        }else{groundShift=maxShift;ok &= maxBroken>0;}
        r.reset();ok &= r.paused&&r.ticks==0&&r.driver.position.y==ballRadius&&r.driver.cargoCount==257;
    }
    ok &= groundShift>liftedShift+.10f;
    out<<"PASS "<<ok<<std::endl;
    return ok?0:23;
}
int witness(){
    Run r; Bitmap b(1120,760);
    render(b,r,false,false);
    if(!b.save("grit-start.bmp"))return 10;
    r.paused=false;
    unsigned midBreaks=0;
    std::array<bool,7> gates{};
    gates[size_t(r.driver.receiverGate())]=true;
    for(int t=0;t<750&&r.driver.result==Result::Playing;++t){
        const float target=.90f;
        float x=t<60?0:t<350?std::clamp((target-r.driver.position.x)*3.f,-.24f,.24f):t<410?-.5f:0;
        bool brake=t<60||t>=410||(t<350&&t>=60&&std::abs(target-r.driver.position.x)<.018f);
        r.advance(x,0,brake);
        gates[size_t(r.driver.receiverGate())]=true;
        if(t==240){render(b,r,false,false); if(!b.save("grit-fracture.bmp"))return 11; midBreaks=r.driver.breaks;}
    }
    render(b,r,true,false);
    if(!b.save("grit-result.bmp"))return 12;
    const bool won=r.driver.result==Result::Deposited;
    const bool valid=won&&midBreaks>0&&r.seated==r.driver.cargoCount&&r.sim.stats().badParticles==0;
    std::ofstream report("grit-view-witness.txt");
    report<<"result="<<int(r.driver.result)<<" ticks="<<r.ticks<<" grains="<<r.sample.size()<<" broken="<<r.driver.breaks
        <<" seated="<<r.seated<<"/"<<r.driver.cargoCount<<" bad="<<r.sim.stats().badParticles<<" mid_breaks="<<midBreaks<<"\n";
    r.reset();
    const bool reset=r.paused&&r.ticks==0&&r.driver.breaks==0&&r.seated==0&&std::abs(r.driver.cargo.x-.55f)<.001f;
    report<<"reset="<<reset<<" cargo="<<r.driver.cargo.x<<"\n";
    report<<"observed gates "; for(bool g:gates)report<<g; report<<"\n";
    r.paused=false;
    for(int t=0;t<240&&r.driver.result==Result::Playing;++t)r.advance(t<60?0.f:1.f,0,t<60);
    const bool fastNotDeposited=r.driver.result!=Result::Deposited;
    report<<"full_throttle_result="<<int(r.driver.result)<<" ticks="<<r.ticks<<" broken="<<r.driver.breaks<<" seated="<<r.seated<<"/"<<r.driver.cargoCount<<" bad="<<r.sim.stats().badParticles<<"\n";
    render(b,r,false,true);
    if(!b.save("grit-full-throttle.bmp"))return 14;
    return valid&&reset&&fastNotDeposited&&gates[size_t(ReceiverGate::OpenLip)]&&gates[size_t(ReceiverGate::SeatCargo)]&&gates[size_t(ReceiverGate::Dwell)]?0:13;
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR args,int show)try{
    if(std::wstring(args)==L"--workshop-witness")return workshopWitness();
    if(std::wstring(args)==L"--workshop-shelf-witness")return workshopShelfWitness();
    if(std::wstring(args)==L"--workshop-pick-witness")return workshopPickWitness();
    if(std::wstring(args)==L"--workshop-drag-witness")return workshopDragWitness();
    if(std::wstring(args)==L"--workshop-group-witness")return workshopGroupWitness();
    if(std::wstring(args)==L"--press-witness")return pressWitness();
    if(std::wstring(args)==L"--tour-witness")return tourWitness();
    if(std::wstring(args)==L"--salvage-witness")return salvageWitness();
    if(std::wstring(args)==L"--bank-witness")return bankWitness();
    if(std::wstring(args)==L"--domino-witness")return dominoWitness();
    if(std::wstring(args)==L"--cantilever-witness")return cantileverWitness();if(std::wstring(args)==L"--silo-witness")return siloWitness();
    if(std::wstring(args)==L"--twinbins-witness")return twinWitness();
    if(std::wstring(args)==L"--transfer-witness")return transferWitness();
    if(std::wstring(args)==L"--tripworks-witness")return transferWitness(true);
    if(std::wstring(args)==L"--roster-witness")return rosterWitness();
    if(std::wstring(args)==L"--arcade-witness")return arcadeWitness();
    if(std::wstring(args)==L"--witness")return witness();
    if(std::wstring(args)==L"--catch-witness")return catchWitness();
    if(std::wstring(args)==L"--catch-settle-diagnostic")return catchSettleDiagnostic();
    if(std::wstring(args)==L"--tail-witness")return tailWitness();
    if(std::wstring(args)==L"--lift-witness")return liftWitness();
    if(std::wstring(args)==L"--replay-witness")return replayWitness();
    if(std::wstring(args)==L"--selective-witness")return selectiveWitness();
    if(std::wstring(args).rfind(L"--arena-witness ",0)==0){
        auto path=std::wstring(args).substr(16);
        if(path.size()>=2&&path.front()==L'"'&&path.back()==L'"')path=path.substr(1,path.size()-2);
        return arenaWitness(std::filesystem::path(path));
    }
    Window v;
    std::wstring command(args);
    if(command.rfind(L"--arena ",0)==0){
        auto path=command.substr(8);
        if(path.size()>=2&&path.front()==L'"'&&path.back()==L'"')path=path.substr(1,path.size()-2);
        if(path.empty()||path.find(L'"')!=std::wstring::npos)throw std::runtime_error("Usage: --arena filename");
        std::ifstream input{std::filesystem::path(path)};
        if(!input)throw std::runtime_error("Could not open custom arena file");
        v.run.custom=readArena(input);
        v.run.selectLevel(15);
    }else if(command.rfind(L"--arena",0)==0)throw std::runtime_error("Usage: --arena filename");
    else if(command.empty())v.run.startTour(); // First Shift only for ordinary interactive launch.
    WNDCLASSW cls{};cls.hInstance=inst;cls.lpfnWndProc=proc;cls.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));cls.lpszClassName=L"GritbreakVault";
    if(!RegisterClassW(&cls))return 1;
    HWND wnd=CreateWindowExW(0,cls.lpszClassName,L"GRITBREAK - Demolition arenas (T: Workshop)",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1120,760,nullptr,nullptr,inst,&v);
    if(!wnd)return 2;ShowWindow(wnd,show);SetTimer(wnd,1,16,nullptr);
    MSG m{};while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}return int(m.wParam);
}catch(const std::exception& e){MessageBoxA(nullptr,e.what(),"GRITBREAK startup error",MB_OK|MB_ICONERROR);return 3;}
