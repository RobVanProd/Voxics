#pragma once
// Freeze only geometry and effective masses within an ordered velocity
// sweep, never relative velocities or friction limits.
#include "../contact_dispatch.hpp"
#include "voxics/world.hpp"
#include "voxics/narrowphase_executor.hpp"
#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>
#include <vector>

namespace voxics::fixed_work {
struct Failure {
    std::size_t row{};
    const char* reason{};
};

struct Coefficients {
    Vec3 ra,rb,t1,t2;
    double kn{},target{},k11{},k22{},k12{},det{},rho{};
};

// Endpoint-dependent functions are the original velocity implementation
// found by ADL. Preparations happen on first use, including all guards in
// their normal order. Only poses and inertias are invariant; relative
// velocity and both clamping decisions are recomputed after every impulse.
template<class Rows,class Endpoint,class Inertia,class Basis>
void cached(Rows& rows,Endpoint endpoint,Inertia inertia,Basis tangents,double h,
            const WorldConfig& cfg,Coefficients* buffer,Failure* failure=nullptr) {
    const auto guard=[&](std::size_t row,const char* reason) {
        if(!failure)throw std::runtime_error(reason);
        *failure={row,reason};
        return false;
    };
    std::size_t offset=0;
    for(const auto& c:rows) {
        auto a=endpoint(c.key.a);auto b=endpoint(c.key.b);
        auto& p=buffer[offset++];
        p.ra=rotate(a.orientation,c.contact.local_a-a.local_com);
        p.rb=rotate(b.orientation,c.contact.local_b-b.local_com);
        impulse(a,b,p.ra,p.rb,c.contact.normal*c.normal_impulse+c.tangent,inertia(c.key.a),inertia(c.key.b));
    }
    const auto sweep=[&]<bool first>() {
        std::size_t i=0;
        for(auto& c:rows) {
            auto a=endpoint(c.key.a);auto b=endpoint(c.key.b);
            auto& p=buffer[i++];
            const Vec3 ra=p.ra,rb=p.rb,n=c.contact.normal;
            const Mat3& ia=inertia(c.key.a);const Mat3& ib=inertia(c.key.b);
            if constexpr(first) {
                p.target=c.contact.separation>0 ? -c.contact.separation/h : c.restitution_target;
                p.kn=inverseEffectiveMass(a,b,ra,rb,n,ia,ib);
                if(!(p.kn>0))return guard(i-1,"NONPOSITIVE_CONTACT_EFFECTIVE_MASS");
            }
            const double vn=dot(relativeVelocity(a,b,ra,rb),n);
            const double next=std::max(0.0,c.normal_impulse+(p.target-vn)/p.kn);
            impulse(a,b,ra,rb,n*(next-c.normal_impulse),ia,ib);
            c.normal_impulse=next;
            if constexpr(first) {
                const auto basis=tangents(n);p.t1=basis.first;p.t2=basis.second;
                const Vec3 at1=cross(ra,p.t1),at2=cross(ra,p.t2);
                const Vec3 bt1=cross(rb,p.t1),bt2=cross(rb,p.t2);
                p.k11=a.inv_mass+b.inv_mass+dot(at1,ia*at1)+dot(bt1,ib*bt1);
                p.k22=a.inv_mass+b.inv_mass+dot(at2,ia*at2)+dot(bt2,ib*bt2);
                p.k12=dot(at1,ia*at2)+dot(bt1,ib*bt2);
                p.det=p.k11*p.k22-p.k12*p.k12;
                if(!(p.det>0))return guard(i-1,"SINGULAR_FRICTION_EFFECTIVE_MASS");
            }
            const Vec3 rel=relativeVelocity(a,b,ra,rb);
            const double v1=dot(rel,p.t1),v2=dot(rel,p.t2);
            Vec3 candidate;
            if(c.disk) {
                if constexpr(first)p.rho=2/(p.k11+p.k22+std::hypot(p.k11-p.k22,2*p.k12));
                candidate=c.tangent-(rel-n*dot(rel,n))*p.rho;
            } else {
                candidate=c.tangent+p.t1*((-p.k22*v1+p.k12*v2)/p.det)+p.t2*((p.k12*v1-p.k11*v2)/p.det);
            }
            const double limit=cfg.friction*c.normal_impulse;
            const double magnitude=length(candidate);
            if(magnitude>limit)candidate*=limit/magnitude;
            impulse(a,b,ra,rb,candidate-c.tangent,ia,ib);
            c.tangent=candidate;
        }
        return true;
    };
    if(cfg.velocity_iterations && sweep.template operator()<true>()) {
        for(unsigned iteration=1;iteration<cfg.velocity_iterations;++iteration)sweep.template operator()<false>();
    }
}

template<class Row>
struct OrderedRows {
    Row* rows;
    std::span<const std::size_t> order;
    struct Iterator {
        Row* rows;
        const std::size_t* pos;
        Row& operator*()const{return rows[*pos];}
        Iterator& operator++(){++pos;return *this;}
        bool operator!=(const Iterator& b)const{return pos!=b.pos;}
    };
    Iterator begin()const{return {rows,order.data()};}
    Iterator end()const{return {rows,order.data()+order.size()};}
};

struct alignas(64) Motion {Vec3 v,w;};
struct Owner {
    contact_dispatch::Job job;
    std::size_t first{};
    bool prepare{};
    Failure failure{};
};

// Bodies and inertias are read-only during dispatch. Each dynamic
// velocity belongs to one component; static velocities are read only.
// Observer must write only a private per-row slot (empty in World).
// Return extra, simultaneously allocated coefficient and motion bytes;
// the partition and job buffers are counted separately by dispatch.
template<class Graph,class Row,class Cache,class Endpoint,class Basis,class Observe>
std::size_t solve(std::vector<Row>& constraints,std::span<Body> bodies,std::span<const Mat3> inertia,
                  const Cache& cache,const WorldConfig& cfg,double h,DeterministicPairExecutor* executor,
                  ContactBlockMetrics& stats,Endpoint make_endpoint,Basis tangents,Observe observe) {
    if(constraints.empty())return 0;
    const auto tensor=[&](BodyId id)->const Mat3& {return inertia[id];};
    std::vector<Coefficients> memo(constraints.size());
    const std::size_t bytes=memo.capacity()*sizeof(Coefficients);
    if(!executor) {
        contact_dispatch::initialize<Graph>(constraints,bodies,inertia,cache,cfg,h,nullptr,stats);
        for(std::size_t i=0;i<constraints.size();++i)observe(i,constraints[i]);
        const auto endpoint=[&](BodyId id) {
            auto& b=bodies[id];
            return make_endpoint(b,b.linear_velocity,b.angular_velocity);
        };
        cached(constraints,endpoint,tensor,tangents,h,cfg,memo.data());
        return bytes;
    }

    const std::span<const Row> rows{constraints};
    const contact_dispatch::ComponentPlan<Graph> plan(rows,bodies,cache,cfg,h,true);
    std::vector<Owner> jobs;
    jobs.reserve(plan.jobs);
    for(const auto& g:plan.groups)if(g.count)
        jobs.push_back({plan.job(g),g.begin,contact_dispatch::eligible(g,cfg)});
    stats.dispatch_peak_bytes=std::max(stats.dispatch_peak_bytes,plan.bytes()+jobs.capacity()*sizeof(Owner));

    std::vector<Motion> state(bodies.size());
    for(const auto& b:bodies)state[b.id]={b.linear_velocity,b.angular_velocity};
    const auto endpoint=[&](BodyId id) {return make_endpoint(bodies[id],state[id].v,state[id].w);};
    const auto task=[&](std::size_t index) {
        auto& owner=jobs[index];
        auto& job=owner.job;
        if(owner.prepare)contact_dispatch::propose(job,rows,bodies,inertia,cfg,h);
        std::size_t k=0;
        for(auto i:job.indices) {
            auto& row=constraints[i];
            if(job.attempted && job.result==contact_block::Result::accepted)
                contact_dispatch::install(row,job,k++);
            observe(i,row);
        }
        OrderedRows<Row> local{constraints.data(),job.indices};
        cached(local,endpoint,tensor,tangents,h,cfg,memo.data()+owner.first,&owner.failure);
    };
    if(jobs.size()>1) {
        ++stats.parallel_batches;executor->parallelFor(jobs.size(),task);
    } else task(0);

    // An invalid normal or tangent mass is checked at the same point
    // in the first velocity sweep. Honor the earliest global row across
    // all failed components, not the earliest dynamic component root.
    Failure first{};
    for(const auto& owner:jobs)if(owner.failure.reason) {
        const auto i=owner.job.indices[owner.failure.row];
        if(!first.reason || i<first.row)first={i,owner.failure.reason};
    }
    if(first.reason)throw std::runtime_error(first.reason);
    for(const auto& owner:jobs)if(contact_dispatch::record(owner.job,stats)) {
        for(auto i:owner.job.indices) {
            ++stats.seeded_rows;stats.seeded_matches+=constraints[i].matched;
        }
    }
    for(auto& b:bodies)if(!b.is_static) {
        b.linear_velocity=state[b.id].v;
        b.angular_velocity=state[b.id].w;
    }
    return bytes+state.capacity()*sizeof(Motion);
}
} // namespace voxics::fixed_work
