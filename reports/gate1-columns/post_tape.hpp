#pragma once
// Passive post-discovery tape: little-endian words; no clocks, object padding,
// addresses, memory capacities or worker-count-dependent scheduling metrics.
#include "row_tape.hpp"
#include <set>
#include <string>

namespace prp_post {
using namespace prp_tape;
using Words=std::vector<Word>;
struct Packet {
    Words x;
    void add(Word a) {x.push_back(a);}
    void add(double a) {x.push_back(bits(a));}
    void add(Vec3 v) {add(v.x);add(v.y);add(v.z);}
    template<std::size_t n> void add(const std::array<Word,n>& a) {x.insert(x.end(),a.begin(),a.end());}
    void save(std::ofstream& out)const {
        write(out,std::array<Word,1>{x.size()});write(out,x);
    }
};
enum Group:unsigned {endpoint,rows,cache,impulse,physical,path,groups};
struct Final {
    std::array<Packet,groups> p;
    void fill(const auto& bodies,const auto& constraints,const auto& solved,
              const auto& dynamic,const StepMetrics& m,const auto& travel,
              const auto& trans,const auto& rot,const auto& vt,const auto& vr,
              const auto& valid,const auto& actual,const auto& exceeded) {
        for(const auto& b:bodies) {
            auto& a=p[endpoint];
            a.add(encode(Transform{b.position,b.orientation}));a.add(prp_rows::velocities(b));
            a.add(Word(b.sleeping));a.add(b.sleep_timer);
            auto& g=p[path];
            const auto i=b.id;
            g.add(travel[i]);g.add(trans[i]);g.add(rot[i]);g.add(vt[i]);g.add(vr[i]);
            g.add(Word(valid[i]));g.add(actual[i]);g.add(Word(exceeded[i]));
        }
        for(const auto& r:constraints) {
            auto& a=p[rows];
            a.add(prp_rows::encodeKey(r.key));a.add(encode(r.contact));a.add(prp_rows::reaction(r));
            a.add(r.restitution_target);a.add(r.slop);a.add(r.margin);
            a.add(r.separation_offset);a.add(Word(r.matched));
        }
        for(const auto& [k,v]:solved) {
            auto& a=p[cache];
            a.add(prp_rows::encodeKey(k));a.add(v.normal);a.add(v.tangent);
            a.add(v.normal_impulse);a.add(v.local_a);a.add(v.local_b);
        }
        for(const auto& [a,b]:dynamic) {
            p[impulse].add(Word(a));p[impulse].add(Word(b));
        }
        auto& a=p[physical];
        a.add(prp_rows::metrics(m.blocks));
        a.add(Word(m.position_anchor_updates));a.add(Word(m.position_correction_count));
        a.add(Word(m.position_body_updates));a.add(Word(m.position_island_scale_events));
        a.add(m.min_position_island_scale);a.add(m.max_position_correction_m);
        a.add(m.max_position_virtual_surface_motion_m);a.add(m.max_position_surface_motion_m);
        a.add(m.max_position_rotation_rad);a.add(m.max_actual_motion_ratio);a.add(m.max_motion_ratio);
        a.add(Word(m.ccd_budget_failures));a.add(m.max_discovery_envelope_ratio);
        a.add(Word(m.discovery_envelope_exceedances));
    }
    void save(std::ofstream& out)const {for(const auto& a:p)a.save(out);}
    unsigned compare(const Final& other)const {
        unsigned changed=0;
        for(unsigned i=0;i<groups;++i)if(p[i].x!=other.p[i].x)changed|=1u<<i;
        return changed;
    }
};
struct Tape {
    std::ofstream out;
    Packet constants;
    explicit Tape(const char* prefix) {
        demand(prefix,"missing tape path");
        out.exceptions(std::ios::failbit|std::ios::badbit);
        out.open(std::string(prefix)+"/post.bin",std::ios::binary);
    }
    void start(Word tick,unsigned sub,const WorldConfig& c,double h,double half,
               const auto& bodies,const auto& radii,const auto& queried) {
        demand(c.research_contact_blocks && c.research_load_horizon && !c.research_floor_support
            && c.narrowphase_threads==1 && c.velocity_iterations==4 && c.position_iterations==2
            && c.substeps==4 && h==1./240. && c.friction==.7 && c.gravity==Vec3{0,-9.81,0}
            && c.penetration_slop_m==.0015 && c.max_position_correction_m==.005
            && c.max_position_surface_motion_m==.005 && c.max_motion_voxels_per_substep==2
            && c.position_relaxation==.25 && c.contact_margin_voxels==.05
            && bodies.size()==217,"unreviewed capture");
        Packet stable;stable.add(h);stable.add(half);
        for(const auto& b:bodies) {
            stable.add(Word(b.id));stable.add(Word(b.kind));stable.add(Word(b.is_static));
            stable.add(Word(b.map.revision()));stable.add(b.map.voxelSize());stable.add(radii[b.id]);
            stable.add(b.mass);stable.add(b.inv_mass);stable.add(b.local_com);
            stable.add(prp_rows::mat(b.inertia_local));stable.add(prp_rows::mat(b.inv_inertia_local));
        }
        if(constants.x.empty()) {stable.save(out);constants=std::move(stable);}
        else demand(constants.x==stable.x,"test requires fixed shapes");
        Packet call;call.add(tick);call.add(Word(sub));
        for(const auto& l:queried){call.add(Word(l.a));call.add(Word(l.b));}
        call.save(out);
    }
    void record(const auto&... args) {
        Final state;state.fill(args...);state.save(out);
    }
};
} // namespace prp_post
