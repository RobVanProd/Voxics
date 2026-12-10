#include "voxics/lab/live_split.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace voxics;
using voxics::lab::StaticSplitExperiment;
namespace {
void check(bool ok,const char* message) { if (!ok) throw std::runtime_error(message); }

void rejected(World& world, BodyId id, IVec3 cut, std::span<const IVec3> anchors) {
    const auto pre = world.stateHash();
    bool threw = false;
    try { (void)StaticSplitExperiment::cut(world, id, cut, anchors); }
    catch (const std::invalid_argument&) { threw = true; }
    check(threw && world.stateHash() == pre, "unsupported edit was not atomic");
}

void wakesPreviouslySupportedBody() {
    World world;
    world.addStaticPlane();
    BrickMap shelf({15,1,4},.1), block({4,4,4},.1);
    for(int z=0;z<4;++z) {
        for(int x=0;x<6;++x) shelf.setVoxel(x,0,z,1);
        for(int x=8;x<14;++x) shelf.setVoxel(x,0,z,1);
        for(int x=0;x<4;++x) for(int y=0;y<4;++y) block.setVoxel(x,y,z,1);
    }
    shelf.setVoxel(6,0,0,1); shelf.setVoxel(7,0,0,1);
    const auto sid=world.addBody(std::move(shelf),{{0,.6,0},{}},true);
    const auto bid=world.addBody(std::move(block),{{.1,.705,0},{}});
    for(unsigned i=0;i<120;++i) world.step();
    check(world.body(bid).sleeping && std::abs(world.body(bid).position.y-.9)<.015,
          "contact witness did not sleep on the original support");
    world.captureBaseline();
    const auto pre=world.stateHash();
    const auto children=StaticSplitExperiment::cut(world,sid,{7,0,0},std::array{IVec3{0,0,0}});
    check(children.size()==1 && !world.body(bid).sleeping && world.body(bid).sleep_timer==0,
          "split did not wake old contact neighbor");
    world.step();
    world.resetBaseline();
    check(world.stateHash()==pre && world.body(bid).sleeping, "warm support rollback diverged");
}
std::vector<std::uint64_t> run(unsigned threads, bool release) {
    WorldConfig cfg; cfg.narrowphase_threads = threads;
    World world(cfg);
    const auto floor = world.addStaticPlane();
    BrickMap target({15,6,6},.1);
    for(int z=1;z<=4;++z) for(int y=1;y<=4;++y) {
        for(int x=1;x<=6;++x) target.setVoxel(x,y,z,1);
        for(int x=9;x<=12;++x) target.setVoxel(x,y,z,1);
    }
    target.setVoxel(7,2,2,1); target.setVoxel(8,2,2,1);
    const auto parent = world.addBody(std::move(target), {{0,.6,0},{}}, true);
    BrickMap witness({4,4,4},.1);
    witness.setVoxel(0,0,0,1);
    const auto other = world.addBody(std::move(witness), {{4,0,0},{}});
    for (unsigned i=0; i<40; ++i) world.step();
    check(world.body(other).sleeping, "witness did not settle before edit");

    const std::array anchors{IVec3{1,2,2}};
    rejected(world, floor, {1,2,2}, anchors);
    rejected(world, other, {0,0,0}, anchors);
    rejected(world, parent, anchors[0], anchors);
    rejected(world, parent, {0,0,0}, anchors);
    rejected(world, parent, {8,2,2}, std::array{IVec3{1,2,2},IVec3{9,2,2}});
    {
        World queued = world;
        queued.scheduleCut(queued.tick()+10, parent, {1,1,1});
        rejected(queued, parent, {8,2,2}, anchors);
    }

    world.captureBaseline();
    const auto start = world.stateHash();
    const auto original_grid = world.body(parent).gridTransform();
    const auto witness_pose = world.body(other).position;
    std::vector<std::uint64_t> trace{start};
    for (unsigned pass=0; pass<2; ++pass) {
        if(pass) {
            world.resetBaseline();
            check(world.stateHash()==start && world.tick()==40 &&
                  world.bodies().size()==3 && world.body(parent).map.solidVoxelCount()==162,
                  "reset did not restore pre-edit world");
        }
        const auto children = StaticSplitExperiment::cut(world, parent,
                                      release?IVec3{8,2,2}:IVec3{1,1,1}, anchors);
        check(world.tick()==40, "split consumed simulation time");
        check(children.size()==(release?1u:0u), "split result count");
        const auto& fixed=world.body(parent);
        check(fixed.id==parent && fixed.is_static && fixed.map.occupied(anchors[0]) &&
              fixed.map.dimensions()==IVec3{15,6,6} &&
              length(fixed.gridTransform().position-original_grid.position)<1e-12 &&
              fixed.map.solidVoxelCount()==(release?97u:161u), "retained body identity or pose");
        const auto fixed_pos = fixed.position;
        const auto child = release?children.front():parent;
        const auto initial_y = world.body(child).position.y;
        if(release) {
            const auto& b = world.body(child);
            check(child==3 && !b.is_static && !b.sleeping && b.map.solidVoxelCount()==64 &&
                  length(b.gridTransform().position-original_grid.apply({.9,.1,.1}))<1e-12,
                  "released body did not preserve voxel pose");
        }
        if(pass) check(world.stateHash()==trace[1], "split boundary replay");
        else trace.push_back(world.stateHash());
        Vec3 settled{};
        for(unsigned i=1; i<=180; ++i) {
            world.step();
            check(world.body(parent).position==fixed_pos, "retained parent moved");
            check(world.body(other).sleeping && world.body(other).position==witness_pose,
                  "unrelated body changed");
            const auto& b=world.body(child);
            if (release && i==1) check(b.position.y<initial_y,"child did not enter simulation");
            if (i==120) settled=b.position;
            if (release && i>=120) check(b.sleeping && b.position==settled &&
                         std::abs(b.position.y-.2)<.025 && initial_y-b.position.y>.65,
                         "released body did not land and stay settled");
            if(pass) check(world.stateHash()==trace[i+1], "post-split tick replay");
            else trace.push_back(world.stateHash());
        }
    }
    return trace;
}
}
int main() {
    wakesPreviouslySupportedBody();
    for(bool release:{false,true})
        check(run(1,release)==run(4,release), "one- and four-thread live traces differ");
    std::cout<<"PASS live edit after 40 ticks: side control holds; bridge releases 64 cells; "
                "pre-edit rollback and 180-tick replay exact at 1/4 threads.\n";
}
