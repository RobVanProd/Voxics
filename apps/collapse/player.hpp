#pragma once

#include "scene.hpp"

#ifndef __EMSCRIPTEN__
#include <filesystem>
#endif
#include <span>
#include <string>
#include <string_view>

namespace voxics::game {
struct Input {
    std::uint64_t tick{};
    int id{-1};
    bool operator==(const Input&) const=default;
};

// A plan contains only player commands. Neither physics state nor mesh data
// can be read from a plan. Tick zero precedes the first 60 Hz step.
inline constexpr size_t planBytes=64*1024;
#ifndef __EMSCRIPTEN__
std::string readPlan(const std::filesystem::path& path);
#endif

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
    std::string plan() const;
    void loadPlan(std::string_view source);
    size_t missed() const { return missed_; }
    size_t pending() const { return playback_?actions_.size()-cursor_:0; }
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
    size_t cursor_{},missed_{};
};

} // namespace voxics::game
