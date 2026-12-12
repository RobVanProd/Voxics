#pragma once

#include "scene.hpp"

#include <span>

namespace voxics::game {
struct Input {
    std::uint64_t tick{};
    int id{-1};
    bool operator==(const Input&) const=default;
};

struct Sounds {
    double crush{},impact{},shards{};
    void read(std::span<const Event> events);
};

struct StepReport {
    double physics_ms{},effects_ms{};
    Metrics metrics{};
    Sounds sounds{};
};

class Player {
public:
    explicit Player(const Building& kit,unsigned workers=1);
    void reset();
    void replay();
    StepReport advance(int steps,int edit,Snapshot& frame);
    int pick(const Scenery& scene,const View& view,double x,double y) const;
    std::span<const Input> actions() const { return actions_; }
    bool playingBack() const { return playback_; }
    const Simulation& simulation() const { return sim_; }
private:
    Simulation sim_;
    Effects effects_;
    std::vector<Input> actions_;
    bool playback_{};
    size_t cursor_{};
};

} // namespace voxics::game
