// Probe packet outputs against the scalar implementation on adversarial grids.
// This uses no directions from World and consumes no ordered contact calls.
#include "patch_field.hpp"
#include "patch_packet.hpp"
#include <bit>
#include <stdexcept>
#include <array>
#include <limits>
#include <iostream>
#include <random>
#include <string_view>

using namespace voxics;
using namespace voxics::fixed_work;
namespace {
struct Grid {std::array<std::int8_t,1728> values;};
bool same(double a,double b) {return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);}
bool same(Vec3 a,Vec3 b){return same(a.x,b.x)&&same(a.y,b.y)&&same(a.z,b.z);}
struct Result {Trial q{std::numeric_limits<double>::infinity()};Vec3 p{};double u{},v{};};
void check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
}
int main()try {
    std::minstd_rand rng(0x564f5849U);
    auto unit=[&]{return double(rng())/(double(rng.max())+1);};
    std::vector<Grid> bricks(125);
    std::vector<std::int32_t> owners;
    for(int i=0;i<125;++i)owners.push_back(i);
    std::size_t hits=0,misses=0;
    for(double h:{0x1p-16,.075,.10,.125,1.,0x1p16}) {
        PatchField field{h,h*.5,IVec3{5,5,5},IVec3{5,5,5},bricks,owners,true};
        for(int i=0;i<40000;++i) {
            if(i%4096==1)for(auto& b:bricks)for(auto& v:b.values)v=std::int8_t(rng()%129)-64;
            Vec3 p{-0.,-0.,-0.},u=p,v=p;
            if(i) {
                for(int k=0;k<3;++k) {
                    p[k]=(unit()*22-9)*h;
                    u[k]=(unit()*2-1)*h;
                    v[k]=(unit()*2-1)*h;
                    if(i%7==0)p[k]=std::nextafter(std::round(p[k]/h)*h,0.);
                    if(i%17==0)p[k]=-0.;
                }
            }
            Result ref,opt;
            if(i%11==2)opt.q.value=ref.q.value=0;
            NarrowphaseStats a{},b{};
            if(!packet(field,p,u,v,opt.p,opt.u,opt.v,opt.q,a)){
                check(a.sdf_queries==0,"partial fallback");++misses;continue;
            }
            ++hits;
            for(unsigned j=0;j<4;++j) {
                const double x=(j&1)?1.:0.,y=(j&2)?1.:0.;
                const Vec3 next=p+u*x+v*y;
                const auto q=field.scalar(next,b,[](Vec3)->SdfQuery{
                    throw std::runtime_error("accepted ineligible vector lane");
                });
                if(q.value<ref.q.value)ref={q,next,x,y};
            }
            check(a.sdf_queries==4 && b.sdf_queries==4,"counter disagreement");
            check(same(ref.q.value,opt.q.value) && same(ref.p,opt.p) && same(ref.u,opt.u) && same(ref.v,opt.v),
                  "winning point, tie or scalar");
            check(ref.q.base==opt.q.base,"owner identity");
            check(same(ref.q.f,opt.q.f),"fraction words (including signed zero)");
        }
    }
    check(hits>100000 && misses>10000,"vacuous test");
    std::cout<<"verified "<<hits<<" full packets and "<<misses<<" fallbacks\n";
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
