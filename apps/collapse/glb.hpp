#pragma once

#include "scene.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace voxics::game {

// A sparse visual recording. A held pose needs one key on each end of
// its flat interval. It never drives or restores simulation state.
class Recording {
public:
    struct Key {
        std::uint32_t tick{};
        std::array<float,3> position;
        std::array<float,4> rotation; // glTF XYZW
        bool visible,glass;
    };
    static constexpr std::uint32_t limit=3600;
    explicit Recording(const Snapshot& initial);
    void add(const Snapshot&);
    bool full() const { return truncated_; }
    std::uint32_t duration() const { return end_; }
    const std::vector<Key>& track(int id) const { return tracks_.at(id); }
private:
    std::uint64_t start_{};
    std::uint32_t end_{};
    bool truncated_{};
    std::vector<std::vector<Key>> tracks_;
};

using Bytes=std::vector<std::uint8_t>;
Bytes glb(const Building&,const Scenery&,const Recording& clip);
Bytes glbHarbor(const Scenery&);

} // namespace voxics::game
