// Frozen-sweep observer. No World steps, contact discovery or writeback.
// The Python driver supplies original poses, retained rows and pose increments.
#define main gate1_benchmark_original_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include <bit>
#include <map>

namespace voxics {
struct Cycle5PositionTestAccess {
    static auto project(const Body& plane,const Body& body,const Contact& c,
                        Vec3 dx,Vec3 angle,double radius,const WorldConfig& cfg) {
        return World::projectPositionRow(plane,body,c,{},body.worldInverseInertia(),
                                        {},dx,{},angle,0,radius,cfg);
    }
};
}

namespace {
constexpr Vec3 up{0,1,0};
constexpr double eps=1e-12; // Algebra/observation check only. Not added to slop.
void check(bool ok,const char* error) {
    if(!ok)throw std::runtime_error(error);
}
Vec3 readVec() {
    Vec3 v;
    std::cin>>v.x>>v.y>>v.z;
    return v;
}
Quat readQuat() {
    Quat q;
    std::cin>>q.w>>q.x>>q.y>>q.z;
    return q;
}
bool exact(Vec3 x,Vec3 y) {
    for(unsigned i=0;i<3;++i)
        if(std::bit_cast<std::uint64_t>(x[i])!=std::bit_cast<std::uint64_t>(y[i]))return false;
    return true;
}
struct Shift {
    Vec3 dx{},angle{};
    void add(Vec3 x,Vec3 a) {dx+=x;angle+=a;}
    void apply(Body& b) const {
        if(!lengthSquared(dx) && !lengthSquared(angle))return;
        b.position+=dx;
        b.orientation=integrateRotation(b.orientation,angle);
    }
    double surface(double radius) const {return length(dx)+radius*length(angle);}
};
struct Patch {
    unsigned count{};
    std::array<Contact,4> rows;
    std::array<Vec3,4> angular;
    double target[4]{},response[4][4]{};
    // Any nonnegative solution must spend at least this sum of multipliers.
    double bound{};
    void prepare(const Body& body,const WorldConfig& cfg) {
        const Mat3 inv=body.worldInverseInertia();
        for(unsigned i=0;i<count;++i) {
            const auto& c=rows[i];
            angular[i]=cross(rotate(body.orientation,c.local_b-body.local_com),up);
            const double excess=-c.separation-cfg.penetration_slop_m;
            // Close the original relaxed fraction; a slack row may consume
            // slack, but not cross slop. No new candidate or geometry sample.
            target[i]=excess<=0?excess:std::min(cfg.max_position_correction_m,
                                                cfg.position_relaxation*excess);
        }
        for(unsigned i=0;i<count;++i) {
            double best=0;
            for(unsigned j=0;j<count;++j) {
                response[i][j]=body.inv_mass+dot(angular[i],inv*angular[j]);
                best=std::max(best,response[i][j]);
            }
            bound=std::max(bound,target[i]/best);
        }
    }
    Shift block(const Body& b,double radius,const WorldConfig& cfg) const {
        // Floor Jacobians span one translation and two rotations. Enumerate
        // independent active sets (at most three) and certify all four rows.
        const auto inv=b.worldInverseInertia();
        for(unsigned mask=0;mask<(1u<<count);++mask) {
            const int n=std::popcount(mask);
            if(n>3)continue;
            int index[3]{},used=0;
            for(unsigned i=0;i<count;++i)if(mask&(1u<<i))index[used++]=i;
            Mat3 matrix=Mat3::identity();
            Vec3 rhs;
            for(int i=0;i<n;++i) {
                rhs[i]=target[index[i]];
                for(int j=0;j<n;++j)matrix(i,j)=response[index[i]][index[j]];
            }
            if(std::abs(determinant(matrix))<1e-18)continue;
            const Vec3 lambda=inverse(matrix)*rhs;
            if(!finite(lambda)||lambda.x<0||lambda.y<0||lambda.z<0)continue;
            Shift total;
            for(int j=0;j<n;++j) {
                const Shift d{up*(b.inv_mass*lambda[j]),(inv*angular[index[j]])*lambda[j]};
                check(d.surface(radius)<=cfg.max_position_surface_motion_m &&
                      response[index[j]][index[j]]*lambda[j]<=cfg.max_position_correction_m,
                      "counterfactual row cap");
                total.add(d.dx,d.angle);
            }
            bool ok=true;
            for(unsigned i=0;i<count;++i) {
                const double gap=total.dx.y+dot(angular[i],total.angle)-target[i];
                if(gap < -eps || ((mask&(1u<<i)) && std::abs(gap)>eps))ok=false;
            }
            if(!ok)continue;
            check(total.surface(radius)<=cfg.max_position_surface_motion_m,"counterfactual sweep cap");
            return total;
        }
        throw std::runtime_error("no certified unilateral patch");
    }
};
struct Projection {
    Shift total;
    std::vector<Shift> active;
    double peak{},active_min{std::numeric_limits<double>::infinity()};
    unsigned violations{};
};
Projection sequential(const Body& plane,const Body& b,const Patch& patch,double radius,
                      const WorldConfig& cfg) {
    Projection p;
    for(unsigned i=0;i<patch.count;++i) {
        const auto& row=patch.rows[i];
        p.peak=std::max(p.peak,-row.separation);
        p.violations+=-row.separation>cfg.penetration_slop_m;
        const auto d=Cycle5PositionTestAccess::project(plane,b,row,p.total.dx,p.total.angle,radius,cfg);
        if(!d.active)continue;
        p.active_min=std::min(p.active_min,-row.separation);
        p.active.push_back({d.translation_b,d.rotation_b});
        p.total.add(d.translation_b,d.rotation_b);
    }
    return p;
}
// Positive arithmetic control, never added to any saved fixture. Repeating an
// identical constraint twice sequentially removes 1-(1-.25)^2 of the excess.
void control(const Body& plane,const Body& b,const WorldConfig& cfg) {
    Patch patch;
    patch.count=2;
    for(auto& row:patch.rows) {
        row.local_b=b.local_com;
        row.normal=-up;
        row.separation=-.002;
    }
    patch.prepare(b,cfg);
    const auto native=sequential(plane,b,patch,1,cfg);
    const auto block=patch.block(b,1,cfg);
    check(native.active.size()==2 && std::abs(native.total.dx.y-.00021875)<eps &&
          std::abs(block.dx.y-.000125)<eps,"duplicate control");
}
}

int main() try {
    std::cin.exceptions(std::ios::badbit|std::ios::failbit);
    WorldConfig cfg;
    cfg.friction=.7;
    check(cfg.penetration_slop_m==.0015 && cfg.position_relaxation==.25 &&
          cfg.position_iterations==2 && cfg.gravity==Vec3{0,-9.81,0},"position settings");
    // Generate only the original bottom member, consuming all preceding RNG draws.
    Rng rng{0x564f5849U};
    World fixture(cfg);
    fixture.addStaticPlane();
    for(int i=0;i<25;++i) {
        std::size_t count=0;
        BrickMap map=chunk(i,rng,count);
        for(int j=0;j<3;++j)(void)rng.signedUnit();
        if(i==24)fixture.addBody(std::move(map),{});
    }
    const Body& plane=fixture.body(0);
    Body b=fixture.body(1);
    const Aabb bounds=b.shape->localBounds();
    const double radius=length(max(abs(bounds.min-b.local_com),abs(bounds.max-b.local_com)));
    std::map<std::uint64_t,Vec3> feature;
    for(const auto& s:b.shape->surfaceSamples())if(s.is_corner)
        check(feature.emplace(s.feature_id|(std::uint64_t{1}<<63),s.local_position).second,"feature collision");
    control(plane,b,cfg);
    // Independent floor observer: every corner of every occupied voxel, not
    // the retained witnesses. No result from this scan enters either solve.
    const auto depth=[&](const Body& body) {
        const auto grid=body.gridTransform();
        const auto dims=body.map.dimensions();
        const auto h=body.map.voxelSize();
        double d=0;
        for(int z=0;z<dims.z;++z)for(int y=0;y<dims.y;++y)for(int x=0;x<dims.x;++x)
            if(body.map.occupied(x,y,z))for(int k=0;k<8;++k) {
                const Vec3 corner{(x+(k&1))*h,(y+((k>>1)&1))*h,(z+(k>>2))*h};
                d=std::max(d,-grid.apply(corner).y);
            }
        return d;
    };
    unsigned samples;
    std::cin>>samples;
    std::cout<<std::setprecision(17)
        <<"floor_rows,violations,active,active_min,retained,before,native_floor,block_floor,committed,"
          "native_J,block_J,bound_J,translation_diff,rotation_diff,anchor_error\n";
    for(unsigned sample=0;sample<samples;++sample) {
        double mass,im;
        Mat3 inv;
        std::cin>>mass>>im;
        for(auto& x:inv.a)std::cin>>x;
        const Vec3 start=readVec();
        const Quat q0=readQuat();
        b.orientation=q0;
        check(mass==b.mass && im==b.inv_mass && inv==b.worldInverseInertia(),"fixture inertia");
        b.position=readVec();
        b.orientation=readQuat();
        const Vec3 end=readVec();
        const Quat q1=readQuat();
        Patch patch;
        std::cin>>patch.count;
        check(patch.count==0 || patch.count==4,"floor row coverage");
        double error=0;
        for(unsigned j=0;j<patch.count;++j) {
            auto& row=patch.rows[j];
            double separation;
            std::cin>>row.feature_id>>separation;
            const Vec3 ra=readVec(),rb=readVec();
            row.local_a=ra;
            row.local_b=feature.at(row.feature_id);
            row.normal=-up;
            check(exact(rotate(q0,row.local_b-b.local_com),rb),"discovery arm");
            const auto offset=separation-dot(plane.position-start+ra-rb,row.normal);
            const Vec3 arm=rotate(b.orientation,row.local_b-b.local_com);
            row.separation=offset+dot(plane.position-b.position+ra-arm,row.normal);
            error=std::max(error,std::abs(row.separation-b.gridTransform().apply(row.local_b).y));
        }
        patch.prepare(b,cfg);
        const auto seq=sequential(plane,b,patch,radius,cfg);
        const auto block=patch.block(b,radius,cfg);
        unsigned count;
        std::cin>>count;
        Shift combined;
        unsigned seen=0;
        for(unsigned i=0;i<count;++i) {
            bool floor;
            std::cin>>floor;
            const Vec3 x=readVec(),a=readVec();
            if(floor) {
                check(i==seen && seen<seq.active.size(),"floor first");
                auto& d=seq.active.at(seen++);
                check(exact(d.dx,x)&&exact(d.angle,a),"native floor increment");
            }
            combined.add(x,a);
        }
        check(seen==seq.active.size() && combined.surface(radius)<=cfg.max_position_surface_motion_m,
              "native total");
        const double before=depth(b);
        const Vec3 x0=b.position;
        const Quat pre=b.orientation;
        const auto after=[&](const Shift& d) {
            b.position=x0;
            b.orientation=pre;
            d.apply(b);
            return depth(b);
        };
        const double native=after(seq.total),projected=after(block),committed=after(combined);
        check(exact(b.position,end)&&b.orientation==q1,"full committed sweep");
        const double weight=b.mass*(-cfg.gravity.y);
        std::cout<<patch.count<<','<<seq.violations<<','<<seen<<','<<(seen?seq.active_min:0)
                 <<','<<seq.peak<<','<<before<<','<<native<<','<<projected<<','<<committed
                 <<','<<weight*seq.total.dx.y<<','<<weight*block.dx.y<<','<<weight*b.inv_mass*patch.bound
                 <<','<<length(seq.total.dx-block.dx)<<','<<length(seq.total.angle-block.angle)
                 <<','<<error<<'\n';
    }
    return std::cout.flush()?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 2;
}
