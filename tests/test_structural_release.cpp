// Gate 2 release wiring, S-series (docs/gate2-release-protocol.md). Every
// criterion is printed with its measured value; exit status 1 if any fails.
#include "voxics/lab/structural_release.hpp"
#include "voxics/lab/live_split.hpp"
#include "overlap_oracle.hpp"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace voxics;
namespace st = voxics::structure;

namespace {
constexpr double kH = 0.1, kRho = 2400.0;
int failures = 0;

std::string fmt(const char* f, ...) {
    char buffer[512];
    va_list args;
    va_start(args, f);
    std::vsnprintf(buffer, sizeof buffer, f, args);
    va_end(args);
    return buffer;
}
void check(bool ok, const std::string& label) {
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", label.c_str());
    if (!ok) ++failures;
}

struct Box { IVec3 lo, hi; };
using Key = std::tuple<int, int, int>;
Key key(IVec3 p) { return {p.z, p.y, p.x}; }
std::set<Key> setOf(const std::vector<Box>& boxes) {
    std::set<Key> out;
    for (const auto& b : boxes)
        for (int z = b.lo.z; z < b.hi.z; ++z)
            for (int y = b.lo.y; y < b.hi.y; ++y)
                for (int x = b.lo.x; x < b.hi.x; ++x) out.insert({z, y, x});
    return out;
}
std::vector<IVec3> voxelsOf(const std::set<Key>& s) {
    std::vector<IVec3> out;
    for (auto [z, y, x] : s) out.push_back({x, y, z});
    return out;
}
BrickMap mapOf(IVec3 dims, const std::set<Key>& cells) {
    BrickMap map(dims, kH, {{0.0}, {kRho}});
    for (auto [z, y, x] : cells) map.setVoxel(x, y, z, 1);
    return map;
}
std::set<Key> solidSet(const BrickMap& map) {
    std::set<Key> out;
    for (auto p : map.solidVoxels()) out.insert(key(p));
    return out;
}
st::StructuralMaterial concrete() { return {}; }

double relErr(double a, double b) { return std::abs(a - b) / std::max(std::abs(b), 1e-300); }
double vecErr(Vec3 a, Vec3 b) { return std::max({std::abs(a.x - b.x), std::abs(a.y - b.y), std::abs(a.z - b.z)}); }
double matRel(const Mat3& a, const Mat3& b) {
    double scale = 0, err = 0;
    for (std::size_t r = 0; r < 3; ++r)
        for (std::size_t c = 0; c < 3; ++c) {
            scale = std::max(scale, std::abs(b(r, c)));
            err = std::max(err, std::abs(a(r, c) - b(r, c)));
        }
    return err / scale;
}

// ---------------------------------------------------------------- fixtures
struct Fixture {
    IVec3 dims;
    std::set<Key> cells;
    st::Config config;
};
Fixture cantilever(double length) {
    const int nl = static_cast<int>(std::lround(length / kH)), root = 8;
    Fixture f;
    f.dims = {root + nl, 5, 4};
    f.cells = setOf({{{0, 0, 0}, {root + nl, 5, 4}}});
    f.config.block_edge = 8;
    f.config.materials = {{}, concrete()};
    f.config.anchors = voxelsOf(setOf({{{0, 0, 0}, {root, 5, 4}}}));
    return f;
}
Fixture frame() {
    std::vector<Box> solids;
    for (int x : {0, 40, 80}) {
        solids.push_back({{x, 0, 0}, {x + 4, 36, 4}});
        solids.push_back({{x, 40, 0}, {x + 4, 72, 4}});
    }
    solids.push_back({{0, 36, 0}, {84, 40, 4}});
    solids.push_back({{0, 72, 0}, {84, 76, 4}});
    Fixture f;
    f.dims = {84, 76, 4};
    f.cells = setOf(solids);
    f.config.block_edge = 4;
    f.config.materials = {{}, concrete()};
    f.config.anchors = voxelsOf(setOf({{{0, 0, 0}, {4, 4, 4}}, {{40, 0, 0}, {44, 4, 4}}, {{80, 0, 0}, {84, 4, 4}}}));
    return f;
}
const std::set<Key> kUndercut = setOf({{{0, 4, 0}, {4, 20, 4}}});
const std::set<Key> kBeam47 = setOf({{{8, 0, 0}, {55, 5, 4}}});
const std::set<Key> kLeftBay = setOf({{{0, 20, 0}, {4, 36, 4}}, {{0, 36, 0}, {40, 40, 4}},
                                      {{0, 40, 0}, {4, 72, 4}}, {{0, 72, 0}, {40, 76, 4}}});

World makeWorld(unsigned threads = 1) {
    WorldConfig cfg;
    cfg.narrowphase_threads = threads;
    return World(cfg);
}

void report(const char* name, const lab::StructuralRelease& r) {
    std::printf("  [%s] analyze %.3f ms split %.3f ms rounds %d breaks %zu detached %zu residual %.3e\n", name,
                r.analyze_ms, r.split_ms, r.report.rounds, r.report.breaks.size(), r.report.detached.size(),
                r.report.max_residual);
}

// Child voxels mapped back to source grid coordinates (identity source pose).
// Returns the max world-position error against the source voxel centres.
double childCells(const Body& child, std::set<Key>& out) {
    const auto pose = child.gridTransform();
    double worst = 0;
    for (auto p : child.map.solidVoxels()) {
        const Vec3 w = pose.apply({(p.x + .5) * kH, (p.y + .5) * kH, (p.z + .5) * kH});
        const IVec3 q{static_cast<int>(std::lround(w.x / kH - .5)), static_cast<int>(std::lround(w.y / kH - .5)),
                      static_cast<int>(std::lround(w.z / kH - .5))};
        const Vec3 c{(q.x + .5) * kH, (q.y + .5) * kH, (q.z + .5) * kH};
        worst = std::max(worst, vecErr(w, c));
        out.insert(key(q));
    }
    return worst;
}

// S2 and S3 for one released case.
void exactRelease(const char* name, const World& world, BodyId source, const BrickMap& before,
                  const lab::StructuralRelease& r, const std::set<Key>& expected, IVec3 dims) {
    check(r.released.size() == 1, fmt("%s S2 exactly one child (%zu)", name, r.released.size()));
    if (r.released.size() != 1) return;
    const Body& child = world.body(r.released[0]);
    std::set<Key> got;
    const double pos = childCells(child, got);
    check(got == expected, fmt("%s S2 child voxels equal the expected set (%zu vs %zu)", name, got.size(), expected.size()));
    std::set<Key> retained_expected = solidSet(before);
    for (auto k : expected) retained_expected.erase(k);
    const auto retained = solidSet(world.body(source).map);
    check(retained == retained_expected,
          fmt("%s S2 retained voxels equal source minus set (%zu vs %zu)", name, retained.size(), retained_expected.size()));
    bool packed = true;
    {
        const auto pose = child.gridTransform();
        for (auto p : child.map.solidVoxels()) {
            const Vec3 w = pose.apply({(p.x + .5) * kH, (p.y + .5) * kH, (p.z + .5) * kH});
            const IVec3 q{static_cast<int>(std::lround(w.x / kH - .5)), static_cast<int>(std::lround(w.y / kH - .5)),
                          static_cast<int>(std::lround(w.z / kH - .5))};
            packed = packed && child.map.voxel(p) == before.voxel(q);
        }
    }
    check(packed, fmt("%s S2 every child voxel keeps its packed value", name));

    const auto ref = mapOf(dims, expected).massProperties();
    const double com = vecErr(child.position, ref.center) / std::max(1.0, std::abs(ref.center.x) + std::abs(ref.center.y));
    check(relErr(child.mass, ref.mass) <= 1e-12 && com <= 1e-12 && matRel(child.inertia_local, ref.inertia) <= 1e-12,
          fmt("%s S3 child mass %.6f kg vs %.6f (rel %.1e), COM err %.1e, inertia rel %.1e", name, child.mass, ref.mass,
              relErr(child.mass, ref.mass), com, matRel(child.inertia_local, ref.inertia)));
    std::printf("      child centroid (%.6f, %.6f, %.6f) m\n", child.position.x, child.position.y, child.position.z);
    check(child.linear_velocity == Vec3{} && child.angular_velocity == Vec3{}, fmt("%s S3 initial velocities exactly zero", name));
    check(pos <= 1e-12, fmt("%s S3 voxel world positions unchanged (max err %.1e m)", name, pos));
    const auto refR = mapOf(dims, retained_expected).massProperties();
    const Body& src = world.body(source);
    const double comR = vecErr(src.position, refR.center) / std::max(1.0, std::abs(refR.center.x) + std::abs(refR.center.y));
    check(relErr(src.mass, refR.mass) <= 1e-12 && comR <= 1e-12,
          fmt("%s S3 retained mass %.6f vs %.6f (rel %.1e), COM err %.1e", name, src.mass, refR.mass, relErr(src.mass, refR.mass), comR));
}

// ---------------------------------------------------------------- S1, S2, S3 on C
void cantileverCases() {
    std::printf("C cantilever 0.4 x 0.5 m, edge 8\n");
    for (double length : {4.6, 4.7}) {
        const auto f = cantilever(length);
        World world = makeWorld();
        const BodyId src = world.addBody(mapOf(f.dims, f.cells), {}, true);
        const auto before_map = world.body(src).map;
        const auto hash0 = world.stateHash();
        const auto n0 = world.bodies().size();
        const auto r = lab::releaseStructure(world, src, f.config);
        report(fmt("L=%.1f", length).c_str(), r);
        if (length < 4.65) {
            check(world.bodies().size() == n0 && solidSet(world.body(src).map) == solidSet(before_map) &&
                      world.stateHash() == hash0,
                  "L=4.6 S1 holds: no body added, source voxels and stateHash unchanged");
        } else {
            exactRelease("L=4.7", world, src, before_map, r, kBeam47, f.dims);
        }
    }
}

// ---------------------------------------------------------------- F scenario
struct Run {
    std::vector<std::uint64_t> hashes;
    lab::StructuralRelease intact, cut;
    bool intact_noop{};
    std::vector<Vec3> com;
    std::vector<Quat> rot;
    double max_static_overlap{};
    std::string error;
};
// Max oriented-box overlap between any child voxel and any static source voxel.
double staticOverlap(const World& world, BodyId source, BodyId child_id) {
    const Body& child = world.body(child_id);
    const Body& src = world.body(source);
    const auto cpose = child.gridTransform();
    const auto spose = src.gridTransform();
    const IVec3 dims = src.map.dimensions();
    double worst = 0;
    for (auto p : child.map.solidVoxels()) {
        const Vec3 c = cpose.apply({(p.x + .5) * kH, (p.y + .5) * kH, (p.z + .5) * kH});
        const Vec3 local = spose.inverse(c);
        const IVec3 lo{static_cast<int>(std::floor(local.x / kH)) - 1, static_cast<int>(std::floor(local.y / kH)) - 1,
                       static_cast<int>(std::floor(local.z / kH)) - 1};
        for (int z = std::max(0, lo.z); z <= std::min(dims.z - 1, lo.z + 2); ++z)
            for (int y = std::max(0, lo.y); y <= std::min(dims.y - 1, lo.y + 2); ++y)
                for (int x = std::max(0, lo.x); x <= std::min(dims.x - 1, lo.x + 2); ++x) {
                    if (!src.map.occupied(x, y, z)) continue;
                    const Vec3 s = spose.apply({(x + .5) * kH, (y + .5) * kH, (z + .5) * kH});
                    const auto o = orientedVoxelOverlap(c, child.orientation, kH, s, src.orientation, kH);
                    if (o && *o > worst) worst = *o;
                }
    }
    return worst;
}
Run frameScenario(unsigned threads, bool checks) {
    Run run;
    const auto f = frame();
    World world = makeWorld(threads);
    const BodyId src = world.addBody(mapOf(f.dims, f.cells), {}, true);
    try {
        for (int i = 0; i < 10; ++i) {
            world.step();
            run.hashes.push_back(world.stateHash());
        }
        const auto h0 = world.stateHash();
        const auto n0 = world.bodies().size();
        const auto before_intact = solidSet(world.body(src).map);
        run.intact = lab::releaseStructure(world, src, f.config);
        run.intact_noop = world.bodies().size() == n0 && world.stateHash() == h0 &&
                          solidSet(world.body(src).map) == before_intact;
        for (auto [z, y, x] : kUndercut) world.cutVoxel(src, {x, y, z});
        run.hashes.push_back(world.stateHash());
        const auto before = world.body(src).map;
        run.cut = lab::releaseStructure(world, src, f.config);
        run.hashes.push_back(world.stateHash());
        if (checks) exactRelease("F undercut", world, src, before, run.cut, kLeftBay, f.dims);
        if (run.cut.released.size() != 1) return run;
        const BodyId child = run.cut.released[0];
        run.com.push_back(world.body(child).position);
        run.rot.push_back(world.body(child).orientation);
        run.max_static_overlap = staticOverlap(world, src, child);
        for (int i = 0; i < 30; ++i) {
            world.step();
            run.hashes.push_back(world.stateHash());
            run.com.push_back(world.body(child).position);
            run.rot.push_back(world.body(child).orientation);
            run.max_static_overlap = std::max(run.max_static_overlap, staticOverlap(world, src, child));
        }
    } catch (const std::exception& e) {
        run.error = e.what();
    }
    return run;
}

void frameCases() {
    std::printf("F two-story frame, edge 4, undercut in the World\n");
    const auto a = frameScenario(1, true);
    report("intact", a.intact);
    report("undercut", a.cut);
    check(a.intact_noop && a.intact.released.empty(), "F intact S1 holds: no body added, source voxels and stateHash unchanged");
    check(a.error.empty(), fmt("F S4 World::step raised no guard%s%s", a.error.empty() ? "" : ": ", a.error.c_str()));
    if (a.com.size() == 31) {
        constexpr double h = 1.0 / 240.0, N = 120;
        const double expected = 9.81 * h * h * N * (N + 1) / 2;
        const double descent = a.com.front().y - a.com.back().y;
        const double ratio = descent / expected;
        check(ratio >= 0.95 && ratio <= 1 + 1e-9,
              fmt("F S4 descent %.6f m vs discrete free fall %.6f m (ratio %.9f)", descent, expected, ratio));
        const double dx = std::abs(a.com.back().x - a.com.front().x), dz = std::abs(a.com.back().z - a.com.front().z);
        check(dx <= 1e-3 && dz <= 1e-3, fmt("F S4 horizontal COM motion x %.3e m, z %.3e m", dx, dz));
        const Quat q0 = a.rot.front(), q1 = a.rot.back();
        const double d = std::abs(q0.w * q1.w + q0.x * q1.x + q0.y * q1.y + q0.z * q1.z);
        const double angle = 2 * std::acos(std::min(1.0, d)) * 180 / 3.14159265358979323846;
        check(angle <= 1.0, fmt("F S4 rotation %.6f deg", angle));
        check(a.max_static_overlap <= 1e-3, fmt("F S4 max child/static voxel overlap %.3e m over 31 states", a.max_static_overlap));
    } else {
        check(false, "F S4 child trajectory recorded for 30 steps");
    }
    const auto b = frameScenario(1, false);
    check(a.hashes == b.hashes && !a.hashes.empty(), fmt("F S5 repeat run: %zu identical state hashes", a.hashes.size()));
    const auto c = frameScenario(4, false);
    check(a.hashes == c.hashes, fmt("F S5 1 vs 4 narrowphase threads: %zu identical state hashes", c.hashes.size()));
}

// ---------------------------------------------------------------- S6
void rejections() {
    std::printf("S6 atomic rejection\n");
    const auto f = frame();
    auto prepared = [&](World& world) {
        const BodyId src = world.addBody(mapOf(f.dims, f.cells), {}, true);
        for (auto [z, y, x] : kUndercut) world.cutVoxel(src, {x, y, z});
        return src;
    };
    auto expectThrow = [](const char* name, World& world, const std::function<void()>& call) {
        const auto h = world.stateHash();
        const auto n = world.bodies().size();
        bool threw = false;
        std::string what;
        try { call(); } catch (const std::exception& e) { threw = true; what = e.what(); }
        check(threw && world.stateHash() == h && world.bodies().size() == n,
              fmt("%s: threw (%s), stateHash and body count unchanged", name, what.c_str()));
    };
    {
        World world = makeWorld();
        const auto c = cantilever(4.7);
        const BodyId dyn = world.addBody(mapOf(c.dims, c.cells), {}, false);
        expectThrow("dynamic source", world, [&] { lab::releaseStructure(world, dyn, c.config); });
    }
    {
        World world = makeWorld();
        const BodyId src = prepared(world);
        auto cfg = f.config;
        cfg.anchors.push_back({1, 10, 1}); // inside the undercut
        expectThrow("unoccupied anchor", world, [&] { lab::releaseStructure(world, src, cfg); });
    }
    {
        World world = makeWorld();
        const BodyId src = prepared(world);
        world.scheduleCut(world.tick() + 5, src, {60, 36, 1});
        expectThrow("queued source events", world, [&] { lab::releaseStructure(world, src, f.config); });
    }
    {
        World world = makeWorld();
        const BodyId src = prepared(world);
        auto cfg = f.config;
        cfg.block_edge = 3;
        expectThrow("block_edge 3", world, [&] { lab::releaseStructure(world, src, cfg); });
    }
}
} // namespace

int main() {
    cantileverCases();
    frameCases();
    rejections();
    std::printf("%s: %d failure(s)\n", failures ? "FAIL" : "PASS", failures);
    return failures ? 1 : 0;
}
