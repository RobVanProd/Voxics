#pragma once
// Research-only, bounded load preconditioner for a chain of contacts.
// The auxiliary velocities are *not* engine states. Caller applies just
// the returned impulses, once, through the ordinary warm start and sweeps.
#include "contact_block.hpp"

namespace voxics::support_block {
using contact_block::Nodes;
using contact_block::Points;
using contact_block::Reaction;
using contact_block::Result;

constexpr unsigned max_levels=6;
constexpr unsigned max_steps=16, max_cuts=12;
constexpr unsigned max_points=4*max_levels;
struct Load {double mass{};Mat3 inertia{};};
using Loads=std::span<const Load>;
struct Stats {unsigned steps{},trials{};double residual{};};

// Called before seed(). Node 0 is a fixed plane; every dynamic node links
// to its predecessor, in either orientation. Topology and the absence of
// gaps are caller responsibilities. Slow is kinetic relative to a drop
// through the penetration slop, not the world's sleep speed or a timer.
inline bool slow(Nodes nodes,Loads loads,Points rows,Vec3 gravity,double h,double slop) {
    if(nodes.size()<3 || nodes.size()>max_levels+1 || nodes.size()!=loads.size()
       || nodes.front().im!=0 || rows.size()!=4*(nodes.size()-1)
       || !(h>0) || !(slop>0) || !finite(gravity) || !(lengthSquared(gravity)>0))return false;
    const double speed2=2*length(gravity)*slop;
    if(!std::isfinite(speed2))return false;
    for(unsigned i=1;i<nodes.size();++i) {
        const auto& b=nodes[i];const auto& m=loads[i];
        const auto energy=m.mass*lengthSquared(b.v-gravity*h)+dot(b.w,m.inertia*b.w);
        if(!(m.mass>0) || !(b.im>0) || !(energy>=0 && energy<=speed2*m.mass))return false;
    }
    std::array<unsigned,max_levels> count{};
    std::array<bool,max_levels> loaded{};
    for(const auto& p:rows) {
        const auto k=std::min(p.a,p.b), j=std::max(p.a,p.b);
        if(j>=nodes.size() || j!=k+1 || p.target!=0)return false;
        ++count[k];loaded[k]|=p.seed.normal>0;
    }
    for(unsigned i=0;i+1<nodes.size();++i)if(count[i]!=4 || !loaded[i])return false;
    return true;
}

namespace detail {
constexpr unsigned dim=6*max_levels;
using Vector=std::array<double,dim>;
using Matrix=std::array<Vector,dim>;
using Impulses=std::array<Vec3,max_points>;
struct Contact {
    Vec3 x,n;
    double eta;
    unsigned start,width;
    // Product of the Jacobian with the unit coordinate vector. Nonzero
    // columns lie in one or two adjacent 6-DOF blocks. World coordinates,
    // not the Python harness's row-local normal/tangent basis.
    std::array<Vec3,12> column;
};
using Contacts=std::span<const Contact>;

inline bool valid(const contact_block::Node& b,const Load& p) {
    if(!contact_block::detail::valid(b) || !(p.mass>0) || !std::isfinite(p.mass)
       || std::abs(p.mass*b.im-1)>1e-10 || !finite(p.inertia))return false;
    const auto mm=p.inertia*b.inv;
    if(!finite(mm))return false;
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
        if(std::abs(mm(i,j)-(i==j?1.:0.))>1e-9 ||
           std::abs(p.inertia(i,j)-p.inertia(j,i))>1e-12*std::max(1.,std::abs(p.inertia(i,j))))return false;
    return true;
}

inline bool prepare(Contact& c,Nodes nodes,const contact_block::Point& p,double mu,unsigned k) {
    const auto lo=std::min(p.a,p.b),hi=std::max(p.a,p.b);
    if(hi!=lo+1 || p.target!=0 || !contact_block::detail::valid(p,nodes,mu))return false;
    c.start=lo?6*(lo-1):0; c.width=lo?12:6;
    c.n=p.n; c.x=p.n*p.seed.normal+p.seed.tangent;
    const Vec3 axis=std::abs(p.n.x)<.5773502691896258?Vec3{1,0,0}:
        std::abs(p.n.y)<.5773502691896258?Vec3{0,1,0}:Vec3{0,0,1};
    const Vec3 t=normalized(cross(p.n,axis)),u=cross(p.n,t);
    auto nn=nodes[p.a].im+nodes[p.b].im, tt=nn, uu=nn;
    double tu=0;
    for(const auto i:{p.a,p.b})if(i) {
        const unsigned j=6*(i-1)-c.start;
        const double sign=i==p.a?1.:-1.;
        const auto arm=i==p.a?p.ra:p.rb;
        for(unsigned d=0;d<3;++d) {
            Vec3 e{};e[d]=sign;
            c.column[j+d]=e;c.column[j+3+d]=cross(e,arm);
        }
        const auto& inv=nodes[i].inv;
        const Vec3 a=cross(arm,p.n),b=cross(arm,t),d=cross(arm,u);
        nn+=dot(a,inv*a);tt+=dot(b,inv*b);uu+=dot(d,inv*d);tu+=dot(b,inv*d);
    }
    c.eta=static_cast<double>(k*k*k*k)/std::max(nn,.5*(tt+uu+std::hypot(tt-uu,2*tu)));
    return c.eta>0 && std::isfinite(c.eta) && finite(c.x);
}

// Project jointly on the cone, not normal followed by tangent clipping.
// In a slide this auxiliary projection is associated; it is not a license
// to replace any of the four physical velocity sweeps or their targets.
inline Vec3 project(Vec3 y,Vec3 n,double mu,Mat3* derivative) {
    const double a=dot(n,y);
    const Vec3 b=y-n*a;
    const double r=length(b);
    if(a+mu*r<=0) {
        if(derivative)*derivative={};
        return {};
    }
    if(r<=mu*a) {
        if(derivative)*derivative=Mat3::identity();
        return y;
    }
    const double s=1/(1+mu*mu),z=(a+mu*r)*s;
    const Vec3 t=b/r,d=n+t*mu;
    if(derivative)*derivative=outer(d,d)*s+(Mat3::identity()-outer(n,n)-outer(t,t))*(mu*z/r);
    return d*z;
}

// Cholesky, in-place lower triangle. A chain's Hessian couples adjacent
// blocks only, including after factorization; never truncate a nonzero.
inline bool linear(Matrix& a,Vector& rhs,unsigned n) {
    for(unsigned i=0;i<n;++i) {
        const unsigned lo=i<6?0:i-i%6-6;
        for(unsigned j=lo;j<=i;++j) {
            double x=a[i][j];
            for(unsigned k=lo;k<j;++k)x-=a[i][k]*a[j][k];
            if(j<i) {
                a[i][j]=x*a[j][j];rhs[i]-=a[i][j]*rhs[j];
            } else {
                if(!(x>0) || !std::isfinite(x))return false;
                a[i][i]=1/std::sqrt(x);rhs[i]*=a[i][i];
            }
        }
    }
    for(unsigned i=n;i-->0;) {
        for(unsigned j=i+1;j<std::min(n,i-i%6+12);++j)rhs[i]-=a[j][i]*rhs[j];
        rhs[i]*=a[i][i];
        if(!std::isfinite(rhs[i]))return false;
    }
    return true;
}

inline Vec3 pick(const Vector& x,unsigned i) {return {x[i],x[i+1],x[i+2]};}
inline void put(Vector& x,unsigned i,Vec3 z) {x[i]=z.x;x[i+1]=z.y;x[i+2]=z.z;}
inline double evaluate(const Vector& v,Nodes nodes,Loads load,Contacts rows,double mu,
                       Impulses& out,Vector& gradient,Matrix* hessian) {
    const unsigned n=6*static_cast<unsigned>(nodes.size()-1);
    if(hessian)for(unsigned j=0;j<n;++j) {
        const unsigned lo=j<6?0:j-j%6-6;
        std::fill((*hessian)[j].begin()+lo,(*hessian)[j].begin()+j+1,0.);
    }
    for(unsigned i=1;i<nodes.size();++i) {
        const auto& p=load[i]; const unsigned j=6*(i-1);
        put(gradient,j,(pick(v,j)-nodes[i].v)*p.mass);
        put(gradient,j+3,p.inertia*(pick(v,j+3)-nodes[i].w));
        if(hessian)for(unsigned d=0;d<3;++d) {
            (*hessian)[j+d][j+d]=p.mass;
            for(unsigned l=0;l<=d;++l)(*hessian)[j+3+d][j+3+l]=p.inertia(d,l);
        }
    }
    for(unsigned i=0;i<rows.size();++i) {
        const auto& c=rows[i];const auto j=c.start;
        Vec3 rel{};
        for(unsigned l=0;l<c.width;++l)rel+=c.column[l]*v[j+l];
        Mat3 dp{};
        out[i]=project(c.x-rel*c.eta,c.n,mu,hessian?&dp:nullptr);
        if(!finite(out[i]))return INFINITY;
        for(unsigned d=0;d<c.width;++d) {
            gradient[j+d]-=dot(c.column[d],out[i]);
            if(hessian) {
                const auto t=dp*c.column[d]*c.eta;
                for(unsigned l=0;l<=d;++l)(*hessian)[j+d][j+l]+=dot(c.column[l],t);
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

inline double change(const Vector& y,const Vector& x,Nodes nodes,Loads load,Contacts rows,
                     const Impulses& z,const Impulses& w) {
    double delta=0;
    for(unsigned i=1;i<nodes.size();++i) {
        const unsigned j=6*(i-1);
        delta+=load[i].mass*dot(pick(y,j)-pick(x,j),pick(y,j)+pick(x,j)-2*nodes[i].v);
        delta+=dot(pick(y,j+3)-pick(x,j+3),load[i].inertia*(pick(y,j+3)+pick(x,j+3)-2*nodes[i].w));
    }
    for(unsigned i=0;i<rows.size();++i)delta+=dot(z[i]-w[i],z[i]+w[i])/rows[i].eta;
    return .5*delta;
}
} // namespace detail

// On failure the caller's output buffer is unchanged. Nodes must be
// ordered from the fixed plane to the free tip. Rows need not be sorted.
inline Result seed(Nodes nodes,Loads loads,Points rows,double mu,std::span<Reaction> out,Stats& stats) {
    using namespace detail;
    stats={};
    if(nodes.size()>max_levels+1 || rows.size()>max_points || out.size()<rows.size())return Result::capacity;
    if(nodes.size()<2 || nodes.size()!=loads.size() || nodes[0].im!=0 ||
       !contact_block::detail::valid(nodes[0]) || rows.empty() || !(mu>=0) || !std::isfinite(mu))return Result::invalid;
    const auto levels=static_cast<unsigned>(nodes.size()-1);
    for(unsigned i=1;i<=levels;++i)if(!valid(nodes[i],loads[i]))return Result::invalid;
    std::array<Contact,max_points> work;
    for(unsigned i=0;i<rows.size();++i)
        if(!prepare(work[i],nodes,rows[i],mu,levels))return Result::invalid;
    const Contacts contacts{work.data(),rows.size()};
    const auto n=6*levels;
    Vector v{},delta,raw,y;
    Matrix hessian;
    Impulses current,trial;
    for(unsigned k=0;k<=max_steps;++k) {
        stats.residual=evaluate(v,nodes,loads,contacts,mu,current,delta,&hessian);
        if(!std::isfinite(stats.residual))return Result::invalid;
        if(stats.residual<1e-9) {
            std::array<Reaction,max_points> result;
            for(unsigned i=0;i<rows.size();++i) {
                const auto p=contacts[i].n; const double load=dot(current[i],p);
                const auto tangent=current[i]-p*load;
                if(!(load>=0) || !finite(tangent) || !(length(tangent)<=mu*load+1e-9)
                   || !(std::abs(dot(tangent,p))<=1e-9))return Result::residual;
                result[i]={load,tangent};
            }
            std::copy_n(result.begin(),rows.size(),out.begin());return Result::accepted;
        }
        if(k==max_steps)break;
        ++stats.steps;
        std::copy_n(delta.begin(),n,raw.begin());
        if(!linear(hessian,delta,n))return Result::residual;
        double slope=0;
        for(unsigned i=0;i<n;++i)slope+=raw[i]*delta[i];
        if(!(slope>0) || !std::isfinite(slope))return Result::residual;
        bool accepted=false;
        for(unsigned j=0;j<=max_cuts;++j) {
            ++stats.trials;
            const double alpha=std::ldexp(1.,-static_cast<int>(j));
            for(unsigned i=0;i<n;++i)y[i]=v[i]-alpha*delta[i];
            const double norm=evaluate(y,nodes,loads,contacts,mu,trial,raw,nullptr);
            if(!std::isfinite(norm))return Result::invalid;
            const double diff=change(y,v,nodes,loads,contacts,trial,current);
            if(diff<=-1e-4*alpha*slope || (stats.residual<1e-6 && norm<.5*stats.residual)) {
                std::copy_n(y.begin(),n,v.begin());accepted=true;break;
            }
        }
        if(!accepted)break;
    }
    return Result::exhausted;
}
} // namespace voxics::support_block
