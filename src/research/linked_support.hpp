#pragma once

// PRP-03. Auxiliary cone-projected predictor for a *whole*, multiply
// supported component. Copies ordinary contact targets. Only output impulses
// are candidates for the single warm start; never publishes a body state.
#include "support_block.hpp"
#include <vector>

namespace voxics::linked_support {
namespace cb=contact_block;
namespace sb=support_block;
using cb::Nodes;
using cb::Points;
using cb::Reaction;
using cb::Result;
using sb::Loads;

constexpr unsigned max_dynamic=24;
constexpr unsigned max_rows=8*max_dynamic;
struct Stats {
    unsigned steps{},trials{};
    double residual{};
    std::size_t scratch_bytes{};
};

// Node 0 is the static plane; caller separates groups by dynamic links.
// Only a previous positive load is evidence of a path. Unloaded edges
// including speculative side contacts stay in the actual predictor.
inline unsigned horizon(Nodes nodes,Loads mass,Points points,Vec3 gravity,double h,
                        double slop,unsigned sweeps) {
    if(nodes.size()<=sb::max_levels+1 || nodes.size()>max_dynamic+1
       || nodes.size()!=mass.size() || nodes[0].im!=0 || points.size()>max_rows
       || !(h>0) || !(slop>0) || !finite(gravity))return 0;
    const double v2=2*length(gravity)*slop;
    if(!(v2>0) || !std::isfinite(v2))return 0;
    for(unsigned i=1;i<nodes.size();++i) {
        const auto& b=nodes[i];const auto& m=mass[i];
        const auto twice=m.mass*lengthSquared(b.v-gravity*h)+dot(b.w,m.inertia*b.w);
        if(!(m.mass>0) || !(b.im>0) || !(twice>=0 && twice<=m.mass*v2))return 0;
    }
    std::array<unsigned,max_dynamic+1> depth{};
    unsigned reached=0;
    for(unsigned layer=1;layer<nodes.size();++layer) {
        unsigned added=0;
        for(const auto& p:points) {
            if(p.a>=nodes.size() || p.b>=nodes.size() || p.a==p.b)return 0;
            if(!(p.seed.normal>0))continue;
            const auto visit=[&](unsigned i,unsigned j) {
                if(j && !depth[j] && ((!i && layer==1) || (i && depth[i]==layer-1 && layer>1))) {
                    depth[j]=layer;++added;
                }
            };
            visit(p.a,p.b);visit(p.b,p.a);
        }
        if(!added || (layer==1 && added<2))return 0;
        reached+=added;
        if(reached+1==nodes.size())return layer>sweeps?layer:0;
    }
    return 0;
}

namespace detail {
constexpr unsigned dofs=6*max_dynamic;
using Vector=std::array<double,dofs>;

// Store the lower triangle from the first potentially nonzero block in
// each row. Cholesky fill is strictly inside this profile: entries at
// earlier columns have only products with prior zero entries of that row.
struct Profile {
    std::array<unsigned,dofs> first{};
    std::array<std::size_t,dofs> base{};
    std::vector<double> cells;
    unsigned size;
    explicit Profile(unsigned n):size(n) {
        for(unsigned i=0;i<n;++i)first[i]=i-i%6;
    }
    void edge(unsigned lo,unsigned hi) {
        for(unsigned i=hi;i<hi+6;++i)first[i]=std::min(first[i],lo);
    }
    void allocate() {
        std::size_t count=0;
        for(unsigned i=0;i<size;++i) {
            base[i]=count;
            count+=i+1-first[i];
        }
        cells.resize(count);
    }
    double& at(unsigned i,unsigned j) {return cells[base[i]+(j-first[i])];}
    bool solve(Vector& rhs) {
        for(unsigned i=0;i<size;++i) {
            for(unsigned j=first[i];j<=i;++j) {
                double value=at(i,j);
                for(unsigned k=std::max(first[i],first[j]);k<j;++k)value-=at(i,k)*at(j,k);
                if(j<i) {
                    at(i,j)=value*at(j,j);rhs[i]-=at(i,j)*rhs[j];
                } else {
                    if(!(value>0) || !std::isfinite(value))return false;
                    at(i,i)=1/std::sqrt(value);rhs[i]*=at(i,i);
                }
            }
        }
        for(unsigned i=size;i-->0;) {
            rhs[i]*=at(i,i);
            if(!std::isfinite(rhs[i]))return false;
            for(unsigned j=first[i];j<i;++j)rhs[j]-=at(i,j)*rhs[i];
        }
        return true;
    }
};

struct Patch {
    sb::detail::Contact row;
    unsigned base[2]{};
    unsigned dof(unsigned i)const{return base[i/6]+i%6;}
    bool make(const cb::Point& p,Nodes nodes,unsigned depth,double mu,Profile& profile) {
        if(!cb::detail::valid(p,nodes,mu))return false;
        const auto lo=std::min(p.a,p.b),hi=std::max(p.a,p.b);
        // Local two-endpoint chart solely to reuse PRP-02's exact world
        // Jacobian and eta. It excludes a static endpoint's DOFs.
        const std::array<cb::Node,3> endpoints{nodes[0],nodes[lo?lo:hi],nodes[hi]};
        auto local=p;
        local.a=(lo?1:0)+(p.a==hi);local.b=(lo?1:0)+(p.b==hi);
        local.target=0;
        if(!sb::detail::prepare(row,endpoints,local,mu,depth))return false;
        // Shift normal center by eta*target. Positive gaps have a negative
        // target; do not close a gap with an equilibrium constraint.
        row.x+=row.n*(row.eta*p.target);
        base[0]=6*((lo?lo:hi)-1);base[1]=6*(hi-1);
        profile.edge(base[0],base[1]);
        return finite(row.x);
    }
};
inline Vec3 pick(const Vector& v,unsigned j){return {v[j],v[j+1],v[j+2]};}
inline void put(Vector& v,unsigned j,Vec3 x){v[j]=x.x;v[j+1]=x.y;v[j+2]=x.z;}

// Minimize 1/2 (v-u)'M(v-u) + sum ||P_K(x+eta*(n*t-Jv))||^2/(2 eta).
// As in PRP-02 the associated cone projection is auxiliary, not a
// replacement for the actual non-associated normal and Coulomb sweeps.
struct Problem {
    Nodes nodes;
    Loads mass;
    std::span<const Patch> patches;
    double mu;
    unsigned n;
    double evaluate(const Vector& v,std::span<Vec3> impulses,Vector& gradient,Profile* matrix)const {
        if(matrix)std::fill(matrix->cells.begin(),matrix->cells.end(),0.);
        for(unsigned i=1;i<nodes.size();++i) {
            auto& p=mass[i];const auto j=6*(i-1);
            put(gradient,j,(pick(v,j)-nodes[i].v)*p.mass);
            put(gradient,j+3,p.inertia*(pick(v,j+3)-nodes[i].w));
            if(matrix)for(unsigned d=0;d<3;++d) {
                matrix->at(j+d,j+d)=p.mass;
                for(unsigned k=0;k<=d;++k)matrix->at(j+3+d,j+3+k)=p.inertia(d,k);
            }
        }
        for(unsigned i=0;i<patches.size();++i) {
            const auto& p=patches[i];const auto& c=p.row;
            Vec3 rel{};
            for(unsigned d=0;d<c.width;++d)rel+=c.column[d]*v[p.dof(d)];
            Mat3 deriv{};
            impulses[i]=sb::detail::project(c.x-rel*c.eta,c.n,mu,matrix?&deriv:nullptr);
            if(!finite(impulses[i]))return INFINITY;
            for(unsigned d=0;d<c.width;++d) {
                const auto k=p.dof(d);
                gradient[k]-=dot(c.column[d],impulses[i]);
                if(matrix) {
                    const auto t=deriv*c.column[d]*c.eta;
                    for(unsigned j=0;j<=d;++j)matrix->at(k,p.dof(j))+=dot(c.column[j],t);
                }
            }
        }
        double norm=0;
        for(unsigned i=0;i<n;++i) {
            if(!std::isfinite(gradient[i]))return INFINITY;
            norm=std::max(norm,std::abs(gradient[i]));
        }
        return norm;
    }
    double change(const Vector& y,const Vector& x,std::span<const Vec3> z,std::span<const Vec3> w)const {
        double delta=0;
        for(unsigned i=1;i<nodes.size();++i) {
            const unsigned j=6*(i-1);
            delta+=mass[i].mass*dot(pick(y,j)-pick(x,j),pick(y,j)+pick(x,j)-2*nodes[i].v);
            delta+=dot(pick(y,j+3)-pick(x,j+3),mass[i].inertia*(pick(y,j+3)+pick(x,j+3)-2*nodes[i].w));
        }
        for(unsigned i=0;i<patches.size();++i)delta+=dot(z[i]-w[i],z[i]+w[i])/patches[i].row.eta;
        return .5*delta;
    }
};
} // namespace detail

// No output on failure. Solving for a seed changes neither the number of
// contact points nor the order and number of subsequent velocity sweeps.
inline Result seed(Nodes nodes,Loads mass,Points rows,double mu,unsigned depth,
                   std::span<Reaction> out,Stats& stats) {
    using namespace detail;
    stats={};
    if(nodes.size()>max_dynamic+1 || rows.size()>max_rows || out.size()<rows.size())return Result::capacity;
    if(nodes.size()<2 || nodes.size()!=mass.size() || nodes[0].im!=0 || rows.empty() ||
       depth==0 || depth>=nodes.size() || !cb::detail::valid(nodes[0]) ||
       !(mu>=0) || !std::isfinite(mu))return Result::invalid;
    for(unsigned i=1;i<nodes.size();++i)if(!sb::detail::valid(nodes[i],mass[i]))return Result::invalid;
    const auto n=6*static_cast<unsigned>(nodes.size()-1);
    Profile matrix(n);
    std::vector<Patch> patches(rows.size());
    for(unsigned i=0;i<rows.size();++i)
        if(!patches[i].make(rows[i],nodes,depth,mu,matrix))return Result::invalid;
    matrix.allocate();
    std::vector<Vec3> current(rows.size()),trial(rows.size());
    stats.scratch_bytes=matrix.cells.capacity()*sizeof(double)+patches.capacity()*sizeof(Patch)
        +(current.capacity()+trial.capacity())*sizeof(Vec3);
    const Problem p{nodes,mass,patches,mu,n};
    Vector v{},gradient,step,y;
    for(unsigned k=0;k<=sb::max_steps;++k) {
        stats.residual=p.evaluate(v,current,gradient,&matrix);
        if(!std::isfinite(stats.residual))return Result::invalid;
        if(stats.residual<1e-9) {
            for(unsigned i=0;i<rows.size();++i) {
                const auto nrm=rows[i].n;const double load=dot(nrm,current[i]);
                const auto tangent=current[i]-nrm*load;
                if(!(load>=0) || !finite(tangent) || !(length(tangent)<=mu*load+1e-9)
                   || !(std::abs(dot(tangent,nrm))<=1e-9))return Result::residual;
            }
            for(unsigned i=0;i<rows.size();++i) {
                const auto nrm=rows[i].n;const double load=dot(nrm,current[i]);
                out[i]={load,current[i]-nrm*load};
            }
            return Result::accepted;
        }
        if(k==sb::max_steps)break;
        ++stats.steps;
        std::copy_n(gradient.begin(),n,step.begin());
        if(!matrix.solve(step))return Result::residual;
        double slope=0;
        for(unsigned i=0;i<n;++i)slope+=gradient[i]*step[i];
        if(!(slope>0) || !std::isfinite(slope))return Result::residual;
        bool accepted=false;
        for(unsigned j=0;j<=sb::max_cuts;++j) {
            ++stats.trials;
            const double alpha=std::ldexp(1.,-static_cast<int>(j));
            for(unsigned i=0;i<n;++i)y[i]=v[i]-alpha*step[i];
            const double norm=p.evaluate(y,trial,gradient,nullptr);
            if(!std::isfinite(norm))return Result::invalid;
            const double diff=p.change(y,v,trial,current);
            if(diff<=-1e-4*alpha*slope || (stats.residual<1e-6 && norm<.5*stats.residual)) {
                std::copy_n(y.begin(),n,v.begin());accepted=true;break;
            }
        }
        if(!accepted)break;
    }
    return Result::exhausted;
}
} // namespace voxics::linked_support
