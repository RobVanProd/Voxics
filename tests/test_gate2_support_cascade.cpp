// One author edit followed by two solver-owned changes on distinct fixed steps.
// Abstract game-only fixture; no solver code or implicit authored follow-ups.
#include "voxics/lab/live_split.hpp"
#include "voxics/lab/support_graph.hpp"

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
#include <vector>

using namespace voxics;
using namespace voxics::lab;
namespace {
constexpr double edge=.1;
constexpr Transform root_pose{{0,.4,0},{}};
constexpr IVec3 A{2,8,2},B{4,8,2},C{6,8,2},D{11,8,2},anchor{2,9,2},cargo_start{2,7,2};
constexpr unsigned edit_tick=24,end_tick=240,stable_tail=181;
constexpr BodyId moving_id=2;
constexpr std::uint16_t root_packed=0x401,cargo_packed=0xc01,spare_packed=0x801;
struct Scenario {const char* name;double cap_b;bool manual,chain;};
constexpr std::array cases{
    Scenario{"cascade",8,true,true},
    Scenario{"stronger",10,true,false},
    Scenario{"no-edit",8,false,false},
};
enum class Stage {Full, AfterA, AfterB, Released};
void check(bool yes,const std::string& why){if(!yes)throw std::runtime_error(why);}
bool near(double x,double y,double e=1e-12){return std::abs(x-y)<e;}
BrickMap fixture(){
    BrickMap out({16,12,8},edge,{{0},{128}});
    for(int z=2;z<=4;++z){
        for(int x=2;x<=12;++x)out.setVoxel(x,9,z,root_packed);
        for(int x=2;x<=7;++x)out.setVoxel(x,7,z,cargo_packed);
    }
    for(int z=2;z<=3;++z)for(int x=10;x<=11;++x)out.setVoxel(x,7,z,spare_packed);
    for(auto p:{A,B,C,D})out.setVoxel(p,1);
    return out;
}
std::optional<double> load(const ToySupportGraph& graph,IVec3 p){
    const auto it=std::ranges::find_if(graph.links,[&](const auto& l){return l.voxel==p;});
    if(it==graph.links.end())return std::nullopt;
    return std::abs(it->signed_load);
}
const ToySupportNode* node(const ToySupportGraph& graph,unsigned count){
    const auto it=std::ranges::find_if(graph.nodes,[&](const auto& n){return n.cells==count;});
    return it==graph.nodes.end()?nullptr:&*it;
}
std::optional<double> potential(const ToySupportGraph& graph,unsigned count){
    const auto* n=node(graph,count);
    return n?std::optional<double>(n->potential):std::nullopt;
}
void oracle(const ToySupportGraph& g,Stage stage){
    const auto a=load(g,A),b=load(g,B),c=load(g,C),d=load(g,D);
    const auto* root=node(g,33);
    const auto* spare=node(g,4);
    const auto* cargo=node(g,18);
    const auto present=stage!=Stage::Released;
    check(g.nodes.size()==(present?3u:2u)&&root&&root->rooted&&root->potential==0&&root->applied_load==0,
          "unexpected native rooted island");
    check(spare&&!spare->rooted&&spare->applied_load==4&&spare->potential==2&&d==4,
          "independent spare load changed");
    check(g.rooted_reaction==(present?22.:4.)&&g.max_balance_residual==0,
          "aggregate support balance changed");
    if(present)check(cargo&&!cargo->rooted&&cargo->mass_units==18&&cargo->applied_load==18,
                      "unbalanced main token load");
    else check(!cargo,"detached token remained a graph contributor");
    switch(stage){
    case Stage::Full:
        check(g.links.size()==4&&cargo->potential==6&&a==6&&b==6&&c==6,"initial four-link oracle failed"); break;
    case Stage::AfterA:
        check(g.links.size()==3&&cargo->potential==9&&!a&&b==9&&c==9,"post-A oracle failed"); break;
    case Stage::AfterB:
        check(g.links.size()==2&&cargo->potential==18&&!a&&!b&&c==18,"C must see rebuilt post-B load"); break;
    case Stage::Released:
        check(g.links.size()==1&&!a&&!b&&!c,"detached links still active"); break;
    }
}
void occupiedMatches(const Body& root,const BrickMap& original,Stage stage){
    const auto removed=[&](IVec3 p){
        return (stage!=Stage::Full&&p==A)||
            ((stage==Stage::AfterB||stage==Stage::Released)&&p==B)||
            (stage==Stage::Released&&(p==C||original.voxel(p)==cargo_packed));
    };
    const auto target=std::array{59u,58u,57u,38u}.at(static_cast<unsigned>(stage));
    check(root.is_static&&root.map.solidVoxelCount()==target&&root.map.occupied(anchor)&&
          length(root.gridTransform().position-root_pose.position)<1e-12,"retained voxel shape or origin changed");
    for(auto p:original.solidVoxels())
        check(root.map.voxel(p)==(removed(p)?0:original.voxel(p)),"retained cells or spare payload changed");
}
bool finiteBody(const Body& b){
    return finite(b.position)&&finite(b.orientation)&&finite(b.linear_velocity)&&finite(b.angular_velocity)&&
           finite(b.inertia_local)&&std::isfinite(b.mass);
}
double lowCorner(const Body& b){
    const auto g=b.gridTransform();
    double low=std::numeric_limits<double>::infinity();
    for(auto p:b.map.solidVoxels())
        for(int x:{0,1})for(int y:{0,1})for(int z:{0,1})
            low=std::min(low,g.apply({edge*(p.x+x),edge*(p.y+y),edge*(p.z+z)}).y);
    return low;
}
std::string socket(std::optional<IVec3> p){
    if(!p)return "none";
    if(*p==B)return "B";
    if(*p==C)return "C";
    return "unexpected";
}
void optional(std::ostream& s,std::optional<double> value){if(value)s<<*value;}
void geometry(std::ostream* out,const char* name,const char* phase,const World& w,BodyId id){
    if(!out)return;
    const auto& b=w.body(id);
    const auto g=b.gridTransform();
    for(auto p:b.map.solidVoxels())
        *out<<name<<','<<w.tick()<<','<<phase<<','<<id<<','<<p.x<<','<<p.y<<','<<p.z<<','
            <<b.map.voxelSize()<<','<<b.map.voxel(p)<<','<<g.position.x<<','<<g.position.y<<','<<g.position.z<<','
            <<g.rotation.w<<','<<g.rotation.x<<','<<g.rotation.y<<','<<g.rotation.z<<'\n';
}
void pose(std::ostream* out,const char* name,const World& w,const Body& b){
    if(!out)return;
    const auto p=b.gridTransform();
    *out<<name<<','<<w.tick()<<','<<w.stateHash()<<','<<b.id<<','<<b.map.solidVoxelCount()<<','<<b.sleeping<<','
        <<b.position.x<<','<<b.position.y<<','<<b.position.z<<','<<p.position.x<<','<<p.position.y<<','<<p.position.z<<','
        <<p.rotation.w<<','<<p.rotation.x<<','<<p.rotation.y<<','<<p.rotation.z<<','<<b.linear_velocity.y<<'\n';
}
struct Stamp {
    std::uint64_t state{},pre_auto{};
    ToySupportGraph graph;
    bool authored{};
    std::optional<IVec3> auto_link;
    std::vector<BodyId> ids;
    bool operator==(const Stamp&) const=default;
};
std::vector<Stamp> trial(Scenario scenario,unsigned workers,std::ostream* loads,std::ostream* poses,std::ostream* masks){
    WorldConfig cfg;cfg.gravity={0,-1,0};cfg.narrowphase_threads=workers;
    World w(cfg);
    w.addStaticPlane();
    const auto original=fixture();
    const auto source=w.addBody(original,root_pose,true);
    // Metadata author order is deliberately not the spatial/topological order.
    const ToySupportModel m{source,{anchor},{{D,2,5},{C,1,12},{A,1,7},{B,1,scenario.cap_b}}};
    w.captureBaseline();
    const auto baseline=w.stateHash();
    oracle(inspectToySupportGraph(w,m),Stage::Full);
    geometry(masks,scenario.name,"initial",w,source);
    std::vector<Stamp> history;
    for(unsigned repeat=0;repeat<2;++repeat){
        if(repeat){
            w.resetBaseline();
            check(w.tick()==0&&w.stateHash()==baseline&&w.bodies().size()==2,"rollback lost original links or body set");
        }
        Stage stage=Stage::Full;
        std::uint64_t moving_mask=0;
        unsigned first_sleep=0;
        double worst_floor=0;
        std::pair<Vec3,Quat> settled;
        for(unsigned t=1;t<=end_tick;++t){
            const bool manual=scenario.manual&&w.tick()==edit_tick;
            if(manual){
                const auto incoming=w.stateHash();
                const auto ids=StaticSplitExperiment::cut(w,source,A,m.anchors);
                check(ids.empty()&&w.tick()==edit_tick&&w.stateHash()!=incoming,"one native authored cut did not stay on its boundary");
                stage=Stage::AfterA;
                occupiedMatches(w.body(source),original,stage);
                if(!repeat)geometry(masks,scenario.name,"authored-A",w,source);
            }
            const auto before=w.stateHash();
            const auto result=stepToySupportGraph(w,m); // the only action permitted to remove B or C
            check(result.source_tick==t-1&&w.tick()==t&&std::isfinite(result.physics.max_penetration),"invalid native step");
            oracle(result.graph,stage);
            if(scenario.chain&&t==edit_tick+1){
                check(result.opened==B&&result.released.empty()&&w.bodies().size()==2&&w.body(source).map.occupied(C),
                      "step one must open B only, keep C occupied and release no chunk");
                stage=Stage::AfterB;
                if(!repeat)geometry(masks,scenario.name,"auto-B",w,source);
            }else if(scenario.chain&&t==edit_tick+2){
                check(result.opened==C&&result.released==std::vector<BodyId>{moving_id}&&w.bodies().size()==3,
                      "step two must open C and release the main token");
                stage=Stage::Released;
                const auto& moving=w.body(moving_id);
                check(!moving.is_static&&!moving.sleeping&&moving.map.dimensions()==IVec3{6,1,3}&&
                      moving.map.solidVoxelCount()==18,"wrong native freed token");
                moving_mask=moving.map.stateHash();
                for(auto p:moving.map.solidVoxels())
                    check(moving.map.voxel(p)==cargo_packed&&!w.body(source).map.occupied(p+cargo_start),
                          "released token lost packed cells or overlapped retained mask");
                check(near(w.body(source).mass+moving.mass,original.massProperties().mass-3*128*edge*edge*edge),
                      "mass lost beyond the three consumed sockets");
                if(!repeat){
                    geometry(masks,scenario.name,"auto-C",w,source);
                    geometry(masks,scenario.name,"released",w,moving_id);
                }
            }else check(!result.opened&&result.released.empty(),"unexpected second, early or unrelated opening");
            const auto& kept=w.body(source);
            occupiedMatches(kept,original,stage);
            check(finiteBody(kept),"nonfinite retained body");
            if(stage==Stage::Released){
                const auto& moving=w.body(moving_id);
                check(finiteBody(moving)&&moving.map.stateHash()==moving_mask,"moving map or pose changed unexpectedly");
                if(t<=edit_tick+7){
                    const auto elapsed=t-(edit_tick+1);
                    const double h=cfg.fixed_dt/cfg.substeps,n=elapsed*cfg.substeps;
                    check(near(moving.position.y,1.15-h*h*n*(n+1)/2)&&
                          near(moving.linear_velocity.y,-double(elapsed)*cfg.fixed_dt)&&
                          near(moving.position.x,.5)&&near(moving.position.z,.35),
                          "native released piece did not follow the independent six-step gravity oracle");
                }
                worst_floor=std::max(worst_floor,-lowCorner(moving));
                if(moving.sleeping&&!first_sleep)first_sleep=t;
                if(t==stable_tail)settled={moving.position,moving.orientation};
                if(t>=stable_tail)check(moving.sleeping&&std::pair{moving.position,moving.orientation}==settled,
                                        "detached body did not preserve a sleeping pose through the final 60 ticks");
                if(!repeat)pose(poses,scenario.name,w,moving);
            }else check(w.bodies().size()==2,"unsupported spontaneous dynamic body");
            Stamp stamp{w.stateHash(),before,result.graph,manual,result.opened,result.released};
            if(repeat)check(history.at(t-1)==stamp,"rollback diverged from the native step tape");
            else history.push_back(stamp);
            if(!repeat){
                pose(poses,scenario.name,w,kept);
                if(loads){
                    auto& row=*loads;
                    row<<scenario.name<<','<<result.source_tick<<','<<t<<','<<manual<<','<<socket(result.opened)
                       <<','<<result.released.size()<<',';
                    for(auto p:{A,B,C,D}){optional(row,load(result.graph,p));row<<',';}
                    row<<result.graph.rooted_reaction<<','<<result.graph.max_balance_residual<<',';
                    optional(row,potential(result.graph,18));row<<',';optional(row,potential(result.graph,4));
                    row<<','<<kept.map.solidVoxelCount()<<','<<before<<','<<stamp.state<<'\n';
                }
            }
        }
        if(scenario.chain)check(first_sleep>0&&first_sleep<=stable_tail&&worst_floor<.025&&
                               std::abs(lowCorner(w.body(moving_id)))<.025,"native settling floor bounds failed");
        if(!repeat&&workers==1)
            std::cout<<"case="<<scenario.name<<" initial=6+6+6 after_A="<<(scenario.manual?"9+9":"uncut")
                     <<" after_B="<<(scenario.chain?"18":"held")<<" first_sleep="<<first_sleep
                     <<" final_static_cells="<<w.body(source).map.solidVoxelCount()<<std::setprecision(12)
                     <<" max_floor="<<worst_floor<<" end_hash="<<w.stateHash()<<'\n';
    }
    return history;
}
} // namespace

int main(int argc,char** argv){
    try{
        check(argc==1||argc==4,"usage: test_gate2_support_cascade [loads.csv poses.csv masks.csv]");
        std::ofstream loads,poses,masks;
        if(argc==4){
            loads.open(argv[1]);poses.open(argv[2]);masks.open(argv[3]);
            check(bool(loads)&&bool(poses)&&bool(masks),"could not open native output receipts");
            loads<<std::setprecision(17)<<"case,source_tick,tick,authored_A,automatic,released,A,B,C,D,"
                "reaction,residual,cargo_u,spare_u,source_cells,pre_auto_hash,state_hash\n";
            poses<<std::setprecision(17)<<"case,tick,state_hash,body,cells,sleeping,com_x,com_y,com_z,"
                "grid_x,grid_y,grid_z,qw,qx,qy,qz,vy\n";
            masks<<std::setprecision(17)<<"case,tick,phase,body,x,y,z,edge,packed,grid_x,grid_y,grid_z,qw,qx,qy,qz\n";
        }
        std::vector<Stamp> prefix;
        for(auto c:cases){
            const auto serial=trial(c,1,argc==4?&loads:nullptr,argc==4?&poses:nullptr,argc==4?&masks:nullptr);
            check(serial==trial(c,4,nullptr,nullptr,nullptr),"1/4 worker graph, decisions or native state differ");
            if(prefix.empty())prefix=serial;
            else for(unsigned i=0;i<edit_tick;++i)
                check(prefix[i].state==serial[i].state,"matched controls diverged before the authored edit");
        }
        if(argc==4){
            loads.close();poses.close();masks.close();
            check(bool(loads)&&bool(poses)&&bool(masks),"writing native output receipts failed");
        }
        std::cout<<"PASS: A authored; B and C independently overloaded at distinct world boundaries, "
                    "unrelated prop retained, stronger/no-edit hold, native fall/settle, exact rollback and 1/4 workers.\n";
    }catch(const std::exception& error){
        std::cerr<<"FAIL: "<<error.what()<<'\n';return 1;
    }
}
