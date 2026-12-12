#pragma once
#include "voxics/math.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace voxics::fixed_work {
// A private read-only near-band cache for isolated fragment queries.
// Preserve exactly the original integer codes; never infer values in a
// missing owner, combine two inconsistent nodes, or use an old cache.
struct DirectTile {
    static constexpr int pitch=20,bias=4;
    static constexpr int count=pitch*pitch*pitch;
    static constexpr std::int8_t unset=-128;
    std::vector<std::int8_t> nodes;

    void clear(){std::vector<std::int8_t>{}.swap(nodes);}

    template<class Bricks>
    bool build(IVec3 dimensions,IVec3 table,const std::vector<std::int32_t>& owners,
               const Bricks& bricks) {
        clear();
        for(unsigned i=0;i<3;++i)if(dimensions[i]<1||dimensions[i]>8||table[i]<4)return false;
        std::vector<std::int8_t> data(count,unset);
        if(data.capacity()>16*1024)return false;
        for(int k=-1;k<=1;++k)for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i) {
            const auto idx=std::size_t(i+2)+std::size_t(table.x)*
                (std::size_t(j+2)+std::size_t(table.y)*std::size_t(k+2));
            if(idx>=owners.size())return false;
            const auto id=owners[idx];
            if(id<0 || std::size_t(id)>=bricks.size())return false;
            const auto& in=bricks[std::size_t(id)].values;
            const IVec3 first{8*i-2+bias,8*j-2+bias,8*k-2+bias};
            for(int z=std::max(0,-first.z);z<std::min(12,pitch-first.z);++z)
                for(int y=std::max(0,-first.y);y<std::min(12,pitch-first.y);++y)
                    for(int x=std::max(0,-first.x);x<std::min(12,pitch-first.x);++x) {
                        auto& out=data[(x+first.x)+pitch*((y+first.y)+pitch*(z+first.z))];
                        const auto v=in[x+12*(y+12*z)];
                        if(v<-64 || v>64 || (out!=unset && out!=v))return false;
                        out=v;
                    }
        }
        if(std::find(data.begin(),data.end(),unset)!=data.end())return false;
        nodes.swap(data);
        return true;
    }

    // All stencil offsets, including central gradients about both
    // endpoints, remain in a single live array. The range predicate
    // precedes truncation, including on malformed inputs.
    static bool contains(Vec3 u) {
        return u.x>=-3 && u.x<14 && u.y>=-3 && u.y<14 && u.z>=-3 && u.z<14;
    }
    const std::int8_t* address(IVec3 cell)const {
        return nodes.data()+((cell.x+bias)+pitch*((cell.y+bias)+pitch*(cell.z+bias)));
    }
};
} // namespace voxics::fixed_work
