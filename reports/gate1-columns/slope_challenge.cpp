// Compare the sufficient bounds with the original z/y/x derivative
// arithmetic and first projected step, including near-zero directions.
#include "pair_tape.hpp"
#include "slope_guard.hpp"
#include <iostream>
namespace {
using namespace prp_tape;
struct Rng {
    unsigned x{0x702a6193};
    unsigned operator()(){x^=x<<13;x^=x>>17;x^=x<<5;return x;}
    double unit(){return (*this)()/4294967296.;}
    double coordinate(){
        switch((*this)()%7){
        case 0:return 0.;
        case 1:return -0.;
        case 2:return std::nextafter(1.,0.);
        case 3:return .5;
        default:return unit();
        }
    }
};
struct Study {
    Rng rng;
    std::array<std::int8_t,158> values{};
    Word count{},flat{},box{},mutations{},sparse{},limit{};
    static Vec3 reference(Vec3 f,const std::int8_t* p) {
        Vec3 g{};
        for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
            const double v=p[x+12*y+144*z];
            g.x+=(x?1.0:-1.0)*(y?f.y:1-f.y)*(z?f.z:1-f.z)*v;
            g.y+=(x?f.x:1-f.x)*(y?1.0:-1.0)*(z?f.z:1-f.z)*v;
            g.z+=(x?f.x:1-f.x)*(y?f.y:1-f.y)*(z?1.0:-1.0)*v;
        }
        return g*.5;
    }
    void one(unsigned k,unsigned code) {
        ++count;
        constexpr double scales[]={0x1p-17,0x1p-16,.0001,.075,.1,1.,0x1p16,0x1p17};
        const double h=scales[rng()%std::size(scales)];
        const int axis=rng()%3;
        for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
            auto& v=values[x+12*y+144*z];
            switch(k%4) {
            case 0:v=(code>>(x+2*y+4*z))&1 ? 64:-64;break;
            case 1:v=(axis==0?x:axis==1?y:z)?-2:0;break;
            case 2:v=x+2*y+3*z-2;break;
            default:v=static_cast<int>(rng()%129)-64;break;
            }
        }
        const Vec3 f{rng.coordinate(),rng.coordinate(),rng.coordinate()};
        const auto draw=[&](){return Vec3{2*rng.unit()-1,2*rng.unit()-1,2*rng.unit()-1}*h;};
        Vec3 du=draw(),dv=draw();
        if(k%5==0){
            du[axis]=h*(rng.unit()-.5)*1e-8;
            dv[axis]=h*(rng.unit()-.5)*1e-11;
            ++sparse;
        }
        const double u=rng()&1,v=rng()&1;
        const auto* p=values.data();
        const bool a=fixed_work::clampedCorner<true>(p,u,v,du,dv,h);
        const bool b=fixed_work::clampedCorner<false>(p,u,v,du,dv,h);
        demand(!a||b,"axial proof not contained in box proof");
        flat+=a;box+=b;
        if(h<0x1p-16||h>0x1p16){demand(!a&&!b,"unsupported edge length");++limit;}
        if(!b)return;
        const auto g=reference(f,p);
        const auto moved=[&](double a,double s){return std::clamp(a-(1./h)*s,0.,1.)!=a;};
        demand(!moved(u,dot(g,du)) && !moved(v,dot(g,dv)),"certified a moving corner");
        if(moved(u,-dot(g,du)))++mutations;
    }
};
}
int main()try {
    Study s;
    for(unsigned k=0;k<4096;++k)for(unsigned p=0;p<256;++p)s.one(k,p);
    demand(s.flat>0 && s.box>s.flat && s.mutations==s.box,"no negative control");
    demand(!fixed_work::clampedCorner<true>(nullptr,0,0,{},{},.1),"missing owner");
    demand(!fixed_work::clampedCorner<false>(s.values.data(),.5,.5,{},{},.1),"noncorner");
    std::cout<<"checked="<<s.count<<" axial="<<s.flat<<" box="<<s.box<<" near_zero="<<s.sparse
             <<" unsupported="<<s.limit<<" reversed_sign_caught="<<s.mutations<<'\n';
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
