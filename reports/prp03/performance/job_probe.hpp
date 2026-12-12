#pragma once
// Intrusive single-World diagnostic only. Each callback owns exactly one
// pre-sized result. No logging or synchronization inside the timed callbacks.
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <stdexcept>
#include <vector>
namespace prp03 {
using Ns=std::int64_t;
inline Ns now() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline std::atomic<unsigned> next{};
inline unsigned thread() {
    static thread_local unsigned id=next.fetch_add(1,std::memory_order_relaxed);
    return id;
}
struct alignas(64) Job {
    Ns begin{},prepared{},end{};
    unsigned lane{},a{},b{},rows{},work{},passes{},raw{},tests{};
    char kind{};
};
struct Batch {
    Ns start{},finish{};
    std::vector<Job> jobs;
    void prepare(std::size_t n) { jobs.clear(); jobs.resize(n); start=now(); }
};
struct Phase {
    Batch collide,solve;
    Ns broad{},narrow{},merge{},velocity{},advance{},positions{},finalize{};
};
inline std::array<Phase,4> trace;
inline Phase* step{};
inline void reset(unsigned sub) {
    step=&trace.at(sub);
    for(auto* batch:{&step->collide,&step->solve}) {
        batch->start=batch->finish=0; batch->jobs.clear();
    }
    step->positions=step->finalize=0;
}
inline Ns since(std::chrono::steady_clock::time_point t) {
    return now()-std::chrono::duration_cast<std::chrono::nanoseconds>(t.time_since_epoch()).count();
}
inline void emit(unsigned tick) {
    static unsigned expected=1;
    if(expected>360)return; // independent replay has no second log
    if(tick!=expected++)throw std::runtime_error("unexpected diagnostic tick");
    static auto* batches=std::fopen("batches.tsv","wx");
    static auto* jobs=std::fopen("jobs.tsv","wx");
    if(!batches || !jobs)throw std::runtime_error("probe output opening failed");
    if(tick==1) {
        std::fprintf(batches,"tick\tsub\tbroad\tnarrow\tmerge\tvelocity\tadvance\tpositions\tfinalize\tcollision\tresponse\n");
        std::fprintf(jobs,"tick\tsub\tbatch\tindex\tlane\tbegin\tprepare\tend\tkind\ta\tb\trows\twork\tpasses\traw\ttests\n");
    }
    unsigned sub=0;
    for(const auto& p:trace) {
        std::fprintf(batches,"%u\t%u",tick,sub);
        for(auto t:{p.broad,p.narrow,p.merge,p.velocity,p.advance,p.positions,p.finalize,
                    p.collide.finish-p.collide.start,p.solve.finish-p.solve.start})
            std::fprintf(batches,"\t%lld",static_cast<long long>(t));
        std::fputc('\n',batches);
        for(const auto *b:{&p.collide,&p.solve}) {
            unsigned index=0;
            for(const auto& x:b->jobs) {
                if(!(b->start<=x.begin && x.begin<=x.prepared && x.prepared<=x.end && x.end<=b->finish))
                    throw std::runtime_error("job crossed batch boundary");
                std::fprintf(jobs,"%u\t%u\t%c\t%u\t%u\t%lld\t%lld\t%lld\t%c\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
                    tick,sub,b==&p.collide?'C':'V',index++,x.lane,
                    static_cast<long long>(x.begin-b->start),static_cast<long long>(x.prepared-x.begin),
                    static_cast<long long>(x.end-b->start),x.kind,x.a,x.b,x.rows,x.work,x.passes,x.raw,x.tests);
            }
        }
        ++sub;
    }
    if(tick==360 && (std::fclose(batches) || std::fclose(jobs)))
        throw std::runtime_error("probe output write failed");
}
}
