// A small support-loss acceptance scene using only existing World operations.
// No topology/structural solver, demolition model, animation, or renderer.
#include "voxics/world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
namespace {
constexpr unsigned settle_ticks = 120, measured_ticks = 180, tail_start = 121;
constexpr double cell = .1;
enum class Edit { control, release };
const char* name(Edit e) { return e == Edit::control ? "control" : "release"; }

void check(bool ok, const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}
BrickMap solid(IVec3 size) {
    BrickMap map(size, cell);
    for (int z = 0; z < size.z; ++z)
        for (int y = 0; y < size.y; ++y)
            for (int x = 0; x < size.x; ++x) map.setVoxel(x,y,z,1);
    return map;
}
double lowestCorner(const Body& b) {
    double low = std::numeric_limits<double>::infinity();
    const Transform t = b.gridTransform();
    const auto d = b.map.dimensions();
    for (int z : {0, d.z}) for (int y : {0, d.y}) for (int x : {0, d.x})
        low = std::min(low, t.apply(Vec3{x*cell, y*cell, z*cell}).y);
    return low;
}
struct Result {
    std::uint64_t initial_hash = 0;
    std::vector<std::uint64_t> hashes;
    double start_y=0, final_y=0, max_floor_intrusion=0, max_control_drift=0;
    unsigned first_sleep_after_edit=0, tail_sleep_ticks=0;
};
Result scenario(Edit edit, unsigned threads, std::ostream* trace) {
    WorldConfig cfg;
    cfg.narrowphase_threads = threads; // Not a physical parameter.
    World world(cfg);
    world.addStaticPlane();
    const BodyId shelf = world.addBody(solid({16,1,4}), {{0,.6,0},{}}, true);
    const BodyId block = world.addBody(solid({4,4,4}), {{.6,.705,0},{}});
    for (unsigned i = 0; i < settle_ticks; ++i) world.step();
    const Body& before = world.body(block);
    check(before.sleeping, "starting block did not naturally sleep against the shelf");
    check(std::abs(before.position.y-.9)<.015, "block did not settle at shelf height");
    Result result;
    result.start_y=before.position.y;
    // Both cases cut 24 voxels from the SAME shelf, using the ordinary fixed-tick
    // event queue. The perched block has the same state before edits in both.
    // Control x=0..5 leaves the contact footprint; release x=5..10 clears it.
    int x0 = (edit == Edit::control ? 0 : 5);
    for (int z=0; z<4; ++z) for (int x=x0; x<x0+6; ++x)
        world.scheduleCut(world.tick(), shelf, {x,0,z});
    world.captureBaseline();
    result.initial_hash=world.stateHash();
    const double start_y=result.start_y;
    const auto block_map_hash=before.map.stateHash();
    const double start_mass=before.mass;
    for (int pass=0; pass<2; ++pass) {
        if (pass) {
            world.resetBaseline();
            check(world.stateHash()==result.initial_hash, "exact warm reset failed");
        }
        Vec3 final_rest_position{};
        for (unsigned i=1; i<=measured_ticks; ++i) {
            const StepMetrics m=world.step();
            const Body& b=world.body(block);
            const auto h=world.stateHash();
            check(b.map.stateHash()==block_map_hash && b.mass==start_mass,
                "free rigid module changed material or mass");
            check(world.body(shelf).map.solidVoxelCount()==40, "edit did not remove exactly 24 voxels");
            check(m.geometry_refreshes==cfg.substeps && !m.position_sdf_queries &&
                  !m.final_sdf_queries && !m.candidate_refresh_passes,
                  "frozen manifold discovery contract changed");
            if (!pass) result.hashes.push_back(h);
            else check(h==result.hashes.at(i-1), "reset/replay diverged at edit tick "+std::to_string(i));
            const double low=lowestCorner(b);
            if (trace && !pass) *trace << name(edit) << ',' << i << ',' << b.position.x << ','
                << b.position.y << ',' << b.position.z << ',' << b.linear_velocity.y << ','
                << b.orientation.w << ',' << b.orientation.x << ',' << b.orientation.y << ','
                << b.orientation.z << ',' << low << ',' << b.sleeping << ',' << h << '\n';
            if (!pass) {
                result.max_floor_intrusion=std::max(result.max_floor_intrusion, -low);
                if (edit==Edit::control)
                    result.max_control_drift=std::max(result.max_control_drift, std::abs(start_y-b.position.y));
                if (b.sleeping && !result.first_sleep_after_edit) result.first_sleep_after_edit=i;
                if (i>=tail_start && b.sleeping) ++result.tail_sleep_ticks;
            }
            if (i==1) check(!b.sleeping, "editing the contact failed to wake the block");
            if (edit==Edit::release && i<=6) {
                const double sub_dt=cfg.fixed_dt/cfg.substeps;
                const double n=i*cfg.substeps;
                // Independent semi-implicit Euler analytical free-fall oracle.
                const double predicted_y=start_y+cfg.gravity.y*sub_dt*sub_dt*n*(n+1)/2;
                check(std::abs(b.position.y-predicted_y)<1e-10 &&
                      std::abs(b.linear_velocity.y-cfg.gravity.y*i*cfg.fixed_dt)<1e-10,
                      "released block did not make six contact-free gravity steps");
            }
            if (i==tail_start) final_rest_position=b.position;
            if (i>=tail_start) check(b.sleeping && b.position==final_rest_position,
                     "settled tail did not maintain naturally sleeping position");
        }
    }
    result.final_y=world.body(block).position.y;
    check(result.max_floor_intrusion<=.025,"independent floor excursion exceeded 25 mm");
    if (edit==Edit::control) check(result.max_control_drift<.015,"control fell unexpectedly");
    else check(std::abs(result.final_y-.2)<.025 && start_y-result.final_y>.65,
               "released block did not settle on the lower floor");
    return result;
}
} // namespace

int main(int argc,char** argv) {
    try {
        if (argc>2) throw std::runtime_error("usage: support_edit_check [output.csv]");
        std::ofstream file;
        if (argc==2) {
            file.open(argv[1]);
            if (!file) throw std::runtime_error("cannot open trace file");
            file << std::setprecision(17) << "case,tick_after_edit,com_x,com_y,com_z,velocity_y,qw,qx,qy,qz,lowest_corner_y,sleeping,state_hash\n";
        }
        for (Edit e : {Edit::control, Edit::release}) {
            const auto serial=scenario(e,1,argc==2 ? &file:nullptr);
            const auto parallel=scenario(e,4,nullptr);
            check(serial.initial_hash==parallel.initial_hash && serial.hashes==parallel.hashes,
                  "1 vs 4 threads changed trajectory for "+std::string(name(e)));
            std::cout << std::setprecision(12) << "PASS case=" << name(e)
                << " start_com_y_m=" << serial.start_y << " end_com_y_m=" << serial.final_y
                << " drop_m=" << serial.start_y-serial.final_y << " max_control_drift_m=" << serial.max_control_drift
                << " max_floor_intrusion_m=" << serial.max_floor_intrusion
                << " first_asleep_postedit_tick=" << serial.first_sleep_after_edit
                << " terminal_asleep_ticks=" << serial.tail_sleep_ticks
                << " exact_replay_and_cross_threads=" << serial.hashes.size() << '/' << measured_ticks << '\n';
        }
        if (argc==2) { file.close(); check(!!file,"trace write failed"); }
        return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL support edit: "<<e.what()<<'\n'; return 1; }
}
