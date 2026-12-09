#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "cycle3-final-failure-hooks.hpp"
#include "cycle3-final-contact-hooks.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace voxics;
namespace {
constexpr const char* expected_fault="CCD_BUDGET_EXCEEDED: body 185 surface travel=2.003869 voxels/substep; limit=2.000000";
void require(bool value,const char* text){if(!value)throw std::runtime_error(text);}
struct Rng {std::uint32_t state;std::uint32_t next(){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
 double signedUnit(){return 2.0*double(next()&0xffffffU)/16777215.0-1.0;}};
BrickMap chunk(int i,Rng& rng){BrickMap m({5,5,5},.1);
 for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x){const int b=(x==0||x==4)+(y==0||y==4)+(z==0||z==4);
 if(!(b==3||(b==2&&((rng.next()+static_cast<unsigned>(i))%4==0))))m.setVoxel(x,y,z,1);}return m;}
std::vector<std::string> split(const std::string& s){std::stringstream f(s);std::vector<std::string> v;std::string x;while(std::getline(f,x,','))v.push_back(x);return v;}
struct Archived {std::uint64_t hash{};double sat{},lowest_y{};unsigned escaped{};};
std::vector<Archived> archive(){
 std::ifstream in("reports/cycle3-attempt3-gate1.csv");require(bool(in),"missing final CSV");std::string line;std::getline(in,line);
 const auto names=split(line);std::map<std::string,std::size_t> h;for(std::size_t i=0;i<names.size();++i)h[names[i]]=i;
 std::vector<Archived> result;while(std::getline(in,line)){auto v=split(line);result.push_back({std::stoull(v[h.at("state_hash")]),std::stod(v[h.at("oracle_max_overlap_m")]),std::stod(v[h.at("lowest_surface_y_m")]),static_cast<unsigned>(std::stoul(v[h.at("centers_outside_pad")]))});}return result;
}
struct GroundObservation {
 double lowest_world_y{std::numeric_limits<double>::infinity()},penetration{};
 bool below_floor_inside_footprint{},center_outside_pad{},any_corner_outside{},whole_bounds_outside{};
 Vec3 deepest_world{},deepest_local{};
};
GroundObservation observeGround(const Body& b,const Body& floor){
 // Original benchmark computation, extended only with witness/escape metadata.
 const Transform t=b.gridTransform();const double h=b.map.voxelSize();
 const Transform ground=floor.gridTransform();const IVec3 dims=floor.map.dimensions();const double gh=floor.map.voxelSize();
 const Vec3 center=ground.inverse(b.position);GroundObservation result;Aabb local_bounds;
 result.center_outside_pad=center.x<0||center.x>dims.x*gh||center.z<0||center.z>dims.z*gh;
 for(const IVec3& v:b.map.surfaceVoxels())for(int k=0;k<8;++k){
  const Vec3 p{(v.x+((k&1)?1:0))*h,(v.y+((k&2)?1:0))*h,(v.z+((k&4)?1:0))*h};
  const Vec3 world=t.apply(p),local=ground.inverse(world);local_bounds.include(local);
  result.lowest_world_y=std::min(result.lowest_world_y,world.y);
  if(local.x>=0&&local.x<=dims.x*gh&&local.z>=0&&local.z<=dims.z*gh){
   const double depth=std::max(0.0,dims.y*gh-local.y);
   if(depth>result.penetration){result.penetration=depth;result.deepest_world=world;result.deepest_local=local;}
   if(local.y<0)result.below_floor_inside_footprint=true;
  }else result.any_corner_outside=true;
 }
 result.whole_bounds_outside=local_bounds.max.x<0||local_bounds.min.x>dims.x*gh||local_bounds.max.z<0||local_bounds.min.z>dims.z*gh;
 return result;
}
void groundJson(std::ostream& o,const GroundObservation& g){
 o<<"{\"lowest_world_y\":"<<g.lowest_world_y<<",\"covered_intrusion\":"<<g.penetration
  <<",\"below_floor_inside_footprint\":"<<(g.below_floor_inside_footprint?"true":"false")
  <<",\"center_outside\":"<<(g.center_outside_pad?"true":"false")
  <<",\"any_corner_outside\":"<<(g.any_corner_outside?"true":"false")
  <<",\"whole_projected_bounds_outside\":"<<(g.whole_bounds_outside?"true":"false")<<",\"deepest_world\":";
 final_failure::vec(o,g.deepest_world);o<<",\"deepest_floor_local\":";final_failure::vec(o,g.deepest_local);o<<'}';
}
void maps(const World& world){
 std::ofstream o("reports/cycle3-final-failure-maps.json");o<<std::setprecision(17)<<'{';bool first=true;
 for(const auto& b:world.bodies()){if(!first)o<<',';first=false;const auto d=b.map.dimensions();
  o<<'"'<<b.id<<"\":{\"voxel_size\":"<<b.map.voxelSize()<<",\"dimensions\":["<<d.x<<','<<d.y<<','<<d.z<<"],\"occupied_voxels\":[";
  bool fv=true;for(auto p:b.map.solidVoxels()){if(!fv)o<<',';fv=false;o<<'['<<p.x<<','<<p.y<<','<<p.z<<']';}o<<"]}";}
 o<<"}\n";
}
struct Snapshot {unsigned tick;World world;};
void writeState(std::ostream& o,const World& w,const char* label){
 o<<"{\"label\":\""<<label<<"\",\"completed_ticks\":"<<w.tick()<<",\"hash\":\""<<w.stateHash()<<"\",\"bodies\":[";
 bool first=true;for(BodyId id:{0U,24U,60U,96U,185U}){if(!first)o<<',';first=false;final_failure::body(o,w.body(id));}
 o<<"],\"relevant_links\":[";first=true;for(const auto& [a,b]:w.traceLinks())if(a==24||b==24||a==60||b==60||a==185||b==185){if(!first)o<<',';first=false;o<<'['<<a<<','<<b<<']';}o<<"]}";
}
void cppVec(std::ostream& o,Vec3 v){o<<'{'<<v.x<<','<<v.y<<','<<v.z<<'}';}
void cppQuat(std::ostream& o,Quat q){o<<'{'<<q.w<<','<<q.x<<','<<q.y<<','<<q.z<<'}';}
void fixtureFunction(std::ostream& o,const World& w,const std::vector<BodyId>& ids,const char* name){
 o<<"inline std::vector<BodyId> "<<name<<"(World& world) {\n    std::vector<BodyId> ids;\n";
 for(auto id:ids){const auto& b=w.body(id);const auto d=b.map.dimensions();
  o<<"    { // Original body "<<id<<"; recorded sleep_timer="<<b.sleep_timer<<" sleeping="<<b.sleeping<<"\n        BrickMap map({"<<d.x<<','<<d.y<<','<<d.z<<"},"<<b.map.voxelSize()<<");\n";
  if(b.map.solidVoxelCount()==static_cast<std::size_t>(d.x*d.y*d.z))o<<"        for(int z=0;z<"<<d.z<<";++z)for(int y=0;y<"<<d.y<<";++y)for(int x=0;x<"<<d.x<<";++x)map.setVoxel(x,y,z,1);\n";
  else {o<<"        const IVec3 occupied[]={";bool first=true;for(auto p:b.map.solidVoxels()){if(!first)o<<',';first=false;o<<'{'<<p.x<<','<<p.y<<','<<p.z<<'}';}o<<"};\n        for(auto p:occupied)map.setVoxel(p,1);\n";}
  o<<"        ids.push_back(world.addBody(std::move(map),{";cppVec(o,b.gridTransform().position);o<<',';cppQuat(o,b.orientation);o<<"},"<<(b.is_static?"true":"false")<<',';cppVec(o,b.linear_velocity);o<<',';cppVec(o,b.angular_velocity);o<<"));\n    }\n";
 }o<<"    return ids;\n}\n";
}
World publicCold(const World& source,const std::vector<BodyId>& ids){
 World result(source.config());
 for(auto id:ids){const auto& b=source.body(id);BrickMap map(b.map.dimensions(),b.map.voxelSize());for(auto p:b.map.solidVoxels())map.setVoxel(p,1);
  result.addBody(std::move(map),b.gridTransform(),b.is_static,b.linear_velocity,b.angular_velocity);}
 return result;
}
void subsets(const std::vector<Snapshot>& snapshots,const World& last){
 final_contact_trace::stream=nullptr;final_failure::enabled=false;
 std::ofstream o("reports/cycle3-final-failure-clusters.json");o<<std::setprecision(17)<<"{\"cases\":[";bool first_case=true;
 const auto one=[&](const Snapshot& snapshot,const std::vector<BodyId>& ids,bool warm,bool public_input){
  World w=public_input?publicCold(snapshot.world,ids):snapshot.world.traceSubset(ids,warm);
  const unsigned steps=131-snapshot.tick;std::string label="from"+std::to_string(snapshot.tick)+"_";for(auto id:ids)label+=std::to_string(id)+"_";label+=public_input?"public_cold":(warm?"warm":"cold");
  if(!first_case)o<<',';
  first_case=false;
  o<<"{\"label\":\""<<label<<"\",\"cache_entries\":"<<w.traceCacheSize()<<",\"initial_sat_m\":"<<validateDynamicOverlap(w).max_overlap<<",\"inputs\":[";
  for(std::size_t i=0;i<ids.size();++i){if(i)o<<',';o<<"{\"original_id\":"<<ids[i]<<",\"state\":";final_failure::body(o,w.body(static_cast<BodyId>(i)));o<<'}';}o<<"],\"steps\":[";
  w.captureBaseline();const auto initial=w.stateHash();std::vector<std::uint64_t> hashes;std::string fault;
  for(unsigned k=0;k<steps;++k){if(k)o<<',';StepMetrics metrics;bool complete=true;try{metrics=w.step();}catch(const std::exception& e){fault=e.what();complete=false;}
   const auto sat=validateDynamicOverlap(w);double fresh_depth=0;std::string fresh_fault;
   try{for(const auto& a:w.bodies())if(!a.is_static)for(const auto& b:w.bodies())if(!b.is_static&&a.id<b.id){NarrowphaseStats stats;const auto m=collide({a.shape.get(),a.gridTransform()},{b.shape.get(),b.gridTransform()},.025,stats,.025);for(unsigned j=0;j<m.count;++j)fresh_depth=std::max(fresh_depth,-m.contacts[j].separation);}}catch(const std::exception& e){fresh_fault=e.what();}
   o<<"{\"step\":"<<k+1<<",\"completed\":"<<(complete?"true":"false")<<",\"fault\":";final_failure::string(o,fault);
   o<<",\"sat_m\":"<<sat.max_overlap<<",\"sat_pair\":["<<sat.max_overlap_body_a<<','<<sat.max_overlap_body_b<<"],\"fresh_fault\":";final_failure::string(o,fresh_fault);
   o<<",\"fresh_depth_m\":";if(fresh_fault.empty())o<<fresh_depth;else o<<"null";
   o<<",\"pool_residual_m\":";if(complete)o<<metrics.max_penetration;else o<<"null";o<<'}';
   if(!complete)break;
   hashes.push_back(w.stateHash());
  }
  w.resetBaseline();require(w.stateHash()==initial,"subset reset mismatch");unsigned matches=0;for(auto hash:hashes){w.step();require(w.stateHash()==hash,"subset replay mismatch");++matches;}
  o<<"],\"reset_exact\":true,\"replay_hashes\":"<<matches<<'}';std::cout<<label<<" steps="<<hashes.size()<<" fault="<<fault<<'\n'<<std::flush;
 };
 for(const auto& snapshot:snapshots)if(snapshot.tick==129||snapshot.tick==130)for(const auto& ids:std::vector<std::vector<BodyId>>{{24,60},{0,24,60,96}}){one(snapshot,ids,true,false);one(snapshot,ids,false,false);if(snapshot.tick==130)one(snapshot,ids,false,true);}
 o<<"]}\n";
 std::ofstream fixture("reports/cycle3-final-failure-fixture.hpp");fixture<<std::setprecision(17)<<"#pragma once\n#include \"voxics/world.hpp\"\n#include <vector>\n// Frozen final9fd6f79 inputs. Public constructors start a cold cache and reset\n// sleep timers; original timer/flag values remain in comments and cluster JSON.\nnamespace voxics::fixtures {\n";
 for(const auto& snapshot:snapshots)if(snapshot.tick==130){fixtureFunction(fixture,snapshot.world,{24,60},"addFinalWorstPair");fixtureFunction(fixture,snapshot.world,{0,24,60,96},"addFinalWorstColumn");}
 fixtureFunction(fixture,last,{185},"addFinalGuardBody");fixture<<"}\n";
 World guard=publicCold(last,{185});guard.captureBaseline();const auto hash=guard.stateHash();std::string fault;
 try{guard.step();}catch(const std::exception& e){fault=e.what();}
 require(fault=="CCD_BUDGET_EXCEEDED: body 0 surface travel=2.003869 voxels/substep; limit=2.000000","public single-body predicted guard changed");
 require(guard.stateHash()==hash,"predicted guard unexpectedly mutated body state");
 std::ofstream g("reports/cycle3-final-failure-guard-repro.json");g<<std::setprecision(17)<<"{\"public_cold\":true,\"source_state\":\"immediately_before_full_world_predicted_guard\",\"source_guard_substep\":"<<final_failure::rejecting_guard_substep<<",\"state_unchanged_after_throw\":true,\"fault\":";final_failure::string(g,fault);g<<",\"body\":";final_failure::body(g,guard.body(0));g<<"}\n";
 std::cout<<"PASS public single-body predicted guard, state unchanged.\n"<<std::flush;
}
}
int main(){try{
 std::ofstream contact("reports/cycle3-final-contact-raw.jsonl");final_contact_trace::stream=&contact;
 final_failure::out.open("reports/cycle3-final-failure-motion.jsonl");final_failure::out<<std::setprecision(17);
 const auto archived=archive();require(archived.size()==260,"final archive incomplete");
 WorldConfig config;config.friction=.7;config.restitution=0;World world(config);BrickMap floor({48,4,48},.15);
 for(int z=0;z<48;++z)for(int y=0;y<4;++y)for(int x=0;x<48;++x)floor.setVoxel(x,y,z,1);
 world.addBody(std::move(floor),{{-1.6,-.6,-1.6},{}},true);Rng rng{0x564f5849U};
 for(int i=0;i<216;++i){auto m=chunk(i,rng);const int x=i%6,z=(i/6)%6,y=i/36;
  const auto q=normalized(axisAngle({0,1,0},rng.signedUnit()*.24)*axisAngle({1,0,0},rng.signedUnit()*.12)*axisAngle({0,0,1},rng.signedUnit()*.12));
  const Vec3 center{x*.70+.25,.80+y*.75,z*.70+.25};world.addBody(std::move(m),{center-rotate(q,{.25,.25,.25}),q});}
 world.captureBaseline();require(world.stateHash()==9926884330063492863ULL,"initial hash mismatch");maps(world);
 std::vector<Snapshot> snapshots;std::string fault;unsigned verified=0,max_floor_tick=0;BodyId max_floor_body=0;double max_floor=0;GroundObservation peak_ground;Body peak_body;
 std::ofstream history("reports/cycle3-final-failure-body185.jsonl");history<<std::setprecision(17);Vec3 previous_v=world.body(185).linear_velocity;
 unsigned first_center=0,first_whole=0,first_corner=0,global_first_center=0;BodyId first_center_body=0;
 std::ofstream states("reports/cycle3-final-failure-states.json");states<<std::setprecision(17)<<"{\"states\":[";bool first_state=true;std::uint64_t before_guard_hash=0;
 for(unsigned tick=1;tick<=261;++tick){
  if(tick==261)before_guard_hash=world.stateHash();
  try{world.step();}catch(const std::exception& e){fault=e.what();require(tick==261,"early diagnostic exception");break;}
  require(tick<=260,"missing final exception");require(world.stateHash()==archived[tick-1].hash,"state hash mismatch");
  require(validateDynamicOverlap(world).max_overlap==archived[tick-1].sat,"SAT mismatch");
  double lowest=std::numeric_limits<double>::infinity();unsigned escaped=0;
  for(const auto& b:world.bodies())if(!b.is_static){const auto ground=observeGround(b,world.body(0));lowest=std::min(lowest,ground.lowest_world_y);
   if(ground.penetration>max_floor){max_floor=ground.penetration;max_floor_tick=tick;max_floor_body=b.id;peak_ground=ground;peak_body=b;}
   if(ground.center_outside_pad){++escaped;if(!global_first_center){global_first_center=tick;first_center_body=b.id;}}
  }
  require(lowest==archived[tick-1].lowest_y,"ground minimum mismatch");require(escaped==archived[tick-1].escaped,"escaped count mismatch");++verified;
  const auto& b=world.body(185);const auto g=observeGround(b,world.body(0));
  if(g.center_outside_pad&&!first_center)first_center=tick;
  if(g.any_corner_outside&&!first_corner)first_corner=tick;
  if(g.whole_bounds_outside&&!first_whole)first_whole=tick;
  history<<"{\"tick\":"<<tick<<",\"body\":";final_failure::body(history,b);history<<",\"ground\":";groundJson(history,g);
  history<<",\"freefall_velocity_residual\":";final_failure::vec(history,b.linear_velocity-previous_v-config.gravity*config.fixed_dt);previous_v=b.linear_velocity;
  history<<",\"neighbors\":[";bool first_neighbor=true;for(const auto& [a,c]:world.traceLinks())if(a==185||c==185){if(!first_neighbor)history<<',';first_neighbor=false;history<<(a==185?c:a);}history<<"]}\n";
  if(tick==129||tick==130||tick==131||tick==260){snapshots.push_back({tick,world});if(!first_state)states<<',';first_state=false;writeState(states,world,"completed");}
  if(tick%30==0)std::cout<<"verified_tick="<<tick<<" max_covered_floor_m="<<max_floor<<'\n'<<std::flush;
 }
 require(verified==260,"prefix length mismatch");require(fault==expected_fault,"final predicted guard mismatch");require(final_failure::rejecting_guard_substep!=999,"missing rejecting guard context");require(world.stateHash()==final_failure::pre_guard_state_hash,"rejecting predicted guard changed state");
 if(!first_state)states<<',';
 writeState(states,world,"at_predicted_guard");
 states<<"]}\n";states.close();history.close();contact.close();final_failure::out.close();
 std::ofstream summary("reports/cycle3-final-failure-verification.json");summary<<std::setprecision(17)<<"{\"diagnostic_only\":true,\"hashes_matched\":260,\"sat_values_exact\":true,\"ground_minima_and_escape_counts_exact\":true,\"fault_exact\":true,\"state_unchanged_by_predicted_guard\":true,\"full_replay_runs\":1,\"fault\":";final_failure::string(summary,fault);
 summary<<",\"guard_substep\":"<<final_failure::rejecting_guard_substep<<",\"rejecting_guard_ratio\":"<<final_failure::rejecting_guard_ratio<<",\"outer_tick_start_hash\":\""<<before_guard_hash<<"\",\"immediately_before_guard_hash\":\""<<final_failure::pre_guard_state_hash<<"\",\"after_exception_hash\":\""<<world.stateHash()<<"\",\"outer_tick_state_unchanged\":"<<(world.stateHash()==before_guard_hash?"true":"false");
 summary<<",\"max_covered_floor_m\":"<<max_floor<<",\"max_floor_tick\":"<<max_floor_tick<<",\"max_floor_body\":"<<max_floor_body<<",\"peak_floor_observation\":";groundJson(summary,peak_ground);summary<<",\"peak_floor_body_state\":";final_failure::body(summary,peak_body);
 summary<<",\"global_first_center_escape_tick\":"<<global_first_center<<",\"global_first_center_escape_body\":"<<first_center_body<<",\"body185_first_any_corner_escape\":"<<first_corner<<",\"body185_first_center_escape\":"<<first_center<<",\"body185_first_whole_projected_bounds_escape\":"<<first_whole<<"}\n";summary.close();
 std::cout<<"PASS full frozen diagnostic: 260/260 exact hashes/SAT/ground; exact predicted guard; no mutation by rejecting guard. substep="<<final_failure::rejecting_guard_substep<<" outer_unchanged="<<(world.stateHash()==before_guard_hash)<<'\n'<<std::flush;
 subsets(snapshots,world);return 0;
}catch(const std::exception& e){std::cerr<<"FINAL DIAGNOSTIC FAILURE: "<<e.what()<<'\n';return 1;}}
