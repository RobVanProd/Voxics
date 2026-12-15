// Gate 2 structural solver against the frozen cases of
// docs/gate2-structure-protocol.md. Every criterion is printed with its
// measured value; the executable fails if any criterion fails.
#include "voxics/structure.hpp"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <numbers>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace voxics;
namespace st = voxics::structure;

namespace {

constexpr double kRho = 2400.0, kG = 9.81, kH = 0.1;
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
double rel(double a, double b) { return std::abs(a - b) / std::abs(b); }
bool near(double a, double b) { return std::abs(a - b) < 1e-9; }

struct Box {
    IVec3 lo, hi; // voxels, half open
};

BrickMap makeMap(IVec3 dims, const std::vector<Box>& solids, const std::vector<Box>& holes = {}) {
    BrickMap map(dims, kH, {{0.0}, {kRho}});
    for (const auto& b : solids)
        for (int z = b.lo.z; z < b.hi.z; ++z)
            for (int y = b.lo.y; y < b.hi.y; ++y)
                for (int x = b.lo.x; x < b.hi.x; ++x) map.setVoxel(x, y, z, 1);
    for (const auto& b : holes)
        for (int z = b.lo.z; z < b.hi.z; ++z)
            for (int y = b.lo.y; y < b.hi.y; ++y)
                for (int x = b.lo.x; x < b.hi.x; ++x) map.setVoxel(x, y, z, 0);
    return map;
}

std::vector<IVec3> voxelsOf(const std::vector<Box>& boxes) {
    std::vector<IVec3> out;
    for (const auto& b : boxes)
        for (int z = b.lo.z; z < b.hi.z; ++z)
            for (int y = b.lo.y; y < b.hi.y; ++y)
                for (int x = b.lo.x; x < b.hi.x; ++x) out.push_back({x, y, z});
    return out;
}

st::StructuralMaterial concrete() { return {}; }

// First-solve resultant of every interface in one plane, about point c.
struct Section {
    Vec3 force{}, moment{};
    double area{};
    double tension{}, compression{}, shear{}, bending{}, axial{};
    std::vector<int> ids;
};
Section section(const st::Report& r, int axis, double plane, Vec3 c) {
    Section s;
    for (std::size_t i = 0; i < r.interfaces.size(); ++i) {
        const auto& in = r.interfaces[i];
        if (in.axis != axis || !near(in.plane, plane)) continue;
        s.ids.push_back(static_cast<int>(i));
        s.force += in.initial_force;
        s.moment += in.initial_moment + cross(in.centroid - c, in.initial_force);
        s.area += in.area;
        if (in.initial.mode == st::Mode::Tension) s.tension = std::max(s.tension, in.initial.governing);
        if (in.initial.mode == st::Mode::Compression) s.compression = std::max(s.compression, in.initial.governing);
        s.shear = std::max(s.shear, in.initial.shear);
        s.bending = std::max(s.bending, in.initial.bending);
        s.axial = std::max(s.axial, in.initial.axial);
    }
    return s;
}

bool contains(const std::vector<int>& ids, int id) {
    for (int i : ids)
        if (i == id) return true;
    return false;
}

void stats(const char* name, const st::Report& r) {
    std::printf("  [%s] nodes %zu interfaces %zu dofs %zu envelope %zu rounds %d breaks %zu residual %.3e build %.3f ms solve %.3f ms%s%s\n",
                name, r.nodes.size(), r.interfaces.size(), r.dofs, r.envelope, r.rounds, r.breaks.size(), r.max_residual,
                r.build_ms, r.solve_ms, r.failure.empty() ? "" : " failure: ", r.failure.c_str());
}

// ---------------------------------------------------------------- B1
struct Cantilever {
    st::Report report;
    Section root;
    int voxels{};
};
Cantilever cantilever(double length, int nh, int nb, double youngs, int edge) {
    const int nl = static_cast<int>(std::lround(length / kH));
    const int root = 8;
    const Box all{{0, 0, 0}, {root + nl, nh, nb}};
    const BrickMap map = makeMap(all.hi, {all});
    st::Config cfg;
    cfg.block_edge = edge;
    auto m = concrete();
    m.youngs = youngs;
    cfg.materials = {{}, m};
    cfg.anchors = voxelsOf({{{0, 0, 0}, {root, nh, nb}}});
    Cantilever c;
    c.report = st::analyze(map, cfg);
    c.root = section(c.report, 0, root * kH, {root * kH, nh * kH / 2, nb * kH / 2});
    c.voxels = nl * nh * nb;
    return c;
}

double cantileverRatio(double length, double h) { return 3.0 * kRho * kG * length * length / (h * 3.0e6); }

void b1() {
    std::printf("B1 cantilever (Benchmark B), concrete 0.4 x 0.5 m, edge 8\n");
    const double b = 0.4, h = 0.5, w = kRho * kG * b * h;
    double base15 = 0.0;
    for (double length : {4.0, 4.5, 4.6, 4.7, 5.0, 15.0}) {
        const auto c = cantilever(length, 5, 4, 30e9, 8);
        stats(fmt("L=%.1f", length).c_str(), c.report);
        check(c.report.failure.empty(), "solve succeeded");
        const double moment = std::abs(c.root.moment.z), analytic = w * length * length / 2.0;
        const double ratio = c.root.tension, expected = cantileverRatio(length, h);
        check(rel(moment, analytic) <= 1e-8, fmt("L=%.1f root moment %.9g N m vs wL^2/2 %.9g, rel %.2e", length, moment, analytic, rel(moment, analytic)));
        check(rel(ratio * 3.0e6, expected * 3.0e6) <= 1e-8,
              fmt("L=%.1f extreme tension %.9g Pa vs 3 rho g L^2/h %.9g, rel %.2e (ratio %.6f)", length, ratio * 3e6, expected * 3e6,
                  rel(ratio, expected), ratio));
        if (length == 15.0) base15 = ratio;
        if (length <= 4.6) {
            check(c.report.breaks.empty(), fmt("L=%.1f holds (max ratio %.6f, breaks %zu)", length, c.report.max_initial_ratio, c.report.breaks.size()));
        } else {
            const bool root_first = !c.report.breaks.empty() && contains(c.root.ids, c.report.breaks.front().interface);
            check(root_first, fmt("L=%.1f fails at the root interface first (breaks %zu)", length, c.report.breaks.size()));
            const bool whole = c.report.detached.size() == 1 && c.report.detached[0].round == 1 &&
                               static_cast<int>(c.report.detached[0].voxels.size()) == c.voxels;
            check(whole, fmt("L=%.1f whole free beam (%d voxels) detaches in one component after break 1 (pieces %zu, first %zu voxels)",
                             length, c.voxels, c.report.detached.size(),
                             c.report.detached.empty() ? std::size_t{0} : c.report.detached[0].voxels.size()));
        }
    }
    std::printf("B1 determinate controls at L = 15 m (base ratio %.9f)\n", base15);
    struct Control {
        const char* name;
        int nb;
        double youngs;
        int edge;
    };
    for (const Control k : {Control{"width 0.3", 3, 30e9, 8}, Control{"width 1.2", 12, 30e9, 8}, Control{"E/2", 4, 15e9, 8},
                            Control{"edge 4", 4, 30e9, 4}}) {
        const auto c = cantilever(15.0, 5, k.nb, k.youngs, k.edge);
        stats(k.name, c.report);
        const double moment = std::abs(c.root.moment.z), analytic = kRho * kG * (k.nb * kH) * h * 15.0 * 15.0 / 2.0;
        check(rel(moment, analytic) <= 1e-8, fmt("%s root moment rel %.2e", k.name, rel(moment, analytic)));
        check(rel(c.root.tension, base15) <= 1e-8, fmt("%s ratio %.9f vs %.9f, rel %.2e", k.name, c.root.tension, base15, rel(c.root.tension, base15)));
    }
    std::printf("B1 h = 0.3 m: L_crit = %.4f m\n", std::sqrt(3.0e6 * 0.3 / (3.0 * kRho * kG)));
    for (double length : {3.5, 3.6}) {
        const auto c = cantilever(length, 3, 4, 30e9, 8);
        stats(fmt("h=0.3 L=%.1f", length).c_str(), c.report);
        check(rel(c.root.tension, cantileverRatio(length, 0.3)) <= 1e-8,
              fmt("h=0.3 L=%.1f ratio %.9f vs %.9f", length, c.root.tension, cantileverRatio(length, 0.3)));
        if (length == 3.5) check(c.report.breaks.empty(), "h=0.3 L=3.5 holds");
        else check(!c.report.breaks.empty() && contains(c.root.ids, c.report.breaks.front().interface), "h=0.3 L=3.6 fails at the root first");
    }
}

// ---------------------------------------------------------------- B2
void b2() {
    std::printf("B2 fixed-fixed beam, concrete 0.4 x 0.5 m, clear span 6.4 m\n");
    const double span = 6.4, w = kRho * kG * 0.4 * 0.5;
    const double end_exact = w * span * span / 12.0, mid_exact = w * span * span / 24.0;
    std::vector<double> end_error, mid_error;
    for (int edge : {8, 4, 2}) {
        const Box all{{0, 0, 0}, {80, 5, 4}};
        const BrickMap map = makeMap(all.hi, {all});
        st::Config cfg;
        cfg.block_edge = edge;
        cfg.materials = {{}, concrete()};
        cfg.anchors = voxelsOf({{{0, 0, 0}, {8, 5, 4}}, {{72, 0, 0}, {80, 5, 4}}});
        const auto r = st::analyze(map, cfg);
        stats(fmt("edge %d", edge).c_str(), r);
        check(r.failure.empty() && r.breaks.empty(), fmt("edge %d solves and holds (max ratio %.6f)", edge, r.max_initial_ratio));
        const auto left = section(r, 0, 0.8, {0.8, 0.25, 0.2});
        const auto right = section(r, 0, 7.2, {7.2, 0.25, 0.2});
        const auto mid = section(r, 0, 4.0, {4.0, 0.25, 0.2});
        const double ml = std::abs(left.moment.z), mr = std::abs(right.moment.z), mm = std::abs(mid.moment.z);
        check(rel(ml, mr) <= 1e-8, fmt("edge %d end moments %.9g and %.9g N m, rel %.2e", edge, ml, mr, rel(ml, mr)));
        end_error.push_back(rel(ml, end_exact));
        mid_error.push_back(rel(mm, mid_exact));
        std::printf("    edge %d: end %.6g (wL^2/12 %.6g, error %.4f%%), midspan %.6g (wL^2/24 %.6g, error %.4f%%), end+mid %.6g vs wL^2/8 %.6g\n",
                    edge, ml, end_exact, 100 * end_error.back(), mm, mid_exact, 100 * mid_error.back(), ml + mm, w * span * span / 8.0);
    }
    check(end_error[0] > end_error[1] && end_error[1] > end_error[2],
          fmt("end moment error decreases strictly 8 > 4 > 2: %.4f%% %.4f%% %.4f%%", 100 * end_error[0], 100 * end_error[1], 100 * end_error[2]));
    check(mid_error[0] > mid_error[1] && mid_error[1] > mid_error[2],
          fmt("midspan error decreases strictly 8 > 4 > 2: %.4f%% %.4f%% %.4f%%", 100 * mid_error[0], 100 * mid_error[1], 100 * mid_error[2]));
    check(end_error[2] <= 0.01 && mid_error[2] <= 0.01, fmt("edge 2 errors at most 1%%: end %.4f%% midspan %.4f%%", 100 * end_error[2], 100 * mid_error[2]));
}

// ---------------------------------------------------------------- B3
void b3() {
    std::printf("B3 column compression, sigma_c 0.2 MPa, 0.4 x 0.4 m, edge 4, H_crit %.4f m\n", 0.2e6 / (kRho * kG));
    for (double height : {8.0, 9.0}) {
        const int nh = static_cast<int>(std::lround(height / kH));
        const Box all{{0, 0, 0}, {4, 4 + nh, 4}};
        const BrickMap map = makeMap(all.hi, {all});
        st::Config cfg;
        cfg.block_edge = 4;
        auto m = concrete();
        m.compressive = 0.2e6;
        cfg.materials = {{}, m};
        cfg.anchors = voxelsOf({{{0, 0, 0}, {4, 4, 4}}});
        const auto r = st::analyze(map, cfg);
        stats(fmt("H=%.1f", height).c_str(), r);
        const auto base = section(r, 1, 0.4, {0.2, 0.4, 0.2});
        const double stress = -base.force.y / base.area, analytic = kRho * kG * height;
        check(rel(stress, analytic) <= 1e-8, fmt("H=%.1f base stress %.9g Pa vs rho g H %.9g, rel %.2e", height, stress, analytic, rel(stress, analytic)));
        check(base.bending < 1e-6 * base.axial, fmt("H=%.1f bending ratio %.3e below 1e-6 of axial %.6f", height, base.bending, base.axial));
        if (height == 8.0) check(r.breaks.empty(), fmt("H=8.0 holds (compression ratio %.6f)", base.compression));
        else {
            const bool ok = !r.breaks.empty() && contains(base.ids, r.breaks.front().interface) && r.breaks.front().mode == st::Mode::Compression;
            check(ok, fmt("H=9.0 fails at the base by compression first (ratio %.6f, mode %s)", base.compression,
                          r.breaks.empty() ? "none" : st::modeName(r.breaks.front().mode)));
        }
    }
}

// ---------------------------------------------------------------- B4
void b4() {
    const double tau = kRho * kG * 0.8;
    std::printf("B4 shear limit, mu = 0, cantilever 0.8 x 0.8 x 0.4 m, edge 8, tau = %.6g Pa\n", tau);
    for (double c : {19e3, 18e3}) {
        const Box all{{0, 0, 0}, {16, 8, 4}};
        const BrickMap map = makeMap(all.hi, {all});
        st::Config cfg;
        cfg.block_edge = 8;
        auto m = concrete();
        m.tensile = m.compressive = 1e12;
        m.cohesion = c;
        cfg.materials = {{}, m};
        cfg.anchors = voxelsOf({{{0, 0, 0}, {8, 8, 4}}});
        const auto r = st::analyze(map, cfg);
        stats(fmt("c=%.0f", c).c_str(), r);
        const auto root = section(r, 0, 0.8, {0.8, 0.4, 0.2});
        check(rel(root.shear, tau / c) <= 1e-8, fmt("c=%.0f shear ratio %.9f vs rho g L / c %.9f, rel %.2e", c, root.shear, tau / c, rel(root.shear, tau / c)));
        if (c == 19e3) check(r.breaks.empty(), "c=19 kPa holds");
        else {
            const bool ok = !r.breaks.empty() && contains(root.ids, r.breaks.front().interface) && r.breaks.front().mode == st::Mode::Shear;
            check(ok, fmt("c=18 kPa fails by shear at the root (mode %s)", r.breaks.empty() ? "none" : st::modeName(r.breaks.front().mode)));
        }
    }
}

// ---------------------------------------------------------------- B5
void b5() {
    const double a = 10.0 * std::numbers::pi / 180.0, height = 0.4, width = 0.4;
    const double tau = kRho * kG * height * std::sin(a);
    const double least = kRho * kG * height * (std::cos(a) - 3.0 * std::sin(a) * height / width);
    std::printf("B5 Mohr-Coulomb, gravity tilted 10 deg, c = 500 Pa; tau %.6g Pa, least corner compression %.6g Pa\n", tau, least);
    for (double mu : {0.0, 0.6}) {
        const Box all{{0, 0, 0}, {4, 8, 4}};
        const BrickMap map = makeMap(all.hi, {all});
        st::Config cfg;
        cfg.block_edge = 4;
        cfg.gravity = {kG * std::sin(a), -kG * std::cos(a), 0.0};
        auto m = concrete();
        m.tensile = m.compressive = 1e12;
        m.cohesion = 500.0;
        m.friction = mu;
        cfg.materials = {{}, m};
        cfg.anchors = voxelsOf({{{0, 0, 0}, {4, 4, 4}}});
        const auto r = st::analyze(map, cfg);
        stats(fmt("mu=%.1f", mu).c_str(), r);
        const auto base = section(r, 1, 0.4, {0.2, 0.4, 0.2});
        const double inertia = std::pow(width, 4) / 12.0;
        const double extreme = base.force.y / base.area + std::abs(base.moment.z) * (width / 2) / inertia;
        check(extreme < 0.0, fmt("mu=%.1f whole base in compression (least compressed corner %.6g Pa vs analytic %.6g)", mu, extreme, -least));
        const double expected = tau / (500.0 + mu * least);
        check(rel(base.shear, expected) <= 1e-8, fmt("mu=%.1f corner shear utilization %.9f vs %.9f, rel %.2e", mu, base.shear, expected, rel(base.shear, expected)));
        if (mu == 0.0) check(!r.breaks.empty() && r.breaks.front().mode == st::Mode::Shear, "mu=0 fails by shear");
        else check(r.breaks.empty(), fmt("mu=0.6 holds (utilization %.4f)", base.shear));
    }
}

// ---------------------------------------------------------------- F1
st::Report frame(bool undercut) {
    std::vector<Box> solids;
    for (int x : {0, 40, 80}) {
        solids.push_back({{x, 0, 0}, {x + 4, 36, 4}});  // footing and lower column
        solids.push_back({{x, 40, 0}, {x + 4, 72, 4}}); // upper column
    }
    solids.push_back({{0, 36, 0}, {84, 40, 4}}); // floor beam
    solids.push_back({{0, 72, 0}, {84, 76, 4}}); // roof beam
    std::vector<Box> holes;
    if (undercut) holes.push_back({{0, 4, 0}, {4, 20, 4}});
    const BrickMap map = makeMap({84, 76, 4}, solids, holes);
    st::Config cfg;
    cfg.block_edge = 4;
    cfg.materials = {{}, concrete()};
    cfg.anchors = voxelsOf({{{0, 0, 0}, {4, 4, 4}}, {{40, 0, 0}, {44, 4, 4}}, {{80, 0, 0}, {84, 4, 4}}});
    return st::analyze(map, cfg);
}

int middleBase(const st::Report& r) {
    for (std::size_t i = 0; i < r.interfaces.size(); ++i) {
        const auto& in = r.interfaces[i];
        if (in.axis == 1 && near(in.plane, 0.4) && in.centroid.x > 4.0 && in.centroid.x < 4.4) return static_cast<int>(i);
    }
    return -1;
}

void f1() {
    std::printf("F1 two-story frame, concrete, edge 4\n");
    const auto intact = frame(false);
    stats("intact", intact);
    check(intact.failure.empty() && intact.breaks.empty() && intact.max_initial_ratio < 1.0,
          fmt("intact frame holds (max ratio %.6f)", intact.max_initial_ratio));
    const auto cut = frame(true);
    stats("undercut", cut);
    check(cut.failure.empty(), "undercut solves");
    const int mi = middleBase(intact), mc = middleBase(cut);
    const double ni = intact.interfaces[static_cast<std::size_t>(mi)].initial_normal;
    const double nc = cut.interfaces[static_cast<std::size_t>(mc)].initial_normal;
    check(mi >= 0 && mc >= 0 && nc < ni, fmt("middle column base compression rises %.6g -> %.6g N", -ni, -nc));
    std::printf("    undercut max ratio before any break %.6f\n", cut.max_initial_ratio);
    for (std::size_t k = 0; k < cut.breaks.size(); ++k) {
        const auto& b = cut.breaks[k];
        const auto& in = cut.interfaces[static_cast<std::size_t>(b.interface)];
        std::printf("    break %zu: interface %d axis %d plane %.2f centroid (%.2f, %.2f, %.2f) %s ratio %.6f\n", k + 1, b.interface, in.axis,
                    in.plane, in.centroid.x, in.centroid.y, in.centroid.z, st::modeName(b.mode), b.ratio);
    }
    bool first_ok = false;
    if (!cut.breaks.empty()) {
        const auto& in = cut.interfaces[static_cast<std::size_t>(cut.breaks.front().interface)];
        const bool in_beam = (in.centroid.y > 3.6 && in.centroid.y < 4.0) || (in.centroid.y > 7.2 && in.centroid.y < 7.6);
        first_ok = in.axis == 0 && in_beam && in.plane >= 3.6 - 1e-9 && in.plane <= 4.0 + 1e-9;
    }
    check(first_ok, "first break is a left-span beam interface with its plane at x in [3.6, 4.0]");
    double mass = 0.0, detached_mass = 0.0;
    Vec3 first{};
    std::set<std::tuple<int, int, int>> gone;
    for (const auto& d : cut.detached) {
        detached_mass += d.mass;
        first += d.centroid * d.mass;
        for (const IVec3 v : d.voxels) gone.insert({v.x, v.y, v.z});
        std::printf("    detached piece after break %d: %zu voxels, %.1f kg, centroid (%.3f, %.3f)\n", d.round, d.voxels.size(), d.mass, d.centroid.x,
                    d.centroid.y);
    }
    for (const auto& n : cut.nodes) mass += n.mass;
    const double cx = detached_mass > 0.0 ? first.x / detached_mass : 1e9;
    check(detached_mass > 0.0 && cx < 4.0, fmt("detached centroid x %.4f m < 4.0", cx));
    int missing = 0, total_left = 0;
    for (int z = 0; z < 4; ++z)
        for (int y = 20; y < 76; ++y)
            for (int x = 0; x < 36; ++x) {
                const bool solid = (x < 4 && (y < 36 || (y >= 40 && y < 72))) || (y >= 36 && y < 40) || (y >= 72);
                if (!solid) continue;
                ++total_left;
                if (!gone.count({x, y, z})) ++missing;
            }
    check(missing == 0, fmt("every voxel left of x = 3.6 above y = 2.0 is detached (%d of %d missing)", missing, total_left));
    check(mass - detached_mass >= 0.5 * mass, fmt("remainder keeps %.1f of %.1f kg (%.1f%%)", mass - detached_mass, mass, 100 * (mass - detached_mass) / mass));
    check(cut.max_final_ratio <= 1.0, fmt("every remaining interface ratio <= 1 (max %.6f)", cut.max_final_ratio));
    const auto again = frame(true);
    check(again.hash() == cut.hash(), fmt("two runs identical hashes %016llx %016llx", static_cast<unsigned long long>(cut.hash()),
                                          static_cast<unsigned long long>(again.hash())));
}

} // namespace

int main() {
    try {
        b1();
        b2();
        b3();
        b4();
        b5();
        f1();
    } catch (const std::exception& e) {
        std::printf("FAIL structure: exception %s\n", e.what());
        return 1;
    }
    if (failures) {
        std::printf("FAIL structure: %d criteria failed\n", failures);
        return 1;
    }
    std::printf("PASS structure: B1-B5 analytic cases and F1 frame undercut per docs/gate2-structure-protocol.md\n");
    return 0;
}
