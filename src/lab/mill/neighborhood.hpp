#pragma once

#include "broadphase.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

namespace voxics::lab::mill::detail {

// One unmodified pair of shapes. The radius encloses *all* corners
// about the moving center, including corners well away from the origin.
// The standing tree has a fixed center and orientation.
struct RunMotion {
    Vec3 center;
    Quat orientation;
    double radius{};

    bool bounded() const {
        auto [w,x,y,z]=orientation;
        return radius>=0 && radius<=1024 && lengthSquared(center)<=1.e10 &&
               std::abs(w*w+x*x+y*y+z*z-1.)<=1.e-12;
    }
    double turnFrom(Quat old) const {
        auto square=[](double v){return v*v;};
        auto [w,x,y,z]=orientation;
        return 2.000001*radius*std::sqrt(square(old.w-w)+square(old.x-x)+
                                        square(old.y-y)+square(old.z-z));
    }
};

class Neighborhood {
    struct Leaf {int i,j;};
    std::vector<Leaf> leaves;
    Vec3 separation{};
    Quat left{},right{};
    double range=-1;

    bool contains(const RunMotion& a,const RunMotion& b,Vec3 relative,double margin) const {
        // For a unit quaternion, |q p q* - r p r*| <= 2 |p| |q-r|.
        // This bounds displacement of every corner, and therefore the
        // change of either endpoint of an axis projection. Common
        // translation cancels. At the bounded Mill scale (authored local
        // coordinates < 1024), reserve 0.1 micrometre for roundoff
        // including the allowed norm error. Outside it, search afresh.
        Vec3 d=abs(relative-separation);
        return margin+std::max({d.x,d.y,d.z})+a.turnFrom(left)+b.turnFrom(right)+1.e-7<=range;
    }
public:
    // Invalidate the saved geometry when a slot gets a different pair.
    void reset() {range=-1;}
    template<class Tree,class Test>
    bool query(const Tree& a,const Tree& b,const RunMotion& x,const RunMotion& y,
               double margin,Test test) {
        auto relative=y.center-x.center;
        auto consider=[&](int i,int j) {
            if(a.boxes[i].bounds.expanded(margin).overlaps(b.boxes[j].bounds)) test(i,j);
        };
        bool bounded=x.bounded() && y.bounded();
        if(bounded && range>=margin && contains(x,y,relative,margin)) {
            for(auto [i,j]:leaves) consider(i,j);
            return true;
        }
        // Widen only the candidate search. The unmodified double bounds,
        // margin, SAT, contact clipping and reduction decide every hit.
        // Filtering a wider tree walk preserves the smaller walk's order.
        reset();
        if(bounded) {
            // Enough spare travel for a fragment to reuse its search
            // on the next tick. This does not expand the contact margin.
            constexpr double extra=.070;
            constexpr std::size_t capacity=4096;
            const double search=margin+extra;
            leaves.clear();
            a.pairs(b,search,[&](int i,int j) {
                if(leaves.size()<capacity) leaves.push_back({i,j});
                consider(i,j);
            });
            if(leaves.size()<capacity) {
                separation=relative;
                left=x.orientation;
                right=y.orientation;
                range=search;
            }
        } else a.pairs(b,margin,test);
        return false;
    }
};

// Merge the sorted pair keys between searches. A retired or consumed
// slot must never re-enter the merge, even if its key happens to match
// a later pair. A key must denote the same two immutable local trees
// until clear() is called. Only motion may change between queries.
class Neighborhoods {
    struct Slot {std::uint64_t key{};Neighborhood list;};
    std::vector<Slot> saved,scratch;
    std::size_t count{};
public:
    void clear() {count=0;}
    template<class Pairs>
    void begin(const Pairs& pairs) {
        if(scratch.size()<pairs.size()) scratch.resize(pairs.size());
        std::size_t old=0;
        for(std::size_t i=0;i<pairs.size();++i) {
            auto key=pairs[i].key();
            while(old<count && saved[old].key<key) ++old;
            if(old<count && saved[old].key==key) {
                std::swap(saved[old],scratch[i]);
                ++old;
            } else {
                scratch[i].key=key;
                scratch[i].list.reset();
            }
        }
        saved.swap(scratch);
        count=pairs.size();
    }
    Neighborhood& operator[](std::size_t i) {return saved[i].list;}
};
} // namespace voxics::lab::mill::detail
