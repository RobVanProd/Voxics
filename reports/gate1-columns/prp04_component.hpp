// C13 projection helper, embedded in a generated, non-world replay only.
// Pure admission data are current transforms, impulses and contact samples.
// Counterfactual check of covered / slipping support is report-only.
#pragma once
#include "prp04_front.hpp"
#include "prp04_patch.hpp"

namespace voxics::c13 {
struct Sample { BodyId a,b; Contact p; };
struct Request { BodyId a,b; };
struct Audit { unsigned step; std::vector<BodyId> ids; };

inline Vec3 delta(const Body& b,Vec3 local,double dt){
    const auto r=local-b.local_com;
    return dt*b.linear_velocity+
           (rotate(integrateOrientation(b.orientation,b.angular_velocity,dt),r)
            -rotate(b.orientation,r));
}

// COM is at the origin relative to its own moving anchor set. Count
// only nondegenerate projected triangles (one-point and line supports
// are not a footprint with area). No tolerance can change admission.
inline bool covered(const Body& b,const std::vector<Vec3>& points,double dt) {
    const auto turn=integrateOrientation(b.orientation,b.angular_velocity,dt);
    const auto area=[](Vec3 a,Vec3 p){return a.x*p.z-a.z*p.x;};
    std::vector<Vec3> arms;
    for(const auto& p:points)arms.push_back(rotate(turn,p-b.local_com));
    for(std::size_t i=0;i<arms.size();++i)
        for(std::size_t j=i+1;j<arms.size();++j)
            for(std::size_t k=j+1;k<arms.size();++k){
                const double a=area(arms[i],arms[j]),v=area(arms[j],arms[k]),w=area(arms[k],arms[i]);
                if(std::abs(a+v+w)>1.e-14 &&
                  ((a>=0 && v>=0 && w>=0) || (a<=0 && v<=0 && w<=0)))return true;
            }
    return false;
}
} // namespace voxics::c13
