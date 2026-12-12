// Detached serial discovery bookends. Every input comes from R4B, no World
// steps or fresh geometry queries. The recorded manifold is a test double.
#include "decoder.hpp"
#include <limits>
#include <tuple>
namespace {
using CacheMatches=Access::CacheMatches;
using CacheMiss=Access::CacheMiss;
struct CachedContact { ContactKey key; CachedImpulse impulse; };
#include "front_core.hpp"

struct Request {
    Call call;
    ContactManifold manifold;
    Request(std::ifstream& in,std::size_t& index):call(in,index) {
        manifold.count=call.n;
        for(unsigned i=0;i<call.n;++i)manifold.contacts[i]=decode(call.reduced[i]);
    }
};
bool matches(const Request& r,Link pair,Transform a,Transform b,double discovery,
             double priority,const ManifoldHistory& history) {
    const auto& c=r.call;
    if(c.a!=pair.a || c.b!=pair.b || encode(c.ta)!=encode(a) || encode(c.tb)!=encode(b)
       || bits(c.margin)!=bits(discovery) || bits(c.priority)!=bits(priority)
       || bits(c.history.match_distance_m)!=bits(history.match_distance_m)
       || c.history.previous.count!=history.previous.count)return false;
    for(unsigned j=0;j<history.previous.count;++j)
        if(encode(c.history.previous.contacts[j])!=encode(history.previous.contacts[j]))return false;
    return true;
}

struct Clocks {
    std::array<Word,5> ns{};
    Clock::time_point start;
    void mark(unsigned j) {
        auto end=Clock::now();
        ns[j]+=std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count();
        start=end;
    }
};
struct Model {
    std::array<Aabb,bodies> bounds_by_id;
    std::vector<double> discovery_travel=std::vector<double>(bodies);
    std::vector<double> discovery_penetration=std::vector<double>(bodies);
    std::vector<Link> links_;
#ifdef PRP_VECTOR_QUERIED
    std::vector<Link> queried_pairs;
#else
    std::set<Link> queried_pairs;
#endif
    StepMetrics metrics;
    Clocks clocks;
    explicit Model(Frame& f) {
        Rng rng{0x564f5849U};
        std::size_t total=0;
        for(unsigned i=1;i<bodies;++i) {
            auto& b=f.bodies[i];
            std::size_t n;
            b.map=chunk(i-1,rng,n);total+=n;
            for(unsigned j=0;j<3;++j)(void)rng.signedUnit();
            demand(b.map.revision()==f.revision[i]&&b.map.voxelSize()==f.size[i],"chunk mismatch");
            for(IVec3 p:b.map.surfaceVoxels()) {
                const auto h=b.map.voxelSize();
                const Vec3 lo{p.x*h,p.y*h,p.z*h};
                bounds_by_id[i].include(lo);
                bounds_by_id[i].include(lo+Vec3{h,h,h});
            }
            const auto& bb=bounds_by_id[i];
            demand(length(max(abs(bb.min-b.local_com),abs(bb.max-b.local_com)))==f.radii[i],"radius");
        }
        demand(total==23368,"wrong voxel count");
    }
    void start(const Frame& f) {
        links_.clear();
        for(const auto& [k,v]:f.cache) {
            (void)v;
            Link l{k.a,k.b};
            if(links_.empty() || links_.back()!=l)links_.push_back(l);
        }
        metrics={};clocks={};
    }

    template<bool Check>
    void run(Frame& f,unsigned substep,std::span<const Request> calls,const Final& pre) {
        const auto& solved_impulses=f.cache;
        auto& bodies_=f.bodies;
        const auto& config_=f.cfg;
        const auto h=f.h,dt=h*4;
        const auto count=bodies;
        const auto& radii=f.radii;
        #include "front_work.hpp"
        clocks.start=Clock::now();
        auto result=discover(substep);
        clocks.mark(4);
        demand(std::equal(queried_pairs.begin(),queried_pairs.end(),f.queried.begin(),f.queried.end()),"query pairs");
        demand(!metrics.contact_wake_events && discovery_travel==f.travel,"travel or wake mismatch");
        f.rows=std::move(result);
        Final actual;
        f.encodeState(actual);
        demand(actual.compare(pre)==0,"hydrated state mismatch");
    }
    void report(unsigned tick)const {
        const auto& m=metrics;
        std::cout<<tick<<' '<<m.narrowphase_pair_calls<<' '<<m.total_contact_rows
            <<' '<<m.discarded_sleeping_contact_rows<<' '<<m.warm_hits
            <<' '<<m.warm_exact_hits<<' '<<m.warm_geometric_hits<<' '<<m.warm_dynamic_hits
            <<' '<<m.warm_optimized_hits<<' '<<m.warm_positive_impulse_hits
            <<' '<<m.warm_cold_no_pair<<' '<<m.warm_cold_revision<<' '<<m.warm_cold_separated
            <<' '<<m.warm_cold_kind<<' '<<m.warm_cold_normal<<' '<<m.warm_cold_anchor
            <<' '<<m.warm_cold_conflict<<' '<<bits(m.warm_normal_impulse_sum)
            <<' '<<bits(m.warm_max_anchor_displacement_m);
        for(auto v:clocks.ns)std::cout<<' '<<v;
        std::cout<<'\n';
    }
};

template<bool Check>
void run(const char* post,const char* calls,std::string_view fault) {
    std::ifstream in(post,std::ios::binary),input(calls,std::ios::binary);
    in.exceptions(std::ios::badbit|std::ios::failbit);
    input.exceptions(std::ios::badbit|std::ios::failbit);
    Frame f(in,1);
    Model model(f);
    std::size_t cursor=0,pairs=0;
    bool applied=false;
    std::vector<Request> group;
    for(unsigned i=0;i<1440;++i) {
        Packet request;load(in,request);
        Final pre,after;
        for(auto& p:pre.p)load(in,p);
        for(auto& p:after.p)load(in,p);
        f.readInput(i,request,pre);
        if(i%4==0)model.start(f);
        group.clear();
        for(const auto l:f.queried) {
            auto& c=group.emplace_back(input,cursor);
            demand(c.call.tick==i/4+1 && c.call.sub==i%4 && l==Link{c.call.a,c.call.b},"wrong sequence");
            if(!applied && fault=="hint" && c.call.history.previous.count) {
                c.call.history.previous.contacts[0].feature_id^=1;applied=true;
            }
            if(!applied && fault=="margin") {
                c.call.margin=value(bits(c.call.margin)^1);applied=true;
            }
            if(!applied && fault=="transform") {
                c.call.ta.position.z=value(bits(c.call.ta.position.z)^1);applied=true;
            }
            if(!applied && fault=="duplicate" && c.manifold.count>=2) {
                c.manifold.contacts[1].feature_id=c.manifold.contacts[0].feature_id;
                c.manifold.contacts[1].kind=c.manifold.contacts[0].kind;
                applied=true;
            }
            if(!applied && fault=="row" && !pre.p[rows].x.empty()) {
                pre.p[rows].x.back()^=1;applied=true;
            }
            ++pairs;
        }
        model.run<Check>(f,i%4,group,pre);
        if(i%4==3)model.report(i/4+1);
    }
    demand(!applied && fault.empty(),"missed mutation");
    demand(input.peek()==EOF && in.peek()==EOF && pairs==63861,"incomplete or extra calls");
}
}
int main(int argc,char** argv)try {
    demand(argc==4||argc==5,"post.bin calls.bin verify|timed [fault]");
    if(std::string_view(argv[3])=="verify")run<true>(argv[1],argv[2],argc==5?argv[4]:"");
    else {demand(argc==4&&std::string_view(argv[3])=="timed","invalid mode");run<false>(argv[1],argv[2],"");}
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
