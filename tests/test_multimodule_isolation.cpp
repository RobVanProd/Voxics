// Four abstract game modules coexist in one stock world. No solver changes.
#include "voxics/lab/live_split.hpp"
#include "voxics/lab/toy_support_fixture.hpp"
#include "overlap_oracle.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace voxics;
using namespace voxics::lab;
namespace {
constexpr unsigned warm=60,end_tick=360,tail=301;
constexpr unsigned root=0,receiver=1,witness=2,cargo=3;
struct Spec {const char* name;double x;unsigned edit;bool hit,opens;};
constexpr std::array specs{
    Spec{"aligned-a",0,72,true,true},Spec{"offset-miss",4,80,false,true},
    Spec{"stronger",8,88,true,false},Spec{"aligned-d",12,96,true,true},
};
struct Module {
    Spec spec;
    std::array<std::optional<BodyId>,4> roles;
    ToySupportModel model;
};
void check(bool v,const std::string& why){if(!v)throw std::runtime_error(why);}
BrickMap piece(IVec3 d,std::uint16_t value){
    BrickMap m(d,toy_support_edge,{{0},{128}});
    for(int z=0;z<d.z;++z)for(int y=0;y<d.y;++y)for(int x=0;x<d.x;++x)m.setVoxel(x,y,z,value);
    return m;
}
Module build(World& w,Spec c){
    auto support_pose=toy_support_pose;support_pose.position.x+=c.x;
    const auto source=w.addBody(makeToySupportCells(),support_pose,true);
    const auto loose=w.addBody(piece({6,3,5},0x801),{{c.x+(c.hit?.1:1.2),0,.1},{}});
    const auto untouched=w.addBody(piece({3,2,3},0xc01),{{c.x-.9,0,.15},{}});
    return {c,{source,loose,untouched,std::nullopt},toySupportModel(source,c.opens?9:13)};
}
const Body& role(const World& w,const Module& m,unsigned idx){return w.body(m.roles.at(idx).value());}
std::array<double,3> bounds(const Body& b){
    const auto t=b.gridTransform();
    const auto d=b.map.dimensions();
    const auto e=b.map.voxelSize();
    std::array<double,3> out{1e9,-1e9,1e9};
    for(int x:{0,d.x})for(int y:{0,d.y})for(int z:{0,d.z}){
        const auto p=t.apply({e*x,e*y,e*z});
        out[0]=std::min(out[0],p.x);out[1]=std::max(out[1],p.x);out[2]=std::min(out[2],p.y);
    }
    return out;
}
double load(const ToySupportGraph& g,IVec3 p){
    const auto it=std::ranges::find_if(g.links,[&](const auto& l){return l.voxel==p;});
    return it==g.links.end()?0:std::abs(it->signed_load);
}
bool overloaded(const ToySupportGraph& g){
    return std::ranges::any_of(g.links,[](const auto& l){return std::abs(l.signed_load)>l.capacity;});
}
void expected(const ToySupportGraph& g,const Spec c,unsigned source_tick){
    const auto a=load(g,toy_support_a),b=load(g,toy_support_b);
    check(g.max_balance_residual==0,"changed support residual");
    if(source_tick<c.edit)check(a==4&&b==8&&g.links.size()==2&&g.rooted_reaction==12,"pre-edit graph is not 4+8");
    else if(source_tick==c.edit||!c.opens)
        check(a==0&&b==12&&g.links.size()==1&&g.rooted_reaction==12,"retained B graph is not 12");
    else check(a==0&&b==0&&g.links.empty()&&g.rooted_reaction==0,"released cargo still contributes to rooted graph");
}
struct BodyState {
    std::uint64_t map{},revision{},cells{};
    bool asleep{},fixed{};
    std::array<std::uint64_t,14> bits{};
    bool operator==(const BodyState&) const=default;
};
BodyState value(const Body& b){
    const auto p=b.position,v=b.linear_velocity,a=b.angular_velocity;const auto q=b.orientation;
    check(finite(p)&&finite(q)&&finite(v)&&finite(a)&&finite(b.inertia_local)&&std::isfinite(b.sleep_timer)&&std::isfinite(b.mass),
          "nonfinite native body state");
    const std::array reals{p.x,p.y,p.z,q.w,q.x,q.y,q.z,v.x,v.y,v.z,a.x,a.y,a.z,b.sleep_timer};
    BodyState out{b.map.stateHash(),b.map.revision(),b.map.solidVoxelCount(),b.sleeping,b.is_static};
    std::ranges::transform(reals,out.bits.begin(),[](double v){return std::bit_cast<std::uint64_t>(v);});
    return out;
}
using Roles=std::array<std::optional<BodyState>,4>;
Roles values(const World& w,const Module& m){
    Roles r;
    for(unsigned i=0;i<r.size();++i)if(m.roles[i])r[i]=value(role(w,m,i));
    return r;
}
struct ModuleFrame {
    ToySupportGraph graph;
    Roles roles;
    bool authored{},automatic{};
    unsigned released{};
    bool operator==(const ModuleFrame&) const=default;
};
struct Work {
    std::uint64_t queries{},sdf_pairs{},plane_pairs{},rows{},peak_contacts{},impulses{},wakes{};
    std::uint64_t bodies{},active{},sleeping{},refreshes{};
    unsigned inspect{},step_inspect{};
    bool operator==(const Work&) const=default;
};
struct Frame {
    std::vector<ModuleFrame> modules;
    std::uint64_t hash{};
    Work work;
    bool operator==(const Frame&) const=default;
};
struct Tape {std::vector<Roles> initial;std::vector<Frame> frames;};
struct Summary {
    unsigned first_wake{},first_rest{},first_release{};
};
struct Evidence {std::ostream *steps{},*roles{},*events{};};
void event(std::ostream* out,const char* world,const Spec& s,unsigned t,const char* what,BodyId id,unsigned created){
    if(out)*out<<world<<','<<s.name<<','<<t<<','<<what<<','<<id<<','<<created<<'\n';
}
void roleReceipt(std::ostream* out,const char* world,const World& w,const Module& m){
    if(!out)return;
    for(unsigned i=0;i<m.roles.size();++i)if(m.roles[i]){
        const auto& b=role(w,m,i);const auto p=b.gridTransform();
        *out<<world<<','<<m.spec.name<<','<<w.tick()<<','<<i<<','<<b.id<<','<<b.map.stateHash()<<','
            <<b.map.solidVoxelCount()<<','<<b.sleeping<<','<<b.position.x<<','<<b.position.y<<','<<b.position.z<<','
            <<p.position.x<<','<<p.position.y<<','<<p.position.z<<','<<p.rotation.w<<','<<p.rotation.x<<','
            <<p.rotation.y<<','<<p.rotation.z<<','<<b.linear_velocity.x<<','<<b.linear_velocity.y<<','
            <<b.linear_velocity.z<<','<<b.sleep_timer<<'\n';
    }
}
void markRelease(std::ostream* events,const char* scene,World& w,Module& m,ModuleFrame& frame,const ToySupportStep& s){
    if(!s.opened){
        check(s.released.empty(),"release did not have a structural decision");
        return;
    }
    check(*s.opened==toy_support_b&&s.released.size()==1&&!m.roles[cargo]&&m.spec.opens&&s.source_tick==m.spec.edit,
          "wrong native solver-owned structural release, or changed boundary");
    m.roles[cargo]=s.released.front();
    frame.automatic=true;frame.released=1;
    const auto& body=role(w,m,cargo);
    check(!body.is_static&&!body.sleeping&&body.map.dimensions()==IVec3{4,1,3}&&body.map.solidVoxelCount()==12,
          "native release geometry changed");
    for(auto p:body.map.solidVoxels())check(body.map.voxel(p)==0xc01,"moving voxel payload dropped");
    event(events,scene,m.spec,static_cast<unsigned>(w.tick()),"auto_B",s.released.front(),1);
}
Tape run(std::span<const Spec> layout,unsigned workers,bool shared,Evidence evidence={}){
    const char* tag=shared?"shared":"single";
    WorldConfig cfg;cfg.gravity={0,-1,0};cfg.narrowphase_threads=workers;
    World w(cfg);w.addStaticPlane();
    std::vector<Module> modules;
    for(const auto& def:layout)modules.push_back(build(w,def));
    for(unsigned t=0;t<warm;++t)w.step();
    w.captureBaseline();
    const auto baseline=w.stateHash();
    Tape tape;
    for(const auto& m:modules){
        tape.initial.push_back(values(w,m));
        check(role(w,m,receiver).sleeping&&role(w,m,witness).sleeping,"warm props are not sleeping");
        roleReceipt(evidence.roles,tag,w,m);
    }
    const auto starting=w.bodies().size();
    for(unsigned pass=0;pass<(shared?2u:1u);++pass){
        const auto e=pass?Evidence{}:evidence;
        if(pass){
            w.resetBaseline();
            for(auto& m:modules)m.roles[cargo].reset();
            check(w.stateHash()==baseline&&w.tick()==warm&&w.bodies().size()==starting,
                  "whole-world rollback did not restore warmed module set and shape journals");
        }
        std::vector<Summary> stats(modules.size());
        std::vector<Roles> terminal(modules.size());
        std::uint64_t inspection=0,wrapper=0,authored=0,releases=0,queries=0,parallel_impulse_ticks=0,max_pairs=0;
        double max_overlap=0,max_floor=0;
        for(unsigned t=warm;t<end_tick;++t){
            Frame frame;
            frame.modules.resize(modules.size());
            std::optional<unsigned> pending;
            for(unsigned i=0;i<modules.size();++i){
                auto& m=modules[i];auto& row=frame.modules[i];
                if(t==m.spec.edit){
                    const auto ids=StaticSplitExperiment::cut(w,m.model.source,toy_support_a,m.model.anchors);
                    check(ids.empty()&&w.tick()==t&&role(w,m,root).map.solidVoxelCount()==21,
                          "authored A edit detached something or advanced physics");
                    row.authored=true;++authored;
                    event(e.events,tag,m.spec,t,"authored_A",m.model.source,0);
                }
                if(shared){
                    row.graph=inspectToySupportGraph(w,m.model);
                    ++frame.work.inspect;
                    if(overloaded(row.graph)){
                        check(!pending,"shared integration attempted two automatic sources before one native tick");
                        pending=i;
                    }
                }
            }
            StepMetrics stock;
            if(!shared||pending){
                const auto i=shared?*pending:0;
                auto& m=modules[i];auto& row=frame.modules[i];
                const auto s=stepToySupportGraph(w,m.model);
                ++frame.work.step_inspect;
                if(shared)check(s.graph==row.graph,"stock wrapper changed read-only candidate graph");
                else row.graph=s.graph;
                check(s.source_tick==t,"structural wrapper integrated at wrong source boundary");
                markRelease(e.events,tag,w,m,row,s);
                stock=s.physics;
            }else stock=w.step();
            check(w.tick()==t+1&&stock.geometry_refreshes==cfg.substeps&&std::isfinite(stock.max_penetration),
                  "shared world integrated more than once or returned nonfinite physics");
            frame.work.queries=stock.narrowphase_pair_calls;
            frame.work.sdf_pairs=stock.narrowphase_sdf_pair_calls;frame.work.plane_pairs=stock.narrowphase_plane_pair_calls;
            frame.work.rows=stock.total_contact_rows;frame.work.peak_contacts=stock.dynamic_contact_pairs;
            frame.work.impulses=stock.dynamic_impulse_pairs;frame.work.wakes=stock.contact_wake_events;
            frame.work.bodies=w.bodies().size();frame.work.active=stock.active_bodies;frame.work.sleeping=stock.sleeping_bodies;
            frame.work.refreshes=stock.geometry_refreshes;
            check(stock.dynamic_contact_pairs<=(shared?2u:1u)&&stock.dynamic_impulse_pairs<=(shared?2u:1u)&&
                  stock.narrowphase_pair_calls<=cfg.substeps*w.bodies().size()*(w.bodies().size()-1)/2,
                  "unexpected native pair/inspection work");
            inspection+=frame.work.inspect;wrapper+=frame.work.step_inspect;queries+=frame.work.queries;
            if(stock.dynamic_impulse_pairs==2)++parallel_impulse_ticks;
            max_pairs=std::max(max_pairs,stock.dynamic_contact_pairs);
            for(unsigned i=0;i<modules.size();++i){
                const auto& m=modules[i];auto& row=frame.modules[i];auto& obs=stats[i];
                expected(row.graph,m.spec,t);
                check(row.automatic==(m.spec.opens&&t==m.spec.edit),"wrong automatic decision for this module boundary");
                if(row.automatic){obs.first_release=t+1;++releases;}
                row.roles=values(w,m);
                const auto& down=role(w,m,receiver);
                const auto& spare=role(w,m,witness);
                check(row.roles[witness]==tape.initial[i][witness]&&spare.sleeping,
                      "another module moved/woke an unrelated witness");
                if(!m.spec.hit||!m.spec.opens||!m.roles[cargo])
                    check(row.roles[receiver]==tape.initial[i][receiver],"unaffected receiver changed");
                if(!down.sleeping&&!obs.first_wake){
                    obs.first_wake=t+1;
                    check(stock.dynamic_contact_pairs>0&&stock.contact_wake_events>0&&m.roles[cargo]&&m.spec.hit,
                          "an aligned receiver woke without native dynamic contact");
                    event(e.events,tag,m.spec,t+1,"contact_wake",down.id,0);
                }
                if(m.roles[cargo]&&role(w,m,cargo).sleeping&&down.sleeping&&!obs.first_rest){
                    obs.first_rest=t+1;
                    event(e.events,tag,m.spec,t+1,"both_sleep",*m.roles[cargo],0);
                }
                const auto root_cells=t<m.spec.edit?22u:m.roles[cargo]?8u:21u;
                check(role(w,m,root).map.solidVoxelCount()==root_cells&&role(w,m,root).map.occupied(toy_support_anchor),
                      "rooted residue changed outside the authored/automatic edits");
                if(m.roles[cargo])
                    check(role(w,m,cargo).map.solidVoxelCount()==12,"loose voxel occupancy changed");
                for(unsigned j=0;j<m.roles.size();++j)if(m.roles[j]){
                    const auto xyz=bounds(role(w,m,j));
                    check(xyz[0]>m.spec.x-1.25&&xyz[1]<m.spec.x+2.25,
                          "a module crossed its frozen isolation corridor");
                    if(j!=root)max_floor=std::max(max_floor,-xyz[2]);
                }
                if(t+1==tail)terminal[i]=row.roles;
                if(t+1>=tail){
                    check(row.roles==terminal[i],"final sleeping role bits changed");
                    for(unsigned j:{receiver,witness,cargo})if(m.roles[j])
                        check(role(w,m,j).sleeping,"a body failed to settle within the frozen tail");
                }
                roleReceipt(e.roles,tag,w,m);
            }
            check(w.bodies().size()==starting+releases,"native world grew outside the intended released bodies");
            max_overlap=std::max(max_overlap,validateDynamicOverlap(w).max_overlap);
            frame.hash=w.stateHash();
            if(pass)check(tape.frames.at(t-warm)==frame,"whole native reset diverged at tick "+std::to_string(t+1));
            if(e.steps)*e.steps<<tag<<','<<(shared?"all":modules.front().spec.name)<<','<<t<<','<<t+1<<','
                <<frame.work.bodies<<','<<frame.work.inspect<<','<<frame.work.step_inspect<<','<<frame.work.queries<<','
                <<frame.work.sdf_pairs<<','<<frame.work.plane_pairs<<','<<frame.work.rows<<','<<frame.work.peak_contacts<<','
                <<frame.work.impulses<<','<<frame.work.wakes<<','<<frame.work.active<<','<<frame.work.sleeping<<','
                <<frame.work.refreshes<<','<<frame.hash<<'\n';
            if(!pass)tape.frames.push_back(std::move(frame));
        }
        check(authored==modules.size()&&releases==static_cast<unsigned>(std::ranges::count_if(layout,[](const auto& c){return c.opens;})),
              "wrong authored versus native release totals");
        check(inspection==(shared?300*modules.size():0)&&wrapper==(shared?3u:300u),"inspection/step work changed");
        check(max_overlap<.025&&max_floor<.025,"native separation or floor reached the independent bound");
        if(shared)check(starting==13&&w.bodies().size()==16&&parallel_impulse_ticks>0,"four-module body/pair scale not exercised");
        for(unsigned i=0;i<modules.size();++i){
            const auto& m=modules[i];const auto& o=stats[i];
            check(bool(o.first_release)==m.spec.opens&&bool(o.first_rest)==m.spec.opens&&
                  bool(o.first_wake)==(m.spec.hit&&m.spec.opens),"module did not match release/wake/settle semantic control");
        }
        if(!pass&&workers==1){
            std::cout<<tag<<' '<<(shared?"all":modules.front().spec.name)<<" inspections="<<inspection<<" wrapper_inspections="<<wrapper
                     <<" queries="<<queries<<" peak_contacts="<<max_pairs<<" two_impulse_ticks="<<parallel_impulse_ticks
                     <<" max_sat="<<std::setprecision(12)<<max_overlap<<" floor="<<max_floor<<" end_hash="<<w.stateHash()<<'\n';
            for(unsigned i=0;i<modules.size();++i)
                std::cout<<"  "<<modules[i].spec.name<<" release="<<stats[i].first_release<<" wake="<<stats[i].first_wake
                         <<" settled="<<stats[i].first_rest<<'\n';
        }
    }
    return tape;
}
void compare(const Tape& shared,const std::vector<Tape>& refs){
    for(unsigned i=0;i<refs.size();++i)check(shared.initial[i]==refs[i].initial.front(),"shared warm-up changed isolated body bits");
    for(unsigned i=0;i<shared.frames.size();++i){
        const auto& frame=shared.frames[i];
        Work sum;
        std::uint64_t max_contacts=0;
        for(unsigned j=0;j<refs.size();++j){
            const auto& ref=refs[j].frames[i];
            check(frame.modules[j]==ref.modules.front(),"role bits, graph or action differ at tick "+
                  std::to_string(warm+i+1)+" in "+specs[j].name);
            const auto& a=ref.work;
            sum.queries+=a.queries;sum.sdf_pairs+=a.sdf_pairs;sum.plane_pairs+=a.plane_pairs;sum.rows+=a.rows;
            sum.peak_contacts+=a.peak_contacts;max_contacts=std::max(max_contacts,a.peak_contacts);
            sum.impulses+=a.impulses;sum.wakes+=a.wakes;sum.active+=a.active;sum.sleeping+=a.sleeping;
        }
        const auto& b=frame.work;
        check(b.impulses==sum.impulses&&b.wakes==sum.wakes&&b.queries==sum.queries&&b.sdf_pairs==sum.sdf_pairs&&
              b.plane_pairs==sum.plane_pairs&&b.rows==sum.rows&&b.active==sum.active&&b.sleeping==sum.sleeping&&
              b.peak_contacts>=max_contacts&&b.peak_contacts<=sum.peak_contacts,"shared work/response is not the isolated sum");
    }
}
void sameBoundaryLimit(std::ostream* out){
    WorldConfig cfg;cfg.gravity={0,-1,0};
    World w(cfg);w.addStaticPlane();
    auto a=build(w,specs[0]),b=build(w,specs[3]);
    for(unsigned i=0;i<warm;++i)w.step();
    for(auto* m:{&a,&b})check(StaticSplitExperiment::cut(w,m->model.source,toy_support_a,m->model.anchors).empty(),
                              "simultaneous diagnostic author cut released a piece");
    const auto before=w.stateHash();
    check(overloaded(inspectToySupportGraph(w,a.model))&&overloaded(inspectToySupportGraph(w,b.model))&&
          w.tick()==warm&&w.stateHash()==before,"same-boundary diagnostic did not expose two independent overloads");
    const auto step=stepToySupportGraph(w,a.model);
    check(step.opened==toy_support_b&&w.tick()==warm+1&&role(w,b,root).map.occupied(toy_support_b)&&
          overloaded(inspectToySupportGraph(w,b.model)),
          "existing wrapper no longer exhausts the boundary by stepping one source");
    std::cout<<"LIMIT: two independent overloaded sources at boundary "<<warm
             <<"; the public structural step consumes that boundary after executing the first, leaving the other intact.\n";
    event(out,"diagnostic",a.spec,warm+1,"single_wrapper_consumed_shared_boundary",a.model.source,1);
    // Intentionally do not serialize the remaining same-boundary overload.
}
} // namespace

int main(int argc,char** argv){
    try{
        check(argc==1||argc==4,"usage: test_multimodule_isolation [steps.csv roles.csv events.csv]");
        std::ofstream steps,roles,events;
        if(argc==4){
            steps.open(argv[1]);roles.open(argv[2]);events.open(argv[3]);
            check(bool(steps)&&bool(roles)&&bool(events),"could not open scaled native receipts");
            steps<<"world,module,source_tick,tick,bodies,scout_inspections,wrapper_inspections,pair_calls,sdf_calls,plane_calls,"
                   "contact_rows,peak_dynamic_contacts,positive_dynamic_pairs,wakes,active,sleeping,refreshes,state_hash\n";
            roles<<std::setprecision(17)<<"world,module,tick,role,body,map_hash,cells,asleep,com_x,com_y,com_z,grid_x,grid_y,grid_z,"
                  "qw,qx,qy,qz,vx,vy,vz,sleep_timer\n";
            events<<"world,module,tick,event,body,created\n";
        }
        const auto evidence=argc==4?Evidence{&steps,&roles,&events}:Evidence{};
        std::vector<Tape> refs;
        for(const auto& s:specs)refs.push_back(run(std::span(&s,1),1,false,evidence));
        const auto shared=run(specs,1,true,evidence);
        const auto parallel=run(specs,4,true);
        check(shared.initial==parallel.initial&&shared.frames==parallel.frames,"global state/actions/work diverged between 1 and 4 workers");
        compare(shared,refs);
        sameBoundaryLimit(evidence.events);
        if(argc==4){
            steps.close();roles.close();events.close();
            check(bool(steps)&&bool(roles)&&bool(events),"failed to save exact native receipts");
        }
        std::cout<<"PASS: 300 shared ticks, four isolated native references, 1/4-worker exact world replay and independent control outcomes.\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
