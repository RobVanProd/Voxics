#pragma once

#include "voxics/lab/live_split.hpp"
#include "voxics/lab/toy_support_fixture.hpp"

#include <algorithm>
#include <array>
#include <cfenv>
#include <stdexcept>

namespace voxics::lab::batch_checkpoint {
inline constexpr auto builder=CollisionFieldBuild::ReuseHalosAndTreeBounds;
inline constexpr unsigned boundary=20;
inline constexpr std::array<BodyId,2> weak_ids{1,2},child_ids{4,5};
inline constexpr IVec3 anchor{2,3,3},manual{1,3,3},opening{1,4,4};

struct AuthoredCut {
    BodyId source{};
    IVec3 cell;
    std::uint64_t before{},after{};
};

namespace detail {
inline void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
struct RoundingGuard {
    int before=std::fegetround();
    ~RoundingGuard(){std::fesetround(before);}
};

inline BrickMap sample(unsigned variant){
    BrickMap shape({26,8,26},.125,{{0},{128},{256},{384}});
    const IVec3 hole{25,4,variant?19:11};
    for(int z=2;z<26;++z)for(int y=2;y<8;++y)for(int x=2;x<26;++x)
        if(IVec3{x,y,z}!=hole)shape.setVoxel(x,y,z,0x400+1+(x+y+z)%3);
    for(int z=2;z<5;++z)for(int y=2;y<6;++y)shape.setVoxel(0,y,z,0xc01);
    shape.setVoxel(manual,0x801);
    shape.setVoxel(opening,0x801);
    return shape;
}
inline WorldConfig config(unsigned workers,bool research_floor_support){
    WorldConfig c;c.gravity={0,-1,0};c.narrowphase_threads=workers;c.research_floor_support=research_floor_support;return c;
}
} // namespace detail

enum class Layout : std::uint8_t { Slabs, Compact };

// The existing published slab benchmark or the already verified compact
// same-boundary toy. Both run the same stock World and support batch.
struct Fixture {
    World w;
    bool mixed;
    Layout layout;
    std::array<ToySupportModel,3> models;
    std::array<AuthoredCut,3> authored;
    std::uint64_t baseline{};

    explicit Fixture(unsigned workers,bool forced_fallback,Layout selected=Layout::Slabs,
                     bool research_floor_support=false)
        :w(detail::config(workers,research_floor_support)),mixed(forced_fallback),layout(selected) {
        using detail::require;
        require(w.addStaticPlane()==0,"wrong plane ID");
        for(unsigned i=0;i<2;++i){
            if(layout==Layout::Slabs) {
                require(w.addBody(detail::sample(i),{{5.*i,3,0},{}},true)==weak_ids[i],"wrong weak source ID");
                models[i]={weak_ids[i],{anchor},{{manual,1.,9.},{opening,2.,9.}}};
            }else{
                auto pose=toy_support_pose;pose.position.x=4.*i;
                require(w.addBody(makeToySupportCells(),pose,true)==weak_ids[i],"wrong compact source ID");
                models[i]=toySupportModel(weak_ids[i],9);
            }
        }
        auto pose=toy_support_pose;pose.position.x=layout==Layout::Slabs?10.:8.;
        require(w.addBody(makeToySupportCells(),pose,true)==3,"wrong held source ID");
        models[2]=toySupportModel(3,13);
        for(unsigned i=0;i<boundary;++i)w.step();
        for(unsigned i=0;i<3;++i){
            const detail::RoundingGuard restore;
            if(mixed&&i==1)
                require(std::fesetround(FE_DOWNWARD)==0&&std::fegetround()==FE_DOWNWARD,"could not force old-field arithmetic fallback");
            const auto cell=i<2&&layout==Layout::Slabs?manual:toy_support_a;
            const auto previous=w.stateHash();
            require(StaticSplitExperiment::cutWithFieldBuild(w,models[i].source,cell,models[i].anchors,builder).empty(),
                   "authored edit released a token");
            authored[i]={models[i].source,cell,previous,w.stateHash()};
        }
        require(w.tick()==boundary&&w.bodies().size()==4,"authored setup changed native boundary");
        w.captureBaseline();
        baseline=w.stateHash();
    }

    ToySupportBatchStep advance(ToySupportFieldSchedule schedule,bool reverse){
        using detail::require;
        auto ordered=std::array{models[2],models[0],models[1]};
        if(reverse)std::ranges::reverse(ordered);
        const auto old=w.body(3).shape;
        const auto before=w.tick();
        auto step=stepToySupportBatch(w,ordered,builder,schedule);
        require(before==boundary&&step.source_tick==boundary&&w.tick()==boundary+1&&w.bodies().size()==6&&
                step.physics.geometry_refreshes==4,"not exactly one shared native stock step");
        for(unsigned i=0;i<2;++i){
            const auto& r=step.sources.at(i);
            const auto expected_open=layout==Layout::Slabs?opening:toy_support_b;
            const unsigned retained_count=layout==Layout::Slabs?3455:8;
            require(r.source==weak_ids[i]&&r.opened==expected_open&&r.graph.rooted_reaction==12.&&
                    r.released==std::vector<BodyId>{child_ids[i]}&&w.body(weak_ids[i]).map.solidVoxelCount()==retained_count&&
                    w.body(child_ids[i]).map.solidVoxelCount()==12&&finite(w.body(child_ids[i]).position)&&
                    w.body(child_ids[i]).linear_velocity.y<0,"shared graph/load/release/pose changed");
        }
        require(step.sources.at(2).source==3&&!step.sources[2].opened&&step.sources[2].released.empty()&&
                w.body(3).shape==old,"healthy source was changed");
        return step;
    }
};
} // namespace voxics::lab::batch_checkpoint
