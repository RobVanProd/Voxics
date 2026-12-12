// Independent public-query images. No access to Construction internals,
// no World, no information from the motion/contact tapes.
#include "voxics/collision.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cfenv>
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>

namespace {
using namespace voxics;
using U=std::uint64_t;
using Record=std::array<U,17>;

Record image(const SdfQuery& q) {
    const auto word=[](double d){return std::bit_cast<U>(d);};
    return {word(q.distance),word(q.normal_local.x),word(q.normal_local.y),word(q.normal_local.z),
        word(q.field_value),word(q.field_gradient.x),word(q.field_gradient.y),word(q.field_gradient.z),
        static_cast<U>(q.status),q.boundary_normal,q.field_probes,q.projection_probes,
        q.projection_face_tests,q.scalar_field_probes,q.full_field_probes,
        q.projection_pruned_planes,q.projection_pruned_rows};
}
void rounding(int mode) {
    if(std::fesetround(mode)!=0 || std::fegetround()!=mode)throw std::runtime_error("rounding unavailable");
}

BrickMap scene(IVec3 d,double h,unsigned m) {
    BrickMap map(d,h);
    for(int z=0;z<d.z;++z)for(int y=0;y<d.y;++y)for(int x=0;x<d.x;++x) {
        bool present=false;
        switch(m) {
        case 0:present=true;break;
        case 1:present=(x<3 || z==0 || y<4) && (x!=5 || y!=3)
                            && ((3*x+5*y+11*z)%19!=2);break;
        case 2:present=(x<2 || x>d.x-4 || (y==0 && x<9 && z%3!=0));break;
        }
        if(present)map.setVoxel(x,y,z,1);
    }
    return map;
}
}

int main(int argc,char** argv)try {
    if(argc!=2)throw std::runtime_error("expected output path");
    std::ofstream out(argv[1],std::ios::binary);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    std::mt19937_64 rng(0x975a1832);
    const std::array<IVec3,3> dims={IVec3{13,5,7},IVec3{9,9,9},IVec3{41,6,6}};
    constexpr std::array<double,8> sizes={0x1.p-20,0x1.p-16,.03,.1,.7,1.,0x1.p16,0x1.p18};
    constexpr std::array<int,4> modes={FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO};
    std::size_t total=0,nonfinite=0,interior=0;
    for(const auto h:sizes)for(unsigned m=0;m<dims.size();++m) {
        rounding(FE_TONEAREST);
        const auto d=dims[m];
        CollisionShape shape(scene(d,h,m));
        std::array<Vec3,4096> points{};
        for(std::size_t i=0;i<points.size();++i) {
            auto& p=points[i];
            for(int j=0;j<3;++j) {
                const double unit=(rng()>>11)*0x1.p-53;
                const auto k=static_cast<int>(rng()%(2*d[j]+1));
                const double t=k*(.5*h);
                switch(i%8) {
                case 0:p[j]=std::nextafter(t,(rng()&1)?INFINITY:-INFINITY);break;
                case 1:p[j]=(k+.5)*(.5*h);break;
                case 2:p[j]=j==int(i%3)?std::copysign(0.,(rng()&1)?-1.:1.):unit*d[j]*h;break;
                case 3:p[j]=(unit*(d[j]+4)-2)*h;break;
                case 4:p[j]=t;break;
                case 5:p[j]=(unit*(d[j]+128)-64)*h;break;
                case 6:p[j]=unit*d[j]*h;break;
                default:p[j]=(k+((rng()&1)?1.1e-8:.999999989))*.5*h;break;
                }
            }
        }
        for(const auto mode:modes) {
            rounding(mode);
            for(const auto p:points) {
                const auto q=shape.querySdf(p);
                if(q.field_probes!=q.scalar_field_probes+q.full_field_probes)
                    throw std::runtime_error("field accounting");
                interior+=q.field_value<0;
                const auto packed=image(q);
                if(packed!=image(shape.querySdf(p)))throw std::runtime_error("query nondeterminism");
                out.write(reinterpret_cast<const char*>(packed.data()),sizeof(packed));
                ++total;
            }
            for(double bad:{INFINITY,-INFINITY,NAN}) {
                try{(void)shape.querySdf({0.,bad,0.});throw std::runtime_error("nonfinite accepted");}
                catch(const std::invalid_argument&){++nonfinite;}
            }
        }
    }
    rounding(FE_TONEAREST);
    std::cout<<"queries "<<total<<" negative "<<interior<<" invalid "<<nonfinite<<'\n';
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
