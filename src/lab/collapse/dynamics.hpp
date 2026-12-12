#pragma once

#include "voxics/lab/collapse/simulation.hpp"

namespace voxics::lab::collapse {
class Dynamics {
public:
    explicit Dynamics(Simulation& sim);
    ~Dynamics();
    void reset();
    void solve();
    void wake(int id);
    std::uint64_t hash(std::uint64_t seed) const;

private:
    struct Solver;
    std::unique_ptr<Solver> solver_;
};
} // namespace voxics::lab::collapse
