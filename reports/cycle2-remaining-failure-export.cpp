#include <map>
#include <optional>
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

// Final Cycle 2 frozen-source failure export: no method or budget changes.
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
struct GroundObservation {
    double lowest_world_y{std::numeric_limits<double>::infinity()};
    double penetration{};
    bool below_floor_inside_footprint{};
    bool center_outside_pad{};
};
GroundObservation observeGround(const Body& b,const Body& floor) {
    const Transform t=b.gridTransform(); const double h=b.map.voxelSize();
    const Transform ground=floor.gridTransform();
    const IVec3 dims=floor.map.dimensions(); const double gh=floor.map.voxelSize();
    const Vec3 center=ground.inverse(b.position);
    GroundObservation result;
    result.center_outside_pad=center.x<0||center.x>dims.x*gh||center.z<0||center.z>dims.z*gh;
    for(const IVec3& v:b.map.surfaceVoxels())for(int k=0;k<8;++k) {
        const Vec3 p{(v.x+((k&1)?1:0))*h,(v.y+((k&2)?1:0))*h,(v.z+((k&4)?1:0))*h};
        const Vec3 world=t.apply(p),local=ground.inverse(world);
        result.lowest_world_y=std::min(result.lowest_world_y,world.y);
        if(local.x>=0&&local.x<=dims.x*gh&&local.z>=0&&local.z<=dims.z*gh) {
            result.penetration=std::max(result.penetration,std::max(0.0,dims.y*gh-local.y));
            if(local.y<0)result.below_floor_inside_footprint=true;
        }
    }
    return result;
}
constexpr std::array<IVec3,6> offsets{{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
struct Face { Vec3 lo{},hi{}; unsigned direction{}; };
struct ExactBoundary {
    const BrickMap& map;
    std::vector<Face> faces;
    explicit ExactBoundary(const BrickMap& m):map(m) {
        const double h=map.voxelSize();
        for(IVec3 p:map.solidVoxels())for(unsigned d=0;d<6;++d) {
            if(map.occupied(p+offsets[d]))continue;
            Vec3 lo{p.x*h,p.y*h,p.z*h},hi=lo+Vec3{h,h,h};
            const unsigned axis=d/2;
            lo[axis]=hi[axis]=(p[axis]+(d%2==0?1:0))*h;
            faces.push_back({lo,hi,d});
        }
    }
    bool inside(Vec3 p)const {
        const double h=map.voxelSize();
        return map.occupied({static_cast<int>(std::floor(p.x/h)),static_cast<int>(std::floor(p.y/h)),static_cast<int>(std::floor(p.z/h))});
    }
    double signedDistance(Vec3 p)const {
        double squared=std::numeric_limits<double>::infinity();
        for(const Face& face:faces) {
            const Vec3 delta=max(max(face.lo-p,p-face.hi),Vec3{});
            squared=std::min(squared,lengthSquared(delta));
        }
        return (inside(p)?-1.0:1.0)*std::sqrt(squared);
    }
    std::optional<double> firstBoundary(Vec3 p,Vec3 direction,bool exiting)const {
        double minimum=std::numeric_limits<double>::infinity();
        for(const auto& f:faces) {
            const unsigned axis=f.direction/2,u=(axis+1)%3,v=(axis+2)%3;
            const double normal_component=f.direction%2==0?1.0:-1.0;
            const double cosine=direction[axis]*normal_component;
            if(exiting?cosine<=1e-14:cosine>=-1e-14)continue;
            const double t=(f.lo[axis]-p[axis])/direction[axis];
            if(t<0)continue;
            const Vec3 q=p+direction*t;
            if(q[u]>=f.lo[u]-1e-12 && q[u]<=f.hi[u]+1e-12
               && q[v]>=f.lo[v]-1e-12 && q[v]<=f.hi[v]+1e-12)minimum=std::min(minimum,t);
        }
        if(!std::isfinite(minimum))return std::nullopt;
        return minimum;
    }
};

constexpr const char* source_revision="95100aeb7142123f23e12d4de225908e1a2c4587";
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
std::string escaped(const std::string& text) {
    std::string result;
    for(char c:text){if(c=='"'||c=='\\')result+='\\';if(c=='\n')result+="\\n";else result+=c;}
    return result;
}
std::vector<std::string> split(const std::string& text) {
    std::vector<std::string> out;
    std::size_t first=0;
    for(std::size_t i=0;i<=text.size();++i)if(i==text.size()||text[i]==',') {
        out.push_back(text.substr(first,i-first));first=i+1;
    }
    return out;
}
struct CsvRow {unsigned tick{};std::uint64_t hash{};double overlap{};BodyId a{},b{};};
std::vector<CsvRow> readCsv(const std::string& path) {
    std::ifstream input(path);require(bool(input),"cannot read archived CSV");
    std::string line;std::getline(input,line);const auto header=split(line);
    std::map<std::string,std::size_t> index;
    for(std::size_t i=0;i<header.size();++i)index[header[i]]=i;
    std::vector<CsvRow> rows;
    while(std::getline(input,line)) {
        if(line.empty())continue;
        const auto values=split(line);
        rows.push_back({static_cast<unsigned>(std::stoul(values.at(index.at("tick")))),
            std::stoull(values.at(index.at("state_hash"))),std::stod(values.at(index.at("oracle_max_overlap_m"))),
            static_cast<BodyId>(std::stoul(values.at(index.at("oracle_body_a")))),
            static_cast<BodyId>(std::stoul(values.at(index.at("oracle_body_b"))))});
    }
    return rows;
}
void writeFreshManifold(std::ostream& out,const Body& a,const Body& b) {
    const ExactBoundary exact_a(a.map),exact_b(b.map);
    NarrowphaseStats stats;
    const auto contacts=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},.025,stats);
    out<<"{\"margin_m\":0.025,\"raw_candidates\":"<<stats.candidate_contacts
       <<",\"retained_contacts\":"<<unsigned(contacts.count)<<",\"raw_field_queries\":"<<stats.sdf_queries
       <<",\"omitted_normal_groups\":"<<stats.omitted_normal_groups<<",\"optimized_patches\":"<<stats.optimized_patches
       <<",\"patch_search_limit_hits\":"<<stats.patch_search_limit_hits<<",\"invalid_gradients\":"<<stats.invalid_gradients
       <<",\"projection_failures\":"<<stats.projection_failures<<",\"contacts\":[";
    for(unsigned i=0;i<contacts.count;++i) {
        if(i)out<<',';
        const auto& c=contacts.contacts[i];const bool reverse=(c.feature_id>>63)!=0;
        const Body& source=reverse?b:a;const Body& target=reverse?a:b;
        const auto& exact=reverse?exact_a:exact_b;
        const Vec3 source_local=reverse?c.local_b:c.local_a;
        const Vec3 p=target.gridTransform().inverse(source.gridTransform().apply(source_local));
        const auto q=target.shape->querySdf(p);
        const double true_distance=exact.signedDistance(p);
        const Vec3 anchor=reverse?c.local_a:c.local_b;
        const auto anchor_field=target.shape->querySdf(anchor);
        const bool inside=true_distance<0;
        const Vec3 ray_direction=q.normal_local*(inside?1.0:-1.0);
        const auto ray=q.status==SdfStatus::Valid?exact.firstBoundary(p,ray_direction,inside):std::nullopt;
        out<<"{\"feature_id\":\""<<c.feature_id<<"\",\"source_body\":"<<source.id<<",\"target_body\":"<<target.id
           <<",\"constraint_separation_m\":"<<c.separation<<",\"raw_phi_m\":"<<q.field_value
           <<",\"source_query_distance_m\":"<<q.distance<<",\"source_query_status\":"<<static_cast<unsigned>(q.status)
           <<",\"exact_nearest_boundary_distance_m\":"<<true_distance<<",\"normal_b_to_a\":";
        vector(out,c.normal);out<<",\"source_local\":";vector(out,source_local);out<<",\"target_query_local\":";vector(out,p);
        out<<",\"local_a\":";vector(out,c.local_a);out<<",\"local_b\":";vector(out,c.local_b);
        out<<",\"target_anchor_phi_m\":"<<anchor_field.field_value<<",\"target_anchor_exact_signed_distance_m\":"<<exact.signedDistance(anchor)
           <<",\"exact_boundary_projection_signed_distance_m\":";
        if(ray)out<<(inside?-*ray:*ray);else out<<"null";
        out<<'}';
    }
    out<<"]}";
}
void writePair(const std::string& path,const Body& a,const Body& b,const Pose& before_a,const Pose& before_b,
               unsigned tick,std::uint64_t hash,const StepMetrics& metrics) {
    const auto worst=worstVoxel(a,b);
    std::ofstream out(path);require(bool(out),"cannot create final pair export");out<<std::setprecision(17);
    out<<"{\n\"diagnostic_only\":true,\"engine_source_commit\":\""<<source_revision<<"\",\"tick\":"<<tick
       <<",\"world_state_hash\":\""<<hash<<"\",\"pair_order\":\"ascending_body_id\",\"sat_voxel_overlap_m\":"<<worst.depth
       <<",\"global_retained_constraint_residual_m\":"<<metrics.max_penetration<<",\"worst_voxel_a\":";
    integerVector(out,worst.a);out<<",\"worst_voxel_b\":";integerVector(out,worst.b);
    out<<",\n\"body_a\":";writeBody(out,a,before_a);out<<",\n\"body_b\":";writeBody(out,b,before_b);
    out<<",\n\"fresh_manifold\":";writeFreshManifold(out,a,b);out<<"\n}\n";
}
} // namespace
int main(int argc,char** argv) {
    try {
        const std::string csv=argc>1?argv[1]:"reports/cycle2-attempt3-gate1.csv";
        const std::string prefix=argc>2?argv[2]:"reports/cycle2-remaining-failure";
        const auto archived=readCsv(csv);
        require(archived.size()==40,"archived run must contain exactly 40 completed ticks");
        for(const char* suffix:{"-pair.json","-floor.json","-guard.json","-replay.json"})
            require(!std::filesystem::exists(prefix+suffix),"refusing to overwrite archived failure export");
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
        require(validateDynamicOverlap(world).max_overlap<=1e-9,"fixture initially overlaps");
        world.captureBaseline();
        require(world.stateHash()==9926884330063492863ULL,"fixture initial state differs from archived gate");
        std::optional<Body> worst_a,worst_b,worst_floor_body;
        Pose before_a{},before_b{},before_floor{};
        StepMetrics worst_metrics;
        double maximum_sat=0,maximum_floor=0,max_sat_difference=0;
        unsigned sat_tick=0,floor_tick=0,verified=0;
        std::uint64_t sat_hash=0,floor_hash=0;
        std::string fault;
        for(unsigned tick=1;tick<=41;++tick) {
            std::vector<Pose> before;for(const auto& b:world.bodies())before.push_back(pose(b));
            StepMetrics metrics;
            try{metrics=world.step();}
            catch(const std::exception& e) {
                fault=e.what();
                require(tick==41,"exception occurred before archived fault tick");
                require(fault=="CCD_BUDGET_EXCEEDED: actual body=28 substep=1 stage=position cumulative_surface_travel=2.03697 voxels/substep; limit=2",
                        "fault differs from archived gate");
                std::ofstream out(prefix+"-guard.json");out<<std::setprecision(17);
                out<<"{\n\"diagnostic_only\":true,\"engine_source_commit\":\""<<source_revision<<"\",\"attempted_tick\":41,\"completed_tick_counter\":"<<world.tick()
                   <<",\"last_completed_hash\":\""<<archived.back().hash<<"\",\"partial_world_hash\":\""<<world.stateHash()
                   <<"\",\"fault\":\""<<escaped(fault)<<"\",\n"
                   <<"\"scope\":\"partial tick; guard rejects the next motion before applying it; previous tick operations are not rolled back\",\n"
                   <<"\"motion_budget_scope\":\"sum of integration and all position-correction translations plus radius times rotation angles in substep 1; not the size of one row\",\n"
                   <<"\"body_28\":";writeBody(out,world.body(28),before[28]);out<<"\n}\n";
                break;
            }
            require(tick<=archived.size(),"archived fault no longer occurs");
            const auto& expected=archived[tick-1];
            require(expected.tick==tick&&world.stateHash()==expected.hash,"completed tick state hash mismatch");
            const auto overlap=validateDynamicOverlap(world);
            const double difference=std::abs(overlap.max_overlap-expected.overlap);
            max_sat_difference=std::max(max_sat_difference,difference);
            require(difference<1e-12,"completed tick independent SAT differs from CSV");
            ++verified;
            if(overlap.max_overlap>maximum_sat) {
                maximum_sat=overlap.max_overlap;sat_tick=tick;sat_hash=world.stateHash();worst_metrics=metrics;
                const BodyId a=std::min(overlap.max_overlap_body_a,overlap.max_overlap_body_b),b=std::max(overlap.max_overlap_body_a,overlap.max_overlap_body_b);
                worst_a=world.body(a);worst_b=world.body(b);before_a=before[a];before_b=before[b];
            }
            for(const auto& body:world.bodies())if(!body.is_static) {
                const auto observation=observeGround(body,world.body(0));
                if(observation.penetration>maximum_floor) {
                    maximum_floor=observation.penetration;floor_tick=tick;floor_hash=world.stateHash();
                    worst_floor_body=body;before_floor=before[body.id];
                }
            }
        }
        require(verified==40&&!fault.empty()&&worst_a&&worst_b&&worst_floor_body,"failure export incomplete");
        require(sat_tick==37&&floor_tick==40,"peak failure tick differs from archived gate");
        require(std::abs(maximum_sat-.0485351544774)<1e-12&&std::abs(maximum_floor-.0371471171438)<1e-12,
                "peak geometry differs from archived gate JSON");
        writePair(prefix+"-pair.json",*worst_a,*worst_b,before_a,before_b,sat_tick,sat_hash,worst_metrics);
        {
            std::ofstream out(prefix+"-floor.json");out<<std::setprecision(17);
            out<<"{\n\"diagnostic_only\":true,\"engine_source_commit\":\""<<source_revision<<"\",\"tick\":"<<floor_tick
               <<",\"world_state_hash\":\""<<floor_hash<<"\",\"physical_floor_intrusion_m\":"<<maximum_floor
               <<",\"measurement\":\"maximum occupied surface-voxel corner depth below slab top, only inside floor footprint\",\n\"body\":";
            writeBody(out,*worst_floor_body,before_floor);out<<",\n\"floor\":";writeBody(out,world.body(0),pose(world.body(0)));
            out<<",\n\"fresh_manifold_floor_a\":";writeFreshManifold(out,world.body(0),*worst_floor_body);out<<"\n}\n";
        }
        {
            std::ofstream out(prefix+"-replay.json");out<<std::setprecision(17);
            out<<"{\n\"diagnostic_only\":true,\"engine_source_commit\":\""<<source_revision<<"\",\"initial_hash\":\"9926884330063492863\",\n"
               <<"\"completed_hashes_verified\":"<<verified<<",\"all_40_hashes_match\":true,\"maximum_sat_difference_from_csv_m\":"<<max_sat_difference
               <<",\"worst_sat_tick\":"<<sat_tick<<",\"worst_sat_pair\":["<<worst_a->id<<','<<worst_b->id<<"],\"worst_sat_m\":"<<maximum_sat
               <<",\"worst_floor_tick\":"<<floor_tick<<",\"worst_floor_body\":"<<worst_floor_body->id<<",\"worst_floor_intrusion_m\":"<<maximum_floor
               <<",\"fault_reproduced\":true,\"fault\":\""<<escaped(fault)<<"\",\"simulation_resumed_after_fault\":false,\n\"verified_hashes\":[";
            for(std::size_t i=0;i<archived.size();++i){if(i)out<<',';out<<'"'<<archived[i].hash<<'"';}
            out<<"]\n}\n";
        }
        std::cout<<std::setprecision(17)<<"PASS failure export: verified_hashes="<<verified<<"/40 worst_sat_tick="<<sat_tick
           <<" pair="<<worst_a->id<<','<<worst_b->id<<" sat_m="<<maximum_sat<<" floor_tick="<<floor_tick
           <<" floor_body="<<worst_floor_body->id<<" floor_intrusion_m="<<maximum_floor<<"\nreproduced_fault="<<fault<<'\n';
        return 0;
    }catch(const std::exception& e){std::cerr<<"failure export error: "<<e.what()<<'\n';return 1;}
}
