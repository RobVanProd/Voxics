#pragma once

#include "scene.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace voxics::game::materials {
// Shared procedural tile set for the CPU renderer and portable meshes.
inline constexpr int tile=256;

inline int byte(double x) { return int(std::clamp(x,0.,255.)); }
inline unsigned hash(unsigned n) {
    n^=n>>16; n*=0x7feb352d; n^=n>>15; n*=0x846ca68b; n^=n>>16;
    return n;
}
inline double noise(int x,int y,unsigned mask=255) { return (hash((x&mask)+(y&mask)*291u)&65535)/65535.-.5; }
inline double smooth(int x,int y,int span) {
    int i=x/span,j=y/span;
    unsigned mask=tile/span-1;
    double a=(x%span)/double(span),b=(y%span)/double(span);
    return (noise(i,j,mask)*(1-a)+noise(i+1,j,mask)*a)*(1-b)
          +(noise(i,j+1,mask)*(1-a)+noise(i+1,j+1,mask)*a)*b;
}

struct Textures {
    using Tile=std::array<unsigned char,tile*tile>;
    std::array<Tile,11> light;
    Tile clouds;
    Textures() {
        for(int y=0;y<tile;++y) for(int x=0;x<tile;++x) {
            int i=y*tile+x;
            int edge=std::min({x,y,tile-1-x,tile-1-y});
            double n=noise(x,y),large=smooth(x,y,32),fine=smooth(x,y,8);
            double stains=noise(x,0)*std::max(0.,(y-164.)/92);
            double pits=n<-.475?-28:0;
            double cement=218+12*n+25*large+14*fine+stains*33+pits;
            auto set=[&](Finish k,double value){light[int(k)][i]=static_cast<unsigned char>(byte(value));};
            set(Finish::Solid,226);
            set(Finish::Stone,cement-(edge<3?14:0)-std::max(0,y-235)*1.2);
            set(Finish::Metal,226+7*n+10*large+19*stains+(edge<2?-12:0));
            set(Finish::Pane,145+y*.39+10*large+(((x+y/2)%182)<51?18:0)+(y<55?-19:0));
            set(Finish::Louvers,144+(y%18)*5+9*n);
            set(Finish::Hazard,((x+y)%130<58?215:43)+19*n);
            set(Finish::Stripe,209+28*n+41*fine+pits);
            set(Finish::Block,cement-((x%64<1||y%64<1)?30:0));
            set(Finish::Ribbed,219+16*large+6*n-(x%26<8?43:0)+(x%26<3?63:0));
            set(Finish::Asphalt,209+19*n+24*large+20*fine+11*smooth(x,y,64)+pits*.51-
                    (edge==0?45:edge==1?7:0));
            set(Finish::Broken,194+42*n+109*fine+74*large+pits*2.);
            clouds[i]=static_cast<unsigned char>(byte(102+smooth(x,y,64)*190+smooth(x,y,32)*77+fine*26+5*n));
        }
    }
};

inline std::pair<double,double> uvScale(const Face& f) {
    double u=std::max(1.,length(f.u)*2./4),v=std::max(1.,length(f.v)*2./4);
    if(f.finish==Finish::Hazard) {u=std::max(.8,length(f.u)*2.); v=std::max(.8,length(f.v)*2.);}
    if(f.finish==Finish::Ribbed) {u=length(f.u);v=length(f.v);}
    return {u,v};
}
} // namespace voxics::game::materials
