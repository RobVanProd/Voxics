#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include "cycle3-persistence-trace.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace voxics;
namespace {
struct Rng {std::uint32_t state;std::uint32_t next(){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
 double signedUnit(){return 2.0*double(next()&0xffffffU)/16777215.0-1.0;}};
BrickMap chunk(int i,Rng& rng){BrickMap m({5,5,5},.1);
 for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x){const int b=(x==0||x==4)+(y==0||y==4)+(z==0||z==4);
 if(!(b==3||(b==2&&((rng.next()+static_cast<unsigned>(i))%4==0))))m.setVoxel(x,y,z,1);}return m;}
void require(bool v,const char* s){if(!v)throw std::runtime_error(s);}
std::vector<std::string> split(const std::string& s){std::stringstream f(s);std::vector<std::string> out;std::string x;while(std::getline(f,x,','))out.push_back(x);return out;}
struct Archived {std::uint64_t hash{};double sat{};};
std::vector<Archived> archive(){std::ifstream f("reports/cycle2-attempt3-gate1.csv");require(bool(f),"missing original CSV");std::string line;std::getline(f,line);auto h=split(line);std::size_t hi=0,si=0;
 for(std::size_t i=0;i<h.size();++i){if(h[i]=="state_hash")hi=i;if(h[i]=="oracle_max_overlap_m")si=i;}
 std::vector<Archived> a;while(std::getline(f,line)){auto v=split(line);a.push_back({std::stoull(v[hi]),std::stod(v[si])});}return a;}
void vec(std::ostream& o,Vec3 v){o<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}
void body(std::ostream& o,const Body& b,BodyId original){const auto t=b.gridTransform();o<<"{\"id\":"<<b.id<<",\"original_id\":"<<original<<",\"voxel_size\":"<<b.map.voxelSize()<<",\"static\":"<<(b.is_static?"true":"false")<<",\"origin\":";vec(o,t.position);o<<",\"orientation\":["<<b.orientation.w<<','<<b.orientation.x<<','<<b.orientation.y<<','<<b.orientation.z<<"],\"linear\":";vec(o,b.linear_velocity);o<<",\"angular\":";vec(o,b.angular_velocity);o<<",\"voxels\":[";bool first=true;for(auto p:b.map.solidVoxels()){if(!first)o<<',';first=false;o<<'['<<p.x<<','<<p.y<<','<<p.z<<']';}o<<"]}";}
struct Case {std::string label;std::vector<BodyId> ids;World world;bool warm;};
void addCases(std::vector<Case>& cases,const World& world,unsigned tick){
 const std::vector<std::vector<BodyId>> sets=tick==37?std::vector<std::vector<BodyId>>{{156,192},{120,156,192},{84,120,156,192}}:std::vector<std::vector<BodyId>>{{28,64},{0,28,64},{0,28,64,100}};
 for(const auto& ids:sets)for(bool warm:{true,false}){std::string label="tick"+std::to_string(tick)+"_";for(auto id:ids)label+=std::to_string(id)+"_";label+=warm?"warm":"cold";cases.push_back({label,ids,world.traceSubset(ids,warm),warm});}
}
void runCases(std::vector<Case>& cases){
 trace3::enabled=false;
 std::ofstream output("reports/cycle3-persistence-clusters.json");output<<std::setprecision(17)<<"{\"diagnostic_only\":true,\"cases\":[";bool first=true;
 for(auto& c:cases){if(!first)output<<',';first=false;
 const auto before=validateDynamicOverlap(c.world);const auto before_hash=c.world.stateHash();
 output<<"{\"label\":\""<<c.label<<"\",\"warm_cache_preserved\":"<<(c.warm?"true":"false")<<",\"cache_entries\":"<<c.world.traceCacheSize()<<",\"starting_tick\":"<<c.world.tick()<<",\"initial_hash\":\""<<before_hash<<"\",\"initial_sat\":"<<before.max_overlap<<",\"initial_bodies\":[";
 for(std::size_t i=0;i<c.ids.size();++i){if(i)output<<',';body(output,c.world.body(static_cast<BodyId>(i)),c.ids[i]);}output<<']';
 std::string fault;StepMetrics metrics;try{metrics=c.world.step();}catch(const std::exception& e){fault=e.what();}
 const auto after=validateDynamicOverlap(c.world);double deepest=0;unsigned contact_count=0;
 for(BodyId a=0;a<c.ids.size();++a)for(BodyId b=a+1;b<c.ids.size();++b){const auto& x=c.world.body(a);const auto& y=c.world.body(b);NarrowphaseStats stats{};const auto m=collide({x.shape.get(),x.gridTransform()},{y.shape.get(),y.gridTransform()},.025,stats);contact_count+=m.count;for(unsigned i=0;i<m.count;++i)deepest=std::max(deepest,-m.contacts[i].separation);}
 output<<",\"completed_one_tick\":"<<(fault.empty()?"true":"false")<<",\"fault\":\""<<fault<<"\",\"final_sat\":"<<after.max_overlap<<",\"retained_depth\":"<<metrics.max_penetration<<",\"fresh_depth\":"<<deepest<<",\"fresh_contact_count\":"<<contact_count<<",\"max_actual_motion_voxels\":"<<metrics.max_actual_motion_ratio<<",\"envelope_excesses\":"<<metrics.discovery_envelope_exceedances<<'}';
 std::cout<<c.label<<" complete="<<fault.empty()<<" sat="<<after.max_overlap<<" fresh="<<deepest<<" retained="<<metrics.max_penetration<<" fault="<<fault<<'\n';
 }output<<"]}\n";
}
}
int main(){try{
 trace3::out.open("reports/cycle3-persistence-trace.jsonl");require(bool(trace3::out),"trace output failed");trace3::out<<std::setprecision(17);
 const auto archived=archive();require(archived.size()==40,"archive length");
 WorldConfig cfg;cfg.friction=.7;cfg.restitution=0;World w(cfg);BrickMap floor({48,4,48},.15);
 for(int z=0;z<48;++z)for(int y=0;y<4;++y)for(int x=0;x<48;++x)floor.setVoxel(x,y,z,1);
 w.addBody(std::move(floor),{{-1.6,-.6,-1.6},{}},true);Rng rng{0x564f5849U};
 for(int i=0;i<216;++i){auto m=chunk(i,rng);int x=i%6,z=(i/6)%6,y=i/36;
 auto q=normalized(axisAngle({0,1,0},rng.signedUnit()*.24)*axisAngle({1,0,0},rng.signedUnit()*.12)*axisAngle({0,0,1},rng.signedUnit()*.12));
 Vec3 c{x*.70+.25,.80+y*.75,z*.70+.25};w.addBody(std::move(m),{c-rotate(q,{.25,.25,.25}),q});}
 require(validateDynamicOverlap(w).max_overlap<=1e-9,"initial overlap");w.captureBaseline();require(w.stateHash()==9926884330063492863ULL,"initial hash");
 std::vector<Case> cases;unsigned verified=0;double sat_error=0;std::string fault;
 for(unsigned tick=1;tick<=41;++tick){if(tick==37||tick==41)addCases(cases,w,tick);
 try{w.step();}catch(const std::exception& e){fault=e.what();require(tick==41,"early fault");break;}
 require(tick<=40,"missing original fault");require(w.stateHash()==archived[tick-1].hash,"trace changed state hash");
 const auto sat=validateDynamicOverlap(w);sat_error=std::max(sat_error,std::abs(sat.max_overlap-archived[tick-1].sat));require(sat_error==0,"SAT mismatch");++verified;}
 require(verified==40,"prefix incomplete");require(fault=="CCD_BUDGET_EXCEEDED: actual body=28 substep=1 stage=position cumulative_surface_travel=2.03697 voxels/substep; limit=2","fault mismatch");
 trace3::summary();trace3::out.close();
 std::ofstream v("reports/cycle3-persistence-verification.json");v<<"{\"diagnostic_only\":true,\"engine_commit\":\"95100aeb7142123f23e12d4de225908e1a2c4587\",\"completed_hashes\":40,\"all_hashes_match\":true,\"maximum_sat_difference\":0,\"fault_matches\":true,\"fault\":\""<<fault<<"\",\"full_replay_runs\":1}\n";
 std::cout<<"PASS unchanged traced replay: 40/40 exact hashes and SAT; identical tick41 fault.\n";
 runCases(cases);return 0;
 }catch(const std::exception& e){std::cerr<<"TRACE FAILURE: "<<e.what()<<'\n';return 1;}}
