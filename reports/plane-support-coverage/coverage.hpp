#pragma once
#include "voxics/collision.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <string_view>

namespace coverage_trial {
using namespace voxics;
constexpr double round_factor=64*std::numeric_limits<double>::epsilon();
inline bool enabled(){
    static const bool enabled=[] {
        const auto* value=std::getenv("VOXICS_TRIAL_PLANE_COVERAGE");
        return value && std::string_view(value)=="1";
    }();
    return enabled;
}
inline bool replace(ContactManifold& m,const std::vector<Contact>& raw,Quat rotation,bool plane_a,double base){
    if(!enabled() || m.count<2 || !(m.contacts[0].separation<0 && m.contacts[1].separation<0))return false;
    const auto local=[&](const Contact& c){return plane_a?c.local_b:c.local_a;};
    const Vec3 start=local(m.contacts[0]),normal=m.contacts[0].normal;
    const Vec3 n_axis=std::abs(normal.x)<.7?Vec3{1,0,0}:Vec3{0,1,0};
    const Vec3 u=normalized(cross(normal,n_axis)),v=cross(normal,u);
    struct P {double x,y;};
    const auto p=[&](const Contact& c) {
        const auto offset=rotate(rotation,local(c)-start);
        return P{dot(offset,u),dot(offset,v)};
    };
    const auto sq=[](P a){return a.x*a.x+a.y*a.y;};
    const P edge=p(m.contacts[1]);
    const auto span=sq(edge);
    double scale=span;
    for(const auto& c:raw)if(c.separation<=base)scale=std::max(scale,sq(p(c)));
    const double rounding=round_factor*scale;
    if(!(span>rounding) || !std::isfinite(rounding))return false;
    unsigned penetrations=0;
    const auto area=[&](P x){return std::abs(edge.x*x.y-edge.y*x.x);};
    for(const auto& c:raw)if(c.separation<0){
        const auto x=p(c);
        const auto projection=edge.x*x.x+edge.y*x.y;
        if(area(x)>rounding || projection< -rounding || projection>span+rounding)return false;
        ++penetrations;
    }
    if(penetrations<3)return false;
    const auto before=[](const Contact& a,const Contact& b) {
        return a.separation==b.separation?a.feature_id<b.feature_id:a.separation<b.separation;
    };
    double best_area=rounding;
    const Contact* best=nullptr;
    for(const auto& c:raw)if(c.separation>=0 && c.separation<=base){
        const auto triangle=area(p(c));
        if(triangle>rounding && (!best || triangle>best_area+rounding
                             || (std::abs(triangle-best_area)<=rounding && before(c,*best)))){
            best=&c;
            best_area=triangle;
        }
    }
    if(!best)return false;
    m.contacts[2]=*best;
    m.count=3;
    return true;
}
}
