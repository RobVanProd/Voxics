#include "gate1_block_report.hpp"
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#endif

using namespace voxics;
using Clock=std::chrono::steady_clock;

namespace {
// Forward-run persistence telemetry only; never a source of response geometry.
struct HistoryCounter { const char* name; std::uint64_t StepMetrics::*member; };
constexpr std::array history_counters{
    HistoryCounter{"manifold_history_buckets",&StepMetrics::manifold_history_buckets},
    HistoryCounter{"manifold_history_matched_hints",&StepMetrics::manifold_history_matched_hints},
    HistoryCounter{"manifold_history_subsets",&StepMetrics::manifold_history_subsets},
    HistoryCounter{"manifold_history_replacements",&StepMetrics::manifold_history_replacements},
    HistoryCounter{"manifold_history_retained_rows",&StepMetrics::manifold_history_retained_rows},
    HistoryCounter{"manifold_history_area_rejections",&StepMetrics::manifold_history_area_rejections},
    HistoryCounter{"manifold_history_degenerate_fallbacks",&StepMetrics::manifold_history_degenerate_fallbacks}
};
struct HistoryTelemetry {
    StepMetrics totals{};
    double loss{},budget{},ratio{};
    std::size_t workspace{};
    void add(const StepMetrics& m) {
        for(const auto& field:history_counters)totals.*(field.member)+=m.*(field.member);
        loss=std::max(loss,m.max_manifold_history_area_loss_m2);
        budget=std::max(budget,m.max_manifold_history_area_budget_m2);
        ratio=std::max(ratio,m.max_manifold_history_area_loss_ratio);
        workspace=std::max(workspace,m.manifold_history_workspace_peak_bytes);
    }
};
bool historyValid(const StepMetrics& m) {
    return std::isfinite(m.max_manifold_history_area_loss_m2)&&m.max_manifold_history_area_loss_m2>=0
        &&std::isfinite(m.max_manifold_history_area_budget_m2)&&m.max_manifold_history_area_budget_m2>=0
        &&std::isfinite(m.max_manifold_history_area_loss_ratio)&&m.max_manifold_history_area_loss_ratio>=0
        &&m.max_manifold_history_area_loss_ratio<=1+64*std::numeric_limits<double>::epsilon()
        &&m.manifold_history_workspace_peak_bytes<=m.memory_bytes;
}
void historyCsvHeader(std::ostream& out) {
    for(const auto& field:history_counters)out<<','<<field.name;
    out<<",max_manifold_history_area_loss_m2,max_manifold_history_area_budget_m2,max_manifold_history_area_loss_ratio,manifold_history_workspace_peak_bytes";
}
void historyCsvRow(std::ostream& out,const StepMetrics& m) {
    for(const auto& field:history_counters)out<<','<<(m.*(field.member));
    out<<','<<m.max_manifold_history_area_loss_m2<<','<<m.max_manifold_history_area_budget_m2
       <<','<<m.max_manifold_history_area_loss_ratio<<','<<m.manifold_history_workspace_peak_bytes;
}
void historyJson(std::ostream& out,const HistoryTelemetry& h) {
    out<<"{\"scope\":\"completed forward-run ticks only; replay excluded\""
       <<",\"model\":\"fresh hull-vertex hints under existing correspondence guards; mandatory deepest and class/cardinality caps unchanged; unchanged fresh reducer is the fallback\""
       <<",\"quality_allowance\":\"reference perimeter * match distance + pi * match distance squared; declared area budget, not a same-hull proof\""
       <<",\"solver_order\":\"canonical ContactKey after cache hydration; public manifold priority order retained\"";
    for(const auto& field:history_counters)out<<",\""<<field.name<<"\":"<<(h.totals.*(field.member));
    out<<",\"max_manifold_history_area_loss_m2\":"<<h.loss
       <<",\"max_manifold_history_area_budget_m2\":"<<h.budget
       <<",\"max_manifold_history_area_loss_ratio\":"<<h.ratio
       <<",\"manifold_history_workspace_peak_bytes\":"<<h.workspace
       <<",\"workspace_included_in_engine_memory\":true}";
}
struct CoherenceCounter { const char* name; std::uint64_t StepMetrics::*member; };
constexpr std::array coherence_counters{
    CoherenceCounter{"warm_exact_hits",&StepMetrics::warm_exact_hits},
    CoherenceCounter{"warm_geometric_hits",&StepMetrics::warm_geometric_hits},
    CoherenceCounter{"warm_dynamic_hits",&StepMetrics::warm_dynamic_hits},
    CoherenceCounter{"warm_optimized_hits",&StepMetrics::warm_optimized_hits},
    CoherenceCounter{"warm_positive_impulse_hits",&StepMetrics::warm_positive_impulse_hits},
    CoherenceCounter{"dynamic_contact_rows",&StepMetrics::dynamic_contact_rows},
    CoherenceCounter{"optimized_contact_rows",&StepMetrics::optimized_contact_rows},
    CoherenceCounter{"warm_cold_no_pair",&StepMetrics::warm_cold_no_pair},
    CoherenceCounter{"warm_cold_revision",&StepMetrics::warm_cold_revision},
    CoherenceCounter{"warm_cold_separated",&StepMetrics::warm_cold_separated},
    CoherenceCounter{"warm_cold_kind",&StepMetrics::warm_cold_kind},
    CoherenceCounter{"warm_cold_normal",&StepMetrics::warm_cold_normal},
    CoherenceCounter{"warm_cold_anchor",&StepMetrics::warm_cold_anchor},
    CoherenceCounter{"warm_cold_conflict",&StepMetrics::warm_cold_conflict},
    CoherenceCounter{"rejected_penetrating_normals",&StepMetrics::rejected_penetrating_normals},
    CoherenceCounter{"compatible_exit_recoveries",&StepMetrics::compatible_exit_recoveries},
    CoherenceCounter{"compatible_exit_failures",&StepMetrics::compatible_exit_failures}
 };
constexpr std::array performance_counters{
    CoherenceCounter{"narrowphase_pair_calls",&StepMetrics::narrowphase_pair_calls},
    CoherenceCounter{"narrowphase_sdf_pair_calls",&StepMetrics::narrowphase_sdf_pair_calls},
    CoherenceCounter{"narrowphase_plane_pair_calls",&StepMetrics::narrowphase_plane_pair_calls},
    CoherenceCounter{"scalar_field_probes",&StepMetrics::scalar_field_probes},
    CoherenceCounter{"full_field_probes",&StepMetrics::full_field_probes},
    CoherenceCounter{"projection_pruned_planes",&StepMetrics::projection_pruned_planes},
    CoherenceCounter{"projection_pruned_rows",&StepMetrics::projection_pruned_rows}
};
void performanceCsvHeader(std::ostream& out) {
    for(const auto& field:performance_counters)out<<','<<field.name;
    out<<",narrowphase_pair_elapsed_ms,narrowphase_threads,narrowphase_executor_bytes,narrowphase_task_slot_peak_bytes,narrowphase_history_workspace_bound_bytes";
}
void performanceCsvRow(std::ostream& out,const StepMetrics& metrics) {
    for(const auto& field:performance_counters)out<<','<<(metrics.*(field.member));
    out<<','<<metrics.narrowphase_pair_elapsed_ms<<','<<metrics.narrowphase_threads
       <<','<<metrics.narrowphase_executor_bytes<<','<<metrics.narrowphase_task_slot_peak_bytes
       <<','<<metrics.narrowphase_history_workspace_bound_bytes;
}
void performanceJson(std::ostream& out,const StepMetrics& totals,double narrowphase_ms) {
    out<<"{\"scope\":\"completed forward ticks; actual summed pair calls across substeps; replay excluded\""
       <<",\"pair_elapsed_contract\":\"sum of steady-clock elapsed pair work including history lookup; not CPU time; parallel batch wall per call is throughput\"";
    for(const auto& field:performance_counters)out<<",\""<<field.name<<"\":"<<(totals.*(field.member));
    out<<",\"narrowphase_threads\":"<<totals.narrowphase_threads
       <<",\"executor_peak_capacity_bytes\":"<<totals.narrowphase_executor_bytes
       <<",\"task_slot_peak_capacity_bytes\":"<<totals.narrowphase_task_slot_peak_bytes
       <<",\"history_workspace_capacity_bound_bytes\":"<<totals.narrowphase_history_workspace_bound_bytes
       <<",\"memory_scope\":\"executor and task capacities counted; history is an observed per-pair maximum times concurrent capacity bound; OS thread stacks, allocator overhead and other untracked collision temporaries excluded; process RSS separate\"";
    out<<",\"narrowphase_pair_elapsed_ms\":"<<totals.narrowphase_pair_elapsed_ms
       <<",\"pair_elapsed_mean_us\":";
    if(totals.narrowphase_pair_calls)out<<1000*totals.narrowphase_pair_elapsed_ms/totals.narrowphase_pair_calls;
    else out<<"null";
    out<<",\"inclusive_narrowphase_wall_per_call_us\":";
    if(totals.narrowphase_pair_calls)out<<1000*narrowphase_ms/totals.narrowphase_pair_calls;
    else out<<"null";
    out<<'}';
}
struct Rng {
    std::uint32_t state;
    std::uint32_t next() { state^=state<<13; state^=state>>17; state^=state<<5; return state; }
    double signedUnit() { return 2.0*static_cast<double>(next()&0xffffffU)/16777215.0-1.0; }
};
struct Options {
    std::string output="reports/gate1";
    std::string fixture="infinite-plane-v2";
    int count=216;
    int frames=360;
    int substeps=4;
    int threads=1;
    std::uint32_t seed=0x564f5849U;
    bool no_sleep=false;
    bool research_floor_support=false;
    bool research_contact_blocks=false;
    bool research_load_horizon=false;
    bool research_linked_rubble=false;
    bool research_collision_coverage=false;
};
std::string escaped(const std::string& s) {
    std::string r;
    for(char c:s) { if(c=='"'||c=='\\')r+='\\'; if(c=='\n')r+="\\n"; else r+=c; }
    return r;
}
double percentile(std::vector<double> values,double p) {
    if(values.empty())return 0.0;
    std::sort(values.begin(),values.end());
    const std::size_t i=static_cast<std::size_t>(std::ceil(p*static_cast<double>(values.size())))-1;
    return values[std::min(i,values.size()-1)];
}
double median(std::vector<double> values) {
    if(values.empty())return 0.0;
    std::sort(values.begin(),values.end());
    const auto middle=values.size()/2;
    return values.size()%2?values[middle]:(values[middle-1]+values[middle])*.5;
}
std::string cpuName() {
    std::ifstream f("/proc/cpuinfo"); std::string line;
    while(std::getline(f,line))if(line.rfind("model name",0)==0) {
        const auto k=line.find(':');return k==std::string::npos?line:line.substr(k+2);
    }
    return "not reported by execution environment";
}
std::string compilerName() {
#ifdef __VERSION__
    return __VERSION__;
#else
    return "C++20 compiler; version macro unavailable";
#endif
}
std::uint64_t peakRssBytes() {
#if defined(__unix__) || defined(__APPLE__)
    rusage usage{};
    if(getrusage(RUSAGE_SELF,&usage)!=0)return 0;
#if defined(__APPLE__)
    return static_cast<std::uint64_t>(usage.ru_maxrss);
#else
    return static_cast<std::uint64_t>(usage.ru_maxrss)*1024U;
#endif
#else
    return 0;
#endif
}
BrickMap chunk(int index,Rng& rng,std::size_t& voxel_count) {
    BrickMap map({5,5,5},0.1);
    voxel_count=0;
    for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x) {
        const int boundary=(x==0||x==4)+(y==0||y==4)+(z==0||z==4);
        const bool remove=boundary==3 || (boundary==2 && ((rng.next()+static_cast<unsigned>(index))%4==0));
        if(!remove) { map.setVoxel(x,y,z,1); ++voxel_count; }
    }
    if(voxel_count<64)throw std::runtime_error("fixture contains a non-Tier-1 chunk");
    return map;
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
    const bool infinite_plane=floor.kind==BodyKind::InfinitePlane;
    const IVec3 dims=floor.map.dimensions(); const double gh=floor.map.voxelSize();
    const Vec3 center=ground.inverse(b.position);
    GroundObservation result;
    // For the new plane this is only a historical-footprint diagnostic. The
    // infinite plane has no lateral edge; it does not impose this containment.
    result.center_outside_pad=infinite_plane
        ? (center.x<-1.6||center.x>5.6||center.z<-1.6||center.z>5.6)
        : (center.x<0||center.x>dims.x*gh||center.z<0||center.z>dims.z*gh);
    double highest_plane_distance=-std::numeric_limits<double>::infinity();
    for(const IVec3& v:b.map.surfaceVoxels())for(int k=0;k<8;++k) {
        const Vec3 p{(v.x+((k&1)?1:0))*h,(v.y+((k&2)?1:0))*h,(v.z+((k&4)?1:0))*h};
        const Vec3 world=t.apply(p),local=ground.inverse(world);
        result.lowest_world_y=std::min(result.lowest_world_y,world.y);
        if(infinite_plane) {
            result.penetration=std::max(result.penetration,std::max(0.0,-local.y));
            highest_plane_distance=std::max(highest_plane_distance,local.y);
        } else if(local.x>=0&&local.x<=dims.x*gh&&local.z>=0&&local.z<=dims.z*gh) {
            result.penetration=std::max(result.penetration,std::max(0.0,dims.y*gh-local.y));
            if(local.y<0)result.below_floor_inside_footprint=true;
        }
    }
    // The infinite half-space has no slab bottom. This flag detects a complete
    // occupied-body crossing; any partial intrusion still faces the25mm gate.
    if(infinite_plane)result.below_floor_inside_footprint=highest_plane_distance<0;
    return result;
}
bool finiteBody(const Body& b) {
    return finite(b.position)&&finite(b.orientation)&&finite(b.linear_velocity)&&finite(b.angular_velocity);
}
void snapshotVector(std::ostream& out,Vec3 value) {
    out<<'['<<value.x<<','<<value.y<<','<<value.z<<']';
}
void snapshotQuaternion(std::ostream& out,Quat value) {
    out<<'['<<value.w<<','<<value.x<<','<<value.y<<','<<value.z<<']';
}
void snapshotBody(std::ostream& out,const Body& body) {
    const bool voxel=body.kind==BodyKind::Voxel;
    const Transform grid=body.gridTransform();
    out<<"{\"id\":"<<body.id<<",\"kind\":\""<<(voxel?"Voxel":"InfinitePlane")
       <<"\",\"static\":"<<body.is_static<<",\"sleeping\":"<<body.sleeping
       <<",\"sleep_timer_s\":"<<body.sleep_timer<<",\"grid_transform\":{\"position\":";
    snapshotVector(out,grid.position);out<<",\"rotation_wxyz\":";snapshotQuaternion(out,grid.rotation);
    out<<"},\"position_com\":";snapshotVector(out,body.position);
    out<<",\"orientation_wxyz\":";snapshotQuaternion(out,body.orientation);
    out<<",\"local_com\":";snapshotVector(out,body.local_com);
    out<<",\"linear_velocity\":";snapshotVector(out,body.linear_velocity);
    out<<",\"angular_velocity\":";snapshotVector(out,body.angular_velocity);
    out<<",\"mass_kg\":"<<body.mass<<",\"inverse_mass\":"<<body.inv_mass<<",\"inertia_local\":[";
    for(std::size_t i=0;i<body.inertia_local.a.size();++i) {
        if(i)out<<',';
        out<<body.inertia_local.a[i];
    }
    out<<"],\"voxel_size_m\":";
    if(voxel)out<<body.map.voxelSize();else out<<"null";
    out<<",\"voxel_dimensions\":";
    if(voxel) {
        const auto dims=body.map.dimensions();out<<'['<<dims.x<<','<<dims.y<<','<<dims.z<<']';
    } else out<<"null";
    out<<",\"voxel_revision\":\""<<body.map.revision()<<"\",\"material_1_density_kg_m3\":";
    if(voxel)out<<body.map.material(1).density;else out<<"null";
    // The benchmark's immutable maps use material1 only. Preserve each packed
    // value as well as coordinates so the recorded occupancy is self-contained.
    out<<",\"occupied_voxel_fields\":[\"x\",\"y\",\"z\",\"packed_value\"],\"occupied_voxels\":[";
    bool first=true;
    for(IVec3 p:body.map.solidVoxels()) {
        if(!first)out<<',';
        first=false;
        out<<'['<<p.x<<','<<p.y<<','<<p.z<<','<<body.map.voxel(p)<<']';
    }
    out<<"]}";
}
std::string peakSnapshot(const World& world,const std::string& fixture,std::uint64_t state_hash,
                         const char* kind,double depth,const std::vector<BodyId>& ids) {
    std::ostringstream out;out<<std::boolalpha<<std::setprecision(17);
    out<<"{\"captured\":true,\"peak_kind\":\""<<kind<<"\",\"fixture\":\""<<escaped(fixture)
       <<"\",\"tick\":"<<world.tick()<<",\"state_hash\":\""<<state_hash<<"\",\"depth_m\":"<<depth
       <<",\"scope\":\"static geometric reproduction only; impulse cache and surrounding bodies not captured\""
       <<",\"pair_order\":\"ascending original body IDs\",\"fresh_collision_queries_performed\":false,\"bodies\":[";
    for(std::size_t i=0;i<ids.size();++i) {
        if(i)out<<',';
        snapshotBody(out,world.body(ids[i]));
    }
    out<<"]}\n";return out.str();
}
void savePeakSnapshot(const std::string& path,const std::string& snapshot,const char* kind) {
    std::ofstream out(path);
    if(!out)throw std::runtime_error("cannot create sampled peak snapshot: "+path);
    if(snapshot.empty())out<<"{\"captured\":false,\"peak_kind\":\""<<kind
        <<"\",\"reason\":\"no positive sampled depth in completed ticks\"}\n";
    else out<<snapshot;
    if(!out)throw std::runtime_error("cannot write sampled peak snapshot: "+path);
}
} // namespace

int main(int argc,char** argv) {
    block_report::Work work;
    if((argc==2 || (argc==3 && std::string(argv[2])=="--check-only"))
       && std::string(argv[1])=="--execution-policy") {
        std::cout<<(work.fixed?"fixed":"ordinary")<<'\n';
        return 0;
    }
    Options opt;
    try {
        for(int i=1;i<argc;++i) {
            const std::string arg=argv[i];
            if(arg=="--research-floor-support")opt.research_floor_support=true;
            else if(arg=="--research-contact-blocks")opt.research_contact_blocks=true;
            else if(arg=="--research-collision-coverage")
                opt.research_collision_coverage=opt.research_linked_rubble=opt.research_load_horizon=opt.research_contact_blocks=true;
            else if(arg=="--research-linked-rubble")
                opt.research_linked_rubble=opt.research_load_horizon=opt.research_contact_blocks=true;
            else if(arg=="--research-load-horizon")opt.research_load_horizon=opt.research_contact_blocks=true;
            else if(arg=="--no-sleep")opt.no_sleep=true;
            else if((arg=="--output"||arg=="--fixture"||arg=="--count"||arg=="--frames"||arg=="--seed"||arg=="--substeps"||arg=="--threads")&&i+1<argc) {
                const std::string value=argv[++i];
                if(arg=="--output")opt.output=value;
                else if(arg=="--fixture")opt.fixture=value;
                else if(arg=="--count")opt.count=std::stoi(value);
                else if(arg=="--frames")opt.frames=std::stoi(value);
                else if(arg=="--substeps")opt.substeps=std::stoi(value);
                else if(arg=="--threads")opt.threads=std::stoi(value);
                else opt.seed=static_cast<std::uint32_t>(std::stoul(value));
            } else throw std::runtime_error("usage: gate1_bench [--output prefix] [--fixture infinite-plane-v2|finite-pad-v1] [--count 216] [--frames 360] [--seed integer] [--substeps 2|4] [--threads 1..64] [--no-sleep] [--research-floor-support] [--research-contact-blocks|--research-load-horizon|--research-linked-rubble|--research-collision-coverage]");
        }
        if(opt.count<1||opt.count>216||opt.frames<1)throw std::runtime_error("count must be 1..216 and frames must be positive");
        if(opt.threads<1||opt.threads>64)throw std::runtime_error("threads must be 1..64 including the caller");
        if(opt.substeps!=2&&opt.substeps!=4)throw std::runtime_error("substeps must be 2 or 4");
        if(opt.seed==0)throw std::runtime_error("xorshift seed must be nonzero");
        if(opt.fixture!="infinite-plane-v2"&&opt.fixture!="finite-pad-v1")
            throw std::runtime_error("fixture must be infinite-plane-v2 or finite-pad-v1");
        const bool infinite_floor=opt.fixture=="infinite-plane-v2";
        const std::filesystem::path prefix(opt.output);
        if(!prefix.parent_path().empty())std::filesystem::create_directories(prefix.parent_path());
        if(std::filesystem::exists(opt.output+".csv")||std::filesystem::exists(opt.output+".json")
           ||std::filesystem::exists(opt.output+"-peak-sat.json")||std::filesystem::exists(opt.output+"-peak-floor.json"))
            throw std::runtime_error("output prefix already contains evidence; choose a new prefix");
        std::ofstream csv(opt.output+".csv");
        csv<<"tick,simulation_s,physics_ms,broadphase_ms,narrowphase_ms,solver_ms,candidate_pairs,dynamic_contact_pairs,raw_contacts,contacts,sleeping,active,max_penetration_m,max_linear_m_s,max_angular_rad_s,warm_hits,memory_bytes,lowest_surface_y_m,state_hash,sdf_queries,invalid_gradients,saturated_queries,outside_band_queries,omitted_normal_groups,max_motion_ratio,oracle_max_overlap_m,oracle_voxel_pairs,oracle_ms,centers_outside_pad,dynamic_impulse_pairs,oracle_body_a,oracle_body_b,rejected_speculative_normals,geometry_refreshes,total_contact_rows,position_sdf_queries,final_sdf_queries,final_retained_contacts,projection_probes,projection_failures,optimized_patches,patch_search_limit_hits,boundary_normal_queries,max_actual_motion_ratio,max_discovery_envelope_ratio,discovery_envelope_exceedances,analytic_pairs,analytic_queries,analytic_refresh_queries,analytic_contacts,duplicate_contacts,projection_face_tests,candidate_refresh_passes,candidate_refresh_evaluations,candidate_refresh_admitted,candidate_refresh_contacts,peak_candidate_witnesses,candidate_pool_peak_bytes,floor_intrusion_m,floor_intrusion_body,position_anchor_updates,final_anchor_updates,position_correction_count,max_position_correction_m,max_position_surface_motion_m,max_position_rotation_rad,max_position_linear_rate,max_position_angular_rate,geometry_budget_ok,position_correction_caps_ok,contact_wake_events,discarded_sleeping_contact_rows,staged_manifold_peak_bytes";
        for(const auto& field:coherence_counters)csv<<','<<field.name;
        csv<<",warm_max_anchor_displacement_m,warm_normal_impulse_sum,position_body_updates,position_island_scale_events,min_position_island_scale,max_position_virtual_linear_rate,max_position_virtual_angular_rate,max_position_virtual_surface_motion_m,position_workspace_peak_bytes";historyCsvHeader(csv);performanceCsvHeader(csv);
        if(opt.research_contact_blocks)block_report::header(csv);
        work.header(csv);
        if(opt.research_load_horizon)csv<<",step_return_ms";
        if(opt.research_linked_rubble)for(const auto& c:block_report::linked)csv<<",prp03_"<<c.name;
        if(opt.research_collision_coverage) {
            for(const auto& c:block_report::coverage_totals)csv<<",prp04_"<<c.name;
            csv<<",prp04_first_substep,prp04_first_a,prp04_first_b,prp04_event_digest";
        }
        if(opt.research_floor_support)csv<<",floor_support_trials,floor_support_admissions,floor_support_exits,floor_support_overflow";
        csv<<'\n';
        csv<<std::setprecision(17);
        WorldConfig config;
        config.substeps=static_cast<unsigned>(opt.substeps);
        config.narrowphase_threads=static_cast<unsigned>(opt.threads);
        config.friction=0.7;
        config.restitution=0.0;
        config.sleep_enabled=!opt.no_sleep;
        config.research_floor_support=opt.research_floor_support;
        config.research_contact_blocks=opt.research_contact_blocks;
        config.research_load_horizon=opt.research_load_horizon;
        config.research_linked_rubble=opt.research_linked_rubble;
        config.research_collision_coverage=opt.research_collision_coverage;
        World world(config);
        const auto setup_start=Clock::now();
        BodyId floor_id;
        if(infinite_floor)floor_id=world.addStaticPlane();
        else {
            BrickMap floor({48,4,48},0.15);
            for(int z=0;z<48;++z)for(int y=0;y<4;++y)for(int x=0;x<48;++x)floor.setVoxel(x,y,z,1);
            floor_id=world.addBody(std::move(floor),{{-1.6,-0.6,-1.6},{}},true);
        }
        Rng rng{opt.seed};
        std::vector<BodyId> dynamic_ids;
        std::size_t voxel_count=0,min_voxels=512,max_voxels=0;
        for(int i=0;i<opt.count;++i) {
            std::size_t count=0; BrickMap map=chunk(i,rng,count);
            voxel_count+=count; min_voxels=std::min(min_voxels,count);max_voxels=std::max(max_voxels,count);
            const int x=i%6,z=(i/6)%6,y=i/36;
            const Quat q=normalized(axisAngle({0,1,0},rng.signedUnit()*0.24)*
                                    axisAngle({1,0,0},rng.signedUnit()*0.12)*
                                    axisAngle({0,0,1},rng.signedUnit()*0.12));
            const Vec3 center{x*0.70+0.25,0.80+y*0.75,z*0.70+0.25};
            const Transform pose{center-rotate(q,{0.25,0.25,0.25}),q};
            dynamic_ids.push_back(world.addBody(std::move(map),pose));
        }
        const auto initial_overlap=validateDynamicOverlap(world);
        if(initial_overlap.max_overlap>1e-9)throw std::runtime_error("fixture starts with occupied voxel overlap: pair="+
            std::to_string(initial_overlap.max_overlap_body_a)+","+std::to_string(initial_overlap.max_overlap_body_b)+
            " penetration_m="+std::to_string(initial_overlap.max_overlap));
        ProjectionCacheStats cache_setup;
        for(const Body& body:world.bodies())if(body.shape) {
            const auto cache=body.shape->projectionCacheStats();
            cache_setup.considered_tiles+=cache.considered_tiles;
            cache_setup.field_node_reads+=cache.field_node_reads;
            cache_setup.scalar_queries+=cache.scalar_queries;
            cache_setup.boundary_tiles+=cache.boundary_tiles;
            cache_setup.unavailable_sign_tiles+=cache.unavailable_sign_tiles;
            cache_setup.owned_capacity_bytes+=cache.owned_capacity_bytes;
            cache_setup.build_ms+=cache.build_ms;
        }
        world.captureBaseline();
        const auto initial_hash=world.stateHash();
        const double setup_ms=std::chrono::duration<double,std::milli>(Clock::now()-setup_start).count();
        std::vector<std::uint64_t> hashes;
        std::vector<double> times,active_times;
        std::vector<double> return_times;
        std::string fault;
        int first_all_sleep_tick=-1,sleeping_at_300=-1;
        bool finite_state=true,tunneled=false,sleep_persisted=true,escaped_pad=false;
        bool architecture_pass=true,position_caps_pass=true;
        std::size_t peak_contacts=0,peak_raw=0,peak_memory=world.memoryBytes(),max_dynamic_pairs=0;
        std::size_t max_dynamic_impulse_pairs=0;
        std::uint64_t total_omitted_normal_groups=0,total_sdf_queries=0;
        std::uint64_t total_analytic_pairs=0,total_analytic_queries=0,total_analytic_refresh_queries=0,total_analytic_contacts=0;
        double total_tick_ms=0,total_narrowphase_ms=0;
        StepMetrics coherence_totals;
        StepMetrics performance_totals;
        performance_totals.narrowphase_threads=config.narrowphase_threads;
        std::uint64_t total_warm_hits=0;
        double max_warm_anchor_displacement=0,total_warm_normal_impulse=0;
        std::uint64_t total_duplicate_contacts=0,total_projection_face_tests=0;
        std::uint64_t total_candidate_refresh_passes=0,total_candidate_refresh_evaluations=0;
        std::uint64_t total_candidate_refresh_admitted=0,total_candidate_refresh_contacts=0;
        std::uint64_t max_candidate_refresh_passes=0,peak_candidate_witnesses=0;
        std::size_t candidate_pool_peak_bytes=0;
        std::uint64_t total_rejected_speculative_normals=0;
        std::uint64_t max_geometry_refreshes=0,total_contact_rows=0,total_position_sdf_queries=0;
        std::uint64_t total_projection_probes=0,total_projection_failures=0;
        std::uint64_t total_optimized_patches=0,total_patch_search_limit_hits=0,total_boundary_normal_queries=0;
        std::uint64_t total_final_sdf_queries=0,total_final_retained_contacts=0,total_envelope_exceedances=0;
        double max_actual_motion_ratio=0,max_discovery_envelope_ratio=0;
        double max_penetration=0,max_floor_penetration=0,last_linear=0,last_angular=0;
        double max_voxel_overlap=0,total_oracle_ms=0;
        int max_floor_tick=-1,max_voxel_tick=-1;
        std::int64_t max_floor_body=-1,max_voxel_body_a=-1,max_voxel_body_b=-1;
        std::uint64_t total_position_anchor_updates=0,total_final_anchor_updates=0,total_position_corrections=0;
        std::uint64_t total_position_body_updates=0,total_position_island_scale_events=0;
        double min_position_island_scale=1,max_position_virtual_linear_rate=0,max_position_virtual_angular_rate=0;
        double max_position_virtual_surface_motion=0;
        std::size_t peak_position_workspace_bytes=0;HistoryTelemetry history;
        std::uint64_t total_contact_wake_events=0,total_discarded_sleeping_rows=0;
        std::size_t peak_staged_manifold_bytes=0;
        double max_position_correction=0,max_position_surface_motion=0,max_position_rotation=0;
        double max_position_linear_rate=0,max_position_angular_rate=0;
        std::string peak_sat_snapshot,peak_floor_snapshot;
        std::size_t last_sleeping=0;
        for(int step=0;step<opt.frames;++step) {
            try {
                const auto before_step=opt.research_load_horizon?Clock::now():Clock::time_point{};
                const auto metrics=world.step();
                if(opt.research_load_horizon)
                    return_times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-before_step).count());
                const auto hash=world.stateHash();hashes.push_back(hash);
                const auto oracle_start=Clock::now();
                const auto overlap=validateDynamicOverlap(world);
                const double oracle_ms=std::chrono::duration<double,std::milli>(Clock::now()-oracle_start).count();
                total_oracle_ms+=oracle_ms;
                if(overlap.max_overlap>max_voxel_overlap) {
                    max_voxel_overlap=overlap.max_overlap;max_voxel_tick=step+1;
                    max_voxel_body_a=overlap.max_overlap_body_a;max_voxel_body_b=overlap.max_overlap_body_b;
                    peak_sat_snapshot=peakSnapshot(world,opt.fixture,hash,"independent_voxel_sat",overlap.max_overlap,
                        {std::min(overlap.max_overlap_body_a,overlap.max_overlap_body_b),
                         std::max(overlap.max_overlap_body_a,overlap.max_overlap_body_b)});
                }
                times.push_back(metrics.tick_ms);
                if(metrics.active_bodies>0)active_times.push_back(metrics.tick_ms);
                double min_y=std::numeric_limits<double>::infinity();
                double floor_intrusion=0;
                std::int64_t floor_intrusion_body=-1;
                std::size_t centers_outside_pad=0;
                for(const BodyId id:dynamic_ids) {
                    const Body& b=world.body(id);finite_state=finite_state&&finiteBody(b);
                    const auto ground=observeGround(b,world.body(floor_id));
                    min_y=std::min(min_y,ground.lowest_world_y);
                    if(ground.penetration>floor_intrusion) {
                        floor_intrusion=ground.penetration;floor_intrusion_body=id;
                    }
                    if(ground.penetration>max_floor_penetration) {
                        max_floor_penetration=ground.penetration;max_floor_tick=step+1;max_floor_body=id;
                        peak_floor_snapshot=peakSnapshot(world,opt.fixture,hash,"occupied_corner_floor_intrusion",ground.penetration,
                            {std::min(floor_id,id),std::max(floor_id,id)});
                    }
                    tunneled=tunneled||ground.below_floor_inside_footprint;
                    if(ground.center_outside_pad)++centers_outside_pad;
                }
                escaped_pad=escaped_pad||centers_outside_pad>0;
                const bool geometry_budget_ok=metrics.geometry_refreshes==config.substeps
                    && metrics.candidate_refresh_passes==0 && metrics.candidate_refresh_evaluations==0
                    && metrics.candidate_refresh_admitted==0 && metrics.candidate_refresh_contacts==0
                    && metrics.peak_candidate_witnesses==0 && metrics.candidate_pool_peak_bytes==0
                    && metrics.position_sdf_queries==0 && metrics.final_sdf_queries==0
                    && metrics.analytic_refresh_queries==0;
                architecture_pass=architecture_pass&&geometry_budget_ok&&historyValid(metrics);
                const double cap_rounding=1+64*std::numeric_limits<double>::epsilon();
                const bool correction_caps_ok=std::isfinite(metrics.max_position_correction_m)
                    &&metrics.max_position_correction_m>=0
                    &&metrics.max_position_correction_m<=config.max_position_correction_m*cap_rounding
                    &&std::isfinite(metrics.max_position_surface_motion_m)&&metrics.max_position_surface_motion_m>=0
                    &&metrics.max_position_surface_motion_m<=config.max_position_surface_motion_m*cap_rounding
                    &&std::isfinite(metrics.max_position_virtual_surface_motion_m)&&metrics.max_position_virtual_surface_motion_m>=0
                    &&metrics.max_position_virtual_surface_motion_m<=config.max_position_surface_motion_m*cap_rounding
                    &&std::isfinite(metrics.min_position_island_scale)&&metrics.min_position_island_scale>0
                    &&metrics.min_position_island_scale<=1
                    &&std::isfinite(metrics.max_position_linear_rate)&&metrics.max_position_linear_rate>=0
                    &&std::isfinite(metrics.max_position_angular_rate)&&metrics.max_position_angular_rate>=0
                    &&std::isfinite(metrics.max_position_virtual_linear_rate)&&metrics.max_position_virtual_linear_rate>=0
                    &&std::isfinite(metrics.max_position_virtual_angular_rate)&&metrics.max_position_virtual_angular_rate>=0
                    &&metrics.position_body_updates<=std::uint64_t(opt.count)*config.substeps*config.position_iterations
                    &&metrics.position_workspace_peak_bytes<=metrics.memory_bytes;
                position_caps_pass=position_caps_pass&&correction_caps_ok;
                history.add(metrics);
                total_position_anchor_updates+=metrics.position_anchor_updates;
                total_final_anchor_updates+=metrics.final_anchor_updates;
                total_position_corrections+=metrics.position_correction_count;
                total_position_body_updates+=metrics.position_body_updates;
                total_position_island_scale_events+=metrics.position_island_scale_events;
                min_position_island_scale=std::min(min_position_island_scale,metrics.min_position_island_scale);
                max_position_virtual_linear_rate=std::max(max_position_virtual_linear_rate,metrics.max_position_virtual_linear_rate);
                max_position_virtual_angular_rate=std::max(max_position_virtual_angular_rate,metrics.max_position_virtual_angular_rate);
                max_position_virtual_surface_motion=std::max(max_position_virtual_surface_motion,metrics.max_position_virtual_surface_motion_m);
                peak_position_workspace_bytes=std::max(peak_position_workspace_bytes,metrics.position_workspace_peak_bytes);
                total_contact_wake_events+=metrics.contact_wake_events;
                total_discarded_sleeping_rows+=metrics.discarded_sleeping_contact_rows;
                peak_staged_manifold_bytes=std::max(peak_staged_manifold_bytes,metrics.staged_manifold_peak_bytes);
                max_position_correction=std::max(max_position_correction,metrics.max_position_correction_m);
                max_position_surface_motion=std::max(max_position_surface_motion,metrics.max_position_surface_motion_m);
                max_position_rotation=std::max(max_position_rotation,metrics.max_position_rotation_rad);
                max_position_linear_rate=std::max(max_position_linear_rate,metrics.max_position_linear_rate);
                max_position_angular_rate=std::max(max_position_angular_rate,metrics.max_position_angular_rate);
                peak_contacts=std::max<std::size_t>(peak_contacts,metrics.contacts);
                peak_raw=std::max<std::size_t>(peak_raw,metrics.raw_contacts);
                peak_memory=std::max<std::size_t>(peak_memory,metrics.memory_bytes);
                max_dynamic_pairs=std::max<std::size_t>(max_dynamic_pairs,metrics.dynamic_contact_pairs);
                max_dynamic_impulse_pairs=std::max<std::size_t>(max_dynamic_impulse_pairs,metrics.dynamic_impulse_pairs);
                max_penetration=std::max(max_penetration,metrics.max_penetration);
                total_omitted_normal_groups+=metrics.omitted_normal_groups;
                total_sdf_queries+=metrics.sdf_queries;
                total_analytic_pairs+=metrics.analytic_pairs;
                total_analytic_queries+=metrics.analytic_queries;
                total_analytic_refresh_queries+=metrics.analytic_refresh_queries;
                total_analytic_contacts+=metrics.analytic_contacts;
                total_duplicate_contacts+=metrics.duplicate_contacts;
                total_projection_face_tests+=metrics.projection_face_tests;
                total_candidate_refresh_passes+=metrics.candidate_refresh_passes;
                total_candidate_refresh_evaluations+=metrics.candidate_refresh_evaluations;
                total_candidate_refresh_admitted+=metrics.candidate_refresh_admitted;
                total_candidate_refresh_contacts+=metrics.candidate_refresh_contacts;
                max_candidate_refresh_passes=std::max(max_candidate_refresh_passes,metrics.candidate_refresh_passes);
                peak_candidate_witnesses=std::max(peak_candidate_witnesses,metrics.peak_candidate_witnesses);
                candidate_pool_peak_bytes=std::max(candidate_pool_peak_bytes,metrics.candidate_pool_peak_bytes);
                total_tick_ms+=metrics.tick_ms;total_narrowphase_ms+=metrics.narrowphase_ms;
                for(const auto& field:performance_counters)performance_totals.*(field.member)+=metrics.*(field.member);
                performance_totals.narrowphase_pair_elapsed_ms+=metrics.narrowphase_pair_elapsed_ms;
                performance_totals.narrowphase_threads=metrics.narrowphase_threads;
                performance_totals.narrowphase_executor_bytes=std::max(performance_totals.narrowphase_executor_bytes,metrics.narrowphase_executor_bytes);
                performance_totals.narrowphase_task_slot_peak_bytes=std::max(performance_totals.narrowphase_task_slot_peak_bytes,metrics.narrowphase_task_slot_peak_bytes);
                performance_totals.narrowphase_history_workspace_bound_bytes=std::max(performance_totals.narrowphase_history_workspace_bound_bytes,metrics.narrowphase_history_workspace_bound_bytes);
                for(const auto& field:coherence_counters)coherence_totals.*(field.member)+=metrics.*(field.member);
                total_warm_hits+=metrics.warm_hits;
                max_warm_anchor_displacement=std::max(max_warm_anchor_displacement,metrics.warm_max_anchor_displacement_m);
                total_warm_normal_impulse+=metrics.warm_normal_impulse_sum;
                total_rejected_speculative_normals+=metrics.rejected_speculative_normals;
                max_geometry_refreshes=std::max(max_geometry_refreshes,metrics.geometry_refreshes);
                total_contact_rows+=metrics.total_contact_rows;
                total_position_sdf_queries+=metrics.position_sdf_queries;
                total_projection_probes+=metrics.projection_probes;
                total_projection_failures+=metrics.projection_failures;
                total_optimized_patches+=metrics.optimized_patches;
                total_patch_search_limit_hits+=metrics.patch_search_limit_hits;
                total_boundary_normal_queries+=metrics.boundary_normal_queries;
                total_final_sdf_queries+=metrics.final_sdf_queries;
                total_final_retained_contacts+=metrics.final_retained_contacts;
                total_envelope_exceedances+=metrics.discovery_envelope_exceedances;
                max_actual_motion_ratio=std::max(max_actual_motion_ratio,metrics.max_actual_motion_ratio);
                max_discovery_envelope_ratio=std::max(max_discovery_envelope_ratio,metrics.max_discovery_envelope_ratio);
                last_linear=metrics.max_linear_speed;last_angular=metrics.max_angular_speed;last_sleeping=metrics.sleeping_bodies;
                if(metrics.sleeping_bodies==static_cast<std::size_t>(opt.count)&&first_all_sleep_tick<0)first_all_sleep_tick=step+1;
                if(step==299)sleeping_at_300=static_cast<int>(metrics.sleeping_bodies);
                if(first_all_sleep_tick>0&&metrics.sleeping_bodies!=static_cast<std::size_t>(opt.count))sleep_persisted=false;
                csv<<(step+1)<<','<<(step+1)*config.fixed_dt<<','<<metrics.tick_ms<<','<<metrics.broadphase_ms<<','<<metrics.narrowphase_ms<<','<<metrics.solver_ms<<','
                    <<metrics.candidate_pairs<<','<<metrics.dynamic_contact_pairs<<','<<metrics.raw_contacts<<','<<metrics.contacts<<','<<metrics.sleeping_bodies<<','
                    <<metrics.active_bodies<<','<<metrics.max_penetration<<','<<metrics.max_linear_speed<<','<<metrics.max_angular_speed<<','<<metrics.warm_hits<<','
                    <<metrics.memory_bytes<<','<<min_y<<','<<hash<<','<<metrics.sdf_queries<<','<<metrics.invalid_gradients<<','<<metrics.saturated_queries<<','
                    <<metrics.outside_band_queries<<','<<metrics.omitted_normal_groups<<','<<metrics.max_motion_ratio<<','<<overlap.max_overlap<<','<<overlap.voxel_pairs<<','<<oracle_ms<<','
                    <<centers_outside_pad<<','<<metrics.dynamic_impulse_pairs<<','<<overlap.max_overlap_body_a<<','<<overlap.max_overlap_body_b<<','<<metrics.rejected_speculative_normals<<','
                    <<metrics.geometry_refreshes<<','<<metrics.total_contact_rows<<','<<metrics.position_sdf_queries<<','
                    <<metrics.final_sdf_queries<<','<<metrics.final_retained_contacts<<','<<metrics.projection_probes<<','
                    <<metrics.projection_failures<<','<<metrics.optimized_patches<<','<<metrics.patch_search_limit_hits<<','
                    <<metrics.boundary_normal_queries<<','<<metrics.max_actual_motion_ratio<<','
                    <<metrics.max_discovery_envelope_ratio<<','<<metrics.discovery_envelope_exceedances<<','
                    <<metrics.analytic_pairs<<','<<metrics.analytic_queries<<','
                    <<metrics.analytic_refresh_queries<<','<<metrics.analytic_contacts<<','
                    <<metrics.duplicate_contacts<<','<<metrics.projection_face_tests<<','
                    <<metrics.candidate_refresh_passes<<','<<metrics.candidate_refresh_evaluations<<','
                    <<metrics.candidate_refresh_admitted<<','<<metrics.candidate_refresh_contacts<<','
                    <<metrics.peak_candidate_witnesses<<','<<metrics.candidate_pool_peak_bytes<<','
                    <<floor_intrusion<<','<<floor_intrusion_body<<','
                    <<metrics.position_anchor_updates<<','<<metrics.final_anchor_updates<<','
                    <<metrics.position_correction_count<<','<<metrics.max_position_correction_m<<','
                    <<metrics.max_position_surface_motion_m<<','<<metrics.max_position_rotation_rad<<','
                    <<metrics.max_position_linear_rate<<','<<metrics.max_position_angular_rate<<','
                    <<geometry_budget_ok<<','<<correction_caps_ok<<','<<metrics.contact_wake_events<<','
                    <<metrics.discarded_sleeping_contact_rows<<','<<metrics.staged_manifold_peak_bytes;
                for(const auto& field:coherence_counters)csv<<','<<(metrics.*(field.member));
                csv<<','<<metrics.warm_max_anchor_displacement_m<<','<<metrics.warm_normal_impulse_sum<<','
                    <<metrics.position_body_updates<<','<<metrics.position_island_scale_events<<','
                    <<metrics.min_position_island_scale<<','<<metrics.max_position_virtual_linear_rate<<','
                    <<metrics.max_position_virtual_angular_rate<<','<<metrics.max_position_virtual_surface_motion_m<<','
                    <<metrics.position_workspace_peak_bytes;
                historyCsvRow(csv,metrics);performanceCsvRow(csv,metrics);
                if(opt.research_contact_blocks) {
                    block_report::csv(csv,metrics.blocks);
                    block_report::add(performance_totals.blocks,metrics.blocks);
                }
                work.sample(csv,metrics);
                if(opt.research_load_horizon)csv<<','<<return_times.back();
                if(opt.research_linked_rubble)
                    for(const auto& c:block_report::linked)csv<<','<<(metrics.blocks.*(c.member));
                if(opt.research_collision_coverage) {
                    const auto& p=metrics.coverage;
                    for(const auto& c:block_report::coverage_totals) {
                        csv<<','<<(p.*(c.member));
                        performance_totals.coverage.*(c.member)+=p.*(c.member);
                    }
                    csv<<','<<p.first_substep<<','<<p.first_a<<','<<p.first_b<<','<<p.event_digest;
                }
                if(opt.research_floor_support)csv<<','<<metrics.floor_support_trials<<','<<metrics.floor_support_admissions
                    <<','<<metrics.floor_support_exits<<','<<metrics.floor_support_overflow;
                csv<<'\n';
                if((step+1)%60==0)std::cout<<"tick="<<(step+1)<<" sleeping="<<metrics.sleeping_bodies<<'/'<<opt.count
                    <<" physics_ms="<<metrics.tick_ms<<" contacts="<<metrics.contacts<<" penetration_m="<<metrics.max_penetration<<'\n'<<std::flush;
            } catch(const std::exception& e) { fault=e.what();break; }
        }
        csv.close();
        // Serialization above and these writes are observers outside World::step.
        // Save the sampled peak geometry once, before reset destroys that state.
        savePeakSnapshot(opt.output+"-peak-sat.json",peak_sat_snapshot,"independent_voxel_sat");
        savePeakSnapshot(opt.output+"-peak-floor.json",peak_floor_snapshot,"occupied_corner_floor_intrusion");
        bool reset_exact=false,replay_identical=false;
        int first_replay_mismatch=-1;
        std::size_t replay_compared_ticks=0;
        double reset_ms=0;
        try {
            const auto start=Clock::now();world.resetBaseline();
            reset_ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            reset_exact=world.stateHash()==initial_hash;
            replay_identical=reset_exact;
            for(std::size_t i=0;i<hashes.size()&&replay_identical;++i) {
                (void)world.step();
                ++replay_compared_ticks;
                if(world.stateHash()!=hashes[i]) { replay_identical=false;first_replay_mismatch=static_cast<int>(i+1); }
            }
        } catch(const std::exception& e) { replay_identical=false;if(fault.empty())fault=std::string("reset/replay: ")+e.what(); }
        const double maximum=times.empty()?0.0:*std::max_element(times.begin(),times.end());
        const bool accepted_fixture=opt.count>=200&&opt.frames>=360&&!opt.no_sleep;
        const bool complete=static_cast<int>(hashes.size())==opt.frames&&fault.empty();
        const bool replay_prefix_identical=replay_identical;
        replay_identical=replay_identical&&complete;
        const bool sleeping_pass=first_all_sleep_tick>0&&first_all_sleep_tick<=300&&sleeping_at_300==opt.count&&sleep_persisted;
        const bool timing_pass=!times.empty()&&maximum<4.5;
        const bool interaction_pass=max_dynamic_impulse_pairs>0;
        // The independent penetration acceptance limit remains25mm for both
        // explicit fixture geometries. Solver slop is a separate, smaller value.
        const bool penetration_pass=max_floor_penetration<=0.025&&max_penetration<=0.025&&max_voxel_overlap<=0.025;
        const bool containment_pass=infinite_floor||!escaped_pad;
        const bool pass=accepted_fixture&&complete&&sleeping_pass&&timing_pass&&finite_state&&!tunneled&&containment_pass
            &&interaction_pass&&penetration_pass&&reset_exact&&replay_identical&&architecture_pass&&position_caps_pass;
        std::ofstream json(opt.output+".json");json<<std::boolalpha<<std::setprecision(12);
        json<<"{\n  \"gate\": 1,\n  \"pass\": "<<pass<<",\n  \"fixture_eligible\": "<<accepted_fixture
            <<",\n  \"fixture\": \""<<opt.fixture<<"\",\n  \"fixture_revision\": "<<(infinite_floor?2:1)
            <<",\n  \"floor_geometry\": \""<<(infinite_floor?"explicit static infinite plane at y=0":"finite voxel pad x/z[-1.6,5.6], y[-0.6,0]")<<"\""
            <<",\n  \"legacy_pad_containment_required\": "<<!infinite_floor
            <<",\n  \"containment_pass\": "<<containment_pass
            <<",\n  \"complete\": "<<complete<<",\n  \"fault\": \""<<escaped(fault)<<"\",\n  \"cpu\": \""<<escaped(cpuName())
            <<"\",\n  \"compiler\": \""<<escaped(compilerName())<<"\",\n  \"threads\": "<<config.narrowphase_threads<<",\n  \"seed\": "<<opt.seed
            <<",\n  \"bodies\": "<<opt.count<<",\n  \"dynamic_voxels\": "<<voxel_count<<",\n  \"min_chunk_voxels\": "<<min_voxels
            <<",\n  \"max_chunk_voxels\": "<<max_voxels<<",\n  \"completed_ticks\": "<<hashes.size()
            <<",\n  \"fixed_dt_s\": "<<config.fixed_dt<<",\n  \"substeps\": "<<config.substeps
            <<",\n  \"velocity_iterations\": "<<config.velocity_iterations<<",\n  \"position_iterations\": "<<config.position_iterations
            <<",\n  \"penetration_slop_m\": "<<config.penetration_slop_m
            <<",\n  \"position_relaxation\": "<<config.position_relaxation
            <<",\n  \"position_correction_cap_m\": "<<config.max_position_correction_m
            <<",\n  \"position_surface_motion_cap_m\": "<<config.max_position_surface_motion_m
            <<",\n  \"contact_margin_voxels\": "<<config.contact_margin_voxels
            <<",\n  \"max_motion_voxels_per_substep\": "<<config.max_motion_voxels_per_substep
            <<",\n  \"friction\": "<<config.friction<<",\n  \"restitution\": "<<config.restitution
            <<",\n  \"sleep_enabled\": "<<config.sleep_enabled<<",\n  \"first_all_sleep_tick\": "<<first_all_sleep_tick
            <<",\n  \"sleeping_at_300\": "<<sleeping_at_300<<",\n  \"final_sleeping\": "<<last_sleeping
            <<",\n  \"sleep_persisted\": "<<(first_all_sleep_tick>0&&sleep_persisted)<<",\n  \"sleeping_pass\": "<<sleeping_pass
            <<",\n  \"all_state_finite\": "<<finite_state<<",\n  \"floor_tunneling_detected\": "<<tunneled
            <<",\n  \"floor_tunneling_definition\": \""<<(infinite_floor?"all occupied body corners below the plane; partial intrusion independently checked":"an occupied body corner below the finite slab bottom within its footprint")<<"\""
            <<",\n  \"escaped_pad_detected\": "<<(!infinite_floor&&escaped_pad)
            <<",\n  \"outside_legacy_pad_observed\": "<<escaped_pad
            <<",\n  \"max_floor_penetration_m\": "<<max_floor_penetration
            <<",\n  \"max_floor_penetration_tick\": "<<(max_floor_tick<0?"null":std::to_string(max_floor_tick))
            <<",\n  \"max_floor_penetration_body\": "<<(max_floor_body<0?"null":std::to_string(max_floor_body))
            <<",\n  \"max_contact_penetration_m\": "<<max_penetration
            <<",\n  \"max_independent_voxel_overlap_m\": "<<max_voxel_overlap<<",\n  \"independent_oracle_total_ms\": "<<total_oracle_ms
            <<",\n  \"max_independent_voxel_overlap_tick\": "<<(max_voxel_tick<0?"null":std::to_string(max_voxel_tick))
            <<",\n  \"max_independent_voxel_overlap_body_a\": "<<(max_voxel_body_a<0?"null":std::to_string(max_voxel_body_a))
            <<",\n  \"max_independent_voxel_overlap_body_b\": "<<(max_voxel_body_b<0?"null":std::to_string(max_voxel_body_b))
            <<",\n  \"penetration_pass\": "<<penetration_pass<<",\n  \"total_sdf_queries\": "<<total_sdf_queries
            <<",\n  \"total_analytic_pairs\": "<<total_analytic_pairs
            <<",\n  \"total_analytic_queries\": "<<total_analytic_queries
            <<",\n  \"total_analytic_refresh_queries\": "<<total_analytic_refresh_queries
            <<",\n  \"total_analytic_contacts\": "<<total_analytic_contacts
            <<",\n  \"total_duplicate_contacts\": "<<total_duplicate_contacts
            <<",\n  \"total_projection_face_tests\": "<<total_projection_face_tests
            <<",\n  \"total_candidate_refresh_passes\": "<<total_candidate_refresh_passes
            <<",\n  \"total_candidate_refresh_evaluations\": "<<total_candidate_refresh_evaluations
            <<",\n  \"total_candidate_refresh_admitted\": "<<total_candidate_refresh_admitted
            <<",\n  \"total_candidate_refresh_contacts\": "<<total_candidate_refresh_contacts
            <<",\n  \"max_candidate_refresh_passes\": "<<max_candidate_refresh_passes
            <<",\n  \"peak_candidate_witnesses\": "<<peak_candidate_witnesses
            <<",\n  \"candidate_pool_peak_bytes\": "<<candidate_pool_peak_bytes
            <<",\n  \"total_physics_ms\": "<<total_tick_ms
            <<",\n  \"total_narrowphase_ms\": "<<total_narrowphase_ms
            <<",\n  \"narrowphase_percent\": "<<(total_tick_ms>0?100*total_narrowphase_ms/total_tick_ms:0)
            <<",\n  \"architecture_pass\": "<<architecture_pass
            <<",\n  \"geometry_pass_contract\": \"one discovery per substep; zero geometry/candidate refresh inside position or final loops\""
            <<",\n  \"wake_contract\": \"broadphase components select queries; retained constraints select wake closure; no sleeping dynamic solver endpoint\""
            <<",\n  \"total_contact_wake_events\": "<<total_contact_wake_events
            <<",\n  \"total_discarded_sleeping_contact_rows\": "<<total_discarded_sleeping_rows
            <<",\n  \"peak_staged_manifold_bytes\": "<<peak_staged_manifold_bytes
            <<",\n  \"engine_memory_scope\": \"persistent engine allocations plus named peak staged-manifold, position-workspace and manifold-history capacities, already included in step memory_bytes; process RSS also includes other temporaries and allocator overhead\""
            <<",\n  \"position_correction_caps_pass\": "<<position_caps_pass
            <<",\n  \"position_correction_model\": \"frozen-Jacobian virtual Gauss-Seidel; common constraint-island scale; one applied transform per body per sweep; approximate linearized solve, not an exact LCP\""
            <<",\n  \"actual_position_path_contract\": \"sum of actual body-transform increment lengths over the fixed tick divided by fixed_dt; retained for sleep eligibility\""
            <<",\n  \"virtual_position_path_contract\": \"sum of temporary per-row displacement increment lengths over the fixed tick divided by fixed_dt; diagnostic only\""
            <<",\n  \"total_position_anchor_updates\": "<<total_position_anchor_updates
            <<",\n  \"total_final_anchor_updates\": "<<total_final_anchor_updates
            <<",\n  \"total_position_corrections\": "<<total_position_corrections
            <<",\n  \"total_position_body_updates\": "<<total_position_body_updates
            <<",\n  \"total_position_island_scale_events\": "<<total_position_island_scale_events
            <<",\n  \"min_position_island_scale\": "<<min_position_island_scale
            <<",\n  \"max_position_correction_m\": "<<max_position_correction
            <<",\n  \"max_position_surface_motion_m\": "<<max_position_surface_motion
            <<",\n  \"max_position_rotation_rad\": "<<max_position_rotation
            <<",\n  \"max_position_linear_rate_m_s\": "<<max_position_linear_rate
            <<",\n  \"max_position_angular_rate_rad_s\": "<<max_position_angular_rate
            <<",\n  \"max_position_virtual_linear_rate_m_s\": "<<max_position_virtual_linear_rate
            <<",\n  \"max_position_virtual_angular_rate_rad_s\": "<<max_position_virtual_angular_rate
            <<",\n  \"max_position_virtual_surface_motion_m\": "<<max_position_virtual_surface_motion
            <<",\n  \"peak_position_workspace_bytes\": "<<peak_position_workspace_bytes
            <<",\n  \"total_omitted_normal_groups\": "<<total_omitted_normal_groups
            <<",\n  \"total_rejected_speculative_normals\": "<<total_rejected_speculative_normals
            <<",\n  \"max_geometry_refreshes_per_tick\": "<<max_geometry_refreshes
            <<",\n  \"total_contact_rows_generated\": "<<total_contact_rows
            <<",\n  \"total_position_sdf_queries\": "<<total_position_sdf_queries
            <<",\n  \"total_projection_probes\": "<<total_projection_probes
            <<",\n  \"total_projection_failures\": "<<total_projection_failures
            <<",\n  \"total_optimized_patches\": "<<total_optimized_patches
            <<",\n  \"total_patch_search_limit_hits\": "<<total_patch_search_limit_hits
            <<",\n  \"total_boundary_normal_queries\": "<<total_boundary_normal_queries
            <<",\n  \"contact_distance_contract\": \"explicit infinite static plane or certified finite static top; otherwise source-compatible certified SDF exit, with bounded compatible raw-field-gradient first-exit recovery; exterior field linearization\""
            <<",\n  \"contact_residual_scope\": \"stored discovery anchors and frozen normals updated algebraically; independent SAT/floor observer measures geometry\""
            <<",\n  \"counter_scope\": \"completed ticks only; fault describes any aborted tick\""
            <<",\n  \"projection_face_test_scope\": \"cached certificate candidates visited, including radius/depth rejections; not comparable to pre-cache dense tile count\""
            <<",\n  \"projection_cache_setup\": {\"build_ms\": "<<cache_setup.build_ms
            <<", \"owned_capacity_bytes\": "<<cache_setup.owned_capacity_bytes
            <<", \"boundary_tiles\": "<<cache_setup.boundary_tiles
            <<", \"unavailable_sign_tiles\": "<<cache_setup.unavailable_sign_tiles
            <<", \"considered_tiles\": "<<cache_setup.considered_tiles
            <<", \"field_node_reads\": "<<cache_setup.field_node_reads
            <<", \"scalar_queries\": "<<cache_setup.scalar_queries<<'}'
            <<",\n  \"total_final_sdf_queries\": "<<total_final_sdf_queries
            <<",\n  \"total_final_retained_contacts\": "<<total_final_retained_contacts
            <<",\n  \"total_discovery_envelope_exceedances\": "<<total_envelope_exceedances
            <<",\n  \"max_actual_motion_ratio\": "<<max_actual_motion_ratio
            <<",\n  \"max_discovery_envelope_ratio\": "<<max_discovery_envelope_ratio
            <<",\n  \"max_dynamic_contact_pairs\": "<<max_dynamic_pairs<<",\n  \"peak_contacts\": "<<peak_contacts
            <<",\n  \"max_dynamic_impulse_pairs\": "<<max_dynamic_impulse_pairs
            <<",\n  \"peak_raw_contacts\": "<<peak_raw<<",\n  \"peak_engine_memory_bytes\": "<<peak_memory
            <<",\n  \"peak_process_rss_bytes\": "<<peakRssBytes()
            <<",\n  \"final_max_linear_m_s\": "<<last_linear<<",\n  \"final_max_angular_rad_s\": "<<last_angular
            <<",\n  \"timing_statistic_contract\": \"median averages central samples; p50/p95/p99 use nearest-rank\""
            <<",\n  \"physics_ms\": {\"median\": "<<median(times)<<", \"p50\": "<<percentile(times,.5)<<", \"p95\": "<<percentile(times,.95)
            <<", \"p99\": "<<percentile(times,.99)<<", \"max\": "<<maximum<<"},\n  \"active_physics_ms\": {\"median\": "<<median(active_times)
            <<", \"p50\": "<<percentile(active_times,.5)
            <<", \"p95\": "<<percentile(active_times,.95)<<", \"p99\": "<<percentile(active_times,.99)
            <<", \"max\": "<<(active_times.empty()?0.0:*std::max_element(active_times.begin(),active_times.end()))
            <<"},\n  \"timing_pass\": "<<timing_pass<<",\n  \"setup_ms\": "<<setup_ms<<",\n  \"reset_ms\": "<<reset_ms
            <<",\n  \"reset_exact\": "<<reset_exact<<",\n  \"replay_bit_identical\": "<<replay_identical
            <<",\n  \"replay_prefix_identical\": "<<replay_prefix_identical<<",\n  \"replay_compared_ticks\": "<<replay_compared_ticks
            <<",\n  \"first_replay_mismatch_tick\": "<<first_replay_mismatch<<",\n  \"initial_state_hash\": \""<<initial_hash<<"\"";
        if(opt.research_contact_blocks)block_report::json(json,performance_totals.blocks);
        if(opt.research_linked_rubble)block_report::linkedJson(json,performance_totals.blocks);
        if(opt.research_collision_coverage)block_report::coverageJson(json,performance_totals.coverage);
        work.json(json);
        if(opt.research_floor_support)json<<",\n  \"research_floor_support\": true";
        if(!return_times.empty())json<<",\n  \"step_return_ms\": {\"median\": "<<median(return_times)
            <<", \"p95\": "<<percentile(return_times,.95)<<", \"p99\": "<<percentile(return_times,.99)
            <<", \"max\": "<<*std::max_element(return_times.begin(),return_times.end())
            <<", \"scope\": \"Wall time from caller through return, before state hash or observer. "
              "Additive diagnostic, does not replace the historical physics_ms field.\"}";
        if(opt.research_load_horizon)json<<",\n  \"research_load_horizon\": true";
        json<<",\n  \"performance_work\": ";performanceJson(json,performance_totals,total_narrowphase_ms);
        json<<",\n  \"manifold_persistence\": ";historyJson(json,history);
        json<<",\n  \"contact_coherence\": {\n    \"denominator\": \"all generated solver rows across all completed ticks/substeps, including new, cold, far-speculative and zero-impulse rows\""
            <<",\n    \"warm_hits\": "<<total_warm_hits<<",\n    \"solver_rows\": "<<total_contact_rows
            <<",\n    \"warm_hit_rate\": ";
        if(total_contact_rows)json<<double(total_warm_hits)/double(total_contact_rows);else json<<"null";
        for(const auto& field:coherence_counters)json<<",\n    \""<<field.name<<"\": "<<(coherence_totals.*(field.member));
        json<<",\n    \"warm_max_anchor_displacement_m\": "<<max_warm_anchor_displacement
            <<",\n    \"warm_normal_impulse_sum\": "<<total_warm_normal_impulse<<"\n  }\n}\n";
        std::cout<<(pass?"PASS":"FAIL")<<" Gate 1: completed="<<hashes.size()<<" all_sleep_tick="<<first_all_sleep_tick
            <<" p99_ms="<<percentile(times,.99)<<" max_ms="<<maximum<<" replay="<<replay_identical<<" fault="<<fault<<'\n';
        return pass?0:1;
    } catch(const std::exception& e) {
        std::cerr<<"BENCHMARK SETUP FAILURE: "<<e.what()<<'\n';return 2;
    }
}
