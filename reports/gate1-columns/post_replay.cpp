// Detached response controls. State is reloaded from the pristine tape
// before each substep. Never advances a World, discovers geometry or sleeps.
#include "post_tape.hpp"
#include "fused_rows.hpp"
#include <chrono>
#include <iostream>
#include <memory>
#include <numeric>
#include <sstream>

namespace voxics {
struct Cycle5PositionTestAccess {
    using Link=World::Link;
    using CachedImpulse=World::CachedImpulse;
    static auto project(const auto&... args) {return World::projectPositionRow(args...);}
};
} // namespace voxics

namespace {
using namespace prp_post;
using Access=Cycle5PositionTestAccess;
using Link=Access::Link;
using CachedImpulse=Access::CachedImpulse;
using ContactKey=prp_rows::Key;
using Row=prp_rows::Row;
using Constraint=Row;
using RowMap=std::map<ContactKey,CachedImpulse>;
using Clock=std::chrono::steady_clock;
using Pairs=std::set<std::pair<BodyId,BodyId>>;
using prp_rows::reaction;
using prp_rows::Reaction;
constexpr std::size_t bodies=217;

void load(std::ifstream& file,Packet& p) {
    const auto n=read<std::array<Word,1>>(file)[0];
    demand(n<=1024*1024,"oversize packet");
    p.x.resize(n);
    if(n)file.read(reinterpret_cast<char*>(p.x.data()),n*sizeof(Word));
}
struct Read {
    std::span<const Word> x;
    explicit Read(const Packet& p):x(p.x) {}
    Word word() {demand(!x.empty(),"truncated packet");auto k=x.front(); x=x.subspan(1); return k;}
    double d() {return value(word());}
    Vec3 v() {return {d(),d(),d()};}
    bool flag() {auto k=word();demand(k<=1,"invalid bit");return k;}
    std::pair<BodyId,BodyId> pair() {
        auto a=word(),b=word();
        demand(a<b && b<bodies,"invalid body pair");
        return {a,b};
    }
    template<class T> T a() {
        T t;
        demand(x.size()>=t.size(),"truncated tuple");
        std::copy_n(x.begin(),t.size(),t.begin());x=x.subspan(t.size());
        return t;
    }
    ContactKey key() {return prp_rows::decodeKey(a<prp_rows::KeyWords>(),bodies);}
    bool end()const {return x.empty();}
    void done()const {demand(end(),"unread packet data");}
};
void decodeMetric(Read& r,StepMetrics& m) {
    auto& b=m.blocks;
    b.impact_trials=r.word();b.impact_accepts=r.word();b.load_trials=r.word();b.load_accepts=r.word();
    b.capacity=r.word();b.invalid=r.word();b.exhausted=r.word();b.residual=r.word();b.seeded_rows=r.word();
    b.seeded_matches=r.word();b.linearizations=r.word();b.impact_stages=r.word();b.load_lines=r.word();
    m.position_anchor_updates=r.word();m.position_correction_count=r.word();m.position_body_updates=r.word();
    m.position_island_scale_events=r.word();m.min_position_island_scale=r.d();
    m.max_position_correction_m=r.d();m.max_position_virtual_surface_motion_m=r.d();
    m.max_position_surface_motion_m=r.d();m.max_position_rotation_rad=r.d();
    m.max_actual_motion_ratio=r.d();m.max_motion_ratio=r.d();m.ccd_budget_failures=r.word();
    m.max_discovery_envelope_ratio=r.d();m.discovery_envelope_exceedances=r.word();
    r.done();
}
struct Frame {
    WorldConfig cfg;
    double h{},half{};
    std::vector<Body> bodies=std::vector<Body>(::bodies);
    std::vector<Mat3> inertia=std::vector<Mat3>(::bodies);
    std::array<Word,::bodies> revision;
    std::array<double,::bodies> size;
    std::vector<double> radii,travel,actual,trans,rot,vt,vr;

    std::vector<bool> valid,exceeded;
    std::vector<Row> rows;
    RowMap cache;
    std::set<Link> queried;
    Pairs dynamic;
    StepMetrics m;
    std::vector<Vec3> disp,angle;
    std::vector<double> scale=std::vector<double>(::bodies,1);
    // Match World's vector-backed byte-accounting expression.
    static constexpr std::size_t count=::bodies;
    explicit Frame(std::ifstream& file,unsigned n)
        :radii(count),travel(count),actual(count),trans(count),rot(count),vt(count),vr(count),
         valid(count),exceeded(count),disp(count),angle(count) {
        cfg.narrowphase_threads=n;cfg.friction=.7;
        cfg.research_contact_blocks=cfg.research_load_horizon=true;
        Packet packet;load(file,packet);
        Read r(packet);h=r.d();half=r.d();
        demand(h==1./240. && half==.5*.05*.1,"unexpected step constants");
        for(unsigned i=0;i<count;++i) {
            auto& b=bodies[i];
            demand(r.word()==i && r.word()==(!i) && r.flag()==(!i),"wrong body layout");
            b.id=i;b.kind=i?BodyKind::Voxel:BodyKind::InfinitePlane;b.is_static=!i;
            revision[i]=r.word();size[i]=r.d();radii[i]=r.d();
            demand(!i || (size[i]==.1 && radii[i]>0),"shape scale changed");
            b.mass=r.d();b.inv_mass=r.d();b.local_com=r.v();
            b.inertia_local=prp_rows::decodeMat(r.a<prp_rows::Matrix>());
            b.inv_inertia_local=prp_rows::decodeMat(r.a<prp_rows::Matrix>());
        }
        r.done();
    }
    void readInput(unsigned i,const Packet& call,const Final& pre) {
        Read query(call);
        demand(query.word()==i/4+1 && query.word()==i%4,"bad tick order");
        queried.clear();
        while(!query.end()) {
            const auto [a,b]=query.pair();
            demand(queried.insert({a,b}).second,"duplicate query");
        }
        Read node(pre.p[endpoint]),path(pre.p[prp_post::path]),src(pre.p[prp_post::rows]);
        Read warm(pre.p[prp_post::cache]),pairs(pre.p[impulse]),stats(pre.p[physical]);
        m={};decodeMetric(stats,m);
        for(auto& b:bodies) {
            const auto tr=decode(node.a<Pose>());
            b.position=tr.position;b.orientation=tr.rotation;
            b.linear_velocity=node.v();b.angular_velocity=node.v();
            b.sleeping=node.flag();b.sleep_timer=node.d();
            const auto id=b.id;
            travel[id]=path.d();trans[id]=path.d();rot[id]=path.d();
            vt[id]=path.d();vr[id]=path.d();valid[id]=path.flag();
            actual[id]=path.d();exceeded[id]=path.flag();
            demand(!actual[id] && !exceeded[id],"motion not reset");
        }
        node.done();path.done();
        rows.clear();
        while(!src.end()) {
            Row r;r.key=src.key();r.contact=decode(src.a<Witness>());
            r.normal_impulse=src.d();r.tangent=src.v();r.disk=src.flag();
            r.restitution_target=src.d();r.slop=src.d();r.margin=src.d();
            r.separation_offset=src.d();r.matched=src.flag();
            demand(r.key.kind==r.contact.kind && r.key.feature==r.contact.feature_id &&
                   (rows.empty() || rows.back().key<r.key),"contact sequence");
            rows.push_back(r);
        }
        cache.clear();
        while(!warm.end()) {
            const auto k=warm.key();
            const CachedImpulse v{warm.v(),warm.v(),warm.d(),warm.v(),warm.v()};
            demand(cache.empty() || cache.rbegin()->first<k,"cache sequence");
            cache.emplace_hint(cache.end(),k,v);
        }
        dynamic.clear();
        while(!pairs.end())demand(dynamic.insert(pairs.pair()).second,"duplicate impulse");
    }
    void encodeState(Final& output)const {
        for(auto& p:output.p)p.x.clear();
        output.fill(bodies,rows,cache,dynamic,m,travel,trans,rot,vt,vr,valid,actual,exceeded);
    }
};
struct Timings {
    static constexpr unsigned stages=6;
    std::array<Word,stages> time{};
    Clock::time_point at;
    void start(){at=Clock::now();}
    void mark(unsigned i) {
        auto now=Clock::now();
        time[i]+=std::chrono::duration_cast<std::chrono::nanoseconds>(now-at).count();
        at=now;
    }
};

#include "post_generated.hpp"

void run(const char* tape,unsigned workers) {
    std::ifstream in(tape,std::ios::binary);
    in.exceptions(std::ios::badbit|std::ios::failbit);
    std::unique_ptr<DeterministicPairExecutor> executor;
    if(workers>1)executor=std::make_unique<DeterministicPairExecutor>(workers);
    Packet call;Final pre,post,got;
    Frame f(in,workers);
    unsigned challenge=0;
    std::size_t total=0;
    for(unsigned i=0;i<1440;++i) {
        load(in,call);
        for(auto& p:pre.p)load(in,p);
        for(auto& p:post.p)load(in,p);
        f.readInput(i,call,pre);
        f.encodeState(got);
        demand(!got.compare(pre),"decode round trip");
        const auto cache_count=f.cache.size();
        Timings clock;
        compute(f,i%4,executor,clock);
        f.encodeState(got);
        const auto failures=got.compare(post);
        if(failures)throw std::runtime_error("substep "+std::to_string(i)+" mismatch mask="+std::to_string(failures));
        for(unsigned j=0;j<groups;++j)if(!(challenge&(1u<<j)) && !got.p[j].x.empty()) {
            auto& a=got.p[j].x;
            auto& v=a[a.size()/2];v^=1;
            demand(got.compare(post)==(1u<<j),"missed one-bit error");
            v^=1;challenge|=1u<<j;
        }
        total+=f.rows.size();
        std::cout<<i/4+1<<' '<<i%4<<' '<<f.rows.size()<<' '<<cache_count<<' '<<f.cache.size()
                 <<' '<<f.queried.size()<<' '<<f.dynamic.size()<<' '<<f.m.position_correction_count
                 <<' '<<f.m.blocks.seeded_rows<<' '<<challenge;
        for(auto v:clock.time)std::cout<<' '<<v;
        std::cout<<'\n';
    }
    demand(in.peek()==std::char_traits<char>::eof() && total==231400 && challenge==63,"missing output");
}
} // namespace
int main(int argc,char** argv) try {
    demand(argc==3,"usage: run post.bin workers");
    auto n=std::stoul(argv[2]);demand(n==1 || n==2 || n==4 || n==8,"workers");
    run(argv[1],n);
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
