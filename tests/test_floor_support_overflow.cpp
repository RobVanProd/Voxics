#include "voxics/brickmap.hpp"
#include "voxics/collision.hpp"
#include "../src/floor_support_query.hpp"
#include <stdexcept>

using namespace voxics;
int main() {
    BrickMap slab({12,1,12},.1);
    for(int z=0;z<12;++z)for(int x=0;x<12;++x)slab.setVoxel(x,0,z,1);
    const CollisionShape shape(slab);
    const Transform pose{{0,-.0006,0},axisAngle({0,0,1},.005)*axisAngle({1,0,0},-.004)};
    const CollisionBodyView view{&shape,pose,false};
    detail::FloorSupportQuery query;
    query.collect=true;
    NarrowphaseStats ordinary,checked;
    const auto stock=collideInfinitePlane(view,{},true,.015,ordinary,.005);
    const auto bounded=detail::discoverInfinitePlane(view,{},true,.015,checked,.005,nullptr,&query);
    if(!query.overflow || query.count || bounded.count!=stock.count ||
       checked.analytic_queries!=ordinary.analytic_queries || checked.candidate_contacts!=ordinary.candidate_contacts)
        throw std::runtime_error("bounded floor-support capture did not refuse large witness sets");
    for(unsigned i=0;i<stock.count;++i)if(stock.contacts[i].feature_id!=bounded.contacts[i].feature_id ||
       stock.contacts[i].separation!=bounded.contacts[i].separation)
        throw std::runtime_error("overflow altered stock manifold");
}
