#include "voxics/math.hpp"
#include <iostream>
#include <stdexcept>

using namespace voxics;
static void require(bool ok,const char* label) { if(!ok)throw std::runtime_error(label); }
int main() {
    try {
        require(length(cross({1,0,0},{0,1,0})-Vec3{0,0,1})<1e-14,"right handed cross product");
        const Mat3 m{{4,1,2,1,3,0,2,0,5}};
        const Mat3 id=m*inverse(m);
        for(int r=0;r<3;++r)for(int c=0;c<3;++c)
            require(std::abs(id(r,c)-(r==c?1.0:0.0))<1e-12,"full matrix inverse");
        const Quat q=axisAngle({0,1,0},0.72);
        const Vec3 p{0.12,-3.4,5.6};
        require(length(inverseRotate(q,rotate(q,p))-p)<1e-12,"rotation inverse");
        require(length(rotationMatrix(q)*p-rotate(q,p))<1e-12,"rotation matrix");
        const Transform t{{4,5,6},q};
        require(length(t.inverse(t.apply(p))-p)<1e-12,"transform inverse");
        const Quat q2=integrateOrientation({}, {0,2,0},0.36);
        require(length(rotate(q2,p)-rotate(q,p))<1e-12,"world angular integration");
        bool caught=false; try { (void)normalized(Vec3{}); } catch(const std::domain_error&) { caught=true; }
        require(caught,"invalid gradient must surface");
        std::cout<<"PASS math: full tensor, transforms, angular integration, invalid-normal rejection\n";
        return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL math: "<<e.what()<<'\n'; return 1; }
}
