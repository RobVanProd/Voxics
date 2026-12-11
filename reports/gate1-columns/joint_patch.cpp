// Offline position algebra only. Stdin contains frozen post-integration
// states and original retained anchors. Never steps the fixture.
#define main gate1_benchmark_original_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include <map>

namespace voxics {
struct Cycle5PositionTestAccess {
    static auto native(const Body& a,const Body& b,const Contact& c,
                       Vec3 x,Vec3 y,Vec3 r,Vec3 s,double ra,double rb,const WorldConfig& cfg) {
        return World::projectPositionRow(a,b,c,a.worldInverseInertia(),b.worldInverseInertia(),
                                       x,y,r,s,ra,rb,cfg);
    }
};
}
namespace {
void check(bool valid,const char* why) {
    if(!valid)throw std::runtime_error(why);
}
Vec3 vectorIn() {
    Vec3 x;
    std::cin>>x.x>>x.y>>x.z;
    return x;
}
struct Pose {
    Vec3 x;
    Quat q;
    void read() {
        x=vectorIn();
        std::cin>>q.w>>q.x>>q.y>>q.z;
    }
    void set(Body& b) const { b.position=x;b.orientation=q; }
    bool matches(const Body& b) const { return x==b.position && q==b.orientation; }
};
struct Motion {
    Vec3 x{},r{};
    void add(Vec3 dx,Vec3 dr) {x+=dx;r+=dr;}
    double path(double radius) const {return length(x)+radius*length(r);}
};
using Bodies=std::vector<Body>;
using Moves=std::vector<Motion>;
struct Anchor {
    unsigned a{},b{};
    Contact c;
    double offset{};
    Vec3 ra{},rb{};
    double update(const Bodies& bodies) {
        const auto& l=bodies[a];const auto& h=bodies[b];
        ra=rotate(l.orientation,c.local_a-l.local_com);
        rb=rotate(h.orientation,c.local_b-h.local_com);
        c.separation=offset+dot(l.position-h.position+ra-rb,c.normal);
        return c.separation;
    }
    void apply(const Bodies& bodies,Moves& motion,double lambda) const {
        const Vec3 j=c.normal*lambda;
        const auto& l=bodies[a];const auto& h=bodies[b];
        if(a)motion[a].add(j*l.inv_mass,l.worldInverseInertia()*cross(ra,j));
        motion[b].add(-j*h.inv_mass,-(h.worldInverseInertia()*cross(rb,j)));
    }
    double change(const Moves& d) const {
        return dot(c.normal,d[a].x-d[b].x)+dot(cross(ra,c.normal),d[a].r)
               -dot(cross(rb,c.normal),d[b].r);
    }
};
struct Stats {
    double lift{},work{},residual{},scalar{},row{},sweep{},envelope{},motion{};
};
struct Sample {
    WorldConfig cfg;
    Bodies body;
    std::vector<Anchor> rows;
    std::vector<double> radius,path,budget;
    std::vector<std::array<Pose,2>> expected;

    Sample(const Bodies& fixture,unsigned n,unsigned count)
        :body(fixture.begin(),fixture.begin()+n+1),rows(count),radius(n+1),path(n+1),
         budget(n+1),expected(n+1) {
        cfg.friction=.7;
        check(cfg.position_iterations==2 && cfg.position_relaxation==.25 &&
              cfg.penetration_slop_m==.0015 && cfg.gravity==Vec3{0,-9.81,0},"config");
        for(unsigned i=1;i<=n;++i) {
            double mass;
            std::cin>>mass>>radius[i]>>path[i]>>budget[i];
            auto& b=body[i];
            const auto bounds=b.shape->localBounds();
            check(b.mass==mass && radius[i]==length(max(abs(bounds.min-b.local_com),
                                                         abs(bounds.max-b.local_com))),"fixture");
            b.angular_velocity=vectorIn();
            Pose p;p.read();p.set(b);
            for(auto& q:expected[i])q.read();
        }
        for(auto& c:rows) {
            std::cin>>c.a>>c.b>>c.offset;
            check(c.a+1==c.b && c.b<=n,"support links");
            c.c.local_a=vectorIn();
            c.c.local_b=vectorIn();
            c.c.normal=vectorIn();
        }
    }

    Stats project(Bodies& bodies,bool joint,unsigned phase) {
        Stats stats;
        Moves delta(bodies.size());
        for(auto& r:rows)r.update(bodies);
        if(!joint) {
            for(const auto& r:rows) {
                const unsigned a=r.a,b=r.b;
                const auto d=Cycle5PositionTestAccess::native(bodies[a],bodies[b],r.c,
                    delta[a].x,delta[b].x,delta[a].r,delta[b].r,radius[a],radius[b],cfg);
                if(!d.active)continue;
                if(!a)stats.lift+=9.81*bodies[b].mass*d.translation_b.y;
                else delta[a].add(d.translation_a,d.rotation_a);
                delta[b].add(d.translation_b,d.rotation_b);
            }
        } else {
            // Send the exact J P J^T columns and requirements. The only
            // response is a vector of nonnegative position multipliers.
            std::vector<double> target,diagonal;
            std::cout<<"K "<<rows.size();
            for(const auto& r:rows) {
                const double e=-r.c.separation-cfg.penetration_slop_m;
                target.push_back(e>0?std::min(cfg.max_position_correction_m,cfg.position_relaxation*e):e);
                std::cout<<' '<<target.back();
            }
            for(const auto& r:rows) {
                Moves unit(bodies.size());
                r.apply(bodies,unit,1);
                diagonal.push_back(r.change(unit));
                for(const auto& s:rows)std::cout<<' '<<s.change(unit);
            }
            std::cout<<std::endl;
            std::vector<double> x(rows.size());
            for(unsigned k=0;k<rows.size();++k) {
                const auto& r=rows[k];
                std::cin>>x[k];
                check(std::isfinite(x[k]) && x[k]>=0,"negative multiplier");
                Moves d(bodies.size());
                r.apply(bodies,d,x[k]);
                stats.scalar=std::max(stats.scalar,diagonal[k]*x[k]);
                for(unsigned i:{r.a,r.b})stats.row=std::max(stats.row,d[i].path(radius[i]));
                if(!r.a)stats.lift+=9.81*bodies[r.b].mass*d[r.b].x.y;
                r.apply(bodies,delta,x[k]);
            }
            for(unsigned i=0;i<rows.size();++i) {
                const double gap=rows[i].change(delta)-target[i];
                stats.residual=std::max(stats.residual,x[i]>0?std::abs(gap):-gap);
            }
            check(stats.residual<=1e-12 && stats.scalar<=cfg.max_position_correction_m &&
                  stats.row<=cfg.max_position_surface_motion_m,"complementarity or row cap");
        }
        for(unsigned i=1;i<bodies.size();++i) {
            auto& b=bodies[i];
            const auto& d=delta[i];
            const auto spin=[&]() {
                const Mat3 r=rotationMatrix(b.orientation);
                return .5*dot(b.angular_velocity,(r*b.inertia_local*transpose(r))*b.angular_velocity);
            };
            const double initial=spin();
            stats.sweep=std::max(stats.sweep,d.path(radius[i]));
            if(joint) {
                path[i]+=d.path(radius[i]);
                stats.envelope=std::max(stats.envelope,path[i]/budget[i]);
                stats.motion=std::max(stats.motion,path[i]/b.map.voxelSize());
            }
            if(lengthSquared(d.x)||lengthSquared(d.r)) {
                b.position+=d.x;
                b.orientation=integrateRotation(b.orientation,d.r);
            }
            stats.work+=9.81*b.mass*d.x.y+spin()-initial;
            check(finiteBody(b) && (joint || expected[i][phase].matches(b)),"native sweep replay");
        }
        check(stats.sweep<=cfg.max_position_surface_motion_m && stats.envelope<=1 &&
              stats.motion<=cfg.max_motion_voxels_per_substep,"body motion cap");
        return stats;
    }

    // Measurements only, after both alternatives have finished both sweeps.
    void inspect(const Bodies& bodies) const {
        std::map<std::pair<unsigned,unsigned>,double> depths;
        for(auto r:rows) {
            auto& d=depths[{r.a,r.b}];
            d=std::max(d,-r.update(bodies));
        }
        using namespace overlap_oracle_detail;
        std::vector<Frame> frames(1);
        for(unsigned i=1;i<bodies.size();++i)frames.push_back(frame(bodies[i]));
        for(unsigned j=1;j<bodies.size();++j)for(unsigned i=0;i<j;++i) {
            double peak=0;
            if(i==0) {
                auto ground=observeGround(bodies[j],bodies[0]);
                check(!ground.below_floor_inside_footprint,"floor crossing");
                peak=ground.penetration;
            } else if(frames[i].bounds.overlaps(frames[j].bounds)) {
                const auto& a=frames[i];const auto& b=frames[j];
                const double h=a.body->map.voxelSize(),k=b.body->map.voxelSize();
                const PairAxes axes(a.axes,h,b.axes,k);
                for(const auto p:a.occupied) {
                    const auto x=a.grid.apply({(p.x+.5)*h,(p.y+.5)*h,(p.z+.5)*h});
                    for(const auto q:b.occupied) {
                        const auto y=b.grid.apply({(q.x+.5)*k,(q.y+.5)*k,(q.z+.5)*k});
                        const auto overlap=axes.overlap(y-x);
                        if(overlap)peak=std::max(peak,*overlap);
                    }
                }
            }
            std::cout<<' '<<peak<<' '<<depths[{i,j}];
        }
    }

    void run() {
        std::array<Bodies,2> native,joint;
        std::array<Stats,2> original,test;
        for(unsigned k=0;k<2;++k) {
            native[k]=k?native[0]:body;
            joint[k]=k?joint[0]:body;
            original[k]=project(native[k],false,k);
            test[k]=project(joint[k],true,k);
        }
        for(unsigned k=0;k<2;++k) {
            const auto& a=original[k];const auto& b=test[k];
            std::cout<<"A "<<a.lift<<' '<<b.lift<<' '<<a.work<<' '<<b.work<<' '<<b.residual
                     <<' '<<b.scalar<<' '<<b.row<<' '<<b.sweep<<' '<<b.envelope<<' '<<b.motion;
            inspect(native[k]);inspect(joint[k]);
            std::cout<<std::endl;
        }
    }
};
}

int main() try {
    std::cin.exceptions(std::ios::badbit|std::ios::failbit);
    std::cout<<std::setprecision(17);
    Rng rng{0x564f5849U};
    World fixture;
    fixture.addStaticPlane();
    for(int i=0;i<=204;++i) {
        std::size_t voxels=0;
        BrickMap map=chunk(i,rng,voxels);
        for(int j=0;j<3;++j)(void)rng.signedUnit();
        if(i%36==24)fixture.addBody(std::move(map),{});
    }
    unsigned count;
    std::cin>>count;
    for(unsigned s=0;s<count;++s) {
        unsigned n,m;
        std::cin>>n>>m;
        check((n==5 || n==6) && (m==4*n || m==0),"sample size");
        Sample(fixture.bodies(),n,m).run();
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 2;
}
