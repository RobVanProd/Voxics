#include "voxics/lab/mill/site.hpp"

#include <stdexcept>

namespace voxics::lab::mill {
Site::Site():grid(capacity) {
    using M=Material;
    using P=Part;
    auto put=[&](int x,int y,int z,M m,P p) {
        if(!inside({x,y,z})) throw std::logic_error("outside mill kit");
        grid[key(x,y,z)]={m,p};
    };
    auto box=[&](int x,int y,int z,int w,int h,int d,M m,P p) {
        for(int b=y;b<y+h;++b) for(int c=z;c<z+d;++c) for(int a=x;a<x+w;++a)
            put(a,b,c,m,p);
    };
    for(int story=0;story<strata;++story) {
        int b=storey*story;
        // Timber floor over transverse joists. The stairwell is open.
        box(-80,b+30,-35,160,2,70,M::Oak,P::Deck);
        box(54,b+30,-30,22,2,33,M::Air,P::Air);
        for(int x=-68;x<=52;x+=20) box(x,b+28,-35,2,2,70,M::Beam,P::Deck);
        // Short internal walls with real doorways. These and the stair
        // treads are solids, visible and pickable through the exterior.
        for(int x:{-48,16}) {
            box(x,b,-35,2,30,70,M::Lining,P::Divider);
            for(int z:{-18,14}) box(x,b,z,2,23,11,M::Air,P::Air);
        }
        box(-80,b,0,160,30,2,M::Lining,P::Divider);
        for(int x:{-71,-21,34,58}) box(x,b,0,12,23,2,M::Air,P::Air);
        if(story+1<strata) for(int i=0;i<16;++i)
            box(64,b+2*i,-31+i*2,12,2,3,M::Beam,P::Joinery);

        auto wall=[&](bool end,int sign) {
            P p=end?(sign>0?P::East:P::West):(sign>0?P::Front:P::Back);
            const int half=end?38:80,outer=end?82:37;
            // Depth is measured inwards from the outside face.
            auto run=[&](int x,int y,int depth,int w,int h,int d,M m) {
                int z=sign>0?outer+1-depth-d:-outer-1+depth;
                if(end) box(z,b+y,x,d,h,w,m,p);
                else box(x,b+y,z,w,h,d,m,p);
            };
            run(-half,0,0,half*2,32,3,M::Brick);
            run(-half,0,-1,half*2,2,4,story?M::Lime:M::Base);
            run(-half,29,-1,half*2,1,4,M::Lime);
            if(story==strata-1) run(-half,31,-2,half*2,1,5,M::Sill);
            int n=end?1:2;
            for(int i=-n;i<=n;++i) {
                int x=end?i*23:i*32;
                bool door=story==0 && i==0;
                int w=end?12:16;
                if(door) w+=4;
                int l=x-w/2;
                int y=door?0:7;
                int h=26-y;
                run(l,y,-1,w,h,4,M::Air);
                run(l-2,26,-1,w+4,2,2,M::Sill);
                if(!door) run(l-1,y-1,-2,w+2,1,4,M::Sill);
                run(l,y,1,w,h,1,door?M::Trim:M::Glass);
                for(int u:{l,x-1,l+w-1}) run(u,y,1,1,h,1,M::Trim);
                for(int t:{y,19,25}) run(l,t,1,w,1,1,M::Trim);
                if(door) {
                    run(l+1,20,1,w-2,5,1,M::Glass);
                    run(x-1,y,0,2,h,1,M::Iron);
                }
            }
            // Pilasters at the masonry returns.
            for(int x:{-half,half-3}) run(x,0,-1,3,32,2,M::Lime);
        };
        wall(false,1);wall(false,-1);
        wall(true,1);wall(true,-1);
    }
    // The sloping skin is backed by a connected, stepped tile layer.
    // Both gables have a punched, recessed round vent.
    for(int z=-42;z<42;++z) {
        int distance=std::max(z,-z-1);
        int roof=153-(2*distance+1)/3;
        if(distance<38) for(int x:{-83,80}) {
            for(int y=128;y<roof;++y) {
                int r2=(2*z+1)*(2*z+1)+(2*y-277)*(2*y-277);
                if(r2<110) {
                    if(y%3==0) put(x+1,y,z,M::Iron,P::Gable);
                } else box(x,y,z,3,1,1,r2<186?M::Sill:M::Lime,P::Gable);
            }
        }
        box(-86,roof,z,172,2,1,M::Roof,P::Roof);
        for(int x:{-86,85}) put(x,roof,z,M::Trim,P::Roof);
    }
    for(int z:{-42,41}) box(-86,126,z,172,1,1,M::Copper,P::Roof);
    box(-86,155,-1,172,1,2,M::Copper,P::Roof);
    // A flue and cap at the rear of the mill.
    box(-72,128,-25,9,32,9,M::Brick,P::Stack);
    box(-73,160,-26,11,2,11,M::Base,P::Stack);
    box(-70,128,-23,5,34,5,M::Air,P::Air);

    for(int c=0;c<capacity;++c) if(grid[c].material!=M::Air) {
        cells.push_back(c);
        double m=properties(grid[c].material).mass;
        mass+=m;
        com+=center(c)*m;
    }
    com/=mass;
}
} // namespace voxics::lab::mill
