#include "voxics/lab/live_split.hpp"
#include "voxics/lab/fragments.hpp"
#include "voxics/lab/support_graph.hpp"
#include "voxics/narrowphase_executor.hpp"

#include <algorithm>
#include <cfenv>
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
    auto cut=prepare(world,{source,voxel,anchors});
    cut.retained_shape=std::make_shared<CollisionShape>(cut.retained,field_build);

    // Copy for failure atomicity, as in the original one-source path.
    World staged = world;
    auto children=applyPrepared(staged,std::move(cut),field_build);
    static_assert(std::is_nothrow_move_assignable_v<World>);
    world = std::move(staged);
    return children;
}
StaticSplitExperiment::PreparedCut StaticSplitExperiment::prepare(const World& world,const CutRequest& request) {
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
    auto fragments = prepareFragments(retained, anchors, pose);
    if (std::count_if(fragments.begin(), fragments.end(), [](const auto& f) {
            return f.anchored_cells != 0;
        }) != 1)
        throw std::invalid_argument("split lab needs exactly one retained island");
    for (const auto& f : fragments) if (!f.anchored_cells)
        for (auto c : f.map.solidVoxels()) retained.setVoxel(c + f.source_grid_offset, 0);

    const auto mass = retained.massProperties();
    return {source,std::move(retained),mass,pose,std::move(fragments),{},{}};
}
std::vector<BodyId> StaticSplitExperiment::applyPrepared(World& staged,PreparedCut cut,
                                                       CollisionFieldBuild field_build) {
    auto& [source,retained,mass,pose,fragments,shape,child_shapes]=cut;
    staged.wakeIsland(source); // Wake old contact neighbors before dropping stale links.
    const auto touches = [source](const auto& key) { return key.a == source || key.b == source; };
    std::erase_if(staged.cache_, [&](const auto& row) { return touches(row.first); });
    std::erase_if(staged.links_, touches);
    auto& b = staged.mutableBody(source);
    b.map = std::move(retained);
    b.shape = std::move(shape);
    b.local_com = mass.center;
    b.position = pose.apply(mass.center);
    b.mass = mass.mass;
    b.inertia_local = mass.inertia;

    std::vector<BodyId> children;
    children.reserve(fragments.size() - 1);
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
std::vector<std::vector<BodyId>> StaticSplitExperiment::prepareFieldsAndApply(
        World& staged,std::span<const CutRequest> requests,CollisionFieldBuild field_build) {
    constexpr std::size_t max_fragments_per_cut=6; // one original face-connected island, one removed cell
    std::vector<PreparedCut> cuts;
    cuts.reserve(requests.size());
    for(const auto& request:requests) {
        auto cut=prepare(staged,request);
        if(cut.fragments.size()>max_fragments_per_cut)
            throw std::logic_error("independent field preparation exceeds one-cell fragment bound");
        cut.child_shapes.resize(cut.fragments.size());
        cuts.push_back(std::move(cut));
    }
    struct FieldJob {
        const BrickMap* map;
        std::shared_ptr<const CollisionShape>* output;
    };
    std::array<FieldJob,max_fragments_per_cut*max_toy_support_batch_sources> jobs{};
    std::size_t job_count=0;
    for(auto& cut:cuts) {
        jobs.at(job_count++)={&cut.retained,&cut.retained_shape};
        for(std::size_t i=0;i<cut.fragments.size();++i)
            if(!cut.fragments[i].anchored_cells)
                jobs.at(job_count++)={&cut.fragments[i].map,&cut.child_shapes[i]};
    }
    const auto build=[&](std::size_t i) {
        const auto& slot=jobs[i];
        *slot.output=std::make_shared<CollisionShape>(*slot.map,field_build);
    };
    // Each map (including its lazy surface cache) and result slot has a
    // unique owner. Workers never access the World or invoke this executor.
    if(staged.narrowphase_executor_&&job_count>1) {
        std::fenv_t caller_env{};
        if(std::fegetenv(&caller_env)!=0)throw std::runtime_error("cannot capture field build floating environment");
        const auto caller=std::this_thread::get_id();
        staged.narrowphase_executor_->parallelFor(job_count,[&](std::size_t i) {
            if(std::this_thread::get_id()==caller) {
                build(i);
                return;
            }
            struct RestoreEnvironment {
                std::fenv_t saved;
                ~RestoreEnvironment(){std::fesetenv(&saved);}
            };
            std::fenv_t prior{};
            if(std::fegetenv(&prior)!=0)throw std::runtime_error("cannot capture worker floating environment");
            const RestoreEnvironment restore{prior};
            if(std::fesetenv(&caller_env)!=0)throw std::runtime_error("cannot use caller field build floating environment");
            build(i);
        });
    }else{
        for(std::size_t i=0;i<job_count;++i)build(i);
    }

    std::vector<std::vector<BodyId>> children;
    children.reserve(cuts.size());
    for(auto& cut:cuts)children.push_back(applyPrepared(staged,std::move(cut),field_build));
    return children;
}
} // namespace voxics::lab
