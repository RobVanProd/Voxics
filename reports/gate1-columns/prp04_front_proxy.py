"""Only used by a detached disposable substep replay of previously observed A starts."""
PRE=r"""
#include "prp04_front.hpp"
#include "prp04_patch.hpp"
namespace voxics::p4 {
inline bool signs(unsigned mode,const Body& a,const Body& b,const ContactManifold& m,double h){
    if(mode==1)return true;
    bool opening=false,closing=false;
    for(unsigned i=0;i<m.count;++i){
        const auto& p=m.contacts[i];
        const auto ra=rotate(a.orientation,p.local_a-a.local_com);
        const auto rb=rotate(b.orientation,p.local_b-b.local_com);
        const double v=h*linked_dispatch::speed(a,b,p);
        if(mode==2){
            const auto curvature=[](const Body& body,Vec3 r){
                return length(cross(body.angular_velocity,cross(body.angular_velocity,r)));
            };
            const double err=(h*h*.5)*(curvature(a,ra)+curvature(b,rb));
            opening|=v>err;closing|=v< -err;
        }else{
            const auto qa=integrateOrientation(a.orientation,a.angular_velocity,h);
            const auto qb=integrateOrientation(b.orientation,b.angular_velocity,h);
            const auto ua=rotate(qa,p.local_a-a.local_com);
            const auto ub=rotate(qb,p.local_b-b.local_com);
            const auto delta=h*(a.linear_velocity-b.linear_velocity)+(ua-ra)-(ub-rb);
            const double y=dot(delta,p.normal);
            opening|=v>0 && y>0;closing|=v<0 && y<0;
        }
    }
    return opening && closing;
}
} // namespace voxics::p4
"""
REQUEST=r"""
                    if(mode && ((inspect && p4::front(a,b,margin,quantum,h,
                         config_.penetration_slop_m,raw,manifold) && p4::signs(mode,a,b,manifold,h)) ||
                         (!plane && !history_view && manifold.count==3 &&
                          p4::firstPatch(a,b,margin,quantum,h,manifold)))){
                        output.blind=true;
                        std::cout<<"B,"<<substep<<','<<a.id<<','<<b.id<<'\n';
                    }
"""
