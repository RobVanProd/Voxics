#include "probe.hpp"
#include "tests/support_batch_field_exact.hpp"
#include "voxics/lab/live_split.hpp"
#include "voxics/lab/toy_support_fixture.hpp"

#include <algorithm>
#include <array>
#include <cfenv>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace voxics;
using namespace voxics::lab;
using Clock=std::chrono::steady_clock;
constexpr auto builder=CollisionFieldBuild::ReuseHalosAndTreeBounds;
constexpr unsigned boundary=20;
constexpr std::array<BodyId,2> weak_ids{1,2},child_ids{4,5};
constexpr IVec3 anchor{2,3,3},manual{1,3,3},opening{1,4,4};
void check(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
struct RoundingGuard {
    int before=std::fegetround();
    ~RoundingGuard(){std::fesetround(before);}
};
BrickMap sample(unsigned variant){
    BrickMap shape({26,8,26},.125,{{0},{128},{256},{384}});
    const IVec3 hole{25,4,variant?19:11};
    for(int z=2;z<26;++z)for(int y=2;y<8;++y)for(int x=2;x<26;++x)
        if(IVec3{x,y,z}!=hole)shape.setVoxel(x,y,z,0x400+1+(x+y+z)%3);
    for(int z=2;z<5;++z)for(int y=2;y<6;++y)shape.setVoxel(0,y,z,0xc01);
    shape.setVoxel(manual,0x801);
    shape.setVoxel(opening,0x801);
    return shape;
}
struct Arena {
    World w;
    bool mixed;
    std::array<ToySupportModel,3> models;
    std::uint64_t baseline{},output{};
    explicit Arena(unsigned workers,bool forced_fallback):w(config(workers)),mixed(forced_fallback){
        check(w.addStaticPlane()==0,"wrong plane ID");
        for(unsigned i=0;i<2;++i){
            check(w.addBody(sample(i),{{5.*i,3,0},{}},true)==weak_ids[i],"wrong weak source ID");
            models[i]={weak_ids[i],{anchor},{{manual,1.,9.},{opening,2.,9.}}};
        }
        auto pose=toy_support_pose;pose.position.x=10.;
        check(w.addBody(makeToySupportCells(),pose,true)==3,"wrong held source ID");
        models[2]=toySupportModel(3,13);
        for(unsigned i=0;i<boundary;++i)w.step();
        for(unsigned i=0;i<3;++i){
            const RoundingGuard restore;
            if(mixed&&i==1)
                check(std::fesetround(FE_DOWNWARD)==0&&std::fegetround()==FE_DOWNWARD,"could not force old-field arithmetic fallback");
            check(StaticSplitExperiment::cutWithFieldBuild(w,models[i].source,i<2?manual:toy_support_a,
                  models[i].anchors,builder).empty(),"authored edit released a token");
        }
        check(w.tick()==boundary&&w.bodies().size()==4,"authored setup changed native boundary");
        check(w.body(1).shape->revision()==w.body(2).shape->revision()&&
              w.body(1).map.dimensions()==w.body(2).map.dimensions()&&
              !CollisionFieldReuseTestAccess::exact(*w.body(1).shape,*w.body(2).shape),
              "receiving the wrong old source would not affect this proof");
        // This owner-specific signed witness is far beyond the tiny left
        // edit box and lives in a reusable old field brick in the compatible case.
        constexpr IVec3 far{51,9,23};
        const auto a=CollisionFieldReuseTestAccess::node(*w.body(1).shape,far);
        const auto b=CollisionFieldReuseTestAccess::node(*w.body(2).shape,far);
        check(a&&b&&*a>0&&*b<0,"old source identity witness did not exercise distinct distant field bytes");
        check(CollisionFieldReuseTestAccess::reusableArithmetic(*w.body(1).shape)&&
              CollisionFieldReuseTestAccess::reusableArithmetic(*w.body(2).shape)!=mixed,
              "the known incompatible owner was not independently stamped");
        w.captureBaseline();
        baseline=w.stateHash();
    }
    static WorldConfig config(unsigned workers){
        WorldConfig c;c.gravity={0,-1,0};c.narrowphase_threads=workers;return c;
    }
    static ToySupportFieldSchedule mode(bool reused){
        return reused?ToySupportFieldSchedule::ParallelFieldsWithRetainedReuse:
                      ToySupportFieldSchedule::ParallelFields;
    }
    std::array<ToySupportModel,3> order(bool reverse) const{
        auto ordered=std::array{models[2],models[0],models[1]};
        if(reverse)std::ranges::reverse(ordered);
        return ordered;
    }
    ToySupportBatchStep advance(bool reused,bool reverse){
        const auto old=w.body(3).shape;
        const auto before=w.tick();
        auto step=stepToySupportBatch(w,order(reverse),builder,mode(reused));
        check(before==boundary&&step.source_tick==boundary&&w.tick()==boundary+1&&w.bodies().size()==6&&
              step.physics.geometry_refreshes==4,"not exactly one shared native stock step");
        for(unsigned i=0;i<2;++i){
            const auto& r=step.sources.at(i);
            check(r.source==weak_ids[i]&&r.opened==opening&&r.graph.rooted_reaction==12.&&
                  r.released==std::vector<BodyId>{child_ids[i]}&&
                  w.body(weak_ids[i]).map.solidVoxelCount()==3455&&
                  w.body(child_ids[i]).map.solidVoxelCount()==12&&
                  finite(w.body(child_ids[i]).position)&&w.body(child_ids[i]).linear_velocity.y<0,
                  "shared graph/load/release/pose changed");
        }
        check(step.sources.at(2).source==3&&!step.sources[2].opened&&step.sources[2].released.empty()&&
              w.body(3).shape==old,"healthy source was changed");
        return step;
    }
    void measure(unsigned round,bool record,bool reuse=false){
        w.resetBaseline();
        check(w.stateHash()==baseline,"bench baseline drift");
        const auto own1=w.body(1).shape,own2=w.body(2).shape;
        probe::Work work;
        probe::active=&work;
        const auto start=Clock::now();
        const auto step=advance(reuse,round%2==1);
        const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        probe::active=nullptr;
        if(output==0)output=w.stateHash();
        check(output==w.stateHash(),"paired replay changed native state");
        if(!record)return;
        std::size_t actors=0;
        std::vector<std::thread::id> ids;
        for(const auto& s:work.slots)if(s.thread!=std::thread::id{}&&std::ranges::find(ids,s.thread)==ids.end())ids.push_back(s.thread);
        actors=ids.size();
        if(actors){
            check(actors<=4&&work.slots[0].old_owner==(reuse?own1.get():nullptr)&&
                  work.slots[2].old_owner==(reuse?own2.get():nullptr)&&
                  !work.slots[1].old_owner&&!work.slots[3].old_owner,
                  "an independent job did not get its correct old owner or worker budget");
            check((work.slots[0].copied>0)==reuse&&(work.slots[2].copied>0)==(reuse&&!mixed)&&
                  !work.slots[1].copied&&!work.slots[3].copied,
                  "observed copies do not match single-source fallback");
        }
        std::cout<<round<<','<<(mixed?"mixed":"both")<<','<<(reuse?"reuse":"legacy")<<','<<elapsed<<','<<baseline<<','
                 <<output<<','<<w.body(1).map.stateHash()<<','<<w.body(2).map.stateHash()<<','
                 <<w.body(4).map.stateHash()<<','<<w.body(5).map.stateHash()<<','<<step.physics.geometry_refreshes<<','<<actors;
        for(unsigned i=0;i<4;++i)
            std::cout<<','<<work.slots[i].calls<<','<<work.slots[i].copied<<','<<(work.slots[i].old_owner!=nullptr);
        std::cout<<'\n';
    }
};
void bodiesExact(const Body& a,const Body& b){
    check(a.map.stateHash()==b.map.stateHash()&&a.map.solidVoxels()==b.map.solidVoxels()&&
          a.local_com==b.local_com&&a.mass==b.mass&&a.inv_mass==b.inv_mass&&a.position==b.position&&
          a.orientation==b.orientation&&a.inertia_local.a==b.inertia_local.a&&
          a.inv_inertia_local.a==b.inv_inertia_local.a&&a.linear_velocity==b.linear_velocity&&
          a.angular_velocity==b.angular_velocity&&CollisionFieldReuseTestAccess::exact(*a.shape,*b.shape),
          "native packed mask, field/certificate, pose or mass differs");
}
std::vector<std::uint64_t> correctness(bool mixed,unsigned workers){
    Arena a(workers,mixed),b(workers,mixed);
    check(a.baseline==b.baseline,"mixed/eligible world baseline identity changed");
    std::vector<std::uint64_t> tape;
    for(unsigned pass=0;pass<2;++pass){
        a.w.resetBaseline();b.w.resetBaseline();
        check(a.w.stateHash()==a.baseline&&b.w.stateHash()==b.baseline,"two-source rollback cannot restore the shared boundary");
        const auto old=a.advance(false,pass==0);const auto reuse=b.advance(true,pass==1);
        check(old.sources==reuse.sources&&a.w.stateHash()==b.w.stateHash(),"one shared boundary/canonical support report changed");
        for(BodyId i=1;i<=5;++i)bodiesExact(a.w.body(i),b.w.body(i));
        for(unsigned step=0;step<=24;++step){
            const auto h=a.w.stateHash();
            check(h==b.w.stateHash(),"mixed-source native physics replay changed");
            if(pass)check(h==tape.at(step),"rollback/reversal diverged");
            else tape.push_back(h);
            if(step<24){a.w.step();b.w.step();}
        }
    }

    // Delay rejection until the actual stock tick, after both valid native
    // cuts and independently prepared fields were applied inside the stage.
    b.w.resetBaseline();
    b.w.scheduleImpulse(boundary,0,{},{});
    const auto hash=b.w.stateHash();const auto count=b.w.bodies().size();
    std::array<const CollisionShape*,4> identity{};
    for(unsigned i=0;i<count;++i)identity.at(i)=b.w.body(i).shape.get();
    std::string diagnostic;
    try{(void)b.advance(true,true);}catch(const std::exception& e){diagnostic=e.what();}
    check(diagnostic=="cannot apply impulse to static body"&&b.w.stateHash()==hash&&
          b.w.tick()==boundary&&b.w.bodies().size()==count,"late batch failure was not atomic");
    for(unsigned i=0;i<count;++i)
        check(identity[i]==b.w.body(i).shape.get(),"late batch failure replaced original field ownership");
    b.w.resetBaseline();
    check(b.w.stateHash()==b.baseline,"rollback after late failure did not restore the baseline");
    (void)b.advance(true,false);
    check(b.w.stateHash()==tape[0],"recovery retry was not exact");
    std::cout<<(mixed?"mixed":"both")<<" workers="<<workers<<" boundary_hash="<<tape.front()
             <<" tail_hash="<<tape.back()<<" shared step, fields, rollback, late rejection and retry exact\n";
    return tape;
}
int main(int argc,char** argv){
    if(argc==2&&std::string_view(argv[1])=="verify"){
        for(bool mixed:{false,true})check(correctness(mixed,1)==correctness(mixed,4),"one/four worker tapes diverged");
        return 0;
    }
    const unsigned rounds=argc>1?std::stoul(argv[1]):12;
    std::cout<<"round,fixture,policy,batch_ns,pre_hash,end_hash,source1,source2,child4,child5,stock_substeps,workers"
        ",r1_calls,r1_copy,r1_old,c4_calls,c4_copy,c4_old,r2_calls,r2_copy,r2_old,c5_calls,c5_copy,c5_old\n";
    for(bool mixed:{false,true}){
        Arena a(4,mixed);
        for(unsigned i=0;i<rounds+2;++i){
            const bool first=i%2;
            a.measure(i>=2?i-2:0,i>=2,first);
            a.measure(i>=2?i-2:0,i>=2,!first);
        }
    }
}
