// Frozen, abstract graph/load-sharing acceptance; ordinary physics is untouched.
#include "voxics/lab/live_split.hpp"
#include "voxics/lab/support_graph.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace voxics;
using namespace voxics::lab;

namespace {
constexpr double edge=.1;
constexpr Transform authored{{0,.4,0},{}};
constexpr IVec3 anchor{2,7,2},a{2,6,2},b{5,6,2};
constexpr unsigned edit_tick=20,end_tick=220,tail=161;
struct Case {const char* name;double cap_b;bool remove_a,open_b;};
constexpr std::array cases{
    Case{"weak-redistributed",9,true,true},
    Case{"strong-redistributed",13,true,false},
    Case{"no-edit",9,false,false},
};

void check(bool yes,const std::string& why){if(!yes)throw std::runtime_error(why);}
bool near(double x,double y,double eps=1e-12){return std::abs(x-y)<eps;}
Vec3 metres(IVec3 q){return {edge*q.x,edge*q.y,edge*q.z};}

BrickMap fixture(bool bypass=false,bool branch=false){
    BrickMap map({10,10,8},edge,{{0},{128}});
    for(int x=2;x<=5;++x){
        for(int z=2;z<=3;++z)map.setVoxel(x,7,z,0x401);
        for(int z=2;z<=4;++z)map.setVoxel(x,5,z,0xc01);
    }
    map.setVoxel(a,0x801);map.setVoxel(b,0x801);
    if(bypass)map.setVoxel(3,6,3,1); // unmarked reroute; neither marked socket gains a side neighbor
    if(branch)map.setVoxel(3,6,2,1); // a marked socket has an extra face neighbor
    return map;
}
double lowest(const Body& part){
    const auto g=part.gridTransform();
    double y=std::numeric_limits<double>::infinity();
    for(auto p:part.map.solidVoxels())
        for(int x:{0,1})for(int k:{0,1})for(int z:{0,1})
            y=std::min(y,g.apply(metres(p+IVec3{x,k,z})).y);
    return y;
}
void finiteBody(const Body& body){
    check(finite(body.position)&&finite(body.orientation)&&finite(body.linear_velocity)&&finite(body.angular_velocity)&&
          finite(body.inertia_local)&&std::isfinite(body.mass),"nonfinite native body state");
}
double edgeLoad(const ToySupportGraph& graph,IVec3 voxel){
    const auto row=std::ranges::find_if(graph.links,[&](const auto& link){return link.voxel==voxel;});
    return row==graph.links.end()?0:std::abs(row->signed_load);
}
void expectParallel(const ToySupportGraph& graph,bool a_removed){
    const auto load=std::ranges::find_if(graph.nodes,[](const auto& n){return !n.rooted;});
    const auto root=std::ranges::find_if(graph.nodes,[](const auto& n){return n.rooted;});
    check(graph.nodes.size()==2&&load!=graph.nodes.end()&&root!=graph.nodes.end(),"expected rooted and suspended nodes");
    check(root->cells==8&&root->potential==0&&root->applied_load==0&&
          load->cells==12&&load->mass_units==12&&load->applied_load==12,
          "independent mass or native island oracle failed");
    check(graph.rooted_reaction==12&&graph.max_balance_residual==0&&
          graph.links.size()==(a_removed?1u:2u)&&load->potential==(a_removed?6.:4.)&&
          edgeLoad(graph,a)==(a_removed?0.:4.)&&edgeLoad(graph,b)==(a_removed?12.:8.),
          "analytic parallel flow oracle failed");
}

void geometry(std::ostream* out,const char* name,const char* kind,const World& w,BodyId id){
    if(!out)return;
    const auto& d=w.body(id);const auto g=d.gridTransform();const auto q=g.rotation;
    for(auto p:d.map.solidVoxels())
        *out<<name<<','<<w.tick()<<','<<kind<<','<<id<<','<<p.x<<','<<p.y<<','<<p.z<<','<<d.map.voxelSize()<<','
            <<d.map.voxel(p)<<','<<g.position.x<<','<<g.position.y<<','<<g.position.z<<','
            <<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<'\n';
}

struct Stamp {
    std::uint64_t digest{};
    ToySupportGraph graph;
    bool manual_changed{};
    std::optional<IVec3> opened;
    std::vector<BodyId> released;
    bool operator==(const Stamp&) const=default;
};

std::vector<Stamp> trial(Case c,unsigned workers,std::ostream* pose_csv,std::ostream* geo){
    WorldConfig cfg;cfg.gravity={0,-1,0};cfg.narrowphase_threads=workers;
    World w(cfg);w.addStaticPlane();
    const auto source=w.addBody(fixture(),authored,true);
    // Supply reversed author order; the graph's canonical assembly still sees A then B.
    const ToySupportModel m{source,{anchor},{{b,2,c.cap_b},{a,1,5}}};
    w.captureBaseline();
    const auto baseline=w.stateHash(),initial_mask=w.body(source).map.stateHash();
    const auto mass=w.body(source).mass;
    expectParallel(inspectToySupportGraph(w,m),false);
    check(w.stateHash()==baseline&&w.tick()==0,"read-only graph analysis changed World");
    geometry(geo,c.name,"source-initial",w,source);

    std::vector<Stamp> history;
    for(unsigned pass=0;pass<2;++pass){
        if(pass){w.resetBaseline();check(w.stateHash()==baseline&&w.tick()==0&&w.bodies().size()==2,
                                         "snapshot did not restore both original paths");}
        BodyId moving=source;
        std::uint64_t old_mask=initial_mask,child_mask=0;
        unsigned slept=0;
        double peak_floor=0;
        std::pair<Vec3,Quat> settled;
        for(unsigned t=1;t<=end_tick;++t){
            const bool manual=c.remove_a&&w.tick()==edit_tick;
            if(manual) {
                const auto before=inspectToySupportGraph(w,m);
                expectParallel(before,false);
                const auto children=StaticSplitExperiment::cut(w,source,a,m.anchors);
                check(children.empty()&&w.tick()==edit_tick&&w.bodies().size()==2&&
                      !w.body(source).map.occupied(a)&&w.body(source).map.occupied(b)&&
                      w.body(source).map.solidVoxelCount()==21,"authored A edit did more than remove one live path");
                old_mask=w.body(source).map.stateHash();
                if(!pass)geometry(geo,c.name,"after-authored-A",w,source);
            }
            const auto s=stepToySupportGraph(w,m);
            check(s.source_tick==t-1&&w.tick()==t&&std::isfinite(s.physics.max_penetration),"invalid native step");
            auto const& old=w.body(source);
            finiteBody(old);
            if(t<=edit_tick||!c.remove_a)
                expectParallel(s.graph,false);
            else if(!c.open_b||t==edit_tick+1)
                expectParallel(s.graph,true);
            else
                check(s.graph.links.empty()&&s.graph.nodes.size()==1&&s.graph.nodes.front().rooted&&
                      s.graph.nodes.front().cells==8&&s.graph.rooted_reaction==0,
                      "open path or released cargo still participates in the rooted graph");

            if(c.open_b&&t==edit_tick+1){
                check(s.opened==b&&s.released==std::vector<BodyId>{2},
                      "after real A edit, B must auto-open at the same native boundary");
                moving=s.released.front();
                old_mask=old.map.stateHash();
                const auto& fragment=w.body(moving);
                child_mask=fragment.map.stateHash();
                check(old.map.solidVoxelCount()==8&&fragment.map.solidVoxelCount()==12&&
                      fragment.map.dimensions()==IVec3{4,1,3}&&!fragment.is_static&&!fragment.sleeping,
                      "wrong retained or detached native geometry");
                check(near(old.mass+fragment.mass+2*128*edge*edge*edge,mass),"mass lost beyond the two consumed sockets");
                for(auto p:old.map.solidVoxels())
                    check(p.x>=2&&p.x<=5&&p.y==7&&p.z>=2&&p.z<=3&&old.map.voxel(p)==0x401,
                          "unexpected packed cell in rooted pad");
                for(auto p:fragment.map.solidVoxels())
                    check(fragment.map.voxel(p)==0xc01,"cargo lost packed voxel payload");
                if(!pass){
                    geometry(geo,c.name,"retained-anchor",w,source);
                    geometry(geo,c.name,"released-mask",w,moving);
                }
            } else check(!s.opened&&s.released.empty(),"unexpected spontaneous opening or duplicate release");
            check(old.id==source&&old.is_static&&old.map.occupied(anchor)&&old.map.stateHash()==old_mask&&
                  length(old.gridTransform().position-authored.position)<1e-12,
                  "rooted position, identity, or material changed");

            const auto& d=w.body(moving);
            finiteBody(d);
            if(c.open_b&&t>edit_tick){
                check(d.map.stateHash()==child_mask&&!old.map.occupied(a)&&!old.map.occupied(b),"debris or retained links changed");
                if(t<=edit_tick+6){
                    const double h=cfg.fixed_dt/cfg.substeps,n=(t-edit_tick)*cfg.substeps;
                    check(near(d.position.y,.95-h*h*n*(n+1)/2)&&near(d.linear_velocity.y,-double(t-edit_tick)*cfg.fixed_dt)&&
                          near(d.linear_velocity.x,0)&&near(d.linear_velocity.z,0),
                          "native six-step free-fall oracle failed");
                }
                peak_floor=std::max(peak_floor,-lowest(d));
                if(d.sleeping&&!slept)slept=t;
                if(t==tail)settled={d.position,d.orientation};
                if(t>=tail)check(d.sleeping&&settled==std::pair{d.position,d.orientation},"settled native cargo tail changed");
            } else check(w.bodies().size()==2&&old.linear_velocity==Vec3{}&&old.angular_velocity==Vec3{},
                         "held cargo created a body or moved");
            Stamp stamp{w.stateHash(),s.graph,manual,s.opened,s.released};
            if(pass)check(history.at(t-1)==stamp,"rollback states/loads differ at tick "+std::to_string(t));
            else history.push_back(stamp);

            if(!pass&&pose_csv){
                const auto p=d.gridTransform();const auto q=p.rotation;
                *pose_csv<<c.name<<','<<t<<','<<s.source_tick<<','<<manual<<','<<s.opened.has_value()<<','
                         <<s.graph.links.size()<<','<<edgeLoad(s.graph,a)<<','<<edgeLoad(s.graph,b)<<','<<s.graph.rooted_reaction
                         <<','<<s.graph.max_balance_residual<<','<<old.map.solidVoxelCount()<<','<<d.id<<','<<d.map.solidVoxelCount()
                         <<','<<d.position.x<<','<<d.position.y<<','<<d.position.z<<','<<p.position.x<<','<<p.position.y<<','<<p.position.z<<','
                         <<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<','<<d.linear_velocity.y<<','<<d.sleeping<<','<<stamp.digest<<'\n';
            }
        }
        if(c.open_b)check(slept&&peak_floor<.025&&std::abs(lowest(w.body(moving)))<.025,"native cargo did not settle inside frozen bounds");
        if(!pass&&workers==1)std::cout<<std::setprecision(12)<<"case="<<c.name
             <<" initial_loads=4,8 post_boundary_B_load="<<edgeLoad(history.at(edit_tick).graph,b)
             <<" capacity_B="<<c.cap_b<<" auto_open="<<c.open_b<<" first_sleep="<<slept
             <<" root_cells="<<w.body(source).map.solidVoxelCount()<<" cargo_cells="<<(c.open_b?w.body(moving).map.solidVoxelCount():0)
             <<" max_floor_m="<<peak_floor<<'\n';
    }
    return history;
}

void series() {
    BrickMap map({5,7,5},edge,{{0},{128}});
    for(int y=1;y<=5;++y)map.setVoxel(2,y,2,1);
    WorldConfig cfg;cfg.gravity={0,-1,0};
    World w(cfg);
    const auto source=w.addBody(std::move(map),authored,true);
    const ToySupportModel model{source,{{2,5,2}},{{{2,4,2},2,8},{{2,2,2},3,8}}};
    const auto graph=inspectToySupportGraph(w,model);
    const auto lo=graph.links.at(0),hi=graph.links.at(1);
    check(graph.nodes.size()==3&&lo.voxel==IVec3{2,2,2}&&hi.voxel==IVec3{2,4,2}&&
          near(graph.nodes.at(lo.a).potential,4./3.)&&near(graph.nodes.at(hi.a).potential,1)&&graph.nodes.at(hi.b).rooted&&
          near(std::abs(lo.signed_load),1)&&near(std::abs(hi.signed_load),2)&&near(graph.rooted_reaction,2)&&
          graph.max_balance_residual<1e-12,"independent series oracle failed");
    const auto s=stepToySupportGraph(w,model);
    check(!s.opened&&s.released.empty()&&s.graph==graph&&w.tick()==1,"series support changed while below capacity");
    std::cout<<"series potentials=1,4/3 link_loads=2,1 root_reaction=2\n";
}
template<typename Change>
void rejected(bool bypass,bool branch,Vec3 g,Change change) {
    WorldConfig cfg;cfg.gravity=g;
    World w(cfg);
    const auto source=w.addBody(fixture(bypass,branch),authored,true);
    ToySupportModel model{source,{anchor},{{a,1,5},{b,2,9}}};
    change(w,model);
    const auto before=w.stateHash();
    bool declined=false;
    try{(void)stepToySupportGraph(w,model);}
    catch(const std::invalid_argument&){declined=true;}
    check(declined&&w.tick()==0&&w.stateHash()==before,"unsupported toy graph caused an edit or native step");
}
void diagnostics(){
    auto noop=[](auto&,auto&){};
    rejected(true,false,{0,-1,0},noop);
    rejected(false,true,{0,-1,0},noop);
    rejected(false,true,{0,-1,0},[](auto&,auto& m){m.sockets.push_back({{3,6,2},1,5});});
    rejected(false,false,{.2,-1,0},noop);
    rejected(false,false,{0,-1,0},[](auto&,auto& m){m.sockets[0].stiffness=0;});
    rejected(false,false,{0,-1,0},[](auto&,auto& m){m.sockets[0].capacity=-1;});
    rejected(false,false,{0,-1,0},[](auto&,auto& m){m.sockets.push_back(m.sockets[0]);});
    rejected(false,false,{0,-1,0},[](auto& w,auto& m){m.sockets[0].capacity=3;w.scheduleCut(70,m.source,b);});
    WorldConfig cfg;cfg.gravity={0,-1,0};
    World w(cfg);w.addStaticPlane();
    const auto source=w.addBody(fixture(),authored,true);
    const auto before=w.body(source).map.stateHash();
    for(unsigned i=0;i<60;++i)w.step();
    check(w.bodies().size()==2&&w.body(source).map.stateHash()==before,"stock step suddenly used toy graph metadata");
}
} // namespace

int main(int argc,char** argv){
    try{
        check(argc<=3,"usage: test_gate2_support_graph [poses.csv [geometry.csv]]");
        std::ofstream poses,geo;
        if(argc>=2){
            poses.open(argv[1]);check(bool(poses),"cannot open native pose stream");
            poses<<std::setprecision(17)<<"case,tick,source_tick,manual_A,auto_B,links,load_A,load_B,reaction,residual,"
                "source_cells,body,cells,com_x,com_y,com_z,grid_x,grid_y,grid_z,qw,qx,qy,qz,vy,sleeping,state_hash\n";
        }
        if(argc==3){
            geo.open(argv[2]);check(bool(geo),"cannot open native masks");
            geo<<std::setprecision(17)<<"case,tick,kind,body,cell_x,cell_y,cell_z,edge,packed,grid_x,grid_y,grid_z,qw,qx,qy,qz\n";
        }
        diagnostics();series();
        std::vector<Stamp> shared;
        for(auto c:cases){
            const auto serial=trial(c,1,argc>=2?&poses:nullptr,argc==3?&geo:nullptr);
            check(serial==trial(c,4,nullptr,nullptr),"1/4-worker states or graph decisions differ");
            if(shared.empty())shared=serial;
            else for(unsigned t=0;t<edit_tick;++t)check(serial[t].digest==shared[t].digest,"matched fixtures diverged before A edit");
        }
        if(argc>=2){poses.close();check(bool(poses),"pose write failed");}
        if(argc==3){geo.close();check(bool(geo),"mask write failed");}
        std::cout<<"PASS alternate-path recomputation and native B release, stronger/no-edit controls, independent series/residual oracle, "
                    "atomic rejects and 220 exact ticks after rollback and at 1/4 workers.\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
