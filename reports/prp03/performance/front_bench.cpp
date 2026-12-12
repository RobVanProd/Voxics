#include "row_tape.hpp"
#include "research/contact_block.hpp"
#include "trial.inc"
#include "union.inc"
#include <chrono>
#include <iostream>
#include <random>
#include <string>
#include <cfenv>

namespace cb=voxics::contact_block;
using prp_tape::bits;
using prp_tape::demand;
struct Case {
    std::vector<cb::Node> nodes;
    std::vector<cb::Point> rows;
    double mu;
    unsigned tick,sub;
};
std::vector<Case> corpus;
unsigned tick,sub;
void capture(cb::Nodes a,cb::Points b,double mu) {
    corpus.push_back({{a.begin(),a.end()},{b.begin(),b.end()},mu,tick,sub});
}
#include "research/contact_dispatch.hpp"
namespace cd=voxics::contact_dispatch;
void load(const char* path) {
    std::ifstream in(path,std::ios::binary);
    in.exceptions(std::ios::badbit|std::ios::failbit);
    for(unsigned i=0;i<1440;++i) {
        prp_rows::Frame f(in,i);
        tick=f.tick; sub=f.sub;
        if(f.rows.empty())continue;
        const std::span<const prp_rows::Row> rows{f.rows};
        cd::ComponentPlan<UnionFind> plan(rows,f.bodies,f.cache,f.cfg,f.h,true);
        for(const auto& g:plan.groups)if(g.count && g.turnover) {
            auto job=plan.job(g);
            cd::propose(job,rows,f.bodies,f.inertia,f.cfg,f.h);
            demand(job.attempted && job.result==cb::Result::accepted,"missing accepted seed");
            unsigned k=0;
            for(auto i:job.indices) {
                auto r=f.rows[i];
                cd::install(r,job,k++);
                demand(prp_rows::reaction(r)==f.seeded[i],"wrong reference");
            }
        }
    }
    demand(corpus.size()==5,"wrong job count");
}
using UL=std::uint64_t;
struct Output {
    std::array<cb::Reaction,cb::max_points> r{};
    cb::Counters c;
    cb::Result result;
};
using Fn=decltype(&cb::seed);
[[gnu::noinline]] Output run(const Case& k,Fn fn) {
    Output a{};
    for(auto& p:a.r)p={-1.,{1.,2.,-0.}};
    a.result=fn(k.nodes,k.rows,k.mu,a.r,a.c);
    return a;
}
auto words(const Output& a) {
    std::array<UL,9+4*cb::max_points> p{};
    p[0]=UL(a.result);p[1]=a.c.stages;p[2]=a.c.linearizations;p[3]=a.c.retries;
    p[4]=bits(a.c.normal_error);p[5]=bits(a.c.tangent_error);p[6]=bits(a.c.cone_error);
    p[7]=bits(a.c.positive_friction);p[8]=bits(a.c.terminal_work);
    unsigned i=9;
    for(auto& r:a.r)for(double x:{r.normal,r.tangent.x,r.tangent.y,r.tangent.z})p[i++]=bits(x);
    return p;
}
std::array<unsigned,5> results{};
void challenge(const Case& c) {
    const auto a=run(c,cb::seed),b=run(c,cb::trial);
    ++results[unsigned(a.result)];
    auto x=words(a);const auto y=words(b);
    if(x!=y) {
        for(unsigned i=0;i<x.size();++i)if(x[i]!=y[i])
            std::cerr<<"mismatch "<<c.tick<<' '<<c.sub<<' '<<i<<' '<<x[i]<<' '<<y[i]<<'\n';
        throw std::runtime_error("front mismatch");
    }
    x.back()^=1;demand(x!=y,"negative control");
}
#include "front_matrix.inc"
void check(unsigned n) {
    matrices(10000);
    for(const auto& u:corpus)challenge(u);
    std::mt19937_64 rng(73123);
    for(unsigned i=0;i<n;++i) {
        Case u=corpus[rng()%corpus.size()];
        auto& rows=u.rows;
        std::shuffle(rows.begin(),rows.end(),rng);
        switch(i%12) {
            case 0: u.mu=0;break;
            case 1: u.mu=1;break;
            case 2: rows.resize(1+rng()%rows.size());break;
            case 3: while(rows.size()<24)rows.push_back(rows[rng()%rows.size()]);break;
            case 4: for(auto& p:rows){std::swap(p.a,p.b);std::swap(p.ra,p.rb);p.n=-p.n;p.seed={};}break;
            case 5: u.nodes.back().v.x+=double(rng()%1000)*.001;break;
            case 6: for(auto& p:rows)p.seed={};break;
            case 7: u.mu=9;break;
            case 8: for(auto& p:rows)p.target=0;break;
            case 9: u.nodes[1].v={-0.,-0.,0.};break;
            case 10: for(auto& p:rows){p.seed={};p.target=0;}for(auto& b:u.nodes){b.w={};b.v={};}break;
            default: break;
        }
        challenge(u);
    }
    for(auto& u:corpus) {
        auto k=u;k.rows.resize(25);challenge(k);
        k=u;k.nodes[1].v.x=INFINITY;challenge(k);
        k=u;k.rows[1].n.y=NAN;challenge(k);
        k=u;k.mu=INFINITY;challenge(k);
        k=u;k.nodes[1].v.y=0x1p1000;challenge(k);
    }
    for(int mode:{FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO}) {
        demand(!std::fesetround(mode),"cannot set directed rounding");
        for(const auto& c:corpus)challenge(c);
    }
    demand(!std::fesetround(FE_TONEAREST),"restore nearest");
    for(auto count:results)std::cout<<count<<' ';
    std::cout<<" exact output and counters\n";
}
void timing(unsigned rounds) {
    using Clock=std::chrono::steady_clock;
    std::cout<<"round,slot,front,tick,sub,rows,repeats,ns,checksum\n";
    for(int r=-1;r<int(rounds);++r)for(unsigned slot=0;slot<2;++slot) {
        const bool front=slot!=unsigned((r%4==1 || r%4==2));
        Fn fn=front?cb::trial:cb::seed;
        for(const auto& k:corpus) {
            UL checksum=0;
            const unsigned N=12;
            auto start=Clock::now();
            for(unsigned i=0;i<N;++i) {
                auto a=run(k,fn);
                demand(a.result==cb::Result::accepted,"timing result");
                checksum+=bits(a.r[i%k.rows.size()].normal)+a.c.linearizations;
            }
            const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
            std::cout<<r<<','<<slot<<','<<front<<','<<k.tick<<','<<k.sub<<','<<k.rows.size()<<','<<N<<','<<ns<<','<<checksum<<'\n';
        }
    }
}
int main(int argc,char** argv)try {
    demand(argc==4,"TAPE check|time N");
    load(argv[1]);
    if(std::string(argv[2])=="check")check(std::stoul(argv[3]));else timing(std::stoul(argv[3]));
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
