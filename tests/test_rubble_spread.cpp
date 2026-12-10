// Synthetic gameplay lab: generic pieces fall onto fixed geometric deflectors.
// An offset-deflector control has the exact same authored edit stream.
#include "voxics/lab/live_split.hpp"
#include "overlap_oracle.hpp"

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
using voxics::lab::StaticSplitExperiment;

namespace {
constexpr double edge=.1, angle=.65;
constexpr unsigned first=40, second=125, tail=431, finish=520;
constexpr Transform source_pose{{0,1.45,0},{}};
constexpr std::array anchors{IVec3{2,2,4}};
struct Part {
    IVec3 lo, dimensions, join;
    Vec3 downhill, ramp_center, ramp_axis;
    double ramp_angle;
    IVec3 ramp_dimensions;
    std::uint16_t material;
    unsigned tick;
};
constexpr std::array parts{
    Part{{10,0,7},{4,3,4},{11,2,6},{-1,0,0},{1.2,.52,.9},{0,0,1},angle,{14,2,10},0x401,first},
    Part{{42,0,7},{4,4,4},{43,2,6},{1,0,0},{4.4,.52,.9},{0,0,1},-angle,{14,2,10},0x801,first},
    Part{{26,0,7},{4,3,5},{27,2,6},{0,0,1},{2.8,.52,.95},{1,0,0},angle,{10,2,14},0xc01,second},
};
using Pose=std::pair<Vec3,Quat>;

void check(bool v,const std::string& s){if(!v)throw std::runtime_error(s);}
bool fits(IVec3 p,IVec3 d){return p.x>=0&&p.y>=0&&p.z>=0&&p.x<d.x&&p.y<d.y&&p.z<d.z;}
bool authoredCell(unsigned i,IVec3 p){
    if(!fits(p,parts[i].dimensions))return false;
    if(i==0)return !(p.x==3&&p.y==2&&p.z>=2); // corner-notched chunk
    if(i==1)return !(p.x>=2&&p.y>=2);         // stepped chunk
    return p.y<2||p.z<2;                       // broad chunk with a top lip
}
BrickMap source(){
    BrickMap map({48,5,13},edge);
    for(int x=2;x<=46;++x)map.setVoxel(x,2,4,1);
    for(unsigned i=0;i<parts.size();++i){
        const auto& p=parts[i];
        map.setVoxel({p.join.x,2,5},1);
        map.setVoxel(p.join,1);
        const auto d=p.dimensions;
        for(int z=0;z<d.z;++z)for(int y=0;y<d.y;++y)for(int x=0;x<d.x;++x)
            if(authoredCell(i,{x,y,z}))map.setVoxel(p.lo+IVec3{x,y,z},p.material);
    }
    return map;
}
std::pair<BrickMap,Transform> deflector(const Part& p,bool divert) {
    BrickMap map(p.ramp_dimensions,edge);
    const auto d=p.ramp_dimensions;
    for(int z=0;z<d.z;++z)for(int y=0;y<d.y;++y)for(int x=0;x<d.x;++x)map.setVoxel(x,y,z,1);
    const Vec3 c=p.ramp_center+(divert?Vec3{}:Vec3{0,0,4});
    const Quat q=axisAngle(p.ramp_axis,p.ramp_angle);
    const Vec3 local_center{d.x*edge/2,d.y*edge/2,d.z*edge/2};
    return {std::move(map),{c-rotate(q,local_center),q}};
}
Vec3 lateral(Vec3 v){return {v.x,0,v.z};}
double minVoxelY(const Body& b){
    double low=std::numeric_limits<double>::infinity();
    const auto grid=b.gridTransform();
    const auto rotation=rotationMatrix(grid.rotation);
    const double dy=.5*edge*(std::abs(rotation(1,0))+std::abs(rotation(1,1))+std::abs(rotation(1,2)));
    for(auto p:b.map.solidVoxels()){
        const double y=grid.apply({(p.x+.5)*edge,(p.y+.5)*edge,(p.z+.5)*edge}).y;
        low=std::min(low,y-dy);
    }
    return low;
}

struct Evidence {
    BodyId id{};
    Vec3 birth{};
    std::uint64_t map_hash{};
    double max_floor{},max_angle{},max_lateral_speed{},peak_travel{};
    unsigned first_turn{},first_sleep{};
    Pose held{};
};
Evidence cut(World& w,BodyId source_id,unsigned n) {
    const auto& p=parts[n];
    const auto& parent_before=w.body(source_id);
    const auto count=parent_before.map.solidVoxelCount();
    const auto pre_mass=parent_before.mass;
    const auto expected_id=static_cast<BodyId>(w.bodies().size());
    const auto ids=StaticSplitExperiment::cut(w,source_id,p.join,anchors);
    check(w.tick()==p.tick&&ids==std::vector<BodyId>{expected_id},"bad release boundary");
    const auto& b=w.body(ids.front());
    const auto& kept=w.body(source_id);
    check(b.map.dimensions()==p.dimensions&&!b.is_static&&!b.sleeping&&kept.is_static&&kept.map.occupied(anchors[0]),
          "body classification or anchor changed");
    check(b.linear_velocity==Vec3{}&&b.angular_velocity==Vec3{},"release gained authored momentum");
    check(kept.map.solidVoxelCount()+b.map.solidVoxelCount()+1==count&&
          std::abs(kept.mass+b.mass-(pre_mass-2400*edge*edge*edge))<1e-8,
          "partitions did not preserve cell count/material mass");
    check(!kept.map.occupied(p.join)&&length(kept.gridTransform().position-source_pose.position)<1e-12,"retained grid moved");
    const auto d=p.dimensions;
    for(int z=0;z<d.z;++z)for(int y=0;y<d.y;++y)for(int x=0;x<d.x;++x){
        const IVec3 local{x,y,z};
        const auto word=b.map.voxel(local);
        check(word==(authoredCell(n,local)?p.material:0),"wrong chunk material or silhouette");
        if(!word)continue;
        const auto c=p.lo+local;
        check(!kept.map.occupied(c),"released cell still present on static map");
        const auto old=source_pose.apply({(c.x+.5)*edge,(c.y+.5)*edge,(c.z+.5)*edge});
        const auto now=b.gridTransform().apply({(x+.5)*edge,(y+.5)*edge,(z+.5)*edge});
        check(length(old-now)<1e-12,"cell moved at handoff");
    }
    return {b.id,b.position,b.map.stateHash()};
}
struct Trace {
    std::vector<std::uint64_t> hashes;
    std::array<Vec3,3> births{};
    bool operator==(const Trace&) const=default;
};

void write(std::ostream& f,const char* name,const char* phase,const World& w,const Body& b,
           unsigned n,std::uint64_t rows) {
    const auto grid=b.gridTransform();
    const auto q=grid.rotation;
    const auto d=b.map.dimensions();
    const auto v=b.linear_velocity;
    f<<name<<','<<w.tick()<<','<<phase<<','<<n<<','<<b.id<<','<<b.map.solidVoxelCount()<<','
     <<d.x<<','<<d.y<<','<<d.z<<','<<b.position.x<<','<<b.position.y<<','<<b.position.z<<','
     <<grid.position.x<<','<<grid.position.y<<','<<grid.position.z<<','
     <<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<','<<v.x<<','<<v.y<<','<<v.z<<','
     <<minVoxelY(b)<<','<<b.sleeping<<','<<rows<<','<<w.stateHash()<<'\n';
}

void geometry(std::ostream* out,const char* name,const char* kind,const World& w,BodyId id) {
    if(!out)return;
    const auto& b=w.body(id);
    const auto g=b.gridTransform();
    for(auto p:b.map.solidVoxels()){
        *out<<name<<','<<w.tick()<<','<<kind<<','<<id<<','<<p.x<<','<<p.y<<','<<p.z<<','
            <<b.map.voxelSize()<<','<<b.map.voxel(p)<<','<<g.position.x<<','<<g.position.y<<','<<g.position.z<<','
            <<g.rotation.w<<','<<g.rotation.x<<','<<g.rotation.y<<','<<g.rotation.z<<'\n';
    }
}

Trace scenario(bool divert,unsigned workers,std::ostream* csv,std::ostream* geo) {
    const char* name=divert?"spread":"vertical";
    WorldConfig config;config.narrowphase_threads=workers;
    World w(config);
    w.addStaticPlane();
    const auto rig=w.addBody(source(),source_pose,true);
    for(const auto& p:parts) {
        auto [map,t]=deflector(p,divert);
        w.addBody(std::move(map),t,true);
    }
    for(unsigned i=0;i<first;++i)w.step();
    w.captureBaseline();
    geometry(geo,name,"prefab-before",w,rig);
    for(BodyId id=rig+1;id<w.bodies().size();++id)geometry(geo,name,"deflector",w,id);
    const auto start=w.stateHash();
    Trace result;
    for(unsigned rep=0;rep<2;++rep){
        if(rep){
            w.resetBaseline();
            check(w.stateHash()==start&&w.tick()==first&&w.bodies().size()==5,"reset did not remove all pieces and restore supports");
        }
        std::size_t count=0; unsigned next=0;
        std::uint64_t retained=w.body(rig).map.stateHash();
        std::array<Evidence,3> pieces;
        auto remember=[&](){
            const auto s=w.stateHash();
            if(rep)check(count<result.hashes.size()&&s==result.hashes[count],"hash diverged at tick "+std::to_string(w.tick()));
            else result.hashes.push_back(s);
            ++count;
        };
        remember();
        while(w.tick()<finish){
            const auto before=next;
            while(next<parts.size()&&parts[next].tick==w.tick()){
                pieces[next]=cut(w,rig,next);
                if(!rep)result.births[next]=pieces[next].birth;
                else check(result.births[next]==pieces[next].birth,"replay birth changed");
                retained=w.body(rig).map.stateHash();
                if(!rep) {
                    if(csv)write(*csv,name,"edit",w,w.body(pieces[next].id),next,0);
                    geometry(geo,name,"debris-mask",w,pieces[next].id);
                }
                ++next;
                remember();
            }
            if(!rep&&next!=before)geometry(geo,name,"prefab-after",w,rig);
            const auto now=w.step();
            const auto t=w.tick();
            check(now.dynamic_impulse_pairs==0&&validateDynamicOverlap(w).max_overlap==0,
                  "isolated deflector lanes unexpectedly interacted");
            check(w.body(rig).map.stateHash()==retained,"retained geometry changed between edits");
            for(unsigned k=0;k<next;++k){
                auto& e=pieces[k];
                const auto& p=parts[k];
                const auto& b=w.body(e.id);
                const auto low=minVoxelY(b);
                const auto lateral_speed=length(lateral(b.linear_velocity));
                const auto displacement=lateral(b.position-e.birth);
                if(csv&&!rep)write(*csv,name,"step",w,b,k,now.contacts);
                check(b.map.stateHash()==e.map_hash,"fragment payload changed during contact");
                if(t-p.tick<=6){
                    const double dt=config.fixed_dt/config.substeps,n=(t-p.tick)*config.substeps;
                    const double expected=e.birth.y+config.gravity.y*dt*dt*n*(n+1)/2;
                    check(std::abs(b.position.y-expected)<1e-12&&length(displacement)<1e-12,
                          "release did not begin with free vertical gravity");
                }
                if(low>.06&&dot(b.linear_velocity,p.downhill)>.06&&!e.first_turn){
                    check(now.contacts>0,"above-floor deflection lacked native contact rows");
                    e.first_turn=t;
                }
                if(!divert&&low>.06)check(lateral_speed<1e-8,"control moved laterally before encountering the floor");
                if(b.sleeping&&!e.first_sleep)e.first_sleep=t;
                e.max_floor=std::max(e.max_floor,-low);
                e.max_angle=std::max(e.max_angle,2*std::acos(std::clamp(std::abs(b.orientation.w),0.,1.)));
                e.peak_travel=std::max(e.peak_travel,length(displacement));
                e.max_lateral_speed=std::max(e.max_lateral_speed,lateral_speed);
                const Pose pose{b.position,b.orientation};
                if(t==tail)e.held=pose;
                if(t>=tail)check(b.sleeping&&e.held==pose,"debris failed persistent exact rest at tick "+std::to_string(t));
            }
            remember();
        }
        check(next==3&&w.bodies().size()==8&&w.body(rig).map.solidVoxelCount()==48,"released count or retained spine changed");
        for(unsigned k=0;k<next;++k){
            const auto& e=pieces[k];
            const auto& b=w.body(e.id);
            const auto displacement=lateral(b.position-e.birth);
            const double along=dot(displacement,parts[k].downhill);
            if(!rep&&workers==1)std::cout<<std::setprecision(12)<<"case="<<name<<" piece="<<k<<" cells="<<b.map.solidVoxelCount()
              <<" dx_m="<<displacement.x<<" dz_m="<<displacement.z<<" final_along_m="<<along<<" peak_travel_m="<<e.peak_travel
              <<" lateral_peak_mps="<<e.max_lateral_speed<<" first_air_turn="<<e.first_turn<<" first_sleep="<<e.first_sleep
              <<" max_angle_rad="<<e.max_angle<<" floor_peak_m="<<e.max_floor<<" bottom_at_rest_m="<<minVoxelY(b)<<'\n'<<std::flush;
            check(e.first_sleep&&e.max_floor<.025,"debris did not safely settle");
            if(divert)check(e.first_turn&&along>.25&&e.max_angle>.12,"piece did not demonstrate nonvertical contact and spread");
            else check(!e.first_turn&&e.peak_travel<.10,"vertical control moved too far sideways");
        }
        if(rep)check(count==result.hashes.size(),"replay length mismatch");
    }
    return result;
}
} // namespace

int main(int argc,char** argv) {
    try{
        check(argc<=3,"usage: test_rubble_spread [pose-trace.csv [voxel-geometry.csv]]");
        std::ofstream file, geo;
        if(argc==3){
            geo.open(argv[2]);check(bool(geo),"cannot open voxel geometry");
            geo<<std::setprecision(17)<<"case,tick,kind,body,cell_x,cell_y,cell_z,edge,packed,"
                "grid_x,grid_y,grid_z,qw,qx,qy,qz\n";
        }
        if(argc>=2){
            file.open(argv[1]);check(bool(file),"cannot open pose trace");
            file<<std::setprecision(17)<<"case,tick,phase,part,body,cells,dim_x,dim_y,dim_z,com_x,com_y,com_z,"
              "grid_x,grid_y,grid_z,qw,qx,qy,qz,vx,vy,vz,lowest_y,sleeping,native_contact_rows,state_hash\n";
        }
        const auto spread=scenario(true,1,argc>=2?&file:nullptr,argc==3?&geo:nullptr);
        const auto control=scenario(false,1,argc>=2?&file:nullptr,argc==3?&geo:nullptr);
        check(spread.births==control.births,"paired launches do not have the same poses");
        check(spread==scenario(true,4,nullptr,nullptr)&&control==scenario(false,4,nullptr,nullptr),"worker counts changed native replay");
        if(argc>=2){file.close();check(bool(file),"pose CSV write failed");}
        if(argc==3){geo.close();check(bool(geo),"geometry CSV write failed");}
        std::cout<<"PASS lateral rubble: three distinct voxel shapes, two staged release times, 480 exact setup-relative "
                    "ticks and three cut boundaries at 1/4 workers, 90 exact settled tail ticks.\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
