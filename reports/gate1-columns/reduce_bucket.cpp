// Include just the detached reducer. Compare all 14 dots in canonical order,
// independently of the optimized bucket selector and the contact tape.
#include "manifold.cpp"
#include <cstdint>
#include <cmath>
#include <stdexcept>
#include <iostream>
#include <limits>

int main() try {
    using namespace voxics;
    std::uint64_t count=0;
    const auto check=[&](Vec3 n) {
        constexpr double c=0.57735026918962576451;
        const std::array<Vec3,14> d{{
            {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1},
            {c,c,c},{c,c,-c},{c,-c,c},{c,-c,-c},
            {-c,c,c},{-c,c,-c},{-c,-c,c},{-c,-c,-c}}};
        double best=dot(n,d[0]);
        int index=0;
        for(int i=1;i<14;++i) {
            const double score=dot(n,d[i]);
            if(score>best) {best=score;index=i;}
        }
        if(normalBucket(n)!=index)throw std::runtime_error("earliest bucket changed");
        ++count;
    };
    const double tiny=std::numeric_limits<double>::denorm_min(),edge=std::sqrt(3.)-1;
    std::vector<double> a;
    for(double v:{0.,tiny,1e-300,1e-35,0x1p-56,0x1p-52,1e-12,.5,edge,1.}) {
        for(double t:{std::nextafter(v,0.),v,std::nextafter(v,1.)}) {
            a.push_back(t);a.push_back(-t);
        }
    }
    for(double x:a)for(double y:a)for(double z:a)check({x,y,z});
    std::uint64_t state=57289;
    const auto value=[&] {
        state=state*6364136223846793005ULL+1442695040888963407ULL;
        return static_cast<double>(state>>11)*0x1p-52-1;
    };
    for(unsigned i=0;i<1000000;++i) {
        auto n=normalized(Vec3{value(),value(),value()});
        if(i%3==1)n[(i/3)%3]*=1e-18;
        check(n);
    }
    std::cout<<"bucket checks "<<count<<" exact\n";
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
