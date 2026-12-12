#pragma once
#include "selection.hpp"
#include "voxics/collision.hpp"

// Both calls sit inside the bounded trial loop. Inlining here also avoids
// materializing unused fields of the fallback results at each iteration.
#if defined(_MSC_VER)
#define VOXICS_FIELD_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define VOXICS_FIELD_INLINE __attribute__((always_inline)) inline
#else
#define VOXICS_FIELD_INLINE inline
#endif

namespace voxics::fixed_work {
// Patch descent only needs a scalar, derivative and availability. Reuse the
// winning scalar's exact cell address and basis. An emitted witness still takes
// the original final transform and complete response evaluation.
struct Trial {
    double value{};
    Vec3 f{};
    const std::int8_t* base{};
};
struct Slope {
    double field_value{};
    Vec3 field_gradient{};
    SdfStatus status{SdfStatus::OutsideBand};
};

template<class Bricks>
struct PatchField {
    double h,spacing;
    IVec3 dimensions,table;
    const Bricks& bricks;
    const std::vector<std::int32_t>& owners;
    bool eligible;
    // These expressions match the original Vec3 reciprocal and gradient
    // order. No switch from reciprocal multiplication to direct division.
    double reciprocal=1./spacing;
    double gradient_scale=.25*h/spacing;
    double central_scale=.25*h/(2*spacing);
    double cap=16*h-1e-12*h;

    static int integer(double x) {
        const int i=static_cast<int>(x);
        return i-(x<static_cast<double>(i));
    }

    template<class F>
    VOXICS_FIELD_INLINE Trial scalar(Vec3 p,NarrowphaseStats& stats,F&& fallback)const {
        const auto original=[&] { return Trial{fallback(p).field_value,{},{}}; };
        if(!enabled || !eligible)return original();
        const Vec3 u=p*reciprocal;
        if(!(u.x>=-16 && u.y>=-16 && u.z>=-16 && u.x<=2*dimensions.x+32 &&
             u.y<=2*dimensions.y+32 && u.z<=2*dimensions.z+32))return original();
        const IVec3 cell{integer(u.x),integer(u.y),integer(u.z)};
        const IVec3 b{(cell.x>>3)+2,(cell.y>>3)+2,(cell.z>>3)+2};
        if(b.x>=table.x || b.y>=table.y || b.z>=table.z)return original();
        const auto id=owners[std::size_t(b.x)+std::size_t(table.x)*
            (std::size_t(b.y)+std::size_t(table.y)*std::size_t(b.z))];
        if(id<0)return original();
        const auto& nodes=bricks[static_cast<std::size_t>(id)].values;
        const auto* base=nodes.data()+(cell.x&7)+2+12*((cell.y&7)+2+12*((cell.z&7)+2));
        const Vec3 f{u.x-cell.x,u.y-cell.y,u.z-cell.z};
        double value=0;
        for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
            const double w=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?f.z:1-f.z);
            value+=w*base[x+12*y+144*z];
        }
        value*=0.25*h;
        // Same scalar dispatch as stock. Only the field value is consumed here;
        // classification of near-clamp winners goes through the original code.
        ++stats.sdf_queries;++stats.scalar_field_probes;
        if(value<=-cap || value>=cap)return {value,{},{}};
        return {value,f,base};
    }

    template<class F>
    VOXICS_FIELD_INLINE Slope slope(Vec3 p,const Trial& t,NarrowphaseStats& stats,F&& fallback)const {
        if(!enabled || !t.base) {
            const auto q=fallback(p);
            return {q.field_value,q.field_gradient,q.status};
        }
        ++stats.sdf_queries;++stats.full_field_probes;
        const auto& f=t.f;
        Vec3 g{};
        for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
            const double v=t.base[x+12*y+144*z];
            g.x+=(x?1.0:-1.0)*(y?f.y:1-f.y)*(z?f.z:1-f.z)*v;
            g.y+=(x?f.x:1-f.x)*(y?1.0:-1.0)*(z?f.z:1-f.z)*v;
            g.z+=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?1.0:-1.0)*v;
        }
        g*=gradient_scale;
        const double g2=lengthSquared(g);
        const bool boundary=g2<1e-24 && std::abs(t.value)<=1e-12*h;
        bool available=g2>=1e-24;
        if(boundary || (t.value<0 && available)) {
            // We need only know whether squared central length clears the
            // degeneracy threshold. A single sufficient term is conclusive.
            const auto axis=[&](int stride) {
                double sum=0;
                for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
                    const double w=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?f.z:1-f.z);
                    const int k=x+12*y+144*z;
                    sum+=w*(t.base[k+stride]-t.base[k-stride]);
                }
                return sum*central_scale;
            };
            const double y=axis(12);
            if(y*y<1e-24) {
                const double x=axis(1);
                available=x*x>=1e-24 || lengthSquared({x,y,axis(144)})>=1e-24;
            } else available=true;
            stats.boundary_normal_queries+=boundary && available;
        }
        return {t.value,g,available?SdfStatus::Valid:SdfStatus::DegenerateGradient};
    }
};

} // namespace voxics::fixed_work

#undef VOXICS_FIELD_INLINE
