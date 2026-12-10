// Read-only geometry audit of the frozen Cycle 4 engine. No World::step calls.
// Re-reduces copied raw candidates after independent incident-face cone checks;
// it does not change collision or solver code and is not a physical candidate.
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "fixtures/cycle2_pair.hpp"
#include "cycle3-final-failure-fixture.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <vector>

using namespace voxics;
namespace voxics {
// Existing read-only friend hook; this observer does not change engine storage.
struct ProjectionCacheTestAccess {
    static SdfQuery raw(const CollisionShape& s,Vec3 p) { return s.evaluateField(p); }
    static SdfQuery trace(const CollisionShape& s,Vec3 p,const SdfQuery& raw) { return s.traceFirstExit(p,raw); }
};
}
namespace {
BrickMap cubeMap() {
    BrickMap map({5,5,5},.1);
    for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x)map.setVoxel(x,y,z,1);
    return map;
}
unsigned incidentMask(const CollisionShape& shape,Vec3 p) {
    unsigned mask=0;
    const double eps=1e-10*shape.voxelSize();
    for(const auto& patch:shape.surfacePatches()) {
        const Vec3 d=p-patch.origin;
        const double uu=lengthSquared(patch.edge_u),vv=lengthSquared(patch.edge_v);
        const double u=dot(d,patch.edge_u)/uu,v=dot(d,patch.edge_v)/vv;
        const Vec3 residual=d-patch.edge_u*u-patch.edge_v*v;
        if(lengthSquared(residual)<=eps*eps && u>=-eps && u<=1+eps && v>=-eps && v<=1+eps)
            mask|=patch.incident_normal_mask;
    }
    return mask;
}
double score(unsigned mask,Vec3 outward) {
    double sum=0;
    for(unsigned axis=0;axis<3;++axis) {
        const unsigned face=2*axis+(outward[axis]>=0?0:1);
        if(mask&(1U<<face))sum+=outward[axis]*outward[axis];
    }
    return sum;
}
bool compatible(unsigned mask,Vec3 outward) {
    const double c=std::cos(5.0*3.14159265358979323846/180.0);
    return score(mask,outward)>=c*c;
}
void row(const Contact& c,const Body& a,const Body& b) {
    const bool reverse=c.feature_id>>63;
    const Body& source=reverse?b:a;
    const Body& target=reverse?a:b;
    const Vec3 ps=reverse?c.local_b:c.local_a,pt=reverse?c.local_a:c.local_b;
    const Vec3 ns=inverseRotate(source.orientation,reverse?c.normal:-c.normal);
    const Vec3 nt=inverseRotate(target.orientation,reverse?-c.normal:c.normal);
    const auto raw=target.shape->querySdf(target.gridTransform().inverse(source.gridTransform().apply(ps)));
    const Vec3 raw_ns=-inverseRotate(source.orientation,rotate(target.orientation,normalized(raw.field_gradient)));
    std::cout<<"{\"id\":"<<c.feature_id<<",\"separation\":"<<c.separation
       <<",\"normal\":["<<c.normal.x<<','<<c.normal.y<<','<<c.normal.z<<"]"
       <<",\"source_mask\":"<<incidentMask(*source.shape,ps)
       <<",\"source_score\":"<<score(incidentMask(*source.shape,ps),ns)
       <<",\"raw_gradient_source_score\":"<<score(incidentMask(*source.shape,ps),raw_ns)
       <<",\"target_mask\":"<<incidentMask(*target.shape,pt)
       <<",\"target_score\":"<<score(incidentMask(*target.shape,pt),nt)<<'}';
}
void audit(const char* name,const World& w,double margin) {
    const Body& a=w.body(0);const Body& b=w.body(1);
    NarrowphaseStats baseline;
    std::vector<Contact> raw,source_only,both,raw_reprojected;
    const auto old=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},margin,baseline,margin,&raw);
    double raw_deep=0,source_deep=0,both_deep=0;
    unsigned penetrating=0,source_penetrating=0,both_penetrating=0,raw_compatible=0,raw_trace_valid=0;
    for(const auto& c:raw) {
        raw_deep=std::max(raw_deep,-c.separation);penetrating+=c.separation<0;
        const bool reverse=c.feature_id>>63;
        const Body& source=reverse?b:a;const Body& target=reverse?a:b;
        const Vec3 ps=reverse?c.local_b:c.local_a,pt=reverse?c.local_a:c.local_b;
        const Vec3 ns=inverseRotate(source.orientation,reverse?c.normal:-c.normal);
        const Vec3 nt=inverseRotate(target.orientation,reverse?-c.normal:c.normal);
        if(compatible(incidentMask(*source.shape,ps),ns)) {
            source_only.push_back(c);source_deep=std::max(source_deep,-c.separation);source_penetrating+=c.separation<0;
            raw_reprojected.push_back(c);
            if(compatible(incidentMask(*target.shape,pt),nt)) {
                both.push_back(c);both_deep=std::max(both_deep,-c.separation);both_penetrating+=c.separation<0;
            }
        } else {
            const Vec3 p=target.gridTransform().inverse(source.gridTransform().apply(ps));
            const auto q=ProjectionCacheTestAccess::raw(*target.shape,p);
            const Vec3 n_world=rotate(target.orientation,q.normal_local);
            if(compatible(incidentMask(*source.shape,ps),-inverseRotate(source.orientation,n_world))) {
                ++raw_compatible;
                const auto traced=ProjectionCacheTestAccess::trace(*target.shape,p,q);
                if(traced.status==SdfStatus::Valid && traced.distance<0) {
                    ++raw_trace_valid;
                    Contact changed=c;changed.normal=reverse?-n_world:n_world;changed.separation=traced.distance;
                    if(reverse)changed.local_a=p-traced.normal_local*traced.distance;
                    else changed.local_b=p-traced.normal_local*traced.distance;
                    raw_reprojected.push_back(changed);
                }
            }
        }
    }
    NarrowphaseStats ss,bs;
    const auto sm=reduceContacts(source_only,a.gridTransform(),ss,margin);
    const auto bm=reduceContacts(both,a.gridTransform(),bs,margin);
    NarrowphaseStats rs;const auto rm=reduceContacts(raw_reprojected,a.gridTransform(),rs,margin);
    std::cout<<"{\"case\":\""<<name<<"\",\"sat_m\":"<<validateDynamicOverlap(w).max_overlap
      <<",\"raw_candidates\":"<<raw.size()<<",\"raw_penetrating\":"<<penetrating<<",\"raw_depth_m\":"<<raw_deep
      <<",\"source_candidates\":"<<source_only.size()<<",\"source_penetrating\":"<<source_penetrating<<",\"source_depth_m\":"<<source_deep
      <<",\"both_candidates\":"<<both.size()<<",\"both_penetrating\":"<<both_penetrating<<",\"both_depth_m\":"<<both_deep
      <<",\"raw_gradient_compatible_rejected\":"<<raw_compatible<<",\"raw_gradient_valid_exits\":"<<raw_trace_valid
      <<",\"old_manifold\":[";
    for(unsigned i=0;i<old.count;++i){if(i)std::cout<<',';row(old.contacts[i],a,b);}
    std::cout<<"],\"source_manifold\":[";
    for(unsigned i=0;i<sm.count;++i){if(i)std::cout<<',';row(sm.contacts[i],a,b);}
    std::cout<<"],\"both_manifold\":[";
    for(unsigned i=0;i<bm.count;++i){if(i)std::cout<<',';row(bm.contacts[i],a,b);}
    std::cout<<"],\"raw_gradient_exit_manifold\":[";
    for(unsigned i=0;i<rm.count;++i){if(i)std::cout<<',';row(rm.contacts[i],a,b);}
    std::cout<<"]}\n";
}
}
int main() {
    std::cout<<std::setprecision(17);
    World w329;
    w329.addBody(cycle2_fixture::mapA(),cycle2_fixture::pose_a);
    w329.addBody(cycle2_fixture::mapB(),cycle2_fixture::pose_b);
    audit("tick329",w329,.025);
    World w131;final_failure_fixture::staticWorst131(w131);audit("tick131",w131,.025);
    World stack;
    const Vec3 local_com{.25,.25,.25};
    const auto add=[&](Vec3 position,Quat orientation) {
        stack.addBody(cubeMap(),{position-rotate(orientation,local_com),orientation});
    };
    add({0.24214720132209025,0.24779816159707685,0.23270443316805492},{0.999998983634651,-0.00015644888835108668,0.0009380969214613566,0.001062180576153548});
    add({0.23906236652464447,0.7452174351732554,0.2308414205698135},{0.9999962251766985,-0.0009050526470721304,0.0008055887794141413,0.002466077609965645});
    audit("stack_tick120",stack,.005);
    World corner;corner.addBody(cubeMap(),{});corner.addBody(cubeMap(),{{.498,.498,.498},{}});audit("true_corner_overlap",corner,.005);
    World edge;edge.addBody(cubeMap(),{});edge.addBody(cubeMap(),{{.498,.498,.0},{}});audit("true_edge_overlap",edge,.005);
}
