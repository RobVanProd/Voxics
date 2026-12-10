// Integrates the existing toy controller, native edit/split and stock debris.
// All inputs are abstract piece fixtures; this is not a new simulation rule.
#include "voxics/lab/live_split.hpp"
#include "voxics/lab/toy_support_fixture.hpp"
#include "overlap_oracle.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace voxics;
using namespace voxics::lab;
namespace {
constexpr unsigned warm=60,edit=72,release=73,tail=301,end_tick=360;
constexpr BodyId source=1,receiver=2,witness=3,falling=4;
constexpr double edge=toy_support_edge;
struct Scenario {const char* name;bool aligned,opens;};
constexpr std::array cases{Scenario{"aligned",true,true},Scenario{"offset-miss",false,true},Scenario{"stronger",true,false}};
using Pose=std::pair<Vec3,Quat>;

void check(bool result,const std::string& why){if(!result)throw std::runtime_error(why);}
bool near(double a,double b,double eps=1e-12){return std::abs(a-b)<eps;}
Pose pose(const Body& b){return {b.position,b.orientation};}
BrickMap piece(IVec3 d,std::uint16_t packed){
    BrickMap map(d,edge,{{0},{128}});
    for(int z=0;z<d.z;++z)for(int y=0;y<d.y;++y)for(int x=0;x<d.x;++x)map.setVoxel(x,y,z,packed);
    return map;
}
std::pair<double,double> yCorners(const Body& b){
    const auto grid=b.gridTransform();
    const auto d=b.map.dimensions();
    double low=std::numeric_limits<double>::infinity(),high=-low;
    for(int x:{0,d.x})for(int y:{0,d.y})for(int z:{0,d.z}){
        const auto vy=grid.apply({edge*x,edge*y,edge*z}).y;
        low=std::min(low,vy);high=std::max(high,vy);
    }
    return {low,high};
}
double bearing(const ToySupportGraph& g,IVec3 p){
    const auto row=std::ranges::find_if(g.links,[&](const auto& i){return i.voxel==p;});
    return row==g.links.end()?0:std::abs(row->signed_load);
}
void oracle(const ToySupportGraph& g,unsigned t,bool opens){
    const auto a=bearing(g,toy_support_a),b=bearing(g,toy_support_b);
    check(g.max_balance_residual==0,"toy loads did not preserve equilibrium");
    if(t<=edit)check(a==4&&b==8&&g.links.size()==2&&g.rooted_reaction==12,"live presplit 4+8 oracle failed");
    else if(t==release||!opens)check(a==0&&b==12&&g.links.size()==1&&g.rooted_reaction==12,"native post-author B=12 oracle failed");
    else check(a==0&&b==0&&g.links.empty()&&g.rooted_reaction==0,"detached body remained in support graph");
}
bool finiteBody(const Body& b){
    return finite(b.gridTransform().position)&&finite(b.position)&&finite(b.orientation)&&
           finite(b.linear_velocity)&&finite(b.angular_velocity)&&finite(b.inertia_local)&&std::isfinite(b.mass);
}
void geo(std::ostream* out,Scenario c,const char* phase,const World& w,BodyId id){
    if(!out)return;
    const auto& b=w.body(id);const auto g=b.gridTransform();
    for(auto p:b.map.solidVoxels())
        *out<<c.name<<','<<w.tick()<<','<<phase<<','<<id<<','<<p.x<<','<<p.y<<','<<p.z<<','<<edge<<','
            <<b.map.voxel(p)<<','<<g.position.x<<','<<g.position.y<<','<<g.position.z<<','
            <<g.rotation.w<<','<<g.rotation.x<<','<<g.rotation.y<<','<<g.rotation.z<<'\n';
}
void poses(std::ostream* out,Scenario c,const World& w){
    if(!out)return;
    const auto state=w.stateHash();
    for(const auto& b:w.bodies())if(b.kind==BodyKind::Voxel){
        const auto g=b.gridTransform();
        *out<<c.name<<','<<w.tick()<<','<<state<<','<<b.id<<','<<b.map.solidVoxelCount()<<','<<b.sleeping<<','
            <<b.position.x<<','<<b.position.y<<','<<b.position.z<<','<<g.position.x<<','<<g.position.y<<','<<g.position.z<<','
            <<g.rotation.w<<','<<g.rotation.x<<','<<g.rotation.y<<','<<g.rotation.z<<','
            <<b.linear_velocity.x<<','<<b.linear_velocity.y<<','<<b.linear_velocity.z<<'\n';
    }
}
void event(std::ostream* out,Scenario c,const World& w,unsigned source_tick,const char* label,BodyId id,unsigned count){
    if(out)*out<<c.name<<','<<w.tick()<<','<<source_tick<<','<<label<<','<<id<<','<<count<<','<<w.stateHash()<<'\n';
}
struct GraphStep {
    ToySupportGraph values;
    bool authored{};
    std::optional<IVec3> automatic;
    std::vector<BodyId> released;
    bool operator==(const GraphStep&) const=default;
};
struct Stamp {
    GraphStep graph;
    std::uint64_t state{},before_auto{},pairs{},impulses{},wake_events{};
    bool operator==(const Stamp&) const=default;
};
struct Evidence {std::ostream *step{},*pose{},*geometry{},*events{};};
struct Stats {
    unsigned first_contact{},first_impulse{},first_wake{},first_cargo_sleep{},first_both_sleep{};
    unsigned contact_ticks{},impulse_ticks{};
    double worst_sat{},worst_floor{},receiver_max_speed{},final_interface{};
};
std::vector<Stamp> trial(Scenario c,unsigned workers,Evidence output={}){
    WorldConfig cfg;
    cfg.gravity={0,-1,0};cfg.narrowphase_threads=workers;
    World w(cfg);
    w.addStaticPlane();
    check(w.addBody(makeToySupportCells(),toy_support_pose,true)==source,"native root ID changed");
    check(w.addBody(piece({6,3,5},0x801),{{c.aligned?.1:1.2,0,.1},{}})==receiver,"native receiver ID changed");
    check(w.addBody(piece({3,2,3},0xc01),{{-.9,0,.15},{}})==witness,"native witness ID changed");
    for(unsigned t=0;t<warm;++t)w.step();
    check(w.tick()==warm&&w.body(receiver).sleeping&&w.body(witness).sleeping,"props did not become naturally sleeping");
    const auto model=toySupportModel(source,c.opens?9:13);
    w.captureBaseline();
    const auto baseline=w.stateHash(),root_map=w.body(source).map.stateHash();
    const auto receiver_map=w.body(receiver).map.stateHash(),witness_map=w.body(witness).map.stateHash();
    const auto receiver_initial=pose(w.body(receiver)),witness_initial=pose(w.body(witness));
    oracle(inspectToySupportGraph(w,model),warm,c.opens);
    for(auto id:{source,receiver,witness})geo(output.geometry,c,"baseline",w,id);
    poses(output.pose,c,w);
    event(output.events,c,w,warm,"receiver_already_sleeping",receiver,1);
    event(output.events,c,w,warm,"witness_already_sleeping",witness,1);
    std::vector<Stamp> stamps;
    for(unsigned pass=0;pass<2;++pass){
        const Evidence e=pass?Evidence{}:output;
        if(pass){
            w.resetBaseline();
            check(w.tick()==warm&&w.stateHash()==baseline&&w.bodies().size()==4&&
                  w.body(source).map.stateHash()==root_map&&w.body(receiver).sleeping&&w.body(witness).sleeping,
                  "rollback failed before the only authored edit");
        }
        std::uint64_t retained=root_map,cargo_mask=0;
        Stats obs;
        Pose final_receiver,final_cargo;
        for(unsigned t=warm+1;t<=end_tick;++t){
            const auto source_tick=static_cast<unsigned>(w.tick());
            const bool manual=source_tick==edit;
            if(manual){
                const auto before=w.stateHash();
                const auto edited=StaticSplitExperiment::cut(w,source,toy_support_a,model.anchors);
                check(edited.empty()&&w.bodies().size()==4&&w.tick()==edit&&before!=w.stateHash()&&
                      w.body(source).map.solidVoxelCount()==21&&w.body(source).map.occupied(toy_support_b),
                      "authored edit should remove A only; it is not a release");
                check(w.body(receiver).sleeping&&w.body(witness).sleeping,"authored edit woke a loose prop without contact");
                retained=w.body(source).map.stateHash();
                geo(e.geometry,c,"authored-A",w,source);
                event(e.events,c,w,edit,"authored_A",source,0);
            }
            const auto before=w.stateHash();
            const auto s=stepToySupportGraph(w,model);
            check(w.tick()==t&&s.source_tick==source_tick,"changed native boundary");
            oracle(s.graph,t,c.opens);
            if(c.opens&&t==release){
                check(s.opened==toy_support_b&&s.released==std::vector<BodyId>{falling}&&w.bodies().size()==5,
                      "only solver-owned B can release the token");
                retained=w.body(source).map.stateHash();
                const auto& child=w.body(falling);
                check(w.body(source).map.solidVoxelCount()==8&&child.map.dimensions()==IVec3{4,1,3}&&
                      child.map.solidVoxelCount()==12&&!child.sleeping&&w.body(receiver).sleeping,
                      "incorrect native released or retained fragment");
                for(auto p:child.map.solidVoxels())
                    check(child.map.voxel(p)==0xc01&&!w.body(source).map.occupied(p+IVec3{2,5,2}),
                          "native split lost or duplicated packed cargo");
                cargo_mask=child.map.stateHash();
                geo(e.geometry,c,"auto-retained",w,source);
                geo(e.geometry,c,"auto-release",w,falling);
                event(e.events,c,w,source_tick,"automatic_B_release",falling,1);
            }else check(!s.opened&&s.released.empty(),"unexpected solver-owned edit");
            const auto& down=w.body(receiver);
            const auto& spared=w.body(witness);
            const auto& root=w.body(source);
            const auto& m=s.physics;
            check(finiteBody(root)&&finiteBody(down)&&finiteBody(spared)&&std::isfinite(m.max_penetration),
                  "nonfinite native outcome");
            check(root.map.stateHash()==retained&&root.map.occupied(toy_support_anchor)&&
                  length(root.gridTransform().position-toy_support_pose.position)<1e-12,
                  "rooted remainder changed after the permitted topology change");
            check(down.map.stateHash()==receiver_map&&spared.map.stateHash()==witness_map&&
                  spared.sleeping&&pose(spared)==witness_initial&&spared.linear_velocity==Vec3{}&&spared.angular_velocity==Vec3{},
                  "native receiver or witness occupancy changed, or unrelated witness moved/woke");
            check(m.dynamic_contact_pairs<=1&&m.dynamic_impulse_pairs<=1,"unrelated or unexpected second dynamic pair");
            if(!c.aligned||!c.opens||t<release)
                check(!m.dynamic_contact_pairs&&!m.dynamic_impulse_pairs&&down.sleeping&&pose(down)==receiver_initial,
                      "control or held scene disturbed the pre-settled receiver");
            double sat=0;
            if(c.opens&&t>=release){
                const auto& child=w.body(falling);
                check(finiteBody(child)&&child.map.stateHash()==cargo_mask,"moving voxel payload changed or became nonfinite");
                if(t<release+6){
                    const unsigned n=(t-release+1)*cfg.substeps;
                    const auto h=cfg.fixed_dt/cfg.substeps;
                    check(near(child.position.y,.95-h*h*n*(n+1)/2)&&
                          near(child.linear_velocity.y,-double(t-release+1)*cfg.fixed_dt)&&
                          down.sleeping&&!m.dynamic_contact_pairs&&!m.dynamic_impulse_pairs,
                          "first six released steps did not match native gravity-only path");
                }
                if(m.dynamic_contact_pairs){
                    ++obs.contact_ticks;
                    if(!obs.first_contact){obs.first_contact=t;event(e.events,c,w,source_tick,"first_dynamic_contact",falling,1);}
                }
                if(m.dynamic_impulse_pairs){
                    ++obs.impulse_ticks;
                    if(!obs.first_impulse){obs.first_impulse=t;event(e.events,c,w,source_tick,"first_positive_impulse",falling,1);}
                }
                if(!down.sleeping&&!obs.first_wake){
                    obs.first_wake=t;
                    check(m.dynamic_contact_pairs==1&&m.contact_wake_events>0,"receiver wake did not come from native contact");
                    event(e.events,c,w,source_tick,"receiver_contact_wake",receiver,1);
                }
                if(child.sleeping&&!obs.first_cargo_sleep){
                    obs.first_cargo_sleep=t;event(e.events,c,w,source_tick,"falling_piece_sleep",falling,1);
                }
                if(child.sleeping&&down.sleeping&&!obs.first_both_sleep){
                    obs.first_both_sleep=t;event(e.events,c,w,source_tick,"both_sleep",falling,2);
                }
                obs.receiver_max_speed=std::max(obs.receiver_max_speed,length(down.linear_velocity));
                const auto [cargo_min,cargo_max]=yCorners(child);
                const auto [receiver_min,receiver_max]=yCorners(down);
                (void)cargo_max;
                sat=validateDynamicOverlap(w).max_overlap;
                obs.worst_sat=std::max(obs.worst_sat,sat);
                obs.worst_floor=std::max({obs.worst_floor,-cargo_min,-receiver_min});
                if(t==tail){final_receiver=pose(down);final_cargo=pose(child);}
                if(t>=tail)check(child.sleeping&&down.sleeping&&pose(down)==final_receiver&&pose(child)==final_cargo,
                                 "native debris and receiver do not preserve the last 60 sleeping poses");
                if(t==end_tick)obs.final_interface=cargo_min-(c.aligned?receiver_max:0);
            }else check(w.bodies().size()==4,"non-releasing control gained a body");
            const auto digest=w.stateHash();
            const Stamp entry{{s.graph,manual,s.opened,s.released},digest,before,m.dynamic_contact_pairs,m.dynamic_impulse_pairs,m.contact_wake_events};
            if(pass)check(stamps.at(t-warm-1)==entry,"native reset/replay changed a stamp at tick "+std::to_string(t));
            else stamps.push_back(entry);
            if(e.step)*e.step<<c.name<<','<<source_tick<<','<<t<<','<<manual<<','<<(s.opened?"B":"none")<<','
                <<s.released.size()<<','<<bearing(s.graph,toy_support_a)<<','<<bearing(s.graph,toy_support_b)<<','
                <<root.map.solidVoxelCount()<<','<<m.dynamic_contact_pairs<<','<<m.dynamic_impulse_pairs<<','
                <<m.contact_wake_events<<','<<sat<<','<<before<<','<<digest<<'\n';
            poses(e.pose,c,w);
        }
        if(!pass&&workers==1)
            std::cout<<std::setprecision(12)<<"scene="<<c.name<<" contact="<<obs.first_contact<<" impulse="<<obs.first_impulse
                     <<" wake="<<obs.first_wake<<" first_cargo_sleep="<<obs.first_cargo_sleep<<" both_sleep="<<obs.first_both_sleep
                     <<" contact_ticks="<<obs.contact_ticks<<" impulse_ticks="<<obs.impulse_ticks
                     <<" receiver_speed="<<obs.receiver_max_speed<<" peak_sat="<<obs.worst_sat<<" peak_floor="<<obs.worst_floor
                     <<" interface="<<obs.final_interface<<" end_hash="<<w.stateHash()<<'\n'<<std::flush;
        if(c.opens){
            check(obs.first_both_sleep&&std::abs(obs.final_interface)<.02&&obs.worst_sat<.025&&obs.worst_floor<.025,
                  "independent settled interface/voxel overlap bounds not met");
            if(c.aligned)check(obs.first_contact>release+5&&obs.first_impulse>=obs.first_contact&&obs.first_wake>=obs.first_contact&&
                               obs.first_wake<=obs.first_impulse&&obs.receiver_max_speed>1e-5,
                               "aligned piece did not transfer native impulse to a pre-settled receiver");
            else check(obs.contact_ticks==0&&obs.impulse_ticks==0&&obs.first_wake==0&&obs.worst_sat==0,
                       "geometry offset failed the dynamic-contact negative control");
        }
    }
    return stamps;
}
} // namespace

int main(int argc,char** argv){
    try{
        check(argc==1||argc==5,"usage: test_structural_debris [steps.csv poses.csv masks.csv events.csv]");
        std::ofstream steps,positions,masks,events;
        if(argc==5){
            steps.open(argv[1]);positions.open(argv[2]);masks.open(argv[3]);events.open(argv[4]);
            check(bool(steps)&&bool(positions)&&bool(masks)&&bool(events),"cannot open evidence outputs");
            steps<<std::setprecision(17)<<"case,source_tick,tick,authored_A,automatic,released,A,B,root_cells,"
                "dynamic_contact_pairs,positive_impulse_pairs,contact_wake_events,sat,before_auto_hash,state_hash\n";
            positions<<std::setprecision(17)<<"case,tick,state_hash,body,cells,sleeping,com_x,com_y,com_z,"
                "grid_x,grid_y,grid_z,qw,qx,qy,qz,vx,vy,vz\n";
            masks<<std::setprecision(17)<<"case,tick,phase,body,x,y,z,edge,packed,grid_x,grid_y,grid_z,qw,qx,qy,qz\n";
            events<<"case,tick,source_tick,event,body,count,state_hash\n";
        }
        std::vector<Stamp> aligned;
        for(auto c:cases){
            const auto tape=trial(c,1,argc==5?Evidence{&steps,&positions,&masks,&events}:Evidence{});
            check(tape==trial(c,4),"native actions, contacts, impulses or state hashes changed across worker counts");
            if(c.aligned&&c.opens)aligned=tape;
            if(!c.aligned)for(std::size_t i=0;i<tape.size();++i)
                check(tape[i].graph==aligned[i].graph,"offset miss modified the structural rather than contact experiment");
        }
        if(argc==5){
            steps.close();positions.close();masks.close();events.close();
            check(bool(steps)&&bool(positions)&&bool(masks)&&bool(events),"could not close evidence outputs");
        }
        std::cout<<"PASS: authored edit and automatic release are separate; native impulse wakes a previously settled piece; "
                    "offset and stronger controls, untouched witness, settled tails and all native replay match.\n";
    }catch(const std::exception& e){
        std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;
    }
}
