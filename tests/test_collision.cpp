#include "voxics/collision.hpp"
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace voxics;

namespace {
void require(bool condition,const std::string& message) {
    if(!condition) throw std::runtime_error(message);
}
void near(double value,double reference,double tolerance,const std::string& message) {
    if(std::abs(value-reference)>tolerance)
        throw std::runtime_error(message+": got "+std::to_string(value)+", expected "+std::to_string(reference));
}
BrickMap box(IVec3 dimensions,double h=0.1) {
    BrickMap map(dimensions,h);
    for(int z=0;z<dimensions.z;++z)for(int y=0;y<dimensions.y;++y)for(int x=0;x<dimensions.x;++x)
        map.setVoxel(x,y,z,1);
    return map;
}

void fieldTests() {
    BrickMap map=box({16,4,16});
    CollisionShape shape(map);
    for(double x:{0.39,0.79,0.8,0.81,1.19})
        for(double height:{0.37,0.4,0.43,0.52}) {
            const SdfQuery q=shape.querySdf({x,height,0.75});
            require(q.status==SdfStatus::Valid,"flat slab SDF valid");
            near(q.distance,height-0.4,1e-12,"planar signed distance");
            near(q.normal_local.x,0,1e-12,"flat plane has no x seam normal");
            near(q.normal_local.y,1,1e-12,"flat plane normal upward");
            near(q.normal_local.z,0,1e-12,"flat plane has no z seam normal");
        }
    // The boundary-aligned half-spacing field now samples the medial plane.
    near(shape.querySdf({0.8,0.2,0.8}).field_value,-0.2,1e-12,"touching bricks have no internal zero surface");
    const Vec3 p{1.65,0.45,0.65};
    const double exact=std::sqrt(0.05*0.05+0.05*0.05);
    require(std::abs(shape.querySdf(p).field_value-exact)<=0.0125+1e-12,
            "quantization error at a grid sample is at most h/8");

    const std::uint64_t revision=shape.revision();
    require(shape.querySdf({0.75,0.25,0.55}).distance<0,"pre-carve sample inside");
    for(int z=0;z<16;++z)for(int y=0;y<4;++y) map.setVoxel(7,y,z,0);
    shape.rebuild(map);
    require(shape.revision()!=revision,"shape revision tracks rebuilt geometry");
    require(shape.querySdf({0.75,0.25,0.55}).distance>0,"carve rebuild changes sign across brick boundary");
    require(shape.querySdf({-20,0,0}).status==SdfStatus::OutsideBand,"far queries explicitly outside band");

    bool threw=false;
    try { (void)shape.querySdf({std::numeric_limits<double>::quiet_NaN(),0,0}); }
    catch(const std::invalid_argument&) { threw=true; }
    require(threw,"nonfinite SDF query fails explicitly");
}

void boundaryFieldTests() {
    const CollisionShape cube(box({1,1,1}));
    for(const Vec3 p:{Vec3{0,0,0},Vec3{0,0,0.05},Vec3{0,0.05,0.05},Vec3{0.1,0.1,0.1}}) {
        const auto q=cube.querySdf(p);
        near(q.field_value,0,1e-12,"physical cube boundary is on the field zero surface");
        require(q.status==SdfStatus::Valid,"sharp boundary has an explicit field-derived normal");
        near(length(q.normal_local),1,1e-12,"boundary normal is normalized");
    }
    require(cube.querySdf({0.002,0.004,0.005}).field_value<0,"inside corner keeps negative field sign");
    require(cube.querySdf({-0.002,0.004,0.005}).field_value>0,"outside corner keeps positive field sign");
    const Vec3 p{0.012,0.018,0.027};
    const auto q=cube.querySdf(p);
    require(q.status==SdfStatus::Valid,"off-medial corner query is valid");
    constexpr double epsilon=1e-7;
    for(std::size_t axis=0;axis<3;++axis) {
        Vec3 plus=p,minus=p;
        plus[axis]+=epsilon;minus[axis]-=epsilon;
        const double derivative=(cube.querySdf(plus).field_value-cube.querySdf(minus).field_value)/(2*epsilon);
        near(q.field_gradient[axis],derivative,1e-9,"optimizer derivative matches the interpolated scalar");
    }
    double exit=std::numeric_limits<double>::infinity();
    for(std::size_t axis=0;axis<3;++axis) {
        if(q.normal_local[axis]<0) exit=std::min(exit,-p[axis]/q.normal_local[axis]);
        else if(q.normal_local[axis]>0) exit=std::min(exit,(0.1-p[axis])/q.normal_local[axis]);
    }
    near(q.distance,-exit,1e-12,"negative response length reaches the first physical boundary along its field normal");
    near(cube.querySdf(p-q.normal_local*q.distance).field_value,0,1e-12,
        "projected contact anchor lies on the reconstructed zero surface");
    require(q.projection_probes>=2 && q.field_probes==q.projection_probes+1,
        "internal projection probes are explicitly counted");
    const auto outside=cube.querySdf({-0.012,0.018,0.027});
    near(outside.distance,outside.field_value/length(outside.field_gradient),1e-12,
        "outside response preserves its existing linearization");
    require(outside.projection_probes==0,"outside queries do not perform inside projection");

    BrickMap diagonal({2,2,2},0.1);
    diagonal.setVoxel(0,0,0,1);diagonal.setVoxel(1,1,1,1);
    const CollisionShape touching(diagonal);
    require(touching.querySdf({0.08,0.08,0.08}).status==SdfStatus::ProjectionUnresolved,
        "a zero at a diagonal touching point is not silently treated as an exit");
}

void contactTests() {
    const BrickMap floor=box({16,4,16});
    const BrickMap chunk=box({4,4,4});
    const CollisionShape ground(floor),body(chunk);
    const CollisionBodyView a{&body,{{0.55,0.39,0.55},{}}};
    const CollisionBodyView b{&ground,{}};
    NarrowphaseStats stats;
    const ContactManifold contacts=collide(a,b,0.0,stats);
    require(contacts.count>0 && contacts.count<=8,"physical face penetration produces capped manifold");
    const auto on_box_boundary=[](Vec3 point,Vec3 extent) {
        constexpr double tolerance=1e-12;
        double nearest_face=std::numeric_limits<double>::infinity();
        for(std::size_t axis=0;axis<3;++axis) {
            if(point[axis]<-tolerance || point[axis]>extent[axis]+tolerance) return false;
            nearest_face=std::min(nearest_face,std::min(std::abs(point[axis]),std::abs(point[axis]-extent[axis])));
        }
        return nearest_face<=tolerance;
    };
    double deepest=0,deepest_vertical=0;
    for(std::size_t i=0;i<contacts.count;++i) {
        const auto& c=contacts.contacts[i];
        require(finite(c.normal)&&finite(c.local_a)&&finite(c.local_b),"contact finite");
        near(length(c.normal),1,1e-12,"normal unit length");
        require(c.normal.y>0,"normal consistently B to A");
        require(on_box_boundary(c.local_a,{0.4,0.4,0.4}),"chunk anchor lies on its analytical physical boundary");
        require(on_box_boundary(c.local_b,{1.6,0.4,1.6}),"floor anchor lies on its analytical physical boundary");
        const Vec3 pa=a.transform.apply(c.local_a),pb=b.transform.apply(c.local_b);
        near(dot(pa-pb,c.normal),c.separation,1e-12,"local anchors reproduce signed separation");
        deepest=std::min(deepest,c.separation);
        deepest_vertical=std::min(deepest_vertical,pa.y-pb.y);
    }
    // A reverse query near a chunk edge may use an oblique field normal.
    // Its ray length exceeds the vertical intrusion; compare the actual
    // geometric vertical gap rather than relabeling that ray as Euclidean SDF.
    near(deepest_vertical,-0.01,1e-12,"face samples catch physical vertical penetration before voxel center enters");
    require(deepest<=-0.01+1e-12,"contact ray does not omit the physical floor intrusion");
    require(stats.candidate_contacts>=contacts.count,"candidate reduction measured");
    require(stats.invalid_gradients==0 && stats.saturated_queries==0,"simple contact has valid SDF normals");

    NarrowphaseStats replay_stats;
    const ContactManifold replay=collide(a,b,0.0,replay_stats);
    require(contacts.count==replay.count,"deterministic contact count");
    for(std::size_t i=0;i<contacts.count;++i) {
        require(contacts.contacts[i].feature_id==replay.contacts[i].feature_id,"deterministic feature identity");
        require(contacts.contacts[i].normal==replay.contacts[i].normal,"deterministic normals");
        require(contacts.contacts[i].local_a==replay.contacts[i].local_a,"deterministic support selection");
    }

    NarrowphaseStats reverse_stats;
    const auto reverse=collide(b,a,0.0,reverse_stats);
    require(reverse.count>0,"reverse pair generates contacts");
    for(std::size_t i=0;i<reverse.count;++i) require(reverse.contacts[i].normal.y<0,"reverse pair flips normal convention");

    bool threw=false;
    try { (void)collide(a,b,0.7,stats); }
    catch(const std::invalid_argument&) { threw=true; }
    require(threw,"oversize speculative envelope rejected");

    NarrowphaseStats separated_stats;
    auto separated=a;
    separated.transform.position.y=2;
    require(collide(separated,b,0.02,separated_stats).count==0,"separated pair has no contact");
    require(separated_stats.sdf_queries==0,"broadphase bounds only cull nonoverlap");
}

void reductionTests() {
    std::vector<Contact> candidates;
    for(int z=0;z<30;++z)for(int x=0;x<30;++x)
        candidates.push_back({{x*0.1,0,z*0.1},{x*0.1,0,z*0.1},{0,1,0},-0.01,
                              static_cast<std::uint64_t>(x+30*z)});
    NarrowphaseStats stats;
    const auto reduced=reduceContacts(candidates,{},stats);
    require(reduced.count==4,"900 coplanar contacts reduced to four support points");
    Aabb support;
    for(std::size_t i=0;i<reduced.count;++i) support.include(reduced.contacts[i].local_a);
    near(support.min.x,0,1e-12,"manifold retains negative x extremum");
    near(support.max.x,2.9,1e-12,"manifold retains positive x extremum");
    near(support.min.z,0,1e-12,"manifold retains negative z extremum");
    near(support.max.z,2.9,1e-12,"manifold retains positive z extremum");
    const auto again=reduceContacts(candidates,{},stats);
    for(std::size_t i=0;i<reduced.count;++i)
        require(reduced.contacts[i].feature_id==again.contacts[i].feature_id,"reduction tie-breaking deterministic");

    candidates.clear();
    for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y)for(int z=-1;z<=1;++z) {
        if(x==0&&y==0&&z==0) continue;
        const Vec3 n=normalized(Vec3{static_cast<double>(x),static_cast<double>(y),static_cast<double>(z)});
        candidates.push_back({n,n,n,-0.01,static_cast<std::uint64_t>(candidates.size())});
    }
    NarrowphaseStats many;
    bool capacity_error=false;
    try { (void)reduceContacts(candidates,{},many); }
    catch(const std::runtime_error& error) {
        capacity_error=std::string(error.what()).find("MANIFOLD_PENETRATING_BUCKET_OVERFLOW")!=std::string::npos;
    }
    require(capacity_error,"more than eight penetrating bucket minima cannot be silently discarded");
    // Nonpenetrating directions have no mandatory penetrating minimum. The
    // eight-row cap still applies and any omitted groups remain visible.
    for(auto& c:candidates)c.separation=0.01;
    NarrowphaseStats speculative;
    require(reduceContacts(candidates,{},speculative).count==8,"speculative global pair cap eight");
    require(speculative.omitted_normal_groups>0,"omitted speculative normal groups reported");
}

void degeneracyTests() {
    BrickMap map=box({1,1,1});
    const CollisionShape shape(map);
    const SdfQuery center=shape.querySdf({0.05,0.05,0.05});
    require(center.status==SdfStatus::DegenerateGradient,"medial axis has explicit invalid gradient status");
    require(finite(center.normal_local),"degenerate query never normalizes zero into NaN");
    const CollisionBodyView a{&shape,{}};
    NarrowphaseStats stats;
    (void)collide(a,a,0.0,stats);
    BrickMap empty({1,1,1});
    const CollisionShape air(empty);
    NarrowphaseStats empty_stats;
    require(collide({&air,{}},a,0.02,empty_stats).count==0,"empty body remains empty");
}

void speculativeNormalConeTests() {
    // Exact body-7 geometry and tick-21 pose from the first gate failure. A
    // smaller floor preserves the original .15 m lattice phase and top plane.
    const BrickMap floor=box({16,4,16},0.15);
    BrickMap chunk({5,5,5},0.1);
    constexpr std::array<std::uint64_t,2> bits{0xfffdffffdeafffecULL,0x04f7beefffffffffULL};
    for(int i=0;i<125;++i) if((bits[static_cast<std::size_t>(i/64)]&(std::uint64_t{1}<<(i%64)))!=0)
        chunk.setVoxel(i%5,(i/5)%5,i/25,1);
    const CollisionShape ground(floor),body(chunk);
    const CollisionBodyView a{&ground,{{-0.4,-0.6,-0.4},{}}};
    const CollisionBodyView b{&body,{{0.018857905765099686,-0.0011253597698490658,0.69854685721756904},
        {0.99980512218050277,-0.0057403138359443306,-0.018407819763687095,0.0042330403072104632}}};
    constexpr double margin=0.090924787771545584;
    NarrowphaseStats stats;
    const auto contacts=collide(a,b,margin,stats);
    require(stats.rejected_speculative_normals>0,"incompatible speculative source normals counted");
    require(contacts.count==4,"ghost normal groups no longer displace four floor supports");
    require(stats.omitted_normal_groups==0,"flat support no longer overflows normal groups");
    bool retained_opposite_corner=false;
    for(std::size_t i=0;i<contacts.count;++i) {
        const auto& c=contacts.contacts[i];
        near(c.normal.x,0,1e-12,"floor support normal x remains SDF-derived zero");
        near(c.normal.y,-1,1e-12,"floor-A normal points B to A");
        near(c.normal.z,0,1e-12,"floor support normal z remains SDF-derived zero");
        if(c.feature_id==((std::uint64_t{1}<<63)|978)) retained_opposite_corner=true;
    }
    require(retained_opposite_corner,"opposite corner that penetrated 42 mm is represented before impact");

    // The cone check takes place in source-local coordinates, so it must work
    // for a rotated supporting plane without any world-up special case.
    const Transform common{{0.35,0.2,-0.15},axisAngle({1,0,1},0.43)};
    const auto moved=[&](const CollisionBodyView& view) {
        return CollisionBodyView{view.shape,{common.apply(view.transform.position),common.rotation*view.transform.rotation}};
    };
    NarrowphaseStats rotated_stats;
    const auto rotated=collide(moved(a),moved(b),margin,rotated_stats);
    require(rotated.count==4,"rotated plane retains four supports");
    const Vec3 expected_normal=rotate(common.rotation,{0,-1,0});
    for(std::size_t i=0;i<rotated.count;++i)
        require(length(rotated.contacts[i].normal-expected_normal)<1e-12,"normal-cone validation is rotation covariant");

    auto penetrated=b;
    penetrated.transform.position.y-=0.05;
    NarrowphaseStats penetration_stats;
    const auto real_overlap=collide(a,penetrated,0,penetration_stats);
    require(real_overlap.count>0 && penetration_stats.candidate_contacts>8,"real penetrating candidates remain available");
    // Cycle 5 supersedes the policy that every negative field query is an
    // admissible row. Wrong-facing exits are rejected or recovered from a
    // compatible raw field derivative; keep the real deepest floor support.
    require(penetration_stats.rejected_speculative_normals==0,
            "penetrating rejection diagnostics remain separate from speculative rejections");
    require(penetration_stats.compatible_exit_failures==0&&penetration_stats.projection_failures==0,
            "penetrating admission does not conceal a failed outward-exit certificate");
    double exact_intrusion=0,retained_intrusion=0;
    for(const auto& sample:body.surfaceSamples())if(sample.is_corner)
        exact_intrusion=std::max(exact_intrusion,-penetrated.transform.apply(sample.local_position).y);
    for(unsigned i=0;i<real_overlap.count;++i) {
        const auto& c=real_overlap.contacts[i];
        const Vec3 pa=a.transform.apply(c.local_a),pb=penetrated.transform.apply(c.local_b);
        retained_intrusion=std::max(retained_intrusion,pa.y-pb.y);
        require(c.normal.y<-.99,"deep planar overlap retains floor-facing support normals");
    }
    near(retained_intrusion,exact_intrusion,1e-10,"penetrating admission retains deepest exact floor corner");
}

void constructionMeasurement() {
    const auto start=std::chrono::steady_clock::now();
    BrickMap floor=box({48,4,48},0.15);
    const auto before_shape=std::chrono::steady_clock::now();
    const CollisionShape shape(floor);
    const auto stop=std::chrono::steady_clock::now();
    std::cout<<"floor_bake_ms="<<std::chrono::duration<double,std::milli>(stop-before_shape).count()
             <<" voxel_setup_ms="<<std::chrono::duration<double,std::milli>(before_shape-start).count()
             <<" sdf_bricks="<<shape.sdfBrickCount()<<" collision_bytes="<<shape.memoryBytes()
             <<" surface_samples="<<shape.surfaceSamples().size()<<'\n';
}
}

int main() {
    try {
        fieldTests();
        boundaryFieldTests();
        contactTests();
        reductionTests();
        degeneracyTests();
        speculativeNormalConeTests();
        constructionMeasurement();
        std::cout<<"PASS collision: distance, seams, physical face sampling, manifold cap, determinism, explicit degeneracy\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<"FAIL collision: "<<error.what()<<'\n';
        return 1;
    }
}
