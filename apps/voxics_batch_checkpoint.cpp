#include "voxics_batch_checkpoint.hpp"
#include "voxics/lab/toy_support_batch_fixture.hpp"

#include <array>
#include <iomanip>
#include <locale>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {
using namespace voxics;
using namespace voxics::lab;
using namespace voxics::lab::batch_checkpoint;
constexpr unsigned compact_end=260,slab_end=600;
constexpr std::string_view usage=
    "usage: voxics_replay --batch-checkpoint <settled|both|mixed|late-reject> <serial|reuse> [--threads 1|4] [--research-floor-support]\n";
using detail::require;

void vec(std::ostream& out,Vec3 value){out<<'['<<value.x<<','<<value.y<<','<<value.z<<']';}
void cell(std::ostream& out,IVec3 value){out<<'['<<value.x<<','<<value.y<<','<<value.z<<']';}

void frame(std::ostream& out,const World& w) {
    out<<R"({"event":"frame","tick":)"<<w.tick()<<R"(,"state_hash":")"<<w.stateHash()<<R"(","moving":[)";
    bool comma=false;
    for(auto id:child_ids){
        const auto& b=w.body(id);
        if(comma)out<<',';
        comma=true;
        const auto pose=b.gridTransform();
        const auto q=pose.rotation;
        out<<R"({"id":)"<<b.id<<R"(,"cells":)"<<b.map.solidVoxelCount()
           <<R"(,"mask_hash":")"<<b.map.stateHash()<<R"(","sleeping":)"<<(b.sleeping?"true":"false")
           <<R"(,"com":)";vec(out,b.position);
        out<<R"(,"grid_position":)";vec(out,pose.position);
        out<<R"(,"orientation":[)"<<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<"]}";
    }
    out<<"]}\n";
}

void support(std::ostream& out,const World& w,const ToySupportBatchStep& step) {
    for(const auto& x:step.sources) {
        const auto& retained=w.body(x.source);
        out<<R"({"event":"support","source_tick":)"<<step.source_tick<<R"(,"native_tick":)"<<w.tick()
           <<R"(,"source":)"<<x.source<<R"(,"load":)"<<x.graph.rooted_reaction<<R"(,"opened":)";
        if(x.opened)cell(out,*x.opened);
        else out<<"null";
        out<<R"(,"released":[)";
        for(std::size_t i=0;i<x.released.size();++i) {
            if(i)out<<',';
            out<<x.released[i];
        }
        out<<R"(],"retained_cells":)"<<retained.map.solidVoxelCount()<<R"(,"retained_hash":")"
           <<retained.map.stateHash()<<R"(","state_hash":")"<<w.stateHash()<<"\"}\n";
    }
}

void rejection(std::ostream& out,Fixture& fixture,ToySupportFieldSchedule schedule) {
    auto& w=fixture.w;
    w.scheduleImpulse(boundary,0,{},{});
    const auto before=w.stateHash();
    const auto bodies=w.bodies().size();
    std::array<const CollisionShape*,4> old{};
    require(bodies==old.size(),"unexpected body count before negative replay");
    for(BodyId i=0;i<bodies;++i)old[i]=w.body(i).shape.get();
    std::string error;
    try{(void)fixture.advance(schedule,false);}catch(const std::exception& e){error=e.what();}
    const auto after=w.stateHash();
    require(error=="cannot apply impulse to static body"&&w.tick()==boundary&&before==after&&w.bodies().size()==bodies,
            "late rejection was not the expected atomic stock error");
    for(BodyId i=0;i<bodies;++i)
        require(old[i]==w.body(i).shape.get(),"late rejection replaced an original shape");
    out<<R"({"event":"rejection","tick":)"<<w.tick()
       <<R"(,"reason":"cannot apply impulse to static body","before_hash":")"<<before
       <<R"(","after_hash":")"<<after<<R"(","body_count":)"<<bodies<<"}\n";
    w.resetBaseline();
    require(w.tick()==boundary&&w.stateHash()==fixture.baseline,"late rejection reset lost the shared boundary");
    out<<R"({"event":"retry","tick":)"<<w.tick()
       <<R"(,"state_hash":")"<<w.stateHash()<<"\"}\n";
}

struct Tape {std::string jsonl;bool settled{};};
Tape tape(Fixture& fixture,ToySupportFieldSchedule schedule,unsigned end_tick,bool reverse) {
    auto& w=fixture.w;
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<std::setprecision(17);
    const auto shared=fixture.advance(schedule,reverse);
    support(out,w,shared);
    StepMetrics metrics=shared.physics;
    unsigned contact_ticks=0,steady=0,sleep_start=0;
    bool plane=false;
    std::array<std::pair<Vec3,Quat>,2> resting;
    for(;;){
        if(metrics.floor_support_admissions)
            out<<R"({"event":"floor_support_admission","tick":)"<<w.tick()
               <<R"(,"count":)"<<metrics.floor_support_admissions<<"}\n";
        if(metrics.contacts||metrics.analytic_contacts||metrics.dynamic_contact_pairs){
            ++contact_ticks;
            plane|=metrics.analytic_contacts!=0;
            out<<R"({"event":"collision","tick":)"<<w.tick()
               <<R"(,"kind":"native_contact_rows","peak_rows":)"<<metrics.contacts
               <<R"(,"analytic_rows":)"<<metrics.analytic_contacts
               <<R"(,"dynamic_pairs":)"<<metrics.dynamic_contact_pairs
               <<R"(,"dynamic_impulse_pairs":)"<<metrics.dynamic_impulse_pairs<<"}\n";
        }
        if(w.body(child_ids[0]).sleeping&&w.body(child_ids[1]).sleeping){
            for(unsigned i=0;i<child_ids.size();++i) {
                const auto& b=w.body(child_ids[i]);
                const auto pose=std::pair{b.position,b.orientation};
                if(!steady)resting[i]=pose;
                else require(resting[i]==pose,"sleeping checkpoint bodies did not keep their resting poses");
            }
            if(!steady)sleep_start=static_cast<unsigned>(w.tick());
            if(++steady==30)out<<R"({"event":"settled","tick":)"<<w.tick()
                               <<R"(,"sleep_start":)"<<sleep_start<<R"(,"ids":[4,5]})"<<'\n';
        }else{
            steady=0;
        }
        frame(out,w);
        if(w.tick()==end_tick)break;
        metrics=w.step();
    }
    require(plane&&contact_ticks,"no actual plane contact in this checkpoint");
    const bool settled=steady>=30;
    out<<R"({"event":"end","tick":)"<<w.tick()<<R"(,"state_hash":")"<<w.stateHash()
       <<R"(","collision_ticks":)"<<contact_ticks<<R"(,"settled_frames":)"<<steady
       <<R"(,"settle_status":")"<<(settled?"verified":"not-observed")<<'"'<<'}'<<'\n';
    return {std::move(out).str(),settled};
}
} // namespace

int runBatchCheckpoint(int argc,char** argv,std::ostream& out,std::ostream& err) {
    if(argc==1&&std::string_view(argv[0])=="--help"){
        out<<usage;
        return 0;
    }
    const auto invalid=[&]{err<<usage;return 2;};
    if(argc<2)return invalid();
    const std::string_view scenario=argv[0],policy=argv[1];
    if((scenario!="settled"&&scenario!="both"&&scenario!="mixed"&&scenario!="late-reject")||
       (policy!="serial"&&policy!="reuse"))
        return invalid();
    unsigned workers=1;
    bool threads_seen=false,research_floor_support=false;
    for(int i=2;i<argc;++i) {
        const std::string_view option=argv[i];
        if(option=="--threads"&&!threads_seen&&i+1<argc) {
            threads_seen=true;
            const std::string_view count=argv[++i];
            if(count=="4")workers=4;
            else if(count!="1")return invalid();
        }else if(option=="--research-floor-support"&&!research_floor_support) {
            research_floor_support=true;
        }else return invalid();
    }
    try{
        const auto schedule=policy=="reuse"?ToySupportFieldSchedule::ParallelFieldsWithRetainedReuse:
                                             ToySupportFieldSchedule::Serial;
        const bool compact=scenario=="settled"||scenario=="late-reject";
        const unsigned end_tick=compact?compact_end:slab_end;
        Fixture fixture(workers,scenario=="mixed",compact?Layout::Compact:Layout::Slabs,research_floor_support);
        std::ostringstream log;
        log.imbue(std::locale::classic());
        log<<std::setprecision(17)
           <<R"({"event":"header","schema":1,"scene":"toy-support-batch-v1","case":")"<<scenario
           <<R"(","boundary_tick":)"<<boundary<<R"(,"end_tick":)"<<end_tick
           <<R"(,"fixed_dt_s":)"<<fixture.w.config().fixed_dt
           <<R"(,"baseline_hash":")"<<fixture.baseline<<"\"}\n";
        for(const auto& edit:fixture.authored){
            log<<R"({"event":"authored_edit","tick":)"<<boundary<<R"(,"source":)"<<edit.source
               <<R"(,"cell":)";cell(log,edit.cell);
            log<<R"(,"before_hash":")"<<edit.before<<R"(","after_hash":")"<<edit.after<<"\"}\n";
        }
        log<<R"({"event":"snapshot","tick":)"<<boundary<<R"(,"before_hash":")"<<fixture.authored.back().after
           <<R"(","baseline_hash":")"<<fixture.baseline<<'"'<<'}'<<'\n';
        if(scenario=="late-reject")rejection(log,fixture,schedule);
        const auto first=tape(fixture,schedule,end_tick,false);
        const auto final=fixture.w.stateHash();
        fixture.w.resetBaseline();
        require(fixture.w.stateHash()==fixture.baseline&&fixture.w.tick()==boundary,"checkpoint reset changed the baseline");
        const auto second=tape(fixture,schedule,end_tick,true);
        require(first.jsonl==second.jsonl&&fixture.w.stateHash()==final,
                "reversed replay did not match the entire checkpoint tape");
        log<<first.jsonl<<R"({"event":"verification","reset_tick":)"<<boundary
           <<R"(,"reset_hash":")"<<fixture.baseline<<R"(","final_hash":")"<<final
           <<R"(","byte_exact_reversed_replay":true})"<<'\n';
        out<<std::move(log).str();
        out.flush();
        if(!out)throw std::runtime_error("checkpoint output failed");
        return first.settled?0:3;
    }catch(const std::exception& e){
        err<<"batch checkpoint failed: "<<e.what()<<'\n';
        return 4;
    }
}
