// This one probe must also compile against the unmodified e93ee92 tree.
// Keep exhaustive instrumentation out of frame timings.
#include "state.hpp"
#include "game.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

using namespace voxics;
using namespace voxics::millgame;

namespace {
std::uint64_t geometry(const Frame& frame) {
    std::uint64_t h=14695981039346656037ull;
    auto mix=[&](auto i){mixHash(h,std::uint64_t(i));};
    mix(frame.parts.size());
    for(auto& p:frame.parts) {
        auto& s=*p.skin;
        mix(p.id);mix(p.sleeping);hashVec(h,p.pose.position);hashQuat(h,p.pose.rotation);
        hashVec(h,s.bounds.min);hashVec(h,s.bounds.max);mix(s.count);
        hashReal(h,s.mass);hashReal(h,s.radius);hashVec(h,s.center);
        for(double x:s.inertia.a) hashReal(h,x);
        for(double x:s.inverse.a) hashReal(h,x);
        mix(s.solids.size());
        for(auto& b:s.solids) {hashVec(h,b.center);hashVec(h,b.half);}
        mix(s.panels.size());
        for(auto& a:s.panels) {
            mix(a.origin.x);mix(a.origin.y);mix(a.origin.z);
            mix(a.width);mix(a.height);mix(a.normal);mix(a.material);mix(a.scar);
        }
    }
    mix(frame.chips.size());
    for(auto& g:frame.chips) {
        mix(g.material);mix(g.seed);hashVec(h,g.position);hashVec(h,g.half);hashQuat(h,g.rotation);
    }
    return h;
}
} // namespace

int main(int argc,char** argv) try {
    if(argc<3 || argc>4) throw std::invalid_argument("mill_reference workers ticks [plan.mill]");
    int workers=std::stoi(argv[1]),ticks=std::stoi(argv[2]);
    if(workers<1 || workers>32 || ticks<1 || ticks>216000) throw std::invalid_argument("out of range");
    auto take=demonstration();
    if(argc==4) {
        std::ifstream in(argv[3]);
        if(!in) throw std::invalid_argument("missing plan");
        take=parseTape(std::string(std::istreambuf_iterator<char>(in),{}));
    }
    Site site;
    lab::mill::World world(site,{unsigned(workers)});
    Frame frame;
    Renderer renderer(1280,720,3);
    std::vector<Color> pixels(1280*720);
    std::size_t next=0;
    for(int i=0;i<ticks;++i) {
        Edit edit=next<take.size() && take[next].tick==world.tick()?take[next++].edit:Edit{};
        auto m=world.step(edit);
        world.capture(frame);
        std::uint64_t image=0;
        bool change=m.removed||m.shed||m.released||m.fractures||m.crushed;
        if(i%45==0 || change || i==ticks-1) {
            renderer.draw(frame,{},pixels);
            for(auto v:pixels) mixHash(image,v);
        }
        std::cout<<frame.tick<<' '<<world.hash()<<' '<<geometry(frame)<<' '<<image
                 <<' '<<m.removed<<' '<<m.shed<<' '<<m.crushed<<' '<<m.released
                 <<' '<<m.fractures<<' '<<m.bonds_failed<<' '<<m.awake<<'\n';
    }
    if(!std::cout) throw std::runtime_error("trace write failed");
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
