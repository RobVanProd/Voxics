// Post-discovery replay only. No pose advances, no integration and no trajectory feedback.
#include "row_tape.hpp"
#include "research/contact_dispatch.hpp"
#include <array>
#include <chrono>
#include <iostream>
#include <memory>
#include <numeric>

namespace {
using namespace prp_rows;
using Clock=std::chrono::steady_clock;
#include "baseline.hpp"

bool sameRows(const std::vector<Row>& rows,const std::vector<Reaction>& expected) {
    if(rows.size()!=expected.size())return false;
    for(std::size_t i=0;i<rows.size();++i)if(reaction(rows[i])!=expected[i])return false;
    return true;
}
bool sameVels(const Frame& f,const std::vector<State>& poses) {
    if(f.bodies.size()!=poses.size())return false;
    for(const auto& b:f.bodies)if(velocities(b)!=poses[b.id])return false;
    return true;
}

struct Footprint {
    std::size_t groups{},largest{},disk{},dynamic{};
    explicit Footprint(const Frame& f) {
        if(f.rows.empty())return;
        UnionFind links(f.bodies.size());
        for(const auto& r:f.rows) {
            disk+=r.disk;
            if(!f.bodies[r.key.a].is_static && !f.bodies[r.key.b].is_static) {
                links.join(r.key.a,r.key.b);++dynamic;
            }
        }
        std::vector<std::size_t> counts(f.bodies.size());
        for(const auto& r:f.rows) {
            const auto id=f.bodies[r.key.a].is_static?r.key.b:r.key.a;
            const auto n=++counts[links.root(id)];
            groups+=n==1;largest=std::max(largest,n);
        }
    }
};
void solve(Frame& f,DeterministicPairExecutor* executor) {
    (void)executor;
    baseline(f);
}
long long ns(Clock::time_point a,Clock::time_point b) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(b-a).count();
}
void run(const char* path,unsigned workers) {
    std::ifstream in(path,std::ios::binary);
    in.exceptions(std::ios::badbit|std::ios::failbit);
    ContactBlockMetrics stats;
    std::unique_ptr<DeterministicPairExecutor> executor;
    if(workers>1)executor=std::make_unique<DeterministicPairExecutor>(workers);
    bool challenged=false;
    Word total=0;
    for(unsigned i=0;i<1440;++i) {
        Frame f(in,i);
        f.cfg.narrowphase_threads=workers;
        if(!f.sub)stats={};
        const auto a=Clock::now();
        contact_dispatch::initialize<UnionFind>(f.rows,f.bodies,f.inertia,f.cache,f.cfg,f.h,executor.get(),stats);
        const auto seed_end=Clock::now();
        demand(sameRows(f.rows,f.seeded),"seed reaction mismatch");
        if(!challenged && !f.rows.empty()) {
            auto wrong=f.seeded;
            wrong[0][4]^=1;
            demand(!sameRows(f.rows,wrong),"seed mutation missed");
        }
        const auto b=Clock::now();
        solve(f,executor.get());
        const auto c=Clock::now();
        demand(metrics(stats)==f.counters,"seed counters");
        demand(sameRows(f.rows,f.solved) && sameVels(f,f.expected),"velocity reaction or body state mismatch");
        const Footprint graph(f);
        if(!challenged && !f.rows.empty()) {
            auto wrong=f.solved;
            wrong[0][0]^=1;
            demand(!sameRows(f.rows,wrong),"one-bit impulse missed");
            auto velocity=f.expected;
            velocity[1][4]^=1;
            demand(!sameVels(f,velocity),"one-bit angular velocity missed");
            challenged=true;
        }
        total+=f.rows.size();
        std::cout<<f.tick<<' '<<f.sub<<' '<<f.rows.size()<<' '<<graph.groups<<' '<<graph.largest
                 <<' '<<graph.disk<<' '<<graph.dynamic<<' '<<ns(a,seed_end)<<' '<<ns(b,c);
        for(const auto x:f.counters)std::cout<<' '<<x;
        std::cout<<'\n';
    }
    demand(challenged && total==231400 && in.peek()==std::char_traits<char>::eof(),"bad tape length");
}
} // namespace
int main(int argc,char** argv)try {
    demand(argc==3,"usage: row_replay TAPE WORKERS");
    const unsigned n=std::stoul(argv[2]);
    demand(n==1 || n==2 || n==4 || n==8,"worker count");
    run(argv[1],n);return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
