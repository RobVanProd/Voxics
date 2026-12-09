#pragma once
// Exact immutable tick-329 geometry from the archived remaining-overlap repro.
#include "voxics/brickmap.hpp"
#include "voxics/math.hpp"
#include <cstddef>
namespace voxics::cycle2_fixture {
inline constexpr unsigned occupied_a[]={1,2,3,5,6,7,8,9,10,11,12,13,15,16,17,18,19,21,23,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,46,47,48,49,50,51,52,53,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,74,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,96,97,98,99,101,102,103,105,106,107,108,109,110,111,112,113,114,115,116,117,118,119,121,123};
inline constexpr unsigned occupied_b[]={2,3,6,7,8,10,11,12,13,14,16,17,18,19,21,22,23,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,51,52,53,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69,70,71,72,73,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95,96,97,98,99,102,106,107,108,109,110,111,112,113,114,115,116,117,118,119,121,122};
inline const Transform pose_a={{2.7888272275971633,-0.003101903184777377,-0.015198370661553107},{0.99702249154802802,0.0025275082441175174,-0.077021533433469486,-0.0027288160427615103}};
inline const Transform pose_b={{2.8374424500010624,0.25480433250409557,0.045143550865579751},{0.60771881341111811,-0.7652636667153615,-0.0069931587342697702,0.21213311849510919}};
inline constexpr double edge=0.10000000000000001;
inline constexpr double expected_sat=0.038723826412194365;
inline constexpr double expected_manifold=-0.010339414967915704;
inline constexpr double expected_surface=-0.010339414967915649;
inline constexpr double acceptance_overlap_limit=.025;
template<std::size_t N> BrickMap makeMap(const unsigned (&indices)[N]) {
    BrickMap result({5,5,5},edge);
    for(unsigned i:indices)result.setVoxel(static_cast<int>(i%5),static_cast<int>((i/5)%5),static_cast<int>(i/25),1);
    return result;
}
inline BrickMap mapA(){return makeMap(occupied_a);}
inline BrickMap mapB(){return makeMap(occupied_b);}
} // namespace voxics::cycle2_fixture
