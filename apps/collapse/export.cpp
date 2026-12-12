#include "glb.hpp"
#include "player.hpp"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <string_view>

using namespace voxics;
using namespace voxics::game;

int main(int argc,char** argv) try {
    if(argc!=3 && (argc!=5 || std::string_view(argv[3])!="--poses"))
        throw std::invalid_argument("usage: yard_export OUTPUT.glb intact|pier|bay|trim|corner|harbor [--poses FILE.csv]");
    std::string_view name=argv[2];
    Target preset;
    if(name=="pier") preset=Target::Pier;
    else if(name=="corner") preset=Target::Corner;
    else if(name=="bay") preset=Target::Bay;
    else if(name=="trim") preset=Target::Trim;
    else if(name=="intact" || name=="harbor") preset=Target::None;
    else throw std::invalid_argument("unknown edit");
    Building kit;
    Scenery scene(kit);
    Player player(kit);
    Snapshot frame;
    frame.capture(player.simulation(),{});
    std::ofstream poses;
    if(argc==5) {
        poses.open(argv[4]);
        poses.exceptions(std::ios::badbit|std::ios::failbit);
        poses<<"tick,id,phase,grid_x,grid_y,grid_z,qx,qy,qz,qw,infill,sleeping\n"<<std::setprecision(17);
    }
    auto sample=[&]{
        if(!poses.is_open()) return;
        for(auto& p:frame.poses) if(p.visible()) {
            auto [v,q]=p.grid;
            poses<<frame.tick<<','<<p.id<<','<<int(p.phase)<<','<<v.x<<','<<v.y<<','<<v.z<<','
                 <<q.x<<','<<q.y<<','<<q.z<<','<<q.w<<','<<!frame.effects.broken(p.id)<<','<<p.sleeping<<'\n';
        }
    };
    sample();
    Recording clip(frame);
    if(preset!=Target::None) {
        for(int t=0;t<600;++t) {
            player.advance(1,t==60?target(kit,preset):-1,frame);
            sample();
            clip.add(frame);
        }
    }
    auto data=name=="harbor"?glbHarbor(scene):glb(kit,scene,clip);
    std::ofstream file(argv[1],std::ios::binary);
    file.exceptions(std::ios::badbit|std::ios::failbit);
    file.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));
    file.close();
    std::cout<<argv[1]<<"  "<<data.size()<<" bytes  "<<clip.duration()<<" ticks  "
             <<frame.loose<<" loose  "<<frame.sleeping<<" sleeping\n";
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
