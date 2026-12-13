#pragma once

#include "voxics/lab/publish/batch.hpp"
#include "voxics/lab/publish/geometry.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace voxics::lab::publish {

struct Totals {
    std::size_t cells{},boxes{},panels{};
};

// Build a possible complete member before transferring its material.
// The shape pass checks membership against its current source. The face
// pass sees just this future member, even where the source continues
// past a fracture. The caller must recheck the exact ordered cells and
// their new owner against the same immutable field before publication.
template<class Field,class Run,class Scratch>
auto prepareMember(const Field& field,std::span<const int> owners,int source,
                   std::span<const int> cells,Run run,Scratch scratch)
                   ->std::shared_ptr<const Skin<typename Field::Tag>> {
    if(source<0 || cells.empty() || cells.front()<0 || std::size_t(cells.back())>=owners.size() ||
       std::adjacent_find(cells.begin(),cells.end(),[](int a,int b){return a>=b;})!=cells.end())
        throw std::logic_error("invalid proposed member");
    std::shared_ptr<Skin<typename Field::Tag>> shape,faces;
    run(2,[&](std::size_t lane) {
        if(!lane) shape=detail::buildSkin<true,false>(field,owners,source,cells,scratch(0));
        else faces=detail::buildSkin<false,true,true>(field,owners,source,cells,scratch(1));
    });
    if(!shape || !faces || shape->count!=int(cells.size()) || faces->count!=shape->count)
        throw std::logic_error("incomplete proposed member");
    shape->panels=std::move(faces->panels);
    return shape;
}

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
        bool whole{};
    };
    std::vector<Job> jobs;
    std::vector<std::size_t> cost;
public:
    void add(int id,int count,std::span<const int> cells,Result& target) {
        if(count<0 || std::size_t(count)>cells.size()) throw std::logic_error("invalid owner count");
        jobs.push_back({id,count,count?cells:cells.first(0),&target,{}});
        cost.push_back(jobs.back().cells.size());
    }
    // Complete, unique material for one moving ID. A fixed tile can have
    // neighbours of the same owner outside its span and must use add().
    void addMember(int id,std::span<const int> cells,Result& target) {
        if(id<=0) throw std::logic_error("expected a moving member");
        add(id,int(cells.size()),cells,target);
        jobs.back().whole=true;
    }
    // run(n,task) joins all n tasks, even on failure. Each task gets its
    // own scratch. No destination is replaced until every result passes.
    template<class Field,class Run,class Group,class Scratch>
    Totals finish(const Field& field,std::span<const int> owners,std::size_t lanes,
                  Run run,Group independent,Scratch scratch) {
        // Splitting one large job by output avoids a serial tail without
        // dividing the member, its greedy runs or its inertia reduction.
        // Small jobs retain the single traversal and allocation.
        auto split=jobs.size();
        std::span<const std::size_t> work=cost;
        std::vector<std::size_t> weights;
        if(lanes>1 && !jobs.empty()) {
            auto largest=std::max_element(cost.begin(),cost.end());
            if(*largest>=8192) {
                split=std::size_t(largest-cost.begin());
                weights=cost;
                weights[split]=(*largest+1)/2;
                weights.push_back(*largest/2);
                work=weights;
            }
        }
        std::shared_ptr<Skin<Tag>> shape,faces;
        prepare(work,lanes,run,independent,[&](std::size_t i,std::size_t lane) {
            if(i==jobs.size()) {
                auto& j=jobs[split];
                if(j.whole) {
                    // The parallel shape pass still checks every owner.
                    // Check order before using the one-way neighbour scan.
                    auto bad=[](int a,int b){return a>=b;};
                    if(std::adjacent_find(j.cells.begin(),j.cells.end(),bad)!=j.cells.end())
                        throw std::logic_error("unordered member cells");
                    faces=detail::buildSkin<false,true,true>(field,owners,j.id,j.cells,scratch(lane));
                } else faces=detail::buildSkin<false,true>(field,owners,j.id,j.cells,scratch(lane));
                return;
            }
            auto& j=jobs[i];
            if(i==split) shape=detail::buildSkin<true,false>(field,owners,j.id,j.cells,scratch(lane));
            else if(j.count) j.result=bake(field,owners,j.id,j.cells,scratch(lane));
        });
        if(split!=jobs.size()) {
            auto& j=jobs[split];
            if(!shape || !faces || faces->count!=j.count)
                throw std::logic_error("incomplete surface product");
            shape->panels=std::move(faces->panels);
            j.result=std::move(shape);
        }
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
