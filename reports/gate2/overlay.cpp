// Stress overlay (diagnostic, not a gate): front view of the F1 frame,
// intact and undercut. Each occupied voxel takes the first-solve governing
// utilization of the node of its block (the maximum if a block holds more
// than one node). Interfaces that broke are drawn black; detached voxels are
// hatched. Writes a binary PPM to the path in argv[1].
#include "voxics/structure.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <tuple>
#include <vector>

using namespace voxics;
namespace st = voxics::structure;

namespace {
constexpr int kScale = 6, kGap = 24;
struct Rgb { unsigned char r, g, b; };
Rgb ramp(double u) {
    // 0 blue, 0.5 green, 1 red; above 1 magenta.
    if (u > 1.0) return {200, 0, 200};
    const double t = std::clamp(u, 0.0, 1.0);
    if (t < 0.5) { const double s = t / 0.5; return {0, static_cast<unsigned char>(80 + 150 * s), static_cast<unsigned char>(220 * (1 - s))}; }
    const double s = (t - 0.5) / 0.5;
    return {static_cast<unsigned char>(230 * s), static_cast<unsigned char>(230 * (1 - s)), 0};
}
BrickMap frameMap(bool undercut) {
    BrickMap map({84, 76, 4}, 0.1, {{0.0}, {2400.0}});
    auto box = [&](int x0, int y0, int x1, int y1, int v) {
        for (int z = 0; z < 4; ++z) for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) map.setVoxel(x, y, z, v);
    };
    for (int x : {0, 40, 80}) { box(x, 0, x + 4, 36, 1); box(x, 40, x + 4, 72, 1); }
    box(0, 36, 84, 40, 1); box(0, 72, 84, 76, 1);
    if (undercut) box(0, 4, 4, 20, 0);
    return map;
}
st::Config config() {
    st::Config cfg;
    cfg.block_edge = 4;
    cfg.materials = {{}, st::StructuralMaterial{}};
    for (int x0 : {0, 40, 80}) for (int z = 0; z < 4; ++z) for (int y = 0; y < 4; ++y) for (int x = x0; x < x0 + 4; ++x) cfg.anchors.push_back({x, y, z});
    return cfg;
}
void draw(std::vector<Rgb>& img, int width, int ox, const BrickMap& map, const st::Report& r) {
    const int e = 4;
    std::map<std::tuple<int, int, int>, double> blockRatio;
    std::map<std::tuple<int, int, int>, bool> blockDetached;
    for (const auto& n : r.nodes) {
        auto k = std::make_tuple(n.block.x, n.block.y, n.block.z);
        blockRatio[k] = std::max(blockRatio[k], n.initial.governing);
        blockDetached[k] = blockDetached[k] || n.detached_component >= 0;
    }
    const IVec3 d = map.dimensions();
    for (int y = 0; y < d.y; ++y)
        for (int x = 0; x < d.x; ++x) {
            bool any = false;
            for (int z = 0; z < d.z; ++z) any = any || map.occupied(x, y, z);
            if (!any) continue;
            auto k = std::make_tuple(x / e, y / e, 0);
            const Rgb c = ramp(blockRatio[k]);
            const bool hatch = blockDetached[k];
            for (int py = 0; py < kScale; ++py)
                for (int px = 0; px < kScale; ++px) {
                    const int X = ox + x * kScale + px, Y = (d.y - 1 - y) * kScale + py;
                    const bool stripe = hatch && ((X + Y) % 6 < 2);
                    img[static_cast<std::size_t>(Y * width + X)] = stripe ? Rgb{255, 255, 255} : c;
                }
        }
    for (const auto& in : r.interfaces) {
        if (!in.broken || in.axis != 0) continue;
        const int x = static_cast<int>(std::lround(in.plane / 0.1));
        const int y0 = static_cast<int>(std::lround(in.lo.y / 0.1 - 0.5)), y1 = static_cast<int>(std::lround(in.hi.y / 0.1 - 0.5));
        for (int y = y0; y <= y1; ++y)
            for (int py = 0; py < kScale; ++py)
                for (int px = -3; px <= 2; ++px)
                    img[static_cast<std::size_t>(((d.y - 1 - y) * kScale + py) * width + ox + x * kScale + px)] = {0, 0, 0};
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) { std::fprintf(stderr, "usage: overlay out.ppm\n"); return 2; }
    const auto intactMap = frameMap(false), cutMap = frameMap(true);
    const auto intact = st::analyze(intactMap, config()), cut = st::analyze(cutMap, config());
    const int panel = 84 * kScale, width = 2 * panel + kGap, height = 76 * kScale;
    std::vector<Rgb> img(static_cast<std::size_t>(width * height), Rgb{245, 245, 245});
    draw(img, width, 0, intactMap, intact);
    draw(img, width, panel + kGap, cutMap, cut);
    std::FILE* f = std::fopen(argv[1], "wb");
    std::fprintf(f, "P6\n%d %d\n255\n", width, height);
    std::fwrite(img.data(), 3, img.size(), f);
    std::fclose(f);
    std::printf("intact max initial ratio %.4f, breaks %zu; undercut max initial ratio %.4f, breaks %zu, detached %zu\n",
                intact.max_initial_ratio, intact.breaks.size(), cut.max_initial_ratio, cut.breaks.size(), cut.detached.size());
}
