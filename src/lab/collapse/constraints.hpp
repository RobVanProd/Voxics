#pragma once

#include "voxics/math.hpp"

#include <numeric>
#include <vector>

// Shared by the two opt-in PRP-05 scenes. Witness generation, fracture
// and the independent geometry audits stay separate from row algebra.
namespace voxics::lab::collapse::impulse {
inline constexpr double friction=.62;

struct Velocity {
    Vec3 v,w;
    Vec3 at(Vec3 arm) const { return v+cross(w,arm); }
};

struct State {
    Velocity speed{},correction{};
    double im{};
    Mat3 inv{};
    void push(Velocity& dest,Vec3 arm,Vec3 p) const {
        dest.v+=p*im;
        dest.w+=inv*cross(arm,p);
    }
    Vec3 response(Vec3 arm,Vec3 p) const {
        return p*im+cross(inv*cross(arm,p),arm);
    }
};

struct Row {
    Vec3 ra,rb,normal,normal_response;
    Vec3 t1,t2;
    double mass,inv11,inv12,inv22;
    double gap,target,closing,split;
    double lambda;
    Vec3 lateral;

    void init(const State& a,const State& b) {
        auto kernel=[&](Vec3 p){return a.response(ra,p)+b.response(rb,p);};
        normal_response=kernel(normal);
        mass=1/dot(normal,normal_response);
        t1=std::abs(normal.x)>.7?normalized(Vec3{normal.y,-normal.x,0}):
                                    normalized(Vec3{0,normal.z,-normal.y});
        t2=cross(normal,t1);
        Vec3 u=kernel(t1),v=kernel(t2);
        double xx=dot(u,t1),xy=dot(u,t2),yy=dot(v,t2);
        double det=xx*yy-xy*xy;
        inv11=yy/det;
        inv12=-xy/det;
        inv22=xx/det;
    }
    void normalSolve(State& a,State& b,double relaxation) {
        Vec3 relative=b.speed.at(rb)-a.speed.at(ra);
        double error=target-dot(normal,relative);
        if(error<=0 && !split) return;
        double next=std::max(0.,split+relaxation*mass*error);
        Vec3 diff=normal*(next-split);
        a.push(a.speed,ra,-diff);
        b.push(b.speed,rb,diff);
        lambda+=next-split;
        split=next;
    }
    void solve(State& a,State& b) {
        Vec3 relative=b.speed.at(rb)-a.speed.at(ra);
        double next=std::max(0.,lambda+mass*(target-dot(normal,relative)));
        if(next==0 && lambda==0) return;
        double delta=next-lambda;
        lambda=next;
        relative+=normal_response*delta;
        double u=dot(relative,t1),v=dot(relative,t2);
        Vec3 slide=lateral-t1*(inv11*u+inv12*v)-t2*(inv12*u+inv22*v);
        double bound=friction*lambda;
        if(lengthSquared(slide)>bound*bound) slide*=bound/length(slide);
        Vec3 diff=normal*delta+(slide-lateral);
        a.push(a.speed,ra,-diff);
        b.push(b.speed,rb,diff);
        lateral=slide;
    }
};

struct Islands {
    std::vector<int> p;
    void reset(int count) {
        p.resize(count);
        std::iota(p.begin(),p.end(),0);
    }
    int root(int i) {
        while(p[i]!=i) { p[i]=p[p[i]]; i=p[i]; }
        return i;
    }
    void join(int a,int b) {
        a=root(a); b=root(b);
        if(a!=b) p[std::max(a,b)]=std::min(a,b);
    }
};
} // namespace voxics::lab::collapse::impulse
