#pragma once
#include <algorithm>
#include <array>
#include <cfenv>
#include <cmath>
#include <limits>
#include "voxics/math.hpp"

namespace voxics::impact_front {
// Only the set of rows and nonzero extent changes, never their order.
// A point can affect a different point only through a common dynamic node.
template<unsigned Max>
struct Plan {
    struct Range {unsigned begin,end;};
    Range band[Max];
    unsigned last[Max]; // exclusive row envelope in axis space
    bool active{};

    template<class Points,class Nodes,class Matrix>
    Plan(const Points& points,const Nodes& nodes,const Matrix& q,double mu,bool enabled=true) {
        if(!enabled)return;
#if !defined(__FAST_MATH__) && !defined(_M_FP_FAST)
        if(!std::numeric_limits<double>::is_iec559 || std::numeric_limits<double>::digits!=53 ||
           std::fegetround()!=FE_TONEAREST || mu>8)return;
        const unsigned n=points.size();
        // Bound each row of the projected Jacobian before pivoting. Inputs
        // outside this envelope retain the original dense solve.
        for(unsigned i=0;i<3*n;++i)
            for(unsigned j=0;j<3*n;++j)if(std::abs(q[i][j])>0x1p128)return;
        Range incidence[Max+1];
        for(unsigned i=0;i<nodes.size();++i)incidence[i]={n,0};
        for(unsigned i=0;i<n;++i)
            for(auto id:{points[i].a,points[i].b})if(nodes[id].im>0) {
                auto& s=incidence[id];
                s.begin=std::min(s.begin,i);s.end=i+1;
            }
        unsigned reach=0;
        for(unsigned i=0;i<n;++i) {
            const auto& p=points[i];
            band[i]={3*std::min(incidence[p.a].begin,incidence[p.b].begin),
                     3*std::max(incidence[p.a].end,incidence[p.b].end)};
            // By symmetry, rows >= reach cannot touch this or earlier
            // columns: no preceding pivot or fill can bring them forward.
            reach=std::max(reach,band[i].end);last[i]=reach;
        }
        active=true;
#endif
    }

    template<class Matrix, class Vector>
    Vec3 argument(const Matrix& q,const Vector& y,const Vector& offset,unsigned i)const {
        const auto bounds=band[i/3];
        Vec3 sum{};
        for(unsigned j=bounds.begin;j<bounds.end;++j) {
            sum.x+=q[i][j]*y[j];sum.y+=q[i+1][j]*y[j];sum.z+=q[i+2][j]*y[j];
        }
        return {sum.x+offset[i],sum.y+offset[i+1],sum.z+offset[i+2]};
    }

    template<class Matrix,class Vector>
    bool solve(Matrix& m,Vector& rhs,const Matrix& q,const Mat3* derivative,double sigma,unsigned n)const {
        unsigned end[Max*3];
        for(unsigned i=0;i<n;i+=3) {
            const auto bounds=band[i/3];
            const auto& d=derivative[i/3];
            // Orthogonal projection off: entire 3x3 derivative is zero.
            // Disk interior: identity. Normal on a sliding disk: row (1,0,0).
            const bool zero=d(0,0)==0;
            const bool stick=d(1,1)==1 && d(2,2)==1 && d(1,0)==0 && d(2,0)==0 && d(1,2)==0;
            for(unsigned k=0;k<3;++k) {
                const auto a=i+k;
                auto& row=m[a];
                std::fill_n(row.data(),n,0.);
                if(zero) {
                    row[a]=1.+sigma;end[a]=a+1;
                    continue;
                }
                end[a]=bounds.end;
                if(k==0 || stick) {
                    for(unsigned j=bounds.begin;j<bounds.end;++j)row[j]=0.-q[a][j];
                    row[a]=(1.+sigma)-q[a][a];
                } else {
                    for(unsigned j=bounds.begin;j<bounds.end;++j) {
                        const auto w=d(k,0)*q[i][j]+d(k,1)*q[i+1][j]+d(k,2)*q[i+2][j];
                        row[j]=(a==j ? 1.+sigma : 0.)-w;
                    }
                }
            }
        }
        for(unsigned i=0;i<n;++i) {
            const unsigned limit=last[i/3];
            unsigned p=i;
            for(unsigned j=i+1;j<limit;++j)if(std::abs(m[j][i])>std::abs(m[p][i]))p=j;
            if(!(std::abs(m[p][i])>1e-15) || !std::isfinite(m[p][i]))return false;
            if(p!=i) {
                std::swap(rhs[p],rhs[i]);
                for(unsigned j=i; j<std::max(end[p],end[i]);++j)std::swap(m[p][j],m[i][j]);
                std::swap(end[p],end[i]);
            }
            const double scale=1/m[i][i];
            const unsigned extent=end[i];
            for(unsigned j=i+1;j<limit;++j) {
                if(m[j][i]==0)continue;
                const double t=m[j][i]*scale;
                rhs[j]-=t*rhs[i];
                for(unsigned k=i+1;k<extent;++k)m[j][k]-=t*m[i][k];
                end[j]=std::max(end[j],extent);
            }
        }
        for(unsigned j=n;j-->0;) {
            const unsigned extent=end[j];
            for(unsigned k=j+1;k<extent;++k)rhs[j]-=m[j][k]*rhs[k];
            // The only finite scalar changed by subtracting a signed
            // zero is -0. Replay its tail in order before dividing.
            if(rhs[j]==0. && std::signbit(rhs[j]))
                for(unsigned k=extent;k<n;++k)rhs[j]-=m[j][k]*rhs[k];
            rhs[j]/=m[j][j];
            if(!std::isfinite(rhs[j]))return false;
        }
        return true;
    }
};
} // namespace voxics::impact_front
