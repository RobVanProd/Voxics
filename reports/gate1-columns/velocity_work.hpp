#pragma once
// Detached response experiments. Row identity and PGS order within each moving
// component are fixed by the input. No integration, damping, or state transfer.
#include "voxics/world.hpp"
#include "voxics/narrowphase_executor.hpp"
#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

namespace voxics::fixed_sweeps {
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
            const WorldConfig& cfg,Coefficients* buffer) {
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
                if(!(p.kn>0))throw std::runtime_error("NONPOSITIVE_CONTACT_EFFECTIVE_MASS");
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
                if(!(p.det>0))throw std::runtime_error("SINGULAR_FRICTION_EFFECTIVE_MASS");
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
    };
    if(cfg.velocity_iterations) {
        sweep.template operator()<true>();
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
struct Range { std::size_t first{},size{},used{}; };
struct Partition {
    std::vector<Range> groups;
    std::vector<std::size_t> order;
    template<class Graph,class Rows>
    void build(const Rows& rows,std::span<const Body> bodies) {
        Graph g(bodies.size());
        for(const auto& r:rows) {
            const auto a=r.key.a,b=r.key.b;
            if(!bodies[a].is_static && !bodies[b].is_static)g.join(a,b);
        }
        const auto owner=[&](const auto& r){return g.root(bodies[r.key.a].is_static?r.key.b:r.key.a);};
        groups.resize(bodies.size());
        for(const auto& r:rows)++groups[owner(r)].size;
        std::size_t count=0;
        for(auto& item:groups) {item.first=count;count+=item.size;}
        order.resize(count);
        for(std::size_t i=0;i<rows.size();++i) {
            auto& item=groups[owner(rows[i])];
            order[item.first+item.used++]=i;
        }
        std::erase_if(groups,[](const Range& r){return !r.size;});
    }
};

template<class Graph,bool reuse,bool parallel,class Row,class Endpoint,class Inertia,class Basis,class Stock>
std::size_t run(std::vector<Row>& rows,std::span<const Body> bodies,Endpoint endpoint,Inertia inertia,
                Basis tangents,double h,const WorldConfig& cfg,DeterministicPairExecutor* workers,Stock stock) {
    if(rows.empty())return 0;
    std::vector<Coefficients> buffer;
    if constexpr(reuse)buffer.resize(rows.size());
    const auto compute=[&](auto& subset,std::size_t first) {
        if constexpr(reuse)cached(subset,endpoint,inertia,tangents,h,cfg,buffer.data()+first);
        else stock(subset,endpoint,inertia);
    };
    std::size_t bytes=buffer.capacity()*sizeof(Coefficients);
    if constexpr(parallel)if(workers) {
        Partition graph;
        graph.build<Graph>(rows,bodies);
        bytes+=graph.groups.capacity()*sizeof(Range)+graph.order.capacity()*sizeof(std::size_t)
            +bodies.size()*sizeof(std::size_t);
        if(graph.groups.size()>1) {
            // Each dynamic body and each row belong to exactly one group.
            // Static endpoints can appear in multiple groups but are read-only.
            const auto task=[&](std::size_t j) {
                const auto& range=graph.groups[j];
                OrderedRows<Row> subset{rows.data(),{graph.order.data()+range.first,range.size}};
                compute(subset,range.first);
            };
            workers->parallelFor(graph.groups.size(),task);
            return bytes;
        }
    }
    compute(rows,0);
    return bytes;
}
} // namespace voxics::fixed_sweeps
