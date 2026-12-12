// Standalone, read-only observer. Build against the ordinary library, not a
// patched engine. Reuse the exact fixture generator (see reports/diagnose_floor.cpp).
#define main gate1_benchmark_original_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include <map>
#include <string_view>

namespace voxics {
// Existing test seam. These are last-substep cache aggregates, NOT summed
// impulses over a tick. StepMetrics supplies actual dynamic impulse pair counts.
struct Cycle5CacheTestAccess {
    static void emit(const World& world,const std::vector<BodyId>& ids) {
        std::map<std::pair<BodyId,BodyId>,std::array<double,5>> sums;
        for(const auto& [key,row]:world.cache_) {
            auto& v=sums[{ids.at(key.a),ids.at(key.b)}];
            ++v[0];
            v[1]+=row.normal_impulse;
            v[2]+=row.tangent.x; v[3]+=row.tangent.y; v[4]+=row.tangent.z;
        }
        for(const auto& [pair,v]:sums) {
            std::cout<<"C,"<<world.tick()<<','<<pair.first<<','<<pair.second;
            for(double value:v)std::cout<<','<<value;
            std::cout<<'\n';
        }
    }
};
}

namespace {
struct Selection {
    std::string_view name;
    int first,second,height,ticks;
    bool includes(int i) const {
        const int root=i%36+1;
        return i/36<height && (first==0 || root==first || root==second);
    }
};
constexpr Selection cases[]={
    {"stack",25,0,6,360}, {"peer",3,0,6,360}, {"five",25,0,5,360}, {"base",25,0,1,360},
    {"peak",23,29,5,34}, {"solo",29,0,5,34}, {"full",0,0,6,360}
};

void observe(const Selection& selection,unsigned threads,bool blocks=false,bool horizon=false) {
    WorldConfig config;
    config.friction=.7;
    config.narrowphase_threads=threads;
    config.research_contact_blocks=blocks;
    config.research_load_horizon=horizon;
    World world(config);
    world.addStaticPlane();
    Rng rng{0x564f5849U};
    std::vector<BodyId> ids{0};
    for(int i=0;i<216;++i) {
        // Do NOT skip RNG draws for omitted bodies or recenter the retained ones.
        std::size_t count=0;
        BrickMap map=chunk(i,rng,count);
        const int x=i%6,z=(i/6)%6,y=i/36;
        const Quat q=normalized(axisAngle({0,1,0},rng.signedUnit()*0.24)*
                                axisAngle({1,0,0},rng.signedUnit()*0.12)*
                                axisAngle({0,0,1},rng.signedUnit()*0.12));
        const Vec3 center{x*0.70+0.25,0.80+y*0.75,z*0.70+0.25};
        const Transform pose{center-rotate(q,{0.25,0.25,0.25}),q};
        if(!selection.includes(i))continue;
        if(world.addBody(std::move(map),pose)!=ids.size())throw std::runtime_error("unexpected body ID");
        ids.push_back(static_cast<BodyId>(i+1));
    }
    world.captureBaseline();
    std::vector<std::uint64_t> hashes{world.stateHash()};
    std::cout<<std::setprecision(17)<<"I,"<<hashes.front()<<'\n';
    for(int t=1;t<=selection.ticks;++t) {
        const auto m=world.step();
        if(blocks) {
            std::cout<<"R,"<<t;
            block_report::csv(std::cout,m.blocks);
            std::cout<<'\n';
        }
        hashes.push_back(world.stateHash());
        const auto sat=validateDynamicOverlap(world);
        std::cout<<"H,"<<t<<','<<hashes.back()<<','<<m.sleeping_bodies<<','<<m.dynamic_impulse_pairs
                 <<','<<m.contact_wake_events<<','<<m.total_contact_rows<<','<<m.warm_hits
                 <<','<<sat.max_overlap<<','<<(sat.max_overlap>0?ids.at(sat.max_overlap_body_a):0)
                 <<','<<(sat.max_overlap>0?ids.at(sat.max_overlap_body_b):0)<<'\n';
        for(const Body& b:world.bodies())if(!b.is_static) {
            const auto p=b.position,v=b.linear_velocity,w=b.angular_velocity;
            const auto q=b.orientation;
            std::cout<<"B,"<<t<<','<<ids.at(b.id)<<','<<b.sleep_timer<<','<<b.sleeping
                     <<','<<p.x<<','<<p.y<<','<<p.z<<','<<q.w<<','<<q.x<<','<<q.y<<','<<q.z
                     <<','<<v.x<<','<<v.y<<','<<v.z<<','<<w.x<<','<<w.y<<','<<w.z<<','<<b.mass<<'\n';
        }
        Cycle5CacheTestAccess::emit(world,ids);
    }
    // The optional full projection is a single forward read, not a timing loop.
    if(selection.name=="full")return;
    world.resetBaseline();
    if(world.stateHash()!=hashes.front())throw std::runtime_error("reset mismatch");
    for(std::size_t t=1;t<hashes.size();++t) {
        world.step();
        if(world.stateHash()!=hashes[t])throw std::runtime_error("replay mismatch at "+std::to_string(t));
    }
}
}

int main(int argc,char** argv) try {
    std::ios::sync_with_stdio(false);
    const bool horizon=argc==4 && std::string_view(argv[3])=="--research-load-horizon";
    const bool blocks=horizon || (argc==4 && std::string_view(argv[3])=="--research-contact-blocks");
    if((argc==3 || blocks) && (std::string_view(argv[2])=="1" || std::string_view(argv[2])=="4")) {
        for(const auto& test:cases)if(test.name==argv[1]) {
            observe(test,argv[2][0]-'0',blocks,horizon);
            return std::cout.flush()?0:1;
        }
    }
    std::cerr<<"usage: observe stack|peer|five|base|peak|solo|full 1|4 [--research-contact-blocks|--research-load-horizon]\n";
    return 2;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
