// Cycle 6 query-cost changes: full-field value/status and the original exit
// trace remain differential references. No reference changes a production query.
#include "voxics/collision.hpp"
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace voxics {
struct QueryOptimizationTestAccess {
    static SdfQuery full(const CollisionShape& s,Vec3 p){return s.evaluateField(p);}
    static SdfQuery scalar(const CollisionShape& s,Vec3 p){return s.evaluateScalar(p);}
    static SdfQuery exit(const CollisionShape& s,Vec3 p,const SdfQuery& q){return s.traceFirstExit(p,q);}
    static void fillField(CollisionShape& s,std::int8_t value) {
        for(auto& brick:s.sdf_bricks_)brick.values.fill(value);
    }
    static std::size_t centralOwner(const CollisionShape& s) {
        return static_cast<std::size_t>(2+s.table_dimensions_.x*(2+s.table_dimensions_.y*2));
    }
    static void removeCentralOwner(CollisionShape& s) {
        s.sdf_table_[centralOwner(s)]=-1;
    }
    static void nearClampRamp(CollisionShape& s,std::int8_t clamp) {
        fillField(s,clamp);
        const auto id=s.sdf_table_[centralOwner(s)];
        auto& values=s.sdf_bricks_.at(static_cast<std::size_t>(id)).values;
        for(int z=0;z<12;++z)for(int y=0;y<12;++y)
            values[static_cast<std::size_t>(7+12*(y+12*z))]=
                static_cast<std::int8_t>(clamp>0?clamp-1:clamp+1);
    }
    // Frozen 2b21edcf exit code; full queries at every probe, no scalar fast path.
    static SdfQuery referenceExit(const CollisionShape& shape,Vec3 p,const SdfQuery& raw) {
    const double h_=shape.h_,field_spacing_=shape.field_spacing_;
    constexpr double reliable_band_voxels=CollisionShape::reliable_band_voxels;
    const auto evaluateField=[&](Vec3 point){return shape.evaluateField(point);};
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
    const auto probe=[&](Vec3 point) {
        ++result.field_probes;++result.projection_probes;
        return evaluateField(point);
    };
    const auto scalar_available=[](const SdfQuery& q) {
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
        const SdfQuery at_boundary=probe(point);
        if(!scalar_available(at_boundary)) return unresolved();
        if(std::abs(at_boundary.field_value)<=zero_tolerance) {
            // A zero at a diagonal/tangent voxel touch need not be an exit.
            // Inspect the next open interval. Do not skip a touch to select a
            // later lobe, and do not invent an exterior result on a zero plateau.
            const double end=std::min(limit,std::min({next[0],next[1],next[2]}));
            if(end<=t) return unresolved();
            const SdfQuery after=probe(p+normal*((t+end)*0.5));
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

};
} // namespace voxics

using namespace voxics;
namespace {
using Access=QueryOptimizationTestAccess;
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
bool bits(double a,double b){return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);}
bool bits(Vec3 a,Vec3 b){return bits(a.x,b.x)&&bits(a.y,b.y)&&bits(a.z,b.z);}
bool available(const SdfQuery& q){return q.status!=SdfStatus::OutsideBand&&q.status!=SdfStatus::SaturatedInterior;}
void accounting(const SdfQuery& q) {
    require(q.field_probes==q.scalar_field_probes+q.full_field_probes,
            "scalar/full dispatch counts do not account for every field probe");
}
void samePhysics(const SdfQuery& a,const SdfQuery& b) {
    require(a.status==b.status&&bits(a.distance,b.distance)&&bits(a.normal_local,b.normal_local)
        &&bits(a.field_value,b.field_value)&&bits(a.field_gradient,b.field_gradient)
        &&a.boundary_normal==b.boundary_normal,"full-probe exit reference differs bitwise");
}
BrickMap map(IVec3 size={5,5,5},bool irregular=false) {
    BrickMap result(size,.1);
    for(int z=0;z<size.z;++z)for(int y=0;y<size.y;++y)for(int x=0;x<size.x;++x) {
        const int boundary=(x==0||x==size.x-1)+(y==0||y==size.y-1)+(z==0||z==size.z-1);
        if(!irregular||!(boundary==3||(boundary==2&&(x+3*y+5*z)%4==0)))result.setVoxel(x,y,z,1);
    }
    return result;
}
void scalarMatches(const CollisionShape& shape,Vec3 p) {
    const auto full=Access::full(shape,p),scalar=Access::scalar(shape,p);
    require(bits(full.field_value,scalar.field_value),"scalar value changed floating-point bits");
    require(available(full)==available(scalar),"scalar availability differs from full query");
    accounting(full);accounting(scalar);
    if(scalar.full_field_probes) {
        samePhysics(scalar,full);
        require(scalar.field_probes==2&&scalar.scalar_field_probes==1&&scalar.full_field_probes==1,
                "near-clamp fallback did not count both lookups");
    }
}
void scalarGridAndSeams() {
    std::uint64_t checks=0;
    for(bool irregular:{false,true}) {
        CollisionShape shape(map({5,5,5},irregular));
        for(int z=-2;z<=12;++z)for(int y=-2;y<=12;++y)for(int x=-2;x<=12;++x) {
            scalarMatches(shape,{x*.05,y*.05,z*.05});++checks;
            scalarMatches(shape,{x*.05+.013,y*.05+.021,z*.05+.037});++checks;
        }
        for(double plane:{-.4,0.,.05,.1,.4,.5,.8})for(unsigned axis=0;axis<3;++axis) {
            Vec3 p{.173,.219,.311};p[axis]=plane;
            for(double x:{std::nextafter(plane,-std::numeric_limits<double>::infinity()),plane,
                          std::nextafter(plane,std::numeric_limits<double>::infinity())}) {
                p[axis]=x;scalarMatches(shape,p);++checks;
            }
        }
        for(Vec3 p:{Vec3{-20,0,0},Vec3{20,0,0},Vec3{-0.,0.,-0.}}){scalarMatches(shape,p);++checks;}
    }
    std::cout<<"cycle6_queries scalar_bit_checks="<<checks<<" cell_seams=true owner_boundaries=true\n";
}
void availabilityFaults() {
    CollisionShape shape(map({3,3,3}));
    for(std::int8_t code:{std::int8_t{-64},std::int8_t{64}}) {
        Access::fillField(shape,code);
        const Vec3 p{.113,.117,.119};scalarMatches(shape,p);
        const auto q=Access::scalar(shape,p);
        require(!available(q)&&q.full_field_probes==1,"constant clamped field skipped exact fallback");
    }
    for(std::int8_t code:{std::int8_t{-4},std::int8_t{0},std::int8_t{4}}) {
        Access::fillField(shape,code);
        const Vec3 p{.113,.117,.119};scalarMatches(shape,p);
        const auto full=Access::full(shape,p),scalar=Access::scalar(shape,p);
        require(full.status==SdfStatus::DegenerateGradient&&available(scalar)
            &&scalar.full_field_probes==0,"stationary scalar field was hidden or overclassified");
        require(shape.querySdf(p).status==SdfStatus::DegenerateGradient,
            "malformed response gradient was silently supplied by scalar query");
    }
    for(std::int8_t code:{std::int8_t{-64},std::int8_t{64}}) {
        Access::nearClampRamp(shape,code);
        const Vec3 p{.2+1e-15,.2,.2};scalarMatches(shape,p);
        const auto full=Access::full(shape,p),scalar=Access::scalar(shape,p);
        require(full.status==SdfStatus::Valid&&scalar.status==SdfStatus::Valid
            &&scalar.full_field_probes==1,"near-clamp nonzero gradient lost full availability classification");
    }
    CollisionShape missing(map({3,3,3}));Access::removeCentralOwner(missing);
    const Vec3 inside{.113,.117,.119},outside{.313,.117,.119};
    scalarMatches(missing,inside);scalarMatches(missing,outside);
    require(Access::scalar(missing,inside).status==SdfStatus::SaturatedInterior
        &&Access::scalar(missing,outside).status==SdfStatus::OutsideBand,
        "missing canonical owner borrowed a neighbor halo or lost occupancy sign");
    for(double bad:{std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}) {
        bool full_rejected=false,scalar_rejected=false;
        try{(void)Access::full(shape,{bad,0,0});}catch(const std::invalid_argument&){full_rejected=true;}
        try{(void)Access::scalar(shape,{bad,0,0});}catch(const std::invalid_argument&){scalar_rejected=true;}
        require(full_rejected&&scalar_rejected,"nonfinite scalar query was not rejected");
    }
    std::cout<<"cycle6_queries clamp_fallback=true malformed_fields=true missing_owner=true nonfinite=true\n";
}
void exitAndProjection() {
    std::uint64_t traces=0,plane_prunes=0,row_prunes=0,scalar_probes=0;
    for(bool irregular:{false,true}) {
        CollisionShape shape(map({5,5,5},irregular));
        for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x) {
            const Vec3 p{x*.1+.031,y*.1+.043,z*.1+.051};
            const auto raw=Access::full(shape,p);
            const auto actual=Access::exit(shape,p,raw),reference=Access::referenceExit(shape,p,raw);
            samePhysics(actual,reference);accounting(actual);++traces;
            const auto projected=shape.querySdf(p);accounting(projected);
            require(projected.field_probes==projected.projection_probes+1,
                    "projection inherited the raw input more than once");
            plane_prunes+=projected.projection_pruned_planes;
            row_prunes+=projected.projection_pruned_rows;
            scalar_probes+=projected.scalar_field_probes;
        }
    }
    require(plane_prunes>0&&row_prunes>0&&scalar_probes>0,"query pruning/cheap exit path was never exercised");
    std::cout<<"cycle6_queries full_trace_matches="<<traces<<" plane_prunes="<<plane_prunes
        <<" row_prunes="<<row_prunes<<" scalar_projection_probes="<<scalar_probes<<'\n';
}
void pairProbeAccountingAndAxes() {
    CollisionShape shape(map({5,5,5},true));
    const std::array rotations{Quat{},axisAngle({1,2,3},.37),axisAngle({-2,1,.5},-.71)};
    for(Quat q:rotations)for(const auto& patch:shape.surfacePatches()) {
        const double h=shape.voxelSize();
        const std::array<Vec3,3> axes{rotate(q,{h,0,0}),rotate(q,{0,h,0}),rotate(q,{0,0,h})};
        const auto axis=[](Vec3 e)->std::size_t{return e.x!=0?0:(e.y!=0?1:2);};
        require(bits(axes[axis(patch.edge_u)],rotate(q,patch.edge_u))
            &&bits(axes[axis(patch.edge_v)],rotate(q,patch.edge_v)),"cached patch axis changed rotate bits");
    }
    NarrowphaseStats stats;
    const CollisionBodyView a{&shape,{{0,0,0},{}},false};
    const CollisionBodyView b{&shape,{{.013,.49,-.009},axisAngle({1,2,3},.017)},false};
    const auto manifold=collide(a,b,.005,stats,.005);
    require(manifold.count>0&&manifold.count<=8,"accounting fixture lost bounded contacts");
    require(stats.sdf_queries==stats.scalar_field_probes+stats.full_field_probes
        &&stats.scalar_field_probes>0&&stats.full_field_probes>0,
        "pair-level scalar/full counts fail to account for all field probes");
    std::cout<<"cycle6_queries pair_probes="<<stats.sdf_queries<<" scalar="<<stats.scalar_field_probes
        <<" full="<<stats.full_field_probes<<" exact_axis_reuse=true\n";
}
}
int main() {
    try {
        scalarGridAndSeams();availabilityFaults();exitAndProjection();pairProbeAccountingAndAxes();
        std::cout<<"PASS cycle6_queries: scalar bits/availability, clamp fallback, explicit errors, full-probe exit equivalence, exact axes and accounting\n";
    } catch(const std::exception& e) {std::cerr<<"FAIL cycle6_queries: "<<e.what()<<'\n';return 1;}
}
