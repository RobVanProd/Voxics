// Read-only static diagnosis of frozen Attempt 1 530bad5. No World::step calls.
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "fixtures/cycle2_pair.hpp"
#include "../reports/cycle3-final-failure-fixture.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace voxics;
namespace {
const char* phase="unset";
unsigned cone_failures=0;
void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
void near(double value,double expected,double tolerance,const char* message) {
    require(std::isfinite(value)&&std::abs(value-expected)<=tolerance,message);
}
BrickMap cubeMap() {
    BrickMap map({5,5,5},.1);
    for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x)map.setVoxel(x,y,z,1);
    return map;
}
unsigned incidentMask(const BrickMap& map,Vec3 point) {
    unsigned mask=0;
    const double h=map.voxelSize(),tolerance=1e-10*h;
    for(const auto cell:map.surfaceVoxels())for(unsigned axis=0;axis<3;++axis)for(int side:{1,-1}) {
        auto neighbor=cell;neighbor[axis]+=side;
        if(map.occupied(neighbor))continue;
        const double plane=(cell[axis]+(side>0?1:0))*h;
        if(std::abs(point[axis]-plane)>tolerance)continue;
        bool inside=true;
        for(unsigned k=0;k<3;++k)if(k!=axis)
            inside=inside&&point[k]>=cell[k]*h-tolerance&&point[k]<=(cell[k]+1)*h+tolerance;
        if(inside)mask|=1U<<(2*axis+(side>0?0:1));
    }
    return mask;
}
double coneScore(unsigned mask,Vec3 outward) {
    double score=0;
    for(unsigned axis=0;axis<3;++axis) {
        if(mask&(1U<<(2*axis+(outward[axis]>=0?0:1))))score+=outward[axis]*outward[axis];
    }
    return score;
}
struct Result {
    ContactManifold manifold;
    NarrowphaseStats stats;
    std::vector<Contact> raw;
};
Result contacts(const World& w,bool reverse=false,double margin=.025) {
    const Body& a=w.body(reverse?1:0),&b=w.body(reverse?0:1);
    Result r;
    r.manifold=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},
                       margin,r.stats,margin,&r.raw);
    require(r.stats.invalid_gradients==0&&r.stats.saturated_queries==0&&r.stats.outside_band_queries==0
            &&r.stats.projection_failures==0&&r.stats.compatible_exit_failures==0,
            "static fixture has an unresolved collision query");
    require(r.manifold.count>0&&r.manifold.count<=8,"static overlap lost its contact manifold");
    const double cosine=std::cos(5.0*3.14159265358979323846/180.0);
    for(const auto& c:r.raw) {
        const Vec3 pa=a.gridTransform().apply(c.local_a),pb=b.gridTransform().apply(c.local_b);
        near(length(c.normal),1,1e-10,"normal is not a unit vector");
        near(dot(pa-pb,c.normal),c.separation,1e-10,"anchors do not reconstruct the signed constraint");
        const bool source_is_b=c.feature_id>>63;
        const Body& source=source_is_b?b:a,&target=source_is_b?a:b;
        const Vec3 source_point=source_is_b?c.local_b:c.local_a,target_point=source_is_b?c.local_a:c.local_b;
        const unsigned mask=incidentMask(source.map,source_point);
        require(mask!=0,"source anchor is not on an independently exposed voxel feature");
        const Vec3 outward=inverseRotate(source.orientation,source_is_b?c.normal:-c.normal);
        if(coneScore(mask,outward)<cosine*cosine-1e-12) {
            ++cone_failures;
            std::cout<<std::setprecision(17)<<"CONE_FAILURE phase="<<phase<<" reverse_pair="<<reverse
              <<" id="<<c.feature_id<<" source_is_b="<<source_is_b<<" source_id="<<source.id
              <<" source_local="<<source_point.x<<','<<source_point.y<<','<<source_point.z
              <<" target_local="<<target_point.x<<','<<target_point.y<<','<<target_point.z
              <<" normal="<<c.normal.x<<','<<c.normal.y<<','<<c.normal.z
              <<" outward_source="<<outward.x<<','<<outward.y<<','<<outward.z
              <<" independent_mask="<<mask<<" score="<<coneScore(mask,outward)<<" required="<<cosine*cosine
              <<" separation="<<c.separation<<'\n';
            const auto family=c.feature_id&((std::uint64_t{1}<<62)-1);
            if(c.feature_id&(std::uint64_t{1}<<62)) {
                for(const auto& patch:source.shape->surfacePatches())if(patch.feature_id==family) {
                    const Vec3 delta=source_point-patch.origin;
                    const double u=dot(delta,patch.edge_u)/lengthSquared(patch.edge_u);
                    const double v=dot(delta,patch.edge_v)/lengthSquared(patch.edge_v);
                    std::cout<<"PATCH family="<<family<<" origin="<<patch.origin.x<<','<<patch.origin.y<<','<<patch.origin.z
                      <<" u="<<u<<" v="<<v<<" face_mask="<<unsigned(patch.incident_normal_mask)
                      <<" corners="<<unsigned(patch.corner_masks[0])<<','<<unsigned(patch.corner_masks[1])<<','
                      <<unsigned(patch.corner_masks[2])<<','<<unsigned(patch.corner_masks[3])<<'\n';
                }
            } else {
                for(const auto& sample:source.shape->surfaceSamples())if(sample.feature_id==family)
                    std::cout<<"SAMPLE stored_mask="<<unsigned(sample.incident_normal_mask)<<'\n';
            }
        }
        if(c.separation<0) {
            require(incidentMask(target.map,target_point)!=0,
                    "penetrating target anchor is not on an exact exposed voxel boundary");
            const auto q=target.shape->querySdf(target_point);
            near(q.field_value,0,1e-10,"penetrating target anchor is not on the quantized zero surface");
        }
        if(c.feature_id&(std::uint64_t{1}<<62)) {
            const auto family=c.feature_id&((std::uint64_t{1}<<62)-1);
            bool known_patch=false;
            for(const auto& patch:source.shape->surfacePatches())known_patch=known_patch||patch.feature_id==family;
            require(known_patch,"optimized witness lacks a stable source-patch family");
        }
    }
    return r;
}
double depth(const ContactManifold& m) {
    double result=0;
    for(unsigned i=0;i<m.count;++i)result=std::max(result,-m.contacts[i].separation);
    return result;
}
void pairOrdering(const World& w,const Result& forward,double margin=.025) {
    const auto reverse=contacts(w,true,margin);
    near(depth(reverse.manifold),depth(forward.manifold),1e-10,"pair ordering changed deepest support distance");
    require(reverse.raw.size()==forward.raw.size(),"pair ordering changed admitted candidate count");
    for(const auto& row:forward.raw) {
        bool found=false;
        for(const auto& other:reverse.raw) {
            if(length(row.local_a-other.local_b)<1e-10&&length(row.local_b-other.local_a)<1e-10
               &&length(row.normal+other.normal)<1e-10&&std::abs(row.separation-other.separation)<1e-10)
                found=true;
        }
        require(found,"pair ordering lost a reversed geometric constraint");
    }
}
World stack120(Transform common={}) {
    World w;
    const auto add=[&](Vec3 com,Quat q) {
        auto map=cubeMap();const Vec3 local_com=map.massProperties().center;
        const Transform grid{com-rotate(q,local_com),q};
        w.addBody(std::move(map),{common.apply(grid.position),common.rotation*grid.rotation});
    };
    add({0.24214720132209025,0.24779816159707685,0.23270443316805492},{0.999998983634651,-0.00015644888835108668,0.0009380969214613566,0.001062180576153548});
    add({0.23906236652464447,0.7452174351732554,0.2308414205698135},{0.9999962251766985,-0.0009050526470721304,0.0008055887794141413,0.002466077609965645});
    return w;
}
void supportAndCovariance() {
    phase="stack120";
    const World w=stack120();
    const auto r=contacts(w,false,.005);
    near(validateDynamicOverlap(w).max_overlap,.0036444016263610796,1e-10,"tick120 archived geometry changed");
    require(r.manifold.count==4,"flat stack lacks a four-point support manifold");
    require(r.stats.rejected_penetrating_normals>0,"wrong-facing penetrating exits are not diagnosed");
    require(r.stats.compatible_exit_recoveries==0,"flat stack unexpectedly uses an oblique recovery ray");
    for(unsigned i=0;i<r.manifold.count;++i)
        require(r.manifold.contacts[i].normal.y<-.99,"flat stack retained a lateral contact");
    pairOrdering(w,r,.005);
    const Transform common{{.31,-.24,.41},axisAngle({1,2,3},.37)};
    const World moved=stack120(common);
    phase="stack120_common_rotation";
    const auto rotated=contacts(moved,false,.005);
    near(validateDynamicOverlap(moved).max_overlap,validateDynamicOverlap(w).max_overlap,1e-10,
         "rigid transform changed independent overlap");
    near(depth(rotated.manifold),depth(r.manifold),1e-10,"rigid transform changed support depth");
    require(rotated.manifold.count==4,"rigid transform lost a support point");
    const Vec3 support=rotate(common.rotation,{0,-1,0});
    for(unsigned i=0;i<rotated.manifold.count;++i)
        require(dot(rotated.manifold.contacts[i].normal,support)>.99,
                "source-normal admission depends on world up");
}
void archivedRotatedPair() {
    phase="tick329";
    World w;
    w.addBody(cycle2_fixture::mapA(),cycle2_fixture::pose_a);
    w.addBody(cycle2_fixture::mapB(),cycle2_fixture::pose_b);
    near(validateDynamicOverlap(w).max_overlap,cycle2_fixture::expected_sat,1e-10,
         "tick329 archived geometry changed");
    const auto r=contacts(w);
    require(r.manifold.count>=3,"rotated archived pair lacks its recovered contact set");
    require(r.stats.compatible_exit_recoveries>=3,"compatible optimized field directions were not recovered");
    require(r.stats.rejected_penetrating_normals>0,"remaining incompatible penetrating exits are not diagnosed");
    near(depth(r.manifold),.04074085339934585,1e-10,"tick329 recovered first-exit distance changed");
    require(depth(r.manifold)>cycle2_fixture::expected_sat,
            "tick329 contact coverage regressed below the independent frozen depth");
    pairOrdering(w,r);
}
void archivedSupportPair() {
    phase="tick131";
    World w;final_failure_fixture::staticWorst131(w);
    near(validateDynamicOverlap(w).max_overlap,.04064034094060309,1e-10,"tick131 archived geometry changed");
    const auto r=contacts(w);
    require(r.manifold.count==4,"tick131 lost its four source-compatible supports");
    near(depth(r.manifold),.03696048727526141,1e-10,"tick131 lost deepest supported witness");
    for(unsigned i=0;i<r.manifold.count;++i)
        require(r.manifold.contacts[i].normal.y<-.99,"tick131 retained a wrong-facing lateral constraint");
    pairOrdering(w,r);
}
void trueEdgeAndCorner() {
    for(bool corner:{false,true}) {
        phase=corner?"corner":"edge";
        World w;w.addBody(cubeMap(),{});w.addBody(cubeMap(),{{.498,.498,corner?.498:0},{}});
        const double sat=validateDynamicOverlap(w).max_overlap;
        near(sat,.002,1e-10,"constructed edge/corner overlap changed");
        const auto r=contacts(w,false,.005);
        require(r.manifold.count>=(corner?2:3),"real edge/corner contact coverage lost");
        near(depth(r.manifold),sat,1e-10,"real edge/corner penetration missed");
        pairOrdering(w,r,.005);
    }
}
}
int main() {
    try {
        supportAndCovariance();archivedRotatedPair();archivedSupportPair();trueEdgeAndCorner();
        std::cout<<"READ_ONLY_DIAGNOSTIC completed all static cases; cone failures counted separately\n";
        std::cout<<"CONE_FAILURE_COUNT="<<cone_failures<<std::endl;
        return cone_failures?1:0;
    }catch(const std::exception& e){std::cerr<<"FAIL Cycle 5 normals: "<<e.what()<<'\n';return 1;}
}
