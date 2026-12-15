#include "voxics/lab/live_split.hpp"
#include "voxics/lab/fragments.hpp"
#include "voxics/lab/support_graph.hpp"
#include "voxics/narrowphase_executor.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace voxics::lab {
struct StaticSplitExperiment::PreparedCut {
    BodyId source;
    BrickMap retained;
    MassProperties mass;
    Transform pose;
    std::vector<PreparedFragment> fragments;
    std::shared_ptr<const CollisionShape> retained_shape;
    std::vector<std::shared_ptr<const CollisionShape>> child_shapes;
    IVec3 first_removed,last_removed;
};

bool StaticSplitExperiment::hasQueuedSourceEvents(const World& world, BodyId source) {
    return std::any_of(world.events_.begin(),world.events_.end(),[&](const auto& event){return event.id==source;});
}
std::vector<BodyId> StaticSplitExperiment::cut(World& world, BodyId source,
        IVec3 voxel, std::span<const IVec3> anchors) {
    return cutWithFieldBuild(world,source,voxel,anchors,CollisionFieldBuild::Reference);
}
std::vector<BodyId> StaticSplitExperiment::cutWithFieldBuild(World& world,BodyId source,IVec3 voxel,
        std::span<const IVec3> anchors,CollisionFieldBuild field_build) {
    return cutTransaction(world,{source,voxel,anchors},field_build,false);
}
std::vector<BodyId> StaticSplitExperiment::cutWithoutRetainedFragmentMap(World& world,BodyId source,IVec3 voxel,
        std::span<const IVec3> anchors,CollisionFieldBuild field_build) {
    return cutTransaction(world,{source,voxel,anchors},field_build,true);
}
std::vector<BodyId> StaticSplitExperiment::cutWithRetainedFieldReuse(World& world,BodyId source,IVec3 voxel,
        std::span<const IVec3> anchors,CollisionFieldBuild field_build) {
    return cutTransaction(world,{source,voxel,anchors},field_build,false,true);
}
std::vector<BodyId> StaticSplitExperiment::cutTransaction(World& world,const CutRequest& request,
        CollisionFieldBuild field_build,bool omit_anchor_map,bool reuse_retained) {
    auto cut=prepare(world,request,omit_anchor_map,reuse_retained);
    const auto before=reuse_retained?currentField(world.body(cut.source)):nullptr;
    cut.retained_shape=buildCutField(cut.retained,field_build,before.get(),cut.first_removed,cut.last_removed);

    // Copy for failure atomicity, as in the original one-source path.
    World staged = world;
    auto children=applyPrepared(staged,std::move(cut),field_build);
    static_assert(std::is_nothrow_move_assignable_v<World>);
    world = std::move(staged);
    return children;
}
std::vector<BodyId> StaticSplitExperiment::detach(World& world,BodyId source,
        std::span<const std::vector<IVec3>> pieces,std::span<const IVec3> anchors) {
    const auto& parent=world.body(source);
    if (parent.kind != BodyKind::Voxel || !parent.is_static)
        throw std::invalid_argument("structural release needs a static voxel parent");
    const auto& map=parent.map;
    if (anchors.empty() || std::any_of(anchors.begin(),anchors.end(),[&](IVec3 a) {
            return !map.inBounds(a) || !map.occupied(a);
        }))
        throw std::invalid_argument("structural release needs occupied anchors");
    if (hasQueuedSourceEvents(world,source))
        throw std::invalid_argument("queued source edits must be resolved before release");
    if (pieces.empty()) return {};
    const IVec3 dims=map.dimensions();
    const auto key=[&](IVec3 p) {
        return (static_cast<std::size_t>(p.z)*static_cast<std::size_t>(dims.y)+static_cast<std::size_t>(p.y))
               *static_cast<std::size_t>(dims.x)+static_cast<std::size_t>(p.x);
    };
    // 0: not listed, k: piece k-1. Anchors are marked so that a piece
    // containing one is rejected.
    std::vector<std::uint32_t> owner(static_cast<std::size_t>(dims.x)*dims.y*dims.z,0);
    constexpr std::uint32_t anchor_mark=std::numeric_limits<std::uint32_t>::max();
    for (auto a:anchors) owner[key(a)]=anchor_mark;
    IVec3 first=pieces.front().empty()?IVec3{}:pieces.front().front(),last=first;
    for (std::size_t k=0;k<pieces.size();++k) {
        if (pieces[k].empty()) throw std::invalid_argument("structural release piece is empty");
        for (auto p:pieces[k]) {
            if (!map.inBounds(p) || !map.occupied(p))
                throw std::invalid_argument("structural release piece holds an unoccupied voxel");
            auto& o=owner[key(p)];
            if (o==anchor_mark) throw std::invalid_argument("structural release piece holds an anchor");
            if (o) throw std::invalid_argument("structural release pieces overlap");
            o=static_cast<std::uint32_t>(k+1);
            for (int a=0;a<3;++a) {first[a]=std::min(first[a],p[a]);last[a]=std::max(last[a],p[a]);}
        }
    }
    const auto pose=parent.gridTransform();
    BrickMap retained=map; // Preserve the parent's rollback journal and revision.
    std::vector<PreparedFragment> fragments;
    fragments.reserve(pieces.size());
    for (std::size_t k=0;k<pieces.size();++k) {
        BrickMap only=map;
        for (auto p:map.solidVoxels()) if (owner[key(p)]!=k+1) only.setVoxel(p,0);
        auto made=prepareFragments(only,{},pose);
        if (made.size()!=1 || made.front().anchored_cells)
            throw std::invalid_argument("structural release piece is not one face-connected island");
        fragments.push_back(std::move(made.front()));
    }
    for (const auto& piece:pieces) for (auto p:piece) retained.setVoxel(p,0);
    if (retained.solidVoxelCount()==0) throw std::invalid_argument("structural release leaves no retained voxel");
    const auto mass=retained.massProperties();
    PreparedCut cut{source,std::move(retained),mass,pose,std::move(fragments),{},{},first,last};
    cut.retained_shape=buildCutField(cut.retained,CollisionFieldBuild::Reference,nullptr,first,last);
    World staged=world;
    auto children=applyPrepared(staged,std::move(cut),CollisionFieldBuild::Reference);
    world=std::move(staged);
    return children;
}
StaticSplitExperiment::PreparedCut StaticSplitExperiment::prepare(const World& world,const CutRequest& request,
                                                                  bool omit_anchor_map,bool record_removals) {
    const auto& [source,voxel,anchors]=request;
    const auto& parent = world.body(source);
    if (parent.kind != BodyKind::Voxel || !parent.is_static)
        throw std::invalid_argument("split lab needs a static voxel parent");
    if (!parent.map.inBounds(voxel) || !parent.map.occupied(voxel))
        throw std::invalid_argument("split lab needs an occupied cut cell");
    if (anchors.empty() || std::any_of(anchors.begin(), anchors.end(), [&](IVec3 a) {
            return a == voxel || !parent.map.inBounds(a) || !parent.map.occupied(a);
        }))
        throw std::invalid_argument("split lab needs occupied, uncut anchors");
    if (hasQueuedSourceEvents(world,source))
        throw std::invalid_argument("queued source edits must be resolved before split");
    if (analyzeConnectivity(parent.map).islands.size() != 1)
        throw std::invalid_argument("split lab needs one initial island");

    const auto pose = parent.gridTransform();
    BrickMap retained = parent.map; // Preserve the parent's rollback journal and revision.
    retained.setVoxel(voxel, 0);
    std::vector<PreparedFragment> fragments;
    std::size_t anchored_islands=0;
    if(omit_anchor_map) {
        auto plan=detail::prepareDetachedAndValidateRetained(retained,anchors,pose);
        anchored_islands=plan.anchored_islands;
        fragments=std::move(plan.fragments);
    } else {
        fragments=prepareFragments(retained,anchors,pose);
        anchored_islands=static_cast<std::size_t>(std::ranges::count_if(fragments,[](const auto& f) {
            return f.anchored_cells!=0;
        }));
    }
    if(anchored_islands!=1)throw std::invalid_argument("split lab needs exactly one retained island");
    IVec3 first_removed=voxel,last_removed=voxel;
    for (const auto& f : fragments) if (!f.anchored_cells)
        for (auto c : f.map.solidVoxels()) {
            const auto at=c+f.source_grid_offset;
            retained.setVoxel(at,0);
            if(record_removals)for(unsigned a=0;a<3;++a) {
                first_removed[a]=std::min(first_removed[a],at[a]);
                last_removed[a]=std::max(last_removed[a],at[a]);
            }
        }

    const auto mass = retained.massProperties();
    return {source,std::move(retained),mass,pose,std::move(fragments),{},{},first_removed,last_removed};
}
std::vector<BodyId> StaticSplitExperiment::applyPrepared(World& staged,PreparedCut cut,
                                                       CollisionFieldBuild field_build) {
    auto& [source,retained,mass,pose,fragments,shape,child_shapes,first_removed,last_removed]=cut;
    staged.wakeIsland(source); // Wake old contact neighbors before dropping stale links.
    const auto touches = [source](const auto& key) { return key.a == source || key.b == source; };
    std::erase_if(staged.cache_, [&](const auto& row) { return touches(row.first); });
    staged.floor_epochs_.erase(source);
    std::erase_if(staged.links_, touches);
    auto& b = staged.mutableBody(source);
    b.map = std::move(retained);
    b.shape = std::move(shape);
    b.local_com = mass.center;
    b.position = pose.apply(mass.center);
    b.mass = mass.mass;
    b.inertia_local = mass.inertia;

    std::vector<BodyId> children;
    children.reserve(static_cast<std::size_t>(std::ranges::count_if(fragments,[](const auto& f) {
        return f.anchored_cells==0;
    })));
    for (std::size_t i=0;i<fragments.size();++i) {
        auto& f=fragments[i];
        if (f.anchored_cells)continue;
        children.push_back(staged.addBodyWithFieldBuild(std::move(f.map),f.grid_to_world,false,
                             f.center_velocity,f.angular_velocity,field_build,
                             child_shapes.empty()?nullptr:std::move(child_shapes[i])));
    }
    staged.validateFinite();
    return children;
}
std::shared_ptr<const CollisionShape> StaticSplitExperiment::currentField(const Body& source) {
    return source.shape&&source.shape->revision()==source.map.revision()?source.shape:nullptr;
}
std::shared_ptr<const CollisionShape> StaticSplitExperiment::buildCutField(const BrickMap& map,
        CollisionFieldBuild field_build,const CollisionShape* before,IVec3 first_removed,IVec3 last_removed) {
    if(!before)return std::make_shared<CollisionShape>(map,field_build);
    const CollisionShape::RetainedFieldSource input{*before,first_removed,last_removed};
    return std::shared_ptr<const CollisionShape>(new CollisionShape(map,field_build,input));
}

std::vector<std::vector<BodyId>> StaticSplitExperiment::prepareFieldsAndApply(
        World& staged,std::span<const CutRequest> requests,CollisionFieldBuild field_build,ToySupportFieldSchedule schedule) {
    const bool prefer_nodes=schedule==ToySupportFieldSchedule::ParallelNodesForSingleRelease;
    const bool reuse_retained=schedule==ToySupportFieldSchedule::ParallelFieldsWithRetainedReuse;
    constexpr std::size_t max_fragments_per_cut=6; // one original face-connected island, one removed cell
    std::vector<PreparedCut> cuts;
    cuts.reserve(requests.size());
    for(const auto& request:requests) {
        auto cut=prepare(staged,request,false,reuse_retained);
        if(cut.fragments.size()>max_fragments_per_cut)
            throw std::logic_error("independent field preparation exceeds one-cell fragment bound");
        cut.child_shapes.resize(cut.fragments.size());
        cuts.push_back(std::move(cut));
    }
    struct FieldJob {
        const BrickMap* map;
        std::shared_ptr<const CollisionShape>* output;
        std::shared_ptr<const CollisionShape> before{};
        IVec3 first_removed{},last_removed{};
    };
    std::array<FieldJob,max_fragments_per_cut*max_toy_support_batch_sources> jobs{};
    std::size_t job_count=0;
    for(auto& cut:cuts) {
        // Bind the exact pre-step source by native ID, not by execution
        // order, geometry similarity or a shared cache. This reference pins
        // an immutable old field until every prepared job has drained.
        auto before=reuse_retained?currentField(staged.body(cut.source)):nullptr;
        jobs.at(job_count++)={&cut.retained,&cut.retained_shape,std::move(before),
                             cut.first_removed,cut.last_removed};
        for(std::size_t i=0;i<cut.fragments.size();++i)
            if(!cut.fragments[i].anchored_cells)
                jobs.at(job_count++)={&cut.fragments[i].map,&cut.child_shapes[i]};
    }
    const auto build=[&](std::size_t i) {
        const auto& slot=jobs[i];
        *slot.output=buildCutField(*slot.map,field_build,slot.before.get(),slot.first_removed,slot.last_removed);
    };
    // Each map (including its lazy surface cache) and result slot has a
    // unique owner. Workers never access the World or invoke this executor.
    if(prefer_nodes&&staged.narrowphase_executor_&&job_count==2) {
        // The submitter builds each shape to completion, with workers only
        // in the independent node phase. Never nest inside a shape job.
        for(std::size_t i=0;i<job_count;++i) {
            const auto& slot=jobs[i];
            *slot.output=std::shared_ptr<const CollisionShape>(
                new CollisionShape(*slot.map,field_build,*staged.narrowphase_executor_));
        }
    }else if(staged.narrowphase_executor_&&job_count>1) {
        staged.narrowphase_executor_->parallelFieldJobs(job_count,build);
    }else{
        for(std::size_t i=0;i<job_count;++i)build(i);
    }

    std::vector<std::vector<BodyId>> children;
    children.reserve(cuts.size());
    for(auto& cut:cuts)children.push_back(applyPrepared(staged,std::move(cut),field_build));
    return children;
}
} // namespace voxics::lab
