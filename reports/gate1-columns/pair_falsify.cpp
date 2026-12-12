// Held-out deterministic inputs for comparing detached kernels to the pinned reference.
// Write field/semantic outputs and every raw and reduced word, not a timing measurement.
#include "pair_tape.hpp"
#include "sample_alias.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <string_view>

namespace voxics {
struct QueryOptimizationTestAccess {
    static SdfQuery raw(const CollisionShape& s,Vec3 p) {return s.evaluateField(p);}
    static SdfQuery scalar(const CollisionShape& s,Vec3 p) {return s.evaluateScalar(p);}
};
}
namespace {
using namespace prp_tape;
using Access=QueryOptimizationTestAccess;
struct Rng {
    std::uint32_t seed{0xacff6117U};
    unsigned operator()() { seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed; }
    double centered() {return static_cast<double>((*this)())/2147483648.-1.;}
};
void aliasChecks() {
    fixed_work::SampleAliases cache({7,9,2});
    SurfaceSample a{{1,-0.,2},318,12,true};
    std::vector<Contact> v{{a.local_position,{0,1,2},{0,1,0},-.001,318}};
    cache.remember(a,v.size());
    auto alias=[&](Vec3 x,std::uint8_t mask=12){return cache.copy(v,false,x,318,444,mask);};
    demand(!alias({1,0.,2}),"signed zero");
    demand(!alias({std::nextafter(1.,2.),-0.,2}),"one ULP");
    demand(!alias(a.local_position,8),"normal mask");
    demand(alias(a.local_position) && v.back().feature_id==444,"sample alias");
    auto collision=a;
    collision.feature_id+=fixed_work::SampleAliases::slots;
    collision.local_position.x=0;
    v.push_back({collision.local_position,{}, {},0.,collision.feature_id});
    cache.remember(collision,v.size());
    demand(!alias(a.local_position),"hash collision");
    fixed_work::SampleAliases reverse({7,9,2});
    reverse.remember(a,1);
    demand(!reverse.copy(v,true,a.local_position,a.feature_id,444,12),"other direction");
    demand(reverse.copy(v,true,{0,1,2},a.feature_id,444,12) &&
           v.back().feature_id==((Word{1}<<63)|444),"reverse sign");
    fixed_work::SampleAliases huge({2,2,2});
    huge.remember(a,static_cast<std::size_t>(fixed_work::SampleAliases::limit)+1);
    demand(!huge.copy(v,false,a.local_position,318,444,12),"large table");
}
struct Audit {
    std::ofstream out;
    Word pairs{},raw{},retained{},overflows{},invalid{},fields{},reductions{},fallback{},skipped{};
    explicit Audit(const char* path):out(path,std::ios::binary) {out.exceptions(std::ios::badbit|std::ios::failbit);}
    void word(Word x) { write(out,std::array<Word,1>{x}); }
    void vec(Vec3 p) { write(out,std::array<Word,3>{bits(p.x),bits(p.y),bits(p.z)}); }
    void query(const SdfQuery& q) {
        ++fields;
        word(bits(q.distance));vec(q.normal_local);word(static_cast<Word>(q.status));
        word(bits(q.field_value));vec(q.field_gradient);word(q.boundary_normal);
        demand(q.field_probes==q.scalar_field_probes+q.full_field_probes,"field work");
    }
    template<class F>
    ContactManifold snapshot(NarrowphaseStats& s,std::vector<Contact>& witnesses,F&& f) {
        ContactManifold m{};
        try {
            m=f();word(0);
        } catch(const std::runtime_error& e) {
            const std::string_view msg(e.what());
            demand(msg.starts_with("MANIFOLD_PENETRATING_BUCKET_OVERFLOW"),"unknown exception");
            word(msg.size());out.write(msg.data(),static_cast<std::streamsize>(msg.size()));++overflows;
        }
        write(out,semantic(s));
        word(bits(s.max_manifold_history_area_budget_m2));
        word(s.first_invalid_feature);vec(s.first_invalid_query);
        word(bits(s.first_invalid_distance));word(static_cast<Word>(s.first_invalid_status));word(s.first_invalid_reverse);
        word(s.patch_search_limit_hits);word(s.optimized_patches);
        word(m.count);word(witnesses.size());
        for(unsigned i=0;i<m.count;++i)write(out,encode(m.contacts[i]));
        for(const auto& c:witnesses)write(out,encode(c));
        raw+=witnesses.size();retained+=m.count;
        invalid+=s.invalid_gradients+s.saturated_queries+s.projection_failures+s.outside_band_queries;
        demand(s.sdf_queries==s.scalar_field_probes+s.full_field_probes,"pair work");
        return m;
    }
    void exercise(const CollisionShape& a,const CollisionShape& b,double h,Rng& rng) {
        const auto ext=a.gridExtents();
        for(unsigned k=0;k<4096;++k) {
            Vec3 p{};
            for(unsigned j=0;j<3;++j) {
                const double step=h*.5;
                const double f=step*(static_cast<int>(rng()%40)-6);
                switch((k+j*3)%8) {
                    case 0: p[j]=std::nextafter(f,-INFINITY);break;
                    case 1: p[j]=std::nextafter(f,INFINITY);break;
                    case 2: p[j]=f;break;
                    case 3: p[j]=rng.centered()*extent(ext,j);break;
                    case 4: p[j]=rng.centered()*40*h;break;
                    default:p[j]=(rng.centered()+1)*extent(ext,j)*.5;
                }
            }
            query(Access::raw(a,p));query(Access::scalar(a,p));query(a.querySdf(p));
        }
        ManifoldHistory hist{};
        hist.match_distance_m=.05*h;
        std::vector<Contact> w;
        for(unsigned k=0;k<80;++k) {
            const double alpha=k%6?(.5*rng.centered()):0.;
            const double overlap=k%9?(.4*rng.centered()):0.;
            const Vec3 delta{h*(k%5?.75*rng.centered():0.),ext.y-overlap*h,h*(k%4?.5*rng.centered():0.)};
            const Transform base=k%2?Transform{}:Transform{{3.,-7.,8.},axisAngle({3,-2,1},.25)};
            const Transform tb{base.apply(delta),base.rotation*axisAngle({1,3,2},alpha)};
            for(bool reverse:{false,true}) {
                const CollisionBodyView va{&a,base},vb{&b,tb};
                NarrowphaseStats s{};
                const auto* hints=!reverse && hist.previous.count?&hist:nullptr;
                const auto m=snapshot(s,w,[&]{
                    return collide(reverse?vb:va,reverse?va:vb,.35*h,s,.05*h,&w,hints);
                });
                if(!reverse)hist.previous=m;
                ++pairs;
            }
        }
    }
    static double extent(Vec3 e,unsigned j) {return std::max(e[j],.01);}
    void ties(Rng& rng) {
        constexpr std::array<std::size_t,12> sizes={0,1,2,3,4,8,16,39,255,256,257,400};
        const Transform ta{{.1,.1234,-.4},axisAngle({3,-2,5},.1)};
        const std::array<Vec3,10> normals={
            Vec3{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1},
            normalized(Vec3{1.,1.,1.}),normalized(Vec3{-1.,1.,1.}),normalized(Vec3{1.,-1.,1.}),normalized(Vec3{1.,1.,-1.})};
        std::vector<Contact> w;
        for(unsigned test=0;test<1200;++test) {
            const unsigned buckets=1+(rng()%10);
            const bool ties=test%2;
            const std::size_t n=sizes[test%sizes.size()];
            w.clear();
            for(std::size_t i=0;i<n;++i) {
                if(i && rng()%4==0) {
                    auto c=w[rng()%w.size()];
                    if(c.local_a.z==0)c.local_a.z=-c.local_a.z;
                    if(rng()%2)c.feature_id=rng()%32;
                    w.push_back(c);
                } else {
                    const auto coordinate=[&]{return double(int(rng()%9)-4)*.01;};
                    Vec3 p{coordinate(),coordinate(),ties?0.:coordinate()};
                    const double d=(ties && test%3)?-.001:double(int(rng()%5)-2)*.005;
                    const Vec3 normal=normals[rng()%buckets];
                    w.push_back({p,p-normal*d,normal,d,rng()%16});
                }
            }
            NarrowphaseStats s{};
            const auto m=snapshot(s,w,[&]{return reduceContacts(w,ta,s,.005);});
            ++reductions;if(n>256)++fallback;
            if(!m.count){++skipped;continue;}
            ManifoldHistory history{m,.005};
            NarrowphaseStats hs{};
            snapshot(hs,w,[&]{return reduceContacts(w,ta,hs,.005,&history);});++reductions;
        }
    }
};
}
int main(int argc,char** argv)try {
    demand(argc==2,"usage: pair_falsify OUT");
    aliasChecks();
    Audit audit(argv[1]);Rng rng;
    for(int i=0;i<6;++i) {
        const double h=std::array<double,6>{.1,.075,.125,.0625,.03,.375}[i];
        const IVec3 dims=std::array<IVec3,6>{IVec3{1,1,1},{3,5,7},{8,3,8},{16,2,13},{7,7,7},{10,5,4}}[i];
        BrickMap ma(dims,h),mb(dims,h);
        for(int z=0;z<dims.z;++z)for(int y=0;y<dims.y;++y)for(int x=0;x<dims.x;++x) {
            if(i<2 || (i==2 && (x<=2 || z<2)) || (i==3 && (x+z)%4) ||
               (i==4 && (x==0 || y==0 || z==0 || x==dims.x-1 || y==dims.y-1 || z==dims.z-1)) ||
               (i==5 && rng()%3))ma.setVoxel(x,y,z,1);
            if(i<3 || rng()%5)mb.setVoxel(x,y,z,1);
        }
        audit.exercise(CollisionShape(ma),CollisionShape(mb),h,rng);
    }
    audit.ties(rng);
    demand(audit.overflows && audit.raw && audit.retained && audit.fallback,"missing control");
    std::cout<<"pairs "<<audit.pairs<<" fields "<<audit.fields<<" reductions "<<audit.reductions
             <<" raw "<<audit.raw<<" retained "<<audit.retained<<" overflows "<<audit.overflows
             <<" invalid "<<audit.invalid<<" large "<<audit.fallback<<'\n';
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
