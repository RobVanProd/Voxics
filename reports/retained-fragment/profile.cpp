#include "phase.hpp"
#include "tests/support_batch_field_exact.hpp"
#include "voxics/lab/live_split.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace voxics;
using namespace voxics::lab;
using phase::Steady;
constexpr auto field=CollisionFieldBuild::ReuseHalosAndTreeBounds;
constexpr auto anchor=IVec3{2,3,3},connector=IVec3{1,3,3};
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
std::uint64_t elapsed(Steady::time_point start){
    return std::chrono::duration_cast<phase::ns>(Steady::now()-start).count();
}
BrickMap sample(unsigned n,bool precision=false,bool light=false){
    const int s=static_cast<int>(n);
    BrickMap map({s+2,s+2,s+2},precision?.103:.125,
                 {{0},{light?1e-120:128.},{precision?271.3:256.},{384.}});
    for(int z=2;z<s+2;++z)for(int y=2;y<s+2;++y)for(int x=2;x<s+2;++x){
        const auto material=light?1:1+(x+2*y+z)%3;
        map.setVoxel(x,y,z,static_cast<std::uint16_t>((((x+y+z)%8)<<10)|material));
    }
    for(int z=2;z<5;++z)for(int y=2;y<6;++y)
        map.setVoxel(0,y,z,static_cast<std::uint16_t>((((y+z)%8)<<10)|2));
    map.setVoxel(connector,0x801+1);
    return map;
}
struct Trial {
    World w;
    unsigned size;
    std::uint64_t baseline{};
    static WorldConfig config(unsigned workers){
        WorldConfig c;c.gravity={0,-1,0};c.narrowphase_threads=workers;return c;
    }
    Trial(unsigned n,unsigned workers=1,bool precision=false,bool light=false):w(config(workers)),size(n){
        const Transform pose{{0,3,0},precision?axisAngle({1,2,3},.19):Quat{}};
        check(w.addStaticPlane()==0&&w.addBody(sample(n,precision,light),pose,true)==1,"wrong native source ID");
        w.captureBaseline();
        baseline=w.stateHash();
    }
    std::vector<BodyId> cut(bool choice,std::span<const IVec3> anchors=std::span(&anchor,1),IVec3 cell=connector){
        if(choice)return StaticSplitExperiment::cutWithoutRetainedFragmentMap(w,1,cell,anchors,field);
        return StaticSplitExperiment::cutWithFieldBuild(w,1,cell,anchors,field);
    }
    void once(unsigned round,unsigned position,bool record,bool choice=false){
        w.resetBaseline();
        check(w.stateHash()==baseline&&w.tick()==0&&w.bodies().size()==2,"pre-cut rollback drift");
        phase::Counts stats;
        phase::active=&stats;
        const auto s=Steady::now();
        const auto detached=cut(choice);
        const auto cut_ns=elapsed(s);
        phase::active=nullptr;
        check(detached==std::vector<BodyId>{2}&&w.body(1).map.solidVoxelCount()==size*size*size&&
              w.body(2).map.solidVoxelCount()==12&&w.tick()==0,"native source/prop state mismatch");
        const auto cut_hash=w.stateHash();
        const auto post=Steady::now();
        const auto step=w.step();
        const auto stock_ns=elapsed(post);
        check(w.tick()==1&&step.geometry_refreshes==4&&finite(w.body(2).position)&&w.body(2).linear_velocity.y<0,
              "stock tick or released motion wrong");
        if(!record)return;
        std::cout<<round<<','<<position<<','<<size<<','<<(choice?"guard":"legacy")<<','<<cut_ns<<','<<stock_ns<<','
                 <<baseline<<','<<cut_hash<<','<<w.stateHash()<<','<<w.body(1).map.stateHash()<<','<<w.body(2).map.stateHash()<<','
                 <<w.body(1).shape->sdfBrickCount()<<','<<w.body(2).shape->sdfBrickCount()<<','<<w.body(1).map.memoryBytes();
#define OUT(name) std::cout<<','<<stats.name
        OUT(preconnect);OUT(map_copy);OUT(connector_write);OUT(postconnect);OUT(anchor_bounds);OUT(anchor_crop);
        OUT(anchor_mass);OUT(anchor_validate);OUT(anchor_guard);OUT(loose_bounds);OUT(loose_crop);OUT(loose_mass);
        OUT(loose_validate);OUT(remove);OUT(retained_mass);OUT(retained_field);OUT(stage_copy);OUT(handoff);
        OUT(child_field);OUT(child_live_mass);OUT(initial_bricks);OUT(initial_bonds);OUT(post_bricks);OUT(post_bonds);
        OUT(anchor_cells);OUT(anchor_writes);OUT(anchor_surface);OUT(anchor_moments);OUT(anchor_bytes);OUT(loose_cells);
        OUT(loose_writes);OUT(guard_cells);
#undef OUT
        std::cout<<'\n';
    }
};
void bodiesEqual(const Body& a,const Body& b){
    const auto& ma=a.map.rawMoments();const auto& mb=b.map.rawMoments();
    check(a.map.stateHash()==b.map.stateHash()&&a.map.solidVoxels()==b.map.solidVoxels()&&
          ma.mass==mb.mass&&ma.first==mb.first&&ma.second.a==mb.second.a&&
          a.mass==b.mass&&a.inv_mass==b.inv_mass&&a.local_com==b.local_com&&a.position==b.position&&
          a.orientation==b.orientation&&a.inertia_local.a==b.inertia_local.a&&
          a.inv_inertia_local.a==b.inv_inertia_local.a&&
          a.linear_velocity==b.linear_velocity&&a.angular_velocity==b.angular_velocity,
          "canonical payload, mass/inertia or pose differ");
    check(CollisionFieldReuseTestAccess::exact(*a.shape,*b.shape),"exact field/certificate differs");
}
void correctness(){
    for(unsigned n:{4u,12u,24u})for(unsigned workers:{1u,4u}){
        Trial a(n,workers,true),b(n,workers,true);
        check(a.baseline==b.baseline,"frozen precision baseline mismatch");
        for(unsigned repeat=0;repeat<2;++repeat){
            a.w.resetBaseline();b.w.resetBaseline();
            check(a.w.stateHash()==a.baseline&&b.w.stateHash()==b.baseline,"precision reset mismatched");
            check(a.cut(false)==std::vector<BodyId>{2}&&b.cut(true)==std::vector<BodyId>{2},"canonical ID differs");
            check(a.w.stateHash()==b.w.stateHash()&&a.w.tick()==0&&b.w.tick()==0,"native precision cut hash mismatch");
            for(auto id:{1u,2u})bodiesEqual(a.w.body(id),b.w.body(id));
            for(unsigned t=0;t<4;++t){a.w.step();b.w.step();check(a.w.stateHash()==b.w.stateHash(),"native precision step mismatch");}
        }
        std::cout<<"size="<<n<<" workers="<<workers<<" precision replay hash="<<a.w.stateHash()<<'\n';
    }
    for(bool choice:{false,true}){
        Trial foo(4,4);
        const auto verify_error=[&](Trial& t,auto anchors,std::string_view expected,IVec3 voxel=connector){
            const auto before=t.w.stateHash();const auto shape=t.w.body(1).shape;
            std::string reason;
            try{(void)t.cut(choice,anchors,voxel);}catch(const std::exception& e){reason=e.what();}
            check(reason==expected,"wrong exact rejection cause");
            check(t.w.stateHash()==before&&t.w.tick()==0&&t.w.bodies().size()==2&&t.w.body(1).shape==shape,
                  "rejected split touched caller World or collision shape");
        };
        verify_error(foo,std::array{anchor,IVec3{0,2,2}},"split lab needs exactly one retained island");
        verify_error(foo,std::span<const IVec3>{},"split lab needs occupied, uncut anchors");
        Trial bad(4,4,false,true);
        verify_error(bad,std::array{anchor},"mass moments produced nonpositive/nonfinite inertia");
        check(foo.cut(choice,std::array{anchor},{5,5,5}).empty()&&foo.w.bodies().size()==2,
              "non-disconnecting edit produced a child");
        foo.w.resetBaseline();
        check(foo.w.stateHash()==foo.baseline&&foo.cut(choice)==std::vector<BodyId>{2},
              "a rejected or control cut broke rollback/real-release recovery");
        std::cout<<(choice?"guard":"legacy")<<" exact rejects bad cropped inertia/missing-or-multiple anchors; no-release control and retry pass\n";
    }
}
int main(int argc,char** argv){
    if(argc==2&&std::string_view(argv[1])=="verify"){correctness();return 0;}
    const unsigned rounds=argc>1?std::stoul(argv[1]):12;
    const std::array<std::array<unsigned,3>,6> orders{{{0,1,2},{2,1,0},{1,0,2},{2,0,1},{1,2,0},{0,2,1}}};
    std::array<Trial,3> trials{Trial(4),Trial(12),Trial(24)};
    std::cout<<"round,position,side,policy,cut_ns,stock_ns,pre_hash,cut_hash,step_hash,retained_map_hash,detached_map_hash,"
        "retained_field_bricks,detached_field_bricks,retained_map_bytes,"
        "preconnect,map_copy,connector_write,postconnect,anchor_bounds,anchor_crop,anchor_mass,anchor_validate,anchor_guard,"
        "loose_bounds,loose_crop,loose_mass,loose_validate,remove,retained_mass,retained_field,stage_copy,handoff,child_field,"
        "child_live_mass,initial_bricks,initial_bonds,post_bricks,post_bonds,anchor_cells,anchor_writes,anchor_surface,"
        "anchor_moments,anchor_bytes,loose_cells,loose_writes,guard_cells\n";
    for(unsigned i=0;i<rounds+2;++i)for(unsigned j=0;j<3;++j){
        auto& t=trials[orders[i%orders.size()][j]];
        const bool first=(i%2)!=0;
        t.once(i>=2?i-2:0,j,i>=2,first);
        t.once(i>=2?i-2:0,j,i>=2,!first);
    }
}
