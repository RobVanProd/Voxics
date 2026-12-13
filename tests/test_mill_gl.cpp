#include "gl.hpp"

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace voxics;
using namespace voxics::millgame;
constexpr int width=480,height=270;
using Image=std::vector<Color>;
void check(bool valid,const char* what) {
    if(!valid) throw std::runtime_error(what);
}
int changed(const Image& a,const Image& b,int left,int right) {
    int n=0;
    for(int y=0;y<height;++y) for(int x=left;x<right;++x)
        n+=a[y*width+x]!=b[y*width+x];
    return n;
}
void controls(SDL_Window* window) {
    GlScene gl(window,width,height,true);
    Controls ui;
    ui.visible=false;
    ui.camera={{0,5,0},0,0,18,.64};
    Frame frame;
    Image scratch(width*height);
    auto render=[&] {
        int waits=0;
        auto times=gl.draw(frame,ui,scratch,[&]{++waits;},true);
        std::size_t expected=frame.chips.size();
        for(auto& p:frame.parts) expected+=p.skin->panels.size();
        check(waits==1 && times.faces==int(expected) && times.casters==int(expected),"incomplete GL draw");
        Image out(scratch.size());
        gl.read(out);
        return out;
    };
    auto wall=std::make_shared<Skin>();
    wall->panels.push_back({{-10,0,0},20,24,4,Material::Brick,false});
    auto trim=std::make_shared<Skin>(*wall);
    trim->panels[0].material=Material::Trim;
    auto empty=render();
    frame.parts={{1,wall,{{-3,4,0},{}},false},{2,wall,{{3,4,0},{}},false}};
    auto pair=render();
    check(changed(empty,pair,0,width/2)>1000 && changed(empty,pair,width/2,width)>1000,
          "lost a second instance of a shared panel");
    frame.parts[1].pose.rotation=axisAngle({0,1,0},2.);
    auto turned=render();
    check(changed(pair,turned,0,width/2)==0 && changed(pair,turned,width/2,width)>1000,
          "different instances shared a pose");
    frame.parts.resize(1);
    auto single=render();
    check(changed(empty,single,width/2,width)==0,"retired instance still drawn");

    frame.parts.push_back({2,trim,frame.parts.front().pose,false});
    check(single==render(),"coplanar tie order changed");
    std::swap(frame.parts[0],frame.parts[1]);
    auto swapped=render();
    check(changed(swapped,single,0,width/2)>1000,"a count-preserving reorder was ignored");
    frame.parts.resize(1);
    check(swapped==render(),"a hidden panel changed the visible surface");

    frame.parts[0].skin=wall;
    bool stopped=false;
    try {
        gl.draw(frame,ui,scratch,[]{throw std::runtime_error("cancel");},true);
    } catch(const std::runtime_error& e) {
        stopped=std::string_view(e.what())=="cancel";
    }
    check(stopped,"skipped the publication barrier");
    gl.read(scratch);
    check(swapped==scratch,"began painting an uncommitted frame");
    check(single==render(),"wrong panel after retry");

    // Violate immutability on purpose. A stored count, pointer or hash
    // of the submitted revision alone cannot detect a stale VBO here.
    wall->panels.front().scar=true;
    bool rejected=false;
    try {render();}
    catch(const std::logic_error& e) {
        rejected=std::string_view(e.what()).starts_with("GL panel differs");
    }
    check(rejected,"accepted stale same-size surface storage");
    wall->panels.front().scar=false;
    frame.parts.clear();
    check(empty==render(),"retired surface not cleared");
    // Keep the chip *and its cast shadow* on the same side of the
    // image. A shadow from the new pose must not enter the old half.
    frame.chips.push_back({{5,4,0},{},{.4,.5,.45},Material::Oak,87});
    auto loose=render();
    check(changed(empty,loose,width/2,width)>100,"chip did not reach the framebuffer");
    frame.chips[0].position.x=-5;
    auto moved=render();
    check(changed(empty,moved,0,width/2)>100 && changed(empty,moved,width/2,width)==0,
          "chip still at old pose");
    frame.chips.clear();
    check(empty==render(),"retired chip still drawn");
}
} // namespace

int main() try {
    SDL_SetMainReady();
    check(SDL_Init(SDL_INIT_VIDEO)==0,"SDL video unavailable");
    GlScene::configure();
    auto window=SDL_CreateWindow("GL controls",SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,
                                 width,height,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(!window) throw std::runtime_error(SDL_GetError());
    controls(window);
    SDL_DestroyWindow(window);
    SDL_Quit();
    std::cout<<"PASS GL panel order, orientation, stale storage, rollback, chip movement and removal\n";
} catch(const std::exception& e) {
    SDL_Quit();
    std::cerr<<e.what()<<'\n';
    return 1;
}
