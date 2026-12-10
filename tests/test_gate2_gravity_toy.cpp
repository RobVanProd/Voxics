// Independent synthetic hanging-link protocol: total downstream weight only.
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
constexpr double h=.1;
constexpr unsigned ticks=220,tail=161;
constexpr IVec3 link{5,5,3},anchor{4,7,2},other_link{15,5,3};
constexpr Transform fixture_pose{{0,.45,0},{}};
constexpr std::size_t rooted_count=18,downstream_count=33;
// Frozen independent voxel counts, not a call into the new solver or runtime mass calculator.
constexpr double mass_units=29+4*2;
constexpr double birth_y=.45+(20*.25+16*.35+1*.45)/37;
struct Case {const char* name; double g,capacity,load; bool opens;};
constexpr std::array cases{
    Case{"weak",1,36,37,true}, Case{"at-capacity",1,37,37,false},
    Case{"strong",1,38,37,false}, Case{"zero-gravity",0,36,0,false},
    Case{"half-gravity",.5,36,18.5,false},
};

void check(bool ok,const std::string& why){if(!ok)throw std::runtime_error(why);}
bool near(double a,double b,double eps=1e-12){return std::abs(a-b)<eps;}

void arm(BrickMap& map,int dx) {
    for(int z=2;z<=4;++z)for(int y=6;y<=7;++y)for(int x=4;x<=6;++x)
        map.setVoxel(x+dx,y,z,0x401);
    map.setVoxel(5+dx,5,3,0x801);
    map.setVoxel(5+dx,4,3,0xc01);
    for(int z=2;z<=5;++z)for(int y=2;y<=3;++y)for(int x=4;x<=7;++x)
        map.setVoxel(x+dx,y,z,std::uint16_t(x==4&&y==2?0xc02:0xc01));
}
BrickMap fixture(bool bypass=false,bool two=false) {
    BrickMap m({two?24:12,9,7},h,{{0},{128},{256}});
    arm(m,0);
    if(bypass){m.setVoxel(4,4,2,1);m.setVoxel(4,5,2,1);}
    if(two){
        arm(m,10);
        for(int x=6;x<=14;++x)m.setVoxel(x,6,3,0x401);
    }
    return m;
}
std::uint16_t expected(IVec3 p) {
    // Expected cropped detached shape; source coordinates aren't used by this oracle.
    if(p.y==2)return p.x==1&&p.z==1?0xc01:0;
    return p.x==0&&p.y==0?0xc02:0xc01;
}
double lowCorner(const Body& b) {
    double low=std::numeric_limits<double>::infinity();
    const auto g=b.gridTransform();
    for(auto p:b.map.solidVoxels())
        for(int x:{0,1})for(int y:{0,1})for(int z:{0,1})
            low=std::min(low,g.apply({(p.x+x)*h,(p.y+y)*h,(p.z+z)*h}).y);
    return low;
}
void validBody(const Body& b){
    check(finite(b.position)&&finite(b.orientation)&&finite(b.linear_velocity)&&finite(b.angular_velocity)&&
          finite(b.inertia_local)&&std::isfinite(b.mass),"native state is not finite");
}
void geometry(std::ostream* out,const char* name,const char* label,const World& w,BodyId id){
    if(!out)return;
    const auto& b=w.body(id);
    const Transform p=b.gridTransform();
    for(auto v:b.map.solidVoxels())
        *out<<name<<','<<w.tick()<<','<<label<<','<<id<<','<<v.x<<','<<v.y<<','<<v.z<<','<<b.map.voxelSize()<<','
            <<b.map.voxel(v)<<','<<p.position.x<<','<<p.position.y<<','<<p.position.z<<','
            <<p.rotation.w<<','<<p.rotation.x<<','<<p.rotation.y<<','<<p.rotation.z<<'\n';
}

struct Stamp {
    std::uint64_t digest{};
    std::vector<ToyLinkReading> readings;
    std::optional<IVec3> opened;
    std::vector<BodyId> released;
    bool operator==(const Stamp&) const=default;
};

std::vector<Stamp> run(const Case& c,unsigned workers,std::ostream* csv,std::ostream* geo) {
    WorldConfig cfg;cfg.gravity={0,-c.g,0};cfg.narrowphase_threads=workers;
    World w(cfg);
    w.addStaticPlane();
    const auto source=w.addBody(fixture(),fixture_pose,true);
    const ToyGravityModel model{source,{anchor},{{link,c.capacity}}};
    w.captureBaseline();
    const auto initial=w.stateHash();
    const auto source_hash=w.body(source).map.stateHash();
    const auto count=w.body(source).map.solidVoxelCount();
    check(count==rooted_count+1+downstream_count,"the frozen fixture counts changed");
    const auto rooted_mass=w.body(source).mass;
    const auto initial_readings=inspectToyGravity(w,model);
    check(w.stateHash()==initial&&w.tick()==0,"inspection mutated the world");
    check(initial_readings==std::vector<ToyLinkReading>{{link,downstream_count,mass_units,c.load,c.capacity}},
          "computed load disagrees with independent integer-cell oracle");
    geometry(geo,c.name,"source-initial",w,source);

    std::vector<Stamp> trace;
    for(unsigned pass=0;pass<2;++pass){
        if(pass){
            w.resetBaseline();
            check(w.tick()==0&&w.stateHash()==initial&&w.bodies().size()==2,"snapshot did not restore the intact fixture");
            check(inspectToyGravity(w,model)==initial_readings,"load changed after rollback");
        }
        BodyId moving=source;
        std::uint64_t moving_mask=0,retained_mask=0;
        std::pair<Vec3,Quat> settled;
        unsigned first_sleep=0;
        double peak_floor=0;
        for(unsigned t=1;t<=ticks;++t){
            const auto s=stepToyGravity(w,model);
            check(s.source_tick==t-1&&w.tick()==t&&std::isfinite(s.physics.max_penetration),"native step did not advance once");
            const auto& kept=w.body(source);
            validBody(kept);
            if(!c.opens){
                check(s.readings==initial_readings&&!s.opened&&s.released.empty()&&w.bodies().size()==2&&
                      kept.map.stateHash()==source_hash&&kept.linear_velocity==Vec3{},
                      "holding fixture edited or moved");
            } else if(t==1){
                check(s.readings==initial_readings&&s.opened==link&&s.released==std::vector<BodyId>{2},
                      "overweight fixture did not auto-open at the first tick");
                moving=s.released.front();
                const auto& b=w.body(moving);
                check(b.map.solidVoxelCount()==downstream_count&&b.map.dimensions()==IVec3{4,3,4}&&
                      !b.is_static&&!b.sleeping,"wrong native detached payload");
                for(int x=0;x<4;++x)for(int y=0;y<3;++y)for(int z=0;z<4;++z)
                    check(b.map.voxel(x,y,z)==expected({x,y,z}),"packed detached payload no longer matches oracle");
                check(near(kept.mass+b.mass,rooted_mass-128*h*h*h),"stock mass changed beyond sacrificial link cell");
                moving_mask=b.map.stateHash();
                retained_mask=kept.map.stateHash();
                const auto retained_cells=kept.map.solidVoxels();
                check(retained_cells.size()==rooted_count,"retained mask had unexpected size");
                for(auto v:retained_cells)
                    check(v.x>=4&&v.x<=6&&v.y>=6&&v.y<=7&&v.z>=2&&v.z<=4&&kept.map.voxel(v)==0x401,
                          "retained packed mask differs from the independent pad");
                if(!pass) {
                    geometry(geo,c.name,"retained",w,source);
                    geometry(geo,c.name,"released-mask",w,moving);
                }
            } else {
                check(!s.opened&&s.released.empty()&&s.readings.empty()&&w.bodies().size()==3,
                      "removed link was reconsidered or released a second time");
            }
            if(c.opens) {
                check(kept.id==source&&kept.is_static&&kept.map.occupied(anchor)&&!kept.map.occupied(link)&&
                      kept.map.stateHash()==retained_mask&&kept.map.solidVoxelCount()==rooted_count&&
                      kept.orientation==fixture_pose.rotation&&length(kept.gridTransform().position-fixture_pose.position)<1e-12,
                      "expected anchored remnant did not remain attached");
                const auto& b=w.body(moving);
                validBody(b);
                check(b.map.stateHash()==moving_mask,"native stepping changed the detached material payload");
                if(t<=6){
                    const double dt=cfg.fixed_dt/cfg.substeps,n=t*cfg.substeps;
                    check(near(b.position.y,birth_y-c.g*dt*dt*n*(n+1)/2)&&
                          near(b.linear_velocity.y,-c.g*t*cfg.fixed_dt)&&
                          near(b.linear_velocity.x,0)&&near(b.linear_velocity.z,0),
                          "native first six gravity ticks disagree with independent centroid/free-fall");
                }
                const double low=lowCorner(b);
                peak_floor=std::max(peak_floor,-low);
                if(b.sleeping&&!first_sleep)first_sleep=t;
                if(t==tail)settled={b.position,b.orientation};
                if(t>=tail)check(b.sleeping&&settled==std::pair{b.position,b.orientation},"natural settled tail changed");
            }
            const auto& b=w.body(moving);
            const Stamp row{w.stateHash(),s.readings,s.opened,s.released};
            if(pass)check(trace.at(t-1)==row,"snapshot replay diverged at tick "+std::to_string(t));
            else trace.push_back(row);
            if(!pass&&csv) {
                const auto g=b.gridTransform();const auto q=g.rotation;
                *csv<<c.name<<','<<t<<','<<s.source_tick<<','<<s.readings.size()<<','<<(!s.readings.empty()?s.readings.front().load:0)
                    <<','<<s.opened.has_value()<<','<<kept.map.solidVoxelCount()<<','<<b.id<<','<<b.map.solidVoxelCount()<<','
                    <<b.position.x<<','<<b.position.y<<','<<b.position.z<<','<<g.position.x<<','<<g.position.y<<','<<g.position.z<<','
                    <<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<','<<b.linear_velocity.y<<','<<b.sleeping<<','<<row.digest<<'\n';
            }
        }
        if(c.opens)check(first_sleep&&peak_floor<.025&&std::abs(lowCorner(w.body(moving)))<.025,
                         "detached part did not land and rest within frozen bounds");
        if(!pass&&workers==1)std::cout<<std::setprecision(12)<<"case="<<c.name<<" load="<<c.load<<" capacity="<<c.capacity
            <<" open="<<c.opens<<" release_tick="<<(c.opens?"0":"none")<<" rooted_cells="<<w.body(source).map.solidVoxelCount()
            <<" detached_cells="<<(c.opens?w.body(moving).map.solidVoxelCount():0)<<" first_asleep="<<first_sleep
            <<" floor_peak_m="<<peak_floor<<" end_com_y="<<w.body(moving).position.y<<'\n';
    }
    return trace;
}

void competing(bool tie) {
    WorldConfig cfg;cfg.gravity={0,-1,0};
    World w(cfg);w.addStaticPlane();
    const auto source=w.addBody(fixture(false,true),fixture_pose,true);
    // Deliberately reverse inputs for the tied case to test canonical ordering.
    const ToyGravityModel model{source,{anchor},tie?std::vector<ToyGravityLink>{{other_link,36},{link,36}}:
                                                   std::vector<ToyGravityLink>{{link,36},{other_link,35}}};
    const auto before=inspectToyGravity(w,model);
    check(before.size()==2&&before[0].voxel==link&&before[1].voxel==other_link&&before[0].load==37&&before[1].load==37,
          "competing link reads must commute with author ordering");
    const auto s0=stepToyGravity(w,model);
    check(s0.opened==(tie?link:other_link)&&s0.released.size()==1&&s0.source_tick==0,"wrong competing opening order");
    const auto s1=stepToyGravity(w,model);
    check(s1.opened==(tie?other_link:link)&&s1.released.size()==1&&s1.source_tick==1,"second eligible link did not wait for next boundary");
    const auto s2=stepToyGravity(w,model);
    check(s2.readings.empty()&&!s2.opened&&s2.released.empty(),"dynamic fragment was analyzed as anchored");
}
template<typename Make>
void rejected(Make prepare,bool bypass,Vec3 gravity) {
    WorldConfig cfg;cfg.gravity=gravity;
    World w(cfg);w.addStaticPlane();
    const auto id=w.addBody(fixture(bypass),fixture_pose,true);
    ToyGravityModel m{id,{anchor},{{link,36}}};
    prepare(w,m);
    const auto before=w.stateHash();
    bool refused=false;
    try{(void)stepToyGravity(w,m);}
    catch(const std::invalid_argument&){refused=true;}
    check(refused&&w.stateHash()==before&&w.tick()==0,"unsupported input advanced or mutated World");
}
void diagnostics() {
    rejected([](auto&,auto&){},true,{0,-1,0});
    rejected([](auto&,auto&){},false,{.1,-1,0});
    rejected([](auto&,auto& m){m.anchors={link};},false,{0,-1,0});
    rejected([](auto&,auto& m){m.links[0].capacity=0;},false,{0,-1,0});
    rejected([](auto&,auto& m){m.links.push_back(m.links.front());},false,{0,-1,0});
    rejected([](auto& w,auto& m){w.scheduleCut(20,m.source,link);},false,{0,-1,0});

    WorldConfig cfg;cfg.gravity={0,-1,0};
    World w(cfg);w.addStaticPlane();
    const auto source=w.addBody(fixture(),fixture_pose,true);
    const auto before=w.body(source).map.stateHash();
    for(unsigned t=0;t<60;++t)w.step();
    check(w.bodies().size()==2&&w.body(source).map.stateHash()==before,"ordinary stepping unexpectedly linked into the toy model");
}
} // namespace

int main(int argc,char** argv){
    try{
        check(argc<=3,"usage: test_gate2_gravity_toy [native-poses.csv [geometry.csv]]");
        std::ofstream csv,geo;
        if(argc>=2){
            csv.open(argv[1]);check(bool(csv),"cannot open pose trace");
            csv<<std::setprecision(17)<<"case,tick,source_tick,reading_count,load,opened,root_cells,body,cells,"
              "com_x,com_y,com_z,grid_x,grid_y,grid_z,qw,qx,qy,qz,vy,sleeping,state_hash\n";
        }
        if(argc==3){
            geo.open(argv[2]);check(bool(geo),"cannot open geometry");
            geo<<std::setprecision(17)<<"case,tick,kind,body,cell_x,cell_y,cell_z,edge,packed,grid_x,grid_y,grid_z,qw,qx,qy,qz\n";
        }
        diagnostics();competing(false);competing(true);
        for(const auto& c:cases) {
            const auto serial=run(c,1,argc>=2?&csv:nullptr,argc==3?&geo:nullptr);
            check(serial==run(c,4,nullptr,nullptr),"1/4 worker states or load decisions differ");
        }
        if(argc>=2){csv.close();check(bool(csv),"pose trace write failed");}
        if(argc==3){geo.close();check(bool(geo),"geometry write failed");}
        std::cout<<"PASS synthetic total downstream weight rule and native split; equality, stronger, zero/half-gravity, "
                    "competing link order, unsupported inputs, stock World and exact reset/1-vs-4 replay checked.\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
