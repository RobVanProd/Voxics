// Renders frames of a (shifted) demonstration take with the CPU renderer.
// Usage: snapshot VARIANT OUT_PREFIX TICK[:focus_x,focus_y,focus_z,yaw,distance] ...
// Built with -DGLASS_FLAG, a negative VARIANT -k enables brittle glass for variant k.
// Writes OUT_PREFIX-TICK.ppm for each requested tick.
#include "game.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace voxics;
using namespace voxics::millgame;

int main(int argc,char** argv) {
    if(argc<4) return 2;
    int k=std::atoi(argv[1]);
    bool glass=argv[1][0]=='-';
    if(glass) k=-k;
    std::string prefix=argv[2];
    struct Shot {int tick;Camera camera;};
    std::vector<Shot> shots;
    for(int i=3;i<argc;++i) {
        Shot s{};
        double fx,fy,fz,yaw,dist;
        if(std::sscanf(argv[i],"%d:%lf,%lf,%lf,%lf,%lf",&s.tick,&fx,&fy,&fz,&yaw,&dist)==6) {
            s.camera.focus={fx,fy,fz};
            s.camera.yaw=yaw;
            s.camera.distance=dist;
        } else s.tick=std::atoi(argv[i]);
        shots.push_back(s);
    }
    Site site;
#ifdef GLASS_FLAG
    Player player(site,1,true,glass);
#else
    (void)glass;
    Player player(site,1);
#endif
    Tape tape=demonstration();
    for(auto& a:tape) {a.tick+=std::uint64_t(k);a.edit.point.x+=.01*k;}
    player.reset(tape);
    Frame f;
    const int w=960,h=540;
    Renderer renderer(w,h,2);
    std::vector<Color> pixels(std::size_t(w)*h);
    int last=0;
    for(auto& s:shots) last=std::max(last,s.tick);
    for(int t=1;t<=last;++t) {
        player.advance(1,{},f);
        for(auto& s:shots) if(s.tick==t) {
            renderer.draw(f,s.camera,pixels);
            std::string path=prefix+"-"+std::to_string(t)+".ppm";
            FILE* out=std::fopen(path.c_str(),"wb");
            std::fprintf(out,"P6\n%d %d\n255\n",w,h);
            for(Color c:pixels) {
                unsigned char rgb[3]={static_cast<unsigned char>(c>>16),static_cast<unsigned char>(c>>8),static_cast<unsigned char>(c)};
                std::fwrite(rgb,1,3,out);
            }
            std::fclose(out);
        }
    }
}
