// Exact original private routine versus a detached row receiving the two
// anchor arms as arguments. Never advances a World.
#include "post_tape.hpp"
#include <iostream>
namespace voxics {
struct Cycle5PositionTestAccess {
    using Delta=World::PositionRowCorrection;
    static auto project(const auto&... args){return World::projectPositionRow(args...);}
};
}
namespace {
using namespace prp_post;
using Access=Cycle5PositionTestAccess;
using PositionRowCorrection=Access::Delta;
#include "position.hpp"
struct Rng {
    unsigned x=0xc5570291;
    double s(){x^=x<<13;x^=x>>17;x^=x<<5;return x/2147483648.-1;}
    Vec3 v(){return {s(),s(),s()};}
};
auto bytes(const auto& p) {
    Packet a;
    a.add(p.translation_a);a.add(p.translation_b);a.add(p.rotation_a);a.add(p.rotation_b);
    a.add(p.virtual_separation);a.add(p.scalar_correction);a.add(p.max_surface_motion);a.add(Word(p.active));
    return a.x;
}
}
int main()try {
    Rng rnd;WorldConfig cfg;
    Body a,b;
    Word active=0,opened=0,closed=0,cap=0,changed=0,equal=0;
    for(unsigned i=0;i<131072;++i) {
        a.is_static=i%7==0;b.is_static=i%11==1 && !a.is_static;
        for(auto* body:{&a,&b}) {
            body->local_com=rnd.v();body->orientation=integrateRotation({},rnd.v()*2);
            body->inv_mass=body->is_static?0.:1.1+rnd.s();
            body->inv_inertia_local=Mat3{{2+rnd.s(),.05,.1,.05,2+rnd.s(),-.1,.1,-.1,2+rnd.s()}}*body->inv_mass;
        }
        const auto ia=a.worldInverseInertia(),ib=b.worldInverseInertia();
        Contact c;c.normal=normalized(rnd.v());c.local_a=rnd.v();c.local_b=rnd.v();
        const double slop=-cfg.penetration_slop_m;
        c.separation=i%5==0?slop:(i%5==1?std::nextafter(slop,-1.):rnd.s()*.05);
        Vec3 da{},db{},wa{},wb{};
        if(i%4) {
            da=rnd.v()*.006;db=rnd.v()*.006;wa=rnd.v()*.005;wb=rnd.v()*.005;
        }
        const auto ra=rotate(a.orientation,c.local_a-a.local_com),rb=rotate(b.orientation,c.local_b-b.local_com);
        const auto actual=Access::project(a,b,c,ia,ib,da,db,wa,wb,2.,2.1,cfg);
        const auto modified=projectPositionRow(a,b,c,ia,ib,da,db,wa,wb,2.,2.1,cfg,ra,rb);
        demand(bytes(actual)==bytes(modified),"rotated arms changed correction");
        const auto wrong=projectPositionRow(a,b,c,ia,ib,da,db,wa,wb,2.,2.1,cfg,-ra,rb);
        changed+=bytes(wrong)!=bytes(actual);
        active+=actual.active;
        equal+=actual.virtual_separation==slop;
        closed+=c.separation>=slop && actual.active;
        opened+=c.separation<slop && !actual.active;
        cap+=actual.max_surface_motion>=cfg.max_position_surface_motion_m-1e-14;
    }
    demand(active && opened && closed && cap && changed && equal,"incomplete challenge");
    std::cout<<"checked=131072 active="<<active<<" opened="<<opened<<" closed="<<closed
             <<" equality="<<equal<<" surface_cap="<<cap<<" reversed_caught="<<changed<<'\n';
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
