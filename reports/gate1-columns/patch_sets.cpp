// Detached algebra. One frozen stock input per case, no World::step, no
// collision query, no cache writeback and no feedback to a discovery.
#define main gate1_benchmark_original_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include "patch_math.hpp" // generated stock expressions, not an engine option
#include <map>

namespace {
using Access=voxics::Cycle5PositionTestAccess;
using Row=Access::Constraint;
using Prior=Access::CachedContact;
using Feature=std::uint64_t;

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
Vec3 vec() {
    Vec3 x; std::cin>>x.x>>x.y>>x.z; return x;
}
struct State {
    Vec3 p,v,w;
    Quat q;
    void read() {p=vec(); v=vec(); w=vec(); std::cin>>q.w>>q.x>>q.y>>q.z;}
    void set(Body& b) const {b.position=p; b.linear_velocity=v; b.angular_velocity=w; b.orientation=q;}
    bool same(const Body& b) const {
        return b.position==p && b.linear_velocity==v && b.angular_velocity==w && b.orientation==q;
    }
};

struct Frozen {
    World world;
    std::vector<Body>& bodies;
    unsigned substep{},lo{},hi{};
    std::vector<std::array<State,5>> states;
    std::vector<double> radii,budget;
    std::vector<Row> base;
    std::vector<Prior> history;
    std::map<Access::ContactKey,std::pair<Vec3,double>> expected;
    std::map<Feature,Contact> candidates;
    Access::ContactKey key{};

    explicit Frozen(WorldConfig cfg):world(cfg),bodies(Access::values(world)) {
        unsigned n,count,previous,candidate_count;
        std::cin>>n>>lo>>hi>>substep>>count>>previous>>candidate_count;
        check(n<=10 && lo && lo<hi && hi<=n && substep>0 && substep<4,"input");
        std::vector<unsigned> ids(n+1);
        for(unsigned i=1;i<=n;++i)std::cin>>ids[i];
        world.addStaticPlane();
        Rng rng{0x564f5849U};
        for(int i=0;i<216;++i) {
            std::size_t cells=0;
            BrickMap b=chunk(i,rng,cells);
            for(int j=0;j<3;++j)(void)rng.signedUnit();
            if(bodies.size()<=n && ids[bodies.size()]==unsigned(i+1))world.addBody(std::move(b),{});
        }
        check(bodies.size()==n+1,"body IDs");
        key={lo,hi,bodies[lo].map.revision(),bodies[hi].map.revision(),0,ContactKind::QuantizedSdf};
        states.resize(n+1); radii.resize(n+1); budget.resize(n+1);
        for(unsigned i=1;i<=n;++i) {
            double mass;
            std::cin>>mass>>radii[i]>>budget[i];
            const auto& b=bodies[i];
            const auto box=b.shape->localBounds();
            check(mass==b.mass && radii[i]==length(max(abs(box.min-b.local_com),abs(box.max-b.local_com))),
                  "fixture mass or radius");
            for(auto& state:states[i])state.read(); // G V I P Q
        }
        for(unsigned j=0;j<count;++j) {
            unsigned a,b;
            Row r;
            auto& c=r.contact;
            std::cin>>a>>b>>c.feature_id;
            c.normal=vec(); r.tangent=vec();
            std::cin>>r.normal_impulse>>r.restitution_target>>c.separation>>r.separation_offset;
            c.local_a=vec(); c.local_b=vec();
            Vec3 tangent=vec(); double lambda; std::cin>>lambda;
            c.kind=a?ContactKind::QuantizedSdf:ContactKind::InfinitePlane;
            r.key={a,b,bodies.at(a).map.revision(),bodies.at(b).map.revision(),c.feature_id,c.kind};
            check(expected.emplace(r.key,std::make_pair(tangent,lambda)).second,"duplicate native ID");
            if(a!=lo || b!=hi)base.push_back(r);
        }
        for(unsigned i=0;i<previous;++i) {
            Prior p; p.key=key;
            std::cin>>p.key.feature;
            auto& c=p.impulse;
            c.normal=vec(); c.tangent=vec(); std::cin>>c.normal_impulse;
            c.local_a=vec(); c.local_b=vec();
            history.push_back(p);
        }
        for(unsigned i=0;i<candidate_count;++i) {
            Contact c;
            std::cin>>c.feature_id>>c.separation;
            c.local_a=vec(); c.local_b=vec(); c.normal=vec();
            check(candidates.emplace(c.feature_id,c).second,"duplicate candidate ID");
        }
    }

    void verify(unsigned phase) const {
        for(unsigned i=1;i<bodies.size();++i)
            check(states[i][phase].same(bodies[i]),"stock pose/velocity mismatch");
    }
    void trial(bool stock) {
        const auto& cfg=world.config();
        const double h=cfg.fixed_dt/cfg.substeps;
        const std::size_t n=bodies.size();
        for(unsigned i=1;i<n;++i)states[i][0].set(bodies[i]);
        auto rows=base;
        unsigned count;
        std::cin>>count;
        check(count>0 && count<=4,"patch cap");
        ContactManifold selected;
        for(unsigned i=0;i<count;++i) {
            Feature id; std::cin>>id;
            selected.contacts[selected.count++]=candidates.at(id);
        }
        Access::trial(world,rows,selected,key,history,substep);
        if(stock) {
            check(rows.size()==expected.size(),"native count");
            for(const auto& r:rows)check(expected.at(r.key)==std::make_pair(r.tangent,r.normal_impulse),
                                         "native impulse mismatch");
            verify(1);
        }
        std::vector<double> travel(n);
        for(unsigned i=1;i<n;++i) {
            auto& b=bodies[i];
            const Vec3 translation=b.linear_velocity*h;
            travel[i]=length(translation)+radii[i]*length(b.angular_velocity*h);
            b.position+=translation;
            const auto r=rotationMatrix(b.orientation);
            const auto l=(r*b.inertia_local*transpose(r))*b.angular_velocity;
            b.orientation=integrateOrientation(b.orientation,b.angular_velocity,h);
            b.angular_velocity=b.worldInverseInertia()*l;
        }
        if(stock)verify(2);
        unsigned direct=0;
        double max_surface=0;
        for(unsigned iteration=0;iteration<cfg.position_iterations;++iteration) {
            std::vector<Vec3> dx(n),dw(n);
            for(auto& row:rows) {
                const auto i=row.key.a,j=row.key.b;
                const auto& a=bodies[i]; const auto& b=bodies[j];
                auto& c=row.contact;
                const auto ra=rotate(a.orientation,c.local_a-a.local_com);
                const auto rb=rotate(b.orientation,c.local_b-b.local_com);
                c.separation=row.separation_offset+dot(a.position-b.position+ra-rb,c.normal);
                const auto d=Access::project(a,b,c,dx[i],dx[j],dw[i],dw[j],radii[i],radii[j],cfg);
                if(!d.active)continue;
                if(i==lo && j==hi)++direct;
                dx[i]+=d.translation_a; dw[i]+=d.rotation_a;
                dx[j]+=d.translation_b; dw[j]+=d.rotation_b;
            }
            for(unsigned i=1;i<n;++i) {
                const double surface=length(dx[i])+radii[i]*length(dw[i]);
                max_surface=std::max(max_surface,surface);
                check(surface<=cfg.max_position_surface_motion_m,"island scaling needed");
                if(surface==0)continue;
                travel[i]+=surface;
                auto& b=bodies[i];
                b.position+=dx[i]; b.orientation=integrateRotation(b.orientation,dw[i]);
            }
            if(stock)verify(3+iteration);
        }
        double max_ratio=0;
        for(unsigned i=1;i<n;++i) {
            check(finite(bodies[i].position) && finite(bodies[i].orientation)
                  && finite(bodies[i].linear_velocity) && finite(bodies[i].angular_velocity)
                  && travel[i]<=cfg.max_motion_voxels_per_substep*bodies[i].map.voxelSize(),
                  "nonfinite or excessive motion");
            max_ratio=std::max(max_ratio,travel[i]/budget[i]);
        }
        const auto sat=validateDynamicOverlap(world); // Only after all algebra, never read by the solve.
        std::cout<<sat.max_overlap<<' '<<sat.max_overlap_body_a<<' '<<sat.max_overlap_body_b
                 <<' '<<max_surface<<' '<<max_ratio<<' '<<direct;
        for(const auto i:{lo,hi}) {
            const auto& b=bodies[i];
            const auto q=b.orientation;
            for(const auto v:{b.position,b.linear_velocity,b.angular_velocity})
                std::cout<<' '<<v.x<<' '<<v.y<<' '<<v.z;
            std::cout<<' '<<q.w<<' '<<q.x<<' '<<q.y<<' '<<q.z;
        }
        std::cout<<'\n';
    }
};
}

int main() try {
    std::ios::sync_with_stdio(false);
    std::cin.exceptions(std::ios::badbit|std::ios::failbit);
    std::cout<<std::setprecision(17);
    WorldConfig cfg; cfg.friction=.7;
    check(cfg.substeps==4 && cfg.velocity_iterations==4 && cfg.position_iterations==2,"settings");
    Frozen input(cfg);
    unsigned count; std::cin>>count;
    check(count && count<1000000,"missing or excessive trial count");
    for(unsigned i=0;i<count;++i)input.trial(!i);
    return std::cout.flush()?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n'; return 1;
}
