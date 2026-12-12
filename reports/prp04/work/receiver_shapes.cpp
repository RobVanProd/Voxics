// A2 and W1-D constructor check only. Excludes generating the maps and teardown.
#define main original_gate1_body_setup
#include "../../../apps/gate1_bench.cpp"
#undef main
#include "research/fixed/atlas_samples.hpp"
#include <array>
#include <chrono>
int main() {
    using Clock=std::chrono::steady_clock;
    using namespace voxics;
    std::cout<<"sizes "<<sizeof(CollisionShape)<<' '<<sizeof(std::array<SurfaceSample,8>)
             <<' '<<sizeof(atlas::Samples)<<' '<<sizeof(std::vector<Contact>)<<' '<<sizeof(Contact)<<'\n';
    std::vector<BrickMap> maps;
    Rng rng{0x564f5849U};
    maps.reserve(216);
    std::size_t total=0;
    for(int i=0;i<216;++i) {
        std::size_t n=0;
        maps.emplace_back(chunk(i,rng,n));total+=n;
        for(int j=0;j<3;++j)(void)rng.signedUnit();
    }
    if(total!=23368)return 2;
    std::size_t memory=0;
    std::vector<CollisionShape> shapes;
    shapes.reserve(216);
    for(auto& b:maps) {
        auto a=Clock::now();
        auto& q=shapes.emplace_back(b);
        auto stop=Clock::now();
        memory+=q.memoryBytes();
        std::cout<<shapes.size()<<' '<<q.memoryBytes()<<' '<<q.surfaceSamples().size()<<' '
                 <<std::chrono::duration_cast<std::chrono::nanoseconds>(stop-a).count()<<'\n';
    }
    if(memory!=64734528)return 3;
}
