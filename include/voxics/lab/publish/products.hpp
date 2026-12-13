#pragma once

#include "voxics/lab/publish/batch.hpp"
#include "voxics/lab/publish/geometry.hpp"

#include <stdexcept>
#include <utility>

namespace voxics::lab::publish {

struct Totals {
    std::size_t cells{},boxes{},panels{};
};

// One assignment per *existing* physical member or fixed tile. Both the
// input spans and the destination slots must stay alive until finish().
// Destinations are private to the simulation thread. A reader retaining
// one of the old shared_ptrs continues to see the complete old skin.
template<class Tag>
class Products {
    using Result=std::shared_ptr<const Skin<Tag>>;
    struct Job {
        int id,count;
        std::span<const int> cells;
        Result* target;
        Result result;
    };
    std::vector<Job> jobs;
    std::vector<std::size_t> cost;
public:
    void add(int id,int count,std::span<const int> cells,Result& target) {
        if(count<0 || std::size_t(count)>cells.size()) throw std::logic_error("invalid owner count");
        jobs.push_back({id,count,count?cells:cells.first(0),&target,{}});
        cost.push_back(jobs.back().cells.size());
    }
    // run(n,task) joins all n tasks, even on failure. Each task gets its
    // own scratch. No destination is replaced until every result passes.
    template<class Field,class Run,class Group,class Scratch>
    Totals finish(const Field& field,std::span<const int> owners,std::size_t lanes,
                  Run run,Group independent,Scratch scratch) {
        prepare(cost,lanes,run,independent,[&](std::size_t i,std::size_t lane) {
            auto& j=jobs[i];
            if(j.count) j.result=bake(field,owners,j.id,j.cells,scratch(lane));
        });
        Totals sum;
        for(auto& j:jobs) {
            if((j.result?j.result->count:0)!=j.count)
                throw std::logic_error("incomplete material product");
            if(!j.result) continue;
            sum.cells+=j.count;
            sum.boxes+=j.result->solids.size();
            sum.panels+=j.result->panels.size();
        }
        for(auto& j:jobs) *j.target=std::move(j.result);
        return sum;
    }
};
} // namespace voxics::lab::publish
