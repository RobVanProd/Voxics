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
#if defined(PRP03_THREAD_CPU)
#include <time.h>
#include <limits>
#endif
namespace prp03 {
using Ns=std::int64_t;
inline Ns now() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
#if defined(PRP03_THREAD_CPU)
// Enclose both CPU reads in the corresponding elapsed interval. This is an
// intrusively measured callback cost, not the process or scene CPU time.
inline Ns charge() {
    ::timespec value{};
    if(::clock_gettime(CLOCK_THREAD_CPUTIME_ID,&value)!=0)
        throw std::runtime_error("thread CPU clock unavailable");
    return Ns{1000000000}*value.tv_sec+value.tv_nsec;
}
inline std::uint32_t charged(Ns begin) {
    const Ns n=charge()-begin;
    if(n<0 || n>std::numeric_limits<std::uint32_t>::max())
        throw std::runtime_error("thread CPU clock invalid");
    return static_cast<std::uint32_t>(n);
}
#endif
inline std::atomic<unsigned> next{};
inline unsigned thread() {
    static thread_local unsigned id=next.fetch_add(1,std::memory_order_relaxed);
    return id;
}
struct alignas(64) Job {
    Ns begin{},prepared{},end{};
    unsigned lane{},a{},b{},rows{},work{},passes{},raw{},tests{};
    char kind{};
#if defined(PRP03_THREAD_CPU)
    std::uint32_t charge_ns{};
#endif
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
        std::fprintf(jobs,"tick\tsub\tbatch\tindex\tlane\tbegin\tprepare\tend\tkind\ta\tb\trows\twork\tpasses\traw\ttests");
#if defined(PRP03_THREAD_CPU)
        std::fprintf(jobs,"\tcpu");
#endif
        std::fputc('\n',jobs);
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
                std::fprintf(jobs,"%u\t%u\t%c\t%u\t%u\t%lld\t%lld\t%lld\t%c\t%u\t%u\t%u\t%u\t%u\t%u\t%u",
                    tick,sub,b==&p.collide?'C':'V',index++,x.lane,
                    static_cast<long long>(x.begin-b->start),static_cast<long long>(x.prepared-x.begin),
                    static_cast<long long>(x.end-b->start),x.kind,x.a,x.b,x.rows,x.work,x.passes,x.raw,x.tests);
#if defined(PRP03_THREAD_CPU)
                std::fprintf(jobs,"\t%u",x.charge_ns);
#endif
                std::fputc('\n',jobs);
            }
        }
        ++sub;
    }
    if(tick==360 && (std::fclose(batches) || std::fclose(jobs)))
        throw std::runtime_error("probe output write failed");
}
}
