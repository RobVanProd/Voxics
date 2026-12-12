// Detached algebra for recorded support states. No call to World::step.
// Verify the exact stock V/I/P/Q and measure the effect of a new V.
#define main gate1_benchmark_original_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include <iostream>
#include <stdexcept>

namespace voxics {
struct Cycle5PositionTestAccess {
    static std::vector<Body>& values(World& w){return w.bodies_;}
    static auto project(const Body& a,const Body& b,const Contact& c,
                        Vec3 x,Vec3 y,Vec3 r,Vec3 s,double ra,double rb,const WorldConfig& cfg) {
        return World::projectPositionRow(a,b,c,a.worldInverseInertia(),b.worldInverseInertia(),
                                         x,y,r,s,ra,rb,cfg);
    }
};
}
namespace {
using Access=voxics::Cycle5PositionTestAccess;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
Vec3 vec(){Vec3 v;std::cin>>v.x>>v.y>>v.z;return v;}
struct State {
    Vec3 p,v,w;
    Quat q;
    void read(){p=vec();v=vec();w=vec();std::cin>>q.w>>q.x>>q.y>>q.z;}
    void restore(Body& b) const {b.position=p;b.linear_velocity=v;b.angular_velocity=w;b.orientation=q;}
    void verify(const Body& b) const {
        check(b.position==p && b.linear_velocity==v && b.angular_velocity==w && b.orientation==q,"state mismatch");
    }
};
struct Recorded {
    unsigned a,b;
    double offset;
    Contact c{};
};
double kinetic(const Body& b){
    const auto R=rotationMatrix(b.orientation);
    return (b.mass*lengthSquared(b.linear_velocity)+
            dot(b.angular_velocity,(R*b.inertia_local*transpose(R))*b.angular_velocity))*.5;
}
struct Audit {
    World world;
    std::vector<Body>& bodies;
    std::vector<std::array<State,5>> stock;
    std::vector<double> radius,travel_limit;
    std::vector<Recorded> anchors;
    const double h;
    explicit Audit(WorldConfig cfg):world(cfg),bodies(Access::values(world)),
              h(cfg.fixed_dt/cfg.substeps){
        unsigned root,size;
        std::cin>>root>>size;
        check(root>=1 && root<=36 && size>=1 && size<=6,"bad subset");
        world.addStaticPlane();
        Rng rng{0x564f5849U};
        for(unsigned i=0;i<216;++i){
            std::size_t cells=0;
            BrickMap map=chunk(int(i),rng,cells);
            for(int j=0;j<3;++j)(void)rng.signedUnit();
            if(i%36+1==root && i/36<size)world.addBody(std::move(map),{});
        }
        check(bodies.size()==size+1,"missing body");
        stock.resize(bodies.size());
        radius.resize(bodies.size());
        travel_limit.resize(bodies.size());
        for(unsigned i=1;i<bodies.size();++i){
            const auto& b=bodies[i];
            const auto box=b.shape->localBounds();
            radius[i]=length(max(abs(box.min-b.local_com),abs(box.max-b.local_com)));
        }
    }

    void test_case(){
        unsigned rows,branches;
        std::cin>>rows>>branches;
        check(rows<=256 && branches>0 && branches<=5,"bad size");
        for(unsigned i=1;i<bodies.size();++i){
            double mass,r;
            std::cin>>mass>>r>>travel_limit[i];
            check(mass==bodies[i].mass && radius[i]==r && travel_limit[i]>0,"bad body identity");
            for(auto& s:stock[i])s.read(); // G V I P Q
        }
        anchors.resize(rows);
        for(auto& r:anchors){
            std::cin>>r.a>>r.b>>r.offset;
            check(r.a<r.b && r.b<bodies.size(),"bad anchor");
            r.c.normal=vec();r.c.local_a=vec();r.c.local_b=vec();
            r.c.kind=r.a?ContactKind::QuantizedSdf:ContactKind::InfinitePlane;
        }
        for(unsigned i=0;i<branches;++i)run(i==0);
    }

    void run(bool replay){
        const auto& cfg=world.config();
        const unsigned n=static_cast<unsigned>(bodies.size());
        std::vector<double> travel(n);
        double floor_start=0,floor_integrated=0,floor_end=0,rotation=0,correction=0,raise=0;
        for(unsigned i=1;i<n;++i){
            auto& b=bodies[i];
            stock[i][0].restore(b);
            b.linear_velocity=vec();b.angular_velocity=vec();
            if(replay)stock[i][1].verify(b);
            check(finite(b.linear_velocity) && finite(b.angular_velocity),"velocity validity");
            floor_start=std::max(floor_start,observeGround(b,bodies[0]).penetration);
            const double k0=kinetic(b);
            const auto dx=b.linear_velocity*h;
            travel[i]=length(dx)+radius[i]*length(b.angular_velocity*h);
            b.position+=dx;
            const auto R=rotationMatrix(b.orientation);
            const auto L=(R*b.inertia_local*transpose(R))*b.angular_velocity;
            b.orientation=integrateOrientation(b.orientation,b.angular_velocity,h);
            b.angular_velocity=b.worldInverseInertia()*L;
            rotation+=kinetic(b)-k0;
            if(replay)stock[i][2].verify(b);
            floor_integrated=std::max(floor_integrated,observeGround(b,bodies[0]).penetration);
        }
        double max_surface=0,ratio=0;
        unsigned floor_rows=0;
        for(unsigned iter=0;iter<cfg.position_iterations;++iter){
            std::vector<Vec3> dx(n),dr(n);
            for(const auto& r:anchors){
                const auto i=r.a,j=r.b;
                const auto& a=bodies[i];const auto& b=bodies[j];
                auto c=r.c;
                const auto ra=rotate(a.orientation,c.local_a-a.local_com);
                const auto rb=rotate(b.orientation,c.local_b-b.local_com);
                c.separation=r.offset+dot(a.position-b.position+ra-rb,c.normal);
                const auto d=Access::project(a,b,c,dx[i],dx[j],dr[i],dr[j],radius[i],radius[j],cfg);
                if(!d.active)continue;
                dx[i]+=d.translation_a;dr[i]+=d.rotation_a;
                dx[j]+=d.translation_b;dr[j]+=d.rotation_b;
                if(i==0){
                    ++floor_rows;
                    raise-=b.mass*dot(d.translation_b,cfg.gravity);
                }
            }
            for(unsigned i=1;i<n;++i){
                auto& b=bodies[i];
                const double travel_now=length(dx[i])+radius[i]*length(dr[i]);
                check(travel_now<=cfg.max_position_surface_motion_m,"scaling needed");
                max_surface=std::max(max_surface,travel_now);
                if(travel_now>0){
                    const double k0=kinetic(b);
                    b.position+=dx[i];
                    b.orientation=integrateRotation(b.orientation,dr[i]);
                    correction+=kinetic(b)-k0;
                    travel[i]+=travel_now;
                }
                if(replay)stock[i][3+iter].verify(b);
            }
        }
        double verify_raise=0;
        for(unsigned i=1;i<n;++i){
            const auto& b=bodies[i];
            check(finite(b.position) && finite(b.orientation) && finite(b.linear_velocity)
                  && finite(b.angular_velocity),"pose validity");
            const Vec3 q0=stock[i][0].p;
            const Vec3 v=replay?stock[i][1].v:b.linear_velocity;
            verify_raise-=b.mass*dot(b.position-(q0+v*h),cfg.gravity);
            floor_end=std::max(floor_end,observeGround(b,bodies[0]).penetration);
            ratio=std::max(ratio,travel[i]/travel_limit[i]);
            check(travel[i]<=cfg.max_motion_voxels_per_substep*b.map.voxelSize(),"motion");
        }
        check(std::abs(verify_raise-raise)<1e-9,"floor work identity");
        const auto sat=validateDynamicOverlap(world);
        std::cout<<floor_start<<' '<<floor_integrated<<' '<<floor_end<<' '<<floor_rows<<' '
            <<raise<<' '<<correction<<' '<<rotation<<' '<<max_surface<<' '<<ratio<<' '
            <<sat.max_overlap<<'\n';
    }
};
}
int main() try{
    std::ios::sync_with_stdio(false);
    std::cin.exceptions(std::ios::failbit|std::ios::badbit);
    std::cout<<std::setprecision(17);
    WorldConfig cfg;
    cfg.friction=.7;
    Audit audit(cfg);
    unsigned n;std::cin>>n;
    check(n<=4096,"count");
    for(unsigned i=0;i<n;++i)audit.test_case();
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
