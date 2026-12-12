// Build against row_capture.py's extracted baseline. These are isolated algebra
// controls, not malformed World scenes and never intended for live integration.
#include "row_tape.hpp"
#include "velocity_work.hpp"
#include <iostream>
#include <numeric>

namespace {
using namespace prp_rows;
#include "baseline.hpp"
using namespace voxics::fixed_sweeps;
void invoke(Frame& f,DeterministicPairExecutor* executor,bool reuse) {
    auto endpoint=[&](BodyId id) {
        Body& b=f.bodies[id];
        return velocityEndpoint(b,b.linear_velocity,b.angular_velocity);
    };
    auto inertia=[&](BodyId id)->const Mat3&{return f.inertia.at(id);};
    auto stock=[&](auto&,auto,auto){throw std::runtime_error("missing cache control");};
    demand(reuse,"test expects reuse");
    run<UnionFind,true,true>(f.rows,f.bodies,endpoint,inertia,tangents,f.h,f.cfg,executor,stock);
}
void compare(const Frame& a,const Frame& b) {
    demand(a.rows.size()==b.rows.size() && a.bodies.size()==b.bodies.size(),"size mismatch");
    for(const auto& n:a.bodies)
        demand(velocities(n)==velocities(b.bodies[n.id]),"coupled endpoint mismatch");
    for(std::size_t i=0;i<a.rows.size();++i)
        demand(reaction(a.rows[i])==reaction(b.rows[i]),"coupled constraint mismatch");
}
void add(Frame& f,BodyId a,BodyId b,unsigned serial) {
    Row r;
    r.key={a,b,1,1,serial,ContactKind::QuantizedSdf};
    const double t=serial+1.;
    const Vec3 p{.03,.07,-.04},q{-.04,.08,.02};
    r.contact={p+t*Vec3{.0001,-.0003,.0001},q,normalized(Vec3{.1,.9,.3}),serial%3?.001:-.0002,serial};
    r.tangent={.004,.002,-.003};
    r.normal_impulse=.15;r.disk=serial%5==0;
    r.restitution_target=(serial%2)*.05;
    f.rows.push_back(r);
}
void graph(const Frame& f,unsigned expected) {
    Partition p;
    p.build<UnionFind>(f.rows,f.bodies);
    demand(p.groups.size()==expected,"wrong dynamic grouping");
    std::vector<int> owner(f.bodies.size(),-1);
    std::vector<unsigned> seen(f.rows.size());
    for(unsigned i=0;i<p.groups.size();++i){
        const auto& g=p.groups[i];
        for(unsigned j=0;j<g.size;++j) {
            const auto x=p.order[g.first+j];
            demand(!j || p.order[g.first+j-1]<x,"local order changed");
            ++seen.at(x);
            const auto& key=f.rows[x].key;
            for(const auto id:{key.a,key.b})if(!f.bodies[id].is_static) {
                auto& o=owner[id];
                demand(o<0 || o==int(i),"dynamic body shared across tasks");
                o=int(i);
            }
        }
    }
    for(auto x:seen)demand(x==1,"row lost or duplicated");
}
void invalid(Frame f,DeterministicPairExecutor& executor,bool singular) {
    f.rows.clear();
    auto& a=f.bodies[1];
    a.orientation={};a.inv_mass=0;a.local_com={};
    f.inertia[1]=singular?Mat3::identity():Mat3{};
    Row r;
    r.key={1,0,1,1,1,ContactKind::QuantizedSdf};
    r.contact={{0,1,0},{},{1,0,0},0,1};f.rows.push_back(r);
    const char* message=singular?"SINGULAR_FRICTION_EFFECTIVE_MASS":"NONPOSITIVE_CONTACT_EFFECTIVE_MASS";
    unsigned errors=0;
    for(bool candidate:{false,true}) {
        auto trial=f;
        try {
            if(candidate)invoke(trial,&executor,true);
            else baseline(trial);
        } catch(const std::runtime_error& e) {
            demand(std::string_view(e.what())==message,"wrong failure");
            ++errors;
        }
    }
    demand(errors==2,"invalid row silently accepted");
}
}
int main(int argc,char** argv)try {
    demand(argc==2,"usage: row_controls TAPE");
    std::ifstream in(argv[1],std::ios::binary);
    in.exceptions(std::ios::badbit|std::ios::failbit);
    unsigned count=0;
    DeterministicPairExecutor worker(8);
    for(unsigned i=0;i<1440;++i) {
        Frame f(in,i);
        if(f.rows.empty())continue;
        invalid(f,worker,true);invalid(f,worker,false);
        for(unsigned links=0;links<4;++links)for(bool reversed:{false,true}) {
            f.rows.clear();
            for(unsigned j=0;j<32;++j)for(BodyId p:{1,4,7}) {
                const auto serial=static_cast<unsigned>(f.rows.size());
                if(j%4==0)add(f,0,p,serial);
                if(j%4==1)add(f,p,p+1,serial);
                if(j%4==2)add(f,p+2,p+1,serial);
                if(j%4==3)add(f,p+2,0,serial);
            }
            if(links>=1)add(f,2,6,98);
            if(links>=2)add(f,5,7,99);
            if(links>=3)add(f,8,1,100);
            if(reversed)std::reverse(f.rows.begin(),f.rows.end());
            graph(f,links>1?1:3-links);
            for(unsigned sweeps:{1,4,7}) {
                f.cfg.velocity_iterations=sweeps;
                auto reference=f;
                baseline(reference);
                for(auto* executor:{static_cast<DeterministicPairExecutor*>(nullptr),&worker}) {
                    auto variant=f;
                    invoke(variant,executor,true);
                    compare(reference,variant);++count;
                }
            }
        }
        break;
    }
    demand(count==48,"missing connected-component controls");
    std::cout<<"passes="<<count<<" matched_errors=2 coefficient_bytes="<<sizeof(Coefficients)
             <<" range_bytes="<<sizeof(Range)<<'\n';
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
