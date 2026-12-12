// Optional detached instrumentation only. One serial replay process, no live World.
#pragma once
#include "pair_tape.hpp"
#include <chrono>
#include <iostream>
#include <map>

namespace pair_profile {
using namespace prp_tape;
enum Stage : unsigned { Vertex,Center,Corner,Seed,Line,Descent,Final,ProjectVertex,ProjectFinal };
struct Seen {bool scalar{},full{},projected{},vertex{};};
using Key=std::array<Word,3>;
struct Counts {
    Word calls{},same{},same_full{},vertex{},inside{},probes{},duplicate_probes{},duplicate_vertex{},
         full_probes{},duplicate_full{};
};
struct Direction {
    std::map<Key,Seen> seen;
};
inline std::array<Counts,9> count{};
inline void log(Direction& d,Stage k,Vec3 p,const SdfQuery& q) {
    auto& old=d.seen[{bits(p.x),bits(p.y),bits(p.z)}];
    auto& r=count[k];
    const bool projected=k==ProjectVertex || k==ProjectFinal;
    const bool full=k==Vertex || k==Seed || k==Descent || k==Final;
    const bool hit=projected?old.projected:(full?old.full:old.scalar);
    ++r.calls;r.same+=hit;r.same_full+=old.full;r.vertex+=old.vertex;r.inside+=q.field_value<0;
    const auto probes=projected?q.projection_probes:q.field_probes;
    const auto full_probes=projected?q.full_field_probes-1:q.full_field_probes;
    r.probes+=probes;r.duplicate_probes+=hit?probes:0;
    r.duplicate_vertex+=(hit && old.vertex)?probes:0;
    r.full_probes+=full_probes;r.duplicate_full+=hit?full_probes:0;
    old.scalar=true;old.full|=full;old.projected|=projected;old.vertex|=k==Vertex;
}
using Clock=std::chrono::steady_clock;
using Stamp=Clock::time_point;
inline unsigned long long sample_ns{},patch_ns{},reduce_ns{},exit_ns{},exit_calls{};
inline unsigned long long ns(Stamp start) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
}
inline void finish() {
    for(std::size_t i=0;i<count.size();++i){
        const auto& r=count[i];
        std::cout<<"C "<<i<<' '<<r.calls<<' '<<r.same<<' '<<r.same_full<<' '<<r.vertex<<' '<<r.inside
                 <<' '<<r.probes<<' '<<r.duplicate_probes<<' '<<r.duplicate_vertex<<' '<<r.full_probes
                 <<' '<<r.duplicate_full<<'\n';
    }
    std::cout<<"T "<<sample_ns<<' '<<patch_ns<<' '<<reduce_ns<<' '<<exit_ns<<' '<<exit_calls<<'\n';
}
} // namespace pair_profile
