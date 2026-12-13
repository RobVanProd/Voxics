#include "state.hpp"

#include <bit>
#include <cmath>

namespace voxics::lab::mill {

// Destructive edits can change both sides of an interface. Emit faces only
// against a different owner. Greedy merging happens in the rest grid, before
// applying a piece's free rotation. A collision run may span materials, but
// never an unoccupied voxel. The visible mesh also preserves wounded faces.
std::shared_ptr<const Skin> Baker::bake(const Site& site,std::span<const int> owner,int id,
                                       std::span<const Cell> cells) {
    auto skin=std::make_shared<Skin>();
    auto& s=*skin;
    Mat3 second;
    Vec3 origin{};
    for(Cell c:cells) {
        if(owner[c]!=id) continue;
        if(s.count==0) origin=center(c);
        ++s.count;
        double m=properties(site[c].material).mass;
        Vec3 p=center(c)-origin;
        s.mass+=m;
        s.center+=p*m;
        second+=outer(p,p)*m;
        int bits=64;
        for(int i=0;i<6;++i) if(owner[c+adj[i]]!=id) bits|=1<<i;
        marks[c]=static_cast<unsigned char>(bits);
    }
    if(!s.count) return {};
    s.center/=s.mass;
    second-=outer(s.center,s.center)*s.mass;
    s.inertia=Mat3::identity()*(trace(second)+s.mass*pitch*pitch/6)-second;
    s.inverse=inverse(s.inertia);
    s.center+=origin;
    s.solids.reserve(16);
    s.panels.reserve(32);
    for(Cell c:cells) {
        if(!marks[c]) continue;
        const auto p=index(c);
        if(marks[c]&64) {
            int w=1,d=1,h=1;
            while(marks[c+w]&64) ++w;
            auto full=[&](int offset,int rows) {
                for(int z=0;z<rows;++z) for(int x=0;x<w;++x)
                    if(!(marks[offset+z*sx+x]&64)) return false;
                return true;
            };
            while(full(c+d*sx,1)) ++d;
            while(full(c+h*plane,d)) ++h;
            for(int y=0;y<h;++y) for(int z=0;z<d;++z) for(int x=0;x<w;++x)
                marks[c+y*plane+z*sx+x]&=63;
            Vec3 lo=corner(p),hi=corner(p+IVec3{w,h,d});
            s.solids.push_back({(lo+hi)*.5,(hi-lo)*.5});
            s.bounds.include(lo);s.bounds.include(hi);
            s.radius=std::max(s.radius,lengthSquared(max(abs(lo-s.center),abs(hi-s.center))));
        }
        while(marks[c]) {
            int n=std::countr_zero(unsigned(marks[c])),bit=1<<n;
            int axis=n/2,u=stride[(axis+1)%3],v=stride[(axis+2)%3];
            Material m=site[c].material;
            bool scar=site[c+adj[n]].material!=Material::Air;
            auto good=[&](int i) {
                return (marks[i]&bit) && site[i].material==m &&
                    (site[i+adj[n]].material!=Material::Air)==scar;
            };
            int w=1,h=1;
            while(good(c+w*u)) ++w;
            for(;;) {
                int i=0;
                while(i<w && good(c+h*v+i*u)) ++i;
                if(i<w) break;
                ++h;
            }
            for(int j=0;j<h;++j) for(int i=0;i<w;++i)
                marks[c+j*v+i*u]&=~bit;
            auto lo=p;
            if(!(n&1)) ++lo[axis];
            s.panels.push_back({lo,w,h,n,m,scar});
        }
    }
    s.radius=std::sqrt(s.radius);
    return skin;
}

Hit Frame::pick(Vec3 eye,Vec3 direction) const {
    if(!finite(eye)||!finite(direction)||!(lengthSquared(direction)>0)) return {};
    direction=normalized(direction);
    // The ground also occludes. Aim through real windows, holes and rooms.
    double best=direction.y<0?-eye.y/direction.y:std::numeric_limits<double>::infinity();
    Hit result;
    for(const auto& part:parts) {
        Vec3 o=part.pose.inverse(eye),d=inverseRotate(part.pose.rotation,direction);
        auto& bounds=part.skin->bounds;
        double entry=0,exit=best;
        for(int k=0;k<3;++k) {
            if(std::abs(d[k])<1.e-14) {
                if(o[k]<bounds.min[k] || o[k]>bounds.max[k]) exit=-1;
            } else {
                double t=(bounds.min[k]-o[k])/d[k],q=(bounds.max[k]-o[k])/d[k];
                entry=std::max(entry,std::min(t,q));
                exit=std::min(exit,std::max(t,q));
            }
        }
        if(entry>exit+1.e-9) continue;
        for(auto& f:part.skin->panels) {
            int k=f.normal/2,i=(k+1)%3,j=(k+2)%3;
            double sign=(f.normal&1)?-1.:1.;
            if(d[k]*sign>=-1.e-12) continue;
            Vec3 p=corner(f.origin);
            double t=(p[k]-o[k])/d[k];
            if(t<=0 || t>=best) continue;
            Vec3 q=o+d*t-p;
            if(q[i]<-1.e-8 || q[i]>f.width*pitch+1.e-8 ||
               q[j]<-1.e-8 || q[j]>f.height*pitch+1.e-8) continue;
            best=t;
            result={true,part.id,eye+direction*t,rotate(part.pose.rotation,axes[k])*sign,f.material};
        }
    }
    return result;
}
} // namespace voxics::lab::mill
