#define main gate1_benchmark_original_main
#include "../apps/gate1_bench.cpp"
#undef main

static double lowestPoint(const Body& b) {
 double y=std::numeric_limits<double>::infinity();const Transform t=b.gridTransform();const double h=b.map.voxelSize();
 for(IVec3 v:b.map.surfaceVoxels())for(int k=0;k<8;++k)y=std::min(y,t.apply({(v.x+((k&1)?1:0))*h,(v.y+((k&2)?1:0))*h,(v.z+((k&4)?1:0))*h}).y);
 return y;
}
struct PoseState { Vec3 position; Quat orientation; Vec3 linear,angular; };
static void vectorJson(std::ostream& f,Vec3 v) { f<<'['<<v.x<<','<<v.y<<','<<v.z<<']'; }
static void bodyJson(std::ostream& f,const Body& b) {
 f<<"{\"id\":"<<b.id<<",\"position\":";vectorJson(f,b.position);
 f<<",\"orientation\":["<<b.orientation.w<<','<<b.orientation.x<<','<<b.orientation.y<<','<<b.orientation.z<<"],\"linear\":";vectorJson(f,b.linear_velocity);
 f<<",\"angular\":";vectorJson(f,b.angular_velocity);f<<",\"grid_origin\":";vectorJson(f,b.gridTransform().position);
 f<<",\"voxel_size\":"<<b.map.voxelSize()<<",\"voxels\":[";
 bool first=true;for(IVec3 v:b.map.solidVoxels()) {if(!first)f<<',';first=false;f<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}f<<"]}";
}
static void contactsJson(std::ostream& f,const Body& floor,const Body& b,double margin) {
 NarrowphaseStats stats{};
 auto m=collide({floor.shape.get(),floor.gridTransform()},{b.shape.get(),b.gridTransform()},margin,stats);
 f<<"{\"margin\":"<<margin<<",\"raw\":"<<stats.candidate_contacts<<",\"selected\":"<<unsigned(m.count)<<",\"omitted_groups\":"<<stats.omitted_normal_groups<<",\"contacts\":[";
 for(unsigned i=0;i<m.count;++i) {if(i)f<<',';const auto& c=m.contacts[i];f<<"{\"normal\":";vectorJson(f,c.normal);f<<",\"separation\":"<<c.separation<<",\"world_a\":";vectorJson(f,floor.gridTransform().apply(c.local_a));f<<",\"world_b\":";vectorJson(f,b.gridTransform().apply(c.local_b));f<<",\"reverse\":"<<((c.feature_id>>63)!=0)<<",\"feature\":"<<c.feature_id<<'}';}f<<"]}";
}
int main() {
 WorldConfig config;config.friction=.7;
 World world(config);
 BrickMap floor({48,4,48},.15);for(int z=0;z<48;++z)for(int y=0;y<4;++y)for(int x=0;x<48;++x)floor.setVoxel(x,y,z,1);
 world.addBody(std::move(floor),{{-1.6,-.6,-1.6},{}},true);
 Rng rng{0x564f5849U};
 for(int i=0;i<216;++i) {
  std::size_t count;BrickMap map=chunk(i,rng,count);int x=i%6,z=(i/6)%6,y=i/36;
  Quat q=normalized(axisAngle({0,1,0},rng.signedUnit()*.24)*axisAngle({1,0,0},rng.signedUnit()*.12)*axisAngle({0,0,1},rng.signedUnit()*.12));
  Vec3 center{x*.70+.25,.80+y*.75,z*.70+.25};
  world.addBody(std::move(map),{center-rotate(q,{.25,.25,.25}),q});
 }
 world.captureBaseline();
 std::ofstream trace("reports/floor-trace.csv");trace<<std::setprecision(17)<<"tick,min_y,min_id,covered_min_y,covered_id,escaped_count,on_floor_max_speed,body199_x,body199_y,body199_z,body199_vx,body199_vy,body199_vz,body199_omega,body199_min_y,body199_footprint,solver_penetration\n";
 std::ofstream escapes("reports/floor-escapes.csv");escapes<<std::setprecision(17)<<"tick,id,x,y,z,vx,vy,vz,min_x,max_x,min_y,max_y,min_z,max_z\n";
 std::vector<bool> escaped(217,false);bool saved=false;
 for(int tick=1;tick<=229;++tick) {
  std::vector<PoseState> previous;for(const auto& b:world.bodies())previous.push_back({b.position,b.orientation,b.linear_velocity,b.angular_velocity});
  auto m=world.step();
  double min_y=1e9,covered_y=1e9,on_floor_speed=0;int min_id=0,covered_id=0,escaped_count=0,footprint199=0;
  for(const auto& b:world.bodies())if(!b.is_static) {
   Aabb a=transformed(b.shape->localBounds(),b.gridTransform());
   bool outside=a.max.x<-1.6||a.min.x>5.6||a.max.z<-1.6||a.min.z>5.6;
   bool covered=a.min.x>=-1.6&&a.max.x<=5.6&&a.min.z>=-1.6&&a.max.z<=5.6;
   double y=lowestPoint(b);if(y<min_y){min_y=y;min_id=int(b.id);}
   if(covered&&y<covered_y){covered_y=y;covered_id=int(b.id);}
   if(!outside)on_floor_speed=std::max(on_floor_speed,length(b.linear_velocity));
   if(b.id==199)footprint199=outside?0:covered?2:1;
   if(outside){++escaped_count;if(!escaped[b.id]){escaped[b.id]=true;escapes<<tick<<','<<b.id<<','<<b.position.x<<','<<b.position.y<<','<<b.position.z<<','<<b.linear_velocity.x<<','<<b.linear_velocity.y<<','<<b.linear_velocity.z<<','<<a.min.x<<','<<a.max.x<<','<<a.min.y<<','<<a.max.y<<','<<a.min.z<<','<<a.max.z<<'\n';}}
  }
  const Body& b=world.body(199);
  trace<<tick<<','<<min_y<<','<<min_id<<','<<covered_y<<','<<covered_id<<','<<escaped_count<<','<<on_floor_speed<<','<<b.position.x<<','<<b.position.y<<','<<b.position.z<<','<<b.linear_velocity.x<<','<<b.linear_velocity.y<<','<<b.linear_velocity.z<<','<<length(b.angular_velocity)<<','<<lowestPoint(b)<<','<<footprint199<<','<<m.max_penetration<<'\n';
  if(!saved&&covered_y<-.025){
   saved=true;const Body& after=world.body(BodyId(covered_id));Body before=after;const auto p=previous[static_cast<std::size_t>(covered_id)];before.position=p.position;before.orientation=p.orientation;before.linear_velocity=p.linear;before.angular_velocity=p.angular;
   auto bounds=before.shape->localBounds();double radius=length(max(abs(bounds.min-before.local_com),abs(bounds.max-before.local_com)));
   double margin=.025+(length(before.linear_velocity)+length(before.angular_velocity)*radius+length(config.gravity)*config.fixed_dt)*config.fixed_dt;
   std::ofstream f("reports/repro-floor.json");f<<std::setprecision(17)<<"{\"tick\":"<<tick<<",\"covered_floor_penetration\":"<<-covered_y<<",\"solver_max_penetration\":"<<m.max_penetration<<",\"before\":";bodyJson(f,before);f<<",\"after\":";bodyJson(f,after);f<<",\"pre_step_manifold\":";contactsJson(f,world.body(0),before,margin);f<<",\"post_step_manifold\":";contactsJson(f,world.body(0),after,.025);f<<"}\n";
   std::cout<<"first covered floor failure tick="<<tick<<" body="<<covered_id<<" physical="<<-covered_y<<" solver="<<m.max_penetration<<'\n';
  }
 }
 std::cout<<"diagnostic replay complete; no solver changes\n";
}
