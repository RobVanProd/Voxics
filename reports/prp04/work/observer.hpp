#pragma once
#include "voxics/collision.hpp"
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <stdexcept>
namespace cutcost {
using namespace voxics;
using Count=std::uint64_t;
inline Count now() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
enum Part { Pair, Direction, Samples, Patches, Finalize, SampleBatch, PatchBatch, Search, Finish,
            Parts };
inline const char* names[]={"pair","dir","samples","patches","reduce","sample_packet",
                            "patch_packet","patch_solve","patch_finish"};
struct Totals {
    Count calls{},items{},emits{},rejects{},ns{},queries{},empty{},empty_ns{},empty_queries{},
          inert{},inert_ns{},inert_queries{},positive{},negative{};
};
inline std::array<std::array<Totals,Parts>,361> ticks{};
inline int tick{};
inline Count neg{};
inline Count rejected(const NarrowphaseStats& s) {
    return s.rejected_speculative_normals+s.rejected_penetrating_normals+s.compatible_exit_recoveries+
           s.compatible_exit_failures+s.invalid_gradients+s.saturated_queries+s.outside_band_queries+
           s.projection_failures;
}
struct Mark {
    Count before,queries,failed,negative,start;
    Mark(Count n,const NarrowphaseStats& s):before(n),queries(s.sdf_queries),failed(rejected(s)),
        negative(neg),start(now()) {}
    void stamp(Part part,Count end,Count n,const NarrowphaseStats& s,Count items) const {
        const auto raw=n-before,q=s.sdf_queries-queries,r=rejected(s)-failed,
                   cost=end-start,m=neg-negative;
        auto& t=ticks[tick][part];
        ++t.calls;t.items+=items;t.emits+=raw;t.rejects+=r;t.queries+=q;t.ns+=cost;
        t.negative+=m;t.positive+=raw-m;
        if(!raw){
            ++t.empty;t.empty_ns+=cost;t.empty_queries+=q;
            if(!r){++t.inert;t.inert_ns+=cost;t.inert_queries+=q;}
        }
    }
    void done(Part part,Count n,const NarrowphaseStats& s,Count items=1)const{
        stamp(part,now(),n,s,items);
    }
};
inline void write(){
    std::puts("tick,part,calls,items,emits,rejects,ns,queries,empty,empty_ns,empty_queries,inert,inert_ns,inert_queries,positive,negative");
    for(unsigned i=1;i<=360;++i)for(unsigned p=0;p<Parts;++p){
        const auto& t=ticks[i][p];
        std::printf("%u,%s",i,names[p]);
        for(Count n:{t.calls,t.items,t.emits,t.rejects,t.ns,t.queries,t.empty,t.empty_ns,
                     t.empty_queries,t.inert,t.inert_ns,t.inert_queries,t.positive,t.negative})
            std::printf(",%llu",static_cast<unsigned long long>(n));
        std::putchar(10);
    }
}
} // namespace cutcost
