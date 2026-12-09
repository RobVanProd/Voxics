// Read-only failure reproduction; compile against frozen final b785347. No solver alterations.
#include "voxics/world.hpp"
#include "overlap_oracle.hpp"
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <tuple>
using namespace voxics;
struct Rng {
    std::uint32_t state;
    std::uint32_t next(){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
    double signedUnit(){return 2.*double(next()&0xffffffU)/16777215.-1.;}
};
BrickMap chunk(int index,Rng& rng) {
    BrickMap m({5,5,5},.1);
    for(int z=0;z<5;++z)for(int y=0;y<5;++y)for(int x=0;x<5;++x){
        const int boundary=(x==0||x==4)+(y==0||y==4)+(z==0||z==4);
        const bool remove=boundary==3||(boundary==2&&((rng.next()+unsigned(index))%4==0));
        if(!remove)m.setVoxel(x,y,z,1);
    }
    return m;
}
double floorMinimum(const Body& b) {
    double low=1e99;const double h=b.map.voxelSize();const auto t=b.gridTransform();
    for(auto p:b.map.surfaceVoxels())for(unsigned k=0;k<8;++k)
        low=std::min(low,t.apply({(p.x+int(k&1))*h,(p.y+int((k>>1)&1))*h,
                                (p.z+int((k>>2)&1))*h}).y);
    return low;
}
using Key=std::tuple<BodyId,BodyId,std::uint64_t>;
struct Fresh {
    std::uint64_t rows{},penetrating{},optimized{},matched{},optimized_matched{},vertical{},near{};
    double maxdepth{},maxclosing{},minvertical{1};
    std::set<Key> keys;
};
Fresh observe(const World& w,const std::set<Key>& old,std::ofstream& log,int tick) {
    Fresh f;
    for(std::size_t i=0;i<w.bodies().size();++i)for(std::size_t j=i+1;j<w.bodies().size();++j){
        const auto& a=w.body(i);const auto& b=w.body(j);
        if(b.kind==BodyKind::InfinitePlane)throw std::runtime_error("plane must be first");
        CollisionBodyView bv{b.shape.get(),b.gridTransform(),b.is_static};
        NarrowphaseStats stats;ContactManifold m;
        if(a.kind==BodyKind::InfinitePlane)m=collideInfinitePlane(bv,a.gridTransform(),true,.005,stats,.005);
        else {
            CollisionBodyView av{a.shape.get(),a.gridTransform(),a.is_static};
            m=collide(av,bv,.005,stats,.005);
        }
        if(stats.invalid_gradients||stats.saturated_queries||stats.outside_band_queries||stats.projection_failures)
            throw std::runtime_error("observer narrowphase query failed");
        for(unsigned k=0;k<m.count;++k){
            const auto& c=m.contacts[k];const Key key{i,j,c.feature_id};
            const bool optimized=(c.feature_id&(std::uint64_t{1}<<62))!=0;
            const bool match=old.contains(key);
            f.keys.insert(key);++f.rows;f.penetrating+=c.separation<0;f.optimized+=optimized;
            f.matched+=match;f.optimized_matched+=optimized&&match;
            f.vertical+=std::abs(c.normal.y)>.9;f.near+=c.separation<=.003;
            f.maxdepth=std::max(f.maxdepth,-c.separation);
            const Vec3 ra=rotate(a.orientation,c.local_a-a.local_com);
            const Vec3 rb=rotate(b.orientation,c.local_b-b.local_com);
            const Vec3 rel=a.linear_velocity+cross(a.angular_velocity,ra)-b.linear_velocity-cross(b.angular_velocity,rb);
            const double vn=dot(rel,c.normal);
            f.maxclosing=std::max(f.maxclosing,-vn);
            f.minvertical=std::min(f.minvertical,std::abs(c.normal.y));
            if(tick%10==0||tick<6)
                log<<tick<<','<<i<<','<<j<<','<<c.feature_id<<','<<optimized<<','<<match<<','<<c.separation<<','
                   <<c.normal.x<<','<<c.normal.y<<','<<c.normal.z<<','<<vn<<','
                   <<c.local_a.x<<','<<c.local_a.y<<','<<c.local_a.z<<','
                   <<c.local_b.x<<','<<c.local_b.y<<','<<c.local_b.z<<'\n';
        }
    }
    return f;
}
int main(int argc,char** argv) {
    if(argc!=3)throw std::runtime_error("usage: observer regular|irregular output_prefix");
    const std::string kind=argv[1],prefix=argv[2];
    if(kind!="regular"&&kind!="irregular")throw std::runtime_error("unknown fixture");
    WorldConfig c;c.friction=.7;c.restitution=0;World w(c);w.addStaticPlane();
    if(kind=="regular") {
        for(int y=0;y<6;++y){
            BrickMap map({5,5,5},.1);
            for(int z=0;z<5;++z)for(int v=0;v<5;++v)for(int x=0;x<5;++x)map.setVoxel(x,v,z,1);
            w.addBody(std::move(map),{{0,.55+y*.75,0},{}});
        }
    } else {
        Rng rng{1448040521};
        for(int i=0;i<216;++i){
            auto m=chunk(i,rng);
            const Quat q=normalized(axisAngle({0,1,0},rng.signedUnit()*.24)*
                                    axisAngle({1,0,0},rng.signedUnit()*.12)*
                                    axisAngle({0,0,1},rng.signedUnit()*.12));
            if(i%36!=27)continue; // Original IDs 28,64,100,136,172,208.
            const Vec3 center{(i%6)*.70+.25,.80+(i/36)*.75,((i/6)%6)*.70+.25};
            w.addBody(std::move(m),{center-rotate(q,{.25,.25,.25}),q});
        }
    }
    std::ofstream ticks(prefix+"-ticks.csv"),bodies(prefix+"-bodies.csv"),contacts(prefix+"-contacts.csv");
    ticks<<std::setprecision(17);bodies<<std::setprecision(17);contacts<<std::setprecision(17);
    ticks<<"tick,physics_ms,solver_ms,narrowphase_ms,contacts,total_rows,warm_hits,sleeping,max_v,max_w,max_anchor_depth,max_sat,floor_intrusion,energy_kinetic,energy_potential,correction_linear_rate,correction_angular_rate,envelope_exceedances,envelope_ratio,fresh_rows,fresh_penetrating,fresh_optimized,fresh_matches,fresh_optimized_matches,fresh_vertical,fresh_max_depth,fresh_max_closing,physical_quiet_bodies\n";
    bodies<<"tick,id,x,y,z,qw,qx,qy,qz,vx,vy,vz,wx,wy,wz,mass,lowest_y,sleeping,sleep_timer\n";
    contacts<<"tick,a,b,feature,optimized,matched,separation,nx,ny,nz,vn,ax,ay,az,bx,by,bz\n";
    std::set<Key> old;
    for(int t=1;t<=360;++t){
        const auto m=w.step(); // Only physics timed by existing World::step.
        const auto sat=validateDynamicOverlap(w);
        double floor=0,ke=0,pe=0;unsigned quiet=0;
        for(const auto& b:w.bodies())if(!b.is_static){
            const double low=floorMinimum(b);floor=std::max(floor,-low);
            const auto r=rotationMatrix(b.orientation);const auto iw=r*b.inertia_local*transpose(r);
            ke+=.5*b.mass*lengthSquared(b.linear_velocity)+.5*dot(b.angular_velocity,iw*b.angular_velocity);
            pe+=b.mass*9.81*b.position.y;
            quiet+=length(b.linear_velocity)<c.sleep_linear_speed&&length(b.angular_velocity)<c.sleep_angular_speed;
            bodies<<t<<','<<b.id<<','<<b.position.x<<','<<b.position.y<<','<<b.position.z<<','
                <<b.orientation.w<<','<<b.orientation.x<<','<<b.orientation.y<<','<<b.orientation.z<<','
                <<b.linear_velocity.x<<','<<b.linear_velocity.y<<','<<b.linear_velocity.z<<','
                <<b.angular_velocity.x<<','<<b.angular_velocity.y<<','<<b.angular_velocity.z<<','
                <<b.mass<<','<<low<<','<<b.sleeping<<','<<b.sleep_timer<<'\n';
        }
        const Fresh f=observe(w,old,contacts,t);old=f.keys;
        ticks<<t<<','<<m.tick_ms<<','<<m.solver_ms<<','<<m.narrowphase_ms<<','<<m.contacts<<','<<m.total_contact_rows<<','
            <<m.warm_hits<<','<<m.sleeping_bodies<<','<<m.max_linear_speed<<','<<m.max_angular_speed<<','
            <<m.max_penetration<<','<<sat.max_overlap<<','<<floor<<','<<ke<<','<<pe<<','
            <<m.max_position_linear_rate<<','<<m.max_position_angular_rate<<','<<m.discovery_envelope_exceedances<<','
            <<m.max_discovery_envelope_ratio<<','<<f.rows<<','<<f.penetrating<<','<<f.optimized<<','<<f.matched<<','
            <<f.optimized_matched<<','<<f.vertical<<','<<f.maxdepth<<','<<f.maxclosing<<','<<quiet<<'\n';
        if(t%60==0)std::cout<<kind<<" tick="<<t<<" sleep="<<m.sleeping_bodies<<" v="<<m.max_linear_speed
                             <<" w="<<m.max_angular_speed<<" sat="<<sat.max_overlap<<" floor="<<floor
                             <<" warm="<<m.warm_hits<<'/'<<m.total_contact_rows<<std::endl;
    }
}
