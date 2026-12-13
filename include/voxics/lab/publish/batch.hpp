#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <span>
#include <vector>

namespace voxics::lab::publish {

// Work order only. A job always writes its own private result. The caller
// installs results in source order after run() joins the complete group.
// group() does the independent loading solve, if required. Nothing here
// chooses members, splits a physical body or advances a simulation clock.
template<class Run,class Group,class Build>
void prepare(std::span<const std::size_t> costs,std::size_t lanes,
             Run run,Group group,Build build) {
    if(lanes<=1 || costs.empty()) {
        group();
        for(std::size_t i=0;i<costs.size();++i) build(i,0);
        return;
    }
    std::vector<std::size_t> order(costs.size());
    for(std::size_t i=0;i<order.size();++i) order[i]=i;
    std::sort(order.begin(),order.end(),[&](auto i,auto j) {
        return costs[i]>costs[j] || (costs[i]==costs[j] && i<j);
    });
    std::atomic<std::size_t> next=0;
    run(std::min(costs.size()+1,lanes),[&](std::size_t lane) {
        if(!lane) group();
        for(;;) {
            auto i=next.fetch_add(1,std::memory_order_relaxed);
            if(i>=order.size()) break;
            build(order[i],lane);
        }
    });
}
} // namespace voxics::lab::publish
