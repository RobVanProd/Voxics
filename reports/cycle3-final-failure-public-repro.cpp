#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "cycle3-final-failure-fixture.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace voxics;
namespace {
void require(bool v,const char* message){if(!v)throw std::runtime_error(message);}
void vec(std::ostream& o,Vec3 v){o<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}
void quoted(std::ostream& o,const std::string& s){o<<'"';for(char c:s){if(c=='"'||c=='\\')o<<'\\';o<<c;}o<<'"';}
double floorIntrusion(const World& w){
    double result=0;
    for(const auto& f:w.bodies())if(f.is_static)for(const auto& b:w.bodies())if(!b.is_static){
        const auto dims=f.map.dimensions();const double gh=f.map.voxelSize(),h=b.map.voxelSize();
        for(auto p:b.map.surfaceVoxels())for(int k=0;k<8;++k){
            const Vec3 local{(p.x+((k&1)?1:0))*h,(p.y+((k&2)?1:0))*h,(p.z+((k&4)?1:0))*h};
            const Vec3 q=f.gridTransform().inverse(b.gridTransform().apply(local));
            if(q.x>=0&&q.x<=dims.x*gh&&q.z>=0&&q.z<=dims.z*gh)result=std::max(result,dims.y*gh-q.y);
        }
    }
    return result;
}
double freshDepth(const World& w){
    double result=0;
    for(const auto& a:w.bodies())if(!a.is_static)for(const auto& b:w.bodies())if(!b.is_static&&a.id<b.id){
        NarrowphaseStats stats;auto m=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},.025,stats,.025);
        for(unsigned i=0;i<m.count;++i)result=std::max(result,-m.contacts[i].separation);
    }
    return result;
}
World makeWorld(){WorldConfig c;c.friction=.7;c.restitution=0;return World(c);}
using Factory=std::vector<BodyId>(*)(World&);
void cluster(std::ostream& o,const char* label,Factory factory,unsigned steps){
    World w=makeWorld();factory(w);w.captureBaseline();const auto initial=w.stateHash();
    o<<"{\"label\":\""<<label<<"\",\"public_cold\":true,\"initial_sat_m\":"<<validateDynamicOverlap(w).max_overlap<<",\"initial_floor_m\":"<<floorIntrusion(w)<<",\"steps\":[";
    std::vector<std::uint64_t> hashes;
    for(unsigned i=0;i<steps;++i){
        if(i)o<<',';
        StepMetrics m;std::string fault,fresh_fault;bool complete=true;
        try{m=w.step();}catch(const std::exception& e){fault=e.what();complete=false;}
        double fresh=0;try{fresh=freshDepth(w);}catch(const std::exception& e){fresh_fault=e.what();}
        const auto sat=validateDynamicOverlap(w);
        o<<"{\"step\":"<<i+1<<",\"completed\":"<<(complete?"true":"false")<<",\"fault\":";quoted(o,fault);
        o<<",\"sat_m\":"<<sat.max_overlap<<",\"sat_pair\":["<<sat.max_overlap_body_a<<','<<sat.max_overlap_body_b<<"],\"floor_m\":"<<floorIntrusion(w)<<",\"fresh_fault\":";quoted(o,fresh_fault);
        o<<",\"fresh_depth_m\":";if(fresh_fault.empty())o<<fresh;else o<<"null";
        o<<",\"pool_residual_m\":";if(complete)o<<m.max_penetration;else o<<"null";o<<'}';
        if(!complete)break;
        hashes.push_back(w.stateHash());
    }
    w.resetBaseline();require(w.stateHash()==initial,"cold cluster reset mismatch");
    for(auto hash:hashes){w.step();require(w.stateHash()==hash,"cold cluster replay mismatch");}
    o<<"],\"reset_exact\":true,\"replay_hashes\":"<<hashes.size()<<'}';
}
void staticPair(std::ostream& o){
    World w=makeWorld();final_failure_fixture::staticWorst131(w);
    const auto sat=validateDynamicOverlap(w);double fresh=0;std::string fault;
    try{fresh=freshDepth(w);}catch(const std::exception& e){fault=e.what();}
    o<<"{\"scope\":\"already_overlapping_frozen_pose_no_world_step\",\"sat_m\":"<<sat.max_overlap<<",\"fresh_fault\":";quoted(o,fault);
    o<<",\"fresh_depth_m\":";if(fault.empty())o<<fresh;else o<<"null";o<<'}';
}
void guard(std::ostream& o){
    World w=makeWorld();final_failure_fixture::freefall248(w);w.captureBaseline();const auto initial=w.stateHash();
    std::vector<std::uint64_t> hashes;std::string fault;std::uint64_t before=0;unsigned attempted=0;
    o<<"{\"scope\":\"single_body_continuation_from_verified_tick248\",\"completed\":[";
    for(unsigned i=1;i<=13;++i){
        before=w.stateHash();attempted=i;
        try{w.step();}catch(const std::exception& e){fault=e.what();break;}
        if(!hashes.empty())o<<',';
        hashes.push_back(w.stateHash());
        o<<"{\"equivalent_tick\":"<<248+i<<",\"linear\":";vec(o,w.body(0).linear_velocity);
        o<<",\"angular\":";vec(o,w.body(0).angular_velocity);o<<",\"position_com\":";vec(o,w.body(0).position);o<<'}';
    }
    require(hashes.size()==12&&attempted==13,"single-body continuation stopped at different tick");
    require(fault=="CCD_BUDGET_EXCEEDED: body 0 surface travel=2.003869 voxels/substep; limit=2.000000","single-body continuation fault changed");
    require(w.stateHash()==before,"cold guard changed whole-tick state");
    const auto& b=w.body(0);const auto bounds=b.shape->localBounds();const double radius=length(max(abs(bounds.min-b.local_com),abs(bounds.max-b.local_com)));
    const double dt=w.config().fixed_dt/w.config().substeps;
    o<<"],\"fault\":";quoted(o,fault);o<<",\"guard_equivalent_tick\":261,\"guard_state_unchanged\":true,\"guard_substep\":0,\"radius_m\":"<<radius<<",\"linear_speed_mps\":"<<length(b.linear_velocity)<<",\"angular_speed_radps\":"<<length(b.angular_velocity)<<",\"linear_ratio\":"<<length(b.linear_velocity)*dt/b.map.voxelSize()<<",\"angular_ratio\":"<<length(b.angular_velocity)*radius*dt/b.map.voxelSize()<<",\"gravity_ratio\":"<<length(w.config().gravity)*dt*dt/b.map.voxelSize();
    w.resetBaseline();require(w.stateHash()==initial,"single-body reset mismatch");for(auto hash:hashes){w.step();require(w.stateHash()==hash,"single-body replay mismatch");}
    std::string replay_fault;try{w.step();}catch(const std::exception& e){replay_fault=e.what();}require(replay_fault==fault,"single-body guard replay mismatch");
    o<<",\"replay_hashes\":"<<hashes.size()<<",\"guard_replay_exact\":true}";
}
}
int main(){try{
    std::ofstream o("reports/cycle3-final-failure-small-repros.json");o<<std::setprecision(17)<<"{\"physics\":\"9fd6f79\",\"full_world_restarted\":false,\"cold_cases\":[";
    cluster(o,"pair_from129",final_failure_fixture::pair129,2);o<<',';
    cluster(o,"column_from129",final_failure_fixture::column129,2);o<<',';
    cluster(o,"pair_from130",final_failure_fixture::pair130,1);o<<',';
    cluster(o,"column_from130",final_failure_fixture::column130,1);o<<"],\"static_pair131\":";staticPair(o);o<<",\"guard_continuation\":";guard(o);o<<"}\n";
    std::cout<<"PASS diagnostic cold cases, static131 query, and248-to261 single-body guard continuation; completed-state replays exact.\n";return 0;
}catch(const std::exception& e){std::cerr<<"SMALL REPRO ERROR: "<<e.what()<<'\n';return 1;}}
