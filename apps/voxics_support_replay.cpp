#include "voxics_support_replay.hpp"

#include "voxics/lab/live_split.hpp"
#include "voxics/lab/toy_support_fixture.hpp"
#include "voxics/lab/toy_building_fixture.hpp"

#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace voxics;
using namespace voxics::lab;

void vec(std::ostream& out,Vec3 xyz){out<<'['<<xyz.x<<','<<xyz.y<<','<<xyz.z<<']';}
void voxel(std::ostream& out,IVec3 xyz){out<<'['<<xyz.x<<','<<xyz.y<<','<<xyz.z<<']';}
const char* boolean(bool value){return value?"true":"false";}
void ids(std::ostream& out,const std::vector<BodyId>& values){
    out<<'[';
    for(std::size_t i=0;i<values.size();++i){if(i)out<<',';out<<values[i];}
    out<<']';
}
void body(std::ostream& out,const Body& b,bool mask){
    const auto pose=b.gridTransform();
    const auto q=pose.rotation;
    if(!finite(pose.position)||!finite(q)||!finite(b.position)||!finite(b.linear_velocity))
        throw std::logic_error("nonfinite native body pose");
    out<<R"({"id":)"<<b.id<<R"(,"cells":)"<<b.map.solidVoxelCount()
       <<R"(,"mask_hash":")"<<b.map.stateHash()<<R"(","sleeping":)"<<boolean(b.sleeping)
       <<R"(,"grid_dimensions":)";
    voxel(out,b.map.dimensions());
    out<<R"(,"edge":)"<<b.map.voxelSize()<<R"(,"grid_position":)";
    vec(out,pose.position);
    out<<R"(,"com":)";vec(out,b.position);
    out<<R"(,"velocity":)";vec(out,b.linear_velocity);
    out<<R"(,"orientation":[)"<<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<']';
    if(mask){
        out<<R"(,"voxels":[)";
        bool first=true;
        for(const auto p:b.map.solidVoxels()){
            if(!first)out<<',';
            first=false;
            out<<'['<<p.x<<','<<p.y<<','<<p.z<<','<<b.map.voxel(p)<<']';
        }
        out<<']';
    }
    out<<'}';
}
void graph(std::ostream& out,const ToySupportGraph& g){
    out<<R"({"rooted_reaction":)"<<g.rooted_reaction
       <<R"(,"max_balance_residual":)"<<g.max_balance_residual<<R"(,"nodes":[)";
    for(std::size_t i=0;i<g.nodes.size();++i){
        if(i)out<<',';
        const auto& n=g.nodes[i];
        out<<R"({"cells":)"<<n.cells<<R"(,"rooted":)"<<boolean(n.rooted)
           <<R"(,"applied_load":)"<<n.applied_load<<R"(,"potential":)"<<n.potential<<'}';
    }
    out<<R"(],"links":[)";
    for(std::size_t i=0;i<g.links.size();++i){
        if(i)out<<',';
        const auto& l=g.links[i];
        out<<R"({"cell":)";voxel(out,l.voxel);
        out<<R"(,"nodes":[)"<<l.a<<','<<l.b<<R"(],"stiffness":)"<<l.stiffness
           <<R"(,"capacity":)"<<l.capacity<<R"(,"signed_load":)"<<l.signed_load<<'}';
    }
    out<<"]}";
}
void applyAuthoredCut(std::ostream& out,World& w,const ToySupportModel& m,IVec3 cell){
    const auto tick=w.tick(),before=w.stateHash();
    if(!w.body(m.source).map.occupied(cell))throw std::logic_error("authored path is no longer present");
    const auto source_cells=w.body(m.source).map.solidVoxelCount();
    const auto released=StaticSplitExperiment::cut(w,m.source,cell,m.anchors);
    if(w.tick()!=tick||w.stateHash()==before||!released.empty()||
       w.body(m.source).map.solidVoxelCount()+1!=source_cells)
        throw std::logic_error("authored cut did not remove exactly one cell without releasing a body");
    out<<R"({"event":"cut","kind":"authored","source_tick":)"<<tick<<R"(,"cell":)";
    voxel(out,cell);
    out<<R"(,"before_hash":")"<<before<<R"(","after_hash":")"<<w.stateHash()
       <<R"(","before_source_cells":)"<<source_cells
       <<R"(,"after_source_cells":)"<<w.body(m.source).map.solidVoxelCount()<<R"(,"released":)";
    ids(out,released);
    out<<"}\n";
}
std::string trace(World& w,const ToySupportModel& m,const SupportReplayProgram& p,ToySupportAnalysisCache* cache){
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<std::setprecision(17);
    if(p.building){
        out<<R"({"event":"header","schema":1,"scene":")"
           <<(p.three_story?"toy-three-story-v1":"toy-building-v1")<<R"(","fixed_dt_s":)"
           <<w.config().fixed_dt<<R"(,"start_tick":)"<<w.tick()<<R"(,"end_tick":)"<<p.until
           <<R"(,"gravity":)";vec(out,w.config().gravity);
    }else{
        out<<R"({"event":"header","schema":1,"scene":"toy-support-v1","fixed_dt_s":)"
           <<w.config().fixed_dt<<R"(,"start_tick":)"<<w.tick()<<R"(,"end_tick":)"<<p.until
           <<R"(,"capacity_b":)"<<p.capacity_b<<R"(,"cut_a_tick":)";
        if(p.cut_a_tick)out<<*p.cut_a_tick;else out<<"null";
    }
    out<<"}\n";
    out<<R"({"event":"initial","tick":)"<<w.tick()<<R"(,"state_hash":")"<<w.stateHash()
       <<R"(","source":)";
    body(out,w.body(m.source),true);
    out<<"}\n";
    while(w.tick()<p.until){
        const auto t=w.tick();
        if(p.cut_a_tick==t)applyAuthoredCut(out,w,m,toy_support_a);
        bool building_edit=false;
        for(const auto& edit:p.edits)if(edit.tick==t){
            applyAuthoredCut(out,w,m,edit.cell);
            building_edit=true;
        }
        const auto before=w.stateHash();
        // The optional cache changes only graph construction, never the native step.
        const auto s=cache?stepToySupportGraph(w,m,*cache):stepToySupportGraph(w,m);
        if(s.source_tick!=t||w.tick()!=t+1||!std::isfinite(s.physics.max_penetration))
            throw std::logic_error("invalid native toy step");
        out<<R"({"event":"step","source_tick":)"<<s.source_tick<<R"(,"tick":)"<<w.tick()
           <<R"(,"before_hash":")"<<before<<R"(","state_hash":")"<<w.stateHash()<<R"(","graph":)";
        graph(out,s.graph);
        out<<R"(,"automatic_cut":)";
        if(s.opened)voxel(out,*s.opened);else out<<"null";
        out<<R"(,"released":)";ids(out,s.released);
        if(p.building){
            out<<R"(,"dynamic_contact_pairs":)"<<s.physics.dynamic_contact_pairs
               <<R"(,"dynamic_impulse_pairs":)"<<s.physics.dynamic_impulse_pairs
               <<R"(,"contact_wake_events":)"<<s.physics.contact_wake_events
               <<R"(,"max_penetration":)"<<s.physics.max_penetration;
        }
        out<<R"(,"source":)";body(out,w.body(m.source),building_edit||s.opened.has_value());
        out<<R"(,"dynamic":[)";
        bool first=true;
        for(const auto& b:w.bodies())if(!b.is_static){
            if(!first)out<<',';
            first=false;
            bool new_body=false;
            for(auto id:s.released)if(b.id==id)new_body=true;
            body(out,b,new_body);
        }
        out<<"]}\n";
    }
    return std::move(out).str();
}
} // namespace

void executeSupportReplay(const SupportReplayProgram& program,unsigned threads,bool enable_cache,std::ostream& out){
    WorldConfig cfg;
    if(!program.building)cfg.gravity={0,-1,0};
    cfg.narrowphase_threads=threads;
    World w(cfg);
    w.addStaticPlane();
    const auto source=program.building?w.addBody(makeToyBuildingCells(program.three_story),{},true)
                                      :w.addBody(makeToySupportCells(),toy_support_pose,true);
    const auto model=program.building?toyBuildingModel(source,14000,program.three_story):toySupportModel(source,program.capacity_b);
    w.captureBaseline();
    const auto baseline=w.stateHash();
    ToySupportAnalysisCache storage;
    auto* cache=enable_cache?&storage:nullptr;
    const auto first=trace(w,model,program,cache);
    w.resetBaseline();
    if(w.tick()!=0||w.stateHash()!=baseline||trace(w,model,program,cache)!=first)
        throw std::logic_error("toy support reset changed the receipt");
    out<<first<<R"({"event":"end","tick":)"<<w.tick()
       <<R"(,"state_hash":")"<<w.stateHash()<<R"(","reset_verified":true})"<<'\n';
}
