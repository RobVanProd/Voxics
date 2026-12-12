#include "../src/research/contact_dispatch.hpp"
#include "overlap_oracle.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <numeric>
#include <stdexcept>

namespace {
using namespace voxics;
void check(bool ok,const char* why) {if(!ok)throw std::runtime_error(why);}

// Deliberately different union direction from World. The dispatcher
// must follow physical links rather than increasing IDs or roots.
struct Graph {
    std::vector<std::size_t> parent;
    explicit Graph(std::size_t n):parent(n){std::iota(parent.begin(),parent.end(),0);}
    std::size_t root(std::size_t i) const {while(parent[i]!=i)i=parent[i];return i;}
    void join(std::size_t a,std::size_t b){parent[root(a)]=root(b);}
};
struct Key {
    BodyId a,b;
    std::uint64_t revision_a,revision_b,feature;
    ContactKind kind{ContactKind::QuantizedSdf};
    auto operator<=>(const Key&) const =default;
};
struct Row {
    Key key{};
    Contact contact{};
    Vec3 tangent{};
    double normal_impulse{},restitution_target{},margin{.005};
    bool matched{},disk{};
};
struct Previous {double normal_impulse;};
struct Setup {
    std::vector<Row> rows;
    std::map<Key,Previous> cache;
    std::vector<Body> bodies;
    std::vector<Mat3> inverse;
    WorldConfig cfg;
    static constexpr double h=1./240;
    Setup():bodies(14),inverse(14,Mat3::identity()) {
        cfg.friction=.7;
        for(unsigned i=0;i<bodies.size();++i) {
            auto& b=bodies[i];b.id=i;b.mass=b.inv_mass=1;b.inertia_local=Mat3::identity();
            b.linear_velocity=cfg.gravity*h;
        }
        auto& plane=bodies[6];plane.kind=BodyKind::InfinitePlane;plane.is_static=true;
        plane.inv_mass=0;inverse[6]={};plane.linear_velocity={};
        patch(0,4,-1,.001,0);bodies[4].linear_velocity.y-=1;
        cache[{0,4,1,2,99}]={.1};
        patch(1,2,1,0,.01);patch(2,6,1,0,.01);
        patch(3,5,-1,0,.01);patch(3,6,1,0,.01);
    }
    void patch(BodyId a,BodyId b,double sign,double gap,double load) {
        for(unsigned i=0;i<4;++i) {
            Row r;r.key={a,b,1,2,i};r.contact.normal={0,sign,0};
            r.contact.separation=gap;r.normal_impulse=load;r.matched=load>0;
            rows.push_back(r);
        }
    }
    ContactBlockMetrics run(DeterministicPairExecutor* executor=nullptr) {
        ContactBlockMetrics counters{};
        contact_dispatch::initialize<Graph>(rows,bodies,inverse,cache,cfg,h,executor,counters);
        return counters;
    }
};

void dispatch() {
    Setup reference;
    const auto m=reference.run();
    check(m.load_trials==2 && m.load_accepts==2 && m.impact_trials==1 && m.impact_accepts==1,
          "two reversed supports through one plane, one turnover");
    check(m.seeded_rows==20 && m.seeded_matches==16 && !m.parallel_batches,"warm provenance");
    double total=0;
    for(const auto& r:reference.rows) {
        check(r.disk==(r.key.a==0),"isotropic slip on wrong contact");
        if(r.disk)total+=r.normal_impulse;
    }
    check(std::abs(total-.38)<1e-8,"wrong gap response");
    DeterministicPairExecutor pool(4);
    Setup copy;
    check(copy.run(&pool).parallel_batches==1,"batch");
    for(unsigned i=0;i<copy.rows.size();++i) {
        const auto& a=reference.rows[i];const auto& b=copy.rows[i];
        check(a.disk==b.disk && a.normal_impulse==b.normal_impulse && a.tangent==b.tangent,"threaded discrepancy");
    }
    for(unsigned id=0;id<6;++id) {
        Setup x;
        if(id==0)x.cache.clear();
        if(id==1)x.rows[0].contact.separation=.006;
        if(id==2)x.rows[1].normal_impulse=.01;
        if(id==3)x.bodies[4].linear_velocity=x.bodies[0].linear_velocity;
        if(id==4){x.cache.clear();x.cache[{0,4,2,2,99}]={.1};}
        if(id==5)x.rows[3].contact.separation=0;
        const auto old=x.rows;
        const auto stats=x.run();
        check(!stats.impact_trials && stats.load_accepts==2,"turnover false positive");
        for(unsigned i=0;i<4;++i)check(!x.rows[i].disk && x.rows[i].normal_impulse==old[i].normal_impulse,
                                     "excluded pair changed");
    }
    Setup fast;fast.bodies[2].angular_velocity.z=1;
    check(fast.run().load_accepts==1,"rotating endpoint");
    Setup unloaded;for(unsigned i=4;i<8;++i)unloaded.rows[i].normal_impulse=0;
    check(unloaded.run().load_accepts==1,"unloaded link");
    Setup fork;fork.patch(5,7,1,0,.01);fork.patch(5,8,1,0,.01);
    check(fork.run().load_accepts==1,"fork");
    Setup huge;
    huge.patch(4,7,1,0,.01);
    for(unsigned i=7;i<13;++i)huge.patch(i,i+1,1,0,.01);
    const auto old=huge.rows;
    const auto large=huge.run();
    check(large.impact_trials==1 && !large.impact_accepts && large.capacity==1 && large.load_accepts==2,
          "oversized component was truncated");
    for(unsigned i=0;i<huge.rows.size();++i)if(i<4 || i>=20)
        check(!huge.rows[i].disk && huge.rows[i].normal_impulse==old[i].normal_impulse,"partial oversized write");
    Setup broken;broken.inverse[2](0,0)=0;
    const auto failure=broken.run();
    check(failure.invalid==1 && failure.load_accepts==1 && failure.impact_accepts==1,"rejection accounting");
    for(unsigned i=4;i<12;++i)check(broken.rows[i].normal_impulse==.01,"partial invalid write");
}

void linked() {
    WorldConfig cfg;
    check(!cfg.research_linked_rubble,"linked rubble default");
    cfg.research_contact_blocks=cfg.research_linked_rubble=true;
    bool invalid=false;
    try {(void)World(cfg);}catch(const std::invalid_argument&){invalid=true;}
    check(invalid,"orphaned linked-rubble policy");
    cfg.research_load_horizon=true;
    const auto active=World(cfg).stateHash();
    cfg.research_linked_rubble=false;
    check(active!=World(cfg).stateHash(),"missing linked-rubble hash");

    Setup x;
    x.rows.clear();x.cache.clear();
    x.bodies[4].linear_velocity=x.cfg.gravity*x.h;
    x.cfg.research_contact_blocks=x.cfg.research_load_horizon=true;
    for(unsigned i=0;i<6;++i) {
        const double load=(6-i)*9.81*x.h/4;
        x.patch(i?i-1:6,i,-1,0,load);
        x.patch(i?i+6:6,i+7,-1,0,load);
    }
    x.patch(5,12,1,.001,0);
    for(unsigned i=48;i<52;++i)x.rows[i].contact.normal={1,0,0};
    check(!x.run().linked_trials,"linked response enabled on old policy");
    x.cfg.research_linked_rubble=true;
    const auto answer=x.run();
    check(answer.linked_trials==1 && answer.linked_accepts==1 && answer.linked_rows==52 &&
          answer.largest_graph_heap && !answer.alert_trials,"whole graph with open side");
    x.bodies[12].linear_velocity.x=1;
    check(!x.run().linked_trials,"fast graph veto");

    Body a,b;
    a.angular_velocity={0,0,8};
    ContactManifold visible;
    visible.count=2;
    visible.contacts[0]={{.1,0,0},{},{0,1,0},-.0001};
    visible.contacts[1]={{-.1,0,0},{},{0,1,0},-.0001};
    const std::array<Contact,1> raw{{{{-1,0,0},{},{0,1,0},-.0001}}};
    check(linked_dispatch::hidden(a,b,raw,visible,x.h,.005,.025),"lost hidden alert");
    std::array<Row,2> records{};
    records[0].contact=visible.contacts[0];records[0].normal_impulse=.2;
    records[1].contact=visible.contacts[1];
    const std::span<const Row> patch=records;
    check(linked_dispatch::exchanged(a,b,patch),"missed mixed turnover");
    records[1].normal_impulse=.1;
    check(!linked_dispatch::exchanged(a,b,patch),"no cold anchor");
    visible.contacts[1]=raw[0];
    check(!linked_dispatch::hidden(a,b,raw,visible,x.h,.005,.025),"visible alert");
    visible.contacts[1].separation=.0001;
    check(!linked_dispatch::hidden(a,b,raw,visible,x.h,.005,.025),"speculative alert");
}

void horizon() {
    WorldConfig off;
    check(!off.research_load_horizon,"horizon enabled by default");
    const auto stock=World(off).stateHash();
    off.research_load_horizon=true;
    bool rejected=false;
    try { (void)World(off); } catch(const std::invalid_argument&) { rejected=true; }
    check(rejected,"orphaned horizon flag");
    off.research_contact_blocks=true;
    const auto limited=World(off).stateHash();
    off.research_load_horizon=false;
    check(limited!=stock && limited!=World(off).stateHash(),"missing horizon hash");
    DeterministicPairExecutor pool(4);
    for(unsigned length=2;length<=6;++length) {
        Setup x;
        x.cfg.research_contact_blocks=x.cfg.research_load_horizon=true;
        BodyId parent=1;
        for(BodyId k=7;k<7+length-2;++k) {
            x.patch(parent,k,-1,0,.01);
            parent=k;
        }
        const auto old=x.rows;
        const auto b=x.run(&pool);
        const bool long_chain=length>x.cfg.velocity_iterations;
        check(b.impact_trials==1 && b.impact_accepts==1,"horizon changed turnover");
        check(b.load_trials==unsigned(long_chain) && b.load_accepts==unsigned(long_chain),
              "wrong horizon boundary");
        for(unsigned i=4;i<x.rows.size();++i)if(!long_chain || (12<=i && i<20))
            check(old[i].normal_impulse==x.rows[i].normal_impulse && old[i].tangent==x.rows[i].tangent
                   && !x.rows[i].disk,"short-chain warm start changed");
    }
}

BrickMap cube() {
    BrickMap m({3,3,3},.1);
    for(int i=0;i<27;++i)m.setVoxel(i%3,i/3%3,i/9,1);
    return m;
}

std::vector<std::uint64_t> world_case(unsigned threads,bool enable,bool sleep) {
    WorldConfig cfg;cfg.narrowphase_threads=threads;cfg.friction=.7;cfg.research_contact_blocks=enable;
    cfg.sleep_enabled=sleep;
    World world(cfg);world.addStaticPlane();
    for(int level=1;level>=0;--level)for(int x=0;x<2;++x)
        world.addBody(cube(),{{x*1.2,.04+level*.4,0},{}});
    world.captureBaseline();
    std::vector<std::uint64_t> hashes{world.stateHash()};
    for(unsigned pass=0;pass<2;++pass) {
        if(pass) {world.resetBaseline();check(world.stateHash()==hashes[0],"initial reset");}
        for(unsigned t=1;t<=150;++t) {
            if(t==120) {
                world.applyImpulse(1,{2,0,0},world.body(1).position);
                check(!world.body(1).sleeping && world.body(1).linear_velocity.x>0,"wake on impulse");
            }
            const auto m=world.step();const auto& b=m.blocks;
            check(m.geometry_refreshes==4 && !m.position_sdf_queries && !m.final_sdf_queries &&
                  !m.candidate_refresh_passes && !m.ccd_budget_failures,"budget");
            check(!b.invalid && b.seeded_rows<=m.total_contact_rows && b.seeded_matches<=m.warm_hits,
                  "seed accounting");
            check(b.impact_trials+b.load_trials==b.impact_accepts+b.load_accepts+b.capacity+
                  b.invalid+b.exhausted+b.residual,"fallback accounting");
            if(!enable)check(!b.impact_trials && !b.load_trials && !b.dispatch_peak_bytes,"default on");
            if(!sleep)check(!m.sleeping_bodies,"forced sleep");
            check(validateDynamicOverlap(world).max_overlap<=.025,"penetration");
            if(!pass)hashes.push_back(world.stateHash());else check(hashes[t]==world.stateHash(),"replay");
        }
    }
    return hashes;
}
} // namespace

int main() try {
    dispatch();linked();
    horizon();
    check(!WorldConfig{}.research_contact_blocks,"research mode enabled by default");
    const auto a=world_case(1,true,true);
    check(a==world_case(4,true,true),"thread count changed the world");
    check(a.front()!=world_case(1,false,true).front(),"missing opt-in hash");
    (void)world_case(1,true,false);
    std::cout<<"contact block eligibility, component isolation, rollback, replay and wake passed\n";
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
