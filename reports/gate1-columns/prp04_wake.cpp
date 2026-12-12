// Test-only continuation of the complete 216-piece benchmark. The unchanged
// prefix is checked against the real CLI by prp04_controls.py.
#define main gate1_benchmark_original_main
#include "gate1_bench.cpp"
#undef main
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
void guard(bool good,const char* message) {
    if(!good)throw std::runtime_error(message);
}
}

int main(int argc,char** argv) try {
    guard(argc==4,"usage: prp04_wake SEED BODY WORKERS");
    const auto seed=static_cast<std::uint32_t>(std::stoul(argv[1]));
    const BodyId target=std::stoul(argv[2]);
    WorldConfig cfg;
    cfg.friction=.7; cfg.restitution=0;
    cfg.substeps=4; cfg.narrowphase_threads=std::stoul(argv[3]);
    cfg.research_collision_coverage=cfg.research_linked_rubble=cfg.research_load_horizon=cfg.research_contact_blocks=true;
    World w(cfg);
    guard(w.fixedWorkEnabled(),"expected fixed policy");
    const auto floor_id=w.addStaticPlane();
    Rng rng{seed};
    for(int i=0;i<216;++i) {
        std::size_t count=0; BrickMap map=chunk(i,rng,count);
        const int x=i%6,z=(i/6)%6,y=i/36;
        const Quat q=normalized(axisAngle({0,1,0},rng.signedUnit()*0.24)*
                                axisAngle({1,0,0},rng.signedUnit()*0.12)*
                                axisAngle({0,0,1},rng.signedUnit()*0.12));
        const Vec3 center{x*0.70+0.25,0.80+y*0.75,z*0.70+0.25};
        const Transform pose{center-rotate(q,{0.25,0.25,0.25}),q};
        w.addBody(std::move(map),pose);
    }
    w.captureBaseline();
    std::vector<std::uint64_t> history;
    std::cout<<std::setprecision(17);
    for(int pass=0;pass<2;++pass) {
        if(pass)w.resetBaseline();
        unsigned index=0;
        auto record=[&](){
            const auto h=w.stateHash();
            if(!pass){history.push_back(h);std::cout<<h<<'\n';}
            else guard(index<history.size() && h==history[index],"wake reset mismatch");
            ++index;
        };
        record();
        Vec3 start;
        unsigned woke=0,rest=0;
        double dx=0.,sat=0.,anchor=0.,floor=0.,motion=0.;
        std::size_t links=0,contacts=0;
        constexpr unsigned stop=480;
        for(unsigned tick=1;tick<=stop;++tick) {
            if(tick==361) {
                for(const auto& b:w.bodies())guard(b.is_static || b.sleeping,"not asleep before perturbation");
                const auto& body=w.body(target);start=body.position;
                // A real COM impulse. No pose changes or direct sleep flags.
                const Vec3 dv{.2,0.,0.};
                w.applyImpulse(target,dv*body.mass,start);
                guard(!body.sleeping && body.sleep_timer==0. && norm(body.linear_velocity-dv)<1e-12,
                      "impulse did not wake or apply to target");
                for(const auto& b:w.bodies())if(!b.is_static && !b.sleeping){
                    ++woke;guard(b.sleep_timer==0.,"stale sleep timer");
                }
                guard(woke>1 && woke<216,"expected a local island wake");
                record();
            }
            const auto m=w.step();
            record();
            if(tick<=360)continue;
            guard(m.geometry_refreshes==4 && !m.position_sdf_queries && !m.final_sdf_queries &&
                  !m.candidate_refresh_passes && !m.analytic_refresh_queries && historyValid(m),"discovery budget");
            const double cap=cfg.max_position_surface_motion_m*(1.+64*std::numeric_limits<double>::epsilon());
            guard(m.max_position_surface_motion_m<=cap && m.max_position_virtual_surface_motion_m<=cap &&
                  m.max_position_correction_m<=cfg.max_position_correction_m*(1.+64*std::numeric_limits<double>::epsilon()) &&
                  m.min_position_island_scale>0. && m.min_position_island_scale<=1. &&
                  m.max_actual_motion_ratio<=1. && m.max_motion_ratio<=1.,"motion cap");
            if(m.sleeping_bodies==216){if(!rest)rest=tick;}else rest=0;
            dx=std::max(dx,norm(w.body(target).position-start));
            motion=std::max(motion,m.max_actual_motion_ratio);
            contacts+=m.dynamic_impulse_pairs;links+=m.blocks.linked_accepts;
            if(!pass){
                sat=std::max(sat,validateDynamicOverlap(w).max_overlap);
                anchor=std::max(anchor,m.max_penetration);
                for(const auto& b:w.bodies())if(!b.is_static) {
                    guard(finiteBody(b),"non-finite body");
                    floor=std::max(floor,observeGround(b,w.body(floor_id)).penetration);
                }
            }
        }
        guard(index==stop+2 && dx>0 && contacts>0,"missing response");
        if(!pass)std::cerr<<std::setprecision(17)<<woke<<' '<<dx<<' '<<rest<<' '<<contacts<<' '
            <<links<<' '<<sat<<' '<<anchor<<' '<<floor<<' '<<motion<<'\n';
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"FAIL "<<e.what()<<'\n';
    return 1;
}
