#pragma once
#include "letters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace voxics::millgame::type {
// Coverage masks, scaled only when a new caption size is requested.
// Keeping the small raster subset in the executable avoids a platform
// font dependency or a different fallback face on each machine.
struct Glyph {
    std::vector<unsigned char> alpha;
    int x{},y{},w{},h{};
    double advance{};
    void make(const Mask& mask,double scale) {
        x=int(std::floor(mask.x*scale));
        y=int(std::floor(mask.y*scale));
        w=int(std::ceil((mask.x+mask.width)*scale))-x;
        h=int(std::ceil((mask.y+mask.height)*scale))-y;
        advance=scale*mask.advance64/64.;
        std::vector<unsigned char> source;
        source.reserve(mask.width*mask.height);
        for(char c:std::string_view(mask.runs)) {
            if(c>='g') source.insert(source.end(),c-'g'+2,0);
            else if(c>='a') source.push_back((c-'a'+10)*17);
            else if(c>='G') source.insert(source.end(),c-'G'+2,255);
            else source.push_back((c-'0')*17);
        }
        if(int(source.size())!=mask.width*mask.height) throw std::logic_error("invalid glyph");
        alpha.resize(w*h);
        for(int j=0;j<h;++j) for(int i=0;i<w;++i) {
            double u=(i+x)/scale-mask.x,v=(j+y)/scale-mask.y;
            double right=u+1/scale,bottom=v+1/scale;
            double a=0;
            for(int t=std::max(0,int(v));t<bottom&&t<mask.height;++t) {
                double dy=std::min(bottom,t+1.)-std::max(v,double(t));
                for(int s=std::max(0,int(u));s<right&&s<mask.width;++s) {
                    double dx=std::min(right,s+1.)-std::max(u,double(s));
                    a+=source[t*mask.width+s]*dx*dy;
                }
            }
            alpha[j*w+i]=static_cast<unsigned char>(std::min(255.,a*scale*scale+.5));
        }
    }
};

struct Face {
    std::array<Glyph,std::size(letters)> glyphs;
    explicit Face(int height) {
        for(size_t i=0;i<glyphs.size();++i) glyphs[i].make(letters[i],double(height)/cap);
    }
    const Glyph& operator[](char c) const {return glyphs[(c>=32&&c<127?c:'?')-32];}
    int width(std::string_view text,double tracking=0) const {
        double w=0;
        for(auto c:text) w+=(*this)[c].advance+tracking;
        return int(std::round(w-tracking));
    }
};
inline const Face& face(int height) {
    static thread_local std::array<std::unique_ptr<Face>,55> sizes;
    height=std::clamp(height,6,int(sizes.size()-1));
    auto& f=sizes[height];
    if(!f) f=std::make_unique<Face>(height);
    return *f;
}
} // namespace voxics::millgame::type
