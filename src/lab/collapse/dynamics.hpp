#pragma once

#include "voxics/lab/collapse/simulation.hpp"

namespace voxics::lab::collapse {

namespace detail {
// The system sin/cos libraries differed by one ulp between Linux and
// Wasm. A late pile-up amplifies that difference. For bounded substep
// rotations, use the same exponential map and operation order on both.
// At |x| <= 0.5 the first omitted terms are below 2.4e-17 and 8e-19.
inline Quat rotateStep(Quat q,Vec3 angle) {
    const double a=length(angle);
    if(!(a<=1.)) throw std::runtime_error("substep rotation outside supported range");
    if(a<1.e-12) return normalized(Quat{1,angle.x*.5,angle.y*.5,angle.z*.5}*q);
    const double x=a*.5,t=x*x;
    const double s=-1./6+t*(1./120+t*(-1./5040+t*(1./362880+t*(-1./39916800+t/6227020800.))));
    const double c=1./24+t*(-1./720+t*(1./40320+t*(-1./3628800+t*(1./479001600-t/87178291200.))));
    const double scale=(x+x*t*s)/a;
    return normalized(Quat{1+t*(-.5+t*c),angle.x*scale,angle.y*scale,angle.z*scale}*q);
}
} // namespace detail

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
