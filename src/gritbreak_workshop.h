// GPL-3.0-only. Transactional arena authoring shared by Windows and CPU checks.
#pragma once
#include "gritbreak.h"
#include <algorithm>
#include <deque>
#include <filesystem>
#include <string_view>
#include <cmath>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
namespace gritbreak {
inline ArenaSpec workshopStarter(){
    ArenaSpec a; a.seed=73;
    a.solids={{0,1,1,65,-34,20,-6,5,20,28},{1,2,1,80,40,26,8,5,26,25},
              {2,1,1,55,104,32,-5,5,32,24},{-1,3,2,100,18,3,-64,56,3,2}};
    a.stock={{1600,-24,0,-26,24,26},{1800,54,0,-29,92,29}};
    return a;
}
// Only this application's numbered copies are discoverable. Ignore unrelated files,
 // noncanonical names and links. Numeric ordering remains correct beyond 9.
inline int workshopCopyNumber(std::wstring_view name){
    constexpr std::wstring_view prefix=L"workshop-", suffix=L".arena";
    if(!name.starts_with(prefix)||!name.ends_with(suffix))return 0;
    auto digits=name.substr(prefix.size(),name.size()-prefix.size()-suffix.size());
    if(digits.empty()||digits.size()>3||digits.front()==L'0')return 0;
    int n=0;for(auto c:digits){if(c<L'0'||c>L'9')return 0;n=n*10+int(c-L'0');}
    return n;
}
inline std::vector<std::filesystem::path> workshopCopies(const std::filesystem::path& directory){
    std::vector<std::filesystem::path> files;std::error_code ec;
    std::filesystem::directory_iterator it(directory,ec),end;
    for(;!ec&&it!=end;it.increment(ec)){
        auto file=it->path();std::error_code typeError;
        if(workshopCopyNumber(file.filename().wstring())&&
           std::filesystem::is_regular_file(it->symlink_status(typeError))&&!typeError)files.push_back(file);
    }
    if(ec)return {};
    std::sort(files.begin(),files.end(),[](const auto&a,const auto&b){return workshopCopyNumber(a.filename().wstring())<workshopCopyNumber(b.filename().wstring());});
    return files;
}
// Read-only native start census. Use the same ArcadeScore reset implementation
// as live play so an author sees real eligible bonds, not descriptor estimates.
// A stock census is an upper bound, not a guarantee that a drive can clear it.
struct WorkshopContractBudget {
    std::array<unsigned,arcadeTargetCount> bonds{}, movable{};
    int protectedIndex=-1;
    unsigned eligibleBonds=0, eligibleMovable=0, eligibleGroups=0;
    unsigned requiredBonds=0,requiredMoved=0,requiredGroups=0,seconds=0;
    unsigned protectedBondLoss=0,protectedMoveLoss=0,looseStock=0;
    bool custom=false, feasible=false;
};
inline WorkshopContractBudget workshopContractBudget(const Scene& scene,const ArenaContract& contract){
    ArcadeScore start;
    start.reset(scene,false,false,false,contract);
    WorkshopContractBudget b;
    b.custom=contract.enabled!=0;b.protectedIndex=start.protectedIndex();
    b.bonds=start.totalBonds;b.movable=start.targetGrains;
    b.eligibleBonds=start.total;b.requiredBonds=start.required;
    b.requiredGroups=b.custom?unsigned(contract.groups):2u;
    b.requiredMoved=b.custom?unsigned(contract.displaced):100u;
    b.seconds=b.custom?unsigned(contract.seconds):unsigned(arcadeDuration);
    b.looseStock=unsigned(std::count(scene.source.begin(),scene.source.end(),arcadeStockId));
    for(unsigned i=0;i<arcadeTargetCount;++i){
        if(int(i)==b.protectedIndex){
            b.protectedBondLoss=isolationDamageLimit(b.bonds[i]);
            b.protectedMoveLoss=isolationMoveLimit(b.movable[i]);
        }else{
            b.eligibleGroups+=b.bonds[i]>0;b.eligibleMovable+=b.movable[i];
        }
    }
    b.feasible=b.requiredBonds>0&&b.requiredBonds<=b.eligibleBonds&&
        b.requiredMoved<=b.eligibleMovable&&b.requiredGroups<=b.eligibleGroups&&
        (b.protectedIndex<0||(b.protectedBondLoss>0&&b.protectedMoveLoss>0));
    return b;
}
struct ArenaWorkshop {
    ArenaSpec draft;
    Scene preview;
    size_t row=0, field=0;
    std::string status="Staged only";
    // Transient modal inspector; never serialized or part of geometry history.
    std::optional<WorkshopContractBudget> contractBudget;
    void openContractBudget(){contractBudget=workshopContractBudget(preview,draft.contract);}
    void closeContractBudget(){contractBudget.reset();}
    // Ephemeral authoring scope, not a serialized arena property or physics state.
    // Only selected target solids can activate group movement; all matching source
    // objects translate together, including separated support pieces.
    bool groupMove=false;
    bool canGroupMove()const{return isSolid()&&draft.solids[row-1].target>=0;}
    void normalizeMovementScope(){if(!canGroupMove())groupMove=false;}
    bool groupMoving()const{return groupMove&&canGroupMove();}
    bool toggleGroupMove(){
        if(!canGroupMove()){groupMove=false;status="Select a breakable target solid first";return false;}
        groupMove=!groupMove;
        status=groupMove?"Target group: nudge, drag or R turn":"Single object move";
        return true;
    }
    std::vector<size_t> movementRows()const{
        if(!row)return {};
        if(!groupMoving())return {row};
        const int target=draft.solids[row-1].target;
        std::vector<size_t> out;
        for(size_t i=0;i<draft.solids.size();++i)
            if(draft.solids[i].target==target)out.push_back(i+1);
        return out;
    }
    // History owns only authored descriptors and selection; native Scene is rebuilt.
    static constexpr size_t historyLimit=32;
    struct Checkpoint { ArenaSpec draft; size_t row,field; };
    std::deque<Checkpoint> undoHistory,redoHistory;
    size_t undoCount()const{return undoHistory.size();}
    size_t redoCount()const{return redoHistory.size();}
    void remember(std::deque<Checkpoint>& stack){
        stack.push_back({draft,row,field});
        if(stack.size()>historyLimit)stack.pop_front();
    }
    bool restore(std::deque<Checkpoint>& from,std::deque<Checkpoint>& to,const char* label){
        if(from.empty()){status="No staged history in this direction";return false;}
        try{
            const auto& cp=from.back();
            auto next=cp.draft;auto built=authoredArena(next);
            const auto nextRow=cp.row,nextField=cp.field;
            remember(to);
            draft=std::move(next);preview=std::move(built);
            row=std::min(nextRow,rows()-1);field=std::min(nextField,fields()-1);
            normalizeMovementScope();from.pop_back();status=label;return true;
        }catch(const std::runtime_error& e){status=e.what();return false;}
    }
    bool undo(){return restore(undoHistory,redoHistory,"Undid staged edit");}
    bool redo(){return restore(redoHistory,undoHistory,"Redid staged edit");}
    explicit ArenaWorkshop(ArenaSpec a):draft(std::move(a)),preview(authoredArena(draft)){}
    size_t rows()const{return 1+draft.solids.size()+draft.stock.size();}
    bool isSolid()const{return row>0&&row<=draft.solids.size();}
    size_t fields()const{return row==0?7:isSolid()?10:6;}
    void selectRow(int d){row=(row+rows()+(d>0?1:rows()-1))%rows();field=0;normalizeMovementScope();}
    void selectField(int d){field=(field+fields()+(d>0?1:fields()-1))%fields();}
    static int& contractField(ArenaContract& c,size_t f){
        int* values[]={&c.enabled,&c.percent,&c.groups,&c.displaced,&c.seconds,&c.protectedGroup};
        return *values[f-1];
    }
    static int& solidField(ArenaSolid& o,size_t f){
        int* values[]={&o.target,&o.material,&o.support,&o.seam,&o.x,&o.y,&o.z,&o.nx,&o.ny,&o.nz};
        return *values[f];
    }
    static int& stockField(ArenaStock& o,size_t f){
        int* values[]={&o.count,&o.x,&o.y,&o.z,&o.hiX,&o.hiZ};return *values[f];
    }
    const char* fieldName(size_t f)const{
        static const char* solid[]={"Target","Material","Support","Seam %","Centre X (cm)","Centre Y","Centre Z","Width cells","Height cells","Depth cells"};
        static const char* stock[]={"Count","Min X (cm)","Bottom Y","Min Z","Max X","Max Z"};
        static const char* world[]={"Seed","Custom contract (0/1)","Required fracture %","Distinct groups","Moved grains","Time limit (s)","Protect (0=off,1-3)"};
        return row==0?world[f]:isSolid()?solid[f]:stock[f];
    }
    long long value(size_t f)const{
        if(!row){if(!f)return draft.seed;auto c=draft.contract;return contractField(c,f);}
        if(isSolid()){auto o=draft.solids[row-1];return solidField(o,f);}
        auto o=draft.stock[row-1-draft.solids.size()];return stockField(o,f);
    }
    // The two orthographic workshop views share authored bounds and hit tests.
    // Repeated clicks in overlapping projections cycle only the candidates.
    struct Bounds {float x0,x1,y0,y1,z0,z1;};
    Bounds bounds(size_t r)const{
        if(r>0&&r<=draft.solids.size()){
            const auto o=draft.solids[r-1];
            return {(o.x-o.nx)*.01f,(o.x+o.nx)*.01f,(o.y-o.ny)*.01f,(o.y+o.ny)*.01f,(o.z-o.nz)*.01f,(o.z+o.nz)*.01f};
        }
        const auto o=draft.stock[r-1-draft.solids.size()];
        const float x0=o.x*.01f,x1=o.hiX*.01f,y0=o.y*.01f,z0=o.z*.01f,z1=o.hiZ*.01f;
        const int nx=std::max(1,int((x1-x0)/.0224f-.5f)),nz=std::max(1,int((z1-z0)/.0224f-.5f));
        return {x0,x1,y0,y0+.0205f+float((o.count-1)/(nx*nz))*.0144f,z0,z1};
    }
    bool selectAt(bool front,float x,float yz){
        std::vector<size_t> candidates;
        for(size_t r=1;r<rows();++r){
            const auto b=bounds(r);
            if(x>=b.x0&&x<=b.x1&&yz>=(front?b.y0:b.z0)&&yz<=(front?b.y1:b.z1))candidates.push_back(r);
        }
        if(candidates.empty()){status="No object at this point";return false;}
        auto it=std::find(candidates.begin(),candidates.end(),row);
        row=(it!=candidates.end()&&++it!=candidates.end())?*it:candidates.front();
        field=0;normalizeMovementScope();
        status=candidates.size()>1?"Overlapping bounds: click again to cycle":"Selected object";
        return true;
    }
    // One pointer gesture previews a descriptor translation; validation and
    // history happen only on release, never on a mouse-move event.
    struct Drag {size_t row; bool front; float originX,originYZ; int dx=0,dy=0,dz=0;};
    std::optional<Drag> drag;
    bool beginDrag(bool front,float x,float yz){
        drag.reset();
        if(!std::isfinite(x)||!std::isfinite(yz)||!selectAt(front,x,yz))return false;
        drag=Drag{row,front,x,yz};
        return true;
    }
    void cancelDrag(){
        if(drag){drag.reset();status="Pointer move canceled";}
    }
    bool dragTo(bool front,float x,float yz){
        if(!drag||drag->front!=front||drag->row!=row||!std::isfinite(x)||!std::isfinite(yz))return false;
        const double dx=(double(x)-drag->originX)*100.,d=(double(yz)-drag->originYZ)*100.;
        if(std::abs(dx)>300.5||std::abs(d)>300.5)return false;
        drag->dx=int(std::lround(dx));drag->dy=front?int(std::lround(d)):0;
        drag->dz=front?0:int(std::lround(d));
        if(drag->dx||drag->dy||drag->dz)status="Release pointer to validate placement";
        return true;
    }
    Bounds dragBounds(size_t r)const{
        auto b=bounds(r);
        const float dx=drag->dx*.01f,dy=drag->dy*.01f,dz=drag->dz*.01f;
        b.x0+=dx;b.x1+=dx;b.y0+=dy;b.y1+=dy;b.z0+=dz;b.z1+=dz;
        return b;
    }
    Bounds dragBounds()const{return dragBounds(drag->row);}
    bool finishDrag(bool front,float x,float yz){
        if(!dragTo(front,x,yz)){cancelDrag();return false;}
        const auto move=*drag;drag.reset();
        if(!move.dx&&!move.dy&&!move.dz)return true;
        return nudge(move.dx,move.dy,move.dz);
    }
    // Rotate the selected authored footprint, or its complete target group, in
    // 90-degree increments about the selected centre.
    // Preserve counts and source role; reject geometry outside the native bounds
    // and stock centres that cannot be exactly represented on the 1 cm grid.
    bool quarterTurn(bool reverse=false){
        if(!row){status="Select an object to rotate";return false;}
        auto a=draft;
        if(groupMoving()){
            // Rotate all sections around the selected solid's centre, keeping
            // integer-centimetre positions, vertical placement and source roles.
            // The existing schema encodes shoulder pins along Z only, so a
            // grouped yaw must refuse such sections rather than silently
            // substituting a different support axis. Seams are regenerated by
            // the ordinary authoring builder in its documented lattice axes.
            const auto pivot=draft.solids[row-1];
            const auto scope=movementRows();
            for(const auto r:scope){
                auto& o=a.solids[r-1];
                if(o.support==3){status="Group turn cannot preserve Z-shoulder support";return false;}
                const int x=o.x-pivot.x,z=o.z-pivot.z;
                o.x=pivot.x+(reverse?z:-z);
                o.z=pivot.z+(reverse?-x:x);
                std::swap(o.nx,o.nz);
            }
            const bool ok=replace(std::move(a));
            if(ok&&status!="Already staged")status=reverse?"Turned target group -90 degrees":"Turned target group +90 degrees";
            return ok;
        }
        if(isSolid()){
            auto& o=a.solids[row-1];std::swap(o.nx,o.nz);
        }else{
            auto& o=a.stock[row-1-a.solids.size()];
            const int cx=o.x+o.hiX,cz=o.z+o.hiZ,dx=o.hiX-o.x,dz=o.hiZ-o.z;
            if((cx-dz)%2||(cz-dx)%2){status="Rotation needs a half-centimetre centre shift";return false;}
            o.x=(cx-dz)/2;o.hiX=(cx+dz)/2;o.z=(cz-dx)/2;o.hiZ=(cz+dx)/2;
        }
        return replace(std::move(a));
    }
    bool replace(ArenaSpec candidate){
        try{
            std::ostringstream a,b;writeArena(a,draft);writeArena(b,candidate);
            if(a.str()==b.str()){status="Already staged";return true;}
            auto built=authoredArena(candidate);
            remember(undoHistory);redoHistory.clear();
            draft=std::move(candidate);preview=std::move(built);
            row=std::min(row,rows()-1);field=std::min(field,fields()-1);normalizeMovementScope();status="Valid staged geometry";return true;}
        catch(const std::runtime_error& e){status=e.what();return false;}
    }
    bool change(int delta){
        auto a=draft;
        if(!row){
            if(!field){const long long v=static_cast<long long>(a.seed)+delta;
                if(v<0||v>4294967295LL){status="Seed outside range";return false;}
                a.seed=static_cast<unsigned>(v);
            }else{
                auto& value=contractField(a.contract,field);
                const long long v=static_cast<long long>(value)+static_cast<long long>(delta)*(field==4?10:1);
                if(v<0||v>60000){status="Contract field outside range";return false;}
                value=int(v);
            }
        }else if(isSolid()){
            auto& o=a.solids[row-1];
            solidField(o,field)+=delta;
            // Role is an atomic edit: fixed rails cannot accidentally become breakable.
            if(field==0){if(o.target==-1){o.material=3;o.support=2;}else if(o.target>=0&&o.target<=2&&o.material==3){o.material=1;o.support=1;}}
        }else{auto& o=a.stock[row-1-a.solids.size()];stockField(o,field)+=delta*(field==0?100:1);}
        return replace(std::move(a));
    }
    // A rigid authoring translation changes both stock corners together.
    // This is an edit of the starting descriptor, never a live particle move.
    static void translate(ArenaSolid& o,int dx,int dy,int dz){
        o.x+=dx;o.y+=dy;o.z+=dz;
    }
    static void translate(ArenaStock& o,int dx,int dy,int dz){
        o.x+=dx;o.hiX+=dx;o.y+=dy;o.z+=dz;o.hiZ+=dz;
    }
    bool nudge(int dx,int dy,int dz){
        if(!row){status="Select an object to move";return false;}
        if(dx< -300||dx>300||dy< -300||dy>300||dz< -300||dz>300){
            status="Move outside authoring range";return false;
        }
        auto a=draft;
        const bool group=groupMoving();
        for(const auto r:movementRows()){
            if(r<=a.solids.size())translate(a.solids[r-1],dx,dy,dz);
            else translate(a.stock[r-1-a.solids.size()],dx,dy,dz);
        }
        const bool ok=replace(std::move(a));
        if(ok&&group&&(dx||dy||dz))status="Moved complete target group";
        return ok;
    }
    // A copied multi-solid assembly gets a genuinely independent target tag.
    // Existing tags, protected group, stock parcels and contract settings stay intact.
    // Validate the entire new group at one offset; never copy members piecemeal.
    bool duplicateGroup(){
        if(!groupMoving()){status="Enable G on a breakable target group first";return false;}
        unsigned occupied=0;
        for(const auto& o:draft.solids)if(o.target>=0)occupied|=1u<<unsigned(o.target);
        int fresh=-1;for(int g=0;g<int(arcadeTargetCount);++g)if(!(occupied&(1u<<g))){fresh=g;break;}
        if(fresh<0){status="No unused target group (three supported)";return false;}
        const auto scope=movementRows();
        size_t count=0, selectedOffset=0;
        for(size_t n=0;n<scope.size();++n){
            const auto& o=draft.solids[scope[n]-1];
            count+=size_t(o.nx)*o.ny*o.nz;
            if(scope[n]==row)selectedOffset=n;
        }
        if(draft.solids.size()+draft.stock.size()+scope.size()>64||preview.pos.size()+count>60000){
            status="Group clone exceeds authoring budget";return false;
        }
        struct Offset {int x,z;};
        std::vector<Offset> offsets;
        for(int x=-290;x<=290;x+=5)for(int z=-135;z<=135;z+=5)
            if(x||z)offsets.push_back({x,z});
        std::sort(offsets.begin(),offsets.end(),[](const Offset& a,const Offset& b){
            const int aa=a.x*a.x+a.z*a.z,bb=b.x*b.x+b.z*b.z;
            if(aa!=bb)return aa<bb;
            if(a.x!=b.x)return a.x>b.x;
            return a.z>b.z;
        });
        const auto firstNew=draft.solids.size()+1;
        for(const auto d:offsets){
            auto a=draft;
            for(const auto r:scope){
                auto o=draft.solids[r-1];translate(o,d.x,0,d.z);o.target=fresh;
                a.solids.push_back(o);
            }
            if(replace(std::move(a))){
                row=firstNew+selectedOffset;field=0;normalizeMovementScope();
                status="Cloned complete assembly to independent target group "+std::to_string(fresh+1);
                return true;
            }
        }
        status="No legal 5 cm target-group clone placement";return false;
    }
    bool duplicate(){
        if(!row){status="Select an object to duplicate";return false;}
        const bool solid=isSolid();
        const auto count=solid?draft.solids[row-1].nx*draft.solids[row-1].ny*draft.solids[row-1].nz:
            draft.stock[row-1-draft.solids.size()].count;
        if(draft.solids.size()+draft.stock.size()>=64||preview.pos.size()+size_t(count)>60000){
            status="Duplicate exceeds authoring budget";return false;
        }
        // Deterministic closest-first 5 cm horizontal offsets within the arena
        // spread. Preserve height, complete descriptor and existing object order.
        struct Offset {int x,z;};
        std::vector<Offset> offsets;
        for(int x=-290;x<=290;x+=5)for(int z=-135;z<=135;z+=5)
            if(x||z)offsets.push_back({x,z});
        std::sort(offsets.begin(),offsets.end(),[](const Offset& a,const Offset& b){
            const int aa=a.x*a.x+a.z*a.z,bb=b.x*b.x+b.z*b.z;
            if(aa!=bb)return aa<bb;
            if(a.x!=b.x)return a.x>b.x;
            return a.z>b.z;
        });
        for(const auto d:offsets){
            auto a=draft;
            if(solid){auto o=a.solids[row-1];translate(o,d.x,0,d.z);a.solids.push_back(o);}
            else{auto o=a.stock[row-1-a.solids.size()];translate(o,d.x,0,d.z);a.stock.push_back(o);}
            if(replace(std::move(a))){
                row=solid?draft.solids.size():rows()-1;field=0;normalizeMovementScope();
                status="Duplicated at nearest legal 5 cm offset";return true;
            }
        }
        status="No legal 5 cm duplicate placement";return false;
    }
    bool remove(){
        if(!row){status="Select an object to remove";return false;}
        auto a=draft;
        if(isSolid())a.solids.erase(a.solids.begin()+row-1);else a.stock.erase(a.stock.begin()+row-1-a.solids.size());
        return replace(std::move(a));
    }
    bool add(bool loose){
        // Search ordinary legal starts, never overlap, never bypass native authoring validator.
        for(int x=-50;x<=140;x+=10)for(int z=-60;z<=50;z+=10){
            auto a=draft;
            if(loose)a.stock.push_back({100,x,0,z,x+10,z+10});
            else a.solids.push_back({0,1,1,70,x,5,z,4,5,4});
            if(replace(std::move(a))){row=loose?rows()-1:draft.solids.size();field=0;normalizeMovementScope();return true;}
        }
        status="No legal free placement or authoring budget exhausted";return false;
    }
    bool import(std::istream& input){
        try{return replace(readArena(input));}catch(const std::runtime_error& e){status=e.what();return false;}
    }
    void exportTo(std::ostream& out)const{writeArena(out,draft);}
};
}
