// One-tick disposable projection of an all-awake native A prefix.
// Never calls World::step on any alternative; never writes a World.
#define main gate1_benchmark_original_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include "prp04_projection.hpp"
#include "p4_shadow_generated.hpp"

namespace {
inline bool same(const Body& a,const Body& b) {
    return a.id==b.id && a.position==b.position && a.orientation==b.orientation &&
           a.linear_velocity==b.linear_velocity && a.angular_velocity==b.angular_velocity &&
           a.sleeping==b.sleeping;
}
}

int main(int argc,char** argv)try{
    if(argc!=5)throw std::invalid_argument("seed tick lo hi");
    auto seed=std::uint32_t(std::stoul(argv[1]));
    const unsigned tick=std::stoul(argv[2]),lo=std::stoul(argv[3]),hi=std::stoul(argv[4]);
    if(!lo || hi>216 || lo>=hi || !tick || tick>50)throw std::invalid_argument("scope");
    std::cout<<std::setprecision(17);
    WorldConfig cfg;cfg.friction=.7;cfg.narrowphase_threads=4;
    cfg.research_contact_blocks=cfg.research_load_horizon=cfg.research_linked_rubble=true;
    World original(cfg);
    original.addStaticPlane();
    Rng rng{seed};
    for(int i=0;i<216;++i) {
        std::size_t count=0;
        auto cells=chunk(i,rng,count);
        const int x=i%6,z=(i/6)%6,y=i/36;
        const Quat q=normalized(axisAngle({0,1,0},rng.signedUnit()*0.24)*
                                axisAngle({1,0,0},rng.signedUnit()*0.12)*
                                axisAngle({0,0,1},rng.signedUnit()*0.12));
        const Vec3 center{x*0.70+0.25,0.80+y*0.75,z*0.70+0.25};
        const Transform pose{center-rotate(q,{0.25,0.25,0.25}),q};
        original.addBody(std::move(cells),pose);
    }
    original.captureBaseline();
    std::cout<<"H,0,"<<original.stateHash()<<'\n';
    auto advance=[&](unsigned k){
        if(original.step().sleeping_bodies)throw std::runtime_error("not all awake");
        std::cout<<"H,"<<k<<','<<original.stateHash()<<'\n';
    };
    for(unsigned k=1;k<tick;++k)advance(k);
    const Cycle5PositionTestAccess start(original);
    advance(tick);
    const auto stock_hash=original.stateHash();
    for(unsigned mode:{0,1,2,3}){
        auto sample=start;
        std::cout<<"M,"<<mode<<'\n';
        sample.run(mode,lo,hi);
        unsigned changed=0;
        for(const auto& b:sample.bodies_){
            const auto& control=original.body(b.id);
            if(same(b,control))continue;
            ++changed;
            std::cout<<"D,"<<b.id<<','<<length(b.position-control.position)
                     <<','<<length(b.linear_velocity-control.linear_velocity)
                     <<','<<length(b.angular_velocity-control.angular_velocity)<<'\n';
        }
        if(!mode && changed)throw std::runtime_error("detached mismatch");
        if(original.stateHash()!=stock_hash)throw std::runtime_error("mutated live control");
    }
    return std::cout.flush()?0:1;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';return 2;
}
