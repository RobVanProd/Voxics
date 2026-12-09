#include "voxics/collision.hpp"
#include "fixtures/cycle3_floor.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
namespace {
void require(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
void near(double value,double expected,double tolerance,const char* message) {
    if(!std::isfinite(value)||std::abs(value-expected)>tolerance)
        throw std::runtime_error(std::string(message)+": got "+std::to_string(value)
                                 +", expected "+std::to_string(expected));
}
BrickMap box(IVec3 dimensions,double h=.1) {
    BrickMap map(dimensions,h);
    for(int z=0;z<dimensions.z;++z)for(int y=0;y<dimensions.y;++y)
        for(int x=0;x<dimensions.x;++x)map.setVoxel(x,y,z,1);
    return map;
}
double deepestCornerDistance(const BrickMap& map,const Transform& source,
                             const Transform& slab,double top) {
    double distance=std::numeric_limits<double>::infinity();
    const double h=map.voxelSize();
    // Independent physical reference: all occupied cube corners, without SDF
    // queries, sample metadata, contact reduction, or response from this oracle.
    for(IVec3 v:map.solidVoxels())for(int k=0;k<8;++k) {
        const Vec3 p{(v.x+((k&1)?1:0))*h,(v.y+((k&2)?1:0))*h,(v.z+((k&4)?1:0))*h};
        distance=std::min(distance,slab.inverse(source.apply(p)).y-top);
    }
    return distance;
}
bool onExposedBoundary(const BrickMap& map,Vec3 p) {
    constexpr std::array<IVec3,6> offsets{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
    const double h=map.voxelSize();
    for(IVec3 v:map.solidVoxels())for(unsigned direction=0;direction<6;++direction) {
        if(map.occupied(v+offsets[direction]))continue;
        const unsigned axis=direction/2,u=(axis+1)%3,w=(axis+2)%3;
        const double face=(v[axis]+(direction%2==0?1:0))*h;
        if(std::abs(p[axis]-face)<=1e-12 && p[u]>=v[u]*h-1e-12 && p[u]<=(v[u]+1)*h+1e-12
           && p[w]>=v[w]*h-1e-12 && p[w]<=(v[w]+1)*h+1e-12)return true;
    }
    return false;
}
double manifoldMinimum(const ContactManifold& manifold) {
    double distance=std::numeric_limits<double>::infinity();
    for(unsigned i=0;i<manifold.count;++i)distance=std::min(distance,manifold.contacts[i].separation);
    return distance;
}
double footprintArea(const ContactManifold& manifold) {
    struct Point {double x{},z{};};
    std::vector<Point> points;
    for(unsigned i=0;i<manifold.count;++i)points.push_back({manifold.contacts[i].local_a.x,manifold.contacts[i].local_a.z});
    std::sort(points.begin(),points.end(),[](Point a,Point b){return a.x!=b.x?a.x<b.x:a.z<b.z;});
    points.erase(std::unique(points.begin(),points.end(),[](Point a,Point b){return a.x==b.x&&a.z==b.z;}),points.end());
    if(points.size()<3)return 0;
    const auto cross=[](Point a,Point b,Point c){return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);};
    std::vector<Point> hull;
    for(Point p:points) {
        while(hull.size()>=2 && cross(hull[hull.size()-2],hull.back(),p)<=0)hull.pop_back();
        hull.push_back(p);
    }
    const std::size_t lower=hull.size();
    for(std::size_t i=points.size()-1;i-->0;) {
        const Point p=points[i];
        while(hull.size()>lower && cross(hull[hull.size()-2],hull.back(),p)<=0)hull.pop_back();
        hull.push_back(p);
    }
    hull.pop_back();
    double twice_area=0;
    for(std::size_t i=0;i<hull.size();++i) {
        const Point a=hull[i],b=hull[(i+1)%hull.size()];
        twice_area+=a.x*b.z-a.z*b.x;
    }
    return std::abs(twice_area)*.5;
}

void frozenFloorCase() {
    namespace fixture=voxics::fixtures::cycle3_floor;
    const BrickMap body_map=fixture::mapBody26(),floor_map=fixture::mapFloor();
    const CollisionShape body_shape(body_map),floor_shape(floor_map);
    const CollisionBodyView body{&body_shape,fixture::bodyPose,false};
    const CollisionBodyView floor{&floor_shape,fixture::floorPose,true};
    require(floor_shape.solidCuboid()&&!body_shape.solidCuboid(),"occupancy certificate distinguishes slab from irregular chunk");
    NarrowphaseStats stats;
    const auto result=tryCollideAnalyticTop(floor,body,.025,0,.2,stats,.025);
    require(result.has_value() && result->count>0 && result->count<=8,"frozen Body26 uses finite analytical top face");
    const double expected=deepestCornerDistance(body_map,fixture::bodyPose,fixture::floorPose,floor_shape.gridExtents().y);
    near(expected,-fixture::expectedIntrusion,1e-12,"frozen physical floor intrusion is unchanged");
    near(manifoldMinimum(*result),expected,1e-12,"reduced analytical manifold preserves physical deepest corner");
    bool deepest_retained=false;
    for(unsigned i=0;i<result->count;++i) {
        const Contact& c=result->contacts[i];
        require(c.kind==ContactKind::AnalyticTop,"analytical contact kind is explicit");
        require(c.separation<0,"penetrating floor corners outrank separated witnesses");
        require(c.normal==Vec3{0,-1,0},"floor-A contact normal points from chunk B to floor A");
        require(onExposedBoundary(body_map,c.local_b),"source anchor lies on actual occupied boundary");
        near(c.local_a.y,.6,1e-12,"target anchor is on actual slab top");
        require(c.local_a.x>0 && c.local_a.x<7.2 && c.local_a.z>0 && c.local_a.z<7.2,
                "target anchor stays in finite top rectangle");
        near(dot(floor.transform.apply(c.local_a)-body.transform.apply(c.local_b),c.normal),c.separation,
             1e-12,"analytical anchors reproduce separation");
        if(c.feature_id==fixture::deepestReverseFeature) {
            deepest_retained=true;
            require(c.local_b==fixture::deepestCorner,"frozen deepest source corner identity is unchanged");
        }
    }
    require(deepest_retained,"previously absent Body26 corner survives reduction");
    require(stats.analytic_pairs==1 && stats.analytic_contacts==result->count,"analytical pair and reduced-row counters");
    require(stats.sdf_queries==0 && stats.projection_probes==0,"analytical discovery has no hidden SDF probes");
    NarrowphaseStats reversed_stats;
    const auto reversed=tryCollideAnalyticTop(body,floor,.025,.2,0,reversed_stats,.025);
    require(reversed.has_value() && reversed->count>0,"opposite pair order also uses analytical geometry");
    near(manifoldMinimum(*reversed),expected,1e-12,"pair order preserves deepest geometry");
    for(unsigned i=0;i<reversed->count;++i) {
        require(reversed->contacts[i].normal==Vec3{0,1,0},"chunk-A contact normal points up from floor B");
        require((reversed->contacts[i].feature_id>>63)==0,"source-direction bit follows actual pair order");
    }
    std::cout<<std::setprecision(17)<<"plane_body26 physical_intrusion_m="<<-expected
             <<" contacts="<<unsigned(result->count)<<" deepest_retained="<<deepest_retained
             <<" analytic_queries="<<stats.analytic_queries<<" sdf_queries="<<stats.sdf_queries<<'\n';
}

void supportRefreshAndFiniteDomain() {
    const CollisionShape slab_shape(box({20,6,20})),body_shape(box({3,3,3}));
    CollisionBodyView body{&body_shape,{{.6,.59,.6},{}},false};
    CollisionBodyView slab{&slab_shape,{},true};
    NarrowphaseStats stats;
    const auto initial=tryCollideAnalyticTop(body,slab,.15,.2,0,stats,.025);
    require(initial.has_value() && initial->count>=3,"broad flat support has noncollinear real extrema");
    near(manifoldMinimum(*initial),-.01,1e-12,"exact planar intrusion");
    near(footprintArea(*initial),.09,1e-12,"retained support spans the physical rectangular footprint");
    const auto sdf_before=stats.sdf_queries,analytic_before=stats.analytic_queries;
    body.transform={{.62,.57,.61},axisAngle({1,0,0},.12)};
    for(unsigned i=0;i<initial->count;++i) {
        Contact row=initial->contacts[i];
        const Vec3 source=row.local_a;
        refreshAnalyticTopContact(row,body,slab,stats);
        require(row.local_a==source && row.kind==ContactKind::AnalyticTop,"refresh preserves actual source point and method");
        near(row.separation,body.transform.apply(source).y-.6,1e-12,"refresh evaluates current analytical distance");
        near(row.local_b.y,.6,1e-12,"refresh target remains on finite plane");
        require(row.normal==Vec3{0,1,0},"source rotation cannot tilt the slab normal");
    }
    require(stats.sdf_queries==sdf_before && stats.analytic_queries==analytic_before+initial->count
            && stats.analytic_refresh_queries==initial->count,"refresh counts actual plane evaluations separately");

    const Transform global{{3,2,-4},axisAngle({0,0,1},.25)};
    CollisionBodyView rotated_slab=slab,rotated_body=body;
    rotated_slab.transform=global;
    rotated_body.transform={global.apply(body.transform.position),global.rotation*body.transform.rotation};
    Contact rotated=initial->contacts[0];
    refreshAnalyticTopContact(rotated,rotated_body,rotated_slab,stats);
    near(rotated.separation,body.transform.apply(rotated.local_a).y-.6,1e-12,"rigidly transformed finite slab preserves separation");
    near(length(rotated.normal-rotate(global.rotation,{0,1,0})),0,1e-12,"normal follows the certified target face");

    // Being inside the footprint now is insufficient if permitted motion can
    // reach an edge or the underside before the next genuine discovery.
    for(Vec3 origin:{Vec3{.1,.59,.6},Vec3{1.6,.59,.6},Vec3{.6,.59,.1},
                     Vec3{.6,.59,1.6},Vec3{.6,.1,.6},Vec3{.6,-.4,.6},Vec3{2.2,.59,.6}}) {
        const CollisionBodyView risky{&body_shape,{origin,{}},false};
        NarrowphaseStats local;
        require(!tryCollideAnalyticTop(risky,slab,.025,.2,0,local).has_value(),
                "finite edge/bottom or whole-substep envelope selects SDF fallback");
        require(local.analytic_pairs==0 && local.analytic_queries==0,"ineligible geometry does not report analytical work");
    }
    auto dynamic_target=slab;dynamic_target.is_static=false;
    require(!tryCollideAnalyticTop(body,dynamic_target,.025,.2,.2,stats).has_value(),
            "dynamic cuboid does not acquire a floor shortcut");
    auto both_static=body;both_static.is_static=true;
    require(!tryCollideAnalyticTop(both_static,slab,.025,0,0,stats).has_value(),"two static shapes are ineligible");
    const CollisionBodyView high{&body_shape,{{.6,2,.6},{}},false};
    const auto empty=tryCollideAnalyticTop(high,slab,.025,.2,0,stats);
    require(empty.has_value() && empty->count==0,"empty analytical result is distinct from fallback");
    Contact invalid=initial->contacts[0];
    const CollisionBodyView outside{&body_shape,{{1.9,.59,.6},{}},false};
    bool threw=false;
    try{refreshAnalyticTopContact(invalid,outside,slab,stats);}
    catch(const std::runtime_error& e){threw=std::string(e.what()).find("ANALYTIC_TOP_DOMAIN_EXCEEDED")!=std::string::npos;}
    require(threw,"a retained plane never silently extends beyond its finite domain");
}

void editedCertificateAndReset() {
    BrickMap map=box({12,4,12});map.captureBaseline();
    const auto initial_hash=map.stateHash();
    CollisionShape slab_shape(map);
    const CollisionShape body_shape(box({2,2,2}));
    const CollisionBodyView body{&body_shape,{{.4,.39,.4},{}},false};
    const CollisionBodyView slab{&slab_shape,{},true};
    NarrowphaseStats stats;
    const auto before=tryCollideAnalyticTop(body,slab,.025,.2,0,stats);
    require(before.has_value() && before->count>0,"solid fixture initially certified");
    const auto initial_revision=slab_shape.revision();
    map.setVoxel(5,3,5,0);slab_shape.rebuild(map);
    require(!slab_shape.solidCuboid() && slab_shape.revision()!=initial_revision,
            "real top cut removes the full-occupancy certificate");
    require(!tryCollideAnalyticTop(body,slab,.025,.2,0,stats).has_value(),"edited slab uses general collision");
    bool threw=false;
    try{Contact row=before->contacts[0];refreshAnalyticTopContact(row,body,slab,stats);}
    catch(const std::runtime_error&){threw=true;}
    require(threw,"stale plane row cannot survive missing static occupancy");
    map.resetBaseline();slab_shape.rebuild(map);
    require(map.stateHash()==initial_hash && slab_shape.solidCuboid(),"exact map reset restores certification");
    const auto after=tryCollideAnalyticTop(body,slab,.025,.2,0,stats);
    require(after.has_value() && after->count==before->count,"reset reproduces manifold cardinality");
    for(unsigned i=0;i<before->count;++i) {
        const Contact& a=before->contacts[i];const Contact& b=after->contacts[i];
        require(a.feature_id==b.feature_id && a.kind==b.kind && a.local_a==b.local_a && a.local_b==b.local_b
                && a.normal==b.normal && a.separation==b.separation,"reset reproduces analytical contact geometry exactly");
    }
}
} // namespace

int main() {
    try {
        frozenFloorCase();supportRefreshAndFiniteDomain();editedCertificateAndReset();
        std::cout<<"PASS plane: frozen deepest corner, physical support area, finite-domain fallback, current-pose refresh, edit invalidation, exact reset\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL plane: "<<e.what()<<'\n';return 1;}
}
