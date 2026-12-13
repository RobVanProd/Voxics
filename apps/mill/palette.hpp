#pragma once

#include "render.hpp"

#include <algorithm>
#include <array>

namespace voxics::millgame {
constexpr int byte(int v) {return std::clamp(v,0,255);}
constexpr Color rgb(int r,int g,int b) {return unsigned((byte(r)<<16)|(byte(g)<<8)|byte(b));}
constexpr Color tint(Color c,double r,double g,double b) {
    return rgb(int(((c>>16)&255)*r),int(((c>>8)&255)*g),int((c&255)*b));
}
constexpr Color dim(Color c,unsigned scale) {
    return ((((c&0xff00ff)*scale)>>8)&0xff00ff) | ((((c&0xff00)*scale)>>8)&0xff00);
}
constexpr Color mix(Color a,Color b,double t) {
    t=std::clamp(t,0.,1.);
    return rgb(int(((a>>16)&255)*(1-t)+((b>>16)&255)*t),
               int(((a>>8)&255)*(1-t)+((b>>8)&255)*t),int((a&255)*(1-t)+(b&255)*t));
}
namespace palette {
using M=Material;
constexpr int broken=int(M::Count),paving=broken+1;
struct Atlas {
    // One wrap is 3.2 metres, with U horizontal on vertical walls.
    // Store lighting detail independently of base color so the entire
    // mesh and its fresh fracture caps can be retinted at draw time.
    std::array<std::array<unsigned char,256*256>,paving+1> tile{};
    Atlas() {
        auto noise=[](int x,int y,int period,unsigned seed) {
            int n=256/period;
            auto v=[&](int i,int j){return variation(seed+(i%n)*1279u+(j%n)*3853u);};
            int i=x/period,j=y/period;
            double u=double(x%period)/period,t=double(y%period)/period;
            return (1-t)*((1-u)*v(i,j)+u*v(i+1,j))+t*((1-u)*v(i,j+1)+u*v(i+1,j+1))-.5;
        };
        for(int y=0;y<256;++y) for(int x=0;x<256;++x) {
            const int i=y*256+x;
            double grain=variation(i)-.5,chip=noise(x,y,4,3891),cloud=noise(x,y,32,68);
            double stone=229+17*grain+22*chip+28*cloud;
            for(int k=0;k<=paving;++k) tile[k][i]=byte(int(stone));
            int row=y/16,offset=(x+16*(row%2))%256;
            int u=offset%32,v=y%16;
            double brick=stone+23*(variation(row*19+offset/32+2180)-.5);
            if(u==0 || v==0) brick=196+30*cloud+42*grain;
            else if(v==1 || u==1) brick-=14;
            else if(v==15 || u==31) brick+=18;
            tile[int(M::Brick)][i]=byte(int(brick));
            tile[int(M::Lime)][i]=byte(int(stone-(x%64<1 || y%32<1?22:0)));
            tile[int(M::Base)][i]=byte(int(stone-9-(x%64<2 || y%32<1?41:0)));
            tile[int(M::Roof)][i]=byte(int(216+9*grain+18*cloud+(x%16<2?27:0)-
                                      (x%16==2?42:0)-(y%16<2?30:0)));
            double fiber=noise(x,(y*9)%256,16,393)*18+14*grain;
            tile[int(M::Oak)][i]=byte(int(220+fiber-(y%16==0?46:0)+26*cloud));
            tile[int(M::Beam)][i]=byte(int(224+fiber+8*cloud));
            tile[int(M::Glass)][i]=byte(int(118+36*cloud+5*grain+(y-50)*.66-
                              (y>=188?(y-188)*2:0)+((x/8)%7==0?6:0)));
            tile[int(M::Trim)][i]=byte(int(222+17*cloud+8*grain-(x%8<1?18:0)));
            tile[int(M::Lining)][i]=byte(int(stone-(y<84?48:0)-(y/3==28?66:0)));
            tile[broken][i]=byte(int(205+96*grain+90*chip+54*cloud));
            double pavingLight=230+10*grain+14*chip+15*cloud;
            if(!x || !y) pavingLight-=27+15*chip;
            else if(x==1 || y==1) pavingLight+=12;
            tile[paving][i]=byte(int(pavingLight));
        }
    }
};
inline const Atlas& atlas() {static const Atlas a;return a;}
inline Color base(M material,bool scar) {
    Color c=properties(material).albedo;
    if(scar) {
        if(material==M::Brick || material==M::Base || material==M::Sill) c=mix(c,0x977258,.46);
        if(material==M::Lining || material==M::Lime) c=mix(c,0xb09779,.60);
        if(material==M::Roof || material==M::Beam || material==M::Oak) c=0xcd9a69;
    }
    return c;
}
} // namespace palette
} // namespace voxics::millgame
