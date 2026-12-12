// Independent reference: use the same field codes with no direct view.
#include "pair_tape.hpp"
#include "direct_tile.hpp"
#include <chrono>
#include <cmath>
#include <iostream>

namespace voxics {
struct QueryOptimizationTestAccess {
    static auto query(const CollisionShape& s,Vec3 p) {return s.evaluateField(p);}
    static auto& view(CollisionShape& s) {return s.direct_;}
    static bool build(CollisionShape& s) {
        return s.direct_.build(s.dimensions_,s.table_dimensions_,s.sdf_table_,s.sdf_bricks_);
    }
    static bool rejectMissing(CollisionShape& s) {
        const auto t=s.table_dimensions_;
        s.sdf_table_[1+t.x*(1+t.y)]=-1;
        return !build(s) && s.direct_.nodes.empty();
    }
    static bool rejectConflict(CollisionShape& s) {
        const auto t=s.table_dimensions_;
        const auto id=s.sdf_table_.at(2+t.x*(2+2*t.y));
        auto& item=s.sdf_bricks_.at(id).values.at(2+12*(2+12*2));
        item=item==0 ? 1:0; // (0,0,0) also in the neighbors' halos.
        return !build(s) && s.direct_.nodes.empty();
    }
};
} // namespace voxics

namespace {
using namespace prp_tape;
using Tile=fixed_work::DirectTile;
using A=QueryOptimizationTestAccess;
bool equal(const SdfQuery& x,const SdfQuery& y) {
    const auto vec=[](Vec3 p){return std::array{bits(p.x),bits(p.y),bits(p.z)};};
    return x.status==y.status && bits(x.distance)==bits(y.distance) &&
           vec(x.normal_local)==vec(y.normal_local) && x.boundary_normal==y.boundary_normal &&
           bits(x.field_value)==bits(y.field_value) && vec(x.field_gradient)==vec(y.field_gradient);
}
}
int main() try {
    using Clock=std::chrono::steady_clock;
    Word guarded=0,sparse=0,capacity=0,failed=0,cached=0,shapes=0,work=0,setup=0;
    for(const double h:{0x1p-16,.1,.25,0x1p16}) {
        BrickMap seed({2,2,2},h);
        seed.setVoxel(0,0,0,1);
        CollisionShape shape(seed);
        for(int n:{5,1,4,8,9,3}) {
            BrickMap map({n,n,n},h);
            for(int x=0;x<n;++x)for(int y=0;y<n;++y)for(int z=0;z<n;++z)
                if((x+y*7+z*13)%9!=5)map.setVoxel(x,y,z,1);
            for(auto mode:{CollisionFieldBuild::Reference,CollisionFieldBuild::ReuseCompletedHalos,
                           CollisionFieldBuild::ReuseHalosAndTreeBounds}) {
                shape.rebuild(map,mode);
                ++shapes;
                const bool present=!A::view(shape).nodes.empty();
                demand(present==(n<=8),"wrong build disposition");
                auto other=shape;
                const auto before=other.memoryBytes();
                A::view(other).clear();
                if(present) {
                    ++cached;
                    auto bytes=A::view(shape).nodes.capacity();
                    demand(bytes==before-other.memoryBytes(),"bad reported bytes");
                    capacity=std::max(capacity,Word(bytes));
                    const auto start=Clock::now();
                    for(unsigned i=0;i<16;++i)demand(A::build(shape),"repeated construction");
                    const auto end=Clock::now();
                    setup+=std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count();
                    work+=16;
                    auto altered=shape;
                    demand(A::rejectConflict(altered),"halo conflict");
                    altered=shape;
                    demand(A::rejectMissing(altered),"missing owner");
                    failed+=2;
                    demand(!A::view(shape).nodes.empty(),"wrong copy owner");
                }
                auto challenge=[&](Vec3 p) {
                    auto normal=A::query(shape,p);
                    auto ref=A::query(other,p);
                    demand(equal(normal,ref),"direct field differs");
                    normal.distance=std::nextafter(normal.distance,INFINITY);
                    demand(!equal(normal,ref),"missed coordinate error");
                    auto u=p/(.5*h);
                    if(present&&Tile::contains(u))++guarded;
                    else ++sparse;
                };
                for(int j=-4;j<16;++j)for(int k=-4;k<16;++k)for(int i=-4;i<16;++i) {
                    const double a=i*(.5*h),b=j*(.5*h),c=k*(.5*h);
                    challenge({a,b,c});
                    challenge({std::nextafter(a,-INFINITY),std::nextafter(b,INFINITY),c});
                    challenge({a+.1523*h,b+.237*h,c+.45*h});
                }
                challenge({-0.,+0.,-0.});challenge({0.,-0.,+0.});
            }
        }
    }
    demand(!Tile::contains({NAN,0,0}) && !Tile::contains({0,-INFINITY,0}),"unsupported coordinate");
    std::cout<<"{\"shapes\":"<<shapes<<",\"cached\":"<<cached<<",\"capacity_max\":"<<capacity
             <<",\"handle\":"<<sizeof(Tile)<<",\"guarded\":"<<guarded<<",\"forced_sparse\":"<<sparse
             <<",\"rejected\":"<<failed<<",\"build_count\":"<<work
             <<",\"build_ns\":"<<setup<<"}\n";
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
