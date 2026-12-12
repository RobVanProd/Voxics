#pragma once

#include "voxics/lab/collapse/building.hpp"

#include <cstdint>
#include <memory>
#include <span>

namespace voxics::lab::collapse {

constexpr double dt = 1.0/60;
enum class Phase : std::uint8_t { Dormant, Fixed, Loose, Spent };
struct Motion {
    Phase phase{Phase::Dormant};
    Vec3 position{},velocity{},omega{};
    Quat rotation{};
    bool sleeping{};
    int quiet{};
    bool touched_ground{};
    bool visible() const { return phase==Phase::Fixed || phase==Phase::Loose; }
    Transform grid(const Part& p) const {
        return {position-rotate(rotation,p.mass.center),rotation};
    }
};

struct Link {
    int a,b; // b=-1 for ground
    bool axial;
    double stiffness,capacity;
    double force{},damage{};
    bool broken{};
};

struct Event {
    enum Type { Cut, Crush, Crack, Release, Impact } type;
    int part;
    Vec3 point,velocity;
    double strength;
    std::uint64_t cells{}; // solid cells converted to visual debris
};

struct Config {
    unsigned workers{1};
    double strength{1};
    Vec3 gravity{0,-9.81,0};
    bool sleep{true};
};

struct Metrics {
    double structure_ms{},collision_ms{},solver_ms{};
    int links_failed{},releases{},fractures{},loose{},sleeping{},awake{};
    int pairs{},contacts{},impulses{},cross_level_impulses{},rubble_impacts{},wakeups{},refinements{};
    double peak_impulse{},peak_overlap{},peak_motion{},peak_speed{};
};

class Dynamics;
class Simulation {
public:
    explicit Simulation(const Building& scene,Config config={});
    ~Simulation();
    Simulation(const Simulation&)=delete;
    Simulation& operator=(const Simulation&)=delete;
    void reset();
    // One fixed step. A negative ID is no input. Players and tests use the
    // same action, never a pre-timed sequence of failure commands.
    Metrics step(int cut=-1);
    std::uint64_t tick() const { return tick_; }
    const Building& building() const { return scene_; }
    std::span<const Motion> bodies() const { return body_; }
    std::span<const Link> links() const { return links_; }
    std::span<const Event> events() const { return events_; }
    std::uint64_t hash() const;
    std::uint64_t crumbled() const { return crumbled_; }
    double stress(int part) const;
    int pick(Vec3 eye,Vec3 direction) const;

private:
    friend class Dynamics;
    bool fixed(int id) const { return id>=0 && body_[id].phase==Phase::Fixed; }
    void release(int id);
    void fracture(int id,double energy);
    void sever(int edge);
    void edit(int id);
    void balance();
    void structure();
    void impact(int id,Vec3 point,double impulse,double closing);

    const Building& scene_;
    Config config_;
    std::unique_ptr<Dynamics> dynamics_;
    std::vector<Motion> body_;
    std::vector<Link> links_;
    std::vector<Event> events_;
    std::vector<double> shocks_;
    std::array<double,nodes> stress_{};
    bool dirty_{};
    std::uint64_t tick_{},crumbled_{};
    Metrics stats_{};
};

} // namespace voxics::lab::collapse
