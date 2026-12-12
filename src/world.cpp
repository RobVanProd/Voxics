#include "floor_support_query.hpp"
#include "research/contact_dispatch.hpp"
#include "research/coverage.hpp"
#include "research/fixed/selection.hpp"
#include "research/fixed/tick_history.hpp"
#include "research/fixed/velocity.hpp"
#include "voxics/world.hpp"
#include "voxics/narrowphase_executor.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <limits>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace voxics {
namespace {
using Clock = std::chrono::steady_clock;
double elapsed(Clock::time_point t) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t).count();
}
struct UnionFind {
    std::vector<std::size_t> parent;
    explicit UnionFind(std::size_t n) : parent(n) { std::iota(parent.begin(), parent.end(), 0); }
    std::size_t root(std::size_t i) {
        while (parent[i] != i) { parent[i] = parent[parent[i]]; i = parent[i]; }
        return i;
    }
    void join(std::size_t a, std::size_t b) {
        a = root(a); b = root(b);
        if (a != b) parent[std::max(a, b)] = std::min(a, b);
    }
};
void hashWord(std::uint64_t& hash, std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) { hash ^= (value >> (8 * i)) & 255; hash *= 1099511628211ULL; }
}
void hashDouble(std::uint64_t& hash, double value) { hashWord(hash, std::bit_cast<std::uint64_t>(value)); }
void hashVec(std::uint64_t& hash, Vec3 v) { hashDouble(hash, v.x); hashDouble(hash, v.y); hashDouble(hash, v.z); }
void hashQuat(std::uint64_t& hash, Quat q) {
    hashDouble(hash, q.w); hashDouble(hash, q.x); hashDouble(hash, q.y); hashDouble(hash, q.z);
}
double radius(const Body& b) {
    if(b.kind==BodyKind::InfinitePlane)return 0; // Static plane has no finite radius.
    const Aabb bounds = b.shape->localBounds();
    return length(max(abs(bounds.min - b.local_com), abs(bounds.max - b.local_com)));
}
struct VelocityEndpoint {
    const Quat& orientation;
    const Vec3& local_com;
    double inv_mass;
    bool is_static;
    Vec3& linear_velocity;
    Vec3& angular_velocity;
};
VelocityEndpoint velocityEndpoint(const Body& b,Vec3& v,Vec3& w) {
    return {b.orientation,b.local_com,b.inv_mass,b.is_static,v,w};
}
template<class Endpoint>
double inverseEffectiveMass(const Endpoint& a, const Endpoint& b, Vec3 ra, Vec3 rb, Vec3 n,
                            const Mat3& ia, const Mat3& ib) {
    const Vec3 an = cross(ra, n), bn = cross(rb, n);
    return a.inv_mass + b.inv_mass + dot(an, ia * an) + dot(bn, ib * bn);
}
void impulse(VelocityEndpoint a, VelocityEndpoint b, Vec3 ra, Vec3 rb, Vec3 j, const Mat3& ia, const Mat3& ib) {
    if (!a.is_static) {
        a.linear_velocity += j * a.inv_mass;
        a.angular_velocity += ia * cross(ra, j);
    }
    if (!b.is_static) {
        b.linear_velocity -= j * b.inv_mass;
        b.angular_velocity -= ib * cross(rb, j);
    }
}
template<class Endpoint>
Vec3 relativeVelocity(const Endpoint& a, const Endpoint& b, Vec3 ra, Vec3 rb) {
    return a.linear_velocity + cross(a.angular_velocity, ra)
         - b.linear_velocity - cross(b.angular_velocity, rb);
}
std::pair<Vec3, Vec3> tangents(Vec3 n) {
    const Vec3 axis = std::abs(n.x) < 0.5773502691896258 ? Vec3{1, 0, 0}
                    : (std::abs(n.y) < 0.5773502691896258 ? Vec3{0, 1, 0} : Vec3{0, 0, 1});
    const Vec3 t = normalized(cross(n, axis));
    return {t, cross(n, t)};
}
} // namespace

Transform Body::gridTransform() const { return {position - rotate(orientation, local_com), orientation}; }
bool World::fixedWorkEnabled() {return fixed_work::enabled;}

Mat3 Body::worldInverseInertia() const {
    if (is_static) return {};
    const Mat3 r = rotationMatrix(orientation);
    return r * inv_inertia_local * transpose(r);
}

World::CacheMatches World::matchContactCache(const ContactManifold& current,
        const std::vector<CachedContact>& previous,const ContactKey& pair,
        double match_distance,double base_margin) {
    return matchContactSpan(current,previous,pair,match_distance,base_margin);
}

template<class Previous>
World::CacheMatches World::matchContactSpan(const ContactManifold& current,
        const Previous& previous,const ContactKey& pair,double match_distance,double base_margin) {
    if(current.count>8 || previous.size()>8)
        throw std::runtime_error("CONTACT_CACHE_MANIFOLD_OVERFLOW");
    if(!(match_distance>0) || !std::isfinite(match_distance)
        || !(base_margin>0) || !std::isfinite(base_margin) || match_distance>base_margin)
        throw std::invalid_argument("invalid contact cache matching domain");
    for(std::size_t j=0;j<previous.size();++j) {
        const auto& old=previous[j];
        const auto& v=old.impulse;
        if(!finite(v.normal) || !finite(v.tangent) || !finite(v.local_a) || !finite(v.local_b)
            || !std::isfinite(v.normal_impulse) || v.normal_impulse<0
            || std::abs(lengthSquared(v.normal)-1)>1e-6)
            throw std::runtime_error("INVALID_CACHED_IMPULSE");
    }
    struct Edge {
        unsigned current{}, previous{};
        bool different_feature{};
        double distance_squared{}, normal_error{}, anchor_distance{};
        std::uint64_t previous_feature{}, current_feature{};
    };
    std::vector<Edge> edges;
    edges.reserve(static_cast<std::size_t>(current.count)*previous.size());
    CacheMatches matches;
    const double distance_squared=match_distance*match_distance;
    for(unsigned i=0;i<current.count;++i) {
        const Contact& c=current.contacts[i];
        if(!finite(c.normal) || !finite(c.local_a) || !finite(c.local_b)
            || !std::isfinite(c.separation) || std::abs(lengthSquared(c.normal)-1)>1e-6)
            throw std::runtime_error("INVALID_CONTACT_CACHE_GEOMETRY");
        // A matching projected location on a far-separated parallel face is
        // not a persistent support. Expanded speculative rows remain cold.
        if(c.separation>base_margin) {matches.miss[i]=CacheMiss::Separated;continue;}
        bool same_pair=false,same_revision=false,same_kind=false,same_normal=false,near_anchor=false;
        for(unsigned j=0;j<previous.size();++j) {
            const auto& old=previous[j];
            if(old.key.a!=pair.a || old.key.b!=pair.b)continue;
            same_pair=true;
            if(old.key.revision_a!=pair.revision_a || old.key.revision_b!=pair.revision_b)continue;
            same_revision=true;
            if(old.key.kind!=c.kind)continue;
            same_kind=true;
            const double cosine=dot(old.impulse.normal,c.normal);
            if(cosine<=.98)continue;
            same_normal=true;
            const double da=lengthSquared(old.impulse.local_a-c.local_a);
            const double db=lengthSquared(old.impulse.local_b-c.local_b);
            if(da>distance_squared || db>distance_squared)continue;
            near_anchor=true;
            edges.push_back({i,j,old.key.feature!=c.feature_id,da+db,1-cosine,
                std::sqrt(std::max(da,db)),old.key.feature,c.feature_id});
        }
        matches.miss[i]=!same_pair?CacheMiss::NoPair:!same_revision?CacheMiss::Revision:
            !same_kind?CacheMiss::Kind:!same_normal?CacheMiss::Normal:
            !near_anchor?CacheMiss::Anchor:CacheMiss::Conflict;
    }
    // The same prior impulse cannot seed two newly selected rows. Exact source
    // identities have priority, but even those must pass both anchor guards.
    // No table iteration or candidate-search order decides a geometric tie.
    std::sort(edges.begin(),edges.end(),[](const Edge& a,const Edge& b) {
        return std::tie(a.different_feature,a.distance_squared,a.normal_error,
                        a.previous_feature,a.current_feature,a.previous,a.current)
             < std::tie(b.different_feature,b.distance_squared,b.normal_error,
                        b.previous_feature,b.current_feature,b.previous,b.current);
    });
    std::array<bool,8> used_previous{};
    for(const auto& edge:edges) {
        if(matches.previous[edge.current]>=0 || used_previous[edge.previous])continue;
        matches.previous[edge.current]=static_cast<int>(edge.previous);
        matches.miss[edge.current]=CacheMiss::None;
        matches.anchor_distance[edge.current]=edge.anchor_distance;
        used_previous[edge.previous]=true;
    }
    return matches;
}

World::PositionRowCorrection World::projectPositionRow(const Body& a,const Body& b,
        const Contact& contact,const Mat3& inverse_inertia_a,const Mat3& inverse_inertia_b,
        Vec3 displacement_a,Vec3 displacement_b,Vec3 rotation_a,Vec3 rotation_b,
        double radius_a,double radius_b,const WorldConfig& config) {
    PositionRowCorrection result;
    const Vec3 ra=rotate(a.orientation,contact.local_a-a.local_com);
    const Vec3 rb=rotate(b.orientation,contact.local_b-b.local_com);
    const Vec3 n=contact.normal;
    const Vec3 ja=cross(ra,n),jb=cross(rb,n);
    // The physical pose/Jacobian is fixed for this sweep. Every row sees the
    // temporary displacement produced by earlier rows, including other pairs.
    // A separated start gap may close in these variables; never pre-skip it.
    result.virtual_separation=contact.separation+dot(n,displacement_a-displacement_b)
        +dot(ja,rotation_a)-dot(jb,rotation_b);
    if(!std::isfinite(result.virtual_separation))
        throw std::runtime_error("NONFINITE_VIRTUAL_POSITION_SEPARATION");
    if(result.virtual_separation>=-config.penetration_slop_m)return result;
    const double k=inverseEffectiveMass(a,b,ra,rb,n,inverse_inertia_a,inverse_inertia_b);
    if(!(k>0) || !std::isfinite(k))
        throw std::runtime_error("NONPOSITIVE_POSITION_EFFECTIVE_MASS");
    const double scalar=std::min(config.max_position_correction_m,
        config.position_relaxation*(-result.virtual_separation-config.penetration_slop_m));
    double lambda=scalar/k;
    const Vec3 unit_j=n*lambda;
    const Vec3 dx_a=unit_j*a.inv_mass,dx_b=-unit_j*b.inv_mass;
    const Vec3 dw_a=inverse_inertia_a*cross(ra,unit_j);
    const Vec3 dw_b=-(inverse_inertia_b*cross(rb,unit_j));
    const double surface_a=length(dx_a)+radius_a*length(dw_a);
    const double surface_b=length(dx_b)+radius_b*length(dw_b);
    const double surface=std::max(surface_a,surface_b);
    if(!std::isfinite(surface_a) || !std::isfinite(surface_b) || !std::isfinite(lambda))
        throw std::runtime_error("NONFINITE_VIRTUAL_POSITION_CORRECTION");
    // Preserve both endpoints' mass/full-inertia response with one multiplier.
    if(surface>config.max_position_surface_motion_m)
        lambda*=config.max_position_surface_motion_m/surface;
    const Vec3 j=n*lambda;
    result.translation_a=j*a.inv_mass;
    result.translation_b=-j*b.inv_mass;
    result.rotation_a=inverse_inertia_a*cross(ra,j);
    result.rotation_b=-(inverse_inertia_b*cross(rb,j));
    result.scalar_correction=lambda*k;
    result.max_surface_motion=std::max(length(result.translation_a)+radius_a*length(result.rotation_a),
        length(result.translation_b)+radius_b*length(result.rotation_b));
    result.active=true;
    return result;
}

World::World(WorldConfig config) : config_(config) {
    const bool finite_settings=std::isfinite(config_.friction) && std::isfinite(config_.restitution)
        && std::isfinite(config_.max_motion_voxels_per_substep)
        && std::isfinite(config_.penetration_slop_m) && std::isfinite(config_.contact_margin_voxels)
        && std::isfinite(config_.position_relaxation)
        && std::isfinite(config_.max_position_correction_m)
        && std::isfinite(config_.max_position_surface_motion_m)
        && std::isfinite(config_.sleep_linear_speed) && std::isfinite(config_.sleep_angular_speed)
        && std::isfinite(config_.sleep_quiet_time);
    if (!(config_.fixed_dt > 0) || !std::isfinite(config_.fixed_dt) || config_.substeps == 0
        || (config_.research_load_horizon && !config_.research_contact_blocks)
        || (config_.research_linked_rubble && !config_.research_load_horizon)
        || (config_.research_collision_coverage && !config_.research_linked_rubble)
        || config_.velocity_iterations == 0 || config_.position_iterations == 0
        || config_.narrowphase_threads == 0 || config_.narrowphase_threads > 64
        || !(config_.friction >= 0) || !(config_.restitution >= 0 && config_.restitution <= 1)
        || !(config_.max_motion_voxels_per_substep > 0) || !finite(config_.gravity)
        || !(config_.penetration_slop_m >= 0) || !(config_.contact_margin_voxels > 0)
        || !(config_.position_relaxation>0 && config_.position_relaxation<=1)
        || !(config_.max_position_correction_m>0) || !(config_.max_position_surface_motion_m>0)
        || !(config_.sleep_linear_speed >= 0) || !(config_.sleep_angular_speed >= 0)
        || !(config_.sleep_quiet_time > 0) || !finite_settings) {
        throw std::invalid_argument("invalid WorldConfig");
    }
    if(config_.narrowphase_threads>1)
        narrowphase_executor_=std::make_shared<DeterministicPairExecutor>(config_.narrowphase_threads);
}

BodyId World::addBody(BrickMap map, Transform pose, bool is_static, Vec3 linear, Vec3 angular) {
    return addBodyWithFieldBuild(std::move(map),pose,is_static,linear,angular,CollisionFieldBuild::Reference);
}
BodyId World::addBodyWithFieldBuild(BrickMap map,Transform pose,bool is_static,Vec3 linear,Vec3 angular,
                                   CollisionFieldBuild field_build,
                                   std::shared_ptr<const CollisionShape> prepared) {
    if (!finite(pose.position) || !finite(pose.rotation) || !finite(linear) || !finite(angular))
        throw std::invalid_argument("nonfinite initial body state");
    if (bodies_.size() >= std::numeric_limits<BodyId>::max()) throw std::overflow_error("body id exhaustion");
    const MassProperties m = map.massProperties();
    if (!(m.mass > 0)) throw std::invalid_argument("cannot add empty body");
    if (is_static && (lengthSquared(linear) != 0 || lengthSquared(angular) != 0))
        throw std::invalid_argument("static body cannot have velocity");
    Body b;
    b.id = static_cast<BodyId>(bodies_.size());
    b.map = std::move(map);
    // Only the split lab can pass an independently prepared field and it
    // owns the very map it prepared it from.
    if (prepared&&(prepared->revision()!=b.map.revision()||prepared->voxelSize()!=b.map.voxelSize()))
        throw std::logic_error("prepared body field does not match its map");
    b.shape = prepared?std::move(prepared):std::make_shared<CollisionShape>(b.map,field_build);
    b.orientation = normalized(pose.rotation);
    b.local_com = m.center;
    b.position = pose.position + rotate(b.orientation, m.center);
    b.linear_velocity = linear;
    b.angular_velocity = angular;
    b.is_static = is_static;
    b.mass = m.mass;
    b.inv_mass = is_static ? 0 : m.inverse_mass;
    b.inertia_local = m.inertia;
    b.inv_inertia_local = is_static ? Mat3{} : m.inverse_inertia;
    bodies_.push_back(std::move(b));
    return static_cast<BodyId>(bodies_.size() - 1);
}
const Body& World::body(BodyId id) const {
    if (id >= bodies_.size()) throw std::out_of_range("invalid body id");
    return bodies_[id];
}
BodyId World::addStaticPlane(Transform pose) {
    if(!finite(pose.position)||!finite(pose.rotation))
        throw std::invalid_argument("nonfinite plane pose");
    if(bodies_.size()>=std::numeric_limits<BodyId>::max())throw std::overflow_error("body id exhaustion");
    Body b;
    b.id=static_cast<BodyId>(bodies_.size());
    b.kind=BodyKind::InfinitePlane;
    b.position=pose.position;
    b.orientation=normalized(pose.rotation);
    b.is_static=true;
    // Empty map/null shape: this body is the explicit local y=0 half-space.
    bodies_.push_back(std::move(b));
    return static_cast<BodyId>(bodies_.size()-1);
}
Body& World::mutableBody(BodyId id) {
    if (id >= bodies_.size()) throw std::out_of_range("invalid body id");
    return bodies_[id];
}
void World::wakeIsland(BodyId id) {
    (void)body(id);
    UnionFind uf(bodies_.size());
    for (const Link& l : links_)
        if (!bodies_[l.a].is_static && !bodies_[l.b].is_static) uf.join(l.a, l.b);
    const auto root = uf.root(id);
    for (auto& b : bodies_)
        if (!b.is_static && (uf.root(b.id) == root || b.id == id)) {
            b.sleeping = false;
            b.sleep_timer = 0;
        }
    // An edited static support is shared by multiple islands: wake each neighbor.
    if (bodies_[id].is_static) {
        std::set<std::size_t> roots;
        for (const Link& l : links_) {
            if (l.a == id && !bodies_[l.b].is_static) roots.insert(uf.root(l.b));
            if (l.b == id && !bodies_[l.a].is_static) roots.insert(uf.root(l.a));
        }
        for (auto& b : bodies_) if (!b.is_static && roots.count(uf.root(b.id))) {
            b.sleeping = false; b.sleep_timer = 0;
        }
    }
}
void World::applyImpulse(BodyId id, Vec3 j, Vec3 point) {
    if (!finite(j) || !finite(point)) throw std::invalid_argument("nonfinite applied impulse");
    Body& b = mutableBody(id);
    if (b.is_static) throw std::invalid_argument("cannot apply impulse to static body");
    wakeIsland(id);
    b.linear_velocity += j * b.inv_mass;
    b.angular_velocity += b.worldInverseInertia() * cross(point - b.position, j);
    floor_epochs_.erase(id);
}
void World::cutVoxel(BodyId id, IVec3 voxel) {
    Body& b = mutableBody(id);
    if(b.kind!=BodyKind::Voxel)throw std::logic_error("NON_VOXEL_COLLIDER_EDIT: infinite plane has no voxels");
    if (!b.map.inBounds(voxel)) throw std::out_of_range("cut voxel out of range");
    if (!b.map.occupied(voxel)) return;
    if (b.map.solidVoxelCount() == 1)
        throw std::runtime_error("EMPTY_BODY_REMOVAL_UNIMPLEMENTED: cannot remove final voxel");
    wakeIsland(id);
    const Vec3 old_com = b.local_com;
    b.map.setVoxel(voxel, 0);
    const MassProperties m = b.map.massProperties();
    const Vec3 shift = rotate(b.orientation, m.center - old_com);
    b.position += shift;
    b.linear_velocity += cross(b.angular_velocity, shift);
    b.local_com = m.center;
    b.mass = m.mass;
    b.inv_mass = b.is_static ? 0 : m.inverse_mass;
    b.inertia_local = m.inertia;
    b.inv_inertia_local = b.is_static ? Mat3{} : m.inverse_inertia;
    b.shape = std::make_shared<CollisionShape>(b.map);
    floor_epochs_.erase(id);
    for (auto it = cache_.begin(); it != cache_.end();) {
        if (it->first.a == id || it->first.b == id) it = cache_.erase(it); else ++it;
    }
}
void World::scheduleImpulse(std::uint64_t at_tick, BodyId id, Vec3 j, Vec3 p) {
    (void)body(id);
    if (at_tick < tick_) throw std::invalid_argument("event scheduled in the past");
    if (!finite(j) || !finite(p)) throw std::invalid_argument("nonfinite queued impulse");
    events_.push_back({at_tick, next_sequence_++, EventKind::Impulse, id, j, p, {}});
    std::stable_sort(events_.begin(), events_.end(), [](const Event& a, const Event& b) {
        return std::tie(a.tick, a.sequence) < std::tie(b.tick, b.sequence);
    });
}
void World::scheduleCut(std::uint64_t at_tick, BodyId id, IVec3 v) {
    if(body(id).kind!=BodyKind::Voxel)throw std::logic_error("NON_VOXEL_COLLIDER_EDIT: infinite plane has no voxels");
    if (!body(id).map.inBounds(v)) throw std::out_of_range("queued cut voxel out of range");
    if (at_tick < tick_) throw std::invalid_argument("event scheduled in the past");
    events_.push_back({at_tick, next_sequence_++, EventKind::Cut, id, {}, {}, v});
    std::stable_sort(events_.begin(), events_.end(), [](const Event& a, const Event& b) {
        return std::tie(a.tick, a.sequence) < std::tie(b.tick, b.sequence);
    });
}
void World::processEvents() {
    std::size_t n = 0;
    while (n < events_.size() && events_[n].tick == tick_) {
        const Event e = events_[n++];
        if (e.kind == EventKind::Impulse) applyImpulse(e.id, e.impulse, e.point);
        else cutVoxel(e.id, e.voxel);
    }
    events_.erase(events_.begin(), events_.begin() + static_cast<std::ptrdiff_t>(n));
}
void World::setSleepingEnabled(bool enabled) {
    config_.sleep_enabled = enabled;
    if (!enabled) for (auto& b : bodies_) { b.sleeping = false; b.sleep_timer = 0; }
}
void World::validateFinite() const {
    for (const auto& b : bodies_)
        if (!finite(b.position) || !finite(b.orientation) || !finite(b.linear_velocity)
            || !finite(b.angular_velocity) || !finite(b.inv_inertia_local))
            throw std::runtime_error("NONFINITE_BODY_STATE: body " + std::to_string(b.id));
}

void World::validateDiscoveredPair(const Link& pair,const ContactManifold& manifold,
                                  const NarrowphaseStats& stats) {
    if(stats.invalid_gradients || stats.saturated_queries || stats.outside_band_queries || stats.projection_failures) {
        std::ostringstream error;
        error<<"NARROWPHASE_QUERY_FAILURE: pair="<<pair.a<<','<<pair.b
             <<" status="<<static_cast<int>(stats.first_invalid_status)
             <<" feature="<<stats.first_invalid_feature
             <<" reverse="<<stats.first_invalid_reverse
             <<" target_local="<<stats.first_invalid_query.x<<','
             <<stats.first_invalid_query.y<<','<<stats.first_invalid_query.z
             <<" distance="<<stats.first_invalid_distance;
        throw std::runtime_error(error.str());
    }
    if(manifold.count>8)throw std::runtime_error("MANIFOLD_CONTACT_BUDGET_EXCEEDED");
    for(unsigned i=0;i<manifold.count;++i) {
        const Contact& c=manifold.contacts[i];
        if(!finite(c.normal) || !std::isfinite(c.separation)
            || !finite(c.local_a) || !finite(c.local_b)
            || std::abs(lengthSquared(c.normal)-1)>1e-6)
            throw std::runtime_error("INVALID_CONTACT_GEOMETRY");
    }
}

StepMetrics World::step() {
    const auto tick_start=Clock::now();
    StepMetrics metrics;
    metrics.narrowphase_threads=config_.narrowphase_threads;
    processEvents();
    validateFinite();
    const double dt=config_.fixed_dt;
    const double h=dt/config_.substeps;
    const std::size_t count=bodies_.size();
    std::vector<double> radii(count);
    double minimum_voxel_size=std::numeric_limits<double>::infinity();
    for(const Body& b:bodies_) {
        radii[b.id]=radius(b);
        if(b.kind==BodyKind::Voxel)minimum_voxel_size=std::min(minimum_voxel_size,b.map.voxelSize());
    }
    const double shared_half_margin=std::isfinite(minimum_voxel_size)?
        0.5*config_.contact_margin_voxels*minimum_voxel_size:0;
    std::vector<double> discovery_travel(count,0),actual_motion(count,0);
    std::vector<double> position_translation(count,0),position_rotation(count,0);
    std::vector<double> position_virtual_translation(count,0),position_virtual_rotation(count,0);
    std::vector<Vec3> position_displacement(count),position_angle(count);
    std::vector<double> position_island_scale(count,1);
    std::vector<double> discovery_penetration(count,0);
    std::vector<bool> envelope_exceeded_substep(count,false),envelope_valid_tick(count,true);

    struct Constraint {
        ContactKey key;
        Contact contact;
        Vec3 tangent{};
        double normal_impulse{};
        double restitution_target{};
        double slop{};
        double margin{};
        double separation_offset{};
        bool matched{},disk{},coverage_turnover{};
    };
    // This contains only the immediately preceding discovery/velocity-solve
    // cohort for active pairs, plus untouched sleeping contacts. An earlier
    // substep's vanished row must not reappear with an old impulse later.
    fixed_work::TickHistory<fixed_work::enabled,ContactKey,CachedImpulse,CachedContact,Link> tick_history(cache_);
    const auto& solved_impulses=tick_history.solved();
    auto floor_epochs=floor_epochs_;
    std::set<std::pair<BodyId,BodyId>> dynamic_impulse_pairs;

    const auto recordMotion=[&](const Body& body,Vec3 translation,Vec3 rotation,
                                 unsigned substep,const char* stage) {
        // Bound the whole path, not just its endpoints. A correction out and
        // back, or a complete rotation, must not disappear from this budget.
        actual_motion[body.id]+=length(translation)+radii[body.id]*length(rotation);
        if(!std::isfinite(actual_motion[body.id]))
            throw std::runtime_error("NONFINITE_ACTUAL_MOTION: body "+std::to_string(body.id));
        const double ratio=actual_motion[body.id]/body.map.voxelSize();
        metrics.max_actual_motion_ratio=std::max(metrics.max_actual_motion_ratio,ratio);
        metrics.max_motion_ratio=std::max(metrics.max_motion_ratio,ratio);
        if(ratio>config_.max_motion_voxels_per_substep) {
            ++metrics.ccd_budget_failures;
            std::ostringstream error;
            error<<"CCD_BUDGET_EXCEEDED: actual body="<<body.id<<" substep="<<substep
                 <<" stage="<<stage<<" cumulative_surface_travel="<<ratio
                 <<" voxels/substep; limit="<<config_.max_motion_voxels_per_substep;
            throw std::runtime_error(error.str());
        }
        // A sufficient per-body allocation of the pair's discovery margin:
        // two shared half-margins sum to no more than any pair's base margin.
        // This only audits the physical motion envelope. Field/search coverage
        // remains approximate and is checked independently by acceptance tests.
        const double envelope=discovery_travel[body.id]+shared_half_margin;
        metrics.max_discovery_envelope_ratio=std::max(metrics.max_discovery_envelope_ratio,
                                                     actual_motion[body.id]/envelope);
        const double rounding=64*std::numeric_limits<double>::epsilon()
                              *std::max(envelope,body.map.voxelSize());
        if(actual_motion[body.id]>envelope+rounding) {
            envelope_valid_tick[body.id]=false;
            if(!envelope_exceeded_substep[body.id]) {
                envelope_exceeded_substep[body.id]=true;
                ++metrics.discovery_envelope_exceedances;
            }
        }
    };

    const auto addStats=[&](const NarrowphaseStats& stats) {
        metrics.raw_contacts+=stats.candidate_contacts;
        metrics.sdf_queries+=stats.sdf_queries;
        metrics.scalar_field_probes+=stats.scalar_field_probes;
        metrics.full_field_probes+=stats.full_field_probes;
        metrics.projection_pruned_planes+=stats.projection_pruned_planes;
        metrics.projection_pruned_rows+=stats.projection_pruned_rows;
        metrics.duplicate_contacts+=stats.duplicate_contacts;
        metrics.analytic_pairs+=stats.analytic_pairs;
        metrics.analytic_queries+=stats.analytic_queries;
        metrics.analytic_refresh_queries+=stats.analytic_refresh_queries;
        metrics.analytic_contacts+=stats.analytic_contacts;
        metrics.projection_probes+=stats.projection_probes;
        metrics.projection_face_tests+=stats.projection_face_tests;
        metrics.projection_failures+=stats.projection_failures;
        metrics.optimized_patches+=stats.optimized_patches;
        metrics.patch_search_limit_hits+=stats.patch_search_limit_hits;
        metrics.boundary_normal_queries+=stats.boundary_normal_queries;
        metrics.invalid_gradients+=stats.invalid_gradients;
        metrics.saturated_queries+=stats.saturated_queries;
        metrics.outside_band_queries+=stats.outside_band_queries;
        metrics.omitted_normal_groups+=stats.omitted_normal_groups;
        metrics.rejected_speculative_normals+=stats.rejected_speculative_normals;
        metrics.rejected_penetrating_normals+=stats.rejected_penetrating_normals;
        metrics.compatible_exit_recoveries+=stats.compatible_exit_recoveries;
        metrics.compatible_exit_failures+=stats.compatible_exit_failures;
        metrics.manifold_history_buckets+=stats.manifold_history_buckets;
        metrics.manifold_history_matched_hints+=stats.manifold_history_matched_hints;
        metrics.manifold_history_subsets+=stats.manifold_history_subsets;
        metrics.manifold_history_replacements+=stats.manifold_history_replacements;
        metrics.manifold_history_retained_rows+=stats.manifold_history_retained_rows;
        metrics.manifold_history_area_rejections+=stats.manifold_history_area_rejections;
        metrics.manifold_history_degenerate_fallbacks+=stats.manifold_history_degenerate_fallbacks;
        metrics.max_manifold_history_area_loss_m2=std::max(metrics.max_manifold_history_area_loss_m2,
            stats.max_manifold_history_area_loss_m2);
        metrics.max_manifold_history_area_budget_m2=std::max(metrics.max_manifold_history_area_budget_m2,
            stats.max_manifold_history_area_budget_m2);
        metrics.max_manifold_history_area_loss_ratio=std::max(metrics.max_manifold_history_area_loss_ratio,
            stats.max_manifold_history_area_loss_ratio);
        metrics.manifold_history_workspace_peak_bytes=std::max(metrics.manifold_history_workspace_peak_bytes,
            stats.manifold_history_workspace_peak_bytes);
    };
    const auto solveVelocities=[&](auto& rows,auto endpoint,auto inertia) {
        // Exactly one warm application per substep. Algebraic anchor updates and
        // positional correction never reapply velocity impulses.
        for(const auto& c:rows) {
            auto a=endpoint(c.key.a);auto b=endpoint(c.key.b);
            const Vec3 ra=rotate(a.orientation,c.contact.local_a-a.local_com);
            const Vec3 rb=rotate(b.orientation,c.contact.local_b-b.local_com);
            impulse(a,b,ra,rb,c.contact.normal*c.normal_impulse+c.tangent,
                    inertia(c.key.a),inertia(c.key.b));
        }
        for(unsigned iteration=0;iteration<config_.velocity_iterations;++iteration) {
            for(auto& c:rows) {
                auto a=endpoint(c.key.a);auto b=endpoint(c.key.b);
                const Vec3 ra=rotate(a.orientation,c.contact.local_a-a.local_com);
                const Vec3 rb=rotate(b.orientation,c.contact.local_b-b.local_com);
                const Vec3 n=c.contact.normal;
                const Mat3& ia=inertia(c.key.a);const Mat3& ib=inertia(c.key.b);
                // Poses do not move inside a velocity sweep. This distance is
                // fresh at this substep, not inherited from the outer tick.
                const double target=c.contact.separation>0 ? -c.contact.separation/h : c.restitution_target;
                const double kn=inverseEffectiveMass(a,b,ra,rb,n,ia,ib);
                if(!(kn>0))throw std::runtime_error("NONPOSITIVE_CONTACT_EFFECTIVE_MASS");
                const double vn=dot(relativeVelocity(a,b,ra,rb),n);
                const double next=std::max(0.0,c.normal_impulse+(target-vn)/kn);
                impulse(a,b,ra,rb,n*(next-c.normal_impulse),ia,ib);
                c.normal_impulse=next;
                const auto [t1,t2]=tangents(n);
                const Vec3 at1=cross(ra,t1),at2=cross(ra,t2);
                const Vec3 bt1=cross(rb,t1),bt2=cross(rb,t2);
                const double k11=a.inv_mass+b.inv_mass+dot(at1,ia*at1)+dot(bt1,ib*bt1);
                const double k22=a.inv_mass+b.inv_mass+dot(at2,ia*at2)+dot(bt2,ib*bt2);
                const double k12=dot(at1,ia*at2)+dot(bt1,ib*bt2);
                const double determinant=k11*k22-k12*k12;
                if(!(determinant>0))throw std::runtime_error("SINGULAR_FRICTION_EFFECTIVE_MASS");
                const Vec3 rel=relativeVelocity(a,b,ra,rb);
                const double v1=dot(rel,t1),v2=dot(rel,t2);
                Vec3 candidate;
                if(c.disk) {
                    // For a coupled sliding solution keep the circular disk a
                    // fixed point; the anisotropic inverse would rotate slip.
                    const auto rho=2/(k11+k22+std::hypot(k11-k22,2*k12));
                    candidate=c.tangent-(rel-n*dot(rel,n))*rho;
                } else {
                    candidate=c.tangent+t1*((-k22*v1+k12*v2)/determinant)
                                       +t2*((k12*v1-k11*v2)/determinant);
                }
                const double limit=config_.friction*c.normal_impulse;
                const double magnitude=length(candidate);
                if(magnitude>limit)candidate*=limit/magnitude;
                impulse(a,b,ra,rb,candidate-c.tangent,ia,ib);
                c.tangent=candidate;
            }
        }
    };
    const auto hydrate=[&](const ContactManifold& manifold,const Body& a,const Body& b,
                          const auto& previous,const ContactKey& pair_key,
                          double unit,double margin,unsigned substep,auto& rows,bool record) {
        // At most the existing 5 mm contact margin in the frozen fixture,
        // with a quarter-voxel ceiling. This controls identity reuse only;
        // it changes neither contact geometry nor penetration tolerance.
        const double match_distance=std::min(.25*unit,margin);
        const CacheMatches matches=matchContactSpan(manifold,previous,pair_key,match_distance,margin);
        for(unsigned i=0;i<manifold.count;++i) {
            const Contact& c=manifold.contacts[i];
            Constraint row;
            row.key={a.id,b.id,a.map.revision(),b.map.revision(),c.feature_id,c.kind};
            row.contact=c;row.slop=config_.penetration_slop_m;row.margin=margin;
            if(-c.separation>config_.max_motion_voxels_per_substep*unit) {
                throw std::runtime_error("CONTACT_PENETRATION_DOMAIN_EXCEEDED: pair="+
                    std::to_string(a.id)+","+std::to_string(b.id)+" depth_m="+
                    std::to_string(-c.separation)+" exceeds supported substep distance");
            }
            const Vec3 ra=rotate(a.orientation,c.local_a-a.local_com);
            const Vec3 rb=rotate(b.orientation,c.local_b-b.local_com);
            row.separation_offset=c.separation-dot(a.position-b.position+ra-rb,c.normal);
            if(record) {
                discovery_penetration[a.id]=std::max(discovery_penetration[a.id],-c.separation);
                discovery_penetration[b.id]=std::max(discovery_penetration[b.id],-c.separation);
            }
            const bool dynamic=!a.is_static&&!b.is_static;
            const bool optimized=c.kind==ContactKind::QuantizedSdf
                && (c.feature_id&(std::uint64_t{1}<<62))!=0;
            if(record){metrics.dynamic_contact_rows+=dynamic;metrics.optimized_contact_rows+=optimized;}
            if(matches.previous[i]>=0) {
                const auto& old=previous[static_cast<std::size_t>(matches.previous[i])];
                row.matched=true;
                row.normal_impulse=old.impulse.normal_impulse;
                row.tangent=old.impulse.tangent-c.normal*dot(old.impulse.tangent,c.normal);
                const double limit=config_.friction*row.normal_impulse;
                const double magnitude=length(row.tangent);
                if(magnitude>limit)row.tangent*=limit/magnitude;
                if(record) {
                    ++metrics.warm_hits;
                    if(old.key.feature==c.feature_id)++metrics.warm_exact_hits;
                    else ++metrics.warm_geometric_hits;
                    metrics.warm_dynamic_hits+=dynamic;
                    metrics.warm_optimized_hits+=optimized;
                    metrics.warm_positive_impulse_hits+=row.normal_impulse>0;
                    metrics.warm_normal_impulse_sum+=row.normal_impulse;
                    metrics.warm_max_anchor_displacement_m=std::max(metrics.warm_max_anchor_displacement_m,
                        matches.anchor_distance[i]);
                }
            } else if(record) {
                switch(matches.miss[i]) {
                case CacheMiss::NoPair:++metrics.warm_cold_no_pair;break;
                case CacheMiss::Revision:++metrics.warm_cold_revision;break;
                case CacheMiss::Separated:++metrics.warm_cold_separated;break;
                case CacheMiss::Kind:++metrics.warm_cold_kind;break;
                case CacheMiss::Normal:++metrics.warm_cold_normal;break;
                case CacheMiss::Anchor:++metrics.warm_cold_anchor;break;
                case CacheMiss::Conflict:++metrics.warm_cold_conflict;break;
                case CacheMiss::None:throw std::runtime_error("INVALID_CONTACT_CACHE_MATCH");
                }
            }
            if(substep==0) {
                const Vec3 ra=rotate(a.orientation,c.local_a-a.local_com);
                const Vec3 rb=rotate(b.orientation,c.local_b-b.local_com);
                const double vn=dot(relativeVelocity(a,b,ra,rb),c.normal);
                if(c.separation<=margin && vn < -length(config_.gravity)*dt)
                    row.restitution_target=-config_.restitution*vn;
            }
            rows.push_back(row);
        }
    };
    // Fixed capacity local trials use only velocity references and stored anchors.
    struct TrialRows {
        std::array<Constraint,4> rows;
        unsigned used{};
        void push_back(const Constraint& row){rows.at(used++)=row;}
        auto begin(){return rows.begin();}
        auto end(){return rows.begin()+used;}
    };
    const auto chooseFloorSupport=[&](const detail::FloorSupportQuery& q,const Body& a,const Body& b,
            bool plane_a,double unit,double margin,unsigned substep,unsigned& trial_count) {
        const Body& d=plane_a?b:a;
        const Body& p=plane_a?a:b;
        const Vec3 n=rotate(p.orientation,{0,1,0});
        const double height=dot(d.position-p.position,n);
        const double eps=64*std::numeric_limits<double>::epsilon()*std::max(unit,std::abs(height));
        const Mat3 r=rotationMatrix(d.orientation);
        const Mat3 inertia=r*d.inertia_local*transpose(r);
        const auto energy=[&](Vec3 v,Vec3 w){return .5*(d.mass*dot(v,v)+dot(w,inertia*w));};
        const Vec3 initial=d.linear_velocity+config_.gravity*h;
        const double initial_energy=energy(initial,d.angular_velocity);
        const Mat3 ia=a.worldInverseInertia(),ib=b.worldInverseInertia();
        const ContactKey key{a.id,b.id,a.map.revision(),b.map.revision(),0,ContactKind::QuantizedSdf};
        std::vector<CachedContact> previous;
        for(auto old=solved_impulses.lower_bound(ContactKey{a.id,b.id,0,0,0,ContactKind::QuantizedSdf});
            old!=solved_impulses.end() && old->first.a==a.id && old->first.b==b.id;++old)
            previous.push_back({old->first,old->second});
        ContactManifold chosen;
        double best=-std::numeric_limits<double>::infinity();
        std::uint64_t best_feature=std::numeric_limits<std::uint64_t>::max();
        for(unsigned i=0;i<q.count;++i) {
            const auto& slot=q.contacts[i];
            if(slot.separation<0)continue;
            ContactManifold proposed;
            for(unsigned j=0;j<q.count;++j) {
                const auto& c=q.contacts[j];
                if(c.separation<0 || i==j)proposed.contacts[proposed.count++]=c;
            }
            TrialRows rows;
            hydrate(proposed,a,b,previous,key,unit,margin,substep,rows,false);
            std::sort(rows.begin(),rows.end(),[](const auto& x,const auto& y){return x.key<y.key;});
            Vec3 va=plane_a?a.linear_velocity:initial, vb=plane_a?initial:b.linear_velocity;
            Vec3 wa=a.angular_velocity,wb=b.angular_velocity;
            ++trial_count;
            solveVelocities(rows,[&](BodyId id) {
                return id==a.id?velocityEndpoint(a,va,wa):velocityEndpoint(b,vb,wb);
            },[&](BodyId id)->const Mat3& {return id==a.id?ia:ib;});
            const Vec3 v=plane_a?vb:va,w=plane_a?wb:wa;
            const double e=energy(v,w);
            if(!std::isfinite(e) || e>initial_energy+64*std::numeric_limits<double>::epsilon()*std::max(1.,initial_energy)
               || !std::all_of(rows.begin(),rows.end(),[](const auto& row){
                      return std::isfinite(row.normal_impulse) && row.normal_impulse>=0 && finite(row.tangent);
                  }))continue;
            const Vec3 qn=rotate(conjugate(integrateOrientation(d.orientation,w,h)),n);
            double score=std::numeric_limits<double>::infinity();
            for(unsigned j=0;j<q.count;++j) {
                const auto& c=q.contacts[j];
                const Vec3 local=(plane_a?c.local_b:c.local_a)-d.local_com;
                score=std::min(score,height+dot(v,n)*h+dot(qn,local));
            }
            if(std::isfinite(score) && (score>best+eps ||
                (std::abs(score-best)<=eps && slot.feature_id<best_feature))) {
                best=score;best_feature=slot.feature_id;chosen=proposed;
            }
        }
        return chosen;
    };
    const auto discover=[&](unsigned substep) {
        ++metrics.geometry_refreshes;
        const auto broad_start=Clock::now();
        std::vector<double> travel(count,0);
        std::vector<Aabb> bounds(count);
        std::vector<BodyId> order;
        std::vector<BodyId> planes;
        order.reserve(count);
        std::fill(discovery_penetration.begin(),discovery_penetration.end(),0);
        for(const Body& b:bodies_) {
            if(b.kind==BodyKind::InfinitePlane) {planes.push_back(b.id);continue;}
            if(!b.is_static && !b.sleeping) {
                const double speed=length(b.linear_velocity)+length(b.angular_velocity)*radii[b.id];
                const double motion=(speed+length(config_.gravity)*h)*h;
                const double ratio=motion/b.map.voxelSize();
                metrics.max_motion_ratio=std::max(metrics.max_motion_ratio,ratio);
                if(ratio>config_.max_motion_voxels_per_substep) {
                    throw std::runtime_error("CCD_BUDGET_EXCEEDED: body "+std::to_string(b.id)
                        +" surface travel="+std::to_string(ratio)+" voxels/substep; limit="
                        +std::to_string(config_.max_motion_voxels_per_substep));
                }
                travel[b.id]=motion;
            }
            bounds[b.id]=transformed(b.shape->localBounds(),b.gridTransform())
                .expanded(travel[b.id]+config_.contact_margin_voxels*b.map.voxelSize());
            order.push_back(b.id);
        }
        discovery_travel=travel;
        std::stable_sort(order.begin(),order.end(),[&](BodyId a,BodyId b) {
            return std::tie(bounds[a].min.x,a)<std::tie(bounds[b].min.x,b);
        });
        std::vector<Link> pairs;
        for(std::size_t i=0;i<order.size();++i) {
            const BodyId a=order[i];
            for(std::size_t j=i+1;j<order.size();++j) {
                const BodyId b=order[j];
                if(bounds[b].min.x>bounds[a].max.x)break;
                if(bodies_[a].is_static && bodies_[b].is_static)continue;
                if(bounds[a].overlaps(bounds[b]))pairs.push_back({std::min(a,b),std::max(a,b)});
            }
        }
        // Infinite planes never receive fabricated finite/infinite AABBs.
        // Project each finite expanded bound onto the plane normal only to cull;
        // exact response still scans actual exposed voxel corners in discovery.
        for(const BodyId plane:planes) {
            const Vec3 n=rotate(bodies_[plane].orientation,{0,1,0});
            for(const BodyId id:order)if(!bodies_[id].is_static) {
                const Vec3 center=(bounds[id].min+bounds[id].max)*.5;
                const Vec3 half=(bounds[id].max-bounds[id].min)*.5;
                const double low=dot(n,center-bodies_[plane].position)-dot(abs(n),half);
                if(low<=0)pairs.push_back({std::min(plane,id),std::max(plane,id)});
            }
        }
        std::vector<std::uint8_t> voxel_neighbors;
        std::vector<unsigned> nearby_planes;
        if(config_.research_floor_support) {
            voxel_neighbors.resize(count);
            nearby_planes.resize(count);
            for(const auto& pair:pairs) {
                const auto a_plane=bodies_[pair.a].kind==BodyKind::InfinitePlane;
                const auto b_plane=bodies_[pair.b].kind==BodyKind::InfinitePlane;
                if(!a_plane && !b_plane) {
                    voxel_neighbors[pair.a]=1;voxel_neighbors[pair.b]=1;
                } else {
                    ++nearby_planes[a_plane?pair.b:pair.a];
                }
            }
            for(auto it=floor_epochs.begin();it!=floor_epochs.end();) {
                const auto id=it->first;
                const auto& e=it->second;
                if(id>=count || e.plane>=count || voxel_neighbors[id] || nearby_planes[id]>1 ||
                    bodies_[id].map.revision()!=e.voxel_revision ||
                    bodies_[e.plane].kind!=BodyKind::InfinitePlane ||
                    bodies_[e.plane].map.revision()!=e.plane_revision) {
                    ++metrics.floor_support_exits;
                    it=floor_epochs.erase(it);
                } else ++it;
            }
        }
        std::sort(pairs.begin(),pairs.end());
        // A conservative QUERY graph selects the one set of geometry queries.
        // It does not wake bodies: expanded AABBs can overlap without a contact.
        // Include all supports in an awake component before sorted pair queries,
        // so a late impact cannot wake a sleeper whose floor pair was skipped.
        UnionFind query_uf(count);
        for(const auto& l:links_)
            if(!bodies_[l.a].is_static && !bodies_[l.b].is_static)query_uf.join(l.a,l.b);
        for(const auto& l:pairs)
            if(!bodies_[l.a].is_static && !bodies_[l.b].is_static)query_uf.join(l.a,l.b);
        std::vector<bool> query_active_root(count,false);
        for(const Body& b:bodies_)
            if(!b.is_static && !b.sleeping)query_active_root[query_uf.root(b.id)]=true;
        pairs.erase(std::remove_if(pairs.begin(),pairs.end(),[&](const Link& l) {
            const BodyId dynamic=bodies_[l.a].is_static?l.b:l.a;
            return !query_active_root[query_uf.root(dynamic)];
        }),pairs.end());
        metrics.candidate_pairs=std::max<std::uint64_t>(metrics.candidate_pairs,pairs.size());
        metrics.broadphase_ms+=elapsed(broad_start);

        const auto narrow_start=Clock::now();
        struct StagedPair { Link pair; ContactManifold manifold; bool hidden{},front{}; };
        struct PairResult {
            ContactManifold manifold;
            NarrowphaseStats stats{};
            double elapsed_ms{};
            bool analytic_pair{};
            bool floor_admitted{};
            bool floor_overflow{};
            unsigned floor_trials{};
            bool hidden{};
            std::size_t alert_heap{};
            coverage::Receipt observed;
        };
        std::vector<StagedPair> staged;
        staged.reserve(pairs.size());
        UnionFind wake_uf(count);
        const auto prior=tick_history.prepare(pairs);
        // No task writes World state, shared metrics, query sets or wake graph.
        // All pair-local validity checks belong here, before indexed exception
        // selection, so an earlier invalid-stat pair outranks a later throw.
        const auto queryPair=[&](const Link& pair,std::size_t index) {
            PairResult output;
            const auto pair_start=Clock::now();
            const Body& a=bodies_[pair.a];const Body& b=bodies_[pair.b];
            const double unit=a.kind==BodyKind::InfinitePlane?b.map.voxelSize():
                (b.kind==BodyKind::InfinitePlane?a.map.voxelSize():std::min(a.map.voxelSize(),b.map.voxelSize()));
            const double margin=config_.contact_margin_voxels*unit;
            ManifoldHistory history;
            history.match_distance_m=std::min(.25*unit,margin);
            const ContactKey history_lower{a.id,b.id,0,0,0,ContactKind::QuantizedSdf};
            unsigned floor_rows=0,floor_loaded=0;
            for(auto old=prior.first(index,history_lower);old!=solved_impulses.end()
                && old->first.a==a.id && old->first.b==b.id;++old) {
                if(old->first.revision_a!=a.map.revision() || old->first.revision_b!=b.map.revision())continue;
                if(config_.research_floor_support && old->first.kind==ContactKind::InfinitePlane){
                    ++floor_rows;
                    floor_loaded+=old->second.normal_impulse>0;
                }
                if(history.previous.count>=8)throw std::runtime_error("MANIFOLD_HISTORY_COHORT_OVERFLOW");
                auto& hint=history.previous.contacts[history.previous.count++];
                hint.local_a=old->second.local_a;hint.local_b=old->second.local_b;
                hint.normal=old->second.normal;hint.kind=old->first.kind;hint.feature_id=old->first.feature;
                // The cache owns no current distance. Reduction ignores this
                // field and maps hints to freshly queried, guarded raw rows;
                // neither a cached point nor its depth becomes a response row.
                hint.separation=0;
            }
            const ManifoldHistory* history_view=history.previous.count?&history:nullptr;
            NarrowphaseStats& stats=output.stats;
            const CollisionBodyView view_a{a.shape.get(),a.gridTransform(),a.is_static};
            const CollisionBodyView view_b{b.shape.get(),b.gridTransform(),b.is_static};
            const double discovery_margin=margin+travel[a.id]+travel[b.id];
            ContactManifold& manifold=output.manifold;
            bool& analytic_pair=output.analytic_pair;
            try {
                if(a.kind==BodyKind::InfinitePlane || b.kind==BodyKind::InfinitePlane) {
                    analytic_pair=true;
                    const bool plane_a=a.kind==BodyKind::InfinitePlane;
                    const Body& d=plane_a?b:a;
                    const Body& p=plane_a?a:b;
                    if(!config_.research_floor_support) {
                        manifold=collideInfinitePlane(plane_a?view_b:view_a,p.gridTransform(),
                            plane_a,discovery_margin,stats,margin,history_view);
                    } else {
                        const auto& epochs=std::as_const(floor_epochs);
                        const auto epoch=epochs.find(d.id);
                        detail::FloorSupportQuery q;
                        q.canonical=epoch!=epochs.end() && epoch->second.plane==p.id;
                        q.collect=!d.sleeping && !q.canonical && !voxel_neighbors[d.id] &&
                                  nearby_planes[d.id]==1 && floor_rows==4 && floor_loaded==4;
                        manifold=detail::discoverInfinitePlane(plane_a?view_b:view_a,p.gridTransform(),
                            plane_a,discovery_margin,stats,margin,history_view,&q);
                        output.floor_overflow=q.overflow;
                        if(q.count>3) {
                            const auto selected=chooseFloorSupport(q,a,b,plane_a,unit,margin,substep,output.floor_trials);
                            if(selected.count) {
                                stats.analytic_contacts=stats.analytic_contacts-manifold.count+selected.count;
                                stats.reduced_contacts=stats.reduced_contacts-manifold.count+selected.count;
                                manifold=selected;
                                output.floor_admitted=true;
                            }
                        }
                    }
                } else {
                    // Finite certified voxel floors retain their original domain.
                    const auto plane=tryCollideAnalyticTop(view_a,view_b,discovery_margin,
                        a.is_static?0:config_.max_motion_voxels_per_substep*a.map.voxelSize(),
                        b.is_static?0:config_.max_motion_voxels_per_substep*b.map.voxelSize(),stats,margin,nullptr,history_view);
                    analytic_pair=plane.has_value();
                    // Only collect the same discovery's optional witnesses on a
                    // previously seen, fast dynamic pair. This free speed screen
                    // is an admission heuristic, not a bound on the next pose.
                    const double quantum=CollisionShape::quantization_voxels*unit;
                    const bool inspect=config_.research_linked_rubble && history_view && !plane &&
                        !a.is_static && !b.is_static && h*(length(a.linear_velocity-b.linear_velocity)
                        +radii[a.id]*length(a.angular_velocity)+radii[b.id]*length(b.angular_velocity))
                        +margin>quantum;
                    std::vector<Contact> raw;
                    manifold=plane?*plane:collide(view_a,view_b,discovery_margin,stats,margin,inspect?&raw:nullptr,history_view);
                    output.hidden=inspect && linked_dispatch::hidden(a,b,raw,manifold,h,margin,quantum);
                    output.alert_heap=raw.capacity()*sizeof(Contact);
                    if(config_.research_collision_coverage && !plane) {
                        auto& detail=output.observed;
                        if(coverage::sharp(a,b,radii[a.id],radii[b.id],margin,quantum,h,stats,manifold,detail)) {
                            ++stats.candidate_contacts;
                            ++stats.reduced_contacts;
                        } else if(!history_view) {
                            detail.front=coverage::firstPatch(a,b,margin,quantum,h,manifold);
                        } else if(inspect) {
                            detail.front=coverage::front(a,b,margin,quantum,h,config_.penetration_slop_m,raw,manifold);
                        }
                    }
                }
            } catch(const std::exception& error) {
                throw std::runtime_error("NARROWPHASE_CONTACT_FAILURE: pair="+
                    std::to_string(a.id)+","+std::to_string(b.id)+" "+error.what());
            }
            output.elapsed_ms=elapsed(pair_start);
            validateDiscoveredPair(pair,manifold,stats);
            return output;
        };
        std::size_t batch_history_workspace=0;
        const auto mergePair=[&](const Link& pair,const PairResult& output) {
            tick_history.mark(pair);
            const Body& a=bodies_[pair.a];const Body& b=bodies_[pair.b];
            const auto& manifold=output.manifold;
            ++metrics.narrowphase_pair_calls;
            metrics.narrowphase_plane_pair_calls+=output.analytic_pair;
            metrics.narrowphase_sdf_pair_calls+=!output.analytic_pair;
            metrics.narrowphase_pair_elapsed_ms+=output.elapsed_ms;
            addStats(output.stats);
            metrics.floor_support_trials+=output.floor_trials;
            metrics.floor_support_overflow+=output.floor_overflow;
            if(output.floor_admitted) {
                const bool plane_a=a.kind==BodyKind::InfinitePlane;
                const Body& dynamic=plane_a?b:a;
                const Body& plane=plane_a?a:b;
                floor_epochs.emplace(dynamic.id,FloorEpoch{plane.id,dynamic.map.revision(),plane.map.revision()});
                ++metrics.floor_support_admissions;
            }
            batch_history_workspace=std::max(batch_history_workspace,
                output.stats.manifold_history_workspace_peak_bytes);
            // Every retained row participates in the unchanged contact-based
            // wake closure. Static supports do not join unrelated islands.
            if(manifold.count && !a.is_static && !b.is_static)wake_uf.join(a.id,b.id);
            metrics.blocks.largest_alert_heap=std::max(metrics.blocks.largest_alert_heap,output.alert_heap);
            if(config_.research_collision_coverage) {
                auto& v=metrics.coverage;
                const auto& d=output.observed;
                v.searches+=d.search;v.unsupported+=d.unsupported;v.segment_pairs+=d.pairs;
                if(d.admitted || d.front) {
                    if(!v.edge_rows && !v.fronts){
                        v.first_substep=substep;v.first_a=a.id;v.first_b=b.id;
                        v.event_digest=1469598103934665603ULL;
                    }
                    v.edge_rows+=d.admitted;v.fronts+=d.front;
                    hashWord(v.event_digest,substep);hashWord(v.event_digest,a.id);hashWord(v.event_digest,b.id);
                    hashWord(v.event_digest,d.admitted?1:2);
                }
            }
            staged.push_back({pair,manifold,output.hidden,output.observed.front});
        };
        if(!narrowphase_executor_) {
            // Keep the one-thread path direct and in the original pair order.
            // Its first exception stops discovery immediately.
            for(std::size_t i=0;i<pairs.size();++i)mergePair(pairs[i],queryPair(pairs[i],i));
        } else {
            // Size before launch: each callback owns one ordinary vector
            // element, and neither resizes nor appends any shared container.
            std::vector<PairResult> outputs(pairs.size());
            narrowphase_executor_->parallelFor(pairs.size(),[&](std::size_t index) {
                outputs[index]=queryPair(pairs[index],index);
            });
            for(std::size_t index=0;index<pairs.size();++index)
                mergePair(pairs[index],outputs[index]);
            metrics.narrowphase_task_slot_peak_bytes=std::max(metrics.narrowphase_task_slot_peak_bytes,
                outputs.capacity()*sizeof(PairResult));
        }
        const std::size_t possible_concurrent=std::min<std::size_t>(config_.narrowphase_threads,pairs.size());
        if(batch_history_workspace && possible_concurrent>
            std::numeric_limits<std::size_t>::max()/batch_history_workspace)
            throw std::overflow_error("NARROWPHASE_WORKSPACE_ACCOUNTING_OVERFLOW");
        metrics.narrowphase_history_workspace_bound_bytes=std::max(
            metrics.narrowphase_history_workspace_bound_bytes,batch_history_workspace*possible_concurrent);
        metrics.staged_manifold_peak_bytes=std::max(metrics.staged_manifold_peak_bytes,
                                                    staged.capacity()*sizeof(StagedPair));
        std::vector<bool> awake_root(count,false);
        for(const Body& b:bodies_)
            if(!b.is_static && !b.sleeping)awake_root[wake_uf.root(b.id)]=true;
        for(Body& b:bodies_)
            if(!b.is_static && b.sleeping && awake_root[wake_uf.root(b.id)]) {
                b.sleeping=false;b.sleep_timer=0;++metrics.contact_wake_events;
            }

        std::vector<Constraint> result;
        result.reserve(pairs.size()*4);
        std::uint64_t dynamic_pairs=0;
        const auto by_key=[](const Constraint& a,const Constraint& b){return a.key<b.key;};
        for(std::size_t index=0;index<staged.size();++index) {
            const auto& entry=staged[index];
            const Link& pair=entry.pair;
            const ContactManifold& manifold=entry.manifold;
            const Body& a=bodies_[pair.a];const Body& b=bodies_[pair.b];
            if((a.is_static || a.sleeping) && (b.is_static || b.sleeping)) {
                metrics.discarded_sleeping_contact_rows+=manifold.count;
                continue;
            }
            if(manifold.count && ((!a.is_static && a.sleeping)||(!b.is_static && b.sleeping)))
                throw std::runtime_error("SLEEPING_DYNAMIC_SOLVER_ENDPOINT");
            if(manifold.count && !a.is_static && !b.is_static)++dynamic_pairs;
            const double unit=a.kind==BodyKind::InfinitePlane?b.map.voxelSize():
                (b.kind==BodyKind::InfinitePlane?a.map.voxelSize():std::min(a.map.voxelSize(),b.map.voxelSize()));
            const double margin=config_.contact_margin_voxels*unit;
            const ContactKey pair_key{a.id,b.id,a.map.revision(),b.map.revision(),0,ContactKind::QuantizedSdf};
            const ContactKey lower{a.id,b.id,0,0,0,ContactKind::QuantizedSdf};
            const auto previous=prior.previous(index,lower);
            const auto begin=result.size();
            hydrate(manifold,a,b,previous,pair_key,unit,margin,substep,result,true);
            if(entry.front || (entry.hidden && linked_dispatch::exchanged(a,b,std::span<const Constraint>{result}.subspan(begin)))) {
                // Every retained point carries the flag through canonical sorting.
                for(auto j=begin;j<result.size();++j)result[j].coverage_turnover=true;
            }
            // Sorted, unique pair order is the first part of ContactKey.
            // No row can cross a pair boundary, even with several revisions.
            if constexpr(fixed_work::enabled)
                std::sort(result.begin()+static_cast<std::ptrdiff_t>(begin),result.end(),by_key);
        }
        // The public manifold remains deepest-first for its geometry contract.
        // Solve hydrated rows in stable physical-feature order so a tiny depth
        // crossover cannot reorder otherwise identical warm constraints. Move
        // each complete row, including its associated normal/tangent impulse.
        if constexpr(!fixed_work::enabled)std::sort(result.begin(),result.end(),by_key);
        for(std::size_t i=1;i<result.size();++i)
            if(result[i-1].key==result[i].key)
                throw std::runtime_error("DUPLICATE_CONTACT_CACHE_FEATURE");
        metrics.dynamic_contact_pairs=std::max(metrics.dynamic_contact_pairs,dynamic_pairs);
        metrics.contacts=std::max<std::uint64_t>(metrics.contacts,result.size());
        metrics.total_contact_rows+=result.size();
        tick_history.finish(std::move(pairs));
        metrics.narrowphase_ms+=elapsed(narrow_start);
        return result;
    };

    // Fixed-normal contact constraint. These are transformed stored anchors,
    // not SDF/plane queries or a candidate/manifold refresh. The constant offset
    // preserves the discovery separation despite floating-point anchor rounding.
    const auto updateAnchor=[&](Constraint& row,bool final_reporting=false) {
        const Body& a=bodies_[row.key.a];const Body& b=bodies_[row.key.b];
        const Vec3 ra=rotate(a.orientation,row.contact.local_a-a.local_com);
        const Vec3 rb=rotate(b.orientation,row.contact.local_b-b.local_com);
        row.contact.separation=row.separation_offset+
            dot(a.position-b.position+ra-rb,row.contact.normal);
        if(!std::isfinite(row.contact.separation))
            throw std::runtime_error("NONFINITE_ANCHOR_SEPARATION");
        if(final_reporting)++metrics.final_anchor_updates;
        else ++metrics.position_anchor_updates;
        return row.contact.separation<=row.margin;
    };

    std::vector<Mat3> inverse_inertia(count);
    std::vector<Constraint> final_rows;
    for(unsigned substep=0;substep<config_.substeps;++substep) {
        std::fill(actual_motion.begin(),actual_motion.end(),0);
        std::fill(envelope_exceeded_substep.begin(),envelope_exceeded_substep.end(),false);
        auto constraints=discover(substep);
        if(!floor_epochs.empty()) {
            std::set<BodyId> supported;
            for(const auto& row:constraints)if(row.contact.kind==ContactKind::InfinitePlane) {
                const auto plane_a=bodies_[row.key.a].kind==BodyKind::InfinitePlane;
                const auto id=plane_a?row.key.b:row.key.a,plane=plane_a?row.key.a:row.key.b;
                const auto epoch=floor_epochs.find(id);
                if(epoch!=floor_epochs.end() && epoch->second.plane==plane)supported.insert(id);
            }
            for(auto it=floor_epochs.begin();it!=floor_epochs.end();)
                if(!bodies_[it->first].sleeping && !supported.contains(it->first)) {
                    ++metrics.floor_support_exits;
                    it=floor_epochs.erase(it);
                } else ++it;
        }
        const auto velocity_start=Clock::now();
        for(Body& b:bodies_) {
            inverse_inertia[b.id]=b.worldInverseInertia();
            if(!b.is_static && !b.sleeping)b.linear_velocity+=config_.gravity*h;
        }
        if(fixed_work::enabled && config_.research_contact_blocks) {
            const auto bytes=fixed_work::solve<UnionFind>(constraints,bodies_,inverse_inertia,
                solved_impulses,config_,h,narrowphase_executor_.get(),metrics.blocks,
                velocityEndpoint,tangents,[](std::size_t,const Constraint&){});
            metrics.fixed_velocity_peak_bytes=std::max(metrics.fixed_velocity_peak_bytes,bytes);
        } else {
            if(config_.research_contact_blocks)
                contact_dispatch::initialize<UnionFind>(constraints,bodies_,inverse_inertia,solved_impulses,
                                                          config_,h,narrowphase_executor_.get(),metrics.blocks);
            solveVelocities(constraints,[&](BodyId id) {
                Body& body=bodies_[id];
                return velocityEndpoint(body,body.linear_velocity,body.angular_velocity);
            },[&](BodyId id)->const Mat3& {return inverse_inertia[id];});
        }
        tick_history.advance(constraints,[&](const ContactKey& key) {
            const Body& a=bodies_[key.a];const Body& b=bodies_[key.b];
            return (a.is_static||a.sleeping) && (b.is_static||b.sleeping)
                && !tick_history.queried({key.a,key.b})
                && key.revision_a==a.map.revision() && key.revision_b==b.map.revision();
        },[&](const Constraint& c) {
            if(!bodies_[c.key.a].is_static && !bodies_[c.key.b].is_static && c.normal_impulse>0)
                dynamic_impulse_pairs.emplace(c.key.a,c.key.b);
        });
        for(Body& b:bodies_)if(!b.is_static && !b.sleeping) {
            const Vec3 translation=b.linear_velocity*h;
            const Vec3 rotation=b.angular_velocity*h;
            recordMotion(b,translation,rotation,substep,"integration");
            b.position+=translation;
            const Mat3 r0=rotationMatrix(b.orientation);
            const Vec3 momentum=(r0*b.inertia_local*transpose(r0))*b.angular_velocity;
            b.orientation=integrateOrientation(b.orientation,b.angular_velocity,h);
            b.angular_velocity=b.worldInverseInertia()*momentum;
        }
        metrics.solver_ms+=elapsed(velocity_start);

        // Only dynamic endpoints of actual solver rows share a scale. A common
        // static floor must not merge unrelated bodies into a single island.
        const auto position_island_start=Clock::now();
        UnionFind position_uf(count);
        for(const auto& c:constraints)
            if(!bodies_[c.key.a].is_static && !bodies_[c.key.b].is_static)
                position_uf.join(c.key.a,c.key.b);
        // Named position workspace, including actual/virtual path telemetry and
        // the inverse-inertia buffer reused from the velocity solve. No row or
        // geometry cache is allocated by the position stage.
        metrics.position_workspace_peak_bytes=std::max(metrics.position_workspace_peak_bytes,
            (position_translation.capacity()+position_rotation.capacity()
             +position_virtual_translation.capacity()+position_virtual_rotation.capacity()
             +position_island_scale.capacity())*sizeof(double)
            +(position_displacement.capacity()+position_angle.capacity())*sizeof(Vec3)
            +position_uf.parent.capacity()*sizeof(std::size_t)+inverse_inertia.capacity()*sizeof(Mat3));
        metrics.solver_ms+=elapsed(position_island_start);
        // Split position solve in temporary displacements. Each sweep freezes
        // the physical poses, full inertia and contact Jacobians, then commits
        // one combined rigid update per body. Opposing rows may cancel before
        // any pose actually moves; their full virtual path remains observable.
        for(unsigned iteration=0;iteration<config_.position_iterations;++iteration) {
            const auto position_start=Clock::now();
            std::fill(position_displacement.begin(),position_displacement.end(),Vec3{});
            std::fill(position_angle.begin(),position_angle.end(),Vec3{});
            std::fill(position_island_scale.begin(),position_island_scale.end(),1);
            for(const Body& b:bodies_)inverse_inertia[b.id]=b.worldInverseInertia();
            for(auto& c:constraints) {
                (void)updateAnchor(c);
                const Body& a=bodies_[c.key.a];const Body& b=bodies_[c.key.b];
                const auto delta=projectPositionRow(a,b,c.contact,inverse_inertia[a.id],inverse_inertia[b.id],
                    position_displacement[a.id],position_displacement[b.id],
                    position_angle[a.id],position_angle[b.id],radii[a.id],radii[b.id],config_);
                if(!delta.active)continue;
                ++metrics.position_correction_count;
                metrics.max_position_correction_m=std::max(metrics.max_position_correction_m,delta.scalar_correction);
                metrics.max_position_virtual_surface_motion_m=std::max(metrics.max_position_virtual_surface_motion_m,
                    delta.max_surface_motion);
                if(!a.is_static) {
                    position_displacement[a.id]+=delta.translation_a;
                    position_angle[a.id]+=delta.rotation_a;
                    position_virtual_translation[a.id]+=length(delta.translation_a);
                    position_virtual_rotation[a.id]+=length(delta.rotation_a);
                }
                if(!b.is_static) {
                    position_displacement[b.id]+=delta.translation_b;
                    position_angle[b.id]+=delta.rotation_b;
                    position_virtual_translation[b.id]+=length(delta.translation_b);
                    position_virtual_rotation[b.id]+=length(delta.rotation_b);
                }
            }
            for(const Body& b:bodies_)if(!b.is_static) {
                const double surface=length(position_displacement[b.id])+radii[b.id]*length(position_angle[b.id]);
                if(!std::isfinite(surface) || !std::isfinite(position_virtual_translation[b.id])
                    || !std::isfinite(position_virtual_rotation[b.id]))
                    throw std::runtime_error("NONFINITE_POSITION_ACCUMULATION");
                if(surface>config_.max_position_surface_motion_m) {
                    const auto island=position_uf.root(b.id);
                    position_island_scale[island]=std::min(position_island_scale[island],
                        config_.max_position_surface_motion_m/surface);
                }
            }
            for(std::size_t island=0;island<count;++island)if(position_island_scale[island]<1) {
                if(!(position_island_scale[island]>0) || !std::isfinite(position_island_scale[island]))
                    throw std::runtime_error("INVALID_POSITION_ISLAND_SCALE");
                ++metrics.position_island_scale_events;
                metrics.min_position_island_scale=std::min(metrics.min_position_island_scale,
                    position_island_scale[island]);
            }
            for(Body& b:bodies_)if(!b.is_static) {
                const double scale=position_island_scale[position_uf.root(b.id)];
                const Vec3 translation=position_displacement[b.id]*scale;
                const Vec3 rotation=position_angle[b.id]*scale;
                if(lengthSquared(translation)==0 && lengthSquared(rotation)==0)continue;
                ++metrics.position_body_updates;
                position_translation[b.id]+=length(translation);
                position_rotation[b.id]+=length(rotation);
                metrics.max_position_surface_motion_m=std::max(metrics.max_position_surface_motion_m,
                    length(translation)+radii[b.id]*length(rotation));
                metrics.max_position_rotation_rad=std::max(metrics.max_position_rotation_rad,length(rotation));
                recordMotion(b,translation,rotation,substep,"position_island");
                b.position+=translation;
                b.orientation=integrateRotation(b.orientation,rotation);
            }
            metrics.solver_ms+=elapsed(position_start);
            validateFinite();
        }
        if(substep+1==config_.substeps)final_rows=std::move(constraints);
    }

    // Final telemetry/links/cache use the last discovered fixed anchors. This
    // residual is not a geometric penetration bound; independent SAT and exact
    // plane observers remain separate acceptance measurements.
    const auto finish_start=Clock::now();
    std::vector<Link> final_links;
    for(const Link& l:links_)
        if((bodies_[l.a].is_static || bodies_[l.a].sleeping)
            && (bodies_[l.b].is_static || bodies_[l.b].sleeping))final_links.push_back(l);
    cache_.clear();
    for(const auto& [k,value]:solved_impulses) {
        const Body& a=bodies_[k.a];const Body& b=bodies_[k.b];
        if((a.is_static || a.sleeping) && (b.is_static || b.sleeping)
            && k.revision_a==a.map.revision() && k.revision_b==b.map.revision())
            cache_.emplace(k,value);
    }
    std::vector<double> body_penetration(count,0);
    for(auto& c:final_rows) {
        if(!updateAnchor(c,true))continue;
        ++metrics.final_retained_contacts;
        const double penetration=std::max(0.0,-c.contact.separation);
        metrics.max_penetration=std::max(metrics.max_penetration,penetration);
        body_penetration[c.key.a]=std::max(body_penetration[c.key.a],penetration);
        body_penetration[c.key.b]=std::max(body_penetration[c.key.b],penetration);
        if(c.contact.separation<=c.margin) {
            final_links.push_back({c.key.a,c.key.b});
            // final_rows already own the last velocity solve's impulse. Do not
            // match or warm-apply it again while retaining the final anchors.
            cache_[c.key]={c.contact.normal,c.tangent,c.normal_impulse,c.contact.local_a,c.contact.local_b};
        }
    }
    std::sort(final_links.begin(),final_links.end());
    final_links.erase(std::unique(final_links.begin(),final_links.end()),final_links.end());
    links_=std::move(final_links);
    metrics.dynamic_impulse_pairs=dynamic_impulse_pairs.size();
    UnionFind sleep_uf(count);
    for(const auto& l:links_)
        if(!bodies_[l.a].is_static && !bodies_[l.b].is_static)sleep_uf.join(l.a,l.b);
    std::vector<bool> supported(count,false);
    for(const auto& l:links_) {
        if(bodies_[l.a].is_static)supported[sleep_uf.root(l.b)]=true;
        if(bodies_[l.b].is_static)supported[sleep_uf.root(l.a)]=true;
    }
    std::vector<double> quiet_time(count,std::numeric_limits<double>::infinity());
    for(Body& b:bodies_)if(!b.is_static) {
        const double speed=length(b.linear_velocity),angular=length(b.angular_velocity);
        const double correction_speed=position_translation[b.id]/dt;
        const double correction_angular=position_rotation[b.id]/dt;
        metrics.max_linear_speed=std::max(metrics.max_linear_speed,speed);
        metrics.max_angular_speed=std::max(metrics.max_angular_speed,angular);
        metrics.max_position_linear_rate=std::max(metrics.max_position_linear_rate,correction_speed);
        metrics.max_position_angular_rate=std::max(metrics.max_position_angular_rate,correction_angular);
        metrics.max_position_virtual_linear_rate=std::max(metrics.max_position_virtual_linear_rate,
            position_virtual_translation[b.id]/dt);
        metrics.max_position_virtual_angular_rate=std::max(metrics.max_position_virtual_angular_rate,
            position_virtual_rotation[b.id]/dt);
        const bool quiet=speed<config_.sleep_linear_speed && angular<config_.sleep_angular_speed
            && correction_speed<config_.sleep_linear_speed && correction_angular<config_.sleep_angular_speed
            && body_penetration[b.id]<=2*config_.penetration_slop_m
            && discovery_penetration[b.id]<=2*config_.penetration_slop_m
            && envelope_valid_tick[b.id]
            && (supported[sleep_uf.root(b.id)] || lengthSquared(config_.gravity)==0);
        if(!quiet || !config_.sleep_enabled)b.sleep_timer=0;
        else if(!b.sleeping)b.sleep_timer+=dt;
        quiet_time[sleep_uf.root(b.id)]=std::min(quiet_time[sleep_uf.root(b.id)],b.sleep_timer);
    }
    for(Body& b:bodies_)if(!b.is_static) {
        if(config_.sleep_enabled && quiet_time[sleep_uf.root(b.id)]>=config_.sleep_quiet_time) {
            b.sleeping=true;b.linear_velocity={};b.angular_velocity={};
        }
        if(b.sleeping)++metrics.sleeping_bodies;else ++metrics.active_bodies;
    }
    ++tick_;
    metrics.solver_ms+=elapsed(finish_start);
    if(metrics.geometry_refreshes!=config_.substeps || metrics.candidate_refresh_passes
       || metrics.position_sdf_queries || metrics.final_sdf_queries || metrics.analytic_refresh_queries)
        throw std::runtime_error("SINGLE_DISCOVERY_ARCHITECTURE_VIOLATION");
    const auto cold_rows=metrics.warm_cold_no_pair+metrics.warm_cold_revision
        +metrics.warm_cold_separated+metrics.warm_cold_kind+metrics.warm_cold_normal
        +metrics.warm_cold_anchor+metrics.warm_cold_conflict;
    if(metrics.warm_hits+cold_rows!=metrics.total_contact_rows
        || metrics.warm_exact_hits+metrics.warm_geometric_hits!=metrics.warm_hits
        || metrics.warm_dynamic_hits>metrics.dynamic_contact_rows
        || metrics.warm_optimized_hits>metrics.optimized_contact_rows
        || metrics.warm_positive_impulse_hits>metrics.warm_hits)
        throw std::runtime_error("CONTACT_CACHE_ACCOUNTING_MISMATCH");
    // Report this named transient allocation as well as persistent engine data.
    // Other general allocator overhead remains observable through process RSS.
    metrics.narrowphase_executor_bytes=narrowphase_executor_?narrowphase_executor_->memoryBytes():0;
    // The per-pair history maximum remains a diagnostic. Count the declared
    // concurrency bound instead, once. Other collision temporaries, OS thread
    // stacks and allocator overhead remain outside these named capacities.
    metrics.fixed_history_peak_bytes=tick_history.peakBytes();
    // Aggregate conservative bounds: at most one active graph per seven
    // distinct dynamics, at most one raw survey per discovery worker.
    if(config_.research_linked_rubble)
        metrics.blocks.dispatch_peak_bytes+=metrics.blocks.largest_graph_heap*(count/7)
            +metrics.blocks.largest_alert_heap*config_.narrowphase_threads;
    metrics.memory_bytes=memoryBytes()+metrics.staged_manifold_peak_bytes+metrics.position_workspace_peak_bytes
        +metrics.narrowphase_task_slot_peak_bytes+metrics.narrowphase_history_workspace_bound_bytes
        +metrics.blocks.dispatch_peak_bytes+metrics.fixed_history_peak_bytes+metrics.fixed_velocity_peak_bytes;
    floor_epochs_=std::move(floor_epochs);
    metrics.tick_ms=elapsed(tick_start);
    return metrics;
}

void World::captureBaseline() {
    baseline_ = {};
    baseline_.valid = true;
    baseline_.config = config_;
    baseline_.tick = tick_;
    baseline_.next_sequence = next_sequence_;
    baseline_.cache = cache_;
    baseline_.floor_epochs = floor_epochs_;
    baseline_.links = links_;
    baseline_.events = events_;
    baseline_.bodies.reserve(bodies_.size());
    for (auto& b : bodies_) {
        b.map.captureBaseline();
        baseline_.bodies.push_back({b.position, b.linear_velocity, b.angular_velocity, b.local_com,
            b.orientation, b.is_static, b.sleeping, b.sleep_timer, b.mass, b.inv_mass,
            b.inertia_local, b.inv_inertia_local, b.shape, b.kind});
    }
}
void World::resetBaseline() {
    if (!baseline_.valid) throw std::logic_error("no World baseline captured");
    if (bodies_.size() < baseline_.bodies.size()) throw std::logic_error("baseline body deletion unsupported");
    bodies_.resize(baseline_.bodies.size());
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        Body& b = bodies_[i]; const BodyState& s = baseline_.bodies[i];
        b.map.resetBaseline();
        b.position=s.position; b.linear_velocity=s.linear_velocity; b.angular_velocity=s.angular_velocity;
        b.local_com=s.local_com; b.orientation=s.orientation; b.is_static=s.is_static;
        b.sleeping=s.sleeping; b.sleep_timer=s.sleep_timer; b.mass=s.mass; b.inv_mass=s.inv_mass;
        b.inertia_local=s.inertia_local; b.inv_inertia_local=s.inv_inertia_local; b.shape=s.shape;
        b.kind=s.kind;
    }
    config_ = baseline_.config;
    tick_ = baseline_.tick;
    next_sequence_ = baseline_.next_sequence;
    cache_ = baseline_.cache;
    floor_epochs_ = baseline_.floor_epochs;
    links_ = baseline_.links;
    events_ = baseline_.events;
}
std::uint64_t World::stateHash() const {
    std::uint64_t hash = 1469598103934665603ULL;
    hashWord(hash, tick_); hashWord(hash, next_sequence_); hashWord(hash, bodies_.size());
    // Thread count/scheduler state affect execution only, not this physical hash.
    hashDouble(hash, config_.fixed_dt); hashWord(hash, config_.substeps);
    hashWord(hash, config_.velocity_iterations); hashWord(hash, config_.position_iterations);
    hashVec(hash, config_.gravity); hashDouble(hash, config_.friction); hashDouble(hash, config_.restitution);
    hashWord(hash, config_.sleep_enabled); hashDouble(hash, config_.sleep_linear_speed);
    hashDouble(hash, config_.sleep_angular_speed); hashDouble(hash, config_.sleep_quiet_time);
    hashDouble(hash, config_.penetration_slop_m); hashDouble(hash, config_.contact_margin_voxels);
    hashDouble(hash, config_.position_relaxation);hashDouble(hash, config_.max_position_correction_m);
    hashDouble(hash, config_.max_position_surface_motion_m);
    hashDouble(hash, config_.max_motion_voxels_per_substep);
    if(config_.research_contact_blocks)hashWord(hash,0x5052503032523441ULL); // PRP02R4A
    if(config_.research_load_horizon)hashWord(hash,0x5052503032523442ULL); // PRP02R4B
    if(config_.research_linked_rubble)hashWord(hash,0x5052503033503041ULL); // PRP03P0A
    for (const auto& b : bodies_) {
        hashWord(hash, b.id); hashWord(hash, b.map.stateHash()); hashWord(hash, b.map.revision());
        hashWord(hash, static_cast<std::uint64_t>(b.kind));
        hashVec(hash, b.position); hashQuat(hash, b.orientation);
        hashVec(hash, b.linear_velocity); hashVec(hash, b.angular_velocity); hashVec(hash, b.local_com);
        hashWord(hash, b.is_static); hashWord(hash, b.sleeping); hashDouble(hash, b.sleep_timer);
        hashDouble(hash, b.mass); hashDouble(hash, b.inv_mass);
        for (double v : b.inertia_local.a) hashDouble(hash, v);
        for (double v : b.inv_inertia_local.a) hashDouble(hash, v);
    }
    hashWord(hash, cache_.size());
    for (const auto& [k,v] : cache_) {
        hashWord(hash,k.a); hashWord(hash,k.b); hashWord(hash,k.revision_a); hashWord(hash,k.revision_b);
        hashWord(hash,k.feature); hashWord(hash,static_cast<std::uint64_t>(k.kind));
        hashVec(hash,v.normal); hashVec(hash,v.tangent); hashDouble(hash,v.normal_impulse);
        hashVec(hash,v.local_a); hashVec(hash,v.local_b);
    }
    if(!floor_epochs_.empty()){
        hashWord(hash,0x464c4f4f5245504fULL);
        hashWord(hash,floor_epochs_.size());
        for(const auto& [id,e]:floor_epochs_) {
            hashWord(hash,id);hashWord(hash,e.plane);
            hashWord(hash,e.voxel_revision);hashWord(hash,e.plane_revision);
        }
    }
    hashWord(hash,links_.size());
    for (const auto& l : links_) { hashWord(hash,l.a); hashWord(hash,l.b); }
    hashWord(hash,events_.size());
    for (const auto& e : events_) {
        hashWord(hash,e.tick); hashWord(hash,e.sequence); hashWord(hash,static_cast<std::uint64_t>(e.kind));
        hashWord(hash,e.id); hashVec(hash,e.impulse); hashVec(hash,e.point);
        hashWord(hash,static_cast<std::uint64_t>(e.voxel.x));
        hashWord(hash,static_cast<std::uint64_t>(e.voxel.y));
        hashWord(hash,static_cast<std::uint64_t>(e.voxel.z));
    }
    // Domain-separate the opt-in after all physical state. Comparing
    // hashWord(parent_hash, tag) to this hash preserves the complete
    // state and cache hash when auditing the first causal divergence.
    if(config_.research_collision_coverage)hashWord(hash,0x5052503034433031ULL); // PRP04C01
    return hash;
}
std::size_t World::memoryBytes() const {
    // Owned capacities; allocator/node overhead and transient step workspaces are
    // not an RSS measurement. The benchmark records OS peak RSS separately.
    std::size_t bytes = sizeof(World) + bodies_.capacity()*sizeof(Body)
        + events_.capacity()*sizeof(Event) + links_.capacity()*sizeof(Link)
        + baseline_.bodies.capacity()*sizeof(BodyState) + baseline_.events.capacity()*sizeof(Event)
        + baseline_.links.capacity()*sizeof(Link)
        + (cache_.size()+baseline_.cache.size())*(sizeof(ContactKey)+sizeof(CachedImpulse));
    bytes+=(floor_epochs_.size()+baseline_.floor_epochs.size())*(sizeof(BodyId)+sizeof(FloorEpoch));
    if(narrowphase_executor_)bytes+=narrowphase_executor_->memoryBytes();
    std::set<const CollisionShape*> counted;
    for (const auto& b : bodies_) {
        bytes += b.map.memoryBytes()-sizeof(BrickMap); // Body capacity already counts the value object.
        if (b.shape && counted.insert(b.shape.get()).second) bytes += b.shape->memoryBytes();
    }
    for (const auto& b : baseline_.bodies)
        if (b.shape && counted.insert(b.shape.get()).second) bytes += b.shape->memoryBytes();
    return bytes;
}

} // namespace voxics
