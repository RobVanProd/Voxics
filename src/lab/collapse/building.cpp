#include "voxics/lab/collapse/building.hpp"

#include <algorithm>
#include <stdexcept>

namespace voxics::lab::collapse {
namespace {
// Recenter an exact tiling of the voxel union. Collision never fills the
// empty part of the piece's bounds. The map supplies mass and full inertia.
Part makePart(int n,Kind kind,int parent,const std::vector<Run>& runs) {
    IVec3 lo=runs.front().lo,hi=runs.front().hi;
    for (auto [a,b]:runs) for(int d=0;d<3;++d) {
        if(a[d]>=b[d]) throw std::logic_error("empty run");
        lo[d]=std::min(lo[d],a[d]);
        hi[d]=std::max(hi[d],b[d]);
    }
    double density = kind==Kind::Slab || kind==Kind::Pier ? 2200 : 1150;
    BrickMap map(hi-lo,cell,{{0},{density}});
    for (auto [a,b]:runs) for(int z=a.z;z<b.z;++z) for(int y=a.y;y<b.y;++y)
        for(int x=a.x;x<b.x;++x) {
            auto p=IVec3{x,y,z}-lo;
            if(!map.setVoxel(p,1)) throw std::logic_error("overlapping runs");
        }
    const auto mass=map.massProperties();
    const Vec3 rest=metric(lo)+mass.center;
    Part p{n,kind,parent,{-1,-1},lo,std::move(map),mass,rest,{}};
    for (auto [a,b]:runs) {
        Cuboid box{metric(a+b)*0.5-rest,metric(b-a)*0.5};
        p.radius=std::max(p.radius,length(abs(box.center)+box.half));
        p.solids.push_back(box);
    }
    return p;
}
} // namespace

Building::Building() {
    pieces.reserve(nodes*10);
    for(int l=0;l<stories;++l) for(int j=0;j<nz;++j) for(int i=0;i<nx;++i) {
        int n=node(i,j,l);
        Bay& bay=cells[n];
        auto add=[&](Kind kind,std::vector<Run> runs,int parent=-1) {
            int index=static_cast<int>(pieces.size());
            pieces.push_back(makePart(n,kind,parent,runs));
            if(parent<0) {
                voxel_count+=pieces.back().map.solidVoxelCount();
                mass+=pieces.back().mass.mass;
            }
            return index;
        };
        auto split=[&](int id,std::vector<Run> a,std::vector<Run> b) {
            Kind kind=pieces[id].kind;
            int ia=add(kind,a,id),ib=add(kind,b,id);
            pieces[id].children={ia,ib};
        };

        const int x=(i-nx/2)*width, z=(j-1)*depth, y=l*height;
        const int top=y+height-3, end=top+3;
        int front=j?z+depth-3:z;
        int px=x+(i<2 ? 7 : width-13), pz=j?front-6:front+3;
        // The keyed joint between stems can crush into chips. The two
        // residual stems are separate maps, with offset fracture lips.
        bay.pier=add(Kind::Pier,{{{px,y,pz},{px+6,top,pz+6}}});
        int cut=y+12+(n*7)%4;
        split(bay.pier,
            {{{px,y,pz},{px+6,cut,pz+6}},{{px,cut,pz},{px+3,cut+1,pz+6}}},
            {{{px,cut+6,pz},{px+6,top,pz+6}},{{px+3,cut+5,pz},{px+6,cut+6,pz+6}}});
        bay.slab=add(Kind::Slab,{{{x,top,z},{x+width,end,z+depth}}});
        int kink=x+14+(n*11)%13;
        int line=z+12+(n*13)%10;
        split(bay.slab,
            {{{x,top,z},{x+width,end,line}},{{x,top,line},{kink,end,line+5}}},
            {{{x,top,line+5},{x+width,end,z+depth}},{{kink,top,line},{x+width,end,line+5}}});

        // Curtain panels have actual window openings. The end panels
        // wrap under the slab. They add weight, not vertical supports.
        bay.front=add(Kind::Front,{
            {{x,top-8,front},{x+width,top,front+3}},
            {{px-1,y+3,front},{px+7,top-8,front+3}}});
        if(i==0 || i==nx-1) {
            int side=i==0?x:x+width-3;
            int u=z+(j?0:3), v=z+depth-(j?3:0);
            int leg=j?u:v-11;
            bay.side=add(Kind::Side,{
                {{side,top-7,u},{side+3,top,v}},
                {{side,y+1,leg},{side+3,top-7,leg+11}}});
        }
        if(l==stories-1) {
            bay.trim=add(Kind::Trim,{{{x,end,front},{x+width,end+5,front+3}}});
            if(i==1 || i==2) {
                bay.plant=add(Kind::Plant,{{{x+6,end,z+7},{x+29,end+10,z+25}}});
            }
        }
    }
}

} // namespace voxics::lab::collapse
