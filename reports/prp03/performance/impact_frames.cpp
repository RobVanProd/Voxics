// Detached effect of the fixed-work impact initializer, before any warm sweep.
#include "row_tape.hpp"
#include "research/contact_dispatch.hpp"
#include "union.inc"
#include <iostream>

using namespace prp_rows;
namespace cd=voxics::contact_dispatch;
int main(int argc,char** argv)try {
    demand(argc==2,"velocity path required");
    std::ifstream in(argv[1],std::ios::binary);
    in.exceptions(std::ios::badbit|std::ios::failbit);
    std::cout<<"tick,sub,a,b,rows,stages,linearizations,pivot_scans,band_scans,updates,frontal_updates,"
             <<"actual_nonzero_update_terms,back,frontal_back,jac_entries,jac_required,product_terms,"
             <<"connected_terms,matrix_reuse,prefix_columns,static_rows,zero_projection_rows,projected_rows,"
             <<"work_front,work_changed\n";
    unsigned jobs=0;
    for(unsigned step=0;step<1440;++step) {
        Frame f(in,step);
        if(f.rows.empty())continue;
        const std::span<const Row> rows{f.rows};
        cd::ComponentPlan<UnionFind> plan(rows,f.bodies,f.cache,f.cfg,f.h,true);
        for(const auto& g:plan.groups)if(g.count && g.turnover) {
            auto job=plan.job(g);
            auto& key=f.rows[job.indices.front()].key;
            profile::reset();
            cd::propose(job,rows,f.bodies,f.inertia,f.cfg,f.h);
            demand(job.attempted && job.result==voxics::contact_block::Result::accepted,"not accepted");
            unsigned k=0;
            for(auto i:job.indices) {
                auto r=f.rows[i];
                cd::install(r,job,k++);
                auto a=reaction(r);
                demand(a==f.seeded[i],"changed accepted impulse");
                a[0]^=1;demand(a!=f.seeded[i],"failed negative control");
            }
            std::cout<<f.tick<<','<<f.sub<<','<<key.a<<','<<key.b<<','<<g.count<<','<<job.trials<<','<<job.solves;
            profile::print();++jobs;
        }
    }
    demand(jobs==5 && in.peek()==std::char_traits<char>::eof(),"wrong replay coverage");
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
