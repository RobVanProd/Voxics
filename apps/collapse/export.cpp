#include "art.hpp"
#include "glb.hpp"
#include "player.hpp"

#include <charconv>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string_view>

using namespace voxics;
using namespace voxics::game;

int main(int argc,char** argv) try {
    if(argc<3 || argc%2==0)
        throw std::invalid_argument("usage: yard_export OUTPUT.glb intact|pier|bay|trim|corner|harbor|FILE.yard "
                                    "[--poses FILE.csv] [--skin FILE.obj] [--frames COUNT]");
    int frames=600;
    const char* table=nullptr;
    const char* skin=nullptr;
    for(int i=3;i<argc;i+=2) {
        std::string_view key=argv[i];
        if(key=="--poses") table=argv[i+1];
        else if(key=="--skin") skin=argv[i+1];
        else if(key=="--frames") {
            std::string_view word=argv[i+1];
            auto end=word.data()+word.size();
            auto [p,ec]=std::from_chars(word.data(),end,frames);
            if(ec!=std::errc{} || p!=end || frames<1 || frames>int(Recording::limit))
                throw std::invalid_argument("Choose 1 to 3600 frames");
        } else throw std::invalid_argument("Unknown export option");
    }
    std::string_view name=argv[2];
    Target preset=Target::None;
    bool plan=name.ends_with(".yard");
    if(name=="pier") preset=Target::Pier;
    else if(name=="corner") preset=Target::Corner;
    else if(name=="bay") preset=Target::Bay;
    else if(name=="trim") preset=Target::Trim;
    else if(!plan && name!="intact" && name!="harbor") throw std::invalid_argument("unknown edit");
    if(preset!=Target::None && frames<=60) throw std::invalid_argument("A preset needs more than 60 frames");
    if(skin && name=="harbor") throw std::invalid_argument("The harbor does not include the building");
    Building kit;
    Scenery scene(kit);
    if(skin) loadArtFile(scene,kit,skin);
    Player player(kit);
    if(plan) {
        player.loadPlan(readPlan(argv[2]));
        if(player.actions().back().tick>=std::uint64_t(frames))
            throw std::invalid_argument("Plan extends beyond clip. Increase --frames");
    }
    Snapshot frame;
    frame.capture(player.simulation(),{});
    std::ofstream poses;
    if(table) {
        poses.open(table);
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
    if(preset!=Target::None || plan) {
        for(int t=0;t<frames;++t) {
            player.advance(1,!plan && t==60?target(kit,preset):-1,frame);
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
    if(plan) std::cout<<"Missed cuts "<<player.missed()<<'\n';
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
