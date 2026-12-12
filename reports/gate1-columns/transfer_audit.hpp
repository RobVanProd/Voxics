#pragma once
// Passive sidecar for R6G. This file is only included by the test copy of
// world.cpp. No geometry or response from the audit is visible to the solver.
#include "voxics/world.hpp"
#include <cstdlib>
#include <iostream>
#include <vector>

namespace voxics::transfer_audit {
using Out=std::ostream;
inline unsigned parameter(const char* key) {
    const char* p=std::getenv(key);
    if(!p || !*p)throw std::invalid_argument(key);
    return static_cast<unsigned>(std::stoul(p));
}

struct Observer {
    unsigned tick,a,b;
    bool active;
    std::vector<Contact> raw;
    explicit Observer(unsigned t):tick(t),a(parameter("VPRP_A")),b(parameter("VPRP_B")),
        active(t==parameter("VPRP_TICK")) {
        if(a==0 || a>=b)throw std::invalid_argument("VPRP_A/B");
        std::clog.precision(17);
    }
    bool watches(BodyId x,BodyId y)const {return x==a && y==b;}
    std::vector<Contact>* buffer(BodyId x,BodyId y) {
        // Exactly one task owns the unique ordered pair during discovery.
        return active && watches(x,y)?&raw:nullptr;
    }
    static void vec(Vec3 v){std::clog<<' '<<v.x<<' '<<v.y<<' '<<v.z;}
    Out& tag(char c,unsigned s)const {return std::clog<<c<<' '<<tick<<' '<<s;}
    void bodies(char c,unsigned s,const std::vector<Body>& scene)const {
        if(!active)return;
        for(const auto id:{a,b}) {
            const auto& body=scene.at(id);
            if(c=='B' && s==0) {
                tag('C',s)<<' '<<id;
                vec(body.local_com);
                for(const auto p:body.map.solidVoxels())std::clog<<' '<<p.x<<' '<<p.y<<' '<<p.z;
                std::clog<<'\n';
            }
            const auto q=body.orientation;
            tag(c,s)<<' '<<id<<' '<<body.mass;
            vec(body.position);vec(body.linear_velocity);vec(body.angular_velocity);
            vec({});std::clog<<' '<<q.w<<' '<<q.x<<' '<<q.y<<' '<<q.z<<'\n';
        }
    }
    template<class Rows,class Cache>
    void discover(unsigned s,const Rows& rows,const Cache& previous)const {
        if(!active)return;
        for(const auto& p:raw) {
            tag('R',s)<<' '<<p.feature_id<<' '<<p.separation;
            vec(p.local_a);vec(p.local_b);vec(p.normal);std::clog<<'\n';
        }
        for(const auto& [k,p]:previous)
            if(watches(k.a,k.b))tag('L',s)<<' '<<k.feature<<' '<<p.normal_impulse<<'\n';
        for(const auto& r:rows) {
            const auto& k=r.key;
            tag('T',s)<<' '<<k.a<<' '<<k.b<<' '<<k.feature<<' '<<r.contact.separation<<' '
                      <<r.normal_impulse<<' '<<r.matched<<' '<<r.margin<<'\n';
        }
    }
    template<class Rows> void values(char c,unsigned s,const Rows& rows)const {
        if(!active)return;
        for(const auto& r:rows) {
            const auto& k=r.key;
            if(!watches(k.a,k.b))continue;
            tag(c,s)<<' '<<k.feature<<' '<<r.normal_impulse<<' '<<r.disk;
            vec(r.tangent);std::clog<<'\n';
        }
    }
};
} // namespace voxics::transfer_audit
