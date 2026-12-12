#!/usr/bin/env python3
"""Expose just stock contact algebra to the detached four-point subset audit."""
from hashlib import sha256
from pathlib import Path

source = (Path(__file__).resolve().parents[2]/"src/world.cpp").read_bytes()
if sha256(source).hexdigest() != "95b4d9cee43eb5d7e5caf96a4921f1f5bf56da3b2d13842115012a44e01d97a7":
    raise SystemExit("re-audit stock World math")
source = source.decode("ascii")


def section(begin, end):
    if source.count(begin) != 1 or source.count(end) != 1:
        raise SystemExit("ambiguous extraction")
    return source[source.index(begin):source.index(end)]


print("""namespace voxics {
namespace frozen {
""")
print(section("struct VelocityEndpoint {", "} // namespace\n\nTransform Body"))
print("""} // namespace frozen

struct Cycle5PositionTestAccess {
    using ContactKey = World::ContactKey;
    using CachedContact = World::CachedContact;
    using CacheMatches = World::CacheMatches;
    using CacheMiss = World::CacheMiss;
    static std::vector<Body>& values(World& world) { return world.bodies_; }
    static auto project(const Body& a,const Body& b,const Contact& c,
                        Vec3 x,Vec3 y,Vec3 r,Vec3 s,double ra,double rb,const WorldConfig& cfg) {
        return World::projectPositionRow(a,b,c,a.worldInverseInertia(),b.worldInverseInertia(),
                                         x,y,r,s,ra,rb,cfg);
    }
    static auto matchContactCache(const ContactManifold& current,
                const std::vector<CachedContact>& old,const ContactKey& key,double d,double m) {
        return World::matchContactCache(current,old,key,d,m);
    }
""")
print(section("    struct Constraint {", "    // This contains only the immediately preceding"))
print("""    static void trial(World& world, std::vector<Constraint>& constraints,
                        const ContactManifold& selection, const ContactKey& key,
                        const std::vector<CachedContact>& history,unsigned index) {
        using namespace frozen;
        auto& bodies_=world.bodies_;
        const WorldConfig& config_=world.config_;
        const double dt=config_.fixed_dt,h=dt/config_.substeps;
        StepMetrics metrics;
        std::vector<double> discovery_penetration(bodies_.size());
        std::vector<Mat3> inverse_inertia;
        for(const auto& b:bodies_)inverse_inertia.push_back(b.worldInverseInertia());
""")
print(section("    const auto solveVelocities=", "    // Fixed capacity local trials"))
print("""        const auto& a=bodies_.at(key.a);
        const auto& b=bodies_.at(key.b);
        const double unit=std::min(a.map.voxelSize(),b.map.voxelSize());
        hydrate(selection,a,b,history,key,unit,config_.contact_margin_voxels*unit,index,constraints,false);
        std::sort(constraints.begin(),constraints.end(),[](const auto& l,const auto& r) {
            return l.key<r.key;
        });
""")
print(section("        solveVelocities(constraints,", "        std::map<ContactKey,CachedImpulse> next_impulses;"))
print("""    }
};
} // namespace voxics""")
