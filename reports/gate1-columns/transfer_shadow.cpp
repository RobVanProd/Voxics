// Offline component challenge. Build with transfer_shadow.py.
// World::step is called on the stock control **only**. All alternatives
// use independent copied storage discarded before any later World call.
#define main gate1_benchmark_original_main
#include "../../apps/gate1_bench.cpp"
#undef main
#include "shadow_log.hpp"
#include "shadow_generated.hpp"

int main(int argc,char** argv)try {
    if(argc!=5)throw std::invalid_argument("seed root adjacent-or-zero layer");
    const auto seed=std::uint32_t(std::stoul(argv[1]));
    const int root=std::stoi(argv[2]),adjacent=std::stoi(argv[3]),layer=std::stoi(argv[4]);
    if(root<1 || root>36 || adjacent<0 || adjacent>36 || layer<1 || layer>5)
        throw std::invalid_argument("selection");
    std::cout<<std::setprecision(17);
    WorldConfig cfg;cfg.friction=.7;
    World original(cfg);
    original.addStaticPlane();
    Rng rng{seed};
    unsigned lo=0,hi=0;
    for(int i=0;i<216;++i) {
        std::size_t count=0;
        auto cells=chunk(i,rng,count);
        const int x=i%6,z=(i/6)%6,y=i/36;
        const Quat q=normalized(axisAngle({0,1,0},rng.signedUnit()*0.24)*
                                axisAngle({1,0,0},rng.signedUnit()*0.12)*
                                axisAngle({0,0,1},rng.signedUnit()*0.12));
        const Vec3 center{x*0.70+0.25,0.80+y*0.75,z*0.70+0.25};
        const Transform pose{center-rotate(q,{0.25,0.25,0.25}),q};
        if((i%36+1)!=root && (i%36+1)!=adjacent)continue;
        const auto k=original.addBody(std::move(cells),pose);
        if((i%36+1)==root && y==layer-1)lo=k;
        if((i%36+1)==root && y==layer)hi=k;
        const auto& b=original.body(k);
        std::cout<<"C "<<k<<' '<<i+1;shadow::vector(b.local_com);
        for(auto m:b.inertia_local.a)std::cout<<' '<<m;
        for(auto p:b.map.solidVoxels())std::cout<<' '<<p.x<<' '<<p.y<<' '<<p.z;
        std::cout<<'\n';
    }
    original.captureBaseline();
    std::cout<<"H 0 "<<original.stateHash()<<'\n';
    for(int t=1;t<=33;++t) {
        const auto m=original.step();
        if(m.sleeping_bodies)throw std::runtime_error("non-awake stock");
        std::cout<<"H "<<t<<' '<<original.stateHash()<<'\n';
    }
    const Cycle5PositionTestAccess start(original);
    std::cout<<"M native "<<lo<<' '<<hi<<'\n';
    shadow::listening=true;
    original.step();
    const auto stock_hash=original.stateHash();
    std::cout<<"H 34 "<<stock_hash<<'\n';
    for(int when:{-1,2,3}) {
        auto sample=start;
        std::cout<<"M "<<when<<' '<<lo<<' '<<hi<<'\n';
        sample.run(when,lo,hi);
    }
    if(original.stateHash()!=stock_hash)throw std::runtime_error("mutated live control");
    return std::cout.flush()?0:1;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 2;
}
