#pragma once
#include "voxics/world.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <stdexcept>
#include <string>
#include <vector>

namespace attribution {
using namespace voxics;
constexpr std::uint64_t high=1ULL<<63;
struct Trace {
    std::ofstream picked, warm, solved, dynamic, frames, stages;
    std::array<std::ofstream*,6> files{&picked,&warm,&solved,&dynamic,&frames,&stages};
    Trace(){
        const auto* path=std::getenv("VOXICS_CONTACT_ATTRIBUTION_DIR");
        if(!path)throw std::runtime_error("VOXICS_CONTACT_ATTRIBUTION_DIR is required");
        const auto dest=std::filesystem::path(path);
        std::filesystem::create_directories(dest);
        constexpr std::array<const char*,6> names{"selection","warm","solved","dynamic","frames","boundary"};
        for(unsigned i=0;i<files.size();++i){
            files[i]->open(dest/(std::string(names[i])+".csv"));
            if(!*files[i])throw std::runtime_error("cannot open scratch observation output");
            files[i]->imbue(std::locale::classic());
            *files[i]<<std::setprecision(17);
        }
        picked<<"tick,sub,body,raw,applied,changed,before_n,after_n,before_area,after_area,before_ids,after_ids\n";
        warm<<"tick,sub,body,id,old_id,miss,normal_warm,separation\n";
        solved<<"tick,sub,body,id,normal_j,tx,ty,tz,rx,ry,rz,separation\n";
        dynamic<<"tick,sub,a,b,rows,j\n";
        frames<<"tick,body,asleep,timer,x,y,z,qw,qx,qy,qz,vx,vy,vz,wx,wy,wz\n";
        stages<<"tick,sub,phase,body,asleep,timer,x,y,z,qw,qx,qy,qz,vx,vy,vz,wx,wy,wz\n";
    }
};
inline Trace* trace=nullptr; // Set only around the forward benchmark World::step.
struct Guard {
    explicit Guard(Trace& t){trace=&t;}
    ~Guard(){trace=nullptr;}
};
struct Context;
inline thread_local Context* current=nullptr;
struct Context {
    Context* prior=current;
    std::uint64_t tick;
    unsigned sub,a,b;
    Context(std::uint64_t tt,unsigned ss,unsigned aa,unsigned bb):tick(tt),sub(ss),a(aa),b(bb){
        if(trace)current=this;
    }
    ~Context(){current=prior;}
};
inline void vec(std::ostream& o,Vec3 v){o<<','<<v.x<<','<<v.y<<','<<v.z;}
inline void state(std::ostream& o,const Body& b){
    o<<','<<b.id<<','<<b.sleeping<<','<<b.sleep_timer;
    vec(o,b.position);
    const auto q=b.orientation;
    o<<','<<q.w<<','<<q.x<<','<<q.y<<','<<q.z;
    vec(o,b.linear_velocity);vec(o,b.angular_velocity);o<<'\n';
}
inline void frame(std::uint64_t tick,const Body& b){
    if(trace&&!b.is_static){trace->frames<<tick;state(trace->frames,b);}
}
inline void boundary(std::uint64_t tick,unsigned sub,const char* phase,const Body& b){
    if(trace&&!b.is_static&&tick>=20&&tick<=22){
        trace->stages<<tick<<','<<sub<<','<<phase;
        state(trace->stages,b);
    }
}
inline void warm(std::uint64_t tick,unsigned sub,BodyId body,std::uint64_t feature,
                 std::int64_t old,unsigned reason,double impulse,double separation){
    trace->warm<<tick<<','<<sub<<','<<body<<','<<(feature&~high)<<','<<old<<','<<reason
               <<','<<impulse<<','<<separation<<'\n';
}
inline void solved(std::uint64_t tick,unsigned sub,const Body& body,const Contact& c,double j,Vec3 tangent,bool plane_a){
    // The solver applies -impulse to B and +impulse to A.
    if(plane_a)tangent=-tangent;
    const auto r=rotate(body.orientation,(plane_a?c.local_b:c.local_a)-body.local_com);
    auto& o=trace->solved;
    o<<tick<<','<<sub<<','<<body.id<<','<<(c.feature_id&~high)<<','<<j;
    vec(o,tangent);vec(o,r);o<<','<<c.separation<<'\n';
}
struct P {double x{},y{};};
inline double det(P a,P b,P c){return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);}
inline double area(const ContactManifold& m,Quat q,bool plane_a){
    if(m.count<3)return 0;
    std::array<P,8> pts{};
    std::array<P,16> hull{};
    const Vec3 n=m.contacts[0].normal;
    const Vec3 u=normalized(cross(n,std::abs(n.x)<.7?Vec3{1,0,0}:Vec3{0,1,0})),v=cross(n,u);
    const auto coord=[&](const Contact& c){return plane_a?c.local_b:c.local_a;};
    const auto origin=coord(m.contacts[0]);
    for(unsigned i=0;i<m.count;++i){
        const auto w=rotate(q,coord(m.contacts[i])-origin);
        pts[i]={dot(w,u),dot(w,v)};
    }
    auto e=pts.begin()+m.count;
    std::sort(pts.begin(),e,[](P a,P b){return a.x!=b.x?a.x<b.x:a.y<b.y;});
    e=std::unique(pts.begin(),e,[](P a,P b){return a.x==b.x&&a.y==b.y;});
    const auto N=static_cast<int>(e-pts.begin());
    if(N<3)return 0;
    unsigned s=0;
    for(int i=0;i<N;++i){
        while(s>=2&&det(hull[s-2],hull[s-1],pts[i])<=0)--s;
        hull[s++]=pts[i];
    }
    const unsigned half=s+1;
    for(int i=N-2;i>=0;--i){
        while(s>=half&&det(hull[s-2],hull[s-1],pts[i])<=0)--s;
        hull[s++]=pts[i];
    }
    double a=0;
    for(unsigned i=0;i+1<s;++i)a+=hull[i].x*hull[i+1].y-hull[i].y*hull[i+1].x;
    return .5*std::abs(a);
}
inline void ids(std::ostream& out,const ContactManifold& m){
    for(unsigned i=0;i<m.count;++i){if(i)out<<':';out<<(m.contacts[i].feature_id&~high);}
}
inline void selection(const ContactManifold& stock,const ContactManifold& proposal,
                      std::size_t raw,bool applied,Quat q,bool plane_a){
    if(!current)return;
    bool changed=stock.count!=proposal.count;
    for(unsigned i=0;!changed&&i<stock.count;++i) {
        const auto& a=stock.contacts[i];const auto& b=proposal.contacts[i];
        changed=a.feature_id!=b.feature_id||a.local_a!=b.local_a||a.local_b!=b.local_b
             ||a.separation!=b.separation||a.normal!=b.normal||a.kind!=b.kind;
    }
    auto& out=trace->picked;
    out<<current->tick<<','<<current->sub<<','<<(plane_a?current->b:current->a)<<','<<raw<<','<<applied
       <<','<<changed<<','<<unsigned(stock.count)<<','<<unsigned(proposal.count)<<','<<area(stock,q,plane_a)
       <<','<<area(proposal,q,plane_a)<<',';
    ids(out,stock);out<<',';ids(out,proposal);out<<'\n';
}
}
