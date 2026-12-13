#pragma once

#include "voxics/lab/mill/site.hpp"
#include <array>

namespace voxics::lab::mill {

// The color of a chip is a rendering choice. Its contents are the exact
// original cells, which can include several different materials.
enum class Origin : std::uint8_t { Cut, Seam, Impact, SmallIsland };
struct Contribution {
    Cell cell;      // Material and rest position are immutable in Site.
    int chip;       // Index into Frame::chips at this and all later ticks.
};
struct Fragment {
    int parent;     // 0 for standing material, otherwise the former body.
    int count;
    double mass;
    Origin origin;
};

struct Stock {
    int fixed{},rigid{};
    std::array<int,4> chips{};
    int total() const {
        return fixed+rigid+chips[0]+chips[1]+chips[2]+chips[3];
    }
    bool operator==(const Stock&) const=default;
};
using Inventory=std::array<Stock,std::size_t(Material::Count)>;
} // namespace voxics::lab::mill
