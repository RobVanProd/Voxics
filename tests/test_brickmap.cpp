#include "voxics/brickmap.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace voxics;
namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
void near(double a, double b, const char* message, double tolerance = 2e-11) {
    require(std::abs(a - b) <= tolerance * std::max({1.0, std::abs(a), std::abs(b)}), message);
}
template <typename F> void mustThrow(F fn, const char* message) {
    bool threw = false;
    try { fn(); } catch (const std::exception&) { threw = true; }
    require(threw, message);
}
bool has(const std::vector<IVec3>& coordinates, IVec3 p) {
    return std::find(coordinates.begin(), coordinates.end(), p) != coordinates.end();
}
std::vector<IVec3> referenceSurface(const BrickMap& map) {
    std::vector<IVec3> out;
    constexpr IVec3 offsets[]{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    const IVec3 dims = map.dimensions();
    for (int z=0; z<dims.z; ++z) for (int y=0; y<dims.y; ++y) for (int x=0; x<dims.x; ++x) {
        const IVec3 p{x,y,z};
        if (!map.occupied(p)) continue;
        for (IVec3 d : offsets) if (!map.occupied(p+d)) { out.push_back(p); break; }
    }
    return out;
}
MassProperties independentMassReference(const BrickMap& map) {
    // Deliberately use a two-pass direct integral about the computed COM, not raw moments.
    MassProperties result;
    const auto voxels = map.solidVoxels();
    const double h = map.voxelSize();
    for (IVec3 p : voxels) {
        const double mass = map.material(map.voxel(p) & BrickMap::material_mask).density * h*h*h;
        const Vec3 r{(p.x+.5)*h,(p.y+.5)*h,(p.z+.5)*h};
        result.mass += mass;
        result.center += r * mass;
    }
    if (result.mass == 0) return result;
    result.center /= result.mass;
    for (IVec3 p : voxels) {
        const double mass = map.material(map.voxel(p) & BrickMap::material_mask).density * h*h*h;
        const Vec3 r = Vec3{(p.x+.5)*h,(p.y+.5)*h,(p.z+.5)*h} - result.center;
        result.inertia(0,0) += mass*(r.y*r.y+r.z*r.z+h*h/6);
        result.inertia(1,1) += mass*(r.x*r.x+r.z*r.z+h*h/6);
        result.inertia(2,2) += mass*(r.x*r.x+r.y*r.y+h*h/6);
        result.inertia(0,1) -= mass*r.x*r.y;
        result.inertia(0,2) -= mass*r.x*r.z;
        result.inertia(1,2) -= mass*r.y*r.z;
    }
    result.inertia(1,0)=result.inertia(0,1);
    result.inertia(2,0)=result.inertia(0,2);
    result.inertia(2,1)=result.inertia(1,2);
    return result;
}
void verifyMass(const BrickMap& map) {
    const auto actual = map.massProperties();
    const auto expected = independentMassReference(map);
    near(actual.mass, expected.mass, "heterogeneous mass differs from independent integral");
    for (int axis=0; axis<3; ++axis)
        near(actual.center[axis], expected.center[axis], "heterogeneous COM differs from independent integral");
    for (int r=0; r<3; ++r) for (int c=0; c<3; ++c)
        near(actual.inertia(r,c), expected.inertia(r,c), "full inertia tensor differs from independent integral");
    if (actual.mass != 0) {
        const auto identity = actual.inertia * actual.inverse_inertia;
        for (int r=0; r<3; ++r) for (int c=0; c<3; ++c)
            near(identity(r,c), r==c?1.0:0.0, "inertia inverse is incorrect");
    }
}
void testOccupancySummaryAndSurface() {
    BrickMap cube({16,8,8}, .1);
    for (int z=0; z<8; ++z) for (int y=0; y<8; ++y) for (int x=0; x<16; ++x)
        cube.setVoxel(x,y,z,1);
    require(cube.allocatedBrickCount()==2, "dense level zero did not allocate two sparse leaves");
    for (auto bits : cube.occupancyWords({0,0,0})) require(bits==~std::uint64_t{0}, "512-bit exact occupancy is incomplete");
    require(cube.summaryMask({0,0,0})==~std::uint64_t{0}, "64-bit 2x2x2 summary is incomplete");
    require(cube.surfaceVoxels().size()==520, "cross-brick interior faces incorrectly counted as exposed");
    require(cube.surfaceVoxels()==referenceSurface(cube), "initial surface masks disagree with occupancy reference");
    const auto before = cube.diagnostics().surface_voxel_tests;
    cube.setVoxel(7,4,4,0);
    require(cube.diagnostics().surface_voxel_tests-before<=7, "one edit scans more than local surface neighbors");
    require(has(cube.surfaceVoxels(),{8,4,4}), "neighbor brick surface did not update");
    require(!has(cube.surfaceVoxels(),{7,4,4}), "removed voxel remains in surface list");
    require(cube.surfaceVoxels()==referenceSurface(cube), "edited surface masks disagree with independent reference");
    for (int z=0; z<2; ++z) for (int y=0; y<2; ++y) for (int x=0; x<2; ++x)
        cube.setVoxel(x,y,z,0);
    require((cube.summaryMask({0,0,0})&1)==0, "last removal did not clear subcell summary");
    cube.setVoxel(1,1,1,1);
    require((cube.summaryMask({0,0,0})&1)!=0, "insertion did not restore subcell summary");
    BrickMap partial({9,10,11},.2);
    partial.setVoxel(8,9,10,1);
    require(partial.solidVoxels()==std::vector<IVec3>{{8,9,10}}, "partial brick addresses padding voxels");
    require(!partial.occupied({9,9,10})&&!partial.occupied({-1,0,0}), "outside grid is not empty");
}
void testAnalyticalMass() {
    BrickMap single({1,1,1},.2);
    single.setVoxel(0,0,0,1);
    const auto m=single.massProperties();
    near(m.mass,2400*.2*.2*.2,"single cube mass");
    for(int axis=0;axis<3;++axis) {
        near(m.center[axis],.1,"single cube COM");
        near(m.inertia(axis,axis),m.mass*.2*.2/6,"single cube own inertia missing");
    }
    single.setVoxel(0,0,0,0);
    require(single.massProperties().mass==0 && single.rawMoments().first==Vec3{}, "empty body must have finite zero moments");
    BrickMap prism({2,3,4},.125);
    for(int z=0;z<4;++z)for(int y=0;y<3;++y)for(int x=0;x<2;++x)prism.setVoxel(x,y,z,1);
    const auto p=prism.massProperties();
    near(p.inertia(0,0),p.mass*(.375*.375+.5*.5)/12,"rectangular prism Ixx");
    near(p.inertia(1,1),p.mass*(.25*.25+.5*.5)/12,"rectangular prism Iyy");
    near(p.inertia(2,2),p.mass*(.25*.25+.375*.375)/12,"rectangular prism Izz");
    verifyMass(prism);
}
void testHeterogeneousEditsAndComplexity() {
    BrickMap map({19,13,11},.075,{{0},{2400},{7800},{500}});
    for(int z=0;z<11;++z)for(int y=0;y<13;++y)for(int x=0;x<19;++x)
        if((x*37+y*13+z*7)%5!=0)map.setVoxel(x,y,z,static_cast<std::uint16_t>(1+(x+2*y+3*z)%3));
    verifyMass(map);
    const auto original = map.solidVoxels();
    const auto updates_before=map.diagnostics().moment_updates;
    std::size_t removed=0;
    for(std::size_t i=0;i<original.size();i+=7) { map.setVoxel(original[i],0); ++removed; }
    verifyMass(map);
    require(map.diagnostics().moment_updates-updates_before==removed, "mass edits do not execute exactly k raw moment updates");
    require(map.diagnostics().full_mass_scans==0, "mass updates scanned full body");
    const auto counters=map.diagnostics();
    const auto revision=map.revision();
    require(!map.setVoxel(original[0],0),"duplicate deletion is not a no-op");
    require(map.revision()==revision&&map.diagnostics().moment_updates==counters.moment_updates,"no-op mutates deterministic state");
    map.setVoxel(original[1],2);
    verifyMass(map);
    const auto mass_before=map.massProperties();
    map.setVoxel(original[1],static_cast<std::uint16_t>(2|(7<<10)|(1<<15)));
    require(map.massProperties().mass==mass_before.mass,"damage or flag bits alter density");
    require(map.surfaceVoxels()==referenceSurface(map),"arbitrary edits corrupt surface masks");
}
void testDirtySnapshotAndDeterministicReplay() {
    BrickMap map({24,8,8},.1);
    map.setVoxel(1,1,1,1);
    map.setVoxel(7,2,1,1);
    map.setVoxel(8,2,1,1);
    map.setVoxel(9,1,1,1);
    map.captureBaseline();
    const auto initial=map.stateHash();
    const auto initial_surface=map.surfaceVoxels();
    const auto copies_before=map.diagnostics().journal_copies;
    auto mutate = [&] {
        std::vector<std::uint64_t> hashes;
        map.setVoxel(7,2,1,0); hashes.push_back(map.stateHash());
        map.setVoxel(1,1,1,static_cast<std::uint16_t>(1|(4<<10))); hashes.push_back(map.stateHash());
        map.setVoxel(1,1,1,0); hashes.push_back(map.stateHash());
        map.setVoxel(17,1,1,1); hashes.push_back(map.stateHash());
        map.setVoxel(18,1,1,1); hashes.push_back(map.stateHash());
        return hashes;
    };
    const auto first=mutate();
    require(map.diagnostics().journal_copies-copies_before==2,"preimage journal copied existing brick more than once");
    const auto restored=map.resetBaseline();
    require(restored.restored_bricks==2&&restored.discarded_bricks==1,"reset touched wrong existing/born brick set");
    require(map.allocatedBrickCount()==2&&map.dirtyBrickCount()==0,"born brick or dirty flags survived reset");
    require(map.stateHash()==initial,"reset did not restore exact state hash");
    require(map.surfaceVoxels()==initial_surface,"reset did not restore neighbor surface state");
    require(mutate()==first,"edit replay after dirty reset is not bit-identical");
    map.resetBaseline();
    const auto repeated=map.resetBaseline();
    require(repeated.restored_bricks==0&&repeated.discarded_bricks==0,"clean reset copies bricks");
    BrickMap copy=map;
    copy.setVoxel(2,2,2,1);
    copy.resetBaseline();
    require(copy.stateHash()==initial&&map.stateHash()==initial,"copyable map aliases journal or pools");
    BrickMap empty({16,16,16},.1);
    empty.captureBaseline();
    const auto empty_hash=empty.stateHash();
    empty.setVoxel(8,8,8,1);
    empty.resetBaseline();
    require(empty.allocatedBrickCount()==0&&empty.stateHash()==empty_hash,"empty baseline failed to discard allocations");
}
void testValidation() {
    mustThrow([]{BrickMap map({0,1,1},.1);},"zero dimensions accepted");
    mustThrow([]{BrickMap map({1,1,1},0);},"zero voxel size accepted");
    mustThrow([]{BrickMap map({1,1,1},.1,{{0},{-1}});},"negative density accepted");
    BrickMap map;
    mustThrow([&]{map.setVoxel(1,0,0,1);},"out of bounds edit accepted");
    mustThrow([&]{map.setVoxel(0,0,0,2);},"unknown material accepted");
    mustThrow([&]{map.setVoxel(0,0,0,1024);},"noncanonical air accepted");
    mustThrow([&]{map.resetBaseline();},"reset without baseline accepted");
}
void benchmarkEdits() {
    BrickMap map({64,64,64},.1);
    for(int z=0;z<64;++z)for(int y=0;y<64;++y)for(int x=0;x<64;++x)map.setVoxel(x,y,z,1);
    map.captureBaseline();
    const auto initial=map.stateHash();
    const auto start=std::chrono::steady_clock::now();
    for(int i=0;i<5000;++i)map.setVoxel(i%64,(i/64)%64,i/4096,0);
    const auto mass=map.massProperties();
    const auto edited=std::chrono::steady_clock::now();
    const auto dirty=map.dirtyBrickCount();
    const auto reset=map.resetBaseline();
    const auto finished=std::chrono::steady_clock::now();
    require(map.stateHash()==initial,"large dirty snapshot failed exact restoration");
    require(mass.mass>0,"large carve invalid mass");
    std::cout << std::fixed << std::setprecision(6)
              << "brickmap_benchmark voxels=262144 edits=5000 edit_ms="
              << std::chrono::duration<double,std::milli>(edited-start).count()
              << " reset_ms=" << std::chrono::duration<double,std::milli>(finished-edited).count()
              << " dirty_bricks=" << dirty << " copied_bytes=" << reset.copied_bytes
              << " memory_bytes=" << map.memoryBytes() << '\n';
}
} // namespace

int main() {
    try {
        testOccupancySummaryAndSurface();
        testAnalyticalMass();
        testHeterogeneousEditsAndComplexity();
        testDirtySnapshotAndDeterministicReplay();
        testValidation();
        benchmarkEdits();
        std::cout << "PASS brickmap: occupancy, summary, boundary surface, full inertia, O(k) edits, dirty reset, exact replay, validation\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr << "FAIL brickmap: " << error.what() << '\n';
        return 1;
    }
}
