// GPL-3.0-only. Transactional arena authoring shared by Windows and CPU checks.
#pragma once
#include "gritbreak.h"
#include <algorithm>
#include <deque>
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
struct ArenaWorkshop {
    ArenaSpec draft;
    Scene preview;
    size_t row=0, field=0;
    std::string status="Staged only";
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
            from.pop_back();status=label;return true;
        }catch(const std::runtime_error& e){status=e.what();return false;}
    }
    bool undo(){return restore(undoHistory,redoHistory,"Undid staged edit");}
    bool redo(){return restore(redoHistory,undoHistory,"Redid staged edit");}
    explicit ArenaWorkshop(ArenaSpec a):draft(std::move(a)),preview(authoredArena(draft)){}
    size_t rows()const{return 1+draft.solids.size()+draft.stock.size();}
    bool isSolid()const{return row>0&&row<=draft.solids.size();}
    size_t fields()const{return row==0?1:isSolid()?10:6;}
    void selectRow(int d){row=(row+rows()+(d>0?1:rows()-1))%rows();field=0;}
    void selectField(int d){field=(field+fields()+(d>0?1:fields()-1))%fields();}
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
        return row==0?"Seed":isSolid()?solid[f]:stock[f];
    }
    long long value(size_t f)const{
        if(!row)return draft.seed;
        if(isSolid()){auto o=draft.solids[row-1];return solidField(o,f);}
        auto o=draft.stock[row-1-draft.solids.size()];return stockField(o,f);
    }
    bool replace(ArenaSpec candidate){
        try{
            std::ostringstream a,b;writeArena(a,draft);writeArena(b,candidate);
            if(a.str()==b.str()){status="Already staged";return true;}
            auto built=authoredArena(candidate);
            remember(undoHistory);redoHistory.clear();
            draft=std::move(candidate);preview=std::move(built);
            row=std::min(row,rows()-1);field=std::min(field,fields()-1);status="Valid staged geometry";return true;}
        catch(const std::runtime_error& e){status=e.what();return false;}
    }
    bool change(int delta){
        auto a=draft;
        if(!row){const long long v=static_cast<long long>(a.seed)+delta;
            if(v<0||v>4294967295LL){status="Seed outside range";return false;}
            a.seed=static_cast<unsigned>(v);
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
        if(isSolid())translate(a.solids[row-1],dx,dy,dz);
        else translate(a.stock[row-1-a.solids.size()],dx,dy,dz);
        return replace(std::move(a));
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
                row=solid?draft.solids.size():rows()-1;field=0;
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
            if(replace(std::move(a))){row=loose?rows()-1:draft.solids.size();field=0;return true;}
        }
        status="No legal free placement or authoring budget exhausted";return false;
    }
    bool import(std::istream& input){
        try{return replace(readArena(input));}catch(const std::runtime_error& e){status=e.what();return false;}
    }
    void exportTo(std::ostream& out)const{writeArena(out,draft);}
};
}
