#pragma once
#include "voxics/world.hpp"
#include <array>
#include <cstdint>
#include <stdexcept>

// Attempt 1 (14669aa), completed tick 27. Exact recorded maps and motion.
// These helpers start with a cold cache. Warm four-body replay remains in the
// verified diagnostic driver; it is not silently approximated by this fixture.
namespace voxics::fixtures {
inline BodyId addCycle3Attempt1Body(World& world,unsigned original_id) {
    if(original_id==0) {
        BrickMap floor({48,4,48},.15);
        for(int z=0;z<48;++z)for(int y=0;y<4;++y)for(int x=0;x<48;++x)floor.setVoxel(x,y,z,1);
        return world.addBody(std::move(floor),{{-1.6,-.6,-1.6},{}},true);
    }
    std::array<std::uint32_t,5> masks{};Transform pose;Vec3 linear,angular;
    switch(original_id) {
    case 19:
        masks={0xafbfccU,0x1ffffefU,0x1ffffffU,0x1efffffU,0x6f3be6U};
        pose={{-0.08442469970260094,-0.007996250802531413,2.133015545536917},{0.994815131093849,-0.018900635068333532,0.09905140294262077,0.013207593113061328}};
        linear={0.26178086059684835,-0.16590490282742254,0.19355612109071516};angular={0.7677303607621131,-0.20210926381064115,-1.1999570865977696};break;
    case 36:
        masks={0x4fffeeU,0xfffffeU,0x1efffffU,0x1ffffffU,0x2ffdecU};
        pose={{3.5382303903623677,-0.00016806102349442575,3.432493171468606},{0.9962741693265017,0.001287241260788544,-0.08616960509341101,0.0033047996567354496}};
        linear={-0.2361614500073806,0.07873771535930493,0.013805365578963726};angular={0.136097486143337,0.01851201086707077,0.9897331307303114};break;
    case 55:
        masks={0xcffdcaU,0x1efffffU,0xefffffU,0x1ffffffU,0xef7fe6U};
        pose={{0.06948012606034881,0.49932575949987784,2.1160420881268234},{0.9992861621583555,-0.014925926085377298,-0.03465144832441724,0.0019131069857890766}};
        linear={0.8656418650455714,-0.3271890514495845,0.5881735646472884};angular={0.7586461600764269,-0.1719383910158377,-1.21918157930408};break;
    case 72:
        masks={0xef7decU,0x1ffffffU,0x1ffffffU,0x1ffffffU,0x4f7deeU};
        pose={{3.486166441905486,0.5023950713770124,3.4879348948343596},{0.9989900858142197,0.005752624074034125,-0.04453812624290295,-0.001439121930997228}};
        linear={-0.7389133676408901,0.061301585849949214,0.09353009645311355};angular={0.17593557451621047,0.010582326886155173,1.0072507202629104};break;
    case 91:
        masks={0x2ffdeaU,0x1ffffffU,0x1ffffffU,0x1fffffeU,0x6f7feeU};
        pose={{0.03858466071580019,1.0129697576844627,2.0912091217381317},{0.9952754584333949,-0.05405251697050489,-0.08050692914812434,-0.004870483393643787}};
        linear={0,-4.414500000000002,0};angular={0,0,0};break;
    case 108:
        masks={0x27ffeeU,0xefffffU,0x1ffffffU,0x1ffffffU,0xefffe6U};
        pose={{3.5539004695507384,1.047044753746941,3.4486368161754903},{0.9941905631037249,0.00690713960900829,-0.106862524254162,-0.010854334062893828}};
        linear={0,-4.414500000000002,0};angular={0,0,0};break;
    default:throw std::invalid_argument("unknown frozen Attempt 1 body");
    }
    BrickMap map({5,5,5},.1);
    for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x)
        if(masks[z]&(1U<<(x+5*y)))map.setVoxel(x,y,z,1);
    return world.addBody(std::move(map),pose,false,linear,angular);
}
inline std::array<BodyId,2> addCycle3Attempt1Pair72108(World& world) {
    return {addCycle3Attempt1Body(world,72),addCycle3Attempt1Body(world,108)};
}
inline std::array<BodyId,2> addCycle3Attempt1Pair5591(World& world) {
    return {addCycle3Attempt1Body(world,55),addCycle3Attempt1Body(world,91)};
}
inline std::array<BodyId,4> addCycle3Attempt1Column72(World& world) {
    return {addCycle3Attempt1Body(world,0),addCycle3Attempt1Body(world,36),
            addCycle3Attempt1Body(world,72),addCycle3Attempt1Body(world,108)};
}
inline std::array<BodyId,4> addCycle3Attempt1Column55(World& world) {
    return {addCycle3Attempt1Body(world,0),addCycle3Attempt1Body(world,19),
            addCycle3Attempt1Body(world,55),addCycle3Attempt1Body(world,91)};
}
} // namespace voxics::fixtures
