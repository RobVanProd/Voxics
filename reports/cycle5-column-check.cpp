#include "../apps/gate1_block_report.hpp"
// Cycle 5 qualification observer. This file never supplies collision response.
// Fixture is the unchanged regular six-cube Cycle 4 dynamic reproduction.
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

using namespace voxics;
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
constexpr unsigned required_ticks=360;
constexpr unsigned required_bodies=6;
constexpr double sat_limit=.015, floor_limit=.025, warm_limit=.90;
constexpr unsigned sleep_before_tick=150; // Strictly less than 2.5 seconds.

void require(bool value,const char* message) {
    if(!value)throw std::runtime_error(message);
}
void quoted(std::ostream& out,const std::string& value) {
    out<<'"';
    for(char c:value) {
        if(c=='"'||c=='\\')out<<'\\'<<c;
        else if(c=='\n')out<<"\\n";
        else if(c=='\r')out<<"\\r";
        else if(c=='\t')out<<"\\t";
        else out<<c;
    }
    out<<'"';
}
const char* boolean(bool value) {return value?"true":"false";}

void configContract(const WorldConfig& c) {
    require(c.fixed_dt==1./60.&&c.substeps==4&&c.velocity_iterations==4&&c.position_iterations==2,
            "frozen tick/substep/iteration settings changed");
    require(c.gravity.x==0&&c.gravity.y==-9.81&&c.gravity.z==0&&c.friction==.7&&c.restitution==0,
            "frozen gravity/material settings changed");
    require(c.sleep_enabled&&c.sleep_linear_speed==.05&&c.sleep_angular_speed==.05&&c.sleep_quiet_time==.4,
            "frozen sleep settings changed");
    require(c.penetration_slop_m==.0015&&c.position_relaxation==.25
            &&c.max_position_correction_m==.005&&c.max_position_surface_motion_m==.005
            &&c.contact_margin_voxels==.05&&c.max_motion_voxels_per_substep==2,
            "frozen correction/margin/motion settings changed");
}
void architecture(const StepMetrics& m,const WorldConfig& c) {
    require(m.geometry_refreshes==c.substeps,"not exactly one discovery per substep");
    require(m.position_sdf_queries==0&&m.final_sdf_queries==0&&m.analytic_refresh_queries==0,
            "forbidden position/final geometry query");
    require(m.candidate_refresh_passes==0&&m.candidate_refresh_evaluations==0
            &&m.candidate_refresh_admitted==0&&m.candidate_refresh_contacts==0
            &&m.peak_candidate_witnesses==0&&m.candidate_pool_peak_bytes==0,
            "forbidden candidate-pool/refresh work");
    require(m.ccd_budget_failures==0,"motion-budget failure");
    require(m.invalid_gradients==0&&m.saturated_queries==0&&m.outside_band_queries==0
            &&m.projection_failures==0&&m.omitted_normal_groups==0,
            "invalid geometry diagnostic");
    require(std::isfinite(m.max_position_correction_m)&&m.max_position_correction_m<=c.max_position_correction_m+1e-12
            &&std::isfinite(m.max_position_surface_motion_m)
            &&m.max_position_surface_motion_m<=c.max_position_surface_motion_m+1e-12,
            "position correction exceeds frozen bounds");
    require(std::isfinite(m.max_position_virtual_surface_motion_m)&&m.max_position_virtual_surface_motion_m>=0
            &&m.max_position_virtual_surface_motion_m<=c.max_position_surface_motion_m+1e-12,
            "virtual position row exceeds frozen surface-motion bound");
    require(std::isfinite(m.min_position_island_scale)&&m.min_position_island_scale>0
            &&m.min_position_island_scale<=1,"invalid common position-island scale");
    require(std::isfinite(m.max_position_linear_rate)&&m.max_position_linear_rate>=0
            &&std::isfinite(m.max_position_angular_rate)&&m.max_position_angular_rate>=0
            &&std::isfinite(m.max_position_virtual_linear_rate)&&m.max_position_virtual_linear_rate>=0
            &&std::isfinite(m.max_position_virtual_angular_rate)&&m.max_position_virtual_angular_rate>=0,
            "nonfinite or negative actual/virtual position path rate");
    require(m.position_body_updates<=std::uint64_t(required_bodies)*c.substeps*c.position_iterations,
            "more than one applied body transform per position sweep");
    require(m.position_workspace_peak_bytes<=m.memory_bytes,"position workspace exceeds reported engine memory");
    require(historyValid(m),"invalid manifold-persistence quality/workspace metrics");
    require(m.warm_hits<=m.total_contact_rows,"warm-hit numerator exceeds actual solver rows");
    require(m.warm_exact_hits+m.warm_geometric_hits==m.warm_hits,
            "warm-hit classifications do not sum to hits");
    const auto cold=m.warm_cold_no_pair+m.warm_cold_revision+m.warm_cold_separated
        +m.warm_cold_kind+m.warm_cold_normal+m.warm_cold_anchor+m.warm_cold_conflict;
    require(cold+m.warm_hits==m.total_contact_rows,"warm hits plus cold classifications do not cover all rows");
    require(m.warm_dynamic_hits<=m.dynamic_contact_rows&&m.dynamic_contact_rows<=m.total_contact_rows
            &&m.warm_optimized_hits<=m.optimized_contact_rows&&m.optimized_contact_rows<=m.total_contact_rows
            &&m.warm_positive_impulse_hits<=m.warm_hits,"warm subset accounting is inconsistent");
    require(std::isfinite(m.warm_max_anchor_displacement_m)&&m.warm_max_anchor_displacement_m>=0
            &&std::isfinite(m.warm_normal_impulse_sum)&&m.warm_normal_impulse_sum>=0,
            "invalid warm correspondence geometry or impulse accounting");
    require(std::isfinite(m.tick_ms)&&m.tick_ms>=0&&std::isfinite(m.narrowphase_ms)
            &&std::isfinite(m.solver_ms)&&std::isfinite(m.max_penetration),"nonfinite step metrics");
}
struct Geometry {
    double floor{};
    BodyId floor_body=std::numeric_limits<BodyId>::max();
    unsigned quiet{},sleeping{};
};
Geometry observeBodies(const World& w,std::ofstream& out,unsigned tick) {
    Geometry result;
    for(const auto& b:w.bodies())if(!b.is_static) {
        require(finite(b.position)&&finite(b.orientation)&&finite(b.linear_velocity)&&finite(b.angular_velocity)
                &&finite(b.inertia_local)&&finite(b.inv_inertia_local)&&std::isfinite(b.mass)
                &&std::isfinite(b.inv_mass)&&std::isfinite(b.sleep_timer),"nonfinite body state");
        double low=std::numeric_limits<double>::infinity();
        const double h=b.map.voxelSize();const auto t=b.gridTransform();
        // Occupied geometry only. No SDF, contact cache or shape bounds.
        for(const auto p:b.map.solidVoxels())for(unsigned k=0;k<8;++k) {
            const Vec3 corner=t.apply({(p.x+(k&1U))*h,(p.y+((k>>1)&1U))*h,(p.z+((k>>2)&1U))*h});
            require(finite(corner),"nonfinite independent occupied corner");
            low=std::min(low,corner.y);
        }
        if(-low>result.floor){result.floor=-low;result.floor_body=b.id;}
        result.quiet+=length(b.linear_velocity)<w.config().sleep_linear_speed
                   &&length(b.angular_velocity)<w.config().sleep_angular_speed;
        result.sleeping+=b.sleeping;
        if(b.sleeping)require(lengthSquared(b.linear_velocity)==0&&lengthSquared(b.angular_velocity)==0,
                              "sleeping body retains velocity");
        out<<tick<<','<<b.id<<','<<b.position.x<<','<<b.position.y<<','<<b.position.z<<','
           <<b.orientation.w<<','<<b.orientation.x<<','<<b.orientation.y<<','<<b.orientation.z<<','
           <<b.linear_velocity.x<<','<<b.linear_velocity.y<<','<<b.linear_velocity.z<<','
           <<b.angular_velocity.x<<','<<b.angular_velocity.y<<','<<b.angular_velocity.z<<','
           <<b.mass<<','<<low<<','<<b.sleeping<<','<<b.sleep_timer<<'\n';
    }
    return result;
}
struct Row {
    unsigned tick{};
    StepMetrics m;
    VoxelOverlapStats sat;
    Geometry geometry;
    std::uint64_t hash{};
};
struct Warm {
    std::uint64_t hits{},rows{},ticks{};
    std::uint64_t exact{},geometric{},dynamic_hits{},dynamic_rows{},optimized_hits{},optimized_rows{},positive_hits{};
    std::uint64_t no_pair{},revision{},separated{},kind{},normal{},anchor{},conflict{};
    double max_anchor_displacement{},normal_impulse_sum{};
    void add(const Row& row){
        const auto& m=row.m;
        hits+=m.warm_hits;rows+=m.total_contact_rows;++ticks;
        exact+=m.warm_exact_hits;geometric+=m.warm_geometric_hits;
        dynamic_hits+=m.warm_dynamic_hits;dynamic_rows+=m.dynamic_contact_rows;
        optimized_hits+=m.warm_optimized_hits;optimized_rows+=m.optimized_contact_rows;
        positive_hits+=m.warm_positive_impulse_hits;
        no_pair+=m.warm_cold_no_pair;revision+=m.warm_cold_revision;separated+=m.warm_cold_separated;
        kind+=m.warm_cold_kind;normal+=m.warm_cold_normal;anchor+=m.warm_cold_anchor;conflict+=m.warm_cold_conflict;
        max_anchor_displacement=std::max(max_anchor_displacement,m.warm_max_anchor_displacement_m);
        normal_impulse_sum+=m.warm_normal_impulse_sum;
    }
};
struct PositionTelemetry {
    std::uint64_t row_corrections{},body_updates{},island_scale_events{},anchor_updates{},final_anchor_updates{};
    double min_island_scale=1,correction{},surface_motion{},rotation{},linear_rate{},angular_rate{};
    double virtual_surface_motion{},virtual_linear_rate{},virtual_angular_rate{};
    std::size_t workspace_bytes{};
    void add(const StepMetrics& m) {
        row_corrections+=m.position_correction_count;body_updates+=m.position_body_updates;
        island_scale_events+=m.position_island_scale_events;
        anchor_updates+=m.position_anchor_updates;final_anchor_updates+=m.final_anchor_updates;
        min_island_scale=std::min(min_island_scale,m.min_position_island_scale);
        correction=std::max(correction,m.max_position_correction_m);
        surface_motion=std::max(surface_motion,m.max_position_surface_motion_m);
        rotation=std::max(rotation,m.max_position_rotation_rad);
        linear_rate=std::max(linear_rate,m.max_position_linear_rate);
        angular_rate=std::max(angular_rate,m.max_position_angular_rate);
        virtual_surface_motion=std::max(virtual_surface_motion,m.max_position_virtual_surface_motion_m);
        virtual_linear_rate=std::max(virtual_linear_rate,m.max_position_virtual_linear_rate);
        virtual_angular_rate=std::max(virtual_angular_rate,m.max_position_virtual_angular_rate);
        workspace_bytes=std::max(workspace_bytes,m.position_workspace_peak_bytes);
    }
};
void positionJson(std::ostream& out,const PositionTelemetry& p) {
    out<<"{\"model\":\"frozen-Jacobian virtual Gauss-Seidel; common constraint-island scale; one applied transform per body per sweep; approximate linearized solve, not an exact LCP\""
       <<",\"counter_scope\":\"completed forward-run ticks only; replay excluded\""
       <<",\"actual_path_contract\":\"sum of actual body-transform increment lengths over the fixed tick divided by fixed_dt; retained for sleep eligibility\""
       <<",\"virtual_path_contract\":\"sum of temporary per-row displacement increment lengths over the fixed tick divided by fixed_dt; diagnostic only\""
       <<",\"position_correction_count\":"<<p.row_corrections<<",\"position_body_updates\":"<<p.body_updates
       <<",\"position_island_scale_events\":"<<p.island_scale_events<<",\"min_position_island_scale\":"<<p.min_island_scale
       <<",\"position_anchor_updates\":"<<p.anchor_updates<<",\"final_anchor_updates\":"<<p.final_anchor_updates
       <<",\"max_position_correction_m\":"<<p.correction<<",\"max_position_surface_motion_m\":"<<p.surface_motion
       <<",\"max_position_rotation_rad\":"<<p.rotation<<",\"max_position_linear_rate_m_s\":"<<p.linear_rate
       <<",\"max_position_angular_rate_rad_s\":"<<p.angular_rate
       <<",\"max_position_virtual_surface_motion_m\":"<<p.virtual_surface_motion
       <<",\"max_position_virtual_linear_rate_m_s\":"<<p.virtual_linear_rate
       <<",\"max_position_virtual_angular_rate_rad_s\":"<<p.virtual_angular_rate
       <<",\"position_workspace_peak_bytes\":"<<p.workspace_bytes
       <<",\"workspace_included_in_engine_memory\":true}";
}
void warmJson(std::ostream& out,const Warm& w) {
    out<<"{\"ticks\":"<<w.ticks<<",\"hits\":"<<w.hits<<",\"solver_rows\":"<<w.rows
       <<",\"misses\":"<<(w.rows-w.hits)<<",\"hit_rate\":";
    if(w.rows)out<<double(w.hits)/double(w.rows);else out<<"null";
    out<<",\"exact_hits\":"<<w.exact<<",\"geometric_hits\":"<<w.geometric
       <<",\"dynamic_hits\":"<<w.dynamic_hits<<",\"dynamic_rows\":"<<w.dynamic_rows
       <<",\"dynamic_hit_rate\":";
    if(w.dynamic_rows)out<<double(w.dynamic_hits)/double(w.dynamic_rows);else out<<"null";
    out<<",\"optimized_hits\":"<<w.optimized_hits<<",\"optimized_rows\":"<<w.optimized_rows
       <<",\"optimized_hit_rate\":";
    if(w.optimized_rows)out<<double(w.optimized_hits)/double(w.optimized_rows);else out<<"null";
    out<<",\"positive_impulse_hits\":"<<w.positive_hits
       <<",\"cold\":{\"no_pair\":"<<w.no_pair<<",\"revision\":"<<w.revision
       <<",\"separated\":"<<w.separated<<",\"kind\":"<<w.kind<<",\"normal\":"<<w.normal
       <<",\"anchor\":"<<w.anchor<<",\"conflict\":"<<w.conflict<<'}'
       <<",\"max_anchor_displacement_m\":"<<w.max_anchor_displacement
       <<",\"cached_normal_impulse_sum_kg_m_s\":"<<w.normal_impulse_sum;
    out<<'}';
}
double median(std::vector<double> v) {
    if(v.empty())return 0;
    std::sort(v.begin(),v.end());const auto n=v.size();
    return n%2?v[n/2]:(v[n/2-1]+v[n/2])*.5;
}
double percentile(std::vector<double> v,double p) {
    if(v.empty())return 0;
    std::sort(v.begin(),v.end());
    return v[static_cast<std::size_t>(std::ceil(p*v.size()))-1];
}
}

int main(int argc,char** argv) {
    block_report::Work work;
    if((argc==2 || (argc==3 && std::string(argv[2])=="--check-only"))
       && std::string(argv[1])=="--execution-policy") {
        std::cout<<(work.fixed?"fixed":"ordinary")<<'\n';
        return 0;
    }
    try {
        const bool coverage=argc==3 && std::string(argv[2])=="--research-collision-coverage";
        const bool linked=coverage || (argc==3 && std::string(argv[2])=="--research-linked-rubble");
        const bool horizon=linked || (argc==3 && std::string(argv[2])=="--research-load-horizon");
        const bool blocks=horizon || (argc==3 && std::string(argv[2])=="--research-contact-blocks");
        require(argc==2 || blocks,"usage: cycle5_column_check OUTPUT_PREFIX [--research-contact-blocks|--research-load-horizon|--research-linked-rubble|--research-collision-coverage]");
        const std::string prefix=argv[1];
        for(const char* suffix:{".json","-ticks.csv","-bodies.csv"})
            require(!std::filesystem::exists(prefix+suffix),"refusing to overwrite column evidence");
        std::ofstream ticks(prefix+"-ticks.csv"),body_log(prefix+"-bodies.csv");
        require(bool(ticks)&&bool(body_log),"could not open column evidence files");
        ticks<<std::setprecision(17);body_log<<std::setprecision(17);
        ticks<<"tick,time_s,state_hash,physics_ms,broadphase_ms,narrowphase_ms,solver_ms,contacts,total_contact_rows,warm_hits,cache_misses,sleeping,max_sat,sat_body_a,sat_body_b,floor_intrusion,floor_body,max_v,max_w,physical_quiet_bodies,contact_wake_events,max_anchor_depth,geometry_refreshes,position_sdf_queries,final_sdf_queries,analytic_refresh_queries,candidate_refresh_passes,candidate_refresh_evaluations,ccd_budget_failures,discovery_envelope_exceedances,max_position_correction_m,max_position_surface_motion_m,memory_bytes,warm_exact_hits,warm_geometric_hits,warm_dynamic_hits,warm_optimized_hits,warm_positive_impulse_hits,dynamic_contact_rows,optimized_contact_rows,warm_cold_no_pair,warm_cold_revision,warm_cold_separated,warm_cold_kind,warm_cold_normal,warm_cold_anchor,warm_cold_conflict,warm_max_anchor_displacement_m,warm_normal_impulse_sum,rejected_penetrating_normals,compatible_exit_recoveries,compatible_exit_failures,position_correction_count,position_body_updates,position_island_scale_events,min_position_island_scale,position_anchor_updates,final_anchor_updates,max_position_linear_rate,max_position_angular_rate,max_position_rotation_rad,max_position_virtual_linear_rate,max_position_virtual_angular_rate,max_position_virtual_surface_motion_m,position_workspace_peak_bytes";historyCsvHeader(ticks);work.header(ticks);ticks<<'\n';
        body_log<<"tick,id,x,y,z,qw,qx,qy,qz,vx,vy,vz,wx,wy,wz,mass,lowest_y,sleeping,sleep_timer\n";
        WorldConfig config;config.friction=.7;config.restitution=0;
        config.research_contact_blocks=blocks;config.research_load_horizon=horizon;
        config.research_linked_rubble=linked;config.research_collision_coverage=coverage;configContract(config);
        World world(config);world.addStaticPlane();
        for(unsigned level=0;level<required_bodies;++level) {
            BrickMap map({5,5,5},.1);
            for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x)map.setVoxel(x,y,z,1);
            world.addBody(std::move(map),{{0,.55+.75*level,0},{}});
        }
        require(world.bodies().size()==required_bodies+1,"fixture body count changed");
        require(validateDynamicOverlap(world).max_overlap==0,"column initially overlaps");
        world.captureBaseline();const auto initial_hash=world.stateHash();
        std::vector<Row> rows;rows.reserve(required_ticks);
        std::string fault,replay_fault;
        for(unsigned tick=1;tick<=required_ticks;++tick) {
            try {
                Row row;row.tick=tick;row.m=world.step();
                architecture(row.m,config);
                row.sat=validateDynamicOverlap(world);
                require(std::isfinite(row.sat.max_overlap),"nonfinite independent SAT");
                row.geometry=observeBodies(world,body_log,tick);
                require(row.geometry.sleeping==row.m.sleeping_bodies,"reported sleep count differs from bodies");
                row.hash=world.stateHash();rows.push_back(row);
                const auto& m=row.m;
                ticks<<tick<<','<<tick*config.fixed_dt<<','<<row.hash<<','<<m.tick_ms<<','<<m.broadphase_ms<<','
                     <<m.narrowphase_ms<<','<<m.solver_ms<<','<<m.contacts<<','<<m.total_contact_rows<<','
                     <<m.warm_hits<<','<<(m.total_contact_rows-m.warm_hits)<<','<<m.sleeping_bodies<<','
                     <<row.sat.max_overlap<<','<<row.sat.max_overlap_body_a<<','<<row.sat.max_overlap_body_b<<','
                     <<row.geometry.floor<<','<<row.geometry.floor_body<<','<<m.max_linear_speed<<','
                     <<m.max_angular_speed<<','<<row.geometry.quiet<<','<<m.contact_wake_events<<','
                     <<m.max_penetration<<','<<m.geometry_refreshes<<','<<m.position_sdf_queries<<','
                     <<m.final_sdf_queries<<','<<m.analytic_refresh_queries<<','<<m.candidate_refresh_passes<<','
                     <<m.candidate_refresh_evaluations<<','<<m.ccd_budget_failures<<','
                     <<m.discovery_envelope_exceedances<<','<<m.max_position_correction_m<<','
                     <<m.max_position_surface_motion_m<<','<<m.memory_bytes<<','
                     <<m.warm_exact_hits<<','<<m.warm_geometric_hits<<','<<m.warm_dynamic_hits<<','
                     <<m.warm_optimized_hits<<','<<m.warm_positive_impulse_hits<<','
                     <<m.dynamic_contact_rows<<','<<m.optimized_contact_rows<<','
                     <<m.warm_cold_no_pair<<','<<m.warm_cold_revision<<','<<m.warm_cold_separated<<','
                     <<m.warm_cold_kind<<','<<m.warm_cold_normal<<','<<m.warm_cold_anchor<<','
                     <<m.warm_cold_conflict<<','<<m.warm_max_anchor_displacement_m<<','
                     <<m.warm_normal_impulse_sum<<','<<m.rejected_penetrating_normals<<','
                     <<m.compatible_exit_recoveries<<','<<m.compatible_exit_failures<<','
                     <<m.position_correction_count<<','<<m.position_body_updates<<','<<m.position_island_scale_events<<','
                     <<m.min_position_island_scale<<','<<m.position_anchor_updates<<','<<m.final_anchor_updates<<','
                     <<m.max_position_linear_rate<<','<<m.max_position_angular_rate<<','<<m.max_position_rotation_rad<<','
                     <<m.max_position_virtual_linear_rate<<','<<m.max_position_virtual_angular_rate<<','
                     <<m.max_position_virtual_surface_motion_m<<','<<m.position_workspace_peak_bytes;
                historyCsvRow(ticks,m);work.sample(ticks,m);ticks<<'\n';
                if(tick%60==0)std::cout<<"column tick="<<tick<<" sleep="<<m.sleeping_bodies
                    <<" sat_m="<<row.sat.max_overlap<<" floor_m="<<row.geometry.floor
                    <<" warm="<<m.warm_hits<<'/'<<m.total_contact_rows<<std::endl;
            }catch(const std::exception& e){fault=e.what();break;}
        }
        bool reset_exact=false;unsigned replay_matches=0;
        try {
            world.resetBaseline();reset_exact=world.stateHash()==initial_hash;
            require(reset_exact,"column reset differs from initial canonical state");
            for(const auto& row:rows) {
                const auto m=world.step();architecture(m,config);
                require(world.stateHash()==row.hash,"column replay hash differs");
                ++replay_matches;
            }
        }catch(const std::exception& e){replay_fault=e.what();}

        Warm all,beginning,middle,last100,wake,first_quiet_window;
        PositionTelemetry position;HistoryTelemetry history;
        unsigned first_contact=0,first_quiet=0,first_all_sleep=0,last_not_all_sleep=0,sleep300=0,sleep360=0;
        unsigned sat_tick=0,floor_tick=0;double max_sat=0,max_floor=0,total_ms=0,narrow_ms=0,max_anchor=0;
        BodyId sat_a=0,sat_b=0,floor_body=0;
        std::uint64_t peak_contacts=0,envelope_excesses=0,rejected_penetrating=0,compatible_recoveries=0,compatible_failures=0;
        std::size_t memory=0;
        std::vector<double> times,active_times,awake_times;
        ContactBlockMetrics block_totals;
        CoverageMetrics coverage_totals;
        for(const auto& row:rows) {
            if(blocks)block_report::add(block_totals,row.m.blocks);
            if(coverage)for(const auto& c:block_report::coverage_totals)
                coverage_totals.*(c.member)+=row.m.coverage.*(c.member);
            position.add(row.m);history.add(row.m);
            all.add(row);if(row.tick<=60)beginning.add(row);
            if(row.tick>60&&row.tick<=120)middle.add(row);
            if(row.tick>260)last100.add(row);
            if(row.m.contact_wake_events)wake.add(row);
            if(!first_contact&&row.m.total_contact_rows)first_contact=row.tick;
            if(!first_quiet&&row.geometry.quiet==required_bodies)first_quiet=row.tick;
            if(first_quiet&&row.tick<first_quiet+30)first_quiet_window.add(row);
            if(!first_all_sleep&&row.geometry.sleeping==required_bodies)first_all_sleep=row.tick;
            if(row.geometry.sleeping!=required_bodies)last_not_all_sleep=row.tick;
            if(row.tick==300)sleep300=row.geometry.sleeping;
            if(row.tick==360)sleep360=row.geometry.sleeping;
            if(row.sat.max_overlap>max_sat){max_sat=row.sat.max_overlap;sat_tick=row.tick;sat_a=row.sat.max_overlap_body_a;sat_b=row.sat.max_overlap_body_b;}
            if(row.geometry.floor>max_floor){max_floor=row.geometry.floor;floor_tick=row.tick;floor_body=row.geometry.floor_body;}
            max_anchor=std::max(max_anchor,row.m.max_penetration);
            peak_contacts=std::max(peak_contacts,row.m.contacts);memory=std::max(memory,row.m.memory_bytes);
            envelope_excesses+=row.m.discovery_envelope_exceedances;
            rejected_penetrating+=row.m.rejected_penetrating_normals;
            compatible_recoveries+=row.m.compatible_exit_recoveries;
            compatible_failures+=row.m.compatible_exit_failures;
            total_ms+=row.m.tick_ms;narrow_ms+=row.m.narrowphase_ms;times.push_back(row.m.tick_ms);
            if(row.m.total_contact_rows)active_times.push_back(row.m.tick_ms);
            if(row.m.active_bodies||row.m.total_contact_rows)awake_times.push_back(row.m.tick_ms);
        }
        const unsigned persistent_sleep=rows.size()==required_ticks&&sleep360==required_bodies?last_not_all_sleep+1:0;
        const bool completed=rows.size()==required_ticks&&fault.empty();
        const bool replay=reset_exact&&replay_matches==required_ticks&&replay_fault.empty();
        const bool sat_pass=completed&&max_sat<sat_limit;
        const bool floor_pass=completed&&max_floor<floor_limit;
        const bool sleep_pass=completed&&persistent_sleep>0&&persistent_sleep<sleep_before_tick;
        const bool warm_pass=completed&&all.rows>0&&double(all.hits)/double(all.rows)>warm_limit;
        const bool pass=completed&&replay&&sat_pass&&floor_pass&&sleep_pass&&warm_pass;
        std::ofstream summary(prefix+".json");require(bool(summary),"could not open summary");
        summary<<std::setprecision(17)<<"{\n  \"fixture\":\"cycle5-regular-column-v1\",\n"
               <<"  \"fixture_origin\":\"unchanged regular scene from cycle4-final-convergence-observer.cpp\",\n"
               <<"  \"qualification_scope\":\"six-cube prerequisite only; not the 216-body Gate 1 acceptance\",\n"
               <<"  \"completed_ticks\":"<<rows.size()<<",\n  \"requested_ticks\":360,\n  \"fault\":";
        quoted(summary,fault);
        if(blocks)block_report::json(summary,block_totals);
        if(linked)block_report::linkedJson(summary,block_totals);
        if(coverage)block_report::coverageJson(summary,coverage_totals);
        work.json(summary);
        if(horizon)summary<<",\n  \"research_load_horizon\": true";
        summary<<",\n  \"architecture_checks_pass\":"<<boolean(completed)
            <<",\n  \"limits\":{\"max_sat_m_strict\":0.015,\"max_floor_m_strict\":0.025,\"persistent_sleep_before_tick\":150,\"warm_all_rows_rate_strict\":0.9},\n"
            <<"  \"max_sat_m\":"<<max_sat<<",\n  \"max_sat_tick\":"<<sat_tick<<",\n  \"max_sat_pair\":["<<sat_a<<','<<sat_b<<"],\n"
            <<"  \"max_floor_intrusion_m\":"<<max_floor<<",\n  \"max_floor_tick\":"<<floor_tick<<",\n  \"max_floor_body\":"<<floor_body<<",\n"
            <<"  \"max_anchor_residual_m\":"<<max_anchor<<",\n  \"sleeping_at_5s\":"<<sleep300<<",\n  \"sleeping_at_6s\":"<<sleep360<<",\n"
            <<"  \"first_all_sleep_tick\":"<<first_all_sleep<<",\n  \"first_persistent_all_sleep_tick\":"<<persistent_sleep<<",\n"
            <<"  \"first_persistent_all_sleep_seconds\":";
        if(persistent_sleep)summary<<persistent_sleep*config.fixed_dt;else summary<<"null";
        summary<<",\n  \"first_all_physically_quiet_tick\":"<<first_quiet<<",\n  \"first_solver_contact_tick\":"<<first_contact<<",\n"
            <<"  \"warm_start\":{\n    \"denominator\":\"all generated solver rows across all 360 ticks and all four substeps; asleep zero-row ticks add neither hits nor rows\",\n"
            <<"    \"all\":";warmJson(summary,all);
        summary<<",\n    \"first60_ticks\":";warmJson(summary,beginning);
        summary<<",\n    \"ticks61_to120\":";warmJson(summary,middle);
        summary<<",\n    \"last100_ticks\":";warmJson(summary,last100);
        summary<<",\n    \"ticks_with_contact_wake\":";warmJson(summary,wake);
        summary<<",\n    \"first_physical_quiet_30tick_window\":";warmJson(summary,first_quiet_window);
        summary<<",\n    \"dynamic_optimized_nonzero_impulse_breakdown\":{\"supported\":true,\"source\":\"actual solver-row correspondence telemetry; each window reports numerator and denominator\"},\n"
            <<"    \"impulse_sum_contract\":\"sum of copied scalar normal impulses over accepted rows/substeps, in kg m/s; not a net whole-column impulse or force\"\n  },\n"
            <<"  \"normal_admission\":{\"rejected_penetrating_normals\":"<<rejected_penetrating
            <<",\"compatible_exit_recoveries\":"<<compatible_recoveries<<",\"compatible_exit_failures\":"<<compatible_failures<<"},\n"
            <<"  \"position_correction\":";
        positionJson(summary,position);
        summary<<",\n  \"manifold_persistence\":";historyJson(summary,history);
        summary<<",\n"
            <<"  \"physics_ms\":{\"ticks\":"<<times.size()<<",\"median\":"<<median(times)<<",\"p99\":"<<percentile(times,.99)<<",\"max\":"<<(times.empty()?0:*std::max_element(times.begin(),times.end()))<<"},\n"
            <<"  \"contact_active_physics_ms\":{\"ticks\":"<<active_times.size()<<",\"median\":"<<median(active_times)<<",\"p99\":"<<percentile(active_times,.99)<<",\"max\":"<<(active_times.empty()?0:*std::max_element(active_times.begin(),active_times.end()))<<"},\n"
            <<"  \"active_physics_ms\":{\"ticks\":"<<awake_times.size()<<",\"median\":"<<median(awake_times)<<",\"p99\":"<<percentile(awake_times,.99)<<",\"max\":"<<(awake_times.empty()?0:*std::max_element(awake_times.begin(),awake_times.end()))<<"},\n"
            <<"  \"active_timing_contract\":\"contact-active: at least one solver row in tick; active: at least one final awake body or solver row, also including free flight\",\n"
            <<"  \"timing_contract\":\"World::step only; independent SAT/floor/CSV/hash observations and replay excluded; median averages central samples, P99 nearest-rank\",\n"
            <<"  \"narrowphase_fraction\":"<<(total_ms?narrow_ms/total_ms:0)<<",\n  \"peak_contacts\":"<<peak_contacts
            <<",\n  \"peak_engine_bytes\":"<<memory<<",\n  \"discovery_envelope_exceedances\":"<<envelope_excesses
            <<",\n  \"engine_memory_scope\":\"persistent engine allocations plus named peak staged-manifold, position-workspace and manifold-history capacities; workspace is already included, not added again by this observer\""
            <<",\n  \"initial_state_hash\":"<<initial_hash<<",\n  \"reset_exact\":"<<boolean(reset_exact)
            <<",\n  \"replay_hash_matches\":"<<replay_matches<<",\n  \"replay_fault\":";
        quoted(summary,replay_fault);
        summary<<",\n  \"checks\":{\"completed\":"<<boolean(completed)<<",\"sat\":"<<boolean(sat_pass)
            <<",\"floor\":"<<boolean(floor_pass)<<",\"persistent_sleep\":"<<boolean(sleep_pass)
            <<",\"warm_start_all_rows\":"<<boolean(warm_pass)<<",\"reset_replay\":"<<boolean(replay)
            <<"},\n  \"pass\":"<<boolean(pass)<<"\n}\n";
        std::cout<<std::setprecision(17)<<"column completed="<<rows.size()<<"/360 max_sat_m="<<max_sat
            <<" max_floor_m="<<max_floor<<" persistent_sleep_tick="<<persistent_sleep
            <<" warm_hits="<<all.hits<<" warm_rows="<<all.rows<<" warm_rate="<<(all.rows?double(all.hits)/all.rows:0)
            <<" physics_median_ms="<<median(times)<<" physics_p99_ms="<<percentile(times,.99)
            <<" replay="<<replay_matches<<"/360 pass="<<boolean(pass)<<" fault="<<fault<<'\n';
        return pass?0:1;
    }catch(const std::exception& e){std::cerr<<"COLUMN HARNESS ERROR: "<<e.what()<<'\n';return 2;}
}
