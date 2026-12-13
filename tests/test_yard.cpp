#include "art.hpp"
#include "hud.hpp"
#include "pipeline.hpp"
#include "render.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <sstream>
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
            "worker or pixel kernel changed the image");
    // The direct window path may use a separate allocation, and an orbit
    // followed by a stationary view takes different background paths.
    std::vector<Color> target(serial.pixels().size()+2,0x1234abcd);
    parallel.drawTo(std::span<Color>(target).subspan(1,target.size()-2),s,camera,hud);
    require(target.front()==0x1234abcd && target.back()==0x1234abcd,"direct frame overrun");
    require(std::equal(serial.pixels().begin(),serial.pixels().end(),target.begin()+1),
            "direct draw or cached background changed the image");
    require(s.poses.size()==scene.skins.size(),"invalid instance count");
}

void testArt(const Building& kit) {
    Scenery scene(kit);
    Player player(kit);
    int pier=target(kit,Target::Pier),front=kit.cells[kit.pieces[pier].node].front;
    size_t original=scene.skins[pier].size();
    const auto hash=player.simulation().hash();
    Camera camera;
    camera.yaw=0;
    View view(camera,960,540);
    auto pick=[&](Vec3 p) {
        auto xy=view.project(p);
        return player.pick(scene,view,xy.x,xy.y);
    };
    Vec3 inside{-1.5,6.5,7},outside{1.5,9.5,7};
    require(pick(inside)!=pier && pick(outside)!=pier,"triangle test setup");
    std::string marker="o Y04_"+std::to_string(pier)+"_Detail\n"
        "v -2 6 7 1 0 0\nv 2 6 7 1 0 0\nv -2 10 7 1 0 0\n"
        "vt 0 0\nvt 1 0\nvt 0 1\nusemtl Paint\nf -3/1 -2/2 -1/-1\n";
    auto result=loadArt(scene,kit,marker);
    require(result.parts==1 && result.triangles==1 && scene.skins[pier].size()==original+1,
            "add-on mesh");
    require(pick(inside)==pier && pick(outside)!=pier,"triangle pick leaked onto missing corner");
    require(scene.skins[pier].back().color==0xff0000,"OBJ vertex color");
    require(scene.skins[pier].back().textured && scene.skins[pier].back().uv[2].v==0.f,
            "OBJ to glTF UV direction");
    Snapshot snapshot;
    snapshot.capture(player.simulation(),{});
    Renderer a(scene,960,540,1,PixelPath::Portable),b(scene,960,540,3);
    Hud hud;
    hud.visible=false;
    checkDraw(scene,snapshot,a,b,camera,hud);
    auto xy=view.project(inside);
    require((a.pixels()[960*int(xy.y)+int(xy.x)]&0xffff)==0,"missing red triangle");
    for(auto suffix:{"f 0 2 3\n","f 1 2 7\n","o Y04_-1\n","v 1 1 1e600\n",
                     "v -nan 1 1\n","f 1 2 3 4 5\n","f 1 2/\n","f 1/1 2/2 3/4\n",
                     "f 1/1 2 3/3\n","vt 900 0\n"}) {
        bool rejected=false;
        try { loadArt(scene,kit,marker+suffix); }
        catch(const std::runtime_error&) { rejected=true; }
        require(rejected && scene.skins[pier].size()==original+1 && pick(inside)==pier,
                "bad file changed existing art");
    }
    result=loadArt(scene,kit,"o Y04_"+std::to_string(front)+"_Facade\n"
        "v -1 6 6\nv 1 6 6\nv 1 7 6\nv -1 7 6\n"
        "usemtl Joint\nf 1 2 3 4\n");
    require(result.triangles==2 && scene.skins[pier].size()==original && pick({0,6.5,6})==pier,
            "quad, restore or joint binding");
    require(std::any_of(scene.skins[front].begin(),scene.skins[front].end(),
                        [](auto& f){return f.fragile;}),"facade replacement removed infill");
    require(player.simulation().hash()==hash,"art mutated physics");
}


// Paint one continuous UV chart across each breakable member. The actual
// child voxel runs provide an independent area and containment check.
void testSplitArt(const Building& kit) {
    Scenery scene(kit);
    std::ostringstream obj;
    obj<<"vt 0 1\nvt 1 1\nvt 1 0\nvt 0 0\n";
    int charts=0;
    for(size_t id=0;id<kit.pieces.size();++id) {
        const auto& part=kit.pieces[id];
        if(!part.splittable()) continue;
        const int axis=part.kind==Kind::Pier?1:2;
        auto& box=part.solids[0];
        obj<<"o Y04_"<<id<<'\n';
        for(int i=0;i<4;++i) {
            Vec3 v=part.rest+box.center;
            v.x+=i==1 || i==2?box.half.x:-box.half.x;
            v[axis]+=i>=2?box.half[axis]:-box.half[axis];
            obj<<"v "<<v.x<<' '<<v.y<<' '<<v.z<<" 1 0 0\n";
        }
        obj<<"f -4/1 -3/2 -2/3 -1/4\n";
        ++charts;
    }
    auto result=loadArt(scene,kit,obj.str());
    require(int(result.parts)==charts && int(result.triangles)==2*charts,"authored face count");
    int children=0;
    for(size_t id=0;id<kit.pieces.size();++id) {
        const auto& child=kit.pieces[id];
        if(child.parent<0) continue;
        ++children;
        const auto& part=kit.pieces[child.parent];
        const auto& box=part.solids[0];
        const int axis=part.kind==Kind::Pier?1:2;
        double expected=0,area=0,cap=0;
        for(const auto& run:child.solids) expected+=4*run.half.x*run.half[axis];
        for(const auto& f:scene.skins[id]) {
            if(f.finish==Finish::Broken) {
                cap+=4*length(cross(f.u,f.v));
                continue;
            }
            require(f.triangle && f.textured && f.color==0xff0000,"lost fragment paint");
            area+=2*length(cross(f.u,f.v));
            int k=0;
            for(auto p:{f.center-f.u-f.v,f.center+f.u-f.v,f.center-f.u+f.v}) {
                auto uv=f.uv[k++];
                Vec3 rel=p-part.rest-box.center;
                require(std::abs(.5+.5*rel.x/box.half.x-uv.u)<1e-6 &&
                        std::abs(.5+.5*rel[axis]/box.half[axis]-uv.v)<1e-6,"fracture UV mismatch");
                bool inside=false;
                for(const auto& run:child.solids) {
                    Vec3 d=abs(p-child.rest-run.center)-run.half;
                    if(std::max({d.x,d.y,d.z})<1e-8) inside=true;
                }
                require(inside,"paint crossed a fracture seam");
            }
        }
        require(std::abs(area-expected)<1e-9,"fracture area lost or duplicated");
        require(std::abs(cap-(axis==1?.42:1.35))<1e-9,"exposed core area");
    }
    require(children==2*charts && charts==64,"incomplete split coverage");
    int parent=kit.cells[0].slab,custom=kit.pieces[parent].children[0];
    obj<<"o Y04_"<<custom<<"\nv 0 0 0 0 1 0\nv 0 1 0 0 1 0\nv 0 0 1 0 1 0\nf -3 -2 -1\n";
    loadArt(scene,kit,obj.str());
    require(scene.skins[custom].size()==1 && scene.skins[custom][0].color==0x00ff00,
            "explicit fragment replaced by automatic clipping");
    require(scene.skins[kit.pieces[parent].children[1]].front().color==0xff0000,
            "explicit fragment affected its sibling");
}

void testYard() {
    const Building kit;
    testArt(kit);
    testSplitArt(kit);
    Scenery scene(kit);
    Player player(kit);
    Pipeline pipe(player);
    Camera camera;
    Hud hud;
    constexpr int w=853,h=481;
    Renderer serial(scene,w,h,1,PixelPath::Portable),parallel(scene,w,h,4);
    require(!serial.acceleratedPixels(),"requested portable pixels");
    try {
        std::array<Color,1> too_small{};
        parallel.drawTo(too_small,pipe.front(),camera,hud);
        throw std::runtime_error("incorrect frame size accepted");
    } catch(const std::invalid_argument&) {}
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
    // A plan is strictly an ordered list of cuts. A bad import must keep
    // both the current pile and the previous replay intact.
    auto text=player.plan();
    int trim=target(kit,Target::Trim);
    const std::string header="VOXICS-Y04 1\n";
    auto rows="0 "+std::to_string(trim)+"\n15 "+std::to_string(pier)+"\n";
    require(text.ends_with(rows),"plan text");
    for(auto bad:std::vector<std::string>{
            "",header,rows,"VOXICS-Y04 2\n"+rows,"VOXICS-Y04 1 0\n"+rows,
            header+"-2 0",header+"0 -1",header+"0 252",header+"0 0\n0 1",
            header+"3 0\n2 0",text+"200",text+"201 3 5",text+"200 7x",
            text+"18446744073709551616 4",text+"210 4294967296",text+std::string(planBytes,' ')}) {
        bool rejected=false;
        try {pipe.loadPlan(bad);} catch(const std::runtime_error&) {rejected=true;}
        require(rejected && player.simulation().hash()==hashes.back() && player.plan()==text,
                "invalid plan changed current attempt");
    }
    pipe.reset();
    pipe.loadPlan("\xef\xbb\xbf # exported\r\nVOXICS-Y04\t1\r\n"+rows+"# trailer");
    require(player.plan()==text && player.pending()==2 && player.simulation().hash()==start,"plan import");
    for(auto hash:hashes) {
        pipe.begin(1,-1);pipe.finish();
        require(hash==player.simulation().hash(),"plan import physics");
    }
    require(!player.missed() && !player.pending(),"incomplete plan");
    pipe.loadPlan(header+"0 "+std::to_string(trim)+"\n1 "+std::to_string(trim));
    pipe.begin(3,-1);pipe.finish();
    require(player.missed()==1 && !player.pending() && player.simulation().hash()==hashes[2],
            "unavailable plan target should be a reported no-op");
    pipe.loadPlan(text);
    pipe.begin(5,-1);
    pipe.finish();
    int bay=target(kit,Target::Bay);
    pipe.begin(1,bay);
    pipe.finish();
    require(!player.playingBack() && !player.missed() && player.actions().size()==2 && player.actions()[1]==Input{5,bay},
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
