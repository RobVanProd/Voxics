#include "voxics/lab/connectivity.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <limits>
#include <map>
#include <tuple>
#include <utility>

namespace voxics::lab {
namespace {
bool canonical(IVec3 a, IVec3 b) { return std::tie(a.z,a.y,a.x) < std::tie(b.z,b.y,b.x); }
struct Less { bool operator()(IVec3 a, IVec3 b) const { return canonical(a,b); } };
constexpr unsigned E = BrickMap::brick_edge;
static_assert(E == 8); // BrickMap::occupancyWords: one 64-bit x/y plane per z
constexpr unsigned N = E*E*E;
constexpr auto air = std::numeric_limits<std::uint16_t>::max();
using Mask = std::array<std::uint64_t,E>;
using Labels = std::array<std::uint16_t,N>;
unsigned index(IVec3 p) { return unsigned(p.x + int(E)*p.y + int(E*E)*p.z); }
IVec3 local(unsigned i) { return {int(i%E),int((i/E)%E),int(i/(E*E))}; }
bool inside(IVec3 p) { return unsigned(p.x)<E && unsigned(p.y)<E && unsigned(p.z)<E; }
bool occupied(const Mask& m, unsigned i) { return (m[i/64] >> (i%64)) & 1u; }
constexpr IVec3 neighbors[] = {{-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1}};
struct Brick { Labels labels; std::vector<std::size_t> nodes; };
class UnionFind {
    std::vector<std::size_t> parent, count;
public:
    std::size_t add() { auto i = parent.size(); parent.push_back(i); count.push_back(1); return i; }
    std::size_t root(std::size_t i) {
        while (parent[i] != i) { parent[i] = parent[parent[i]]; i = parent[i]; }
        return i;
    }
    void merge(std::size_t a, std::size_t b) {
        a = root(a); b = root(b); if (a == b) return;
        if (count[a] < count[b]) std::swap(a,b);
        parent[b] = a; count[a] += count[b];
    }
};
void labelBrick(const Mask& mask, Brick& b, UnionFind& forest) {
    b.labels.fill(air);
    std::array<unsigned,N> queue;
    for (unsigned z=0; z<E; ++z) for (auto bits=mask[z]; bits; bits &= bits-1) {
        const unsigned cell = z*64 + std::countr_zero(bits);
        if (b.labels[cell] != air) continue;
        const auto id = static_cast<std::uint16_t>(b.nodes.size());
        b.nodes.push_back(forest.add()); b.labels[cell] = id;
        unsigned start=0, end=1; queue[0] = cell;
        while (start < end) {
            const auto p = local(queue[start++]);
            for (auto delta : neighbors) {
                const auto q = p + delta;
                if (!inside(q)) continue;
                const unsigned j = index(q);
                if (b.labels[j] == air && occupied(mask,j)) {
                    b.labels[j] = id;
                    assert(end < N);
                    queue[end++] = j;
                }
            }
        }
    }
}
} // namespace

Connectivity analyzeConnectivity(const BrickMap& map, std::span<const IVec3> anchors) {
    Connectivity out;
    std::map<IVec3,Brick,Less> bricks;
    UnionFind forest;
    for (auto p : map.allocatedBricks()) {
        const auto mask = map.occupancyWords(p);
        if (std::ranges::all_of(mask,[](auto v){ return !v; })) continue;
        auto& b = bricks[p]; labelBrick(mask,b,forest);
        out.local_components += b.nodes.size();
    }
    out.active_bricks = bricks.size();
    for (const auto& [p,b] : bricks) for (int axis=0; axis<3; ++axis) {
        auto q = p; ++q[axis]; const auto right = bricks.find(q);
        if (right == bricks.end()) continue;
        for (unsigned i=0; i<E*E; ++i) {
            IVec3 lp{}; lp[axis] = E-1; lp[(axis+1)%3] = i%E; lp[(axis+2)%3] = i/E;
            const auto leftID = b.labels[index(lp)]; lp[axis] = 0;
            const auto rightID = right->second.labels[index(lp)];
            if (leftID == air || rightID == air) continue;
            ++out.face_bonds; forest.merge(b.nodes[leftID],right->second.nodes[rightID]);
        }
    }
    std::map<std::size_t,VoxelIsland> islands;
    for (const auto& [p,b] : bricks) {
        const IVec3 origin{p.x*int(E),p.y*int(E),p.z*int(E)};
        for (unsigned i=0; i<N; ++i) {
            if (b.labels[i] != air)
                islands[forest.root(b.nodes[b.labels[i]])].cells.push_back(origin + local(i));
        }
    }
    // Mark only present, unique anchors; do not scan anchors for every occupied cell.
    std::vector<IVec3> unique(anchors.begin(),anchors.end());
    std::sort(unique.begin(),unique.end(),canonical);
    unique.erase(std::unique(unique.begin(),unique.end()),unique.end());
    for (auto a : unique) {
        if (!map.inBounds(a)) continue;
        const auto b = bricks.find({a.x/int(E),a.y/int(E),a.z/int(E)});
        if (b == bricks.end()) continue;
        const auto id = b->second.labels[index({a.x%int(E),a.y%int(E),a.z%int(E)})];
        if (id != air) ++islands.at(forest.root(b->second.nodes[id])).anchored_cells;
    }
    for (auto& kv : islands) {
        auto& group = kv.second;
        std::sort(group.cells.begin(),group.cells.end(),canonical);
        out.islands.push_back(std::move(group));
    }
    std::sort(out.islands.begin(),out.islands.end(),[](const auto& a, const auto& b) {
        return canonical(a.cells.front(),b.cells.front());
    });
    return out;
}
} // namespace voxics::lab
