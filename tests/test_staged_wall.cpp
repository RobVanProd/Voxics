// Closed synthetic game fixture for repeated edits to the same live lab body.
// This is an acceptance test of existing topology/contact behavior, not a stress model.
#include "voxics/lab/live_split.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

using namespace voxics;
using voxics::lab::StaticSplitExperiment;

namespace {
constexpr double edge = .1;
constexpr unsigned end_tick = 330, tail_tick = 250;
constexpr IVec3 keep{8,0,0};
constexpr std::array anchors{keep, IVec3{15,0,3}};
struct Edit { unsigned tick; IVec3 cell; int new_cells; const char* name; };
constexpr std::array edits{
    Edit{40,{8,10,0},0,"side"},
    Edit{60,{4,7,1},64,"left"},
    Edit{140,{19,7,1},64,"right"},
};
using Cells = std::map<std::tuple<int,int,int>,std::uint16_t>;
using Point = std::tuple<int,int,int>;
using Digest = std::pair<std::uint64_t,std::uint64_t>;
struct Rubble {
    BodyId id;
    Vec3 born;
    unsigned tick, asleep;
    double peak_floor;
};

void check(bool ok,const std::string& msg) { if(!ok) throw std::runtime_error(msg); }
bool near(Vec3 a,Vec3 b) { return length(a-b) < 2e-12; }
bool near(double a,double b) { return std::abs(a-b) < 2e-11*std::max({1.,std::abs(a),std::abs(b)}); }
Point key(IVec3 p) { return {p.x,p.y,p.z}; }
Vec3 center(IVec3 p) { return {(p.x+.5)*edge,(p.y+.5)*edge,(p.z+.5)*edge}; }

BrickMap fixture() {
    BrickMap m({24,11,4},edge,{{0},{1000},{2100},{3400}});
    for(int z=0;z<4;++z) {
        for(int y=0;y<11;++y) for(int x=8;x<16;++x) m.setVoxel(x,y,z,0x401);
        for(int y=7;y<11;++y) for(int x=0;x<4;++x) {
            m.setVoxel(x,y,z,0x802);
            m.setVoxel(x+20,y,z,0xc03);
        }
    }
    for(int x=4;x<8;++x) m.setVoxel(x,7,1,1);
    for(int x=16;x<20;++x) m.setVoxel(x,7,1,1);
    return m;
}

Cells inGrid(const Body& b, Transform authored) {
    Cells out;
    const Transform current = b.gridTransform();
    for(auto local : b.map.solidVoxels()) {
        const Vec3 local_parent = authored.inverse(current.apply(center(local)));
        const IVec3 cell{int(std::lround(local_parent.x/edge-.5)),
                         int(std::lround(local_parent.y/edge-.5)),
                         int(std::lround(local_parent.z/edge-.5))};
        check(near(local_parent,center(cell)), "edit shifted a voxel center at handoff");
        check(out.emplace(key(cell),b.map.voxel(local)).second,"duplicate voxel inside body");
    }
    return out;
}
double bottom(const Body& b) {
    const Transform pose=b.gridTransform(); const auto d=b.map.dimensions();
    double y=std::numeric_limits<double>::infinity();
    // These two child bodies are solid 4³ boxes, so corners suffice for this check.
    for(int x:{0,d.x})for(int j:{0,d.y})for(int z:{0,d.z})y=std::min(y,pose.apply({x*edge,j*edge,z*edge}).y);
    return y;
}

struct Result {
    std::vector<Digest> trace;
    std::array<unsigned,3> boundaries{};
    bool operator==(const Result&) const = default;
};

void geometry(std::ostream* out, const World& world, BodyId wall,
              const std::vector<Rubble>& rubble, const char* phase) {
    if(!out) return;
    const auto save=[&](BodyId id) {
        const auto& b=world.body(id);
        const auto pose=b.gridTransform();
        for(auto cell:b.map.solidVoxels()) {
            const auto p=pose.apply(center(cell));
            *out<<world.tick()<<','<<phase<<','<<id<<','<<b.is_static<<','<<cell.x<<','<<cell.y<<','<<cell.z<<','
                <<p.x<<','<<p.y<<','<<p.z<<','<<b.orientation.w<<','<<b.orientation.x<<','<<b.orientation.y<<','
                <<b.orientation.z<<','<<b.map.voxelSize()<<','<<b.map.voxel(cell)<<'\n';
        }
    };
    save(wall);
    for(const auto& r:rubble)save(r.id);
}

Result run(unsigned threads,std::ostream* csv,std::ostream* mesh) {
    WorldConfig cfg;
    cfg.narrowphase_threads=threads;
    World world(cfg);
    const auto floor=world.addStaticPlane();
    const Transform authored{{.15,0,-.25},{}};
    const auto wall=world.addBody(fixture(),authored,true);
    BrickMap unit({1,1,1},edge);
    unit.setVoxel(0,0,0,1);
    const auto witness=world.addBody(std::move(unit),{{3.5,0,0},{}});
    for(unsigned t=0;t<edits.front().tick;++t)world.step();
    check(world.body(witness).sleeping,"isolated witness did not start asleep");
    const auto witness_p=world.body(witness).position;
    const auto witness_q=world.body(witness).orientation;
    world.captureBaseline();
    const auto initial=world.stateHash();
    const auto original=inGrid(world.body(wall),authored);
    check(original.size()==488,"wall asset unexpectedly changed");
    Result result;

    for(unsigned pass=0;pass<2;++pass) {
        if(pass) {
            world.resetBaseline();
            check(world.stateHash()==initial && world.tick()==edits.front().tick &&
                  world.bodies().size()==3 && inGrid(world.body(wall),authored)==original &&
                  world.body(witness).sleeping, "rollback failed to restore unedited wall and remove both chunks");
        }
        std::size_t next=0,i=0;
        unsigned removed=0;
        std::vector<Rubble> rubble;
        std::map<BodyId,std::pair<Vec3,Quat>> rest;
        auto record=[&](std::uint64_t milestone) {
            const Digest now{world.tick()*10+milestone,world.stateHash()};
            if(pass) check(i<result.trace.size()&&result.trace[i]==now,"rollback replay differs at tick "+std::to_string(world.tick()));
            else result.trace.push_back(now);
            ++i;
        };
        record(0);
        if(!pass)geometry(mesh,world,wall,rubble,"initial");
        while(world.tick()<end_tick) {
            const auto tick=static_cast<unsigned>(world.tick());
            if(next<edits.size() && edits[next].tick==tick) {
                const auto& e=edits[next];
                const auto& b=world.body(wall);
                auto original_remaining=inGrid(b,authored);
                check(original_remaining.erase(key(e.cell))==1,"fixture edit is not on retained material");
                const double mass_before=b.mass;
                std::vector<Vec3> prior;
                std::vector<Quat> prior_q;
                for(const auto& r:rubble) {
                    const auto& old=world.body(r.id);
                    check(old.sleeping,"earlier rubble did not settle before the later edit");
                    prior.push_back(old.position); prior_q.push_back(old.orientation);
                }
                auto children=StaticSplitExperiment::cut(world,wall,e.cell,anchors);
                check(world.tick()==tick,"split consumed simulation time");
                check(children.size()==(e.new_cells?1u:0u),"stage produced wrong child count: "+std::string(e.name));
                ++removed;
                const auto& kept=world.body(wall);
                check(kept.id==wall&&kept.is_static&&kept.map.dimensions()==IVec3{24,11,4}&&
                      near(kept.gridTransform().position,authored.position)&&
                      kept.map.occupied(anchors[0])&&kept.map.occupied(anchors[1]),"retained grid/anchor identity changed");
                auto joined=inGrid(kept,authored);
                double summed_mass=kept.mass;
                for(auto child:children) {
                    const auto& body=world.body(child);
                    check(body.id==3+rubble.size()&&!body.is_static&&!body.sleeping &&
                          body.map.solidVoxelCount()==64&&body.map.dimensions()==IVec3{4,4,4}&&
                          body.linear_velocity==Vec3{}&&body.angular_velocity==Vec3{},"child identity/geometry/initial motion");
                    const auto points=inGrid(body,authored);
                    const int x0=next==1?0:20;
                    for(const auto& [k,v]:points) {
                        const auto [x,y,z]=k;
                        check(x>=x0&&x<x0+4&&y>=7&&y<11&&z>=0&&z<4,
                              "unexpected authored cells in new rubble");
                        check(joined.emplace(k,v).second,"child duplicates retained material");
                    }
                    summed_mass+=body.mass;
                    rubble.push_back({child,body.position,tick,0,0});
                }
                check(joined==original_remaining,"edit lost, added, or moved packed voxel material");
                check(near(summed_mass,mass_before-edge*edge*edge*1000),"mass not conserved minus erased voxel");
                for(std::size_t j=0;j<prior.size();++j) {
                    const auto& old=world.body(rubble[j].id);
                    check(old.sleeping&&old.position==prior[j]&&old.orientation==prior_q[j],
                          "next split disturbed existing unrelated rubble");
                }
                record(1+next);
                if(!pass) {
                    result.boundaries[next]=static_cast<unsigned>(kept.map.solidVoxelCount());
                    geometry(mesh,world,wall,rubble,e.name);
                }
                if(!pass&&csv)for(const auto& r:rubble) {
                    const auto& v=world.body(r.id);
                    *csv<<tick<<",edit-"<<e.name<<','<<v.id<<','<<kept.map.solidVoxelCount()<<','<<v.position.x<<','
                        <<v.position.y<<','<<v.position.z<<','<<bottom(v)<<','<<v.sleeping<<','<<world.stateHash()<<'\n';
                }
                ++next;
            }
            world.step();
            check(world.body(floor).kind==BodyKind::InfinitePlane&&world.body(witness).sleeping&&
                  world.body(witness).position==witness_p&&world.body(witness).orientation==witness_q,
                  "unrelated witness changed");
            const auto& kept=world.body(wall);
            check(near(kept.gridTransform().position,authored.position)&&kept.is_static,
                  "retained wall changed pose between edits");
            std::size_t live_cells=kept.map.solidVoxelCount();
            for(auto& r:rubble) {
                const auto& v=world.body(r.id);
                live_cells+=v.map.solidVoxelCount();
                const auto age=world.tick()-r.tick;
                if(age<=6) {
                    const double dt=cfg.fixed_dt/cfg.substeps,steps=age*cfg.substeps;
                    check(near(v.position.y,r.born.y+cfg.gravity.y*dt*dt*steps*(steps+1)/2),"independent free-fall oracle");
                }
                if(v.sleeping&&!r.asleep) r.asleep=static_cast<unsigned>(world.tick());
                const double floor_y=bottom(v);
                r.peak_floor=std::max(r.peak_floor,-floor_y);
                if(world.tick()==tail_tick)rest.emplace(r.id,std::pair{v.position,v.orientation});
                if(world.tick()>=tail_tick)check(v.sleeping&&std::pair{v.position,v.orientation}==rest.at(r.id),
                    "rubble did not remain stationary naturally");
                if(!pass&&csv)*csv<<world.tick()<<",step,"<<v.id<<','<<kept.map.solidVoxelCount()<<','<<v.position.x<<','
                    <<v.position.y<<','<<v.position.z<<','<<floor_y<<','<<v.sleeping<<','<<world.stateHash()<<'\n';
            }
            check(live_cells+removed==original.size(),"cell count changed during simulation");
            record(0);
            if(!pass) {
                const auto t=world.tick();
                if(t==72||t==152)geometry(mesh,world,wall,rubble,"falling");
                if(t==120||t==200)geometry(mesh,world,wall,rubble,"settled");
                if(t==end_tick)geometry(mesh,world,wall,rubble,"final");
            }
        }
        check(next==edits.size()&&world.bodies().size()==5&&rubble.size()==2&&
              world.body(wall).map.solidVoxelCount()==357,"end-state body/remnant counts");
        for(const auto& r:rubble) {
            const auto& v=world.body(r.id);
            const double drop=r.born.y-v.position.y;
            check(r.asleep&&drop>.65&&std::abs(v.position.y-.2)<.025&&r.peak_floor<.025,"independent landing/sleep bounds");
            if(threads==1&&!pass)std::cout<<"rubble id="<<r.id<<" cells="<<v.map.solidVoxelCount()
                <<" release_tick="<<r.tick<<" sleep_tick="<<r.asleep<<" drop_m="<<drop
                <<" floor_peak_m="<<r.peak_floor<<" quiet_tail="<<(end_tick-tail_tick+1)<<'\n';
        }
        if(pass)check(i==result.trace.size(),"replay length");
    }
    return result;
}
} // namespace

int main(int argc,char** argv) {
    try {
        check(argc<=3,"usage: test_staged_wall [trace.csv [geometry.csv]]");
        std::ofstream file, mesh;
        if(argc==3) {
            mesh.open(argv[2]); check(bool(mesh),"cannot open geometry CSV");
            mesh<<std::setprecision(17)<<"tick,phase,body,anchored,x,y,z,world_x,world_y,world_z,qw,qx,qy,qz,edge,packed\n";
        }
        if(argc>=2) {
            file.open(argv[1]); check(bool(file),"cannot open trace CSV");
            file<<std::setprecision(17)<<"tick,phase,body,retained_cells,com_x,com_y,com_z,lowest_y,sleeping,state_hash\n";
        }
        const auto serial=run(1,argc>=2?&file:nullptr,argc==3?&mesh:nullptr), parallel=run(4,nullptr,nullptr);
        check(serial==parallel,"1/4-thread traces differ");
        check(serial.boundaries==std::array<unsigned,3>{487,422,357},"retained counts per edit");
        if(argc>=2){file.close();check(bool(file),"trace write failed");}
        if(argc==3){mesh.close();check(bool(mesh),"geometry write failed");}
        std::cout<<"PASS staged live wall: 488 authored cells; side edit holds (487); left releases 64 (422 retained); "
                    "right releases 64 (357 retained). 290 ticks and 3 edit boundaries, exact replay and 1/4-worker parity.\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
