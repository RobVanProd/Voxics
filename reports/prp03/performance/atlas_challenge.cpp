// Independent endpoint and ordinary sample proof, not World/Gate 1.
// Compare against the original full field, not the patch lookup helper or a
// rounded tolerance. The test deliberately synthesizes nonphysical fields.
#include "atlas_samples.hpp"
#include <array>
#include <bit>
#include <cfenv>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace voxics {
namespace {
using Bits=std::uint64_t;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
bool same(double x,double y){return std::bit_cast<Bits>(x)==std::bit_cast<Bits>(y);}
bool same(Vec3 a,Vec3 b){return same(a.x,b.x)&&same(a.y,b.y)&&same(a.z,b.z);}
bool same(const SdfQuery& a,const SdfQuery& b){
    return a.status==b.status&&a.boundary_normal==b.boundary_normal&&same(a.distance,b.distance)
        &&same(a.normal_local,b.normal_local)&&same(a.field_value,b.field_value)&&same(a.field_gradient,b.field_gradient);
}
unsigned scramble(unsigned x) {
    x^=x>>16;x*=0x7feb352dU;x^=x>>15;x*=0x846ca68bU;return x^(x>>16);
}
unsigned state=0x3741438U;
unsigned next(){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
double rnd(){return double(next())*0x1p-32;}
int pattern(int t,int x,int y,int z) {
    const auto n=scramble(2767u*unsigned(x)+773u*unsigned(y)+17u*unsigned(z));
    switch(t){
    case 0: return 2*(y-5);
    case 1: return x-3*y+z+4;
    case 2: return std::clamp(std::min({x,y,z})-4,-20,20);
    case 3: return -3+(x&1); // Symmetric derivative exactly zero despite nonzero slope.
    case 4: return 0;
    case 5: return (z-3)*((x+y)%3==0?0:1);
    case 6: return int(n%63)-31;
    case 7: return int(n%65)-32; // Includes nonrepresentable signed endpoints.
    case 8: return x==5?-64:64; // Always outside the bank encoding.
    case 9: return x==1||z==2?0:-int(n%7);
    case 10:return -2*std::max(0,std::min({x,y,z,10-x,10-y,10-z}));
    default:return std::clamp(x-5,-2,2)*std::clamp(y-6,-2,2)*std::clamp(z-5,-2,2);
    }
}
double coordinate(unsigned i) {
    static constexpr double marks[]={-0.,0.,1.,-3.,13.,0x1p-11,1-0x1p-11,2.5,9.75,-.5};
    if(i%4==0)return (rnd()*16-3);
    if(i%4==1)return double(int(next()%12)-1)+rnd();
    double x=marks[next()%std::size(marks)];
    return i%4==2?x:std::nextafter(x,(i&4)?INFINITY:-INFINITY);
}
struct Answer {double u,v;unsigned limit;};
struct Tally {
    unsigned samples{},accepted{},rejected{},patches{},solved{},declined{},limits{},negatives{},
             unsafe{},terminals{},zero{},repairs{},saturated{},changes{};
};
}
struct QueryOptimizationTestAccess {
    static void rebuild(CollisionShape& s,int mode) {
        // Entirely replace the cells, including halo. No assumptions about
        // the shape's true occupancy or geometric proof use these samples.
        const auto table=s.table_dimensions_;
        s.sdf_bricks_.clear();
        s.sdf_table_.assign(std::size_t(table.x*table.y*table.z),-1);
        for(int z=-1;z<=1;++z)for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
            const unsigned k=unsigned(x+2+table.x*(y+2+table.y*(z+2)));
            s.sdf_table_.at(k)=int(s.sdf_bricks_.size());
            auto& cell=s.sdf_bricks_.emplace_back();
            for(int c=0;c<12;++c)for(int b=0;b<12;++b)for(int a=0;a<12;++a)
                cell.values[unsigned(a+12*b+144*c)]=std::int8_t(pattern(mode,x*8+a-2,y*8+b-2,z*8+c-2));
        }
        atlas::rebuild(s.bank_,s.dimensions_,table,s.sdf_bricks_,s.sdf_table_,true);
        check(s.bank_.size()==4096,"bank length");
    }

    __attribute__((noinline,optimize("no-tree-vectorize")))
    static Answer reference(const CollisionShape& shape,Vec3 o,Vec3 a,Vec3 b,double rate) {
        // Plain scalar full-field evaluations throughout; no certificate,
        // no code or lookup from the trial implementation.
        double u=.5,v=.5;
        auto read=[&](double i,double j){return shape.evaluateField(o+a*i+b*j);};
        auto q=read(u,v);
        for(unsigned k=0;k<4;++k) {
            const double i=(k&1)?1.:0.,j=(k&2)?1.:0.;
            auto candidate=read(i,j);
            if(candidate.field_value<q.field_value){q=candidate;u=i;v=j;}
        }
        for(int step=0;step<8;++step) {
            if(q.status!=SdfStatus::Valid)return {u,v,0};
            const auto du=dot(q.field_gradient,a),dv=dot(q.field_gradient,b);
            auto alpha=rate;
            bool accepted=false;
            for(int k=0;k<8;++k) {
                const double x=std::clamp(u-alpha*du,0.,1.),y=std::clamp(v-alpha*dv,0.,1.);
                const auto s=x-u,t=y-v;
                if(s*s+t*t<1e-16)return {u,v,0};
                auto r=read(x,y);
                if(r.field_value<=q.field_value+1e-4*(du*s+dv*t)) {
                    q=r;u=x;v=y;accepted=true;break;
                }
                alpha*=.5;
            }
            if(!accepted)return {u,v,1};
        }
        return {u,v,1};
    }

    static void run(Tally& total,double h){
        BrickMap map({5,5,5},h);
        CollisionShape shape(map);
        SurfacePatch patch{};
        SurfaceSample marker{};
        for(int mode=0;mode<12;++mode){
            auto old=shape.bank_;
            rebuild(shape,mode);
            if(!old.empty()) {
                check(old!=shape.bank_,"stale bank after rebuild");++total.changes;
            }
            const double s=.5*h;
            for(unsigned n=1;n<=64;++n){
                atlas::Request requests;
                atlas::Samples samples;
                std::array<Answer,64> want{};
                const auto compare=[&]{
                    auto live=atlas::sample(samples,shape.bank_,h,s);
                    for(unsigned i=0;i<samples.size;++i) {
                        const auto prior=shape.evaluateField(samples.at(i));
                        ++total.samples;
                        if(mode==8||mode==3||mode==4)check(!(live&(1u<<i)),"invalid sample admitted");
                        if(mode==3 && prior.status==SdfStatus::DegenerateGradient)++total.unsafe;
                        if(mode==8)++total.saturated;
                        if(mode==4)++total.zero;
                        if(!(live&(1u<<i))){++total.rejected;continue;}
                        const auto got=samples.get(i);
                        check(same(got,prior),"sample word mismatch");
                        ++total.accepted;
                        auto bad=got;bad.distance=std::nextafter(got.distance,INFINITY);
                        check(!same(bad,prior),"sample negative");
                        ++total.negatives;
                        if(prior.field_value<0)++total.repairs;
                    }
                    samples.size=0;
                };
                double rate=1./h;
                unsigned count=0;
                for(unsigned i=0;i<n;++i){
                    const auto o=Vec3{coordinate(i+n),coordinate(2*i+n),coordinate(3*i+n)}*s;
                    const auto r=[&]{return 2*rnd()-1;};
                    Vec3 a=Vec3{r(),r(),r()}*h,b=Vec3{r(),r(),r()}*h;
                    if(i%4==0){a={-0.,h,0};b={0,-0.,h};}
                    if(i%4==1){a={0,0,h};b={h,0,0};}
                    if(i%8==2){a={h*1e-8,0,0};b={0,h*1e-8,0};}
                    samples.add(marker,o);
                    if(samples.size==8)compare();
                    requests.push(patch,o,a,b);
                    want[i]=reference(shape,o,a,b,rate);
                }
                if(samples.size)compare();
                NarrowphaseStats stats{};
                atlas::solve(requests,shape.bank_,h,s,rate,stats);
                check(stats.sdf_queries==stats.scalar_field_probes+stats.full_field_probes,"bad probe total");
                for(unsigned i=0;i<n;++i) {
                    ++total.patches;
                    const auto u=requests.u[i],v=requests.v[i];
                    if(u<0) {++total.declined;continue;}
                    ++total.solved;count+=want[i].limit;
                    if(want[i].limit)++total.limits;
                    else ++total.terminals;
                    check(same(u,want[i].u)&&same(v,want[i].v),"UV word mismatch");
                    check(!same(std::nextafter(u,INFINITY),want[i].u),"one ulp challenge");
                    ++total.negatives;
                }
                check(count==stats.patch_search_limit_hits,"changed search limit");
            }
        }
        atlas::rebuild(shape.bank_,{7,5,5},shape.table_dimensions_,shape.sdf_bricks_,shape.sdf_table_,true);
        check(shape.bank_.empty(),"oversized target");
        atlas::rebuild(shape.bank_,shape.dimensions_,shape.table_dimensions_,shape.sdf_bricks_,shape.sdf_table_,false);
        check(shape.bank_.empty(),"disabled retained data");
    }
};
void challenge() {
    check(atlas::supported(),"unsupported ISA");
    check(std::fegetround()==FE_TONEAREST,"wrong environment");
    Tally t{};
    for(double h:{0x1p-16,.1,std::nextafter(.1,0.),.125,1.,0x1p16})QueryOptimizationTestAccess::run(t,h);
    check(t.accepted>10000&&t.rejected>10000&&t.unsafe>1000&&t.solved>10000&&t.limits>1000
          &&t.repairs>1000&&t.changes==66&&t.negatives==t.accepted+t.solved,"insufficient challenge coverage");
    std::cout<<"samples "<<t.samples<<" accepted "<<t.accepted<<" declined "<<t.rejected
        <<" negative_values "<<t.repairs<<" central_zero "<<t.unsafe<<" flat "<<t.zero<<" saturated "<<t.saturated
        <<" searches "<<t.patches<<" solved "<<t.solved<<" fallback "<<t.declined<<" terminal "<<t.terminals
        <<" limits "<<t.limits<<" negatives "<<t.negatives<<" changes "<<t.changes
        <<" scratch_bytes "<<sizeof(atlas::Request)<<' '<<sizeof(atlas::Motion)
        <<' '<<sizeof(atlas::Samples)<<'\n';
}
}
int main()try {voxics::challenge();return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
