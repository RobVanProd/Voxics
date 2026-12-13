#pragma once

#include "voxics/math.hpp"

#include <bit>
#include <cmath>
#include <memory>
#include <span>
#include <stdexcept>
#include <vector>

namespace voxics::lab::publish {
// A quad stores two extents along the cyclic axes after normal/2.
// Even faces point outwards on the positive axis. Scar means the
// adjacent rest voxel belonged to the building before the fracture.
template<class Material> struct Panel {
    IVec3 origin;
    int width,height;
    int normal;
    Material material;
    bool scar;
};
struct Box { Vec3 center,half; };
template<class Material> struct Skin {
    std::vector<Panel<Material>> panels;
    std::vector<Box> solids;
    Aabb bounds;
    int count{};
    double mass{};
    Vec3 center{};
    Mat3 inertia{},inverse{};
    double radius{};
};

namespace detail {
// For a whole member in increasing cell order, discover both sides of
// each Y/Z contact when we reach the second cell. The empty apron makes
// each consecutive run a single row, with X faces only at the ends.
// Bit 7 records occupancy even where all six faces have been cancelled.
inline void markMember(std::span<const int> cells,std::span<unsigned char> marks,
                       int plane,int sx) {
    for(std::size_t i=0;i<cells.size();) {
        int first=cells[i++],end=first+1;
        while(i<cells.size() && cells[i]==end) {++end;++i;}
        for(int c=first;c<end;++c) {
            int y=marks[c-plane]>>7,z=marks[c-sx]>>7;
            marks[c-plane]&=~4;
            marks[c-sx]&=~16;
            marks[c]=static_cast<unsigned char>((128|60)^(y<<3)^(z<<5));
        }
        marks[first]|=2;
        marks[end-1]|=1;
    }
}

// A large skin can be built by two independent readers of a single
// owner map. Both keep the same cell order and have private marks.
template<bool physical,bool visible,bool whole=false,class Field>
auto buildSkin(const Field& site,std::span<const int> owner,int id,
               std::span<const int> cells,std::span<unsigned char> marks)
               ->std::shared_ptr<Skin<typename Field::Tag>> {
    using Material=typename Field::Tag;
    auto pitch=site.spacing();
    auto stride=site.steps();
    int sx=stride[2],plane=stride[1];
    auto neighbor=[&](int n){return n&1?-stride[n/2]:stride[n/2];};
    auto corner=[&](IVec3 p){return Vec3{p.x*pitch,p.y*pitch,p.z*pitch};};
    auto skin=std::make_shared<Skin<Material>>();
    auto& s=*skin;
    Mat3 second;
    Vec3 origin{};
    IVec3 voxel{};
    int previous=-2;
    if constexpr(whole) {
        static_assert(visible && !physical);
        markMember(cells,marks,plane,sx);
        s.count=int(cells.size());
    } else for(int c:cells) {
        if(owner[c]!=id) continue;
        if constexpr(physical) {
            // The empty apron separates rows. Reuse the integer coordinates
            // on each X run, keeping the original floating point operations
            // and source order for mass, center and inertia.
            if(c==previous+1) ++voxel.x;
            else voxel=site.coordinates(c);
            previous=c;
            Vec3 p{voxel.x*pitch+pitch*.5,voxel.y*pitch+pitch*.5,voxel.z*pitch+pitch*.5};
            if(!s.count) origin=p;
            p-=origin;
            double m=site.weight(c);
            s.mass+=m;
            s.center+=p*m;
            second+=outer(p,p)*m;
        }
        ++s.count;
        int bits=physical?64:0;
        if constexpr(visible)
            for(int i=0;i<6;++i) bits|=int(owner[c+neighbor(i)]!=id)<<i;
        marks[c]=static_cast<unsigned char>(bits);
    }
    if(!s.count) return {};
    if constexpr(physical) {
        s.center/=s.mass;
        second-=outer(s.center,s.center)*s.mass;
        s.inertia=Mat3::identity()*(trace(second)+s.mass*pitch*pitch/6)-second;
        s.inverse=inverse(s.inertia);
        s.center+=origin;
        s.solids.reserve(16);
    }
    if constexpr(visible) s.panels.reserve(32);
    for(int c:cells) {
        if constexpr(whole) marks[c]&=63;
        if(!marks[c]) continue;
        const auto p=site.coordinates(c);
        if(physical && (marks[c]&64)) {
            int w=1,d=1,h=1;
            while(marks[c+w]&64) ++w;
            auto full=[&](int offset,int rows) {
                for(int z=0;z<rows;++z) for(int x=0;x<w;++x)
                    if(!(marks[offset+z*sx+x]&64)) return false;
                return true;
            };
            while(full(c+d*sx,1)) ++d;
            while(full(c+h*plane,d)) ++h;
            for(int y=0;y<h;++y) for(int z=0;z<d;++z) for(int x=0;x<w;++x)
                marks[c+y*plane+z*sx+x]&=63;
            Vec3 lo=corner(p),hi=corner(p+IVec3{w,h,d});
            s.solids.push_back({(lo+hi)*.5,(hi-lo)*.5});
            s.bounds.include(lo);s.bounds.include(hi);
            s.radius=std::max(s.radius,lengthSquared(max(abs(lo-s.center),abs(hi-s.center))));
        }
        while(visible && marks[c]) {
            int n=std::countr_zero(unsigned(marks[c])),bit=1<<n;
            int axis=n/2,u=stride[(axis+1)%3],v=stride[(axis+2)%3];
            Material m=site.tag(c);
            bool scar=site.tag(c+neighbor(n))!=Material{};
            auto good=[&](int i) {
                return (marks[i]&bit) && site.tag(i)==m &&
                    (site.tag(i+neighbor(n))!=Material{})==scar;
            };
            int w=1,h=1;
            while(good(c+w*u)) ++w;
            for(;;) {
                int i=0;
                while(i<w && good(c+h*v+i*u)) ++i;
                if(i<w) break;
                ++h;
            }
            for(int j=0;j<h;++j) for(int i=0;i<w;++i)
                marks[c+j*v+i*u]&=~bit;
            auto lo=p;
            if(!(n&1)) ++lo[axis];
            s.panels.push_back({lo,w,h,n,m,scar});
        }
    }
    if constexpr(physical) {
        s.radius=std::sqrt(s.radius);
        if(!finite(s.center)||!finite(s.inertia)||!finite(s.inverse)||!std::isfinite(s.radius))
            throw std::domain_error("nonfinite material geometry");
    }
    return skin;
}
} // namespace detail

// Destructive edits can change both sides of an interface. Emit faces only
// against a different owner. Greedy merging happens in the rest grid, before
// applying a piece's free rotation. A collision run may span materials, but
// never an unoccupied voxel. The visible mesh also preserves wounded faces.
//
// Inputs have a one-cell empty apron and strides {1, width*depth, width}.
// The scratch array is zero on entry and exit. Cells are unique, in
// canonical order, with no other owner's marks active on this lane.
template<class Field>
auto bake(const Field& site,std::span<const int> owner,int id,
          std::span<const int> cells,std::span<unsigned char> marks)
          ->std::shared_ptr<const Skin<typename Field::Tag>> {
    return detail::buildSkin<true,true>(site,owner,id,cells,marks);
}
} // namespace voxics::lab::publish
