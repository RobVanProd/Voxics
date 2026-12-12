#if defined(VOXICS_PRP03_STENCIL_ATLAS) && VOXICS_PRP03_STENCIL_ATLAS
#include "research/fixed/atlas_samples.hpp"
#endif
#include "research/fixed/exit_cell.hpp"
#include "research/fixed/patch_field.hpp"
#include <bit>
#include "voxics/collision.hpp"
#include "voxics/narrowphase_executor.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cfenv>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace voxics {
namespace {

int floorDiv8(int x) { return x >= 0 ? x / 8 : -((-x + 7) / 8); }
int floorDiv2(int x) { return x >= 0 ? x / 2 : -((-x + 1) / 2); }

bool boundedFieldArithmetic() {
#if defined(__FAST_MATH__) || defined(_M_FP_FAST)
    return false;
#else
    return std::numeric_limits<double>::is_iec559&&std::numeric_limits<double>::digits==53&&
           std::numeric_limits<double>::radix==2&&std::fegetround()==FE_TONEAREST;
#endif
}
std::size_t index3(IVec3 p, IVec3 dimensions) {
    return static_cast<std::size_t>(p.x) + static_cast<std::size_t>(dimensions.x)
        * (static_cast<std::size_t>(p.y) + static_cast<std::size_t>(dimensions.y) * static_cast<std::size_t>(p.z));
}

double boundsDistanceSquared(const Aabb& bounds, Vec3 p) {
    const Vec3 d = max(max(bounds.min - p, p - bounds.max), Vec3{});
    return lengthSquared(d);
}

struct BoundaryFace { Aabb bounds; };
struct DistanceNode {
    Aabb bounds{};
    std::size_t begin{}, count{};
    int left{-1}, right{-1};
};

// This tree exists only while rebuilding the quantized field. It searches exact
// exposed voxel-face rectangles, never internal faces of touching voxels.
class BoundaryDistanceTree {
public:
    explicit BoundaryDistanceTree(std::vector<BoundaryFace> faces) : faces_(std::move(faces)) {
        nodes_.reserve(faces_.size() * 2);
        if (!faces_.empty()) build(0, faces_.size());
    }

    double distance(Vec3 p, double clamp_distance) const {
        double best = clamp_distance * clamp_distance;
        if (!nodes_.empty()) nearest(0, p, best);
        return std::sqrt(best);
    }

    double distanceWithReusedBounds(Vec3 p,double clamp_distance) const {
        double best=clamp_distance*clamp_distance;
        if(!nodes_.empty()&&!(boundsDistanceSquared(nodes_.front().bounds,p)>=best))
            nearestAfterBound(0,p,best);
        return std::sqrt(best);
    }

private:
    int build(std::size_t begin, std::size_t count) {
        const int id = static_cast<int>(nodes_.size());
        nodes_.push_back({});
        Aabb bounds;
        for (std::size_t i=begin; i<begin+count; ++i) {
            bounds.include(faces_[i].bounds.min);
            bounds.include(faces_[i].bounds.max);
        }
        nodes_[static_cast<std::size_t>(id)].bounds = bounds;
        if (count <= 8) {
            nodes_[static_cast<std::size_t>(id)].begin = begin;
            nodes_[static_cast<std::size_t>(id)].count = count;
            return id;
        }
        const Vec3 extent = bounds.max - bounds.min;
        int axis = extent.y > extent.x ? 1 : 0;
        if (extent.z > extent[static_cast<std::size_t>(axis)]) axis = 2;
        std::stable_sort(faces_.begin()+static_cast<std::ptrdiff_t>(begin),
                         faces_.begin()+static_cast<std::ptrdiff_t>(begin+count),
                         [axis](const BoundaryFace& a, const BoundaryFace& b) {
            const auto k = static_cast<std::size_t>(axis);
            return a.bounds.min[k]+a.bounds.max[k] < b.bounds.min[k]+b.bounds.max[k];
        });
        const std::size_t half = count/2;
        const int left = build(begin,half);
        const int right = build(begin+half,count-half);
        nodes_[static_cast<std::size_t>(id)].left = left;
        nodes_[static_cast<std::size_t>(id)].right = right;
        return id;
    }

    void leafNearest(const DistanceNode& node,Vec3 p,double& best) const {
        for (std::size_t i=node.begin; i<node.begin+node.count; ++i)
            best = std::min(best,boundsDistanceSquared(faces_[i].bounds,p));
    }

    void nearest(int node_id, Vec3 p, double& best) const {
        const DistanceNode& node = nodes_[static_cast<std::size_t>(node_id)];
        if (boundsDistanceSquared(node.bounds,p) >= best) return;
        if (node.left < 0){leafNearest(node,p,best);return;}
        const double dl = boundsDistanceSquared(nodes_[static_cast<std::size_t>(node.left)].bounds,p);
        const double dr = boundsDistanceSquared(nodes_[static_cast<std::size_t>(node.right)].bounds,p);
        if (dl<=dr) { nearest(node.left,p,best); nearest(node.right,p,best); }
        else { nearest(node.right,p,best); nearest(node.left,p,best); }
    }

    // Same near-first order, tie winner and prune predicate as nearest.
    // A child's squared box bound is independent of 'best'; evaluate the
    // far child's rejection only after the near child may improve 'best'.
    void nearestAfterBound(int node_id,Vec3 p,double& best) const {
        const auto& node=nodes_[static_cast<std::size_t>(node_id)];
        if(node.left<0){leafNearest(node,p,best);return;}
        const double left_bound=boundsDistanceSquared(nodes_[static_cast<std::size_t>(node.left)].bounds,p);
        const double right_bound=boundsDistanceSquared(nodes_[static_cast<std::size_t>(node.right)].bounds,p);
        if(left_bound<=right_bound){
            if(!(left_bound>=best))nearestAfterBound(node.left,p,best);
            if(!(right_bound>=best))nearestAfterBound(node.right,p,best);
        }else{
            if(!(right_bound>=best))nearestAfterBound(node.right,p,best);
            if(!(left_bound>=best))nearestAfterBound(node.left,p,best);
        }
    }

    std::vector<BoundaryFace> faces_;
    std::vector<DistanceNode> nodes_;
};

constexpr std::array<IVec3,6> neighbors{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};

std::uint64_t sampleId(const std::array<int,3>& doubled, IVec3 dims) {
    const std::uint64_t sx = static_cast<std::uint64_t>(dims.x)*2+1;
    const std::uint64_t sy = static_cast<std::uint64_t>(dims.y)*2+1;
    return static_cast<std::uint64_t>(doubled[0]) + sx *
           (static_cast<std::uint64_t>(doubled[1])+sy*static_cast<std::uint64_t>(doubled[2]));
}

bool sourceConeCompatible(const SurfaceSample& sample,Vec3 outward_source_normal) {
    // The cone is the conic hull of the incident axis-aligned exposed-face
    // normals. Projection is a component-wise sign restriction. At nonconvex
    // corners this hull is conservative and can admit too many directions.
    Vec3 projected{};
    for(std::size_t axis=0;axis<3;++axis) {
        const unsigned direction=static_cast<unsigned>(2*axis)+(outward_source_normal[axis]>=0?0U:1U);
        if((sample.incident_normal_mask&(1U<<direction))!=0)
            projected[axis]=outward_source_normal[axis];
    }
    const double cosine=std::cos(CollisionShape::speculative_normal_cone_tolerance_degrees
        *3.14159265358979323846/180.0);
    return lengthSquared(projected)>=cosine*cosine;
}


} // namespace

void CollisionShape::rebuild(const BrickMap& map) {
    rebuild(map,CollisionFieldBuild::Reference);
}
void CollisionShape::rebuild(const BrickMap& map,CollisionFieldBuild mode) {
    rebuild(map,mode,nullptr);
}
void CollisionShape::rebuild(const BrickMap& map,CollisionFieldBuild mode,DeterministicPairExecutor* field_workers,
                             const RetainedFieldSource* old) {
    if(field_workers&&mode!=CollisionFieldBuild::ReuseHalosAndTreeBounds)
        throw std::invalid_argument("independent collision nodes require exact halo and tree-bound reuse");
    if(mode!=CollisionFieldBuild::Reference&&mode!=CollisionFieldBuild::ReuseCompletedHalos&&
       mode!=CollisionFieldBuild::ReuseHalosAndTreeBounds)
        throw std::invalid_argument("unsupported collision field build mode");
    h_=map.voxelSize();
    field_spacing_=0.5*h_;
    dimensions_=map.dimensions();
    revision_=map.revision();
    nearest_binary64_field_=boundedFieldArithmetic();
    // No inference from an old shape's bounds, occupied slots or surface
    // ordering. A private retained-cut owner supplies the actual edit box.
    bool reuse_retained=old&&!field_workers&&this!=&old->before&&nearest_binary64_field_&&
         old->before.nearest_binary64_field_&&old->before.h_==h_&&old->before.dimensions_==dimensions_&&
         old->before.revision_<revision_&&h_>=0x1p-16&&h_<=0x1p16&&map.inBounds(old->first_removed)&&
         map.inBounds(old->last_removed);
    if(reuse_retained)for(unsigned a=0;a<3;++a)
        reuse_retained=reuse_retained&&dimensions_[a]<=(1<<20)&&old->first_removed[a]<=old->last_removed[a];
    // Six physical voxels span twelve field cells. Two exterior field bricks
    // on either side preserve that band; halos supply derivative stencils.
    table_dimensions_={floorDiv8(2*dimensions_.x+12)+3,
                       floorDiv8(2*dimensions_.y+12)+3,
                       floorDiv8(2*dimensions_.z+12)+3};
    occupancy_table_dimensions_=map.brickDimensions()+IVec3{2,2,2};
    if(reuse_retained)reuse_retained=old->before.table_dimensions_==table_dimensions_;
    const std::size_t table_size=static_cast<std::size_t>(table_dimensions_.x)
        *static_cast<std::size_t>(table_dimensions_.y)*static_cast<std::size_t>(table_dimensions_.z);
    sdf_table_.assign(table_size,-1);
    occupancy_table_.assign(static_cast<std::size_t>(occupancy_table_dimensions_.x)
        *static_cast<std::size_t>(occupancy_table_dimensions_.y)
        *static_cast<std::size_t>(occupancy_table_dimensions_.z),-1);
    occupancy_.clear();
    sdf_bricks_.clear();
    samples_.clear();
    groups_.clear();
    patches_.clear();
#if defined(VOXICS_PRP03_STENCIL_ATLAS) && VOXICS_PRP03_STENCIL_ATLAS
    bank_.clear();
#endif
    for(auto& tiles:projection_tiles_)tiles.clear();
    for(auto& planes:projection_planes_)planes.clear();
    for(auto& rows:projection_rows_)rows.clear();
    projection_cache_stats_={};
    bounds_=Aabb{};
    std::uint64_t cuboid_volume=1;
    solid_cuboid_=true;
    for(int dimension:{dimensions_.x,dimensions_.y,dimensions_.z}) {
        if(dimension<=0 || cuboid_volume>std::numeric_limits<std::uint64_t>::max()
                                             /static_cast<std::uint64_t>(dimension)) {
            solid_cuboid_=false;
            break;
        }
        cuboid_volume*=static_cast<std::uint64_t>(dimension);
    }
    solid_cuboid_=solid_cuboid_ && map.solidVoxelCount()==cuboid_volume;
    for(const IVec3 b:map.allocatedBricks()) {
        occupancy_table_[index3(b+IVec3{1,1,1},occupancy_table_dimensions_)]=static_cast<std::int32_t>(occupancy_.size());
        occupancy_.push_back(map.occupancyWords(b));
    }

    std::vector<BoundaryFace> faces;
    std::map<std::array<int,3>,std::uint8_t> unique_samples;
    // Incidence metadata only: these midpoints are not collision samples.
    std::map<std::array<int,3>,std::uint8_t> edge_incidence;
    const auto& surface=map.surfaceVoxels();
    faces.reserve(surface.size()*3);
    for(const IVec3 p:surface) {
        const Vec3 lo{p.x*h_,p.y*h_,p.z*h_};
        bounds_.include(lo);
        bounds_.include(lo+Vec3{h_,h_,h_});
        // Core fields within six voxels of any exposed voxel, plus the separate
        // two-sample per-brick halo, cover the documented speculative envelope.
        const IVec3 first{floorDiv8(2*p.x-12),floorDiv8(2*p.y-12),floorDiv8(2*p.z-12)};
        const IVec3 last{floorDiv8(2*p.x+14),floorDiv8(2*p.y+14),floorDiv8(2*p.z+14)};
        for(int z=first.z;z<=last.z;++z)for(int y=first.y;y<=last.y;++y)for(int x=first.x;x<=last.x;++x)
            sdf_table_[index3(IVec3{x+2,y+2,z+2},table_dimensions_)]=-2;
        for(std::size_t f=0;f<neighbors.size();++f) {
            if(map.occupied(p+neighbors[f])) continue;
            const int axis=static_cast<int>(f/2);
            const bool positive=(f%2)==0;
            const int u=(axis+1)%3,v=(axis+2)%3;
            BoundaryFace face{{lo,lo+Vec3{h_,h_,h_}}};
            const double plane=(p[static_cast<std::size_t>(axis)]+(positive?1:0))*h_;
            face.bounds.min[static_cast<std::size_t>(axis)]=plane;
            face.bounds.max[static_cast<std::size_t>(axis)]=plane;
            faces.push_back(face);
            std::array<int,3> center{2*p.x+1,2*p.y+1,2*p.z+1};
            center[static_cast<std::size_t>(axis)]=2*p[static_cast<std::size_t>(axis)]+(positive?2:0);
            const auto face_bit=static_cast<std::uint8_t>(1U<<f);
            unique_samples[center]|=face_bit;
            SurfacePatch patch;
            patch.origin=face.bounds.min;
            patch.edge_u[static_cast<std::size_t>(u)]=h_;
            patch.edge_v[static_cast<std::size_t>(v)]=h_;
            patch.feature_id=sampleId(center,dimensions_);
            patch.incident_normal_mask=face_bit;
            patches_.push_back(patch);
            for(int i=0;i<4;++i) {
                auto corner=center;
                corner[static_cast<std::size_t>(u)]=2*p[static_cast<std::size_t>(u)]+((i&1)?2:0);
                corner[static_cast<std::size_t>(v)]=2*p[static_cast<std::size_t>(v)]+((i&2)?2:0);
                unique_samples[corner]|=face_bit;
            }
            for(unsigned edge=0;edge<4;++edge) {
                auto midpoint=center;
                const auto axis_index=static_cast<std::size_t>(edge<2?u:v);
                midpoint[axis_index]=2*p[axis_index]+((edge&1)?2:0);
                edge_incidence[midpoint]|=face_bit;
            }
        }
    }
    if(surface.empty()) {
        bounds_={{0,0,0},{0,0,0}};
        return;
    }

    std::map<std::array<int,3>,std::vector<SurfaceSample>> grouped;
    for(const auto& [p,normal_mask]:unique_samples) {
        const std::array<int,3> b{p[0]/16,p[1]/16,p[2]/16};
        const bool is_corner=(p[0]%2==0 && p[1]%2==0 && p[2]%2==0);
        grouped[b].push_back({Vec3{p[0]*h_*0.5,p[1]*h_*0.5,p[2]*h_*0.5},
                              sampleId(p,dimensions_),normal_mask,is_corner});
    }
    samples_.reserve(unique_samples.size());
    groups_.reserve(grouped.size());
    for(const auto& [coord, points]:grouped) {
        (void)coord;
        SurfaceSampleGroup group;
        group.first=samples_.size();
        group.count=points.size();
        for(const SurfaceSample& p:points) { group.bounds.include(p.local_position); samples_.push_back(p); }
        groups_.push_back(group);
    }
    const auto doubled_coordinates=[&](Vec3 point) {
        return std::array<int,3>{static_cast<int>(std::llround(2*point.x/h_)),
            static_cast<int>(std::llround(2*point.y/h_)),static_cast<int>(std::llround(2*point.z/h_))};
    };
    for(auto& patch:patches_) {
        for(unsigned corner=0;corner<4;++corner) {
            const Vec3 point=patch.origin+patch.edge_u*((corner&1)?1.0:0.0)
                +patch.edge_v*((corner&2)?1.0:0.0);
            patch.corner_masks[corner]=unique_samples.at(doubled_coordinates(point));
        }
        for(unsigned edge=0;edge<4;++edge) {
            const double side=(edge&1)?1.0:0.0;
            const Vec3 point=patch.origin+patch.edge_u*(edge<2?side:.5)
                +patch.edge_v*(edge<2?.5:side);
            patch.edge_masks[edge]=edge_incidence.at(doubled_coordinates(point));
        }
    }

    BoundaryDistanceTree tree(std::move(faces));
    const std::size_t allocated=static_cast<std::size_t>(std::count(sdf_table_.begin(),sdf_table_.end(),-2));
    sdf_bricks_.reserve(allocated);
    const auto compute=[&]<bool reuse_bounds>(IVec3 cell) {
        const Vec3 point{cell.x*field_spacing_,cell.y*field_spacing_,cell.z*field_spacing_};
        double distance;
        if constexpr(reuse_bounds)distance=tree.distanceWithReusedBounds(point,16*h_);
        else distance=tree.distance(point,16*h_);
        if(occupied({floorDiv2(cell.x),floorDiv2(cell.y),floorDiv2(cell.z)})) distance=-distance;
        const int quantized=std::clamp(static_cast<int>(std::round(distance/(0.25*h_))),-64,64);
        return static_cast<std::int8_t>(quantized);
    };
    const auto fill=[&]<bool reuse,bool reuse_bounds=false>() {
        for(int z=0;z<table_dimensions_.z;++z)for(int y=0;y<table_dimensions_.y;++y)for(int x=0;x<table_dimensions_.x;++x) {
            const IVec3 b{x,y,z};
            auto& id=sdf_table_[index3(b,table_dimensions_)];
            if(id!=-2) continue;
            id=static_cast<std::int32_t>(sdf_bricks_.size());
            sdf_bricks_.push_back({});
            auto& values=sdf_bricks_.back().values;
            if(reuse_retained) {
                const auto source=old->before.sdf_table_[index3(b,table_dimensions_)];
                if(source>=0) {
                    // In half-voxel integer coordinates, the 12^3 stored nodes
                    // include both halos. Changed exposed faces are contained
                    // by the removed cells' union. A common axis with >34
                    // half-steps of separation clears the entire 16h cap
                    // with >1h of rounding slack, and cannot change the sign.
                    const IVec3 low{(x-2)*8-2,(y-2)*8-2,(z-2)*8-2};
                    const IVec3 high=low+IVec3{11,11,11};
                    bool separated=false;
                    for(unsigned a=0;a<3;++a)
                        separated=separated||low[a]-2*(old->last_removed[a]+1)>34||
                                             2*old->first_removed[a]-high[a]>34;
                    if(separated) {
                        values=old->before.sdf_bricks_[source].values;
                        continue;
                    }
                }
            }
            std::int32_t previous_x=-1,previous_y=-1,previous_z=-1;
            if constexpr(reuse) {
                const auto completed=[&](IVec3 p) {
                    const auto prior=sdf_table_[index3(p,table_dimensions_)];
                    return prior>=0&&prior<id?prior:-1;
                };
                if(x>0)previous_x=completed({x-1,y,z});
                if(y>0)previous_y=completed({x,y-1,z});
                if(z>0)previous_z=completed({x,y,z-1});
            }
            for(int k=0;k<12;++k)for(int j=0;j<12;++j)for(int i=0;i<12;++i) {
                const auto node=static_cast<std::size_t>(i+12*(j+12*k));
                if constexpr(reuse) {
                    // The predecessor's local coordinate +8 is this same
                    // integer field node. Its complete int8 is identical
                    // to recomputing the tree distance and sign here.
                    if(i<4&&previous_x>=0){values[node]=sdf_bricks_[previous_x].values[node+8];continue;}
                    if(j<4&&previous_y>=0){values[node]=sdf_bricks_[previous_y].values[node+8*12];continue;}
                    if(k<4&&previous_z>=0){values[node]=sdf_bricks_[previous_z].values[node+8*12*12];continue;}
                }
                const IVec3 cell{(x-2)*8+i-2,(y-2)*8+j-2,(z-2)*8+k-2};
                values[node]=compute.template operator()<reuse_bounds>(cell);
            }
        }
    };
    if(field_workers){
        struct NodeJob {
            IVec3 origin; // global node at local (0,0,0)
            std::int32_t previous_x{-1},previous_y{-1},previous_z{-1};
        };
        std::vector<NodeJob> jobs;
        jobs.reserve(allocated);
        for(int z=0;z<table_dimensions_.z;++z)for(int y=0;y<table_dimensions_.y;++y)for(int x=0;x<table_dimensions_.x;++x){
            const IVec3 b{x,y,z};
            auto& id=sdf_table_[index3(b,table_dimensions_)];
            if(id!=-2)continue;
            id=static_cast<std::int32_t>(jobs.size());
            const auto previous=[&](IVec3 p){
                const auto n=sdf_table_[index3(p,table_dimensions_)];
                return n>=0&&n<id?n:-1;
            };
            jobs.push_back({{(x-2)*8-2,(y-2)*8-2,(z-2)*8-2},
                            x>0?previous({x-1,y,z}):-1,y>0?previous({x,y-1,z}):-1,z>0?previous({x,y,z-1}):-1});
        }
        sdf_bricks_.resize(allocated);
        // The complement of the prior branch-priority halo union is one
        // rectangle. Each worker writes only these independent node bytes.
        const auto compute_owner=[&](std::size_t id){
            const auto& b=jobs[id];
            auto& values=sdf_bricks_[id].values;
            const int start_x=b.previous_x>=0?4:0,start_y=b.previous_y>=0?4:0,start_z=b.previous_z>=0?4:0;
            for(int k=start_z;k<12;++k)for(int j=start_y;j<12;++j)for(int i=start_x;i<12;++i){
                const auto slot=static_cast<std::size_t>(i+12*(j+12*k));
                values[slot]=compute.template operator()<true>(b.origin+IVec3{i,j,k});
            }
        };
        // Keep the executor queue bounded even for a large field; no second
        // pool, no nested dispatch, and no dependency on worker completion order.
        constexpr std::size_t max_chunks=64;
        const std::size_t chunk=std::max<std::size_t>(4,(jobs.size()+max_chunks-1)/max_chunks);
        const auto compute_chunk=[&](std::size_t job){
            const auto end=std::min(jobs.size(),(job+1)*chunk);
            for(std::size_t id=job*chunk;id<end;++id)compute_owner(id);
        };
        field_workers->parallelFieldJobs((jobs.size()+chunk-1)/chunk,compute_chunk);

        // Every predecessor has a lower ID and is complete when read. These
        // disjoint copied regions exactly preserve the original X/Y/Z priority.
        for(std::size_t id=0;id<jobs.size();++id){
            const auto& b=jobs[id];
            auto& values=sdf_bricks_[id].values;
            const int start_x=b.previous_x>=0?4:0,start_y=b.previous_y>=0?4:0;
            if(b.previous_x>=0)for(int k=0;k<12;++k)for(int j=0;j<12;++j){
                const auto slot=12*(j+12*k);
                std::copy_n(sdf_bricks_[b.previous_x].values.data()+slot+8,4,values.data()+slot);
            }
            if(b.previous_y>=0)for(int k=0;k<12;++k)for(int j=0;j<4;++j){
                const auto slot=start_x+12*(j+12*k);
                std::copy_n(sdf_bricks_[b.previous_y].values.data()+slot+8*12,12-start_x,values.data()+slot);
            }
            if(b.previous_z>=0)for(int k=0;k<4;++k)for(int j=start_y;j<12;++j){
                const auto slot=start_x+12*(j+12*k);
                std::copy_n(sdf_bricks_[b.previous_z].values.data()+slot+8*12*12,12-start_x,values.data()+slot);
            }
        }
    }else if(mode==CollisionFieldBuild::ReuseHalosAndTreeBounds)fill.template operator()<true,true>();
    else if(mode==CollisionFieldBuild::ReuseCompletedHalos)fill.template operator()<true>();
    else fill.template operator()<false>();
    rebuildProjectionCache();
#if defined(VOXICS_PRP03_STENCIL_ATLAS) && VOXICS_PRP03_STENCIL_ATLAS
    atlas::rebuild(bank_,dimensions_,table_dimensions_,sdf_bricks_,sdf_table_,
                  h_>=0x1p-16 && h_<=0x1p16 && nearest_binary64_field_ && atlas::supported());
#endif
}

std::optional<std::int8_t> CollisionShape::fieldNode(IVec3 cell) const {
    const IVec3 raw_brick{floorDiv8(cell.x),floorDiv8(cell.y),floorDiv8(cell.z)};
    const IVec3 brick=raw_brick+IVec3{2,2,2};
    if(brick.x<0||brick.y<0||brick.z<0 || brick.x>=table_dimensions_.x
       ||brick.y>=table_dimensions_.y||brick.z>=table_dimensions_.z)return std::nullopt;
    const auto id=sdf_table_[index3(brick,table_dimensions_)];
    if(id<0)return std::nullopt;
    const IVec3 local{cell.x-raw_brick.x*8+2,cell.y-raw_brick.y*8+2,cell.z-raw_brick.z*8+2};
    return sdf_bricks_[static_cast<std::size_t>(id)].values[
        static_cast<std::size_t>(local.x+12*(local.y+12*local.z))];
}

void CollisionShape::rebuildProjectionCache() {
    const auto start=std::chrono::steady_clock::now();
    for(auto& tiles:projection_tiles_)tiles.clear();
    for(auto& planes:projection_planes_)planes.clear();
    for(auto& rows:projection_rows_)rows.clear();
    projection_cache_stats_={};
    {
        struct Pending {int plane{},j{},k{};ProjectionTileKind kind{};};
        std::array<std::vector<Pending>,3> pending;
        const auto scalar_available=[](const SdfQuery& q) {
            return q.status!=SdfStatus::OutsideBand && q.status!=SdfStatus::SaturatedInterior;
        };
        // Every retained tile has an available base-corner node. Enumerating
        // allocated owners' 8^3 cores therefore covers the old query domain
        // exactly, without substituting a neighbor's halo for a missing owner.
        for(int z=0;z<table_dimensions_.z;++z)for(int y=0;y<table_dimensions_.y;++y)
            for(int x=0;x<table_dimensions_.x;++x) {
                if(sdf_table_[index3({x,y,z},table_dimensions_)]<0)continue;
                for(int cz=0;cz<8;++cz)for(int cy=0;cy<8;++cy)for(int cx=0;cx<8;++cx) {
                    const IVec3 base{(x-2)*8+cx,(y-2)*8+cy,(z-2)*8+cz};
                    for(unsigned axis=0;axis<3;++axis) {
                        ++projection_cache_stats_.considered_tiles;
                        const unsigned u=(axis+1)%3,v=(axis+2)%3;
                        bool zero_face=true;
                        for(unsigned corner=0;corner<4;++corner) {
                            IVec3 at=base;at[u]+=(corner&1)?1:0;at[v]+=(corner&2)?1:0;
                            ++projection_cache_stats_.field_node_reads;
                            const auto value=fieldNode(at);
                            if(!value || *value!=0){zero_face=false;break;}
                        }
                        if(!zero_face)continue;
                        const int plane=base[axis],j=base[u],k=base[v];
                        Vec3 center{};center[axis]=plane*field_spacing_;
                        center[u]=(j+.5)*field_spacing_;center[v]=(k+.5)*field_spacing_;
                        Vec3 before=center,after=center;
                        before[axis]-=.25*field_spacing_;after[axis]+=.25*field_spacing_;
                        const SdfQuery minus=evaluateField(before),plus=evaluateField(after);
                        projection_cache_stats_.scalar_queries+=2;
                        if(!scalar_available(minus)||!scalar_available(plus)) {
                            // Retain this ordered failure. A nearest-first
                            // search could otherwise hide it behind a later
                            // successful tile and change an unsupported query.
                            pending[axis].push_back({plane,j,k,ProjectionTileKind::UnavailableSign});
                            ++projection_cache_stats_.unavailable_sign_tiles;
                            continue;
                        }
                        const bool outward_positive=minus.field_value<0 && plus.field_value>0;
                        const bool outward_negative=minus.field_value>0 && plus.field_value<0;
                        if(!outward_positive && !outward_negative)continue;
                        pending[axis].push_back({plane,j,k,ProjectionTileKind::Boundary});
                        ++projection_cache_stats_.boundary_tiles;
                    }
                }
            }
        for(unsigned axis=0;axis<3;++axis) {
            auto& entries=pending[axis];
            std::sort(entries.begin(),entries.end(),[](const Pending& a,const Pending& b) {
                return std::tie(a.plane,a.j,a.k)<std::tie(b.plane,b.j,b.k);
            });
            auto& tiles=projection_tiles_[axis];auto& planes=projection_planes_[axis];
            auto& rows=projection_rows_[axis];
            tiles.reserve(entries.size());
            for(const Pending& entry:entries) {
                if(planes.empty()||planes.back().plane!=entry.plane)
                    planes.push_back({entry.plane,tiles.size(),0,rows.size(),0});
                if(planes.back().row_count==0 || rows.back().j!=entry.j) {
                    rows.push_back({entry.j,tiles.size(),0});
                    ++planes.back().row_count;
                }
                tiles.push_back({entry.j,entry.k,entry.kind});
                ++planes.back().count;
                ++rows.back().count;
            }
        }
    }
    projection_cache_stats_.build_ms=std::chrono::duration<double,std::milli>(
        std::chrono::steady_clock::now()-start).count();
}

std::size_t CollisionShape::projectionCacheBytes() const {
    std::size_t bytes=0;
    for(unsigned axis=0;axis<3;++axis)
        bytes+=projection_tiles_[axis].capacity()*sizeof(ProjectionTile)
            +projection_planes_[axis].capacity()*sizeof(ProjectionPlane)
            +projection_rows_[axis].capacity()*sizeof(ProjectionRow);
    return bytes;
}

ProjectionCacheStats CollisionShape::projectionCacheStats() const {
    auto stats=projection_cache_stats_;
    stats.owned_capacity_bytes=projectionCacheBytes();
    return stats;
}

bool CollisionShape::occupied(IVec3 p) const {
    if(p.x<0||p.y<0||p.z<0||p.x>=dimensions_.x||p.y>=dimensions_.y||p.z>=dimensions_.z) return false;
    const IVec3 b{p.x/8+1,p.y/8+1,p.z/8+1};
    const auto id=occupancy_table_[index3(b,occupancy_table_dimensions_)];
    if(id<0) return false;
    const int i=(p.x&7)+8*((p.y&7)+8*(p.z&7));
    return (occupancy_[static_cast<std::size_t>(id)][static_cast<std::size_t>(i/64)]&(std::uint64_t{1}<<(i%64)))!=0;
}

// Called only after the original finite point and scaled coordinate
// bounds. C++20 integer right shift is floor division by eight.
static inline int hotFloor(double x) {
    if constexpr(!fixed_work::enabled)return static_cast<int>(std::floor(x));
    const int i=static_cast<int>(x);
    return i-(x<static_cast<double>(i));
}

SdfQuery CollisionShape::evaluateField(Vec3 p) const {
    if(!finite(p)) throw std::invalid_argument("nonfinite SDF query");
    // Queries outside the finite grid cannot participate in the supported band.
    const Vec3 u=p/field_spacing_;
    if(u.x<-32||u.y<-32||u.z<-32||u.x>2*dimensions_.x+32||u.y>2*dimensions_.y+32||u.z>2*dimensions_.z+32)
        return {16*h_,{},SdfStatus::OutsideBand,16*h_,{},false};
    const IVec3 cell{hotFloor(u.x),hotFloor(u.y),hotFloor(u.z)};
    const IVec3 raw_brick{cell.x>>3,cell.y>>3,cell.z>>3};
    const IVec3 b=raw_brick+IVec3{2,2,2};
    if(b.x<0||b.y<0||b.z<0||b.x>=table_dimensions_.x||b.y>=table_dimensions_.y||b.z>=table_dimensions_.z)
        return {16*h_,{},SdfStatus::OutsideBand,16*h_,{},false};
    const auto id=sdf_table_[index3(b,table_dimensions_)];
    if(id<0) {
        const IVec3 physical_cell{static_cast<int>(std::floor(p.x/h_)),static_cast<int>(std::floor(p.y/h_)),static_cast<int>(std::floor(p.z/h_))};
        const bool inside=occupied(physical_cell);
        return {inside?-16*h_:16*h_,{},inside?SdfStatus::SaturatedInterior:SdfStatus::OutsideBand,
            inside?-16*h_:16*h_,{},false};
    }
    const auto& values=sdf_bricks_[static_cast<std::size_t>(id)].values;
    const IVec3 local{cell.x-raw_brick.x*8+2,cell.y-raw_brick.y*8+2,cell.z-raw_brick.z*8+2};
    const Vec3 f{u.x-cell.x,u.y-cell.y,u.z-cell.z};
    double value=0;
    Vec3 grad{},central{};
    for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
        const double weight=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?f.z:1-f.z);
        const int offset=local.x+x+12*(local.y+y+12*(local.z+z));
        const auto at=[&values](int i) { return static_cast<double>(values[static_cast<std::size_t>(i)]); };
        value+=weight*at(offset);
        grad.x+=(x?1.0:-1.0)*(y?f.y:1-f.y)*(z?f.z:1-f.z)*at(offset);
        grad.y+=(x?f.x:1-f.x)*(y?1.0:-1.0)*(z?f.z:1-f.z)*at(offset);
        grad.z+=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?1.0:-1.0)*at(offset);
        if constexpr(!fixed_work::enabled) {
            central.x+=weight*(at(offset+1)-at(offset-1));
            central.y+=weight*(at(offset+12)-at(offset-12));
            central.z+=weight*(at(offset+144)-at(offset-144));
        }
    }
    value*=0.25*h_;
    grad*=0.25*h_/field_spacing_;
    const double g2=lengthSquared(grad);
    const bool boundary=std::abs(value)<=1e-12*h_ && g2<1e-24;
    if constexpr(!fixed_work::enabled)central*=0.25*h_/(2*field_spacing_);
    else if(boundary || (value<0 && g2>=1e-24)) {
        // The one-sided normal is used unless this is a reconstructed
        // sharp boundary. Elsewhere we need only classify ||central||^2.
        const auto axis=[&](int stride) {
            double sum=0;
            for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
                const double weight=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?f.z:1-f.z);
                const int offset=local.x+x+12*(local.y+y+12*(local.z+z));
                const auto at=[&values](int i) {return static_cast<double>(values[static_cast<std::size_t>(i)]);};
                sum+=weight*(at(offset+stride)-at(offset-stride));
            }
            return sum*(0.25*h_/(2*field_spacing_));
        };
        central.y=axis(12);
        if(boundary || central.y*central.y<1e-24) {
            central.x=axis(1);
            if(boundary || central.x*central.x<1e-24)central.z=axis(144);
        }
    }
    const double c2=lengthSquared(central);
    // At an exactly reconstructed sharp boundary, the multilinear scalar can
    // have a zero derivative. Only there, a nonzero symmetric FIELD derivative
    // defines a boundary normal; C=0 so this adds no positional correction.
    if(std::abs(value)<=1e-12*h_ && g2<1e-24 && c2>=1e-24)
        return {0,central/std::sqrt(c2),SdfStatus::Valid,value,grad,true};
    // Preserve explicit stationary medial-axis handling rather than using the
    // arbitrary one-sided derivative selected by a field-cell boundary.
    if(g2<1e-24 || (value<0 && c2<1e-24)) {
        if(value<=-16*h_+1e-12*h_) return {value,{},SdfStatus::SaturatedInterior,value,grad,false};
        if(value>=16*h_-1e-12*h_) return {value,{},SdfStatus::OutsideBand,value,grad,false};
        return {value,{},SdfStatus::DegenerateGradient,value,grad,false};
    }
    const double magnitude=std::sqrt(g2);
    return {value/magnitude,grad/magnitude,SdfStatus::Valid,value,grad,false};
}

SdfQuery CollisionShape::evaluateScalar(Vec3 p) const {
    if(!finite(p)) throw std::invalid_argument("nonfinite SDF query");
    const auto scalar=[](double value,SdfStatus status) {
        SdfQuery q{value,{},status,value,{},false};
        q.scalar_field_probes=1;q.full_field_probes=0;
        return q;
    };
    // Keep the same address calculation and scalar expression/accumulation
    // order as evaluateField. Its full path remains the bitwise reference.
    const Vec3 u=p/field_spacing_;
    if(u.x<-32||u.y<-32||u.z<-32||u.x>2*dimensions_.x+32||u.y>2*dimensions_.y+32||u.z>2*dimensions_.z+32)
        return scalar(16*h_,SdfStatus::OutsideBand);
    const IVec3 cell{hotFloor(u.x),hotFloor(u.y),hotFloor(u.z)};
    const IVec3 raw_brick{cell.x>>3,cell.y>>3,cell.z>>3};
    const IVec3 b=raw_brick+IVec3{2,2,2};
    if(b.x<0||b.y<0||b.z<0||b.x>=table_dimensions_.x||b.y>=table_dimensions_.y||b.z>=table_dimensions_.z)
        return scalar(16*h_,SdfStatus::OutsideBand);
    const auto id=sdf_table_[index3(b,table_dimensions_)];
    if(id<0) {
        const IVec3 physical_cell{static_cast<int>(std::floor(p.x/h_)),static_cast<int>(std::floor(p.y/h_)),static_cast<int>(std::floor(p.z/h_))};
        const bool inside=occupied(physical_cell);
        return scalar(inside?-16*h_:16*h_,inside?SdfStatus::SaturatedInterior:SdfStatus::OutsideBand);
    }
    const auto& values=sdf_bricks_[static_cast<std::size_t>(id)].values;
    const IVec3 local{cell.x-raw_brick.x*8+2,cell.y-raw_brick.y*8+2,cell.z-raw_brick.z*8+2};
    const Vec3 f{u.x-cell.x,u.y-cell.y,u.z-cell.z};
    double value=0;
    for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
        const double weight=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?f.z:1-f.z);
        const int offset=local.x+x+12*(local.y+y+12*(local.z+z));
        const auto at=[&values](int i) { return static_cast<double>(values[static_cast<std::size_t>(i)]); };
        value+=weight*at(offset);
    }
    value*=0.25*h_;
    // Full-query availability depends on its derivatives only near the clamp.
    // Retain that exact classification rather than declaring all allocated
    // cells available. The initial cheap lookup is counted even on fallback.
    if(value<=-16*h_+1e-12*h_ || value>=16*h_-1e-12*h_) {
        SdfQuery full=evaluateField(p);
        ++full.field_probes;++full.scalar_field_probes;
        return full;
    }
    // Valid here means scalar-available, not a certified response gradient.
    // DegenerateGradient is also scalar-available in the original exit trace.
    return scalar(value,SdfStatus::Valid);
}

inline CollisionShape::SignedProbe CollisionShape::projectionProbe(Vec3 point,SdfQuery& result) const {
    // Same address checks and same z,y,x scalar summation. The interior
    // exit logic consumes availability and value, never a slope.
    const Vec3 u=point/field_spacing_;
    if(fixed_work::enabled && u.x>=-16 && u.y>=-16 && u.z>=-16 && u.x<=2*dimensions_.x+32 &&
       u.y<=2*dimensions_.y+32 && u.z<=2*dimensions_.z+32) {
        const IVec3 c{hotFloor(u.x),hotFloor(u.y),hotFloor(u.z)};
        const IVec3 b{(c.x>>3)+2,(c.y>>3)+2,(c.z>>3)+2};
        if(b.x<table_dimensions_.x && b.y<table_dimensions_.y && b.z<table_dimensions_.z) {
            const auto id=sdf_table_[index3(b,table_dimensions_)];
            if(id>=0) {
                const auto& nodes=sdf_bricks_[static_cast<std::size_t>(id)].values;
                const auto* base=nodes.data()+(c.x&7)+2+12*((c.y&7)+2+12*((c.z&7)+2));
                const Vec3 f{u.x-c.x,u.y-c.y,u.z-c.z};
                double v=0;
                for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
                    const double w=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?f.z:1-f.z);
                    v+=w*base[x+12*y+144*z];
                }
                v*=.25*h_;
                ++result.field_probes;++result.projection_probes;++result.scalar_field_probes;
                if(v>-16*h_+1e-12*h_ && v<16*h_-1e-12*h_)return {v,SdfStatus::Valid};
                const auto q=evaluateField(point);
                result.field_probes+=q.field_probes;result.projection_probes+=q.field_probes;
                result.scalar_field_probes+=q.scalar_field_probes;
                result.full_field_probes+=q.full_field_probes;
                return {q.field_value,q.status};
            }
        }
    }
    const auto q=evaluateScalar(point);
    result.field_probes+=q.field_probes;result.projection_probes+=q.field_probes;
    result.scalar_field_probes+=q.scalar_field_probes;
    result.full_field_probes+=q.full_field_probes;
    return {q.field_value,q.status};
}

SdfQuery CollisionShape::traceFirstExit(Vec3 p,const SdfQuery& raw) const {
    if(raw.status!=SdfStatus::Valid || raw.boundary_normal || raw.field_value>=0) return raw;
    SdfQuery result=raw;
    const Vec3 normal=raw.normal_local;
    const double limit=reliable_band_voxels*h_;
    const double zero_tolerance=1e-12*h_;
    std::array<int,3> boundary{};
    std::array<int,3> direction{};
    std::array<double,3> next{};
    for(std::size_t axis=0;axis<3;++axis) {
        direction[axis]=normal[axis]>0?1:(normal[axis]<0?-1:0);
        if(direction[axis]==0) { next[axis]=std::numeric_limits<double>::infinity();continue; }
        const double coordinate=p[axis]/field_spacing_;
        boundary[axis]=direction[axis]>0?static_cast<int>(std::floor(coordinate))+1
            :static_cast<int>(std::ceil(coordinate))-1;
        next[axis]=(boundary[axis]*field_spacing_-p[axis])/normal[axis];
        if(next[axis]<=0) {
            boundary[axis]+=direction[axis];
            next[axis]=(boundary[axis]*field_spacing_-p[axis])/normal[axis];
        }
    }
    const auto probe=[&](Vec3 point) {return projectionProbe(point,result);};
    const auto scalar_available=[](const SignedProbe& q) {
        return q.status!=SdfStatus::OutsideBand && q.status!=SdfStatus::SaturatedInterior;
    };
    const auto unresolved=[&]() { result.status=SdfStatus::ProjectionUnresolved;return result; };
    // Every half-grid cell lies within one physical voxel. Its quantized field
    // has a consistent sign; a first zero therefore occurs on a cell boundary.
    // Over length 6h, a unit ray crosses at most 3+12*sqrt(3)<24 such planes.
    // The explicit 32-step budget allows ties without an unbounded root search.
    for(unsigned step=0;step<32;++step) {
        const double t=std::min({next[0],next[1],next[2]});
        if(!std::isfinite(t) || t<=0 || t>limit) return unresolved();
        Vec3 point=p+normal*t;
        for(std::size_t axis=0;axis<3;++axis) if(std::abs(next[axis]-t)<=zero_tolerance) {
            point[axis]=boundary[axis]*field_spacing_;
            boundary[axis]+=direction[axis];
            next[axis]=(boundary[axis]*field_spacing_-p[axis])/normal[axis];
        }
        const auto at_boundary=probe(point);
        if(!scalar_available(at_boundary)) return unresolved();
        if(std::abs(at_boundary.field_value)<=zero_tolerance) {
            // A zero at a diagonal/tangent voxel touch need not be an exit.
            // Inspect the next open interval. Do not skip a touch to select a
            // later lobe, and do not invent an exterior result on a zero plateau.
            const double end=std::min(limit,std::min({next[0],next[1],next[2]}));
            if(end<=t) return unresolved();
            const auto after=probe(p+normal*((t+end)*0.5));
            if(!scalar_available(after) || after.field_value<=zero_tolerance) return unresolved();
            result.distance=-t;
            return result;
        }
        // A positive cell-boundary value without a zero contradicts the
        // boundary-aligned sign contract; report it instead of stepping over it.
        if(at_boundary.field_value>0) return unresolved();
    }
    return unresolved();
}

bool CollisionShape::hasBoundaryTile(unsigned i,int plane,int j,int k) const {
    const auto& planes=projection_planes_[i];
    const auto pi=std::lower_bound(planes.begin(),planes.end(),plane,
        [](const ProjectionPlane& e,int a){return e.plane<a;});
    if(pi==planes.end() || pi->plane!=plane)return false;
    const auto& tiles=projection_tiles_[i];
    const auto begin=tiles.begin()+static_cast<std::ptrdiff_t>(pi->first);
    const auto end=begin+static_cast<std::ptrdiff_t>(pi->count);
    const auto it=std::lower_bound(begin,end,std::pair{j,k},[](const ProjectionTile& e,auto key){
        return e.j<key.first || (e.j==key.first && e.k<key.second);
    });
    return it!=end && it->j==j && it->k==k && it->kind==ProjectionTileKind::Boundary;
}

SdfQuery CollisionShape::projectInside(Vec3 p,const SdfQuery& raw) const {
    return projectFor<false>(p,raw);
}

template<bool pair_work>
SdfQuery CollisionShape::projectFor(Vec3 p,const SdfQuery& raw) const {
    if(raw.status!=SdfStatus::Valid || raw.boundary_normal || raw.field_value>=0)return raw;
    unsigned attempted=0;
    SdfQuery certified;
    const bool shortcut=pair_work && nearest_binary64_field_ && boundedFieldArithmetic() &&
        field_spacing_>=0x1p-17 && field_spacing_<=0x1p15 &&
        dimensions_.x<=32768 && dimensions_.y<=32768 && dimensions_.z<=32768;
    const auto cached=[&](unsigned i,int plane,int j,int k) {return hasBoundaryTile(i,plane,j,k);};
    if(shortcut && fixed_work::exitCell(p,raw,certified,field_spacing_,dimensions_,table_dimensions_,
                                   sdf_bricks_,sdf_table_,cached,attempted)) {
        certified.projection_face_tests+=attempted;
        return certified;
    }
    SdfQuery result=traceFirstExit(p,raw);
    result.projection_face_tests+=attempted;
    if(result.status!=SdfStatus::Valid)return result;
    const double seed_distance=-result.distance;
    const double tolerance=1e-12*h_+64*std::numeric_limits<double>::epsilon()
        *std::max({h_,std::abs(p.x),std::abs(p.y),std::abs(p.z),seed_distance});
    const auto unresolved=[&]() {result.status=SdfStatus::ProjectionUnresolved;return result;};
    if(!(seed_distance>0) || seed_distance>reliable_band_voxels*h_+tolerance)return unresolved();

    // Certificates come from the same four quantized zero nodes and fixed
    // opposite-sign probes as the original grid search. The immutable shape
    // builds them once. Keep the original query domain, strict tie order, exit
    // radius and final verification; no occupancy normal supplies a response.
    const double radius=seed_distance+tolerance;
    const double radius_squared=radius*radius;
    std::array<int,3> first{},last{};
    for(std::size_t axis=0;axis<3;++axis) {
        first[axis]=static_cast<int>(std::floor((p[axis]-radius)/field_spacing_))-1;
        last[axis]=static_cast<int>(std::ceil((p[axis]+radius)/field_spacing_))+1;
    }
    const auto probe=[&](Vec3 point) {return projectionProbe(point,result);};
    const auto scalar_available=[](const SignedProbe& query) {
        return query.status!=SdfStatus::OutsideBand && query.status!=SdfStatus::SaturatedInterior;
    };
    double best_squared=std::numeric_limits<double>::infinity();
    Vec3 closest{};
    bool found=false;
    // Strict fast path: the radius ball touches just one half-grid
    // plane, in the interior of one tile. Use exactly the certified tile
    // from the existing cache; don't infer an exposed face from occupancy.
    const auto isolated=[&]() {
        const unsigned bits=unsigned(last[0]-first[0]==4)
            |(unsigned(last[1]-first[1]==4)<<1)|(unsigned(last[2]-first[2]==4)<<2);
        if(!std::has_single_bit(bits))return false;
        const unsigned axis=std::countr_zero(bits),u=(axis+1)%3,v=(axis+2)%3;
        if(last[u]-first[u]!=3 || last[v]-first[v]!=3)return false;
        for(unsigned i=0;i<3;++i) {
            const double lo=(first[i]+1)*field_spacing_-p[i];
            const double hi=(last[i]-1)*field_spacing_-p[i];
            if(!(lo<0 && hi>0 && lo*lo>radius_squared && hi*hi>radius_squared))return false;
        }
        const int plane=first[axis]+2,j=first[u]+1,k=first[v]+1;
        Vec3 point=p;point[axis]=plane*field_spacing_;
        const double d2=lengthSquared(point-p);
        if(!(d2>0 && d2<=radius_squared))return false;
        if(!hasBoundaryTile(axis,plane,j,k))return false;
        ++result.projection_face_tests;
        closest=point;best_squared=d2;found=true;
        return true;
    };
    if(!shortcut || !isolated())for(unsigned axis=0;axis<3;++axis) {
        const unsigned u=(axis+1)%3,v=(axis+2)%3;
        const auto& planes=projection_planes_[axis];const auto& tiles=projection_tiles_[axis];
        const auto& rows=projection_rows_[axis];
        auto plane_it=std::lower_bound(planes.begin(),planes.end(),first[axis],
            [](const ProjectionPlane& plane,int value){return plane.plane<value;});
        for(;plane_it!=planes.end()&&plane_it->plane<=last[axis];++plane_it) {
            const int plane=plane_it->plane;
            Vec3 plane_delta{};
            plane_delta[axis]=plane*field_spacing_-p[axis];
            const double plane_squared=lengthSquared(plane_delta);
            if(plane_squared>radius_squared || plane_squared>=best_squared) {
                ++result.projection_pruned_planes;
                continue;
            }
            const auto row_begin=rows.begin()+static_cast<std::ptrdiff_t>(plane_it->row_first);
            const auto row_end=row_begin+static_cast<std::ptrdiff_t>(plane_it->row_count);
            auto row_it=std::lower_bound(row_begin,row_end,first[u],
                [](const ProjectionRow& row,int value){return row.j<value;});
            for(;row_it!=row_end&&row_it->j<=last[u];++row_it) {
                const int j=row_it->j;
                // The original leaf expression is x*x+y*y+z*z in this order.
                // Omitting a nonnegative component with a literal zero gives
                // a monotone lower bound without reassociating those sums.
                Vec3 row_delta=plane_delta;
                row_delta[u]=std::clamp(p[u],j*field_spacing_,(j+1)*field_spacing_)-p[u];
                const double row_squared=lengthSquared(row_delta);
                if(row_squared>radius_squared || row_squared>=best_squared) {
                    ++result.projection_pruned_rows;
                    continue;
                }
                const auto begin=tiles.begin()+static_cast<std::ptrdiff_t>(row_it->first);
                const auto end=begin+static_cast<std::ptrdiff_t>(row_it->count);
                auto tile_it=std::lower_bound(begin,end,first[v],
                    [](const ProjectionTile& tile,int value){return tile.k<value;});
                for(;tile_it!=end&&tile_it->k<=last[v];++tile_it) {
                    const int k=tile_it->k;
                    ++result.projection_face_tests;
                    Vec3 point{};point[axis]=plane*field_spacing_;
                    point[u]=std::clamp(p[u],j*field_spacing_,(j+1)*field_spacing_);
                    point[v]=std::clamp(p[v],k*field_spacing_,(k+1)*field_spacing_);
                    const double squared=lengthSquared(point-p);
                    if(squared>radius_squared || squared>=best_squared)continue;
                    if(tile_it->kind==ProjectionTileKind::UnavailableSign)return unresolved();
                    closest=point;best_squared=squared;found=true;
                }
            }
        }
    }
    if(!found || !(best_squared>0))return unresolved();
    const double distance=std::sqrt(best_squared);
    if(distance>seed_distance+tolerance)return unresolved();
    const Vec3 normal=(closest-p)/distance;
    if(!finite(normal))return unresolved();

    // A stationary/nearest zero alone is insufficient at a touching or
    // nonmanifold boundary. Verify the FIRST genuine outward exit along the
    // selected direction, and validate the actual anchor emitted to callers.
    // A strictly axial ray visits one boundary sequence. Still sample
    // the snapped crossing, inspect the next open interval, and separately
    // check the emitted point unless it has exactly the crossing words.
    const auto axial=[&]() {
        const unsigned bits=unsigned(normal.x!=0)|(unsigned(normal.y!=0)<<1)|(unsigned(normal.z!=0)<<2);
        if(!std::has_single_bit(bits))return false;
        const unsigned i=std::countr_zero(bits);
        const int sign=normal[i]>0?1:-1;
        const double coordinate=p[i]/field_spacing_;
        int boundary=sign>0?static_cast<int>(std::floor(coordinate))+1
                           :static_cast<int>(std::ceil(coordinate))-1;
        double t=(boundary*field_spacing_-p[i])/normal[i];
        if(t<=0) {
            boundary+=sign;
            t=(boundary*field_spacing_-p[i])/normal[i];
        }
        const double limit=reliable_band_voxels*h_,zero=1e-12*h_;
        if(!(t>0 && t<=limit && std::abs(distance-t)<=tolerance))return false;
        Vec3 cross=p+normal*t;
        cross[i]=boundary*field_spacing_;
        const double end=std::min(limit,((boundary+sign)*field_spacing_-p[i])/normal[i]);
        if(!(end>t))return false;
        const auto on=probe(cross);
        if(!scalar_available(on) || !(std::abs(on.field_value)<=zero))return false;
        const auto after=probe(p+normal*((t+end)*0.5));
        if(!scalar_available(after) || !(after.field_value>zero))return false;
        const Vec3 emitted=p+normal*distance;
        if(!fixed_work::SampleAliases::identical(emitted,cross)) {
            const auto q=probe(emitted);
            if(!scalar_available(q) || !(std::abs(q.field_value)<=tolerance))return false;
        }
        return true;
    };
    if(!shortcut || !axial()) {
        SdfQuery verification_input=raw;
        verification_input.normal_local=normal;
        verification_input.field_probes=0;verification_input.projection_probes=0;
        verification_input.projection_face_tests=0;
        verification_input.scalar_field_probes=0;verification_input.full_field_probes=0;
        verification_input.projection_pruned_planes=0;verification_input.projection_pruned_rows=0;
        const SdfQuery verification=traceFirstExit(p,verification_input);
        result.field_probes+=verification.field_probes;
        result.projection_probes+=verification.projection_probes;
        result.scalar_field_probes+=verification.scalar_field_probes;
        result.full_field_probes+=verification.full_field_probes;
        if(verification.status!=SdfStatus::Valid
           ||std::abs(verification.distance+distance)>tolerance)return unresolved();
        const Vec3 emitted=p+normal*distance;
        const auto boundary=probe(emitted);
        if(!scalar_available(boundary)||std::abs(boundary.field_value)>tolerance)return unresolved();
    }
    result.normal_local=normal;
    result.distance=-distance;
    return result;
}

SdfQuery CollisionShape::querySdf(Vec3 p) const {
    return projectInside(p,evaluateField(p));
}

#if defined(VOXICS_PRP03_STENCIL_ATLAS) && VOXICS_PRP03_STENCIL_ATLAS
bool CollisionShape::stencilAtlasAvailable() { return atlas::supported() && boundedFieldArithmetic(); }
#endif

std::size_t CollisionShape::memoryBytes() const {
    return sizeof(*this)+sdf_table_.capacity()*sizeof(std::int32_t)
        +sdf_bricks_.capacity()*sizeof(SdfBrick)+samples_.capacity()*sizeof(SurfaceSample)
        +groups_.capacity()*sizeof(SurfaceSampleGroup)+occupancy_table_.capacity()*sizeof(std::int32_t)
        +occupancy_.capacity()*sizeof(std::array<std::uint64_t,8>)+patches_.capacity()*sizeof(SurfacePatch)
#if defined(VOXICS_PRP03_STENCIL_ATLAS) && VOXICS_PRP03_STENCIL_ATLAS
        +projectionCacheBytes()+bank_.capacity()*sizeof(std::uint64_t);
#else
        +projectionCacheBytes();
#endif
}

ContactManifold collide(const CollisionBodyView& a,const CollisionBodyView& b,double margin,
                        NarrowphaseStats& stats,double priority_margin,
                        std::vector<Contact>* candidates_out,const ManifoldHistory* history) {
    if(!a.shape||!b.shape) throw std::invalid_argument("null collision shape");
    if(!std::isfinite(margin)||margin<0) throw std::invalid_argument("invalid contact margin");
    if(std::isnan(priority_margin)||priority_margin<0) throw std::invalid_argument("invalid contact priority margin");
    if(margin>CollisionShape::reliable_band_voxels*std::min(a.shape->voxelSize(),b.shape->voxelSize()))
        throw std::invalid_argument("contact margin exceeds reliable six-voxel SDF band");
    if(candidates_out)candidates_out->clear();
    if(a.shape->surfaceSamples().empty()||b.shape->surfaceSamples().empty()) return {};
    if(!transformed(a.shape->localBounds(),a.transform).expanded(margin).overlaps(
            transformed(b.shape->localBounds(),b.transform))) return {};
    std::vector<Contact> candidates;
    candidates.reserve(64);
    const auto directional=[&](const CollisionBodyView& source,const CollisionBodyView& target,bool reverse) {
        const Transform relative{target.transform.inverse(source.transform.position),
            conjugate(target.transform.rotation)*source.transform.rotation};
        const Transform target_in_source{source.transform.inverse(target.transform.position),
            conjugate(source.transform.rotation)*target.transform.rotation};
        const Aabb target_bounds=target.shape->localBounds().expanded(margin);
        const Aabb region=transformed(target_bounds,target_in_source);
        const auto& samples=source.shape->surfaceSamples();
        const auto query=[&](Vec3 target_point) {
            const SdfQuery q=target.shape->evaluateField(target_point);
            stats.sdf_queries+=q.field_probes;
            stats.scalar_field_probes+=q.scalar_field_probes;
            stats.full_field_probes+=q.full_field_probes;
            if(q.boundary_normal) ++stats.boundary_normal_queries;
            return q;
        };
        const auto scalar_query=[&](Vec3 target_point) {
            const SdfQuery q=target.shape->evaluateScalar(target_point);
            stats.sdf_queries+=q.field_probes;
            stats.scalar_field_probes+=q.scalar_field_probes;
            stats.full_field_probes+=q.full_field_probes;
            if(q.boundary_normal) ++stats.boundary_normal_queries;
            return q;
        };
        const auto emit=[&](const SurfaceSample& sample,Vec3 target_point,const SdfQuery& raw) {
            // Optimization uses the raw scalar and its derivative. Only a final
            // penetrating witness needs the bounded surface-exit projection.
            SdfQuery q=target.shape->projectFor<fixed_work::enabled>(target_point,raw);
            stats.sdf_queries+=q.projection_probes;
            stats.projection_probes+=q.projection_probes;
            stats.projection_face_tests+=q.projection_face_tests;
            // The raw query was already accounted by query(). projectInside
            // inherits it, so add only the work performed after that input.
            stats.scalar_field_probes+=q.scalar_field_probes-raw.scalar_field_probes;
            stats.full_field_probes+=q.full_field_probes-raw.full_field_probes;
            stats.projection_pruned_planes+=q.projection_pruned_planes-raw.projection_pruned_planes;
            stats.projection_pruned_rows+=q.projection_pruned_rows-raw.projection_pruned_rows;
            if(q.distance>margin) return;
            const auto record_invalid=[&](const SdfQuery& invalid) {
                if(stats.invalid_gradients+stats.saturated_queries+stats.outside_band_queries+stats.projection_failures==0) {
                    stats.first_invalid_feature=sample.feature_id;
                    stats.first_invalid_query=target_point;
                    stats.first_invalid_distance=invalid.distance;
                    stats.first_invalid_status=invalid.status;
                    stats.first_invalid_reverse=reverse;
                }
                if(invalid.status==SdfStatus::DegenerateGradient) ++stats.invalid_gradients;
                else if(invalid.status==SdfStatus::SaturatedInterior) ++stats.saturated_queries;
                else if(invalid.status==SdfStatus::ProjectionUnresolved) ++stats.projection_failures;
                else ++stats.outside_band_queries;
            };
            if(q.status!=SdfStatus::Valid) {
                record_invalid(q);
                return;
            }
            Vec3 n=rotate(target.transform.rotation,q.normal_local);
            const auto source_compatible=[&](Vec3 target_normal) {
                return sourceConeCompatible(sample,-inverseRotate(source.transform.rotation,
                    rotate(target.transform.rotation,target_normal)));
            };
            if(!source_compatible(q.normal_local)) {
                if(q.distance>=0) {
                    ++stats.rejected_speculative_normals;
                    return;
                }
                // A patch's minimum can have a source-compatible raw FIELD
                // derivative while the nearest certified exit switches to an
                // incompatible side face. Preserve that derivative only with a
                // verified first outward exit. This is an SDF ray constraint,
                // not an exact common-normal closest-feature or MTD result.
                if(raw.status!=SdfStatus::Valid || raw.field_value>=0
                   ||!source_compatible(raw.normal_local)) {
                    ++stats.rejected_penetrating_normals;
                    return;
                }
                SdfQuery recovered=target.shape->traceFirstExit(target_point,raw);
                stats.sdf_queries+=recovered.projection_probes;
                stats.projection_probes+=recovered.projection_probes;
                stats.scalar_field_probes+=recovered.scalar_field_probes-raw.scalar_field_probes;
                stats.full_field_probes+=recovered.full_field_probes-raw.full_field_probes;
                bool verified=recovered.status==SdfStatus::Valid && recovered.distance<0
                    &&source_compatible(recovered.normal_local);
                if(verified) {
                    const Vec3 anchor=target_point-recovered.normal_local*recovered.distance;
                    const SdfQuery boundary=target.shape->evaluateScalar(anchor);
                    stats.sdf_queries+=boundary.field_probes;
                    stats.projection_probes+=boundary.field_probes;
                    stats.scalar_field_probes+=boundary.scalar_field_probes;
                    stats.full_field_probes+=boundary.full_field_probes;
                    const double tolerance=1e-12*target.shape->voxelSize()
                        +64*std::numeric_limits<double>::epsilon()*std::max({target.shape->voxelSize(),
                          std::abs(target_point.x),std::abs(target_point.y),std::abs(target_point.z),
                          -recovered.distance});
                    verified=finite(anchor) && boundary.status!=SdfStatus::OutsideBand
                        &&boundary.status!=SdfStatus::SaturatedInterior
                        &&std::isfinite(boundary.field_value)&&std::abs(boundary.field_value)<=tolerance;
                }
                if(!verified) {
                    ++stats.compatible_exit_failures;
                    recovered.status=SdfStatus::ProjectionUnresolved;
                    record_invalid(recovered);
                    return;
                }
                ++stats.compatible_exit_recoveries;
                q=recovered;
                n=rotate(target.transform.rotation,q.normal_local);
            }
            Contact contact;
            contact.separation=q.distance;
            contact.feature_id=sample.feature_id|(reverse?(std::uint64_t{1}<<63):0);
            if(reverse) {
                contact.local_a=target_point-q.normal_local*q.distance;
                contact.local_b=sample.local_position;
                contact.normal=-n;
            } else {
                contact.local_a=sample.local_position;
                contact.local_b=target_point-q.normal_local*q.distance;
                contact.normal=n;
            }
            candidates.push_back(contact);
        };
        fixed_work::SampleAliases aliases(source.shape->dimensions_);
#if defined(VOXICS_PRP03_STENCIL_ATLAS) && VOXICS_PRP03_STENCIL_ATLAS
        const auto dispatch_sample=[&](const SurfaceSample& sample,Vec3 p,const SdfQuery& value) {
            const auto count=candidates.size(),recoveries=stats.compatible_exit_recoveries;
            emit(sample,p,value);
            if(fixed_work::enabled && candidates.size()!=count && stats.compatible_exit_recoveries==recoveries)
                aliases.remember(sample,candidates.size());
        };
        const auto& grid_for_samples=*target.shape;
        const bool can_sample=grid_for_samples.bank_.size()==4096 && boundedFieldArithmetic() && atlas::supported();
        atlas::Samples sampled;
        const auto flush_samples=[&] {
            if(!sampled.size)return;
            const auto active=atlas::sample(sampled,grid_for_samples.bank_,grid_for_samples.h_,grid_for_samples.field_spacing_);
            stats.sdf_queries+=sampled.size;
            stats.full_field_probes+=sampled.size;
            for(unsigned j=0;j<sampled.size;++j) {
                const auto p=sampled.at(j);
                if(active&(1u<<j))dispatch_sample(*sampled.source[j],p,sampled.get(j));
                else dispatch_sample(*sampled.source[j],p,query(p));
            }
            sampled.size=0;
        };
        for(const SurfaceSampleGroup& group:source.shape->surfaceGroups()) {
            if(!group.bounds.overlaps(region)) continue;
            for(std::size_t i=group.first;i<group.first+group.count;++i) {
                const SurfaceSample& sample=samples[i];
                const Vec3 target_point=relative.apply(sample.local_position);
                if(!target_bounds.contains(target_point)) continue;
                if(can_sample) {
                    sampled.add(sample,target_point);
                    if(sampled.size==8)flush_samples();
                }else dispatch_sample(sample,target_point,query(target_point));
            }
        }
        flush_samples();
#else
        for(const SurfaceSampleGroup& group:source.shape->surfaceGroups()) {
            if(!group.bounds.overlaps(region)) continue;
            for(std::size_t i=group.first;i<group.first+group.count;++i) {
                const SurfaceSample& sample=samples[i];
                const Vec3 target_point=relative.apply(sample.local_position);
                if(!target_bounds.contains(target_point)) continue;
                const auto count=candidates.size(),recoveries=stats.compatible_exit_recoveries;
                emit(sample,target_point,query(target_point));
                if(fixed_work::enabled && candidates.size()!=count && stats.compatible_exit_recoveries==recoveries)
                    aliases.remember(sample,candidates.size());
            }
        }
#endif
        // Local projected descent over an exposed rectangle also searches its
        // boundary edges. Five deterministic seeds select the initial point.
        // This bounded local method does NOT certify a global minimum/CCD.
        const double source_h=source.shape->voxelSize(),inverse_h=1./source_h;
        const std::array<Vec3,3> rotated_axes{
            rotate(relative.rotation,{source_h,0,0}),
            rotate(relative.rotation,{0,source_h,0}),
            rotate(relative.rotation,{0,0,source_h})};
        const auto edge_axis=[](Vec3 edge)->std::size_t {
            return edge.x!=0?0:(edge.y!=0?1:2);
        };
        const CollisionShape& grid=*target.shape;
        const fixed_work::PatchField field{grid.h_,grid.field_spacing_,grid.dimensions_,grid.table_dimensions_,
            grid.sdf_bricks_,grid.sdf_table_,fixed_work::enabled && boundedFieldArithmetic() && grid.h_>=0x1p-16 && grid.h_<=0x1p16 &&
            grid.dimensions_.x<=(1<<20) && grid.dimensions_.y<=(1<<20) && grid.dimensions_.z<=(1<<20)};
#if defined(VOXICS_PRP03_STENCIL_ATLAS) && VOXICS_PRP03_STENCIL_ATLAS
        const auto consume=[&](const SurfacePatch& patch,Vec3 origin,Vec3 edge_u,Vec3 edge_v,
                               double best_u,double best_v) {
            ++stats.optimized_patches;
            if(best_u<0) {
                best_u=.5;best_v=.5;
#else
        for(const SurfacePatch& patch:source.shape->surfacePatches()) {
            const Aabb bounds{patch.origin,patch.origin+patch.edge_u+patch.edge_v};
            if(!bounds.overlaps(region)) continue;
            const Vec3 origin=relative.apply(patch.origin);
            // Reuse the same rotate expression on the same axis vector. The
            // final source witness still uses its original quaternion path.
            const Vec3 edge_u=rotated_axes[edge_axis(patch.edge_u)];
            const Vec3 edge_v=rotated_axes[edge_axis(patch.edge_v)];
            double best_u=0.5,best_v=0.5;
            {
#endif
                Vec3 best_point=origin+edge_u*best_u+edge_v*best_v;
                auto seed=field.scalar(best_point,stats,scalar_query);
                for(unsigned corner=0;corner<4;++corner) {
                    const double u=(corner&1)?1.0:0.0,v=(corner&2)?1.0:0.0;
                    const Vec3 point=origin+edge_u*u+edge_v*v;
                    const auto q=field.scalar(point,stats,scalar_query);
                    if(q.value<seed.value) {
                        seed=q;best_u=u;best_v=v;best_point=point;
                    }
                }
                auto best=field.slope(best_point,seed,stats,query);
#if !defined(VOXICS_PRP03_STENCIL_ATLAS) || !VOXICS_PRP03_STENCIL_ATLAS
                ++stats.optimized_patches;
#endif
                bool terminated=false;
                for(unsigned iteration=0;iteration<8;++iteration) {
                    if(best.status!=SdfStatus::Valid) { terminated=true;break; }
                    const double du=dot(best.field_gradient,edge_u),dv=dot(best.field_gradient,edge_v);
                    double alpha=inverse_h;
                    bool accepted=false;
                    for(unsigned backtrack=0;backtrack<8;++backtrack) {
                        const double u=std::clamp(best_u-alpha*du,0.0,1.0);
                        const double v=std::clamp(best_v-alpha*dv,0.0,1.0);
                        const double delta_u=u-best_u,delta_v=v-best_v;
                        if(delta_u*delta_u+delta_v*delta_v<1e-16) { terminated=true;break; }
                        const Vec3 point=origin+edge_u*u+edge_v*v;
                        const auto q=field.scalar(point,stats,scalar_query);
                        if(q.value<=best.field_value+1e-4*(du*delta_u+dv*delta_v)) {
                            best=field.slope(point,q,stats,query);best_u=u;best_v=v;accepted=true;break;
                        }
                        alpha*=0.5;
                    }
                    if(terminated) break;
                    if(!accepted) { ++stats.patch_search_limit_hits;terminated=true;break; }
                }
                if(!terminated) ++stats.patch_search_limit_hits;
            }
            const Vec3 position=patch.origin+patch.edge_u*best_u+patch.edge_v*best_v;
            // A patch identifies a stable feature family, not an exact sliding
            // witness. Warm-start matching separately guards both local anchors,
            // shape revisions and normal direction, with one old row per match.
            const std::uint64_t id=(std::uint64_t{1}<<62)|patch.feature_id;
            std::uint8_t mask=patch.incident_normal_mask;
            const bool u_edge=best_u==0||best_u==1,v_edge=best_v==0||best_v==1;
            if(u_edge&&v_edge)mask=patch.corner_masks[(best_u==1?1U:0U)|(best_v==1?2U:0U)];
            else if(u_edge)mask=patch.edge_masks[best_u==1?1U:0U];
            else if(v_edge)mask=patch.edge_masks[best_v==1?3U:2U];
            // Use exactly the stored witness transform for the final query;
            // reordered affine arithmetic can otherwise disagree at a zero.
            if(fixed_work::enabled && u_edge && v_edge) {
                const auto du=aliases.stride[edge_axis(patch.edge_u)],dv=aliases.stride[edge_axis(patch.edge_v)];
                const auto key=patch.feature_id+(best_u==1?du:-du)+(best_v==1?dv:-dv);
#if defined(VOXICS_PRP03_STENCIL_ATLAS) && VOXICS_PRP03_STENCIL_ATLAS
                if(aliases.copy(candidates,reverse,position,key,id,mask))return;
            } else if(fixed_work::enabled && best_u==0.5 && best_v==0.5 &&
                      aliases.copy(candidates,reverse,position,patch.feature_id,id,mask))return;
#else
                if(aliases.copy(candidates,reverse,position,key,id,mask))continue;
            } else if(fixed_work::enabled && best_u==0.5 && best_v==0.5 &&
                      aliases.copy(candidates,reverse,position,patch.feature_id,id,mask))continue;
#endif
            const Vec3 target_point=relative.apply(position);
            emit({position,id,mask},target_point,query(target_point));
#if defined(VOXICS_PRP03_STENCIL_ATLAS) && VOXICS_PRP03_STENCIL_ATLAS
        };
        const bool dense=field.eligible && grid.bank_.size()==4096 &&
                         source_h>=0x1p-16 && source_h<=0x1p16 && atlas::supported();
        atlas::Request work;
        const auto flush=[&] {
            if(!work.count)return;
            atlas::solve(work,grid.bank_,grid.h_,grid.field_spacing_,inverse_h,stats);
            for(unsigned slot=0;slot<work.count;++slot)
                consume(*work.source[slot],work.at(0,slot),work.at(3,slot),work.at(6,slot),work.u[slot],work.v[slot]);
            work.count=0;
        };
        for(const SurfacePatch& patch:source.shape->surfacePatches()) {
            const Aabb bounds{patch.origin,patch.origin+patch.edge_u+patch.edge_v};
            if(!bounds.overlaps(region)) continue;
            const Vec3 origin=relative.apply(patch.origin);
            // Reuse the same rotate expression on the same axis vector. The
            // final source witness still uses its original quaternion path.
            const Vec3 edge_u=rotated_axes[edge_axis(patch.edge_u)];
            const Vec3 edge_v=rotated_axes[edge_axis(patch.edge_v)];

            if(dense) {
                work.push(patch,origin,edge_u,edge_v);
                if(work.count==atlas::capacity)flush();
            } else consume(patch,origin,edge_u,edge_v,-1,0);
        }
        flush();
#else
        }
#endif
    };
    directional(a,b,false);
    directional(b,a,true);
    stats.candidate_contacts+=candidates.size();
    if(candidates_out)*candidates_out=candidates;
    return reduceContacts(candidates,a.transform,stats,std::min(priority_margin,margin),history);
}

} // namespace voxics
