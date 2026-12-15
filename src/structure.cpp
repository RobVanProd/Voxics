#include "voxics/structure.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>

namespace voxics::structure {
namespace {

using Clock = std::chrono::steady_clock;
double elapsedMs(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

using Mat6 = std::array<double, 36>;

constexpr Mat3 skew(Vec3 r) { return {{0.0, -r.z, r.y, r.z, 0.0, -r.x, -r.y, r.x, 0.0}}; }

Vec3 axisVector(int axis) {
    Vec3 e{};
    e[static_cast<std::size_t>(axis)] = 1.0;
    return e;
}

// Rigid transfer from a node's centroid to point p: motion at p of the dofs
// (u, theta) is u + theta x (p - c) = u - skew(p - c) theta.
Mat6 transfer(Vec3 p, Vec3 c) {
    Mat6 t{};
    const Mat3 s = skew(p - c);
    for (int i = 0; i < 6; ++i) t[static_cast<std::size_t>(7 * i)] = 1.0;
    for (int r = 0; r < 3; ++r)
        for (int col = 0; col < 3; ++col)
            t[static_cast<std::size_t>(6 * r + 3 + col)] = -s(static_cast<std::size_t>(r), static_cast<std::size_t>(col));
    return t;
}

Mat6 multiply(const Mat6& a, const Mat6& b) {
    Mat6 out{};
    for (int r = 0; r < 6; ++r)
        for (int k = 0; k < 6; ++k) {
            const double v = a[static_cast<std::size_t>(6 * r + k)];
            if (v == 0.0) continue;
            for (int c = 0; c < 6; ++c) out[static_cast<std::size_t>(6 * r + c)] += v * b[static_cast<std::size_t>(6 * k + c)];
        }
    return out;
}

Mat6 transposeMultiply(const Mat6& a, const Mat6& b) { // a^T b
    Mat6 out{};
    for (int k = 0; k < 6; ++k)
        for (int r = 0; r < 6; ++r) {
            const double v = a[static_cast<std::size_t>(6 * k + r)];
            if (v == 0.0) continue;
            for (int c = 0; c < 6; ++c) out[static_cast<std::size_t>(6 * r + c)] += v * b[static_cast<std::size_t>(6 * k + c)];
        }
    return out;
}

std::array<double, 6> times(const Mat6& m, const std::array<double, 6>& x) {
    std::array<double, 6> y{};
    for (int r = 0; r < 6; ++r)
        for (int c = 0; c < 6; ++c) y[static_cast<std::size_t>(r)] += m[static_cast<std::size_t>(6 * r + c)] * x[static_cast<std::size_t>(c)];
    return y;
}

struct Face {
    Vec3 center{};
    std::size_t ma{}, mb{};    // structural material ids on the a and b sides
    double normal_stiffness{}; // Pa/m: traction per unit opening
    double shear_stiffness{};
    double tensile{}, compressive{}, cohesion{}, friction{};
};

struct Link {
    std::vector<Face> faces;
    Mat6 stiffness{}; // about the interface centroid, world axes
    double tensile{}, compressive{};
};

struct Problem {
    const BrickMap& map;
    const Config& config;
    double h{};
    IVec3 dims{};
    std::vector<int> label;
    std::vector<Link> links;
    Report report;

    std::size_t index(IVec3 p) const {
        return static_cast<std::size_t>(p.x) +
               static_cast<std::size_t>(dims.x) * (static_cast<std::size_t>(p.y) + static_cast<std::size_t>(dims.y) * static_cast<std::size_t>(p.z));
    }
    const StructuralMaterial& material(std::uint16_t packed) const {
        const std::size_t id = packed & BrickMap::material_mask;
        if (id == 0 || id >= config.materials.size())
            throw std::invalid_argument("structure: no structural material for BrickMap material " + std::to_string(id));
        return config.materials[id];
    }
};

void validate(const BrickMap& map, const Config& config) {
    if (config.block_edge != 2 && config.block_edge != 4 && config.block_edge != 8)
        throw std::invalid_argument("structure: block_edge must be 2, 4 or 8");
    if (!finite(config.gravity)) throw std::invalid_argument("structure: gravity must be finite");
    for (std::size_t i = 1; i < config.materials.size(); ++i) {
        const auto& m = config.materials[i];
        if (!(m.youngs > 0.0) || !(m.poisson > -1.0 && m.poisson < 0.5) || !(m.tensile > 0.0) ||
            !(m.compressive > 0.0) || !(m.cohesion > 0.0) || !(m.friction >= 0.0))
            throw std::invalid_argument("structure: invalid structural material " + std::to_string(i));
    }
    for (IVec3 a : config.anchors)
        if (!map.inBounds(a) || !map.occupied(a)) throw std::invalid_argument("structure: anchor is not an occupied voxel");
}

// Nodes: 6-connected components inside each macro-block, scanned x fastest.
void buildNodes(Problem& pb) {
    const int edge = pb.config.block_edge;
    const IVec3 d = pb.dims;
    pb.label.assign(static_cast<std::size_t>(d.x) * static_cast<std::size_t>(d.y) * static_cast<std::size_t>(d.z), -1);
    const double cell = pb.h * pb.h * pb.h;
    std::vector<IVec3> queue;
    const IVec3 steps[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (int bz = 0; bz * edge < d.z; ++bz)
        for (int by = 0; by * edge < d.y; ++by)
            for (int bx = 0; bx * edge < d.x; ++bx) {
                const IVec3 lo{bx * edge, by * edge, bz * edge};
                const IVec3 hi{std::min(d.x, lo.x + edge), std::min(d.y, lo.y + edge), std::min(d.z, lo.z + edge)};
                for (int z = lo.z; z < hi.z; ++z)
                    for (int y = lo.y; y < hi.y; ++y)
                        for (int x = lo.x; x < hi.x; ++x) {
                            const IVec3 seed{x, y, z};
                            if (!pb.map.occupied(seed) || pb.label[pb.index(seed)] >= 0) continue;
                            const int id = static_cast<int>(pb.report.nodes.size());
                            Node node;
                            node.block = {bx, by, bz};
                            Vec3 first{};
                            queue.assign(1, seed);
                            pb.label[pb.index(seed)] = id;
                            for (std::size_t q = 0; q < queue.size(); ++q) {
                                const IVec3 p = queue[q];
                                const std::uint16_t packed = pb.map.voxel(p);
                                const double m = pb.map.material(packed & BrickMap::material_mask).density * cell;
                                const Vec3 c{(p.x + 0.5) * pb.h, (p.y + 0.5) * pb.h, (p.z + 0.5) * pb.h};
                                node.mass += m;
                                first += c * m;
                                ++node.voxels;
                                (void)pb.material(packed);
                                for (const IVec3 s : steps) {
                                    const IVec3 n = p + s;
                                    if (n.x < lo.x || n.y < lo.y || n.z < lo.z || n.x >= hi.x || n.y >= hi.y || n.z >= hi.z) continue;
                                    if (!pb.map.occupied(n) || pb.label[pb.index(n)] >= 0) continue;
                                    pb.label[pb.index(n)] = id;
                                    queue.push_back(n);
                                }
                            }
                            if (!(node.mass > 0.0)) throw std::invalid_argument("structure: a component has no mass");
                            node.centroid = first / node.mass;
                            pb.report.nodes.push_back(node);
                        }
            }
    for (IVec3 a : pb.config.anchors) pb.report.nodes[static_cast<std::size_t>(pb.label[pb.index(a)])].anchored = true;
}

void buildInterfaces(Problem& pb) {
    std::map<std::pair<int, int>, int> lookup;
    const IVec3 d = pb.dims;
    for (int z = 0; z < d.z; ++z)
        for (int y = 0; y < d.y; ++y)
            for (int x = 0; x < d.x; ++x) {
                const IVec3 p{x, y, z};
                const int a = pb.label[pb.index(p)];
                if (a < 0) continue;
                for (int axis = 0; axis < 3; ++axis) {
                    IVec3 q = p;
                    q[static_cast<std::size_t>(axis)] += 1;
                    if (q[static_cast<std::size_t>(axis)] >= d[static_cast<std::size_t>(axis)]) continue;
                    const int b = pb.label[pb.index(q)];
                    if (b < 0 || b == a) continue;
                    if (lookup.count({b, a})) throw std::logic_error("structure: interface with two orientations");
                    auto [it, fresh] = lookup.try_emplace({a, b}, static_cast<int>(pb.report.interfaces.size()));
                    if (fresh) {
                        Interface in;
                        in.a = a;
                        in.b = b;
                        in.axis = axis;
                        in.plane = q[static_cast<std::size_t>(axis)] * pb.h;
                        pb.report.interfaces.push_back(in);
                        pb.links.emplace_back();
                    }
                    auto& in = pb.report.interfaces[static_cast<std::size_t>(it->second)];
                    if (in.axis != axis) throw std::logic_error("structure: interface with two normals");
                    Face f;
                    f.center = Vec3{(x + 0.5) * pb.h, (y + 0.5) * pb.h, (z + 0.5) * pb.h} + axisVector(axis) * (0.5 * pb.h);
                    const auto& ma = pb.material(pb.map.voxel(p));
                    const auto& mb = pb.material(pb.map.voxel(q));
                    f.ma = pb.map.voxel(p) & BrickMap::material_mask;
                    f.mb = pb.map.voxel(q) & BrickMap::material_mask;
                    f.tensile = std::min(ma.tensile, mb.tensile);
                    f.compressive = std::min(ma.compressive, mb.compressive);
                    f.cohesion = std::min(ma.cohesion, mb.cohesion);
                    f.friction = std::min(ma.friction, mb.friction);
                    pb.links[static_cast<std::size_t>(it->second)].faces.push_back(f);
                }
            }
    // Second pass: geometry, distances and exact face integrals.
    const double area = pb.h * pb.h;
    const double gauss = pb.h / (2.0 * std::sqrt(3.0));
    for (std::size_t i = 0; i < pb.report.interfaces.size(); ++i) {
        auto& in = pb.report.interfaces[i];
        auto& link = pb.links[i];
        in.faces = static_cast<std::uint32_t>(link.faces.size());
        in.area = area * static_cast<double>(link.faces.size());
        Vec3 sum{};
        in.lo = link.faces.front().center;
        in.hi = in.lo;
        link.tensile = link.compressive = std::numeric_limits<double>::infinity();
        for (const auto& f : link.faces) {
            sum += f.center;
            in.lo = min(in.lo, f.center);
            in.hi = max(in.hi, f.center);
            link.tensile = std::min(link.tensile, f.tensile);
            link.compressive = std::min(link.compressive, f.compressive);
        }
        in.centroid = sum / static_cast<double>(link.faces.size());
        const auto& na = pb.report.nodes[static_cast<std::size_t>(in.a)];
        const auto& nb = pb.report.nodes[static_cast<std::size_t>(in.b)];
        const std::size_t ax = static_cast<std::size_t>(in.axis);
        const double da = na.anchored ? 0.0 : in.plane - na.centroid[ax];
        const double db = nb.anchored ? 0.0 : nb.centroid[ax] - in.plane;
        if (da < 0.0 || db < 0.0) throw std::logic_error("structure: node centroid on the wrong side of its interface");
        if (na.anchored && nb.anchored) continue; // carries nothing; never assembled
        const Vec3 n = axisVector(in.axis);
        const Vec3 u = axisVector((in.axis + 1) % 3), v = axisVector((in.axis + 2) % 3);
        const Mat3 nn = outer(n, n), tt = Mat3::identity() - nn;
        for (auto& f : link.faces) {
            const auto& ma = pb.config.materials[f.ma];
            const auto& mb = pb.config.materials[f.mb];
            const double ea = ma.youngs, eb = mb.youngs;
            const double ga = ea / (2.0 * (1.0 + ma.poisson)), gb = eb / (2.0 * (1.0 + mb.poisson));
            const double compliance_n = da / ea + db / eb, compliance_t = da / ga + db / gb;
            f.normal_stiffness = 1.0 / compliance_n;
            f.shear_stiffness = 1.0 / compliance_t;
            const Mat3 dm = nn * f.normal_stiffness + tt * f.shear_stiffness;
            for (int su = -1; su <= 1; su += 2)
                for (int sv = -1; sv <= 1; sv += 2) {
                    const Vec3 r = f.center + u * (su * gauss) + v * (sv * gauss) - in.centroid;
                    const Mat3 s = skew(r);
                    const Mat3 ds = dm * s, sd = s * dm, sds = s * dm * s;
                    const double w = 0.25 * area;
                    for (std::size_t row = 0; row < 3; ++row)
                        for (std::size_t col = 0; col < 3; ++col) {
                            link.stiffness[6 * row + col] += w * dm(row, col);
                            link.stiffness[6 * row + col + 3] -= w * ds(row, col);
                            link.stiffness[6 * (row + 3) + col] += w * sd(row, col);
                            link.stiffness[6 * (row + 3) + col + 3] -= w * sds(row, col);
                        }
                }
        }
    }
}

// Connectivity from anchors through intact interfaces.
std::vector<char> attachment(const Report& r, const std::vector<std::vector<int>>& incident) {
    std::vector<char> seen(r.nodes.size(), 0);
    std::vector<int> queue;
    for (std::size_t i = 0; i < r.nodes.size(); ++i)
        if (r.nodes[i].anchored) {
            seen[i] = 1;
            queue.push_back(static_cast<int>(i));
        }
    for (std::size_t q = 0; q < queue.size(); ++q)
        for (int e : incident[static_cast<std::size_t>(queue[q])]) {
            const auto& in = r.interfaces[static_cast<std::size_t>(e)];
            if (in.broken) continue;
            const int other = in.a == queue[q] ? in.b : in.a;
            if (!seen[static_cast<std::size_t>(other)]) {
                seen[static_cast<std::size_t>(other)] = 1;
                queue.push_back(other);
            }
        }
    return seen;
}

void recordDetached(Problem& pb, const std::vector<std::vector<int>>& incident, const std::vector<char>& before,
                    const std::vector<char>& now, int round) {
    auto& r = pb.report;
    std::vector<char> claimed(r.nodes.size(), 0);
    for (std::size_t seed = 0; seed < r.nodes.size(); ++seed) {
        if (!before[seed] || now[seed] || claimed[seed]) continue;
        Detached piece;
        piece.round = round;
        std::vector<int> queue{static_cast<int>(seed)};
        claimed[seed] = 1;
        for (std::size_t q = 0; q < queue.size(); ++q)
            for (int e : incident[static_cast<std::size_t>(queue[q])]) {
                const auto& in = r.interfaces[static_cast<std::size_t>(e)];
                if (in.broken) continue;
                const int other = in.a == queue[q] ? in.b : in.a;
                if (before[static_cast<std::size_t>(other)] && !now[static_cast<std::size_t>(other)] && !claimed[static_cast<std::size_t>(other)]) {
                    claimed[static_cast<std::size_t>(other)] = 1;
                    queue.push_back(other);
                }
            }
        std::sort(queue.begin(), queue.end());
        const int component = static_cast<int>(r.detached.size());
        Vec3 first{};
        for (int id : queue) {
            auto& node = r.nodes[static_cast<std::size_t>(id)];
            node.detached_component = component;
            piece.mass += node.mass;
            first += node.centroid * node.mass;
        }
        piece.centroid = first / piece.mass;
        piece.nodes = queue;
        const IVec3 d = pb.dims;
        for (int z = 0; z < d.z; ++z)
            for (int y = 0; y < d.y; ++y)
                for (int x = 0; x < d.x; ++x) {
                    const int l = pb.label[pb.index({x, y, z})];
                    if (l >= 0 && r.nodes[static_cast<std::size_t>(l)].detached_component == component) piece.voxels.push_back({x, y, z});
                }
        r.detached.push_back(std::move(piece));
    }
}

// Reverse Cuthill-McKee over the free attached nodes.
std::vector<int> reverseCuthillMcKee(const std::vector<int>& free_nodes, const std::vector<std::vector<int>>& adjacency) {
    const std::size_t n = free_nodes.size();
    std::vector<int> order;
    order.reserve(n);
    std::vector<char> seen(n, 0);
    std::vector<int> by_degree(n);
    for (std::size_t i = 0; i < n; ++i) by_degree[i] = static_cast<int>(i);
    auto degree = [&](int i) { return adjacency[static_cast<std::size_t>(i)].size(); };
    std::stable_sort(by_degree.begin(), by_degree.end(), [&](int a, int b) { return degree(a) < degree(b); });
    std::vector<int> neighbours;
    for (int start : by_degree) {
        if (seen[static_cast<std::size_t>(start)]) continue;
        std::size_t head = order.size();
        order.push_back(start);
        seen[static_cast<std::size_t>(start)] = 1;
        for (; head < order.size(); ++head) {
            neighbours.clear();
            for (int m : adjacency[static_cast<std::size_t>(order[head])])
                if (!seen[static_cast<std::size_t>(m)]) neighbours.push_back(m);
            std::sort(neighbours.begin(), neighbours.end(), [&](int a, int b) {
                return degree(a) != degree(b) ? degree(a) < degree(b) : a < b;
            });
            for (int m : neighbours) {
                if (seen[static_cast<std::size_t>(m)]) continue;
                seen[static_cast<std::size_t>(m)] = 1;
                order.push_back(m);
            }
        }
    }
    std::reverse(order.begin(), order.end());
    return order;
}

struct Envelope {
    std::vector<std::size_t> first, offset;
    std::vector<double> value;
    double& at(std::size_t r, std::size_t c) { return value[offset[r] + (c - first[r])]; }
    double at(std::size_t r, std::size_t c) const { return value[offset[r] + (c - first[r])]; }
};

// One linear solve over the attached free nodes; fills interface resultants.
bool solveRound(Problem& pb, const std::vector<char>& attached, std::vector<std::array<double, 6>>& motion) {
    auto& r = pb.report;
    const std::size_t nodes = r.nodes.size();
    std::vector<int> slot(nodes, -1), free_nodes;
    for (std::size_t i = 0; i < nodes; ++i)
        if (attached[i] && !r.nodes[i].anchored) {
            slot[i] = static_cast<int>(free_nodes.size());
            free_nodes.push_back(static_cast<int>(i));
        }
    motion.assign(nodes, {});
    const std::size_t n = free_nodes.size();
    auto active = [&](const Interface& in) {
        return !in.broken && attached[static_cast<std::size_t>(in.a)] && attached[static_cast<std::size_t>(in.b)] &&
               !(r.nodes[static_cast<std::size_t>(in.a)].anchored && r.nodes[static_cast<std::size_t>(in.b)].anchored);
    };
    if (n > 0) {
        std::vector<std::vector<int>> adjacency(n);
        for (const auto& in : r.interfaces) {
            if (!active(in)) continue;
            const int sa = slot[static_cast<std::size_t>(in.a)], sb = slot[static_cast<std::size_t>(in.b)];
            if (sa >= 0 && sb >= 0) {
                adjacency[static_cast<std::size_t>(sa)].push_back(sb);
                adjacency[static_cast<std::size_t>(sb)].push_back(sa);
            }
        }
        const std::vector<int> order = reverseCuthillMcKee(free_nodes, adjacency);
        std::vector<int> position(n);
        for (std::size_t k = 0; k < n; ++k) position[static_cast<std::size_t>(order[k])] = static_cast<int>(k);
        // Lower block lists by permuted row.
        std::vector<std::vector<std::pair<int, Mat6>>> lower(n);
        auto add = [&](int row, int col, const Mat6& block) {
            auto& list = lower[static_cast<std::size_t>(row)];
            for (auto& [c, b] : list)
                if (c == col) {
                    for (std::size_t k = 0; k < 36; ++k) b[k] += block[k];
                    return;
                }
            list.emplace_back(col, block);
        };
        for (std::size_t i = 0; i < r.interfaces.size(); ++i) {
            const auto& in = r.interfaces[i];
            if (!active(in)) continue;
            const auto& k = pb.links[i].stiffness;
            const int sa = slot[static_cast<std::size_t>(in.a)], sb = slot[static_cast<std::size_t>(in.b)];
            const Mat6 ta = transfer(in.centroid, r.nodes[static_cast<std::size_t>(in.a)].centroid);
            const Mat6 tb = transfer(in.centroid, r.nodes[static_cast<std::size_t>(in.b)].centroid);
            if (sa >= 0) add(position[static_cast<std::size_t>(sa)], position[static_cast<std::size_t>(sa)], transposeMultiply(ta, multiply(k, ta)));
            if (sb >= 0) add(position[static_cast<std::size_t>(sb)], position[static_cast<std::size_t>(sb)], transposeMultiply(tb, multiply(k, tb)));
            if (sa >= 0 && sb >= 0) {
                const int pa = position[static_cast<std::size_t>(sa)], pbos = position[static_cast<std::size_t>(sb)];
                Mat6 cross = transposeMultiply(ta, multiply(k, tb)); // K_ab = -Ta^T K Tb
                for (double& v : cross) v = -v;
                if (pa > pbos) add(pa, pbos, cross);
                else {
                    Mat6 t{};
                    for (int a = 0; a < 6; ++a)
                        for (int b = 0; b < 6; ++b) t[static_cast<std::size_t>(6 * a + b)] = cross[static_cast<std::size_t>(6 * b + a)];
                    add(pbos, pa, t);
                }
            }
        }
        for (auto& list : lower) std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        const std::size_t dof = 6 * n;
        Envelope env;
        env.first.resize(dof);
        env.offset.resize(dof + 1);
        for (std::size_t row = 0; row < n; ++row) {
            const std::size_t lowest = static_cast<std::size_t>(lower[row].front().first);
            for (int k = 0; k < 6; ++k) env.first[6 * row + static_cast<std::size_t>(k)] = 6 * lowest;
        }
        env.offset[0] = 0;
        for (std::size_t i = 0; i < dof; ++i) env.offset[i + 1] = env.offset[i] + (i - env.first[i] + 1);
        env.value.assign(env.offset[dof], 0.0);
        for (std::size_t row = 0; row < n; ++row)
            for (const auto& [col, block] : lower[row])
                for (std::size_t a = 0; a < 6; ++a)
                    for (std::size_t b = 0; b < 6; ++b) {
                        const std::size_t gr = 6 * row + a, gc = 6 * static_cast<std::size_t>(col) + b;
                        if (gc <= gr) env.at(gr, gc) += block[6 * a + b];
                    }
        if (r.rounds == 0) {
            r.dofs = dof;
            r.envelope = env.value.size();
        }
        std::vector<double> load(dof, 0.0);
        for (std::size_t k = 0; k < n; ++k) {
            const auto& node = r.nodes[static_cast<std::size_t>(free_nodes[k])];
            const std::size_t row = 6 * static_cast<std::size_t>(position[k]);
            for (std::size_t a = 0; a < 3; ++a) load[row + a] = node.mass * pb.config.gravity[a];
        }
        const Envelope original = env;
        for (std::size_t i = 0; i < dof; ++i) {
            const std::size_t fi = env.first[i];
            for (std::size_t j = fi; j <= i; ++j) {
                const std::size_t k0 = std::max(fi, env.first[j]);
                double s = env.at(i, j);
                const double* li = &env.value[env.offset[i] + (k0 - fi)];
                const double* lj = &env.value[env.offset[j] + (k0 - env.first[j])];
                for (std::size_t k = 0; k < j - k0; ++k) s -= li[k] * lj[k];
                if (j < i) env.at(i, j) = s / env.at(j, j);
                else {
                    if (!(s > 0.0) || !std::isfinite(s)) {
                        r.failure = "structure: stiffness matrix is not positive definite at dof " + std::to_string(i);
                        return false;
                    }
                    env.at(i, i) = std::sqrt(s);
                }
            }
        }
        std::vector<double> x = load;
        for (std::size_t i = 0; i < dof; ++i) {
            double s = x[i];
            for (std::size_t k = env.first[i]; k < i; ++k) s -= env.at(i, k) * x[k];
            x[i] = s / env.at(i, i);
        }
        for (std::size_t i = dof; i-- > 0;) {
            x[i] /= env.at(i, i);
            for (std::size_t k = env.first[i]; k < i; ++k) x[k] -= env.at(i, k) * x[i];
        }
        // Equilibrium residual with the assembled matrix.
        std::vector<double> kx(dof, 0.0);
        for (std::size_t i = 0; i < dof; ++i)
            for (std::size_t j = original.first[i]; j <= i; ++j) {
                const double v = original.at(i, j);
                kx[i] += v * x[j];
                if (j != i) kx[j] += v * x[i];
            }
        double worst = 0.0, scale = 0.0;
        for (std::size_t i = 0; i < dof; ++i) {
            worst = std::max(worst, std::abs(load[i] - kx[i]));
            scale = std::max(scale, std::abs(load[i]));
        }
        if (scale > 0.0) r.max_residual = std::max(r.max_residual, worst / scale);
        for (std::size_t k = 0; k < n; ++k) {
            const std::size_t row = 6 * static_cast<std::size_t>(position[k]);
            for (std::size_t a = 0; a < 6; ++a) motion[static_cast<std::size_t>(free_nodes[k])][a] = x[row + a];
        }
    }
    // Resultants and corner utilizations of every active interface.
    for (std::size_t i = 0; i < r.interfaces.size(); ++i) {
        auto& in = r.interfaces[i];
        if (!active(in)) continue;
        const auto& link = pb.links[i];
        const Mat6 ta = transfer(in.centroid, r.nodes[static_cast<std::size_t>(in.a)].centroid);
        const Mat6 tb = transfer(in.centroid, r.nodes[static_cast<std::size_t>(in.b)].centroid);
        const auto ma = times(ta, motion[static_cast<std::size_t>(in.a)]);
        const auto mb = times(tb, motion[static_cast<std::size_t>(in.b)]);
        std::array<double, 6> q{};
        for (std::size_t k = 0; k < 6; ++k) q[k] = mb[k] - ma[k];
        const auto w = times(link.stiffness, q);
        in.force = {w[0], w[1], w[2]};
        in.moment = {w[3], w[4], w[5]};
        const Vec3 n = axisVector(in.axis);
        const Vec3 u = axisVector((in.axis + 1) % 3), v = axisVector((in.axis + 2) % 3);
        in.normal = dot(in.force, n);
        const double mean = in.normal / in.area;
        const Vec3 du{q[0], q[1], q[2]}, dt{q[3], q[4], q[5]};
        Ratios out;
        out.axial = mean >= 0.0 ? mean / link.tensile : -mean / link.compressive;
        for (const auto& f : link.faces)
            for (int su = -1; su <= 1; su += 2)
                for (int sv = -1; sv <= 1; sv += 2) {
                    const Vec3 p = f.center + u * (0.5 * su * pb.h) + v * (0.5 * sv * pb.h);
                    const Vec3 delta = du + cross(dt, p - in.centroid);
                    const double dn = dot(delta, n);
                    const double sigma = f.normal_stiffness * dn;
                    const double tau = f.shear_stiffness * length(delta - n * dn);
                    out.bending = std::max(out.bending, std::abs(sigma - mean) / link.tensile);
                    const double shear = tau / (f.cohesion + f.friction * std::max(0.0, -sigma));
                    out.shear = std::max(out.shear, shear);
                    const double tension = sigma > 0.0 ? sigma / f.tensile : 0.0;
                    const double crush = sigma < 0.0 ? -sigma / f.compressive : 0.0;
                    if (tension > out.governing) { out.governing = tension; out.mode = Mode::Tension; }
                    if (crush > out.governing) { out.governing = crush; out.mode = Mode::Compression; }
                    if (shear > out.governing) { out.governing = shear; out.mode = Mode::Shear; }
                }
        in.ratios = out;
    }
    return true;
}

void nodeTelemetry(Report& r, bool initial) {
    for (auto& node : r.nodes) (initial ? node.initial : node.ratios) = Ratios{};
    for (const auto& in : r.interfaces) {
        const Ratios& src = initial ? in.initial : in.ratios;
        for (int id : {in.a, in.b}) {
            Ratios& dst = initial ? r.nodes[static_cast<std::size_t>(id)].initial : r.nodes[static_cast<std::size_t>(id)].ratios;
            dst.axial = std::max(dst.axial, src.axial);
            dst.bending = std::max(dst.bending, src.bending);
            dst.shear = std::max(dst.shear, src.shear);
            if (src.governing > dst.governing) {
                dst.governing = src.governing;
                dst.mode = src.mode;
            }
        }
    }
}

std::uint64_t mix(std::uint64_t h, std::uint64_t v) {
    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    return h;
}
std::uint64_t bits(double v) { return std::bit_cast<std::uint64_t>(v); }

} // namespace

const char* modeName(Mode mode) {
    switch (mode) {
    case Mode::Tension: return "tension";
    case Mode::Compression: return "compression";
    case Mode::Shear: return "shear";
    default: return "none";
    }
}

std::uint64_t Report::hash() const {
    std::uint64_t h = 1469598103934665603ull;
    h = mix(h, nodes.size());
    h = mix(h, interfaces.size());
    for (const auto& in : interfaces) {
        h = mix(h, bits(in.ratios.governing));
        h = mix(h, bits(in.normal));
        h = mix(h, bits(in.moment.x) ^ bits(in.moment.y) ^ bits(in.moment.z));
        h = mix(h, in.broken ? static_cast<std::uint64_t>(in.broken_round) + 1 : 0);
    }
    for (const auto& b : breaks) h = mix(mix(h, static_cast<std::uint64_t>(b.interface)), static_cast<std::uint64_t>(b.round));
    for (const auto& d : detached) h = mix(mix(h, d.voxels.size()), bits(d.mass));
    return h;
}

Report analyze(const BrickMap& map, const Config& config) {
    validate(map, config);
    const auto start = Clock::now();
    Problem pb{map, config, map.voxelSize(), map.dimensions(), {}, {}, {}};
    buildNodes(pb);
    buildInterfaces(pb);
    Report& r = pb.report;
    std::vector<std::vector<int>> incident(r.nodes.size());
    for (std::size_t i = 0; i < r.interfaces.size(); ++i) {
        incident[static_cast<std::size_t>(r.interfaces[i].a)].push_back(static_cast<int>(i));
        incident[static_cast<std::size_t>(r.interfaces[i].b)].push_back(static_cast<int>(i));
    }
    r.build_ms = elapsedMs(start);
    const auto solve_start = Clock::now();
    std::vector<char> everything(r.nodes.size(), 1);
    std::vector<char> attached = attachment(r, incident);
    recordDetached(pb, incident, everything, attached, 0);
    std::vector<std::array<double, 6>> motion;
    for (;;) {
        const bool ok = solveRound(pb, attached, motion);
        ++r.rounds;
        if (!ok) break;
        if (r.rounds == 1) {
            for (auto& in : r.interfaces) {
                in.initial = in.ratios;
                in.initial_normal = in.normal;
                in.initial_force = in.force;
                in.initial_moment = in.moment;
            }
            nodeTelemetry(r, true);
        }
        int worst = -1;
        double worst_ratio = 1.0;
        for (std::size_t i = 0; i < r.interfaces.size(); ++i) {
            const auto& in = r.interfaces[i];
            if (in.broken || !attached[static_cast<std::size_t>(in.a)] || !attached[static_cast<std::size_t>(in.b)]) continue;
            if (in.ratios.governing > worst_ratio) {
                worst_ratio = in.ratios.governing;
                worst = static_cast<int>(i);
            }
        }
        if (r.rounds == 1) {
            r.max_initial_ratio = 0.0;
            for (const auto& in : r.interfaces) r.max_initial_ratio = std::max(r.max_initial_ratio, in.ratios.governing);
        }
        if (worst < 0 || (config.max_breaks >= 0 && static_cast<int>(r.breaks.size()) >= config.max_breaks)) break;
        auto& in = r.interfaces[static_cast<std::size_t>(worst)];
        in.broken = true;
        in.broken_round = r.rounds;
        r.breaks.push_back({worst, r.rounds, in.ratios.mode, in.ratios.governing});
        const std::vector<char> before = attached;
        attached = attachment(r, incident);
        recordDetached(pb, incident, before, attached, static_cast<int>(r.breaks.size()));
    }
    for (std::size_t i = 0; i < r.nodes.size(); ++i) r.nodes[i].attached = attached[i] != 0;
    r.max_final_ratio = 0.0;
    for (const auto& in : r.interfaces)
        if (!in.broken && attached[static_cast<std::size_t>(in.a)] && attached[static_cast<std::size_t>(in.b)])
            r.max_final_ratio = std::max(r.max_final_ratio, in.ratios.governing);
    nodeTelemetry(r, false);
    r.solve_ms = elapsedMs(solve_start);
    return r;
}

} // namespace voxics::structure
