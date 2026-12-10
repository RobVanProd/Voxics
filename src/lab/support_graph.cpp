#include "voxics/lab/support_graph.hpp"
#include "voxics/lab/connectivity.hpp"
#include "voxics/lab/gravity_links.hpp"
#include "voxics/lab/live_split.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cfenv>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

namespace voxics::lab {
namespace {
bool canonical(IVec3 a,IVec3 b){return std::tie(a.z,a.y,a.x)<std::tie(b.z,b.y,b.x);}
struct Less {bool operator()(IVec3 a,IVec3 b) const{return canonical(a,b);}};
constexpr std::array faces{IVec3{-1,0,0},IVec3{1,0,0},IVec3{0,-1,0},IVec3{0,1,0},IVec3{0,0,-1},IVec3{0,0,1}};
constexpr auto fixed=std::numeric_limits<std::size_t>::max();

void validate(const Body& b,const ToySupportModel& m) {
    if(b.kind!=BodyKind::Voxel||!b.is_static)throw std::invalid_argument("toy support graph needs a static voxel source");
    const auto d=b.map.dimensions();
    if(d.x>64||d.y>64||d.z>64||b.map.solidVoxelCount()>4096||
       m.anchors.empty()||m.anchors.size()>32||m.sockets.empty()||m.sockets.size()>32)
        throw std::invalid_argument("toy support graph needs explicit metadata within its compact bounds");
    for(auto a:m.anchors)if(!b.map.occupied(a))throw std::invalid_argument("toy support anchor must be occupied");
    if(analyzeConnectivity(b.map).islands.size()!=1)
        throw std::invalid_argument("toy support source must already be a single native connected body");
}

// Bounded reduced symmetric positive definite graph system (root values 0).
// Fixed assembly and elimination order make this arithmetic deterministic.
void solve(ToySupportGraph& graph) {
    auto& nodes=graph.nodes;
    std::vector<std::size_t> free_index(nodes.size(),fixed);
    std::size_t n=0;
    for(std::size_t i=0;i<nodes.size();++i)if(!nodes[i].rooted)free_index[i]=n++;
    std::vector<double> matrix(n*n),rhs(n);
    for(std::size_t i=0;i<nodes.size();++i)if(free_index[i]!=fixed)rhs[free_index[i]]=nodes[i].applied_load;
    for(const auto& link:graph.links) {
        const auto a=free_index[link.a],b=free_index[link.b];
        if(a!=fixed)matrix[a*n+a]+=link.stiffness;
        if(b!=fixed)matrix[b*n+b]+=link.stiffness;
        if(a!=fixed&&b!=fixed){
            matrix[a*n+b]-=link.stiffness;
            matrix[b*n+a]-=link.stiffness;
        }
    }
    for(std::size_t i=0;i<n;++i) {
        const double pivot=matrix[i*n+i];
        if(!(pivot>0)||!std::isfinite(pivot))throw std::domain_error("toy graph is unrooted or numerically invalid");
        for(std::size_t j=i+1;j<n;++j) {
            const double factor=matrix[j*n+i]/pivot;
            if(factor==0)continue;
            for(std::size_t k=i+1;k<n;++k)matrix[j*n+k]-=factor*matrix[i*n+k];
            rhs[j]-=factor*rhs[i];
        }
    }
    for(std::size_t i=n;i-- > 0;) {
        for(std::size_t j=i+1;j<n;++j)rhs[i]-=matrix[i*n+j]*rhs[j];
        rhs[i]/=matrix[i*n+i];
        if(!std::isfinite(rhs[i]))throw std::domain_error("nonfinite toy graph potential");
    }
    for(std::size_t i=0;i<nodes.size();++i)if(free_index[i]!=fixed)nodes[i].potential=rhs[free_index[i]];

    // Check equilibrium using the derived link flows, not eliminated rows.
    std::vector<double> net(nodes.size());
    for(auto& l:graph.links){
        l.signed_load=l.stiffness*(nodes[l.a].potential-nodes[l.b].potential);
        if(!std::isfinite(l.signed_load)||!std::isfinite(std::abs(l.signed_load)/l.capacity))
            throw std::domain_error("nonfinite toy link load or utilization");
        net[l.a]+=l.signed_load;
        net[l.b]-=l.signed_load;
    }
    double global_load=0;
    for(std::size_t i=0;i<nodes.size();++i){
        if(nodes[i].rooted)graph.rooted_reaction-=net[i];
        else {
            global_load+=nodes[i].applied_load;
            const double residual=std::abs(net[i]-nodes[i].applied_load);
            if(!std::isfinite(residual))throw std::domain_error("nonfinite toy support residual");
            graph.max_balance_residual=std::max(graph.max_balance_residual,residual);
        }
    }
    if(!std::isfinite(global_load)||!std::isfinite(graph.rooted_reaction))
        throw std::domain_error("nonfinite aggregate toy support load");
    if(graph.max_balance_residual>1e-9*std::max(1.,global_load)||
       std::abs(graph.rooted_reaction-global_load)>1e-9*std::max(1.,global_load))
        throw std::domain_error("toy support equilibrium did not conserve load");
}
} // namespace

ToySupportGraph inspectToySupportGraph(const World& world,const ToySupportModel& model) {
    const auto& b=world.body(model.source);
    validate(b,model);
    const Vec3 g=inverseRotate(b.orientation,world.config().gravity);
    const double tol=std::abs(g.y)*1e-12;
    if(!finite(g)||g.y>0||std::abs(g.x)>tol||std::abs(g.z)>tol)
        throw std::invalid_argument("toy scalar support accepts only local downward or zero gravity");
    const double gravity=g.y==0?0:-g.y;
    auto sockets=model.sockets;
    std::sort(sockets.begin(),sockets.end(),[](const auto& a,const auto& b){return canonical(a.voxel,b.voxel);});
    BrickMap islands=b.map;
    std::vector<ToySupportSocket> active;
    for(std::size_t i=0;i<sockets.size();++i){
        const auto& s=sockets[i];
        if((i&&sockets[i-1].voxel==s.voxel)||!b.map.inBounds(s.voxel)||
           !(s.stiffness>=.0625&&s.stiffness<=16)||!std::isfinite(s.stiffness)||
           !(s.capacity>0)||!std::isfinite(s.capacity))
            throw std::invalid_argument("invalid or unsupported toy support metadata");
        if(!b.map.occupied(s.voxel))continue;
        if(std::ranges::find(model.anchors,s.voxel)!=model.anchors.end())
            throw std::invalid_argument("a rooted voxel cannot be a toy socket");
        islands.setVoxel(s.voxel,0);
        active.push_back(s);
    }
    const auto topology=analyzeConnectivity(islands,model.anchors);
    if(topology.islands.empty()||topology.islands.size()>33)
        throw std::invalid_argument("toy support graph exceeds its node bounds");
    ToySupportGraph graph;
    std::map<IVec3,std::size_t,Less> owners;
    for(const auto& island:topology.islands) {
        const auto id=graph.nodes.size();
        ToySupportNode node;
        node.cells=island.cells.size();node.rooted=island.anchored();
        for(auto p:island.cells) {
            owners.emplace(p,id);
            const auto material=static_cast<std::uint16_t>(b.map.voxel(p)&BrickMap::material_mask);
            node.mass_units+=b.map.material(material).density/toy_link_density_unit;
        }
        node.applied_load=node.rooted?0:node.mass_units*gravity;
        if(!(node.mass_units>0)||!std::isfinite(node.mass_units)||!std::isfinite(node.applied_load))
            throw std::domain_error("nonfinite toy graph mass/load");
        graph.nodes.push_back(node);
    }
    for(const auto& s:active){
        std::array<std::size_t,2> endpoints{};
        std::size_t count=0;
        for(auto delta:faces){
            const auto p=s.voxel+delta;
            if(!b.map.occupied(p))continue;
            const auto owner=owners.find(p);
            if(owner==owners.end()||count==2)
                throw std::invalid_argument("toy sockets must have exactly two non-socket face neighbors");
            endpoints[count++]=owner->second;
        }
        if(count!=2||endpoints[0]==endpoints[1])
            throw std::invalid_argument("toy socket needs two distinct islands; rigid bypass is unsupported");
        graph.links.push_back({s.voxel,endpoints[0],endpoints[1],s.stiffness,s.capacity,0});
    }
    solve(graph);
    return graph;
}

namespace {
std::optional<IVec3> chooseOpening(const ToySupportGraph& graph) {
    const ToySupportReading* choice=nullptr;
    for(const auto& p:graph.links)
        if(std::abs(p.signed_load)>p.capacity&&
           (!choice||std::abs(p.signed_load)/p.capacity>std::abs(choice->signed_load)/choice->capacity))
            choice=&p;
    return choice?std::optional{choice->voxel}:std::nullopt;
}
ToySupportStep advance(World& world,const ToySupportModel& model,ToySupportGraph graph) {
    ToySupportStep s;
    s.source_tick=world.tick();
    s.graph=std::move(graph);
    s.opened=chooseOpening(s.graph);
    if(s.opened)s.released=StaticSplitExperiment::cut(world,model.source,*s.opened,model.anchors);
    s.physics=world.step();
    return s;
}

std::array<std::uint64_t,7> frameBits(Quat q,Vec3 g) {
    const auto as_bits=[](double x){return std::bit_cast<std::uint64_t>(x);};
    return {as_bits(q.w),as_bits(q.x),as_bits(q.y),as_bits(q.z),as_bits(g.x),as_bits(g.y),as_bits(g.z)};
}
} // namespace

ToySupportStep stepToySupportGraph(World& world,const ToySupportModel& model) {
    return advance(world,model,inspectToySupportGraph(world,model));
}

ToySupportBatchStep stepToySupportBatch(World& world,std::span<const ToySupportModel> models) {
    return stepToySupportBatch(world,models,CollisionFieldBuild::Reference);
}
ToySupportBatchStep stepToySupportBatch(World& world,std::span<const ToySupportModel> models,
                                      CollisionFieldBuild field_build) {
    return stepToySupportBatch(world,models,field_build,ToySupportFieldSchedule::Serial);
}
ToySupportBatchStep stepToySupportBatch(World& world,std::span<const ToySupportModel> models,
                                      CollisionFieldBuild field_build,ToySupportFieldSchedule schedule) {
    const bool prefer_nodes=schedule==ToySupportFieldSchedule::ParallelNodesForSingleRelease;
    if(schedule!=ToySupportFieldSchedule::Serial&&schedule!=ToySupportFieldSchedule::ParallelFields&&
       schedule!=ToySupportFieldSchedule::ParallelFieldsWithRetainedReuse&&!prefer_nodes)
        throw std::invalid_argument("unsupported toy support field schedule");
    if(prefer_nodes&&field_build!=CollisionFieldBuild::ReuseHalosAndTreeBounds)
        throw std::invalid_argument("independent collision nodes require exact halo and tree-bound reuse");
    if(field_build!=CollisionFieldBuild::Reference&&field_build!=CollisionFieldBuild::ReuseCompletedHalos&&
       field_build!=CollisionFieldBuild::ReuseHalosAndTreeBounds)
        throw std::invalid_argument("unsupported collision field build mode");
    if(models.empty()||models.size()>max_toy_support_batch_sources)
        throw std::invalid_argument("toy support batch needs 1..8 source requests");
    std::array<std::size_t,max_toy_support_batch_sources> order{};
    std::iota(order.begin(),order.end(),0);
    const auto ordered=std::span(order).first(models.size());
    std::ranges::sort(ordered,[&](std::size_t a,std::size_t b){return models[a].source<models[b].source;});
    for(std::size_t i=1;i<ordered.size();++i)
        if(models[ordered[i-1]].source==models[ordered[i]].source)
            throw std::invalid_argument("duplicate toy support batch source");

    ToySupportBatchStep report;
    report.source_tick=world.tick();
    report.sources.reserve(ordered.size());
    std::array<Aabb,max_toy_support_batch_sources> occupied_bounds{};
    for(std::size_t i=0;i<ordered.size();++i){
        const auto& m=models[ordered[i]];
        auto graph=inspectToySupportGraph(world,m);
        if(StaticSplitExperiment::hasQueuedSourceEvents(world,m.source))
            throw std::invalid_argument("queued source edits must be resolved before toy support batch");
        const auto& source=world.body(m.source);
        if(!source.shape||source.shape->revision()!=source.map.revision())
            throw std::invalid_argument("toy support batch needs a current native source shape");
        const auto bounds=transformed(source.shape->localBounds(),source.gridTransform());
        if(!finite(bounds.min)||!finite(bounds.max))
            throw std::invalid_argument("nonfinite toy support batch source bounds");
        for(std::size_t j=0;j<i;++j)
            if(bounds.overlaps(occupied_bounds[j]))
                throw std::invalid_argument("toy support batch source bounds overlap or touch");
        occupied_bounds[i]=bounds;
        const auto opening=chooseOpening(graph);
        report.sources.push_back({m.source,std::move(graph),opening,{}});
    }

    // Deep copy of native body maps/snapshots, with the normal immutable
    // shape sharing and executor policy. Any native edit or tick error
    // discards the staged state; commit is a nothrow move.
    World staged=world;
    if(schedule!=ToySupportFieldSchedule::Serial){
        std::array<StaticSplitExperiment::CutRequest,max_toy_support_batch_sources> cuts{};
        std::array<std::size_t,max_toy_support_batch_sources> cut_rows{};
        std::size_t count=0;
        for(std::size_t i=0;i<ordered.size();++i){
            const auto& row=report.sources[i];
            if(!row.opened)continue;
            cut_rows[count]=i;
            cuts[count++]={row.source,*row.opened,models[ordered[i]].anchors};
        }
        if(count){
            auto children=StaticSplitExperiment::prepareFieldsAndApply(staged,std::span(cuts).first(count),field_build,
                                                                     schedule);
            for(std::size_t i=0;i<count;++i)report.sources[cut_rows[i]].released=std::move(children[i]);
        }
    }else{
        for(std::size_t i=0;i<ordered.size();++i){
            auto& row=report.sources[i];
            if(row.opened)row.released=StaticSplitExperiment::cutWithFieldBuild(staged,row.source,*row.opened,
                                                                               models[ordered[i]].anchors,field_build);
        }
    }
    report.physics=staged.step();
    static_assert(std::is_nothrow_move_assignable_v<World>);
    static_assert(std::is_nothrow_move_constructible_v<ToySupportBatchStep>);
    world=std::move(staged);
    return report;
}

ToySupportStep stepToySupportGraph(World& world,const ToySupportModel& model,ToySupportAnalysisCache& cache) {
    try {
        const auto& b=world.body(model.source);
        const auto frame=frameBits(b.orientation,world.config().gravity);
        const auto rounding=std::fegetround();
        const auto revision=b.map.revision();
        const bool cacheable=b.kind==BodyKind::Voxel&&b.is_static&&b.shape&&b.shape->revision()==revision&&rounding!=-1;
        auto& entry=cache.entry_;
        // World exposes the source read-only. Both native edit paths replace
        // its immutable shape; reset restores the baseline shape and revision.
        // Same-revision alternate edits have different owners, and owning
        // identity cannot be recycled while an old weak reference survives.
        const bool hit=cacheable&&entry&&entry->world==&world&&entry->next_tick==world.tick()&&
            entry->revision==revision&&!entry->shape.owner_before(b.shape)&&!b.shape.owner_before(entry->shape)&&
            entry->frame_bits==frame&&entry->rounding==rounding&&entry->model==model;
        ToySupportGraph graph;
        if(hit){
            ++cache.work_.hits;
            graph=entry->graph;
        }else{
            entry.reset();
            ++cache.work_.rebuilds;
            graph=inspectToySupportGraph(world,model);
            if(cacheable)entry.emplace(ToySupportAnalysisCache::Entry{&world,b.shape,revision,world.tick(),frame,rounding,model,graph});
        }
        auto result=advance(world,model,std::move(graph));
        if(result.opened)entry.reset(); // only the next native tick may rebuild after this change
        else if(entry)entry->next_tick=world.tick(); // a queued native edit is detected by shape/version on the next probe
        return result;
    }catch(...){
        cache.entry_.reset();
        throw;
    }
}
} // namespace voxics::lab
