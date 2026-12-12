#pragma once

// Opt-in PRP-02 response. A job sees a complete component of retained
// constraints, never fresh geometry. No warm impulse has been applied yet.
#include "support_block.hpp"
#include "linked_dispatch.hpp"
#include "voxics/narrowphase_executor.hpp"
#include "voxics/world.hpp"
#include <array>
#include <span>
#include <vector>

namespace voxics::contact_dispatch {
namespace cb=contact_block;
namespace sb=support_block;
using Bodies=std::span<const Body>;
using Indices=std::span<const std::size_t>;

struct Group {
    std::size_t count{},begin{},used{};
    bool turnover{},closed{true},alert{};
};
struct Job {
    Indices indices;
    bool turnover{};
    bool attempted{};
    cb::Result result{cb::Result::invalid};
    std::array<cb::Reaction,cb::max_points> proposals{};
    std::uint64_t solves{},trials{};
    bool alert{};
    std::vector<cb::Reaction> large{};
    std::size_t heap{};
};

// A newly closing patch may replace every loaded witness even though the
// PAIR was carrying load at the preceding solve. Cold here means zero warm
// normal, not necessarily that the correspondence lookup missed.
template<class Row,class Cache>
bool arriving(std::span<const Row> patch,Bodies bodies,const Cache& cache,double h) {
    if(patch.size()!=4)return false;
    const auto& k=patch[0].key;
    const auto& a=bodies[k.a];const auto& b=bodies[k.b];
    if(a.is_static || b.is_static)return false;
    for(const auto& row:patch) {
        const auto& p=row.contact;
        if(row.normal_impulse!=0 || !(p.separation>0 && p.separation<=row.margin))return false;
        const auto ra=rotate(a.orientation,p.local_a-a.local_com);
        const auto rb=rotate(b.orientation,p.local_b-b.local_com);
        const auto v=a.linear_velocity+cross(a.angular_velocity,ra)
                     -b.linear_velocity-cross(b.angular_velocity,rb);
        if(!(-dot(v,p.normal)-p.separation/h>0))return false;
    }
    auto lower=k;
    lower.revision_a=lower.revision_b=lower.feature=0;
    lower.kind=ContactKind::QuantizedSdf;
    for(auto it=cache.lower_bound(lower);it!=cache.end();++it) {
        const auto& old=it->first;
        if(old.a!=k.a || old.b!=k.b)break;
        if(old.revision_a==k.revision_a && old.revision_b==k.revision_b
           && it->second.normal_impulse>0)return true;
    }
    return false;
}

// The six-level bound is the fixed workspace, not a body-ID rule. Start
// at the only fixed plane and follow the graph, in either key direction.
// A fork, cycle, hanging unconnected row, or wrong load count falls back.
template<class Row>
unsigned chain(std::span<const Row> rows,Indices indices,Bodies bodies,
               std::array<BodyId,cb::max_nodes>& ids) {
    if(indices.size()<8 || indices.size()%4 || indices.size()>sb::max_points)return 0;
    unsigned used=0;
    for(auto j:indices) {
        const auto& k=rows[j].key;
        for(auto id:{k.a,k.b})if(bodies[id].is_static) {
            if(bodies[id].kind!=BodyKind::InfinitePlane || (used && ids[0]!=id))return 0;
            ids[0]=id;used=1;
        }
    }
    if(!used)return 0;
    for(unsigned i=0;i<indices.size()/4;++i) {
        unsigned links=0;
        for(auto j:indices) {
            const auto& k=rows[j].key;
            if(k.a!=ids[i] && k.b!=ids[i])continue;
            const BodyId id=k.a==ids[i]?k.b:k.a;
            if(i && ids[i-1]==id)continue;
            if(links && ids[i+1]!=id)return 0;
            ids[i+1]=id;++links;
        }
        if(links!=4 || std::find(ids.begin(),ids.begin()+used,ids[i+1])!=ids.begin()+used)return 0;
        ++used;
    }
    return used;
}

// Small jobs are independent. The executor reads immutable body, inertia
// and row arrays and owns exactly one result slot per job. Nothing in the
// world changes until all jobs have finished.
template<class Row>
void propose(Job& job,std::span<const Row> rows,Bodies bodies,std::span<const Mat3> inertia,
             const WorldConfig& cfg,double h) {
    if(cfg.research_linked_rubble && !job.turnover && job.indices.size()>sb::max_points) {
        linked_dispatch::propose(job,rows,bodies,inertia,cfg,h);
        return;
    }
    std::array<BodyId,cb::max_nodes> ids{};
    unsigned size=0;
    if(job.turnover) {
        job.attempted=true;
        if(job.indices.size()>cb::max_points) {job.result=cb::Result::capacity;return;}
        for(auto j:job.indices) {
            const auto& k=rows[j].key;
            for(auto id:{k.a,k.b}) {
                if(std::find(ids.begin(),ids.begin()+size,id)!=ids.begin()+size)continue;
                if(size==ids.size()) {job.result=cb::Result::capacity;return;}
                ids[size++]=id;
            }
        }
    } else {
        size=chain(rows,job.indices,bodies,ids);
        if(!size)return;
    }
    std::array<cb::Node,cb::max_nodes> nodes;
    std::array<sb::Load,sb::max_levels+1> loads{};
    for(unsigned i=0;i<size;++i) {
        const auto id=ids[i];const auto& b=bodies[id];
        if(b.sleeping && !b.is_static)return;
        nodes[i]={b.inv_mass,inertia[id],b.linear_velocity,b.angular_velocity};
        if(!job.turnover && i) {
            const Mat3 r=rotationMatrix(b.orientation);
            loads[i]={b.mass,r*b.inertia_local*transpose(r)};
        }
    }
    const auto index=[&](BodyId id) {
        return static_cast<unsigned>(std::find(ids.begin(),ids.begin()+size,id)-ids.begin());
    };
    std::array<cb::Point,cb::max_points> points;
    unsigned count=0;
    for(auto j:job.indices) {
        const auto& row=rows[j];const auto& p=row.contact;
        const auto& a=bodies[row.key.a];const auto& b=bodies[row.key.b];
        const auto target=p.separation>0?-p.separation/h:row.restitution_target;
        points[count++]={index(a.id),index(b.id),rotate(a.orientation,p.local_a-a.local_com),
                         rotate(b.orientation,p.local_b-b.local_com),p.normal,target,
                         {row.normal_impulse,row.tangent}};
    }
    const cb::Nodes state{nodes.data(),size};const cb::Points patch{points.data(),count};
    if(job.turnover) {
        cb::Counters work;
        job.result=cb::seed(state,patch,cfg.friction,job.proposals,work);
        job.solves=work.linearizations;job.trials=work.stages;
    } else {
        const sb::Loads mass{loads.data(),size};
        if(!sb::slow(state,mass,patch,cfg.gravity,h,cfg.penetration_slop_m))return;
        job.attempted=true;
        sb::Stats work;
        job.result=sb::seed(state,mass,patch,cfg.friction,job.proposals,work);
        job.solves=work.steps;job.trials=work.trials;
    }
}

// A signal cannot traverse a chain of L patches in both directions
// with fewer than L ordered sweeps. Shorter chains are not thereby
// guaranteed to converge. Only closed groups have four rows per
// patch; propose() verifies the topology before using a load seed.
inline bool eligible(const Group& g,const WorldConfig& cfg) {
    return g.turnover || (cfg.research_linked_rubble && g.count>sb::max_points &&
                          g.count<=linked_support::max_rows) || (g.closed && g.count>=8 && g.count<=sb::max_points &&
                         (!cfg.research_load_horizon || g.count/4>cfg.velocity_iterations));
}

// Group only by dynamic connections. A shared static support never
// joins two jobs. Every span preserves the complete input row order
// restricted to its component. The ordinary dispatcher needs only
// eligible groups; the fused build must solve all active rows.
template<class Graph>
class ComponentPlan {
    Graph uf_;
    std::vector<std::size_t> order_;
public:
    std::vector<Group> groups;
    std::size_t jobs{};

    template<class Row,class Cache>
    ComponentPlan(std::span<const Row> rows,Bodies bodies,const Cache& cache,
                  const WorldConfig& cfg,double h,bool keep_all):uf_(bodies.size()),groups(bodies.size()) {
        for(const auto& c:rows) {
            const auto& k=c.key;
            if(!bodies[k.a].is_static && !bodies[k.b].is_static)uf_.join(k.a,k.b);
        }
        const auto root=[&](const auto& k){return uf_.root(bodies[k.a].is_static?k.b:k.a);};
        for(std::size_t i=0,end;i<rows.size();i=end) {
            const auto& key=rows[i].key;
            auto& g=groups[root(key)];
            end=i;
            while(end<rows.size() && rows[end].key.a==key.a && rows[end].key.b==key.b) {
                g.closed&=rows[end].contact.separation<=0 && rows[end].restitution_target==0;
                ++end;
            }
            g.count+=end-i;
            if constexpr(requires {rows[i].coverage_turnover;}) {
                if(cfg.research_linked_rubble && rows[i].coverage_turnover)g.alert=g.turnover=true;
            }
            if(end-i!=4)g.closed=false;
            if(!g.turnover && !g.closed)g.turnover=arriving(rows.subspan(i,end-i),bodies,cache,h);
        }
        std::size_t count=0;
        for(auto& g:groups) {
            if(!keep_all && !eligible(g,cfg))g.count=0;
            if(g.count){g.begin=count;count+=g.count;++jobs;}
        }
        order_.resize(count);
        if(count)for(std::size_t i=0;i<rows.size();++i) {
            auto& g=groups[root(rows[i].key)];
            if(g.count)order_[g.begin+g.used++]=i;
        }
    }
    Job job(const Group& g)const {
        Job j{Indices{order_.data()+g.begin,g.count},g.turnover};
        j.alert=g.alert;
        return j;
    }
    std::size_t bytes()const {
        return uf_.parent.capacity()*sizeof(std::size_t)+groups.capacity()*sizeof(Group)
             +order_.capacity()*sizeof(std::size_t);
    }
};

inline bool record(const Job& job,ContactBlockMetrics& stats) {
    if(!job.attempted)return false;
    if(job.alert) {
        ++stats.alert_trials;
        stats.alert_accepts+=job.result==cb::Result::accepted;
    }
    if(!job.large.empty()) {
        ++stats.linked_trials;
        if(job.result==cb::Result::accepted) {
            ++stats.linked_accepts;stats.linked_rows+=job.indices.size();
        }
        stats.largest_graph_heap=std::max(stats.largest_graph_heap,job.heap);
    }
    if(job.turnover) {
        ++stats.impact_trials;stats.impact_stages+=job.trials;
    } else {
        ++stats.load_trials;stats.load_lines+=job.trials;
    }
    stats.linearizations+=job.solves;
    switch(job.result) {
        case cb::Result::capacity:++stats.capacity;return false;
        case cb::Result::invalid:++stats.invalid;return false;
        case cb::Result::exhausted:++stats.exhausted;return false;
        case cb::Result::residual:++stats.residual;return false;
        case cb::Result::accepted:break;
    }
    if(job.turnover)++stats.impact_accepts;else ++stats.load_accepts;
    return true;
}

template<class Row>
void install(Row& row,const Job& job,std::size_t local) {
    const auto& r=job.large.empty()?job.proposals[local]:job.large[local];
    row.normal_impulse=r.normal;row.tangent=r.tangent;row.disk=job.turnover;
}

template<class Graph,class Row,class Cache>
void initialize(std::vector<Row>& constraints,Bodies bodies,std::span<const Mat3> inertia,
                const Cache& cache,const WorldConfig& cfg,double h,DeterministicPairExecutor* executor,
                ContactBlockMetrics& stats) {
    if(constraints.empty())return;
    const std::span<const Row> rows{constraints};
    const ComponentPlan<Graph> plan(rows,bodies,cache,cfg,h,false);
    std::vector<Job> jobs;
    jobs.reserve(plan.jobs);
    for(const auto& g:plan.groups)if(g.count)jobs.push_back(plan.job(g));
    stats.dispatch_peak_bytes=std::max(stats.dispatch_peak_bytes,plan.bytes()+jobs.capacity()*sizeof(Job));
    const auto task=[&](std::size_t i){propose(jobs[i],rows,bodies,inertia,cfg,h);};
    if(executor && jobs.size()>1) {
        ++stats.parallel_batches;executor->parallelFor(jobs.size(),task);
    } else for(std::size_t i=0;i<jobs.size();++i)task(i);
    for(const auto& job:jobs)if(record(job,stats)) {
        std::size_t k=0;
        for(auto i:job.indices) {
            ++stats.seeded_rows;stats.seeded_matches+=constraints[i].matched;
            install(constraints[i],job,k++);
        }
    }
}
} // namespace voxics::contact_dispatch
