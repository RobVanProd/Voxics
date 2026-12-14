// Diagnostic for the failed B1 "edge 4" control (docs/gate2-structure-result.md).
// Not a protocol criterion. Hypothesis: the deviation exists only when block
// boundaries split the beam section into several node layers, which slip
// against each other through finite shear springs. Falsified if an aligned
// one-node section deviates, or if a stiffer inter-layer shear (nu -> -1)
// does not move a split section toward the Navier value.
#include "voxics/structure.hpp"

#include <cmath>
#include <cstdio>

using namespace voxics;
namespace st = voxics::structure;

int main() {
    const double rho = 2400.0, g = 9.81, length = 15.0;
    struct Case { int edge, nh; double poisson; };
    const Case cases[] = {{8, 5, 0.2}, {4, 5, 0.2}, {4, 5, -0.9}, {4, 5, -0.99}, {2, 5, 0.2}, {4, 4, 0.2}, {8, 8, 0.2}, {4, 8, 0.2}, {2, 4, 0.2}};
    std::printf("edge h_vox nu layers from_root_m ratio navier rel\n");
    for (const Case c : cases) {
        const int nl = 150, root = 8, nb = 4;
        BrickMap map({root + nl, c.nh, nb}, 0.1, {{0.0}, {rho}});
        for (int z = 0; z < nb; ++z)
            for (int y = 0; y < c.nh; ++y)
                for (int x = 0; x < root + nl; ++x) map.setVoxel(x, y, z, 1);
        st::Config cfg;
        cfg.block_edge = c.edge;
        st::StructuralMaterial m;
        m.poisson = c.poisson;
        cfg.materials = {{}, m};
        for (int z = 0; z < nb; ++z)
            for (int y = 0; y < c.nh; ++y)
                for (int x = 0; x < root; ++x) cfg.anchors.push_back({x, y, z});
        cfg.max_breaks = 0;
        const auto r = st::analyze(map, cfg);
        const double h = c.nh * 0.1;
        const int layers = (c.nh + c.edge - 1) / c.edge;
        // The root (0.8 m) and interior planes 3.2 m and 7.2 m from the root.
        for (double from_root : {0.0, 3.2, 7.2}) {
            double ratio = 0.0;
            for (const auto& in : r.interfaces)
                if (in.axis == 0 && std::abs(in.plane - 0.8 - from_root) < 1e-9 && in.initial.mode == st::Mode::Tension)
                    ratio = std::max(ratio, in.initial.governing);
            const double arm = length - from_root, navier = 3.0 * rho * g * arm * arm / (h * 3.0e6);
            std::printf("%d %d %.2f %d %.1f %.9f %.9f %.3e%s\n", c.edge, c.nh, c.poisson, layers, from_root, ratio, navier,
                        std::abs(ratio - navier) / navier, r.failure.empty() ? "" : " solve failure");
        }
    }
}
