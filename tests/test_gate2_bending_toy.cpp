// Synthetic independent same-weight lever-arm and gravity controls.
#include "voxics/lab/bending_links.hpp"
#include "voxics/lab/gravity_links.hpp"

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
constexpr unsigned steps=220,tail=161;
constexpr IVec3 connector{8,6,4},anchor{5,5,3};
constexpr Transform authored{{0,.40,0},{}};
constexpr std::size_t rooted_cells=27,detached_cells=18;
constexpr double expected_mass=21,expected_y=1.05;
struct Case {
    const char* name;
    bool long_arm,mirror;
    double gravity,capacity,expected_moment;
    bool breaks;
};
constexpr std::array cases{
    Case{"short",false,false,1,74,-66,false},
    Case{"long",true,false,1,74,-81,true},
    Case{"at-capacity",true,false,1,81,-81,false},
    Case{"zero-gravity",true,false,0,74,0,false},
    Case{"half-gravity",true,false,.5,74,-40.5,false},
    Case{"mirrored-long",true,true,1,74,81,true},
};

void check(bool ok,const std::string& why){if(!ok)throw std::runtime_error(why);}
bool near(double a,double b,double eps=1e-12){return std::abs(a-b)<eps;}
IVec3 mirrored(IVec3 p,bool reflect){if(reflect)p.x=16-p.x;return p;}

BrickMap fixture(bool longer,bool reflect,bool bypass=false,bool torsion=false){
    BrickMap map({20,9,9},edge,{{0},{128},{256}});
    auto put=[&](IVec3 p,std::uint16_t word){map.setVoxel(mirrored(p,reflect),word);};
    for(int x=5;x<=7;++x)for(int y=5;y<=7;++y)for(int z=3;z<=5;++z)put({x,y,z},0x401);
    put(connector,0x801);
    for(int x=9;x<=14;++x)for(int z=3;z<=5;++z)put({x,6,z},x==(longer?14:9)?0xc02:0xc01);
    if(bypass){put({8,5,3},1);put({9,5,3},1);}
    if(torsion)put({10,6,5},0xc02);
    return map;
}

double lowest(const Body& b){
    double y=std::numeric_limits<double>::infinity();
    const Transform g=b.gridTransform();
    for(auto p:b.map.solidVoxels())for(int dx:{0,1})for(int dy:{0,1})for(int dz:{0,1})
        y=std::min(y,g.apply({edge*(p.x+dx),edge*(p.y+dy),edge*(p.z+dz)}).y);
    return y;
}
void finiteBody(const Body& b){
    check(finite(b.position)&&finite(b.orientation)&&finite(b.linear_velocity)&&finite(b.angular_velocity)&&
          finite(b.inertia_local)&&std::isfinite(b.mass),"nonfinite native body state");
}
void snapshot(std::ostream* geo,const char* name,const char* role,const World& w,BodyId id){
    if(!geo)return;
    const auto& b=w.body(id);const auto g=b.gridTransform();
    for(auto c:b.map.solidVoxels())
        *geo<<name<<','<<w.tick()<<','<<role<<','<<id<<','<<c.x<<','<<c.y<<','<<c.z<<','<<b.map.voxelSize()<<','
            <<b.map.voxel(c)<<','<<g.position.x<<','<<g.position.y<<','<<g.position.z<<','
            <<g.rotation.w<<','<<g.rotation.x<<','<<g.rotation.y<<','<<g.rotation.z<<'\n';
}

struct Stamp{
    std::uint64_t hash{};
    std::vector<ToyBendingReading> readings;
    std::optional<IVec3> opened;
    std::vector<BodyId> released;
    bool operator==(const Stamp&) const=default;
};
std::vector<Stamp> run(Case c,unsigned workers,std::ostream* pose,std::ostream* geo){
    WorldConfig cfg;cfg.gravity={0,-c.gravity,0};cfg.narrowphase_threads=workers;
    World w(cfg);w.addStaticPlane();
    const auto source=w.addBody(fixture(c.long_arm,c.mirror),authored,true);
    const IVec3 target=mirrored(connector,c.mirror);
    const ToyBendingModel model{source,{mirrored(anchor,c.mirror)},{{target,c.capacity}}};
    w.captureBaseline();
    const auto baseline=w.stateHash();
    const auto baselineMask=w.body(source).map.stateHash();
    const auto total_mass=w.body(source).mass;
    const double lever=(c.mirror?-1.:1.)*(c.long_arm?81.:66.)/21.;
    const std::vector<ToyBendingReading> oracle{{target,detached_cells,expected_mass,lever,
                                                       c.gravity*21,c.expected_moment,c.capacity}};
    check(w.body(source).map.solidVoxelCount()==rooted_cells+1+detached_cells,"fixture counts changed");
    check(inspectToyBending(w,model)==oracle&&w.tick()==0&&w.stateHash()==baseline,
          "observation disagreed with independent moment/counts or mutated the World");
    snapshot(geo,c.name,"source-initial",w,source);

    std::vector<Stamp> history;
    for(unsigned rep=0;rep<2;++rep){
        if(rep){
            w.resetBaseline();
            check(w.stateHash()==baseline&&w.tick()==0&&w.bodies().size()==2&&inspectToyBending(w,model)==oracle,
                  "reset failed to reproduce the intact moment fixture");
        }
        BodyId id=source;
        std::pair<Vec3,Quat> rest;
        std::uint64_t retained=0,detached=0;
        unsigned first_sleep=0;
        double peak_overlap=0;
        for(unsigned t=1;t<=steps;++t){
            const auto s=stepToyBending(w,model);
            check(w.tick()==t&&s.source_tick==t-1&&std::isfinite(s.physics.max_penetration),"World must advance exactly once");
            const auto& keep=w.body(source);
            finiteBody(keep);
            if(!c.breaks) {
                check(s.readings==oracle&&!s.opened&&s.released.empty()&&w.bodies().size()==2&&
                      keep.map.stateHash()==baselineMask&&keep.linear_velocity==Vec3{}&&keep.angular_velocity==Vec3{},
                      "equality or lower-moment case did not hold");
            } else if(t==1) {
                check(s.readings==oracle&&s.opened==target&&s.released==std::vector<BodyId>{2}, "long arm did not open automatically");
                id=s.released.front();
                const auto& part=w.body(id);
                check(part.map.dimensions()==IVec3{6,1,3}&&part.map.solidVoxelCount()==detached_cells&&
                      !part.is_static&&!part.sleeping,"the detached native body was not the whole plate");
                for(int x=0;x<6;++x)for(int z=0;z<3;++z)
                    check(part.map.voxel(x,0,z)==(x==(c.mirror?0:5)?0xc02:0xc01),
                          "detached packed cell differs from frozen oracle");
                check(near(total_mass,keep.mass+part.mass+128*edge*edge*edge),"mass lost beyond one sacrificial connector");
                retained=keep.map.stateHash();detached=part.map.stateHash();
                for(auto cell:keep.map.solidVoxels()){
                    const auto p=mirrored(cell,c.mirror);
                    check(p.x>=5&&p.x<=7&&p.y>=5&&p.y<=7&&p.z>=3&&p.z<=5&&keep.map.voxel(cell)==0x401,
                          "incorrect native anchored remainder");
                }
                if(!rep){snapshot(geo,c.name,"retained",w,source);snapshot(geo,c.name,"released-mask",w,id);}
            } else check(s.readings.empty()&&!s.opened&&s.released.empty()&&w.bodies().size()==3,
                         "an already opened connector opened again");

            const auto& part=w.body(id);
            finiteBody(part);
            if(c.breaks){
                check(keep.is_static&&keep.map.occupied(mirrored(anchor,c.mirror))&&keep.map.solidVoxelCount()==rooted_cells&&
                      keep.map.stateHash()==retained&&part.map.stateHash()==detached&&
                      length(keep.gridTransform().position-authored.position)<1e-12,"retained world attachment or masks changed");
                if(t<=6){
                    const double h=cfg.fixed_dt/cfg.substeps,n=t*cfg.substeps;
                    check(near(part.position.x,.85+lever*edge)&&near(part.position.y,expected_y-c.gravity*h*h*n*(n+1)/2)&&
                          near(part.linear_velocity.y,-c.gravity*t*cfg.fixed_dt)&&near(part.linear_velocity.x,0.),
                          "stock native early gravity trajectory or COM differs from oracle");
                }
                peak_overlap=std::max(peak_overlap,-lowest(part));
                if(part.sleeping&&!first_sleep)first_sleep=t;
                if(t==tail)rest={part.position,part.orientation};
                if(t>=tail)check(part.sleeping&&rest==std::pair{part.position,part.orientation},"native settled tail changed");
            }
            const Stamp row{w.stateHash(),s.readings,s.opened,s.released};
            if(rep)check(history.at(t-1)==row,"replay diverged at tick "+std::to_string(t));
            else history.push_back(row);
            if(!rep&&pose) {
                const auto g=part.gridTransform();const auto q=g.rotation;
                *pose<<c.name<<','<<t<<','<<s.source_tick<<','<<s.readings.size()<<','
                     <<(s.readings.empty()?0:s.readings.front().downward_weight)<<','
                     <<(s.readings.empty()?0:s.readings.front().signed_z_moment)<<','<<s.opened.has_value()<<','
                     <<keep.map.solidVoxelCount()<<','<<part.id<<','<<part.map.solidVoxelCount()<<','
                     <<part.position.x<<','<<part.position.y<<','<<part.position.z<<','
                     <<g.position.x<<','<<g.position.y<<','<<g.position.z<<','<<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<','
                     <<part.linear_velocity.y<<','<<part.sleeping<<','<<row.hash<<'\n';
            }
        }
        if(c.breaks)check(first_sleep&&peak_overlap<.025&&std::abs(lowest(w.body(id)))<.025,
                          "native plate did not land/rest within frozen fixture limits");
        if(!rep&&workers==1)std::cout<<std::setprecision(12)<<"case="<<c.name
             <<" weight="<<c.gravity*21<<" lever_cells="<<lever<<" moment="<<c.expected_moment<<" capacity="<<c.capacity
             <<" open="<<c.breaks<<" release_tick="<<(c.breaks?"0":"none")
             <<" rooted_cells="<<w.body(source).map.solidVoxelCount()
             <<" detached_cells="<<(c.breaks?w.body(id).map.solidVoxelCount():0)
             <<" first_sleep="<<first_sleep<<" floor_peak_m="<<peak_overlap<<" end_com_y="<<w.body(id).position.y<<'\n';
    }
    return history;
}

template<typename Update>
void rejects(bool bypass,bool torsion,Vec3 gravity,Update edit) {
    WorldConfig cfg;cfg.gravity=gravity;
    World w(cfg);w.addStaticPlane();
    const auto source=w.addBody(fixture(true,false,bypass,torsion),authored,true);
    ToyBendingModel m{source,{anchor},{{connector,74}}};
    edit(w,m);
    const auto before=w.stateHash();
    bool blocked=false;
    try{(void)stepToyBending(w,m);}
    catch(const std::invalid_argument&){blocked=true;}
    check(blocked&&w.stateHash()==before&&w.tick()==0,"unsupported bending advanced or mutated the World");
}
void diagnostics(){
    const auto a=fixture(false,false),b=fixture(true,false);
    check(a.solidVoxels()==b.solidVoxels()&&near(a.massProperties().mass,b.massProperties().mass),
          "controlled short/long fixtures changed occupancy or total native mass");
    auto noop=[](auto&,auto&){};
    rejects(true,false,{0,-1,0},noop);
    rejects(false,true,{0,-1,0},noop);
    rejects(false,true,{0,0,0},noop);
    rejects(false,false,{.1,-1,0},noop);
    rejects(false,false,{0,-1,0},[](auto&,auto& m){m.links[0].capacity=0;});
    rejects(false,false,{0,-1,0},[](auto&,auto& m){m.links.push_back(m.links.front());});
    rejects(false,false,{0,-1,0},[](auto& w,auto& m){w.scheduleCut(10,m.source,connector);});

    WorldConfig cfg;cfg.gravity={0,-1,0};
    World w(cfg);w.addStaticPlane();
    const auto source=w.addBody(fixture(true,false),authored,true);
    const auto before=w.stateHash();
    const ToyGravityModel weight{source,{anchor},{{connector,20}}};
    bool unsupported=false;
    try{(void)inspectToyGravity(w,weight);}
    catch(const std::invalid_argument&){unsupported=true;}
    check(unsupported&&w.stateHash()==before,"old vertical weight controller silently accepted horizontal bending geometry");
    for(unsigned i=0;i<60;++i)w.step();
    check(w.bodies().size()==2&&w.body(source).map.occupied(connector),"ordinary World stepping consulted bending model");
}
} // namespace

int main(int argc,char** argv){
    try{
        check(argc<=3,"usage: test_gate2_bending_toy [poses.csv [geometry.csv]]");
        std::ofstream pose,geo;
        if(argc>=2){
            pose.open(argv[1]);check(bool(pose),"cannot open native poses");
            pose<<std::setprecision(17)<<"case,tick,source_tick,readings,weight,signed_moment,opened,root_cells,body,cells,"
                 "com_x,com_y,com_z,grid_x,grid_y,grid_z,qw,qx,qy,qz,vy,sleeping,state_hash\n";
        }
        if(argc==3){
            geo.open(argv[2]);check(bool(geo),"cannot open native masks");
            geo<<std::setprecision(17)<<"case,tick,kind,body,cell_x,cell_y,cell_z,edge,packed,grid_x,grid_y,grid_z,qw,qx,qy,qz\n";
        }
        diagnostics();
        for(const auto c:cases) {
            const auto serial=run(c,1,argc>=2?&pose:nullptr,argc==3?&geo:nullptr);
            check(serial==run(c,4,nullptr,nullptr),"1/4-worker poses or moment decisions differ");
        }
        if(argc>=2){pose.close();check(bool(pose),"native pose write failed");}
        if(argc==3){geo.close();check(bool(geo),"native geometry write failed");}
        std::cout<<"PASS same-weight same-capacity bending arms, equality, zero/half gravity, mirror sign, "
                    "native collapse/rest and bit-exact rollback/worker replay.\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
