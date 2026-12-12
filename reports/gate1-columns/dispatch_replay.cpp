// Replay discovery calls in their actual substep batches. This is a detached
// pair-and-dispatch floor experiment, not a timing of the entire solver.
#include "batch.hpp"
#include "voxics/narrowphase_executor.hpp"
#include <ctime>
#include <memory>
#include <algorithm>

namespace {
using Clock=std::chrono::steady_clock;

struct Output {
    ContactManifold contacts{};
    NarrowphaseStats stats{};
    Word elapsed{};
};
Word cpu() {
    timespec t{};
    if(::clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t)!=0)throw std::runtime_error("CPU clock");
    return static_cast<Word>(t.tv_sec)*1000000000ULL+static_cast<Word>(t.tv_nsec);
}
Word ns(Clock::time_point t){return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-t).count();}
Output one(const Batch& batch,const Call& c) {
    Output out;
    const auto start=Clock::now();
    const auto* hints=c.history.previous.count?&c.history:nullptr;
    const CollisionBodyView b{&batch.shapes[c.b-1],c.tb,false};
    const CollisionBodyView a{c.a?&batch.shapes[c.a-1]:nullptr,c.ta,!c.a};
    out.contacts=c.a ? collide(a,b,c.margin,out.stats,c.priority,nullptr,hints)
                     : collideInfinitePlane(b,c.ta,true,c.margin,out.stats,c.priority,hints);
    out.elapsed=ns(start);
    return out;
}
struct Totals {
    Word groups{},pairs{},sdf{},plane{},sdf_calls_ns{},plane_calls_ns{},wall_ns{},cpu_ns{},longest_ns{},
         allocated{},rows{},candidate{},field{},tiles{},projection{};
    void emit(unsigned iteration,unsigned n,unsigned tick)const {
        std::cout<<iteration<<' '<<n<<' '<<tick<<' '<<groups<<' '<<pairs<<' '<<sdf<<' '<<plane
            <<' '<<sdf_calls_ns<<' '<<plane_calls_ns<<' '<<wall_ns<<' '<<cpu_ns<<' '<<longest_ns
            <<' '<<allocated<<' '<<rows<<' '<<candidate<<' '<<field<<' '<<tiles<<' '<<projection<<'\n';
    }
};
void replay(const Batch& batch,unsigned iteration,unsigned n) {
    auto executor=n==1?nullptr:std::make_unique<DeterministicPairExecutor>(n);
    std::array<Totals,361> rows{};
    std::size_t begin=0;
    for(unsigned tick=1;tick<=360;++tick)for(unsigned sub=0;sub<4;++sub) {
        std::size_t end=begin;
        while(end<batch.records.size() && batch.records[end].tick==tick && batch.records[end].sub==sub)++end;
        if(begin==end)continue;
        const auto count=end-begin;
        auto& r=rows[tick];
        const auto c=cpu();
        const auto t=Clock::now();
        std::vector<Output> slots(count);
        const auto process=[&](std::size_t i) {slots[i]=one(batch,batch.records[begin+i]);};
        if(executor)executor->parallelFor(count,process);
        else for(std::size_t i=0;i<count;++i)process(i);
        r.wall_ns+=ns(t);
        r.cpu_ns+=cpu()-c;
        r.allocated=std::max(r.allocated,static_cast<Word>(slots.capacity()*sizeof(Output)));
        r.pairs+=count;++r.groups;
        for(std::size_t j=0;j<count;++j) {
            const auto& call=batch.records[begin+j];
            const auto& out=slots[j];
            demand(call.matches(out.contacts) && semantic(out.stats)==call.physical,"contact stream changed");
            r.longest_ns=std::max(r.longest_ns,out.elapsed);
            if(call.a){r.sdf_calls_ns+=out.elapsed;++r.sdf;}
            else {r.plane_calls_ns+=out.elapsed;++r.plane;}
            r.rows+=out.contacts.count;
            r.candidate+=out.stats.candidate_contacts;
            r.field+=out.stats.sdf_queries;
            r.tiles+=out.stats.projection_face_tests;
            r.projection+=out.stats.projection_probes;
        }
        begin=end;
    }
    demand(begin==batch.records.size(),"tape not exhausted");
    for(unsigned t=1;t<=360;++t)rows[t].emit(iteration,n,t);
}
}
int main(int argc,char** argv)try {
    demand(argc>=3,"usage: dispatch_replay TAPE N [N ...]");
    Batch batch(argv[1],false);
    for(int i=2;i<argc;++i)replay(batch,static_cast<unsigned>(i-1),std::stoul(argv[i]));
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
