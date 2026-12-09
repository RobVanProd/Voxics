#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "cycle3-attempt1-overflow-world-hooks.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace voxics;
namespace {
constexpr const char* expected_fault="NARROWPHASE_CONTACT_FAILURE: pair=72,108 MANIFOLD_PENETRATING_BUCKET_OVERFLOW: required=9 capacity=8 deepest_features=0:9223372036854776776,1:474,3:9223372036854776778,4:9223372036854776172,5:9223372036854776784,8:9223372036854776534,9:9223372036854776782,12:1204,13:716";
struct Rng {std::uint32_t state;std::uint32_t next(){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
 double signedUnit(){return 2.0*double(next()&0xffffffU)/16777215.0-1.0;}};
BrickMap chunk(int i,Rng& rng){BrickMap m({5,5,5},.1);
 for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x){const int b=(x==0||x==4)+(y==0||y==4)+(z==0||z==4);
 if(!(b==3||(b==2&&((rng.next()+static_cast<unsigned>(i))%4==0))))m.setVoxel(x,y,z,1);}return m;}
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
std::vector<std::string> split(const std::string& s){std::stringstream f(s);std::vector<std::string> v;std::string x;while(std::getline(f,x,','))v.push_back(x);return v;}
struct Archived {std::uint64_t hash{};double sat{};};
std::vector<Archived> archive() {
 std::ifstream file("reports/cycle3-attempt1-gate1.csv");require(bool(file),"missing archived CSV");
 std::string line;std::getline(file,line);const auto header=split(line);std::size_t hi=0,si=0;
 for(std::size_t i=0;i<header.size();++i){if(header[i]=="state_hash")hi=i;if(header[i]=="oracle_max_overlap_m")si=i;}
 std::vector<Archived> result;while(std::getline(file,line)){auto v=split(line);result.push_back({std::stoull(v[hi]),std::stod(v[si])});}return result;
}
constexpr BodyId selected_ids[]={0,19,36,55,72,91,108,127,144};
void maps(const World& w) {
 std::ofstream out("reports/cycle3-attempt1-overflow-world-maps.json");out<<std::setprecision(17)<<'{';bool first=true;
 for(auto id:selected_ids){if(!first)out<<',';first=false;const auto& b=w.body(id);const auto dims=b.map.dimensions();
  out<<'"'<<id<<"\":{\"voxel_size\":"<<b.map.voxelSize()<<",\"dimensions\":["<<dims.x<<','<<dims.y<<','<<dims.z<<"],\"occupied_voxels\":[";
  bool fv=true;for(auto p:b.map.solidVoxels()){if(!fv)out<<',';fv=false;out<<'['<<p.x<<','<<p.y<<','<<p.z<<']';}out<<"]}";}
 out<<"}\n";
}
void state(std::ostream& out,const World& w,const char* phase) {
 out<<"{\"phase\":\""<<phase<<"\",\"completed_ticks\":"<<w.tick()<<",\"hash\":\""<<w.stateHash()<<"\",\"bodies\":[";
 bool first=true;for(auto id:selected_ids){if(!first)out<<',';first=false;overflow_world::body(out,w.body(id));}
 out<<"],\"relevant_links\":[";first=true;
 for(const auto& [a,b]:w.traceLinks())if(overflow_world::interesting(a)||overflow_world::interesting(b)){
  if(!first)out<<',';
  first=false;out<<'['<<a<<','<<b<<']';}out<<"]}";
}
struct Snapshot {unsigned tick;World world;};
void runSubsets(const std::vector<Snapshot>& snapshots) {
 overflow_world::enabled=false;overflow_trace::stream=nullptr;
 std::ofstream out("reports/cycle3-attempt1-overflow-world-clusters.json");out<<std::setprecision(17)<<"{\"diagnostic_only\":true,\"cases\":[";bool first_case=true;
 for(const auto& snapshot:snapshots)for(unsigned family=0;family<2;++family) {
  const BodyId lower=family?55:72,upper=family?91:108,support=family?19:36;
  const std::vector<std::vector<BodyId>> groups={{lower,upper},{support,lower,upper},{0,support,lower,upper}};
  for(const auto& ids:groups)for(bool warm:{true,false}) {
   World w=snapshot.world.traceSubset(ids,warm);
   const BodyId ia=static_cast<BodyId>(ids.size()-2),ib=static_cast<BodyId>(ids.size()-1);
   std::string label="from"+std::to_string(snapshot.tick)+"_";for(auto id:ids)label+=std::to_string(id)+"_";label+=warm?"warm":"cold";
   if(!first_case)out<<',';
   first_case=false;
   out<<"{\"label\":\""<<label<<"\",\"starting_tick\":"<<w.tick()<<",\"warm\":"<<(warm?"true":"false")<<",\"cache_entries\":"<<w.traceCacheSize()
      <<",\"initial_global_sat_m\":"<<validateDynamicOverlap(w).max_overlap<<",\"initial_pair_sat_m\":"<<overflow_world::sat(w.body(ia),w.body(ib))<<",\"inputs\":[";
   for(std::size_t i=0;i<ids.size();++i){if(i)out<<',';out<<"{\"original_id\":"<<ids[i]<<",\"body\":";overflow_world::body(out,w.body(static_cast<BodyId>(i)));out<<'}';}
   out<<"],\"steps\":[";bool first_step=true;double max_sat=0;std::string fault;
   for(unsigned tick=snapshot.tick+1;tick<=29;++tick) {
    StepMetrics metrics{};try{metrics=w.step();}catch(const std::exception& e){fault=e.what();}
    const double pair_sat=overflow_world::sat(w.body(ia),w.body(ib));max_sat=std::max(max_sat,pair_sat);
    std::string fresh_error;ContactManifold fresh;NarrowphaseStats stats{};
    const auto& a=w.body(ia);const auto& b=w.body(ib);
    try{fresh=collide({a.shape.get(),a.gridTransform(),a.is_static},{b.shape.get(),b.gridTransform(),b.is_static},.025,stats,.025);}
    catch(const std::exception& e){fresh_error=e.what();}
    double fresh_depth=0;for(unsigned i=0;i<fresh.count;++i)fresh_depth=std::max(fresh_depth,-fresh.contacts[i].separation);
    if(!first_step)out<<',';
    first_step=false;
    out<<"{\"attempted_tick\":"<<tick<<",\"completed\":"<<(fault.empty()?"true":"false")<<",\"fault\":";overflow_world::string(out,fault);
    out<<",\"pair_sat_m\":"<<pair_sat<<",\"global_sat_m\":"<<validateDynamicOverlap(w).max_overlap<<",\"fresh_fault\":";overflow_world::string(out,fresh_error);
    out<<",\"fresh_depth_m\":";if(fresh_error.empty())out<<fresh_depth;else out<<"null";
    out<<",\"fresh_count\":"<<unsigned(fresh.count)<<",\"retained_depth_m\":";if(fault.empty())out<<metrics.max_penetration;else out<<"null";
    out<<",\"actual_motion_voxels\":"<<metrics.max_actual_motion_ratio<<",\"envelope_excesses\":"<<metrics.discovery_envelope_exceedances<<'}';
    if(!fault.empty())break;
   }
   out<<"],\"max_pair_sat_m\":"<<max_sat<<'}';
   std::cout<<label<<" max_pair_sat="<<max_sat<<" fault="<<fault<<'\n';
  }
 }
 out<<"]}\n";
}
}
int main(){try{
 std::ofstream raw("reports/cycle3-attempt1-overflow-raw.jsonl");require(bool(raw),"raw output failed");overflow_trace::stream=&raw;
 overflow_world::out.open("reports/cycle3-attempt1-overflow-world.jsonl");require(bool(overflow_world::out),"world output failed");overflow_world::out<<std::setprecision(17);
 const auto archived=archive();require(archived.size()==28,"archived prefix length");
 WorldConfig cfg;cfg.friction=.7;cfg.restitution=0;World w(cfg);BrickMap floor({48,4,48},.15);
 for(int z=0;z<48;++z)for(int y=0;y<4;++y)for(int x=0;x<48;++x)floor.setVoxel(x,y,z,1);
 w.addBody(std::move(floor),{{-1.6,-.6,-1.6},{}},true);Rng rng{0x564f5849U};
 for(int i=0;i<216;++i){auto m=chunk(i,rng);int x=i%6,z=(i/6)%6,y=i/36;
  auto q=normalized(axisAngle({0,1,0},rng.signedUnit()*.24)*axisAngle({1,0,0},rng.signedUnit()*.12)*axisAngle({0,0,1},rng.signedUnit()*.12));
  Vec3 c{x*.70+.25,.80+y*.75,z*.70+.25};w.addBody(std::move(m),{c-rotate(q,{.25,.25,.25}),q});}
 require(validateDynamicOverlap(w).max_overlap==0,"fixture initially overlaps");w.captureBaseline();require(w.stateHash()==9926884330063492863ULL,"initial fixture hash mismatch");
 maps(w);std::vector<Snapshot> snapshots;unsigned verified=0;std::string fault;
 std::ofstream states("reports/cycle3-attempt1-overflow-world-states.json");states<<std::setprecision(17)<<"{\"states\":[";bool first_state=true;
 for(unsigned tick=1;tick<=29;++tick){
  try{w.step();}catch(const std::exception& e){fault=e.what();require(tick==29,"unexpected early fault");break;}
  require(tick<=28,"missing original exception");require(w.stateHash()==archived[tick-1].hash,"instrumentation changed state hash");
  require(validateDynamicOverlap(w).max_overlap==archived[tick-1].sat,"instrumentation changed independent SAT");++verified;
  if(tick>=26){snapshots.push_back({tick,w});if(!first_state)states<<',';first_state=false;state(states,w,"outer_tick_complete");}
 }
 require(verified==28,"incomplete archived prefix");require(fault==expected_fault,"original overflow changed");
 if(!first_state)states<<',';
 state(states,w,"aborted_partial_tick");states<<"]}\n";states.close();raw.close();overflow_world::out.close();
 std::ofstream verification("reports/cycle3-attempt1-overflow-world-verification.json");verification<<"{\"diagnostic_only\":true,\"hashes_matched\":28,\"sat_values_exact\":true,\"fault_exact\":true,\"fault\":";overflow_world::string(verification,fault);verification<<",\"full_replay_runs\":1}\n";
 std::cout<<"PASS unchanged Attempt 1 trace: 28/28 exact hashes/SAT, exact tick29 overflow.\n";
 runSubsets(snapshots);return 0;
}catch(const std::exception& e){std::cerr<<"TRACE FAILURE: "<<e.what()<<'\n';return 1;}}
