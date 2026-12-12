#pragma once
// Research-only small component preconditioner. No World, discovery,
// position edits, timer changes, external dependency or retained state.
#include "voxics/math.hpp"
#include "fixed/selection.hpp"
#include "fixed/impact_front.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace voxics::contact_block {
constexpr unsigned max_points=24;
constexpr unsigned max_nodes=max_points+1;
constexpr unsigned max_axes=3*max_points;
constexpr unsigned max_stages=48;
constexpr unsigned max_newton=16;

struct Node {
    double im{}; // inverse mass; 0 is a static endpoint
    Mat3 inv{};
    Vec3 v{},w{}; // after gravity, before warm application
};
struct Reaction {double normal{}; Vec3 tangent{};};
struct Point {
    unsigned a{},b{};
    Vec3 ra{},rb{},n{};
    double target{};
    Reaction seed{};
};
struct Counters {
    unsigned stages{},linearizations{},retries{};
    double normal_error{},tangent_error{},cone_error{},positive_friction{},terminal_work{};
};
enum class Result { accepted, capacity, invalid, exhausted, residual };
using Nodes=std::span<const Node>;
using Points=std::span<const Point>;

namespace detail {
using Vector=std::array<double,max_axes>;
using Matrix=std::array<Vector,max_axes>;
struct Axis {
    Vec3 d;
    std::array<Vec3,2> moment;
};

inline Vec3 relative(Nodes state,const Point& p) {
    const auto& a=state[p.a]; const auto& b=state[p.b];
    return a.v+cross(a.w,p.ra)-b.v-cross(b.w,p.rb);
}
inline void kick(Node& a,Vec3 arm,Vec3 impulse) {
    if(a.im>0) {
        a.v+=impulse*a.im;
        a.w+=a.inv*cross(arm,impulse);
    }
}
inline bool valid(const Node& a) {
    if(!std::isfinite(a.im)||a.im<0||!finite(a.inv)||!finite(a.v)||!finite(a.w))return false;
    if(a.im==0)return a.inv==Mat3{} && a.v==Vec3{} && a.w==Vec3{};
    const auto& m=a.inv;
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<i;++j) {
        const double scale=std::max({1.,std::abs(m(i,j)),std::abs(m(j,i))});
        if(std::abs(m(i,j)-m(j,i))>1e-12*scale)return false;
    }
    const auto minor=m(0,0)*m(1,1)-m(0,1)*m(1,0), det=determinant(m);
    return m(0,0)>0 && std::isfinite(minor) && minor>0 && std::isfinite(det) && det>0;
}
inline bool valid(const Point& p,Nodes nodes,double mu) {
    if(p.a>=nodes.size() || p.b>=nodes.size() || p.a==p.b ||
       (nodes[p.a].im==0 && nodes[p.b].im==0) || !finite(p.n) ||
       std::abs(lengthSquared(p.n)-1)>1e-10 || !finite(p.ra)||!finite(p.rb)||
       !std::isfinite(p.target)||p.target>0)return false;
    const auto& j=p.seed;
    return j.normal>=0 && std::isfinite(j.normal) && finite(j.tangent) &&
        length(j.tangent)<=mu*j.normal+1e-9 && std::abs(dot(j.tangent,p.n))<=1e-9;
}

// J_i M^-1 J_j^T, nonzero only on shared nodes. Arms remain the
// independent discovery arms, not a fictitious common world location.
inline double entry(Nodes nodes,const Point& a,const Point& b,const Axis& x,const Axis& y) {
    const std::array<unsigned,2> ia{a.a,a.b},ib{b.a,b.b};
    double k=0;
    for(unsigned i=0;i<2;++i)for(unsigned j=0;j<2;++j)if(ia[i]==ib[j]) {
        const Node& body=nodes[ia[i]];
        k+=(i==j?1.:-1.)*(body.im*dot(x.d,y.d)+dot(x.moment[i],body.inv*y.moment[j]));
    }
    return k;
}

// Partial pivoting in a fixed order. Operate only on initialized prefixes;
// a failed linear step retries at stronger proximal regularization.
inline bool linear(Matrix& m,Vector& b,unsigned n) {
    for(unsigned i=0;i<n;++i) {
        unsigned p=i;
        for(unsigned j=i+1;j<n;++j)if(std::abs(m[j][i])>std::abs(m[p][i]))p=j;
        if(!(std::abs(m[p][i])>1e-15) || !std::isfinite(m[p][i]))return false;
        if(p!=i) {
            std::swap(b[p],b[i]);
            for(unsigned j=i;j<n;++j)std::swap(m[p][j],m[i][j]);
        }
        const double scale=1/m[i][i];
        for(unsigned j=i+1;j<n;++j) {
            if(m[j][i]==0)continue;
            const double t=m[j][i]*scale;
            b[j]-=t*b[i];
            for(unsigned k=i+1;k<n;++k)m[j][k]-=t*m[i][k];
        }
    }
    for(unsigned j=n;j-->0;) {
        for(unsigned k=j+1;k<n;++k)b[j]-=m[j][k]*b[k];
        b[j]/=m[j][j];
        if(!std::isfinite(b[j]))return false;
    }
    return true;
}

// Projection: nonnegative normal, then a disk of radius mu*normal.
// Return its generalized derivative. A sliding tangent depends on the
// current normal via this radius, not on the previous sweep's load.
inline bool project(Vec3 q,double mu,Vec3& y,Mat3& d) {
    if(!finite(q))return false;
    if(q.x<=0) { y={}; return true; }
    y=q; d(0,0)=1;
    const double norm=std::hypot(q.y,q.z), cap=mu*q.x;
    if(!std::isfinite(norm)||!std::isfinite(cap))return false;
    if(norm<=cap) {d(1,1)=1;d(2,2)=1;return true;}
    const double u=q.y/norm,v=q.z/norm,r=cap/norm;
    y.y=cap*u; y.z=cap*v;
    d(1,0)=mu*u; d(2,0)=mu*v;
    d(1,1)=r*(1-u*u); d(1,2)=d(2,1)=-r*u*v; d(2,2)=r*(1-v*v);
    return true;
}

inline bool certify(Nodes nodes,Points rows,double mu,const Vector& rho,
                    std::span<const Reaction> impulses,Counters& stats) {
    std::array<Node,max_nodes> after{};
    std::copy(nodes.begin(),nodes.end(),after.begin());
    for(unsigned i=0;i<rows.size();++i) {
        const auto& row=rows[i];const auto& j=impulses[i];
        if(!std::isfinite(j.normal) || j.normal<0 || !finite(j.tangent))return false;
        const Vec3 force=row.n*j.normal+j.tangent;
        kick(after[row.a],row.ra,force); kick(after[row.b],row.rb,-force);
    }
    for(unsigned i=0;i<rows.size();++i) {
        const auto& p=rows[i]; const auto& j=impulses[i];
        const Vec3 v=relative(after,p);
        const double vn=dot(v,p.n),diff=vn-p.target,limit=mu*j.normal;
        const Vec3 slip=v-p.n*vn;
        const double r=rho[3*i+1];
        Vec3 t=j.tangent-slip*r;
        const double tl=length(t);
        if(!finite(v)||!std::isfinite(tl)||!std::isfinite(diff)||!std::isfinite(limit))return false;
        if(tl>limit)t*=limit/tl;
        const double error=length(t-j.tangent)/r;
        const double work=dot(j.tangent,slip);
        if(!std::isfinite(error)||!std::isfinite(work))return false;
        stats.normal_error=std::max(stats.normal_error,j.normal>0?std::abs(diff):-diff);
        stats.cone_error=std::max({stats.cone_error,length(j.tangent)-limit,std::abs(dot(j.tangent,p.n))});
        stats.tangent_error=std::max(stats.tangent_error,error);
        stats.positive_friction=std::max(stats.positive_friction,work);
        stats.terminal_work+=work+vn*j.normal;
    }
    return std::isfinite(stats.terminal_work) && stats.normal_error<1e-8 && stats.tangent_error<1e-8
        && stats.cone_error<1e-9 && stats.positive_friction<1e-8 && stats.terminal_work<=1e-8;
}
} // namespace detail

// On every non-accepted return the caller's impulse span remains untouched.
// The dense matrix limit is a computational budget, not a contact cutoff:
// the caller must retain the entire ordinary cohort on fallback.
inline Result seed(Nodes nodes,Points rows,double mu,std::span<Reaction> out,Counters& stats) {
    using namespace detail;
    stats={};
    if(nodes.size()>max_nodes || rows.size()>max_points || out.size()<rows.size())return Result::capacity;
    if(nodes.empty() || rows.empty() || !(mu>=0) || !std::isfinite(mu))return Result::invalid;
    for(const auto& b:nodes)if(!valid(b))return Result::invalid;
    const auto size=3*static_cast<unsigned>(rows.size());
    std::array<Axis,max_axes> axis;
    Vector rho,offset,x;
    // Fixed bounded workspace. Only the size x size leading square is used.
    Matrix q,jac;
    for(unsigned i=0;i<rows.size();++i) {
        const auto& p=rows[i];
        if(!valid(p,nodes,mu))return Result::invalid;
        const Vec3 basis=std::abs(p.n.x)<.5773502691896258?Vec3{1,0,0}:
            std::abs(p.n.y)<.5773502691896258?Vec3{0,1,0}:Vec3{0,0,1};
        const Vec3 t=normalized(cross(p.n,basis));
        const std::array<Vec3,3> d{p.n,t,cross(p.n,t)};
        const auto v=relative(nodes,p);
        for(unsigned k=0;k<3;++k) {
            const auto r=3*i+k;
            axis[r]={d[k],{cross(p.ra,d[k]),cross(p.rb,d[k])}};
            offset[r]=dot(v,d[k])-(k==0?p.target:0.);
            x[r]=k==0?p.seed.normal:dot(d[k],p.seed.tangent);
            for(unsigned s=0;s<=r;++s)
                q[r][s]=q[s][r]=entry(nodes,p,rows[s/3],axis[r],axis[s]);
        }
        const unsigned j=3*i;
        const auto a=q[j+1][j+1],b=q[j+2][j+2],c=q[j+1][j+2];
        rho[j]=1/q[j][j];
        rho[j+1]=rho[j+2]=2/(a+b+std::hypot(a-b,2*c));
    }
    for(unsigned i=0;i<size;++i) {
        if(!std::isfinite(rho[i])||rho[i]<=0)return Result::invalid;
        offset[i]*=-rho[i];
        if(!std::isfinite(offset[i]))return Result::invalid;
        for(unsigned j=0;j<size;++j) {
            q[i][j]=(i==j?1.:0.)-rho[i]*q[i][j];
            if(!std::isfinite(q[i][j]))return Result::invalid;
        }
    }
    // Seek x = P((I-rho W)x-rho g). Solve a proximal subproblem for y,
    // anchored to x, but only accept the original, unshifted equation.
    // The policy only changes how known zero work is skipped. The dense
    // path is retained for ordinary builds and unsupported numerical inputs.
    const impact_front::Plan<max_points> plan(rows,nodes,q,mu,fixed_work::impact_front);
    std::array<Mat3,max_points> derivatives;
    double sigma=1.;
    Vector y,z,rhs;
    for(unsigned stage=0;stage<max_stages;++stage) {
        ++stats.stages;
        std::copy_n(x.begin(),size,y.begin());
        bool converged=false;
        double gap=0;
        for(unsigned it=0;it<=max_newton;++it) {
            double error=0; gap=0;
            for(unsigned i=0;i<size;i+=3) {
                Vec3 input;
                if(plan.active)input=plan.argument(q,y,offset,i);
                else for(unsigned k=0;k<3;++k) {
                    double sum=0;
                    for(unsigned j=0;j<size;++j)sum+=q[i+k][j]*y[j];
                    input[k]=sum+offset[i+k];
                }
                Mat3 deriv{}; Vec3 p;
                if(!project(input,mu,p,deriv))return Result::invalid;
                if(plan.active)derivatives[i/3]=deriv;
                for(unsigned k=0;k<3;++k) {
                    const auto a=i+k;
                    z[a]=p[k];
                    rhs[a]=y[a]-z[a]+sigma*(y[a]-x[a]);
                    if(!std::isfinite(rhs[a]))return Result::invalid;
                    gap=std::max(gap,std::abs(y[a]-z[a]));
                    error=std::max(error,std::abs(rhs[a]));
                    if(plan.active)continue;
                    for(unsigned j=0;j<size;++j) {
                        const auto d=deriv(k,0)*q[i][j]+deriv(k,1)*q[i+1][j]+deriv(k,2)*q[i+2][j];
                        jac[a][j]=(a==j?1.+sigma:0.)-d;
                    }
                }
            }
            if(error<(it==max_newton?1e-11:1e-12)) {converged=true;break;}
            if(it==max_newton)break;
            ++stats.linearizations;
            if(plan.active) {
                if(!plan.solve(jac,rhs,q,derivatives.data(),sigma,size))break;
            } else if(!linear(jac,rhs,size))break;
            for(unsigned i=0;i<size;++i)y[i]-=rhs[i];
        }
        if(!converged) {sigma*=2;++stats.retries;continue;}
        if(gap<1e-11) {
            std::array<Reaction,max_points> result;
            for(unsigned k=0;k<rows.size();++k) {
                const auto i=3*k;
                result[k]={z[i],axis[i+1].d*z[i+1]+axis[i+2].d*z[i+2]};
            }
            if(!certify(nodes,rows,mu,rho,result,stats))return Result::residual;
            std::copy_n(result.begin(),rows.size(),out.begin());
            return Result::accepted;
        }
        std::copy_n(y.begin(),size,x.begin());
        sigma=std::max(.3*sigma,1e-12);
    }
    return Result::exhausted;
}
} // namespace voxics::contact_block
