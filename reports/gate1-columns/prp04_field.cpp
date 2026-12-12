// Read-only public field samples. This process has no World or constraint solver.
#include "voxics/collision.hpp"
#include <iostream>
#include <iomanip>
#include <stdexcept>
using namespace voxics;
int main() {
    std::cout<<std::setprecision(17);
    int cells,n;
    while(std::cin>>cells>>n){
        BrickMap m({5,5,5},.1);
        if(cells<1 || cells>125 || n<1)throw std::runtime_error("bad input");
        for(int j=0;j<cells;++j){
            int x,y,z;
            if(!(std::cin>>x>>y>>z))throw std::runtime_error("bad cell");
            m.setVoxel(x,y,z,1);
        }
        CollisionShape s(m);
        for(int j=0;j<n;++j){
            Vec3 p;
            if(!(std::cin>>p.x>>p.y>>p.z))throw std::runtime_error("bad point");
            const auto q=s.querySdf(p);
            auto v=q.normal_local;
            std::cout<<unsigned(q.status)<<' '<<q.distance<<' '<<v.x<<' '<<v.y<<' '<<v.z<<' '<<q.field_value<<'\n';
        }
    }
    return std::cin.eof()?0:1;
}
