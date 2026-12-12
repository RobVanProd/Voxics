// Detached mixed topology; never integrates a pose or calls World::step.
#include "row_tape.hpp"
#include "fused_rows.hpp"
#include "ordered_history.hpp"
#include <exception>
#include <iostream>
#include <memory>
#include <numeric>
#include <random>
#include <thread>

namespace {
using namespace prp_rows;
using Old=std::map<Key,CacheValue>;
using Flat=fixed_sweeps::OrderedHistory<Key,CacheValue>;

struct Plan {
    WorldConfig cfg;
    double h=1./240.;
    std::vector<Body> bodies;
    std::vector<Mat3> inertia;
    std::vector<Row> rows;
    Old cache;
    explicit Plan(unsigned n):bodies(n),inertia(n,Mat3::identity()) {
        cfg.research_contact_blocks=true;
        for(unsigned i=0;i<n;++i){
            auto& b=bodies[i];b.id=i;b.mass=1;b.inv_mass=1;b.inertia_local=Mat3::identity();
        }
    }
    void anchor(unsigned i) {
        auto& b=bodies[i];b.kind=BodyKind::InfinitePlane;b.is_static=true;
        b.inv_mass=0;inertia[i]={};b.linear_velocity={};
    }
    void patch(unsigned a,unsigned b,unsigned n,double load,double gap) {
        const bool reverse=b<a;
        if(reverse)std::swap(a,b);
        const auto kind=bodies[a].is_static || bodies[b].is_static?
            ContactKind::InfinitePlane:ContactKind::QuantizedSdf;
        for(unsigned j=0;j<n;++j) {
            Row r;
            r.key={a,b,10+a,10+b,j,kind};
            r.contact.normal={0,reverse?1.:-1.,0};
            const Vec3 point{j&1?.02:-.02,0.,j&2?.02:-.02};
            r.contact.local_a=r.contact.local_b=point;
            r.contact.kind=kind;r.contact.separation=gap;r.contact.feature_id=j;
            r.margin=.005;r.normal_impulse=load;r.matched=load>0;
            rows.push_back(r);
        }
    }
    void history(unsigned a,unsigned b) {
        if(b<a)std::swap(a,b);
        cache[{a,b,10+a,10+b,199,ContactKind::QuantizedSdf}]={.05};
    }
    void sort() {
        std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return a.key<b.key;});
        for(unsigned i=1;i<rows.size();++i)demand(rows[i-1].key<rows[i].key,"row order");
    }
};
struct Scratch:Plan {
    Flat cache;
    explicit Scratch(const Plan& p):Plan(p),cache(p.cache) {}
};
#include "serial.hpp"
#include "fusion.hpp"

struct Result {
    std::vector<State> state;
    std::vector<Reaction> seed,final;
    Metrics counters;
    bool operator==(const Result&)const=default;
};
Result solve(const Plan& src,bool fusion,DeterministicPairExecutor* workers) {
    Result r;
    ContactBlockMetrics counts{};
    const auto finish=[&](const Plan& plan) {
        for(const auto& b:plan.bodies) {
            demand(finite(b.linear_velocity)&&finite(b.angular_velocity),"invalid motion");
            r.state.push_back(velocities(b));
        }
        for(const auto& row:plan.rows)r.final.push_back(reaction(row));
        r.counters=metrics(counts);
    };
    if(fusion){
        Scratch current(src);
        r.seed.resize(src.rows.size());
        fusedSolve<true>(current,workers,counts,r.seed);
        finish(current);
    } else {
        Plan current(src);
        contact_dispatch::initialize<UnionFind>(current.rows,current.bodies,current.inertia,
            current.cache,current.cfg,current.h,nullptr,counts);
        for(const auto& row:current.rows)r.seed.push_back(reaction(row));
        baseline(current);
        finish(current);
    }
    return r;
}

Plan make(unsigned i) {
    std::mt19937_64 rng(0x397efe3bU+i);
    auto unit=[&]{return (rng()>>11)*0x1.p-53;};
    auto value=[&]{return 2.*unit()-1.;};
    auto vector=[&]{return Vec3{value(),value(),value()};};
    constexpr unsigned n=38;
    Plan p(n);
    constexpr double friction[]={0,.35,.7,1.25};
    constexpr unsigned sweeps[]={1,2,4,5,8};
    p.cfg.friction=friction[i%4];p.cfg.velocity_iterations=sweeps[(i/4)%5];
    p.cfg.research_load_horizon=(i/20)%2;
    p.h=1./(i%3==0?240.:(i%3==1?120.:360.));
    std::array<unsigned,n> id;
    std::iota(id.begin(),id.end(),0);
    for(unsigned j=n-1;j>0;--j)std::swap(id[j],id[rng()%(j+1)]);
    auto b=[&](unsigned t)->Body&{return p.bodies.at(id.at(t));};
    for(auto& q:p.bodies)q.linear_velocity=p.cfg.gravity*p.h;
    p.anchor(id[0]);p.anchor(id[36]);
    b(37).sleeping=true;b(37).linear_velocity={};b(37).sleep_timer=.8;
    // Four disjoint chains share one static anchor. Interleaved body IDs
    // scramble the global row order without changing the chain topology.
    unsigned cursor=1;
    for(unsigned length:{2U,4U,5U,6U}) {
        unsigned parent=id[0];
        for(unsigned j=0;j<length;++j) {
            const auto node=id[cursor++];
            p.patch(parent,node,4,.01,0);parent=node;
        }
    }
    demand(cursor==18,"chain size");
    p.patch(id[18],id[19],4,0,.001);b(19).linear_velocity.y-=1;
    if(i%3!=1)p.history(id[18],id[19]);
    if(i%5==2)for(unsigned j=19;j<25;++j)p.patch(id[j],id[j+1],4,.005,0);
    // Different masses and local frames; one, two or eight-row patches
    // with both supported and unsupported islands.
    for(unsigned j=26;j<=35;++j) {
        auto& item=b(j);
        item.mass=.5+4*unit();item.inv_mass=1./item.mass;item.local_com=vector()*.03;
        item.linear_velocity=vector();item.angular_velocity=vector()*2;
        item.orientation=normalized(Quat{1,value(),value(),value()});
        auto& m=p.inertia[item.id];m={};m.a[0]=unit()+.25;m.a[4]=unit()+.25;m.a[8]=unit()+.25;
        item.inertia_local={};item.inertia_local.a[0]=1./m.a[0];
        item.inertia_local.a[4]=1./m.a[4];item.inertia_local.a[8]=1./m.a[8];
        const auto prior=(j==26?0:(j==31?36:j-1));
        const auto begin=p.rows.size();
        p.patch(id[prior],id[j],1+rng()%8,.005,.001);
        for(auto k=begin;k<p.rows.size();++k) {
            auto& r=p.rows[k];r.contact.local_a=vector()*.2;r.contact.local_b=vector()*.2;
            r.contact.separation=value()*.004;r.restitution_target=unit()*.03;
            r.contact.normal=normalized(vector());
            r.normal_impulse=unit()*.08;
            r.tangent=cross(r.contact.normal,vector())*(.2*p.cfg.friction*r.normal_impulse);
        }
    }
    p.sort();
    return p;
}

void errors(DeterministicPairExecutor* workers) {
    for(unsigned bad=0;bad<2;++bad) {
        Plan p(4);p.patch(0,1,1,0,0);p.patch(2,3,1,0,0);
        p.bodies[2].inv_mass=p.bodies[3].inv_mass=0;
        auto& c=p.rows[1].contact;
        c.local_a={double(bad),0,0};c.local_b={};
        const char* expected=bad?"SINGULAR_FRICTION_EFFECTIVE_MASS":"NONPOSITIVE_CONTACT_EFFECTIVE_MASS";
        for(bool alt:{false,true}) {
            bool caught=false;
            try{(void)solve(p,alt,workers);}
            catch(const std::runtime_error& e){caught=e.what()==std::string(expected);}
            demand(caught,"missing mass guard");
        }
    }
    Plan p=make(70);
    demand(solve(p,false,nullptr)==solve(p,true,workers),"worker recovery");
}

void checkWords(Result r) {
    auto orig=r;
    const auto test=[&](auto& slot) {
        slot^=1;demand(r!=orig,"missed mutation");slot^=1;demand(r==orig,"mutation did not restore");
    };
    test(r.state.back()[3]);test(r.seed.front()[0]);test(r.final.back()[4]);test(r.counters[0]);
}
}

int main()try {
    std::array<std::unique_ptr<DeterministicPairExecutor>,4> pools{};
    for(unsigned j=1;j<4;++j)pools[j]=std::make_unique<DeterministicPairExecutor>(1U<<j);
    std::size_t rows=0,loaded=0,impact=0,accepted=0,capacity=0;
    const Plan empty(3);
    for(unsigned i=0;i<512;++i) {
        const auto p=make(i);
        auto expected=solve(p,false,nullptr);
        auto& c=expected.counters;
        rows+=p.rows.size();loaded+=c[3];impact+=c[1];accepted+=c[8];capacity+=c[4];
        checkWords(expected);
        for(const auto& pool:pools)for(unsigned pass=0;pass<2;++pass)
            demand(expected==solve(p,true,pool.get()),"reaction or state mismatch");
    }
    demand(loaded && impact && accepted && capacity,"missing solver paths");
    for(auto& pool:pools){
        demand(solve(empty,false,nullptr)==solve(empty,true,pool.get()),"empty response");
        errors(pool.get());
    }
    auto worker=pools.back().get();
    std::array<std::exception_ptr,2> failed;
    const auto submit=[&](unsigned index) {
        try {
            for(unsigned j=0;j<128;++j) {
                auto p=make(820+j+index*128);
                demand(solve(p,false,nullptr)==solve(p,true,worker),"cross-owner state");
            }
        }catch(...){failed[index]=std::current_exception();}
    };
    {std::jthread a(submit,0),b(submit,1);}
    for(const auto& e:failed)if(e)std::rethrow_exception(e);
    std::cout<<"plans 512 rows "<<rows<<" load "<<loaded<<" impact "<<impact<<" seeded "<<accepted
             <<" capacity "<<capacity<<" mixed 256 corruptions 2048 guard_probes 16\n";
}catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
