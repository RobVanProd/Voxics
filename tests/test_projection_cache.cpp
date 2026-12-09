// Exact cache equivalence against the dense projector frozen at 49cec93.
// The independent exposed-voxel-rectangle oracle below also checks geometry;
// the old projector alone is not an independent correctness oracle.
#include "voxics/world.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace voxics {
struct ProjectionCacheTestAccess {
    static SdfQuery raw(const CollisionShape& shape,Vec3 p) {
        return shape.evaluateField(p);
    }
    static SdfQuery cached(const CollisionShape& shape,Vec3 p,const SdfQuery& raw) {
        return shape.projectInside(p,raw);
    }
    static SdfQuery seed(const CollisionShape& shape,Vec3 p,const SdfQuery& raw) {
        return shape.traceFirstExit(p,raw);
    }
    static SdfQuery reference(const CollisionShape& shape,Vec3 p) {
        return reference(shape,p,shape.evaluateField(p));
    }
    static SdfQuery reference(const CollisionShape& shape,Vec3 p,const SdfQuery& raw) {
        const double h_=shape.h_,field_spacing_=shape.field_spacing_;
        const auto& table_dimensions_=shape.table_dimensions_;
        const auto& sdf_table_=shape.sdf_table_;
        const auto& sdf_bricks_=shape.sdf_bricks_;
        constexpr double reliable_band_voxels=CollisionShape::reliable_band_voxels;
        const auto floorDiv8=[](int x) { return x>=0?x/8:-((-x+7)/8); };
        const auto index3=[](IVec3 p,IVec3 dimensions) {
            return static_cast<std::size_t>(p.x)+static_cast<std::size_t>(dimensions.x)
                *(static_cast<std::size_t>(p.y)+static_cast<std::size_t>(dimensions.y)*static_cast<std::size_t>(p.z));
        };
        const auto traceFirstExit=[&](Vec3 point,const SdfQuery& input) {
            return shape.traceFirstExit(point,input);
        };
        const auto evaluateField=[&](Vec3 point) { return shape.evaluateField(point); };
        // Unchanged ordered dense enumeration from the frozen Attempt 1.
        // Shared field evaluation/exit tracing are outside this optimization.

        if(raw.status!=SdfStatus::Valid || raw.boundary_normal || raw.field_value>=0)return raw;
        SdfQuery result=traceFirstExit(p,raw);
        if(result.status!=SdfStatus::Valid)return result;
        const double seed_distance=-result.distance;
        const double tolerance=1e-12*h_+64*std::numeric_limits<double>::epsilon()
            *std::max({h_,std::abs(p.x),std::abs(p.y),std::abs(p.z),seed_distance});
        const auto unresolved=[&]() {result.status=SdfStatus::ProjectionUnresolved;return result;};
        if(!(seed_distance>0) || seed_distance>reliable_band_voxels*h_+tolerance)return unresolved();

        // The h/2 field grid aligns with physical voxel boundaries. A half-grid
        // cell lies entirely in one voxel, so its nonzero nodes have one sign.
        // A true boundary tile has four zero nodes and changes sign across its
        // interior. Search these finite FIELD tiles inside the known exit radius;
        // no occupancy bits or raw voxel-face normals supply the response.
        const double radius=seed_distance+tolerance;
        const double radius_squared=radius*radius;
        std::array<int,3> first{},last{};
        for(std::size_t axis=0;axis<3;++axis) {
            first[axis]=static_cast<int>(std::floor((p[axis]-radius)/field_spacing_))-1;
            last[axis]=static_cast<int>(std::ceil((p[axis]+radius)/field_spacing_))+1;
        }
        const auto node=[&](IVec3 cell)->std::optional<std::int8_t> {
            ++result.field_probes;++result.projection_probes;
            const IVec3 raw_brick{floorDiv8(cell.x),floorDiv8(cell.y),floorDiv8(cell.z)};
            const IVec3 brick=raw_brick+IVec3{2,2,2};
            if(brick.x<0||brick.y<0||brick.z<0 || brick.x>=table_dimensions_.x
               ||brick.y>=table_dimensions_.y||brick.z>=table_dimensions_.z)return std::nullopt;
            const auto id=sdf_table_[index3(brick,table_dimensions_)];
            if(id<0)return std::nullopt;
            const IVec3 local{cell.x-raw_brick.x*8+2,cell.y-raw_brick.y*8+2,cell.z-raw_brick.z*8+2};
            return sdf_bricks_[static_cast<std::size_t>(id)].values[
                static_cast<std::size_t>(local.x+12*(local.y+12*local.z))];
        };
        const auto probe=[&](Vec3 point) {
            ++result.field_probes;++result.projection_probes;
            return evaluateField(point);
        };
        const auto scalar_available=[](const SdfQuery& query) {
            return query.status!=SdfStatus::OutsideBand && query.status!=SdfStatus::SaturatedInterior;
        };
        double best_squared=std::numeric_limits<double>::infinity();
        Vec3 closest{};
        bool found=false;
        for(unsigned axis=0;axis<3;++axis) {
            const unsigned u=(axis+1)%3,v=(axis+2)%3;
            for(int plane=first[axis];plane<=last[axis];++plane)
                for(int j=first[u];j<=last[u];++j)
                    for(int k=first[v];k<=last[v];++k) {
                        IVec3 base{};base[axis]=plane;base[u]=j;base[v]=k;
                        Vec3 point{};point[axis]=plane*field_spacing_;
                        point[u]=std::clamp(p[u],j*field_spacing_,(j+1)*field_spacing_);
                        point[v]=std::clamp(p[v],k*field_spacing_,(k+1)*field_spacing_);
                        const double squared=lengthSquared(point-p);
                        if(squared>radius_squared || squared>=best_squared)continue;
                        ++result.projection_face_tests;
                        bool zero_face=true;
                        for(unsigned corner=0;corner<4;++corner) {
                            IVec3 at=base;at[u]+=(corner&1)?1:0;at[v]+=(corner&2)?1:0;
                            const auto value=node(at);
                            if(!value || *value!=0){zero_face=false;break;}
                        }
                        if(!zero_face)continue;
                        Vec3 center{};center[axis]=plane*field_spacing_;
                        center[u]=(j+.5)*field_spacing_;center[v]=(k+.5)*field_spacing_;
                        Vec3 before=center,after=center;
                        before[axis]-=.25*field_spacing_;after[axis]+=.25*field_spacing_;
                        const SdfQuery minus=probe(before),plus=probe(after);
                        if(!scalar_available(minus)||!scalar_available(plus))return unresolved();
                        const bool outward_positive=minus.field_value<0 && plus.field_value>0;
                        const bool outward_negative=minus.field_value>0 && plus.field_value<0;
                        if(!outward_positive && !outward_negative)continue;
                        closest=point;best_squared=squared;found=true;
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
        SdfQuery verification_input=raw;
        verification_input.normal_local=normal;
        verification_input.field_probes=0;verification_input.projection_probes=0;
        verification_input.projection_face_tests=0;
        const SdfQuery verification=traceFirstExit(p,verification_input);
        result.field_probes+=verification.field_probes;
        result.projection_probes+=verification.projection_probes;
        if(verification.status!=SdfStatus::Valid
           ||std::abs(verification.distance+distance)>tolerance)return unresolved();
        const Vec3 emitted=p+normal*distance;
        const SdfQuery boundary=probe(emitted);
        if(!scalar_available(boundary)||std::abs(boundary.field_value)>tolerance)return unresolved();
        result.normal_local=normal;
        result.distance=-distance;
        return result;
    }
    static void removeNegativeXFieldOwner(CollisionShape& shape) {
        // Fault injection only: remove owners for -8 <= field-node x < 0.
        // Positive-X zero-face nodes remain available; their negative-side
        // scalar certificates become unavailable. Retained halos MUST NOT
        // replace a missing canonical owner.
        for(int z=0;z<shape.table_dimensions_.z;++z)
            for(int y=0;y<shape.table_dimensions_.y;++y) {
                const auto at=static_cast<std::size_t>(1+shape.table_dimensions_.x
                    *(y+shape.table_dimensions_.y*z));
                shape.sdf_table_[at]=-1;
            }
        shape.rebuildProjectionCache();
    }
};
} // namespace voxics

using namespace voxics;
namespace {
void require(bool condition,const std::string& message) {
    if(!condition)throw std::runtime_error(message);
}
void near(double actual,double expected,double tolerance,const std::string& message) {
    require(std::isfinite(actual)&&std::abs(actual-expected)<=tolerance,message);
}
bool bits(double a,double b) {
    return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);
}
bool bits(Vec3 a,Vec3 b) {return bits(a.x,b.x)&&bits(a.y,b.y)&&bits(a.z,b.z);}
std::string atPoint(const std::string& label,Vec3 p) {
    std::ostringstream text;
    text<<std::setprecision(17)<<label<<" at "<<p.x<<','<<p.y<<','<<p.z;
    return text.str();
}
void samePhysics(const SdfQuery& actual,const SdfQuery& reference,Vec3 p,
                 const std::string& label) {
    const std::string context=atPoint(label,p);
    require(actual.status==reference.status,context+": status differs");
    require(bits(actual.distance,reference.distance),context+": distance bits differ");
    require(bits(actual.normal_local,reference.normal_local),context+": normal bits differ");
    require(bits(actual.field_value,reference.field_value),context+": raw scalar bits differ");
    require(bits(actual.field_gradient,reference.field_gradient),context+": raw derivative bits differ");
    require(actual.boundary_normal==reference.boundary_normal,context+": boundary-normal flag differs");
    require(bits(p-actual.normal_local*actual.distance,p-reference.normal_local*reference.distance),
            context+": emitted anchor bits differ");
}
BrickMap solid(IVec3 size,double h=.1) {
    BrickMap map(size,h);
    for(int z=0;z<size.z;++z)for(int y=0;y<size.y;++y)for(int x=0;x<size.x;++x)
        map.setVoxel(x,y,z,1);
    return map;
}
double independentBoundarySquared(const BrickMap& map,Vec3 p) {
    // Geometric oracle uses only exposed full-voxel rectangles. It does not
    // read field nodes, zero certificates, caches, or their traversal order.
    constexpr std::array<IVec3,6> neighbors{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
    double best=std::numeric_limits<double>::infinity();
    const double h=map.voxelSize();
    for(const IVec3 voxel:map.surfaceVoxels())for(unsigned face=0;face<6;++face) {
        if(map.occupied(voxel+neighbors[face]))continue;
        Vec3 point{};
        for(unsigned axis=0;axis<3;++axis)
            point[axis]=std::clamp(p[axis],voxel[axis]*h,(voxel[axis]+1)*h);
        const unsigned axis=face/2;
        point[axis]=(voxel[axis]+(face%2==0?1:0))*h;
        best=std::min(best,lengthSquared(point-p));
    }
    return best;
}
struct Totals {
    std::uint64_t queries{},interior_oracles{},runtime_probes{},reference_probes{};
    std::uint64_t cached_tile_tests{},reference_tile_tests{},saved_probe_queries{};
    std::array<std::uint64_t,5> statuses{};
};
SdfQuery compare(const BrickMap& map,const CollisionShape& shape,Vec3 p,
                 const std::string& label,Totals& totals) {
    const auto actual=shape.querySdf(p);
    const auto reference=ProjectionCacheTestAccess::reference(shape,p);
    samePhysics(actual,reference,p,label);
    require(actual.field_probes<=reference.field_probes,atPoint(label,p)+": cache added runtime field work");
    const auto repeated=shape.querySdf(p);
    samePhysics(repeated,actual,p,label+" repeat");
    require(repeated.field_probes==actual.field_probes
            &&repeated.projection_probes==actual.projection_probes
            &&repeated.projection_face_tests==actual.projection_face_tests,
            atPoint(label,p)+": runtime counters are not deterministic");
    ++totals.queries;
    ++totals.statuses[static_cast<std::size_t>(actual.status)];
    totals.runtime_probes+=actual.field_probes;
    totals.reference_probes+=reference.field_probes;
    totals.cached_tile_tests+=actual.projection_face_tests;
    totals.reference_tile_tests+=reference.projection_face_tests;
    totals.saved_probe_queries+=actual.field_probes<reference.field_probes;
    if(actual.status==SdfStatus::Valid&&actual.field_value<0&&actual.distance<0) {
        const std::string context=atPoint(label,p);
        near(actual.distance,-std::sqrt(independentBoundarySquared(map,p)),1e-11,
             context+": interior distance differs from independent voxel rectangles");
        near(length(actual.normal_local),1,1e-12,context+": projected normal is not unit length");
        const Vec3 anchor=p-actual.normal_local*actual.distance;
        near(std::sqrt(independentBoundarySquared(map,anchor)),0,1e-11,
             context+": emitted anchor is not on the independent physical surface");
        ++totals.interior_oracles;
    }
    return actual;
}
std::uint64_t randomState=0x564f58494353504cULL;
double randomUnit() {
    randomState^=randomState<<13;randomState^=randomState>>7;randomState^=randomState<<17;
    return static_cast<double>(randomState>>11)*0x1.0p-53;
}
void checkCacheAccounting(const CollisionShape& shape,const std::string& label) {
    const auto stats=shape.projectionCacheStats();
    require(stats.considered_tiles==shape.sdfBrickCount()*3*512,label+": tile-build count is incomplete");
    require(stats.field_node_reads>=stats.considered_tiles,label+": node reads are undercounted");
    require(stats.scalar_queries%2==0&&stats.scalar_queries>=2*stats.boundary_tiles,
            label+": sign-certificate queries are undercounted");
    require(stats.boundary_tiles>0&&stats.owned_capacity_bytes>0,label+": missing built cache");
    require(std::isfinite(stats.build_ms)&&stats.build_ms>=0,label+": invalid build duration");
    require(shape.memoryBytes()>=sizeof(CollisionShape)+stats.owned_capacity_bytes,
            label+": cache allocations missing from shape memory");
    std::cout<<"projection_cache shape="<<label<<" tiles="<<stats.boundary_tiles
        <<" unavailable="<<stats.unavailable_sign_tiles<<" considered="<<stats.considered_tiles
        <<" build_node_reads="<<stats.field_node_reads<<" build_scalar_queries="<<stats.scalar_queries
        <<" owned_capacity_bytes="<<stats.owned_capacity_bytes<<" shape_bytes="<<shape.memoryBytes()
        <<" cache_build_ms="<<stats.build_ms<<'\n';
}
void corpus(const BrickMap& map,const std::string& label,Totals& totals) {
    const CollisionShape shape(map);
    checkCacheAccounting(shape,label);
    const double h=map.voxelSize();
    const auto dims=map.dimensions();
    const Vec3 extents{dims.x*h,dims.y*h,dims.z*h};
    // Representative interiors, medial points, corners, reentrant seams and
    // far/unallocated queries; all physical outputs, including errors, compare.
    for(Vec3 p:std::vector<Vec3>{{.012,.018,.027},{.025,.025,.032},{.05,.05,.05},
            {.08,.09,.11},{.08,.09,.07},{.799,.181,.11},{0,0,0},{.1,.1,.1},
            {-.001,.047,.053},{-3,-3,-3},{1.65,.15,.15},extents,extents+Vec3{3,3,3}})
        compare(map,shape,p,label+" fixed",totals);
    // Both sides of half-grid and brick-grid boundaries, with exact nextafter
    // neighbors. This catches owner/halo substitutions and tie-order changes.
    for(unsigned axis=0;axis<3;++axis)for(int cell:{0,1,2,7,8,9,15,16,17}) {
        const double edge=cell*(.5*h);
        for(double coordinate:{std::nextafter(edge,-std::numeric_limits<double>::infinity()),
                               edge,std::nextafter(edge,std::numeric_limits<double>::infinity())}) {
            Vec3 p{.037,.061,.083};p[axis]=coordinate;
            compare(map,shape,p,label+" seam",totals);
        }
    }
    for(unsigned sample=0;sample<192;++sample) {
        Vec3 p;
        for(unsigned axis=0;axis<3;++axis)
            p[axis]=-.15*h+randomUnit()*(extents[axis]+.3*h);
        compare(map,shape,p,label+" random",totals);
    }
}
void orderedMissingOwner(Totals& totals) {
    const auto map=solid({1,1,1});
    CollisionShape shape(map);
    ProjectionCacheTestAccess::removeNegativeXFieldOwner(shape);
    require(shape.projectionCacheStats().unavailable_sign_tiles>0,
            "fault injection did not retain unavailable sign-certificate entries");
    for(Vec3 p:std::array<Vec3,2>{{{.012,.018,.027},{.042,.032,.009}}}) {
        auto raw=ProjectionCacheTestAccess::raw(shape,p);
        require(raw.status==SdfStatus::Valid&&raw.field_value<0,"fault query has invalid raw input");
        // Give the unchanged initial trace a supported +Z direction. The X=0
        // tile then fails before later Z tiles are visited. In the second case
        // a later valid Z tile is closer: nearest-first traversal would hide
        // the original ordered failure, despite its seemingly better answer.
        raw.normal_local={0,0,1};
        const auto seed=ProjectionCacheTestAccess::seed(shape,p,raw);
        require(seed.status==SdfStatus::Valid,"fault query failed before certificate search");
        const auto actual=ProjectionCacheTestAccess::cached(shape,p,raw);
        const auto reference=ProjectionCacheTestAccess::reference(shape,p,raw);
        samePhysics(actual,reference,p,"ordered missing owner");
        require(actual.status==SdfStatus::ProjectionUnresolved,
                "cache hid an ordered unavailable-sign failure");
        require(actual.field_probes<reference.field_probes,"fault query did not remove repeated certification");
        ++totals.queries;++totals.statuses[static_cast<std::size_t>(actual.status)];
    }
}
void editsAndReset(Totals& totals) {
    World world;
    const auto id=world.addBody(solid({4,3,3}),{});
    world.captureBaseline();
    const auto baseline_hash=world.stateHash();
    const auto baseline_shape=world.body(id).shape;
    const auto baseline_stats=baseline_shape->projectionCacheStats();
    const Vec3 p{.155,.147,.134};
    const auto before=compare(world.body(id).map,*baseline_shape,p,"before cut",totals);
    require(before.status==SdfStatus::Valid&&before.field_value<0,"baseline edit point is not interior");
    world.cutVoxel(id,{1,1,1});
    const auto edited_shape=world.body(id).shape;
    require(edited_shape!=baseline_shape&&edited_shape->revision()!=baseline_shape->revision(),
            "voxel cut reused a stale collision representation");
    const auto after=compare(world.body(id).map,*edited_shape,p,"after cut",totals);
    require(after.field_value>0,"cut did not change the sampled solid voxel to air");
    checkCacheAccounting(*edited_shape,"edited");
    world.resetBaseline();
    require(world.stateHash()==baseline_hash,"cache changed exact snapshot reset state");
    require(world.body(id).shape==baseline_shape,"reset did not restore the immutable baseline shape");
    const auto restored=compare(world.body(id).map,*world.body(id).shape,p,"after reset",totals);
    samePhysics(restored,before,p,"reset output");
    const auto restored_stats=world.body(id).shape->projectionCacheStats();
    require(restored_stats.boundary_tiles==baseline_stats.boundary_tiles
            &&restored_stats.owned_capacity_bytes==baseline_stats.owned_capacity_bytes,
            "reset did not restore baseline derived geometry cache");

    CollisionShape reusable(world.body(id).map);
    const BrickMap empty({4,3,3},.1);
    reusable.rebuild(empty);
    const auto empty_stats=reusable.projectionCacheStats();
    require(empty_stats.boundary_tiles==0&&empty_stats.unavailable_sign_tiles==0
            &&empty_stats.considered_tiles==0&&empty_stats.field_node_reads==0&&empty_stats.scalar_queries==0,
            "empty rebuild kept stale cache entries/work counts");
    require(reusable.memoryBytes()>=sizeof(CollisionShape)+empty_stats.owned_capacity_bytes,
            "empty rebuild hid retained vector capacity");
    compare(empty,reusable,p,"empty rebuild",totals);
    reusable.rebuild(world.body(id).map);
    const auto rebuilt=compare(world.body(id).map,reusable,p,"refilled rebuild",totals);
    samePhysics(rebuilt,before,p,"rebuilt output");
    checkCacheAccounting(reusable,"rebuilt");
}
} // namespace

int main() {
    try {
        std::cout<<std::setprecision(17);
        Totals totals;
        corpus(solid({1,1,1}),"convex",totals);
        corpus(solid({17,2,2}),"field_seams",totals);
        auto edge=solid({2,2,2});for(int z=0;z<2;++z)edge.setVoxel(1,1,z,0);
        corpus(edge,"concave_edge",totals);
        auto corner=solid({2,2,2});corner.setVoxel(1,1,1,0);
        corpus(corner,"concave_corner",totals);
        BrickMap sparse({33,3,3},.1);
        for(int z=0;z<3;++z)for(int y=0;y<3;++y)for(int x=0;x<33;++x)
            if(x<5||x>27)sparse.setVoxel(x,y,z,1);
        corpus(sparse,"sparse_owners",totals);
        corpus(solid({2,3,2},.075),"fractional_spacing",totals);
        const auto cube_map=solid({1,1,1});const CollisionShape cube(cube_map);
        const auto tie=compare(cube_map,cube,{.025,.025,.032},"axis tie",totals);
        require(tie.status==SdfStatus::Valid,"tie query is unresolved");
        near(length(tie.normal_local-Vec3{-1,0,0}),0,1e-12,"equal X/Y distance lost first-axis priority");
        orderedMissingOwner(totals);
        editsAndReset(totals);
        require(totals.interior_oracles>0&&totals.saved_probe_queries>0,
                "corpus did not exercise projected interiors or remove certification probes");
        require(totals.statuses[static_cast<std::size_t>(SdfStatus::Valid)]>0
                &&totals.statuses[static_cast<std::size_t>(SdfStatus::OutsideBand)]>0
                &&totals.statuses[static_cast<std::size_t>(SdfStatus::DegenerateGradient)]>0
                &&totals.statuses[static_cast<std::size_t>(SdfStatus::ProjectionUnresolved)]>0,
                "differential corpus lacks success, missing-band, medial or unresolved status coverage");
        std::cout<<"PASS projection_cache queries="<<totals.queries
            <<" independent_interior_oracles="<<totals.interior_oracles
            <<" saved_probe_queries="<<totals.saved_probe_queries
            <<" runtime_field_probes="<<totals.runtime_probes<<" reference_field_probes="<<totals.reference_probes
            <<" cached_tile_candidates="<<totals.cached_tile_tests
            <<" reference_tiles_after_radius_filter="<<totals.reference_tile_tests
            <<" statuses=";
        for(auto count:totals.statuses)std::cout<<count<<',';
        std::cout<<" exact_outputs=true edits_and_reset=true ordered_errors=true\n";
        return 0;
    }catch(const std::exception& error) {
        std::cerr<<"FAIL projection_cache: "<<error.what()<<'\n';return 1;
    }
}
