#pragma once
// Isolated fusion: retain the seed detector and proposal functions. Order within
// a job is the order in the original step. The solver callback writes row-local
// scratch and disjoint, staged velocities only, not the input body span.
#include "research/contact_dispatch.hpp"
#include "velocity_work.hpp"

namespace voxics::contact_dispatch {
struct FusedTask {
    Job job;
    std::size_t first{};
    bool eligible{};
};
template<class Graph,class Row,class Cache,class Solve,class Report>
void fused(std::vector<Row>& constraints,Bodies bodies,std::span<const Mat3> inertia,
           const Cache& cache,const WorldConfig& cfg,double h,DeterministicPairExecutor* executor,
           ContactBlockMetrics& stats,Solve&& solve,Report&& report) {
    if(constraints.empty())return;
    const std::span<const Row> rows{constraints};
    Graph uf(bodies.size());
    for(const auto& c:rows) {
        const auto& k=c.key;
        if(!bodies[k.a].is_static && !bodies[k.b].is_static)uf.join(k.a,k.b);
    }
    const auto root=[&](const auto& k) {return uf.root(bodies[k.a].is_static?k.b:k.a);};
    std::vector<Group> groups(bodies.size());
    for(std::size_t i=0,end;i<rows.size();i=end) {
        const auto& key=rows[i].key;
        auto& g=groups[root(key)];
        end=i;
        while(end<rows.size() && rows[end].key.a==key.a && rows[end].key.b==key.b) {
            g.closed&=rows[end].contact.separation<=0 && rows[end].restitution_target==0;
            ++end;
        }
        g.count+=end-i;
        if(end-i!=4)g.closed=false;
        if(!g.turnover && !g.closed)g.turnover=arriving(rows.subspan(i,end-i),bodies,cache,h);
    }
    std::size_t count=0,njobs=0;
    for(auto& g:groups)if(g.count) {g.begin=count;count+=g.count;++njobs;}
    std::vector<std::size_t> order(count);
    for(std::size_t i=0;i<rows.size();++i) {
        auto& g=groups[root(rows[i].key)];
        order[g.begin+g.used++]=i;
    }
    std::vector<FusedTask> jobs;
    jobs.reserve(njobs);
    for(const auto& g:groups)if(g.count) {
        const bool eligible=!cfg.research_load_horizon || g.count/4>cfg.velocity_iterations;
        const bool prepare=g.turnover || (g.closed && eligible && g.count>=8 && g.count<=sb::max_points);
        jobs.push_back({Job{Indices{order.data()+g.begin,g.count},g.turnover},g.begin,prepare});
    }
    stats.dispatch_peak_bytes=std::max(stats.dispatch_peak_bytes,
        uf.parent.capacity()*sizeof(std::size_t)+groups.capacity()*sizeof(Group)+
        order.capacity()*sizeof(std::size_t)+jobs.capacity()*sizeof(FusedTask));
    const auto task=[&](std::size_t index) {
        auto& owner=jobs[index];
        auto& job=owner.job;
        if(owner.eligible)propose(job,rows,bodies,inertia,cfg,h);
        unsigned k=0;
        for(auto i:job.indices) {
            auto& r=constraints[i];
            if(job.attempted && job.result==cb::Result::accepted) {
                const auto& p=job.proposals[k++];
                r.normal_impulse=p.normal;r.tangent=p.tangent;r.disk=job.turnover;
            }
            report(i,r);
        }
        fixed_sweeps::OrderedRows<Row> local{constraints.data(),job.indices};
        solve(local,owner.first);
    };
    if(executor && jobs.size()>1) {
        ++stats.parallel_batches;executor->parallelFor(jobs.size(),task);
    } else for(std::size_t i=0;i<jobs.size();++i)task(i);
    for(const auto& owner:jobs) {
        const auto& job=owner.job;
        if(!job.attempted)continue;
        if(job.turnover) {
            ++stats.impact_trials;stats.impact_stages+=job.trials;
        } else {
            ++stats.load_trials;stats.load_lines+=job.trials;
        }
        stats.linearizations+=job.solves;
        switch(job.result) {
            case cb::Result::capacity:++stats.capacity;continue;
            case cb::Result::invalid:++stats.invalid;continue;
            case cb::Result::exhausted:++stats.exhausted;continue;
            case cb::Result::residual:++stats.residual;continue;
            case cb::Result::accepted:break;
        }
        if(job.turnover)++stats.impact_accepts;else ++stats.load_accepts;
        for(auto i:job.indices) {
            ++stats.seeded_rows;stats.seeded_matches+=constraints[i].matched;
        }
    }
}
} // namespace voxics::contact_dispatch
