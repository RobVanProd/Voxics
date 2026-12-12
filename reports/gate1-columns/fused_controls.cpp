#include "fused_rows.hpp"
#include "row_tape.hpp"
#include <iostream>
#include <numeric>

namespace {
using namespace prp_rows;
#include "paired.hpp"
struct Counts {unsigned original{},bridged{},refused{},empty{},records{};};
void compare(const Frame& f,DeterministicPairExecutor& worker) {
    auto reference=f;
    ContactBlockMetrics stats;
    contact_dispatch::initialize<UnionFind>(reference.rows,reference.bodies,reference.inertia,reference.cache,
                                            reference.cfg,reference.h,nullptr,stats);
    const auto before=reference.rows;
    baseline(reference);
    for(bool reuse:{false,true}) {
        auto candidate=f;
        std::vector<Reaction> saved(f.rows.size());
        ContactBlockMetrics proposed;
        if(reuse)fusedSolve<true>(candidate,&worker,proposed,saved);
        else fusedSolve<false>(candidate,&worker,proposed,saved);
        demand(metrics(stats)==metrics(proposed),"seed count");
        for(std::size_t i=0;i<candidate.rows.size();++i) {
            demand(saved[i]==reaction(before[i]),"seed altered");
            demand(reaction(candidate.rows[i])==reaction(reference.rows[i]),"solved reaction altered");
        }
        for(const auto& body:candidate.bodies)
            demand(velocities(body)==velocities(reference.bodies.at(body.id)),"velocity altered");
    }
}
Row bridge(BodyId a,BodyId b) {
    if(a>b)std::swap(a,b);
    Row r;
    r.key={a,b,1,1,0x123456789ULL,ContactKind::QuantizedSdf};
    r.contact={{.01,.02,.03},{.01,.01,-.02},{0,1,0},-.002,r.key.feature};
    r.margin=.005;
    return r;
}
void failure(Frame f,DeterministicPairExecutor& worker) {
    f.bodies[1].inv_mass=0;f.inertia[1]={};
    f.rows={bridge(0,1),bridge(0,2)};
    const auto initial=f.bodies;
    unsigned caught=0;
    for(bool reuse:{false,true}) {
        ContactBlockMetrics stats{};
        std::vector<Reaction> saved(f.rows.size());
        try {
            if(reuse)fusedSolve<true>(f,&worker,stats,saved);
            else fusedSolve<false>(f,&worker,stats,saved);
        } catch(const std::runtime_error& e) {
            demand(std::string_view(e.what())=="NONPOSITIVE_CONTACT_EFFECTIVE_MASS","unexpected failure");++caught;
        }
        for(const auto& body:f.bodies)
            demand(velocities(body)==velocities(initial.at(body.id)),"failed task published a velocity");
    }
    demand(caught==2,"invalid endpoint accepted");
}
}
int main(int argc,char** argv)try {
    demand(argc==2,"usage: fused_controls TAPE");
    std::ifstream in(argv[1],std::ios::binary);
    in.exceptions(std::ios::badbit|std::ios::failbit);
    DeterministicPairExecutor worker(8);
    Counts counts;
    for(unsigned i=0;i<1440;++i) {
        Frame f(in,i);
        if(f.rows.empty()){++counts.empty;continue;}
        if(!counts.original)failure(f,worker);
        compare(f,worker);
        ++counts.original;
        std::vector<BodyId> ids;
        for(const auto& r:f.rows)for(BodyId id:{r.key.a,r.key.b})
            if(id)ids.push_back(id);
        std::sort(ids.begin(),ids.end());
        ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
        demand(ids.size()>=2,"unexpected singleton");
        fixed_sweeps::Partition before;
        before.build<UnionFind>(f.rows,f.bodies);
        demand(before.groups.size()>1,"unconnected negative control absent");
        for(std::size_t j=1;j<ids.size();++j)f.rows.push_back(bridge(ids[j-1],ids[j]));
        std::stable_sort(f.rows.begin(),f.rows.end(),[](const Row& a,const Row& b){return a.key<b.key;});
        if(i%2==1)std::reverse(f.rows.begin(),f.rows.end());
        fixed_sweeps::Partition after;
        after.build<UnionFind>(f.rows,f.bodies);
        demand(after.groups.size()==1,"merged dependencies split");
        compare(f,worker);
        ++counts.bridged;
        counts.records+=f.rows.size();
    }
    demand(counts.original==484 && counts.bridged==484 && counts.empty==956,"incomplete controls");
    std::cout<<"active="<<counts.original<<" bridged="<<counts.bridged<<" bridged_rows="<<counts.records
             <<" rejected=2 staged_velocity_unchanged=2"
             <<" task_bytes="<<sizeof(contact_dispatch::FusedTask)<<" motion_bytes="<<sizeof(Motion)<<'\n';
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
