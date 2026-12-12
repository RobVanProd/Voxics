#pragma once
// Passive data exported only from generated diagnostic copies of world.cpp.
// Each row describes the *existing* discovery, before and after the ordinary
// response. Native doubles, same host, no interchange or recovery semantics.
#include "voxics/world.hpp"
#include <array>
#include <cstdlib>
#include <fstream>
#include <span>
#include <vector>

namespace voxics::p3t {
inline double kinetic(const Body& b) {
    if(b.is_static)return 0;
    const auto q=rotationMatrix(b.orientation);
    return .5*(b.mass*lengthSquared(b.linear_velocity)
            +dot(b.angular_velocity,(q*b.inertia_local*transpose(q))*b.angular_velocity));
}

struct Danger {
    double a{},b{},n{},kept{},closing{},gaplo{1e30},gaphi{-1e30},old{};
    double raw1{-1e30},kept1{-1e30},raw2{-1e30},kept2{-1e30},radius_h{};
    void see(const Body& x,const Body& y,const Contact& p,double h,bool selected) {
        const auto ra=rotate(x.orientation,p.local_a-x.local_com);
        const auto rb=rotate(y.orientation,p.local_b-y.local_com);
        const auto v=x.linear_velocity+cross(x.angular_velocity,ra)
                     -y.linear_velocity-cross(y.angular_velocity,rb);
        const double approach=-h*dot(v,p.normal);
        if(selected) {
            ++kept;
            closing+=approach>p.separation;
            gaplo=std::min(gaplo,p.separation);gaphi=std::max(gaphi,p.separation);
            kept1=std::max(kept1,approach-p.separation);
            kept2=std::max(kept2,2*approach-p.separation);
        } else {
            ++n;
            raw1=std::max(raw1,approach-p.separation);
            raw2=std::max(raw2,2*approach-p.separation);
        }
    }
};

struct State {
    double mass{};
    Vec3 position,v,w;
    Mat3 inertia,inv;
    Vec3 vs,ws;
    double k0{},ki{},kq{},yq{};
};

struct Row {
    double a{},b{},gap{};
    Vec3 ra,rb,n;
    double warm{};
    Vec3 wt;
    double applied{};
    Vec3 tangent;
    double solved{};
    Vec3 st;
    double disk{};
};
static_assert(sizeof(Danger)==13*8 && sizeof(State)==38*8 && sizeof(Row)==25*8);

struct Tape {
    std::ofstream stream;
    std::vector<Danger> pairs;
    std::vector<Row> points;
    std::vector<State> state;
    explicit Tape(const char* path):stream(path,std::ios::binary) {
        stream.exceptions(std::ios::badbit|std::ios::failbit);
    }
    template<class Rows>
    void pre(const std::vector<Body>& bodies,const Rows& rows) {
        state.resize(bodies.size());
        for(const auto& b:bodies) {
            auto& z=state[b.id];
            const auto q=rotationMatrix(b.orientation);
            z.mass=b.is_static?0:b.mass;z.position=b.position;
            z.v=b.linear_velocity;z.w=b.angular_velocity;
            z.inertia=q*b.inertia_local*transpose(q);
            z.inv=b.worldInverseInertia();
            z.k0=kinetic(b);
        }
        points.clear();
        for(const auto& r:rows) {
            const auto& x=bodies[r.key.a];const auto& y=bodies[r.key.b];const auto& p=r.contact;
            points.push_back({double(x.id),double(y.id),p.separation,
                              rotate(x.orientation,p.local_a-x.local_com),
                              rotate(y.orientation,p.local_b-y.local_com),
                              p.normal,r.normal_impulse,r.tangent});
        }
    }
    template<class R> void observe(std::size_t i,const R& r) {
        auto& p=points.at(i);p.applied=r.normal_impulse;p.tangent=r.tangent;p.disk=r.disk;
    }
    template<class Rows> void solved(const std::vector<Body>& bodies,const Rows& rows) {
        for(const Body& b:bodies) {
            auto& z=state[b.id];z.vs=b.linear_velocity;z.ws=b.angular_velocity;
        }
        for(std::size_t i=0;i<rows.size();++i) {
            points.at(i).solved=rows[i].normal_impulse;points[i].st=rows[i].tangent;
        }
    }
    void integrated(const std::vector<Body>& bodies) {
        for(const Body& b:bodies)state[b.id].ki=kinetic(b);
    }
    void finish(std::size_t tick,unsigned s,const std::vector<Body>& bodies) {
        for(const Body& b:bodies) {
            auto& z=state[b.id];z.kq=kinetic(b);z.yq=b.position.y;
        }
        const auto put=[&](const auto& v) {
            if(v.size())stream.write(reinterpret_cast<const char*>(v.data()),v.size()*sizeof(v[0]));
        };
        put(std::array<double,5>{double(tick),double(s),double(state.size()),
                                 double(points.size()),double(pairs.size())});
        put(state);put(points);put(pairs);
        pairs.clear();
        if(tick==360 && s==3)stream.flush();
    }
};
}
