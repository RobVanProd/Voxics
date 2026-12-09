#include "voxics/world.hpp"
#include "overlap_oracle.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

// Diagnostic replay of the frozen 216-body Gate 1 fixture. It changes no physics
// settings and is not an acceptance run. Pair exports isolate collision geometry,
// not the neighboring-body forces that produced the pair's poses.
using namespace voxics;
namespace {
struct Rng {
    std::uint32_t state;
    std::uint32_t next(){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
    double signedUnit(){return 2.0*static_cast<double>(next()&0xffffffU)/16777215.0-1.0;}
};
BrickMap chunk(int index,Rng& rng) {
    BrickMap map({5,5,5},.1);
    for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x) {
        const int boundary=(x==0||x==4)+(y==0||y==4)+(z==0||z==4);
        const bool remove=boundary==3||(boundary==2&&((rng.next()+static_cast<unsigned>(index))%4==0));
        if(!remove)map.setVoxel(x,y,z,1);
    }
    return map;
}
struct Pose {
    Transform grid{};
    Vec3 position{},velocity{},omega{};
    Quat orientation{};
};
Pose pose(const Body& b){return {b.gridTransform(),b.position,b.linear_velocity,b.angular_velocity,b.orientation};}
void vector(std::ostream& out,Vec3 p){out<<'['<<p.x<<','<<p.y<<','<<p.z<<']';}
void integerVector(std::ostream& out,IVec3 p){out<<'['<<p.x<<','<<p.y<<','<<p.z<<']';}
void quaternion(std::ostream& out,Quat q){out<<'['<<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<']';}
void writePose(std::ostream& out,const Pose& p) {
    out<<"{\"grid_origin\":";vector(out,p.grid.position);
    out<<",\"orientation_wxyz\":";quaternion(out,p.orientation);
    out<<",\"center_of_mass\":";vector(out,p.position);
    out<<",\"linear_velocity\":";vector(out,p.velocity);
    out<<",\"angular_velocity\":";vector(out,p.omega);out<<'}';
}
double travel(const Body& b,const Pose& p,const WorldConfig& config) {
    const Aabb bounds=b.shape->localBounds();
    const double radius=length(max(abs(bounds.min-b.local_com),abs(bounds.max-b.local_com)));
    return (length(p.velocity)+length(p.omega)*radius+length(config.gravity)*config.fixed_dt)*config.fixed_dt;
}
void writeBody(std::ostream& out,const Body& b,const Pose& before) {
    out<<"{\"id\":"<<b.id<<",\"voxel_size\":"<<b.map.voxelSize()<<",\"density\":2400,\"dimensions\":";
    integerVector(out,b.map.dimensions());out<<",\"before\":";writePose(out,before);
    out<<",\"after\":";writePose(out,pose(b));out<<",\"occupied_voxels\":[";
    bool first=true;for(IVec3 p:b.map.solidVoxels()){if(!first)out<<',';first=false;integerVector(out,p);}out<<"]}";
}
struct WorstVoxel {double depth{};IVec3 a{},b{};};
WorstVoxel worstVoxel(const Body& a,const Body& b) {
    WorstVoxel result;
    const double ha=a.map.voxelSize(),hb=b.map.voxelSize();
    const auto pa=a.map.solidVoxels(),pb=b.map.solidVoxels();
    for(IVec3 x:pa)for(IVec3 y:pb) {
        const Vec3 ca=a.gridTransform().apply({(x.x+.5)*ha,(x.y+.5)*ha,(x.z+.5)*ha});
        const Vec3 cb=b.gridTransform().apply({(y.x+.5)*hb,(y.y+.5)*hb,(y.z+.5)*hb});
        const auto overlap=orientedVoxelOverlap(ca,a.orientation,ha,cb,b.orientation,hb);
        if(overlap&&*overlap>result.depth)result={*overlap,x,y};
    }
    return result;
}
void writeContacts(std::ostream& out,const Body& a,const Body& b,const Transform& ta,const Transform& tb,double margin) {
    NarrowphaseStats stats;
    const auto manifold=collide({a.shape.get(),ta},{b.shape.get(),tb},margin,stats);
    out<<"{\"margin\":"<<margin<<",\"candidates\":"<<stats.candidate_contacts<<",\"omitted_normal_groups\":"
       <<stats.omitted_normal_groups<<",\"rejected_speculative_normals\":"<<stats.rejected_speculative_normals
       <<",\"invalid_gradients\":"<<stats.invalid_gradients<<",\"contacts\":[";
    for(unsigned i=0;i<manifold.count;++i) {
        if(i)out<<',';
        const Contact& c=manifold.contacts[i];
        out<<"{\"separation\":"<<c.separation<<",\"normal_b_to_a\":";vector(out,c.normal);
        out<<",\"local_a\":";vector(out,c.local_a);out<<",\"local_b\":";vector(out,c.local_b);
        out<<",\"feature_id\":\""<<c.feature_id<<"\"}";
    }
    out<<"]}";
}
void writeRawSdf(std::ostream& out,const Body& source,const Body& target) {
    const Transform s=source.gridTransform(),t=target.gridTransform();
    double minimum=std::numeric_limits<double>::infinity();
    Vec3 source_point{},target_point{},normal{};
    std::uint64_t feature=0,negative=0;
    for(const auto& sample:source.shape->surfaceSamples()) {
        const Vec3 p=t.inverse(s.apply(sample.local_position));
        const auto q=target.shape->querySdf(p);
        if(q.status!=SdfStatus::Valid)continue;
        if(q.distance<0)++negative;
        if(q.distance<minimum){minimum=q.distance;source_point=sample.local_position;target_point=p;normal=q.normal_local;feature=sample.feature_id;}
    }
    out<<"{\"minimum_surface_sample_sdf\":"<<minimum<<",\"negative_samples\":"<<negative
       <<",\"source_local_point\":";vector(out,source_point);out<<",\"target_local_point\":";vector(out,target_point);
    out<<",\"target_normal\":";vector(out,normal);out<<",\"feature_id\":\""<<feature<<"\"}";
}
void writeSelectedFeatureSdf(std::ostream& out,const Body& a,const Body& b,const Pose& old_a,const Pose& old_b,double margin) {
    NarrowphaseStats stats;
    const auto old=collide({a.shape.get(),old_a.grid},{b.shape.get(),old_b.grid},margin,stats);
    double minimum_sdf=std::numeric_limits<double>::infinity();
    double minimum_projection=std::numeric_limits<double>::infinity();
    out<<"{\"features\":[";
    for(unsigned i=0;i<old.count;++i) {
        const Contact& c=old.contacts[i];
        const bool reverse=(c.feature_id&(std::uint64_t{1}<<63))!=0;
        const Body& source=reverse?b:a;
        const Body& target=reverse?a:b;
        const Vec3 local_source=reverse?c.local_b:c.local_a;
        const Vec3 query=target.gridTransform().inverse(source.gridTransform().apply(local_source));
        const auto current=target.shape->querySdf(query);
        const Vec3 old_delta=old_a.grid.apply(c.local_a)-old_b.grid.apply(c.local_b);
        const Vec3 new_delta=a.gridTransform().apply(c.local_a)-b.gridTransform().apply(c.local_b);
        const double projected=c.separation+dot(new_delta-old_delta,c.normal);
        if(current.status==SdfStatus::Valid)minimum_sdf=std::min(minimum_sdf,current.distance);
        minimum_projection=std::min(minimum_projection,projected);
        if(i)out<<',';
        out<<"{\"feature_id\":\""<<c.feature_id<<"\",\"source_body\":"<<source.id
           <<",\"before_sdf\":"<<c.separation<<",\"after_old_normal_projection\":"<<projected
           <<",\"after_fresh_sdf\":"<<current.distance<<",\"sdf_status\":"<<static_cast<unsigned>(current.status)
           <<",\"source_local\":";vector(out,local_source);out<<'}';
    }
    out<<"],\"minimum_fresh_sdf\":";
    if(std::isfinite(minimum_sdf))out<<minimum_sdf;else out<<"null";
    out<<",\"minimum_old_normal_projection\":";
    if(std::isfinite(minimum_projection))out<<minimum_projection;else out<<"null";
    out<<'}';
}
void dump(const std::string& path,const World& world,const std::vector<Pose>& before,const StepMetrics& metrics,
          const VoxelOverlapStats& overlap) {
    // World generates/reduces each pair in ascending BodyId order. Preserve
    // that order here, since reducer normal buckets use A's local frame.
    const Body& a=world.body(std::min(overlap.max_overlap_body_a,overlap.max_overlap_body_b));
    const Body& b=world.body(std::max(overlap.max_overlap_body_a,overlap.max_overlap_body_b));
    const auto worst=worstVoxel(a,b);
    const auto& config=world.config();
    const double margin=config.contact_margin_voxels*std::min(a.map.voxelSize(),b.map.voxelSize());
    const double wide=margin+travel(a,before[a.id],config)+travel(b,before[b.id],config);
    std::ofstream out(path);if(!out)throw std::runtime_error("cannot open pair diagnostic report");out<<std::setprecision(17);
    out<<"{\n\"diagnostic_only\":true,\"pair_order\":\"ascending_body_id\",\"tick\":"<<world.tick()<<",\"seed\":1448040521,\"state_hash\":\""<<world.stateHash()
       <<"\",\"sat_voxel_overlap_m\":"<<worst.depth<<",\"global_solver_reported_penetration_m\":"<<metrics.max_penetration
       <<",\"global_omitted_normal_groups\":"<<metrics.omitted_normal_groups<<",\"worst_voxel_a\":";integerVector(out,worst.a);
    out<<",\"worst_voxel_b\":";integerVector(out,worst.b);out<<",\n\"body_a\":";writeBody(out,a,before[a.id]);
    out<<",\n\"body_b\":";writeBody(out,b,before[b.id]);
    out<<",\n\"before_manifold_with_original_speculative_margin\":";writeContacts(out,a,b,before[a.id].grid,before[b.id].grid,wide);
    out<<",\n\"fresh_after_manifold_with_contact_margin\":";writeContacts(out,a,b,a.gridTransform(),b.gridTransform(),margin);
    out<<",\n\"after_sdf_at_before_selected_features\":";writeSelectedFeatureSdf(out,a,b,before[a.id],before[b.id],wide);
    out<<",\n\"after_all_surface_sdf_a_into_b\":";writeRawSdf(out,a,b);
    out<<",\n\"after_all_surface_sdf_b_into_a\":";writeRawSdf(out,b,a);out<<"\n}\n";
    std::cout<<"dump="<<path<<" tick="<<world.tick()<<" pair="<<a.id<<','<<b.id<<" SAT="<<worst.depth
             <<" solver_global="<<metrics.max_penetration<<'\n'<<std::flush;
}
} // namespace

int main(int argc,char** argv) {
    try {
        if(argc>3)throw std::invalid_argument("usage: diagnose_gate1 [TICKS [OUTPUT_PREFIX]]");
        const int ticks=argc>1?std::stoi(argv[1]):48;
        if(ticks<1)throw std::invalid_argument("ticks must be positive");
        const std::string prefix=argc>2?argv[2]:"reports/diagnostic-current";
        const std::filesystem::path output_path(prefix);
        if(!output_path.parent_path().empty())std::filesystem::create_directories(output_path.parent_path());
        WorldConfig config;config.friction=.7;config.restitution=0;
        World world(config);
        BrickMap floor({48,4,48},.15);
        for(int z=0;z<48;++z)for(int y=0;y<4;++y)for(int x=0;x<48;++x)floor.setVoxel(x,y,z,1);
        world.addBody(std::move(floor),{{-1.6,-.6,-1.6},{}},true);
        Rng rng{0x564f5849U};
        for(int i=0;i<216;++i) {
            BrickMap map=chunk(i,rng);
            const int x=i%6,z=(i/6)%6,y=i/36;
            const Quat q=normalized(axisAngle({0,1,0},rng.signedUnit()*.24)*axisAngle({1,0,0},rng.signedUnit()*.12)*axisAngle({0,0,1},rng.signedUnit()*.12));
            const Vec3 center{x*.70+.25,.80+y*.75,z*.70+.25};
            world.addBody(std::move(map),{center-rotate(q,{.25,.25,.25}),q});
        }
        world.captureBaseline();
        if(world.stateHash()!=9926884330063492863ULL)throw std::runtime_error("fixture initial hash differs from reports/fix1.json");
        bool first=false,deep=false;
        double maximum=0;
        for(int tick=0;tick<ticks;++tick) {
            std::vector<Pose> before;before.reserve(world.bodies().size());for(const Body& b:world.bodies())before.push_back(pose(b));
            const auto metrics=world.step();
            const auto overlap=validateDynamicOverlap(world);
            if(overlap.max_overlap>.025&&!first){dump(prefix+"-first-pair.json",world,before,metrics,overlap);first=true;}
            if(overlap.max_overlap>.05&&!deep){dump(prefix+"-first-deep-pair.json",world,before,metrics,overlap);deep=true;}
            if(overlap.max_overlap>maximum){maximum=overlap.max_overlap;dump(prefix+"-pair.json",world,before,metrics,overlap);}
            // Fixed diagnostic checkpoints compare the first impact discrepancy
            // and fix2's peak. They do not change simulation or gate acceptance.
            if(overlap.max_overlap>0&&(tick+1==25||tick+1==31))
                dump(prefix+"-tick-"+std::to_string(tick+1)+".json",world,before,metrics,overlap);
        }
        return 0;
    } catch(const std::exception& e){std::cerr<<"DIAGNOSTIC FAILURE: "<<e.what()<<'\n';return 1;}
}
