#include "voxics/lab/fragments.hpp"
#include "voxics/world.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
using namespace voxics::lab;
namespace {
void check(bool ok,const std::string& m){ if(!ok) throw std::runtime_error(m); }
void near(double a,double b,const std::string& m) {
    check(std::abs(a-b)<=3e-10*std::max({1.,std::abs(a),std::abs(b)}),m);
}
void near(Vec3 a,Vec3 b,const std::string& m){ for(int k=0;k<3;++k) near(a[k],b[k],m); }
Vec3 center(IVec3 p,double h){ return {(p.x+.5)*h,(p.y+.5)*h,(p.z+.5)*h}; }
void conservation() {
    const double h=.125;
    const std::vector<Material> palette{{0},{950},{2200},{3375}};
    BrickMap src({19,13,11},h,palette);
    // An asymmetric shape crossing an 8³ boundary and two distinct islands, all rotated in world space.
    for(auto p : std::vector<IVec3>{{6,8,1},{7,8,1},{8,8,1},{8,9,1},{8,9,2},{9,9,2},
                                     {12,6,4},{12,7,4},{12,7,5},{0,12,10}}) {
        src.setVoxel(p,static_cast<std::uint16_t>(((p.x%3+1)<<10) | (1+(p.z%2))));
    }
    const auto hash=src.stateHash(), revision=src.revision();
    const Transform pose{{1.4,-.75,2.2},axisAngle({2,1,3},.79)};
    const RigidMotion motion{{-.2,1.8,2.1},{.7,-1.3,.25},{1.1,.8,-.4}};
    auto parts=prepareFragments(src,{},pose,motion);
    check(parts.size()==3,"expected three free islands");
    const auto vel=[&](Vec3 x){return motion.velocity_at_reference+cross(motion.angular_velocity,x-motion.reference_point);};
    double m0=0,e0=0,m1=0,e1=0;
    Vec3 moment0{},moment1{},p0{},p1{},l0{},l1{};
    // Reference sums independent cube masses at their original centers plus cube
    // intrinsic inertia. No fragment massProperties or aggregate COM used here.
    for(auto c:src.solidVoxels()){
        const auto id=src.voxel(c)&BrickMap::material_mask;
        const double m=palette[id].density*h*h*h;
        const Vec3 x=pose.apply(center(c,h)),v=vel(x),p=v*m;
        const double intrinsic=m*h*h/6.;
        m0+=m; moment0+=x*m; p0+=p; l0+=cross(x,p)+intrinsic*motion.angular_velocity;
        e0+=.5*m*lengthSquared(v)+.5*intrinsic*lengthSquared(motion.angular_velocity);
    }
    BrickMap recovered(src.dimensions(),h,palette);
    World world;
    for(auto& part:parts) {
        check(part.anchored_cells==0,"empty anchors unexpectedly anchored body");
        const auto off=part.source_grid_offset;
        // Move the prepared child into an actual native body with returned pose and motion.
        auto id=world.addBody(std::move(part.map),part.grid_to_world,false,part.center_velocity,part.angular_velocity);
        const Body& b=world.body(id);
        near(b.map.voxelSize(),h,"voxel size changed"); near(b.map.material(3).density,palette[3].density,"unused palette entry lost");
        for(auto local:b.map.solidVoxels()){
            const auto original=local+off;
            check(src.voxel(original)==b.map.voxel(local)&&!recovered.occupied(original),"payload/flags/partition mismatch");
            recovered.setVoxel(original,b.map.voxel(local));
            const auto x=b.gridTransform().apply(center(local,h));
            near(x,pose.apply(center(original,h)),"world cell center not preserved");
            near(b.linear_velocity+cross(b.angular_velocity,x-b.position),vel(x),"rigid velocity field not preserved");
        }
        const Mat3 rot=rotationMatrix(b.orientation);
        const Vec3 spin=(rot*b.inertia_local*transpose(rot))*b.angular_velocity;
        const Vec3 p=b.mass*b.linear_velocity;
        m1+=b.mass; moment1+=b.position*b.mass; p1+=p; l1+=cross(b.position,p)+spin;
        e1+=.5*b.mass*lengthSquared(b.linear_velocity)+.5*dot(b.angular_velocity,spin);
    }
    check(src.solidVoxels()==recovered.solidVoxels(),"cell set not preserved");
    near(m0,m1,"material mass"); near(moment0,moment1,"first moment"); near(p0,p1,"linear momentum");
    near(l0,l1,"angular momentum about world origin"); near(e0,e1,"kinetic energy");
    check(src.stateHash()==hash&&src.revision()==revision,"source was mutated");
    BrickMap empty({8,8,8}); check(prepareFragments(empty,{},pose,motion).empty(),"empty source should emit no body");
    auto bad=pose;bad.rotation={0,0,0,0};
    bool rejected=false;try{(void)prepareFragments(src,{},bad,motion);}catch(const std::exception&){rejected=true;}
    check(rejected,"zero rotation should fail closed");
    std::cout<<"PASS rotated mixed-material handoff: "<<src.solidVoxelCount()<<" cells, 3 bodies; exact payload/flags, "
             <<"unused palette, world-space cell centers/velocities, mass, COM, linear/angular momentum and kinetic energy.\n";
}

struct Trajectory { std::uint64_t start; std::vector<std::uint64_t> ticks; };
// Optional tiny scene export for a diagnostic contact sheet. All cell centers
// and orientations come from the actual bodies; there is no second animation.
void geometry(std::ostream* csv,const World& world,bool release,unsigned t) {
    if(!csv) return;
    for(const auto& b:world.bodies()) {
        if(b.kind!=BodyKind::Voxel) continue;
        const auto pose=b.gridTransform();
        for(auto p:b.map.solidVoxels()) {
            const auto v=pose.apply(center(p,b.map.voxelSize()));
            *csv<<(release?"bridge":"side")<<','<<t<<','<<b.id<<','<<b.is_static<<','<<p.x<<','<<p.y<<','<<p.z<<','
                <<v.x<<','<<v.y<<','<<v.z<<','<<b.orientation.w<<','<<b.orientation.x<<','<<b.orientation.y<<','
                <<b.orientation.z<<','<<b.map.voxelSize()<<','<<b.map.voxel(p)<<'\n';
        }
    }
}
Trajectory toy(bool release,unsigned threads,std::ostream* csv,std::ostream* mesh) {
    const double h=.1;
    BrickMap authored({15,6,6},h);
    for(int z=1;z<=4;++z)for(int y=1;y<=4;++y) {
        for(int x=1;x<=6;++x) authored.setVoxel(x,y,z,1);
        for(int x=9;x<=12;++x) authored.setVoxel(x,y,z,1);
    }
    authored.setVoxel(7,2,2,1); authored.setVoxel(8,2,2,1);
    const std::vector<IVec3> anchors{{1,2,2}};
    const auto initial=analyzeConnectivity(authored,anchors);
    check(initial.islands.size()==1&&initial.islands.front().cells.size()==162&&initial.islands.front().anchored(),"must start as one anchored 162-cell map");
    authored.captureBaseline(); // clears pre-existing edit/dirty flags; hash the captured state
    const auto pre=authored.stateHash();
    auto const edit=release?IVec3{8,2,2}:IVec3{1,1,1};
    authored.setVoxel(edit,0);
    const auto edited=authored.stateHash();
    auto chunks=prepareFragments(authored,anchors,{{0,.6,0},{}});
    check(authored.stateHash()==edited&&authored.solidVoxelCount()==161,"source edit/handoff contract");
    authored.resetBaseline();check(authored.stateHash()==pre,"source snapshot failed");
    check(chunks.size()==(release?2u:1u),"wrong emitted count");
    WorldConfig cfg; cfg.narrowphase_threads=threads; World world(cfg);
    world.addStaticPlane(); std::vector<BodyId> fixed,moving;
    const auto n=chunks.size();
    for(auto& chunk:chunks) {
        const bool anchor=chunk.anchored_cells!=0;
        (anchor?fixed:moving).push_back(world.addBody(std::move(chunk.map),chunk.grid_to_world,anchor,chunk.center_velocity,chunk.angular_velocity));
    }
    check(fixed.size()==1&&moving.size()==(release?1u:0u),"wrong anchor/release classification");
    const auto& fixed_body=world.body(fixed[0]); const auto fixed_com=fixed_body.position;
    check(fixed_body.map.solidVoxelCount()==(release?97u:161u),"anchored voxel count");
    const Vec3 start_com=release?world.body(moving[0]).position:fixed_com;
    if(release) check(world.body(moving[0]).map.solidVoxelCount()==64,"expected a 4³ free cube");
    geometry(mesh,world,release,0);
    world.captureBaseline(); Trajectory trace{world.stateHash(),{}};
    unsigned first_sleep=0; double low=0,final_y=0;
    for(int pass=0;pass<2;++pass){
        if(pass){world.resetBaseline();check(world.stateHash()==trace.start,"child world reset failed");}
        Vec3 tail{};
        for(unsigned t=1;t<=180;++t){
            world.step();
            if(!pass&&(t==12||t==49||t==180)) geometry(mesh,world,release,t);
            const auto digest=world.stateHash();
            if(!pass) trace.ticks.push_back(digest); else check(trace.ticks[t-1]==digest,"child world replay mismatch");
            check(world.body(fixed[0]).position==fixed_com,"fixed part moved");
            const Body& tracked=world.body(release?moving[0]:fixed[0]);
            // The released part fills its box; the 8 true rotated corners give the independent floor extent.
            double bottom=std::numeric_limits<double>::infinity(); const auto d=tracked.map.dimensions();
            for(int x:{0,d.x})for(int y:{0,d.y})for(int z:{0,d.z})
                bottom=std::min(bottom,tracked.gridTransform().apply({x*h,y*h,z*h}).y);
            if(release) {
                if(t<=6) {
                    const double dt=cfg.fixed_dt/cfg.substeps,steps=t*cfg.substeps;
                    near(tracked.position.y,start_com.y+cfg.gravity.y*dt*dt*steps*(steps+1.)/2.,"free-fall prediction");
                }
                if(t==121)tail=tracked.position;
                if(t>=121)check(tracked.sleeping&&tracked.position==tail,"rubble did not stay settled");
                low=std::max(low,-bottom); if(!pass&&tracked.sleeping&&!first_sleep) first_sleep=t;
            }
            final_y=tracked.position.y;
            if(csv&&!pass)*csv<<(release?"bridge":"side")<<','<<t<<','<<n<<','<<moving.size()<<','
                <<tracked.map.solidVoxelCount()<<','<<tracked.position.x<<','<<final_y<<','<<tracked.position.z<<','
                <<tracked.orientation.w<<','<<tracked.orientation.x<<','<<tracked.orientation.y<<','<<tracked.orientation.z<<','
                <<bottom<<','<<tracked.sleeping<<','<<digest<<'\n';
        }
    }
    if(release)check(start_com.y-final_y>.65&&std::abs(final_y-.2)<.025&&low<.025&&first_sleep>0,"free cube failed independent landing/rest checks");
    if(!release)near(start_com.y,final_y,"control moved");
    if(threads==1)std::cout<<"PASS "<<(release?"bridge":"side")<<" cut: initially one 162-cell body; "<<n<<" post-edit island(s), "
        <<moving.size()<<" dynamic, 161 surviving cells, drop_m="<<start_com.y-final_y<<", max_floor_intrusion_m="<<low
        <<", first_sleep_tick="<<first_sleep<<"; 180/180 exact replay.\n";
    return trace;
}
} // namespace
int main(int argc,char** argv){
    try{
        check(argc<=3,"usage: test_fragment_handoff [trace.csv [geometry.csv]]");
        std::ofstream csv,mesh;
        if(argc==3){mesh.open(argv[2]);check(bool(mesh),"cannot open geometry CSV");mesh<<std::setprecision(17)
            <<"case,tick,body,anchored,x,y,z,world_x,world_y,world_z,qw,qx,qy,qz,edge,packed\n";}
        if(argc>=2){csv.open(argv[1]);check(bool(csv),"cannot open CSV");csv<<std::setprecision(17)
            <<"case,tick,islands,dynamic,tracked_cells,com_x,com_y,com_z,qw,qx,qy,qz,low_y,sleeping,state_hash\n";}
        conservation();
        for(bool release:{false,true}){
            auto a=toy(release,1,argc>=2?&csv:nullptr,argc==3?&mesh:nullptr),b=toy(release,4,nullptr,nullptr);
            check(a.start==b.start&&a.ticks==b.ticks,"1v4 world replay differs");
        }
        if(argc>=2){csv.close();check(bool(csv),"CSV write failed");}
        if(argc==3){mesh.close();check(bool(mesh),"geometry CSV write failed");}
        std::cout<<"PASS: both trajectories exactly match 1 vs 4 workers. Isolated post-edit world; no live body/cache replacement or stress law.\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
