#pragma once
// Offline AVX2 experiment. Keep each bounded Armijo trajectory in
// slot order but evaluate up to four independent advancing patches
// per round. Restore source order before geometric projection.
#include "sample_packet.hpp"
namespace voxics::fixed_work {
struct PatchState {
    Vec3 origin{};
    const Vec3 *edge_u{},*edge_v{};
    const SurfacePatch* patch{};
    double best_u{},best_v{},value{},du{},dv{},alpha{},u{},v{},rhs{};
    unsigned iteration{},backtrack{};

    template<class S>
    bool start(const S& current,double inverse_h) {
        if(current.status!=SdfStatus::Valid)return false;
        value=current.field_value;
        du=dot(current.field_gradient,*edge_u);
        dv=dot(current.field_gradient,*edge_v);
        alpha=inverse_h;
        backtrack=0;
        return true;
    }

    bool propose(Vec3& point) {
        u=std::clamp(best_u-alpha*du,0.0,1.0);
        v=std::clamp(best_v-alpha*dv,0.0,1.0);
        const double delta_u=u-best_u,delta_v=v-best_v;
        if(delta_u*delta_u+delta_v*delta_v<1e-16)return false;
        point=origin+*edge_u*u+*edge_v*v;
        rhs=value+1e-4*(du*delta_u+dv*delta_v);
        return true;
    }
};

template<bool Vector,class Field,class Scalar,class Full>
void advance(const Field& field,PatchState* const* ready,unsigned count,double inverse_h,
             NarrowphaseStats& stats,const Scalar& scalar_query,const Full& query) {
    PatchState* lanes[4];
    unsigned n=0,next=0;
    while(n || next<count) {
        Vec3 points[4];
        unsigned active=0;
        const auto queue=[&](PatchState* s) {
            if(s->propose(points[active]))lanes[active++]=s;
        };
        for(unsigned j=0;j<n;++j)queue(lanes[j]);
        while(active<4 && next<count)queue(ready[next++]);
        n=active;
        if(n==0)break;
        CellQuad cells;
        const bool packed=Vector && n==4 && cells.lookup(field,points);
        if(packed) {
            cells.evaluate(.25*field.h,field.gradient_scale);
            stats.sdf_queries+=4;stats.full_field_probes+=4;
        }
        active=0;
        for(unsigned j=0;j<n;++j) {
            auto& s=*lanes[j];
            const auto accept=[&](const auto& slope) {
                s.best_u=s.u;
                s.best_v=s.v;
                if(++s.iteration==8)++stats.patch_search_limit_hits;
                else if(s.start(slope,inverse_h))lanes[active++]=&s;
            };
            if(packed) {
                if(cells.value[j]<=s.rhs) {
                    const auto f=cells.finish(field,j);
                    stats.boundary_normal_queries+=f.boundary_normal;
                    accept(f);
                    continue;
                }
            } else {
                const auto q=field.scalar(points[j],stats,scalar_query);
                if(q.value<=s.rhs) {
                    accept(field.slope(points[j],q,stats,query));
                    continue;
                }
            }
            if(++s.backtrack==8)++stats.patch_search_limit_hits;
            else {
                s.alpha*=.5;
                lanes[active++]=&s;
            }
        }
        n=active;
    }
}
} // namespace voxics::fixed_work
