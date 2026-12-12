// Exercise the generated scalar address logic without relying on solver convergence.
#include <algorithm>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

using namespace voxics;
struct Block {std::array<std::int8_t,1728> values{};};
using Field=fixed_work::PatchField<std::vector<Block>>;

namespace {
std::uint64_t bits(double v){return std::bit_cast<std::uint64_t>(v);}
bool same(fixed_work::Trial a,fixed_work::Trial b) {
    return bits(a.value)==bits(b.value)&&bits(a.f.x)==bits(b.f.x)&&bits(a.f.y)==bits(b.f.y)
           &&bits(a.f.z)==bits(b.f.z)&&a.base==b.base;
}
template<class F>
fixed_work::Trial reference(const Field& field,Vec3 p,F fallback) {
    if(!field.eligible)return {fallback(p).field_value,{},{}};
    const auto u=p/field.spacing;
    IVec3 cell{},b{};
    Vec3 f{};
    for(unsigned j=0;j<3;++j){
        if(!(u[j]>=-16 && u[j]<=2*field.dimensions[j]+32))return {fallback(p).field_value,{},{}};
        cell[j]=int(std::floor(u[j]));
        f[j]=u[j]-double(cell[j]);
        b[j]=2+int(std::floor(cell[j]/8.));
        if(b[j]>=field.table[j])return {fallback(p).field_value,{},{}};
    }
    const auto id=field.owners.at(b.x+field.table.x*(b.y+field.table.y*b.z));
    if(id<0)return {fallback(p).field_value,{},{}};
    const auto j=cell-IVec3{8*(b.x-2),8*(b.y-2),8*(b.z-2)}+IVec3{2,2,2};
    const auto* base=field.bricks.at(id).values.data()+j.x+12*j.y+144*j.z;
    double sum=0;
    for(int n=0;n<8;++n){
        const auto w=(n&1?f.x:1-f.x)*(n&2?f.y:1-f.y)*(n&4?f.z:1-f.z);
        sum+=w*base[(n&1)+12*((n>>1)&1)+144*(n>>2)];
    }
    sum*=.25*field.h;
    if(sum<=-field.cap||sum>=field.cap)return {sum,{},{}};
    return {sum,f,base};
}
}

int main(){
    std::mt19937_64 rng(0x457d3496);
    std::vector<Block> blocks(7);
    for(auto& b:blocks)for(auto& c:b.values)c=std::int8_t(int(rng()%129)-64);
    blocks.front().values.fill(-64);blocks.back().values.fill(64);
    std::vector<std::int32_t> ids(8*7*6);
    for(auto& n:ids)n=int(rng()%8)-1;
    const auto fallback=[](Vec3){SdfQuery q;q.field_value=321.125;return q;};
    std::uint64_t total=0,source=0,hits=0,changed=0,invalid=0,clamp=0;
    for(const auto h:{.1,0x1.p-16,.75,2.,0x1.p16}) {
        Field field{h,.5*h,{16,12,8},{8,7,6},blocks,ids,true};
        R7_ADDRESS_SETUP
        NarrowphaseStats stats;
        Vec3 p{};
        for(unsigned i=0;i<160000;++i) {
            if(i%16==0) {
                for(unsigned j=0;j<3;++j) {
                    const auto k=int(rng()%(field.dimensions[j]*2+31))-15;
                    p[j]=k*field.spacing;
                }
            }
            if(i%16<=5) {
                const auto a=i%3;
                const auto t=i%16;
                if(t==1||t==2)p[a]=std::nextafter(p[a],(t==1?INFINITY:-INFINITY));
                if(t==3)p[a]=std::copysign(0.,(rng()&1)?-1.:1.);
                if(t==4)p[a]=std::nextafter(0.,-INFINITY);
                if(t==5)p[a]=std::ldexp(.25,int(rng()%32)-20)*h;
            } else if(i%16<=12) {
                for(unsigned j=0;j<3;++j)p[j]+=(int(rng()%101)-50)*h*.00035;
            } else {
                for(unsigned j=0;j<3;++j)p[j]=(int(rng()%481)-120)*h*.0625;
            }
            const auto a=reference(field,p,fallback);
            const auto q=R7_ADDRESS_TEST;
            if(!same(a,q))throw std::runtime_error("trial identity at "+std::to_string(i));
            if(q.value==321.125)++invalid;
            else if(!q.base)++clamp;
            auto wrong=q;
            wrong.value=std::nextafter(q.value,INFINITY);
            if(same(a,wrong))throw std::runtime_error("insensitive scalar");
            ++changed;
            if(q.base) {
                ++source;
                wrong=q;
                wrong.base=q.base+1;
                if(same(a,wrong))throw std::runtime_error("insensitive address");
                ++hits;
            }
            ++total;
        }
    }
    if(!invalid||!source||!clamp)throw std::runtime_error("missing edge cases");
    std::cout<<total<<' '<<source<<' '<<invalid<<' '<<clamp<<' '<<changed<<' '<<hits<<'\n';
}
