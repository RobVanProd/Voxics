#include "hud.hpp"
#include "pipeline.hpp"
#include "render.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
using namespace voxics::game;
namespace {
void require(bool value,const char* why) {
    if(!value) throw std::runtime_error(why);
}

void checkSkin(const Player& player,const Scenery& scene,const Snapshot& s) {
    const auto& world=player.simulation();
    const auto& kit=world.building();
    require(s.poses.size()==kit.pieces.size(),"missing transform");
    for(int i=0;i<int(kit.pieces.size());++i) {
        const auto& part=kit.pieces[i];
        const auto& body=world.bodies()[i];
        const auto& pose=s.poses[i];
        require(pose.id==i && pose.parent==part.parent,"unstable mesh identifier");
        require(pose.visible()==body.visible() && pose.sleeping==body.sleeping,"stale mesh");
        if(!pose.visible()) continue;
        if(part.parent>=0) require(s.poses[part.parent].phase==Phase::Spent,"parent and child visible");
        require(!scene.skins[i].empty(),"missing mesh");
        require(length(pose.grid.apply(part.mass.center)-body.position)<1e-10,"COM drift");
        for(auto& f:scene.skins[i]) {
            auto rest=f.center+f.u+f.v;
            auto v=pose.from_rest.apply(rest);
            require(finite(v) && length(v-pose.grid.apply(rest-metric(part.origin)))<1e-10,
                    "mesh detached from voxel frame");
        }
    }
}

void checkDraw(const Scenery& scene,const Snapshot& s,Renderer& serial,Renderer& parallel,
               const Camera& camera,const Hud& hud) {
    serial.draw(s,camera,hud);
    parallel.draw(s,camera,hud);
    require(std::equal(serial.pixels().begin(),serial.pixels().end(),parallel.pixels().begin()),
            "worker-dependent image");
    require(s.poses.size()==scene.skins.size(),"invalid instance count");
}

void testYard() {
    const Building kit;
    Scenery scene(kit);
    Player player(kit);
    Pipeline pipe(player);
    Camera camera;
    Hud hud;
    constexpr int w=853,h=481;
    Renderer serial(scene,w,h),parallel(scene,w,h,4);
    const View view(camera,w,h);
    require(player.pick(scene,view,0,0)<0,"picked sky");
    int pier=target(kit,Target::Pier);
    const auto& front=scene.skins[kit.cells[kit.pieces[pier].node].front];
    auto plate=std::find_if(front.begin(),front.end(),[](auto& f){return f.finish==Finish::Hazard;});
    require(plate!=front.end() && plate->joint==pier,"unbound plate");
    Vec3 xy=view.project(plate->center);
    require(player.pick(scene,view,xy.x,xy.y)==pier,"incorrect mouse target");
    {
        auto adjust=camera;
        adjust.track(.8);
        View lower(adjust,w,h);
        auto mark=lower.project(plate->center);
        require(mark.y+60<xy.y && player.pick(scene,lower,mark.x,mark.y)==pier,
                "moving lens and picker disagree");
        checkDraw(scene,pipe.front(),serial,parallel,adjust,hud);
    }
    std::string keys;
    for(int x=0;x<w;++x) {
        int key=toolAt(x,h-20,w,h);
        if(key && (keys.empty() || keys.back()!=key)) keys+=char(key);
    }
    require(keys=="1234RXPT" && !toolAt(0,0,w,h),"toolbar controls");

    checkDraw(scene,pipe.front(),serial,parallel,camera,hud);
    auto baseline=std::vector<Color>(serial.pixels().begin(),serial.pixels().end());
    auto start=player.simulation().hash();
    hud.selected=pier;
    serial.draw(pipe.front(),camera,hud);
    require(!std::equal(baseline.begin(),baseline.end(),serial.pixels().begin()),"hidden plate highlight");
    hud.selected=-1;

    // A real tape with two edits. Rendering runs concurrently with advance.
    std::array<std::uint64_t,205> hashes{};
    std::vector<Color> expected;
    for(int i=0;i<int(hashes.size());++i) {
        int cut=i==0?target(kit,Target::Trim):i==15?pier:-1;
        pipe.begin(1,cut);
        if(i%37==0) checkDraw(scene,pipe.front(),serial,parallel,camera,hud);
        auto info=pipe.finish();
        if(i==0) require(!info.metrics.loose,"trim released pieces");
        hashes[i]=player.simulation().hash();
        checkSkin(player,scene,pipe.front());
    }
    require(player.actions().size()==2 && player.actions()[1]==Input{15,pier},"action trace");
    require(pipe.front().loose>100 && pipe.front().fallen>.4,"no collapse");
    require(std::count(pipe.front().effects.shattered.begin(),pipe.front().effects.shattered.end(),1)>0,
            "no impact on glazing");
    checkDraw(scene,pipe.front(),serial,parallel,camera,hud);
    expected.assign(serial.pixels().begin(),serial.pixels().end());
    {
        Camera settled=camera;
        settled.track(1);
        checkDraw(scene,pipe.front(),serial,parallel,settled,hud);
        require(!std::equal(expected.begin(),expected.end(),serial.pixels().begin()),"lens didn't move");
    }
    pipe.reset(true);
    require(player.playingBack() && start==player.simulation().hash(),"replay start");
    for(auto hash:hashes) {
        pipe.begin(1,-1);
        pipe.finish();
        require(hash==player.simulation().hash(),"tape physics mismatch");
    }
    serial.draw(pipe.front(),camera,hud);
    require(std::equal(expected.begin(),expected.end(),serial.pixels().begin()),"replay image mismatch");
    pipe.reset(true);
    pipe.begin(5,-1);
    pipe.finish();
    int bay=target(kit,Target::Bay);
    pipe.begin(1,bay);
    pipe.finish();
    require(!player.playingBack() && player.actions().size()==2 && player.actions()[1]==Input{5,bay},
            "branch did not replace pending input");
    pipe.reset();
    require(start==player.simulation().hash() && player.actions().empty(),"reset state");
    serial.draw(pipe.front(),camera,hud);
    require(std::equal(baseline.begin(),baseline.end(),serial.pixels().begin()),"reset image");
    for(double yaw:{-2.8,-1.7,.01,.7,1.98}) {
        camera.yaw=yaw;
        camera.distance=15.;
        camera.pitch=yaw>0?1.335:.035;
        checkDraw(scene,pipe.front(),serial,parallel,camera,hud);
    }
    // Edit-survey case 290 has no moving bodies for over three seconds,
    // but a joint is still accumulating damage. Do not stop the game.
    for(auto edit:std::array<Input,10>{{{0,127},{19,78},{42,171},{74,249},{87,101},
                                        {108,251},{137,131},{176,132},{202,102},{236,187}}}) {
        int count=int(edit.tick-player.simulation().tick());
        if(count) { pipe.begin(count,-1);pipe.finish(); }
        pipe.begin(1,edit.id);pipe.finish();
    }
    pipe.begin(63,-1);pipe.finish();
    require(pipe.front().loose==pipe.front().sleeping && pipe.front().overloaded &&
            !pipe.front().settled(),"false win before delayed release");
    pipe.begin(210,-1);pipe.finish();
    require(pipe.front().loose>70 && pipe.front().loose>pipe.front().sleeping,"damage clock stopped");
}
} // namespace

int main() try {
    testYard();
    std::cout<<"PASS: picking, mesh attachment, threaded draw, tape replay, branching, reset\n";
} catch(const std::exception& e) {
    std::cerr<<"FAIL: "<<e.what()<<'\n';
    return 1;
}
