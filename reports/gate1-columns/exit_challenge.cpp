// Additional held-out transfer: compare complete query outcomes near a
// half-grid face even for synthetic (non-gradient) outgoing directions.
#include "pair_tape.hpp"
#include <cmath>
#include <iostream>
#include <limits>

namespace voxics {
struct QueryOptimizationTestAccess {
    static SdfQuery raw(const CollisionShape& s,Vec3 p){return s.evaluateField(p);}
    static SdfQuery project(const CollisionShape& s,Vec3 p,const SdfQuery& r){return s.projectInside(p,r);}
};
}
namespace {
using namespace prp_tape;
struct Rng {
    unsigned state{0xe1028775};
    double unit(){state^=state<<13;state^=state>>17;state^=state<<5;return state/4294967296.;}
};
struct Challenge {
    std::ofstream out;
    Rng rng;
    Word count{},certified{},invalid{},synthetic{};
    explicit Challenge(const char* path):out(path,std::ios::binary){out.exceptions(std::ios::badbit|std::ios::failbit);}
    void check(const CollisionShape& shape,Vec3 p,const SdfQuery& r) {
        const auto q=QueryOptimizationTestAccess::project(shape,p,r);
        demand(q.field_probes==q.scalar_field_probes+q.full_field_probes,"count mismatch");
        if(q.status!=SdfStatus::Valid)++invalid;
        if(r.status==SdfStatus::Valid && r.field_value<0 && !r.boundary_normal && !q.projection_probes)
            ++certified;
        ++count;
        write(out,std::array<Word,10>{bits(q.distance),bits(q.normal_local.x),bits(q.normal_local.y),
              bits(q.normal_local.z),bits(q.field_value),bits(q.field_gradient.x),bits(q.field_gradient.y),
              bits(q.field_gradient.z),static_cast<Word>(q.status),q.boundary_normal});
    }
    void run(double h) {
        const IVec3 dims{6,5,7};
        BrickMap m(dims,h);
        for(int z=0;z<dims.z;++z)for(int y=0;y<dims.y;++y)for(int x=0;x<dims.x;++x)
            if(z==0 || y==0 || x==0 || (z!=3 && (x+y+z)%5!=4))m.setVoxel(x,y,z,1);
        CollisionShape shape(m);
        const double spacing=.5*h;
        constexpr double special[]={0.,1e-9,1e-8,.0059999,.006,.006001,.03,.2,.467,.48,.75,1.};
        const auto unit=[&](int j){return j%3?rng.unit():special[unsigned(rng.unit()*std::size(special))];};
        for(int k=0;k<80000;++k) {
            Vec3 p{};
            for(int j=0;j<3;++j) {
                p[j]=(int(rng.unit()*dims[j]*2)+unit(k+j))*spacing;
                if(k%11==0)p[j]=std::nextafter(p[j],k%2?INFINITY:-INFINITY);
            }
            SdfQuery q=QueryOptimizationTestAccess::raw(shape,p);
            check(shape,p,q);
            if(q.status!=SdfStatus::Valid || !(q.field_value<0) || q.boundary_normal)continue;
            const int i=k%3;
            for(int sign:{-1,1}) {
                Vec3 n{};
                n[i]=sign;
                n[(i+1)%3]=(unit(k)-.5)*.9;
                n[(i+2)%3]=(unit(k+1)-.5)*.9;
                q.normal_local=normalized(n);
                check(shape,p,q);++synthetic;
            }
        }
    }
};
}
int main(int argc,char** argv)try {
    demand(argc==2,"usage: exit_challenge FILE");
    Challenge c(argv[1]);
    for(double h:{.0001,.03125,.1,.3,1.,13.})c.run(h);
    std::cout<<"queries="<<c.count<<" synthetic="<<c.synthetic<<" rejected="<<c.invalid
             <<" certified="<<c.certified<<'\n';
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
