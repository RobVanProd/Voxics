#pragma once

#include "state.hpp"
#include "../collapse/contact.hpp"

#include <cmath>

namespace voxics::lab::mill::detail {
namespace sat=collapse::collision;

// All runs in a body share a rotation. Prepare each separating axis
// only once per pair of bodies per substep. Projection distances and
// signed witnesses are still computed independently for each run.
struct Features {
    struct Axis {Vec3 normal,ra,rb; int index;};
    Axis axes[15];
    int count{};
    bool edges{};
    void reset() {count=0;edges=false;}
    static Vec3 projection(const sat::Shape& s,Vec3 n) {
        return abs({dot(s.axis[0],n),dot(s.axis[1],n),dot(s.axis[2],n)});
    }
    bool closest(const sat::Shape& a,const sat::Shape& b,double margin,sat::Feature& best) {
        if(!count) {
            for(int i=0;i<3;++i)
                axes[i]={a.axis[i],mill::axes[i],projection(b,a.axis[i]),i};
            for(int i=0;i<3;++i)
                axes[i+3]={b.axis[i],projection(a,b.axis[i]),mill::axes[i],3+i};
            count=6;
        }
        Vec3 d=b.center-a.center;
        best.gap=-std::numeric_limits<double>::infinity();
        auto test=[&](const Axis& n,double tolerance) {
            double center=dot(d,n.normal);
            double gap=std::abs(center)-(dot(n.ra,a.half)+dot(n.rb,b.half));
            if(gap>margin) return false;
            if(gap>best.gap+tolerance) best={center<0?-n.normal:n.normal,gap,n.index};
            return true;
        };
        for(int i=0;i<6;++i) if(!test(axes[i],1.e-8)) return false;
        if(!edges) {
            edges=true;
            for(int i=0;i<3;++i) for(int j=0;j<3;++j) {
                Vec3 n=cross(a.axis[i],b.axis[j]);
                double l=lengthSquared(n);
                if(l<1.e-18) continue;
                n*=1/std::sqrt(l);
                axes[count++]={n,projection(a,n),projection(b,n),6+3*i+j};
            }
        }
        for(int i=6;i<count;++i) if(!test(axes[i],.00025)) return false;
        return true;
    }
};
} // namespace voxics::lab::mill::detail
