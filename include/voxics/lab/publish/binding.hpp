#pragma once

#include "partition.hpp"

namespace voxics::lab::publish {

// Use the solver's list as the reference. Empty members and order within
// each member matter even if both lists contain the same number of keys.
template<class Physical,class Drawing>
void verifyDrawing(std::uint64_t physicalRevision,const Physical& physical,
                   std::uint64_t drawingRevision,const Drawing& drawing) {
    if(physicalRevision!=drawingRevision || physical.size()!=drawing.size())
        throw std::invalid_argument("stale drawing revision or member count");
    for(std::size_t m=0;m<physical.size();++m) {
        if(physical[m].size()!=drawing[m].size() ||
           !std::equal(physical[m].begin(),physical[m].end(),drawing[m].begin()))
            throw std::invalid_argument("stale drawing membership");
    }
}

// A split primitive may still refer to an original, authored mesh. Check
// every distinct source once. Resolve its parent from the physical scene
// independently of the proposed map. Ambiguous resolutions must throw.
struct Parent {
    std::uint64_t source,original;
};
template<class Resolve>
void verifyParents(std::span<const Selection> physical,
                   std::span<const Parent> claimed,Resolve resolve) {
    std::size_t next=0;
    for(std::size_t i=0;i<physical.size();++i) {
        auto key=physical[i].key;
        if(i && !(physical[i-1].key<key))
            throw std::invalid_argument("invalid physical selection");
        if(i && physical[i-1].key.source==key.source) continue;
        if(next==claimed.size() || claimed[next].source!=key.source ||
           claimed[next].original!=resolve(key.source))
            throw std::invalid_argument("wrong or missing author");
        ++next;
    }
    if(next!=claimed.size()) throw std::invalid_argument("extra author");
}

// For a host with one shape per surviving interval, compare the physical
// keys (from partition) to the proposed source-to-slot map. Both are in
// increasing key order. The actual shapes can have any storage order.
// Reconstruct the shape independently inside matches, including rotation,
// material and cut history. Checking only the centre and radii is unsafe.
struct Collider {
    Key key;
    std::size_t slot;
};
template<class Matches>
void verifyColliders(std::span<const Key> physical,std::span<const Collider> claimed,
                     std::size_t shapes,Matches matches) {
    if(physical.size()!=claimed.size() || claimed.size()!=shapes)
        throw std::invalid_argument("incomplete collision coverage");
    std::vector<unsigned char> used(shapes);
    for(std::size_t i=0;i<physical.size();++i) {
        auto key=physical[i];
        auto slot=claimed[i].slot;
        if((i && !(physical[i-1]<key)) || key!=claimed[i].key || slot>=shapes || used[slot])
            throw std::invalid_argument("duplicate or mismatched collider");
        if(!matches(key,slot)) throw std::invalid_argument("wrong collision geometry");
        used[slot]=1;
    }
}

} // namespace voxics::lab::publish
