// Independent scalar eight-node arithmetic at extreme weights and seams.
#include "pair_tape.hpp"
#include "derivative4.hpp"
#include <iostream>

namespace {
using namespace prp_tape;
using fixed_work::PacketField;
struct Rng {
    std::uint64_t x=0xa796399219138cf1ull;
    Word next(){x^=x<<13;x^=x>>7;x^=x<<17;return x;}
    double unit(){
        switch(next()%12) {
        case 0:return 0.;
        case 1:return -0.;
        case 2:return std::nextafter(1.,0.);
        case 3:return .5;
        case 4:return std::numeric_limits<double>::denorm_min();
        case 5:return std::numeric_limits<double>::min();
        case 6:return std::bit_cast<double>(next()%0x3ff0000000000000ull);
        case 7:return 1.;
        default:return (next()>>11)*0x1p-53;
        }
    }
};
__attribute__((noinline,optimize("no-tree-vectorize")))
PacketField original(const std::int8_t* p,Vec3 f) {
    PacketField a{};
    for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
        const double v=p[x+12*y+144*z];
        a.scalar+=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?f.z:1-f.z)*v;
        a.gradient.x+=(x?1.0:-1.0)*(y?f.y:1-f.y)*(z?f.z:1-f.z)*v;
        a.gradient.y+=(x?f.x:1-f.x)*(y?1.0:-1.0)*(z?f.z:1-f.z)*v;
        a.gradient.z+=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?1.0:-1.0)*v;
    }
    return a;
}
auto packed(PacketField a) {
    return std::array<Word,4>{bits(a.scalar),bits(a.gradient.x),bits(a.gradient.y),bits(a.gradient.z)};
}
}
int main()try {
    Rng rng;
    Word zero=0,large=0,subnormal=0,flipped=0;
    std::array<std::int8_t,158> nodes{};
    for(unsigned i=0;i<1048576;++i) {
        for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
            auto& v=nodes[x+12*y+144*z];
            if(i<131072)v=i&(1u<<(x+2*y+4*z))?64:-64;
            else if(i<262144)v=0;
            else if(i<393216)v=x?0:-1;
            else v=static_cast<int>(rng.next()%129)-64;
        }
        const Vec3 f{rng.unit(),rng.unit(),rng.unit()};
        auto t=packed(fixed_work::derivative4(nodes.data(),f));
        const auto r=packed(original(nodes.data(),f));
        demand(t==r,"interpolation word mismatch");
        zero+=!t[0];large+=std::abs(value(t[0]))>=63;
        subnormal+=std::fpclassify(value(t[0]))==FP_SUBNORMAL;
        t[i%4]^=1;
        flipped+=t!=r;
    }
    demand(zero && large && subnormal && flipped==1048576,"inadequate challenge");
    std::cout<<"pass="<<flipped<<" plus_zero="<<zero<<" extreme="<<large<<" subnormal="<<subnormal<<'\n';
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
