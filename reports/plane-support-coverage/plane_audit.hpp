#pragma once
#include "voxics/collision.hpp"
#include <algorithm>
#include <iomanip>
#include <iostream>
namespace plane_audit {
using namespace voxics;
struct Context;
inline thread_local const Context* current=nullptr;
struct Context {
    const Context* old=current;
    std::uint64_t tick;
    unsigned sub,a,b;
    Context(bool active,std::uint64_t tick_,unsigned s,unsigned aa,unsigned bb):tick(tick_),sub(s),a(aa),b(bb) {
        if(active)current=this;
    }
    ~Context(){current=old;}
};
inline void dump(const std::vector<Contact>& raw,const ContactManifold& m,Quat q,bool plane_a,double d,double p) {
    constexpr std::uint64_t orient=1ULL<<63;
    for(const auto& c:raw) {
        int slot=-1;
        for(unsigned i=0;i<m.count;++i)if(c.feature_id==m.contacts[i].feature_id)slot=static_cast<int>(i);
        const auto source=plane_a?c.local_b:c.local_a, target=plane_a?c.local_a:c.local_b;
        std::cerr<<std::setprecision(17)<<current->tick<<','<<current->sub<<','<<current->a<<','<<current->b<<','
                 <<(c.feature_id&~orient)<<','<<slot<<','<<c.separation<<','<<(c.separation<0?0:c.separation<=p?1:2)
                 <<','<<d<<','<<p<<','<<source.x<<','<<source.y<<','<<source.z
                 <<','<<target.x<<','<<target.y<<','<<target.z
                 <<','<<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<','<<static_cast<unsigned>(m.count)<<'\n';
    }
}
}
