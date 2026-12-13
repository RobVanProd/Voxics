#pragma once

#include "state.hpp"

#include <stdexcept>

namespace voxics::lab::mill {

// A release takes its patch lists in support discovery order. An earlier
// read-only pass may borrow them while the standing graph is immutable.
// Uncut patches are connected by construction. Only patches that lose
// cells at the seam need another cell-level connectivity search.
class ReleasedPatches {
public:
    struct Edge {Cell here,there;};
    struct Part {
        std::vector<Cell> storage;
        std::vector<Edge> edges;
        std::span<const Cell> cells;
        std::span<const Edge> boundary;
        std::vector<int> neighbors;
        std::vector<Edge> contacts;
        bool damaged{},visited{};
        Part()=default;
        Part(Part&&)=default;
        Part& operator=(Part&&)=default;
    };

    void reserve(std::size_t labels,std::size_t count) {
        slot_.assign(labels,-1);
        parts_.reserve(count);
    }
    bool active() const {return !slot_.empty();}
    bool contains(int id) const {return slot_[id]>=0;}

    Part& view(int id,std::span<const Cell> cells,std::span<const Edge> boundary) {
        slot_[id]=int(parts_.size());
        auto& part=parts_.emplace_back();
        part.cells=cells;
        part.boundary=boundary;
        count_+=part.cells.size();
        return part;
    }
    Part& take(int id,std::vector<Cell>& cells,std::vector<Edge>& boundary) {
        auto& part=view(id,cells,boundary);
        // The spans follow the allocations through the swap.
        part.storage.swap(cells);
        part.edges.swap(boundary);
        return part;
    }
    bool sameCells(std::span<const Cell> expected) const {
        if(count_!=expected.size()) return false;
        for(const auto& p:parts_) {
            if(!std::equal(p.cells.begin(),p.cells.end(),expected.begin())) return false;
            expected=expected.subspan(p.cells.size());
        }
        return true;
    }
    const auto& boundary(int id) const {return parts_[slot_[id]].boundary;}

    // Single use. The only marked cells on entry are the crushed ones.
    // Marks and the ordinal set are empty again on return.
    std::vector<std::vector<Cell>> islands(Baker& baker,std::span<const int> label,
                                          std::span<const Cell> crushed) {
        auto& mark=baker.marks;
        for(Cell c:crushed) parts_[slot_[label[c]]].damaged=true;
        for(auto& p:parts_) if(p.damaged)
            for(Cell c:p.cells) mark[c]=!mark[c];

        // 1 is a surviving cell in a damaged patch. 2 is an adjoining
        // cell in an intact patch. Only those interfaces need a lookup
        // in the full label grid during the mixed walk.
        for(auto& p:parts_) if(p.damaged) for(auto e:p.boundary) {
            if(!mark[e.here]) continue;
            int i=slot_[label[e.there]];
            if(i>=0 && !parts_[i].damaged) {
                parts_[i].contacts.push_back(e);
                mark[e.there]=2;
            }
        }

        std::vector<std::vector<Cell>> result;
        std::size_t accounted=crushed.size();
        std::vector<int> patches;
        std::vector<Cell> cells;
        auto addPatch=[&](int i) {
            if(i<0 || parts_[i].visited || parts_[i].damaged) return;
            parts_[i].visited=true;
            patches.push_back(i);
        };
        auto addCell=[&](Cell c) {
            if(mark[c]==1) {
                mark[c]=0;
                cells.push_back(c);
            } else if(mark[c]==2) addPatch(slot_[label[c]]);
        };
        auto collect=[&](Cell seed,int intact) {
            patches.clear();
            cells.clear();
            if(intact>=0) addPatch(intact);
            else addCell(seed);
            std::size_t a=0,b=0,count=0;
            while(a<patches.size() || b<cells.size()) {
                for(;a<patches.size();++a) {
                    const auto& p=parts_[patches[a]];
                    count+=p.cells.size();
                    for(int id:p.neighbors) addPatch(slot_[id]);
                    for(auto e:p.contacts) if(mark[e.here]==1) addCell(e.here);
                }
                for(;b<cells.size();++b) for(int d:adj) addCell(cells[b]+d);
            }
            count+=cells.size();
            auto visit=[&](auto emit) {
                for(int i:patches) for(Cell c:parts_[i].cells) emit(c);
                for(Cell c:cells) emit(c);
            };
            if(count>=Baker::chipLimit) {
                visit([&](Cell c){baker.order.insert(c);});
                auto& part=result.emplace_back();
                part.reserve(count);
                baker.order.drain([&](auto c){part.push_back(Cell(c));});
            } else {
                // The seed and the exact six-neighbor flood order determine
                // the creation order, seeds and mass reduction of the grains.
                visit([&](Cell c){mark[c]=1;});
                auto tiny=baker.islands(std::span(&seed,1),true);
                result.push_back(std::move(tiny.at(0)));
            }
            if(!count || result.back().size()!=count)
                throw std::logic_error("inconsistent release component");
            accounted+=count;
        };
        // Pick the same first surviving seed for every component as a
        // single flood over the original concatenated patch lists.
        for(int i=0;i<int(parts_.size());++i) {
            auto& p=parts_[i];
            if(p.damaged) {
                for(Cell c:p.cells) if(mark[c]==1) collect(c,-1);
            } else if(!p.visited) collect(p.cells.front(),i);
        }
        for(auto& p:parts_) for(auto e:p.contacts) mark[e.there]=0;
        if(accounted!=count_) throw std::logic_error("incomplete release");
        return result;
    }
private:
    std::vector<Part> parts_;
    std::vector<int> slot_;
    std::size_t count_{};
};
} // namespace voxics::lab::mill
