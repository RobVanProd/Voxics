#include "voxics/collision.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace voxics {
namespace {
constexpr std::uint64_t reverse_bit=std::uint64_t{1}<<63;

void validateTransform(Transform transform) {
    if(!finite(transform.position)||!finite(transform.rotation))
        throw std::invalid_argument("nonfinite analytical collision transform");
    const Quat q=transform.rotation;
    const double norm_squared=q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z;
    if(std::abs(norm_squared-1)>64*std::numeric_limits<double>::epsilon())
        throw std::invalid_argument("nonunit analytical collision rotation");
}

void validateView(const CollisionBodyView& view) {
    if(!view.shape)throw std::invalid_argument("null analytical collision shape");
    validateTransform(view.transform);
}

Transform relativeTransform(const CollisionBodyView& source,const CollisionBodyView& target) {
    return {target.transform.inverse(source.transform.position),
            conjugate(target.transform.rotation)*source.transform.rotation};
}

bool eligible(const CollisionBodyView& source,const CollisionBodyView& target,double motion_bound) {
    if(source.is_static || !target.is_static || !target.shape->solidCuboid()
       || source.shape->surfaceSamples().empty())return false;
    const Vec3 extent=target.shape->gridExtents();
    const Aabb bounds=transformed(source.shape->localBounds(),relativeTransform(source,target))
                         .expanded(motion_bound);
    if(!finite(bounds.min)||!finite(bounds.max)||!finite(extent))
        throw std::runtime_error("ANALYTIC_TOP_NONFINITE_DOMAIN");
    // This allowance only selects fallback near the finite domain boundary;
    // it never changes the physical plane, penetration slop or allowed motion.
    const double scale=std::max({extent.x,extent.y,extent.z,
        std::abs(bounds.min.x),std::abs(bounds.min.y),std::abs(bounds.min.z),
        std::abs(bounds.max.x),std::abs(bounds.max.y),std::abs(bounds.max.z),
        source.shape->voxelSize(),target.shape->voxelSize(),motion_bound});
    const double rounding=64*std::numeric_limits<double>::epsilon()*scale;
    return bounds.min.x>rounding && bounds.max.x<extent.x-rounding
        && bounds.min.z>rounding && bounds.max.z<extent.z-rounding
        && bounds.min.y>rounding;
}

void updatePlaneRow(Contact& contact,const CollisionBodyView& a,const CollisionBodyView& b) {
    const bool reverse=(contact.feature_id&reverse_bit)!=0;
    const auto& source=reverse?b:a;
    const auto& target=reverse?a:b;
    const Vec3 source_local=reverse?contact.local_b:contact.local_a;
    const Vec3 p=relativeTransform(source,target).apply(source_local);
    const Vec3 extent=target.shape->gridExtents();
    if(!finite(p) || !(p.x>0 && p.x<extent.x && p.z>0 && p.z<extent.z && p.y>0))
        throw std::runtime_error("ANALYTIC_TOP_SOURCE_DOMAIN_EXCEEDED");
    const Vec3 anchor{p.x,extent.y,p.z};
    const Vec3 normal=rotate(target.transform.rotation,{0,1,0});
    contact.separation=p.y-extent.y;
    contact.normal=reverse?-normal:normal;
    if(reverse)contact.local_a=anchor;
    else contact.local_b=anchor;
}
} // namespace

std::optional<ContactManifold> tryCollideAnalyticTop(
    const CollisionBodyView& a,const CollisionBodyView& b,double margin,
    double motion_bound_a,double motion_bound_b,NarrowphaseStats& stats,double priority_margin,
    std::vector<Contact>* candidates_out,const ManifoldHistory* history) {
    validateView(a);validateView(b);
    if(!std::isfinite(margin)||margin<0 || std::isnan(priority_margin)||priority_margin<0
       || !std::isfinite(motion_bound_a)||motion_bound_a<0
       || !std::isfinite(motion_bound_b)||motion_bound_b<0)
        throw std::invalid_argument("invalid analytical collision margin or motion bound");
    if(a.is_static==b.is_static)return std::nullopt;
    const bool reverse=a.is_static;
    const auto& source=reverse?b:a;
    const auto& target=reverse?a:b;
    const double motion_bound=reverse?motion_bound_b:motion_bound_a;
    if(!eligible(source,target,motion_bound))return std::nullopt;
    ++stats.analytic_pairs;
    const Transform relative=relativeTransform(source,target);
    const Vec3 normal=rotate(target.transform.rotation,{0,1,0});
    const double top=target.shape->gridExtents().y;
    std::vector<Contact> candidates;
    candidates.reserve(32);
    for(const SurfaceSample& sample:source.shape->surfaceSamples()) {
        if(!sample.is_corner)continue;
        ++stats.analytic_queries;
        const Vec3 p=relative.apply(sample.local_position);
        const double distance=p.y-top;
        if(distance>margin)continue;
        Contact contact;
        contact.kind=ContactKind::AnalyticTop;
        contact.feature_id=sample.feature_id|(reverse?reverse_bit:0);
        contact.separation=distance;
        const Vec3 anchor{p.x,top,p.z};
        if(reverse) {
            contact.local_a=anchor;
            contact.local_b=sample.local_position;
            contact.normal=-normal;
        } else {
            contact.local_a=sample.local_position;
            contact.local_b=anchor;
            contact.normal=normal;
        }
        candidates.push_back(contact);
    }
    stats.candidate_contacts+=candidates.size();
    if(candidates_out)*candidates_out=candidates;
    auto manifold=reduceContacts(candidates,a.transform,stats,std::min(priority_margin,margin),history);
    stats.analytic_contacts+=manifold.count;
    return manifold;
}

void refreshAnalyticTopContact(Contact& contact,const CollisionBodyView& a,
                               const CollisionBodyView& b,NarrowphaseStats& stats) {
    validateView(a);validateView(b);
    if(contact.kind!=ContactKind::AnalyticTop)
        throw std::invalid_argument("analytical refresh requires AnalyticTop contact");
    const bool reverse=(contact.feature_id&reverse_bit)!=0;
    const auto& source=reverse?b:a;
    const auto& target=reverse?a:b;
    if(!eligible(source,target,0))
        throw std::runtime_error("ANALYTIC_TOP_DOMAIN_EXCEEDED: finite static slab certificate no longer applies");
    ++stats.analytic_queries;
    ++stats.analytic_refresh_queries;
    updatePlaneRow(contact,a,b);
}

ContactManifold collideInfinitePlane(
    const CollisionBodyView& voxel,Transform plane_pose,bool plane_is_a,
    double margin,NarrowphaseStats& stats,double priority_margin,const ManifoldHistory* history) {
    validateView(voxel);
    validateTransform(plane_pose);
    if(voxel.is_static)
        throw std::invalid_argument("infinite plane discovery requires a dynamic voxel body");
    if(!std::isfinite(margin)||margin<0 || std::isnan(priority_margin)||priority_margin<0)
        throw std::invalid_argument("invalid infinite plane collision margin");
    ++stats.analytic_pairs;
    const Transform relative{plane_pose.inverse(voxel.transform.position),
        conjugate(plane_pose.rotation)*voxel.transform.rotation};
    const Vec3 normal=rotate(plane_pose.rotation,{0,1,0});
    std::vector<Contact> candidates;
    candidates.reserve(32);
    for(const SurfaceSample& sample:voxel.shape->surfaceSamples()) {
        if(!sample.is_corner)continue;
        ++stats.analytic_queries;
        const Vec3 p=relative.apply(sample.local_position);
        if(!finite(p))throw std::runtime_error("INFINITE_PLANE_NONFINITE_CORNER");
        if(p.y>margin)continue;
        Contact contact;
        contact.kind=ContactKind::InfinitePlane;
        contact.feature_id=sample.feature_id|(plane_is_a?reverse_bit:0);
        contact.separation=p.y;
        const Vec3 anchor{p.x,0,p.z};
        if(plane_is_a) {
            contact.local_a=anchor;
            contact.local_b=sample.local_position;
            contact.normal=-normal;
        } else {
            contact.local_a=sample.local_position;
            contact.local_b=anchor;
            contact.normal=normal;
        }
        candidates.push_back(contact);
    }
    stats.candidate_contacts+=candidates.size();
    auto manifold=reduceContacts(candidates,plane_is_a?plane_pose:voxel.transform,
                                 stats,std::min(priority_margin,margin),history);
    stats.analytic_contacts+=manifold.count;
    return manifold;
}

} // namespace voxics
