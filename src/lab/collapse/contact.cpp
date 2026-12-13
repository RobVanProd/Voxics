#include "contact.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace voxics::lab::collapse::collision {
namespace {
using Axes=std::array<Vec3,3>;

double radius(const Shape& s,Vec3 axis) {
    return s.half.x*std::abs(dot(s.axis[0],axis))
          +s.half.y*std::abs(dot(s.axis[1],axis))
          +s.half.z*std::abs(dot(s.axis[2],axis));
}

struct Candidate {
    Vec3 normal{};
    double distance{-std::numeric_limits<double>::infinity()};
    int axis{};
};

// 3+3 face and 9 edge axes. The slight preference for clipping coplanar
// features only breaks close ties. Every separating axis can still reject.
bool separatingAxis(const Shape& a,const Shape& b,double margin,Candidate& best,unsigned char& hint) {
    Vec3 delta=b.center-a.center;
    auto check=[&](Vec3 n,double width,int feature) {
        double d=dot(delta,n);
        double sep=std::abs(d)-width;
        if(sep>margin) { hint=static_cast<unsigned char>(feature); return false; }
        if(sep>best.distance+(feature>=6?0.00025:1e-8))
            best={d<0?-n:n,sep,feature};
        return true;
    };
    // A previous rejecting feature often rejects this substep too.
    // Test the exact current axis. Only an early separation can skip
    // the standard feature order and tie breaks.
    if(hint>0 && hint<6) {
        Vec3 n=hint<3?a.axis[hint]:b.axis[hint-3];
        double w=hint<3?a.half[hint]+radius(b,n):b.half[hint-3]+radius(a,n);
        if(std::abs(dot(delta,n))-w>margin) return false;
    } else if(hint>=6 && hint<15) {
        Vec3 n=cross(a.axis[(hint-6)/3],b.axis[(hint-6)%3]);
        double d=lengthSquared(n);
        if(d>=1e-18) {
            n*=1/std::sqrt(d);
            if(std::abs(dot(delta,n))-(radius(a,n)+radius(b,n))>margin) return false;
        }
    }
    hint=0;
    for(int i=0;i<3;++i)
        if(!check(a.axis[i],a.half[i]+radius(b,a.axis[i]),i)) return false;
    for(int j=0;j<3;++j)
        if(!check(b.axis[j],b.half[j]+radius(a,b.axis[j]),3+j)) return false;
    for(int i=0;i<3;++i) for(int j=0;j<3;++j) {
        Vec3 n=cross(a.axis[i],b.axis[j]);
        double d=lengthSquared(n);
        if(d<1e-18) continue;
        n*=1/std::sqrt(d);
        if(!check(n,radius(a,n)+radius(b,n),6+3*i+j)) return false;
    }
    return true;
}

using Polygon=std::array<Vec3,12>;
int clip(const Polygon& in,int count,Vec3 plane,double limit,Polygon& out) {
    if(!count) return 0;
    int n=0;
    Vec3 prev=in[count-1];
    double a=dot(prev,plane)-limit;
    for(int i=0;i<count;++i) {
        const Vec3 p=in[i];
        double b=dot(p,plane)-limit;
        if((a>0)!=(b>0)) out[n++]=prev+(p-prev)*(a/(a-b));
        if(b<=0) out[n++]=p;
        a=b;
        prev=p;
    }
    return n;
}

// Keep actual witnesses, never corners of a world bounding box. Each face
// contributes up to four points. Multiple lobes share the eight-row cap.
struct Pool {
    std::array<Hit,40> items;
    int size{};
    void add(Hit h) {
        for(int i=0;i<size;++i) {
            if(lengthSquared(items[i].point-h.point)<1e-10 && dot(items[i].normal,h.normal)>.999) {
                if(h.gap<items[i].gap) items[i]=h;
                return;
            }
        }
        if(size==int(items.size())) throw std::overflow_error("contact candidate capacity");
        items[size++]=h;
    }

    void reduce(Patch& patch,int limit) {
        if(size<=limit) {
            for(int i=0;i<size;++i) patch.hits[i]=items[i];
            patch.count=size;
            return;
        }
        // Deepest, then cover the footprint with farthest witnesses.
        // Prioritize an as-yet unrepresented penetrating normal.
        std::array<double,40> dist{};
        std::array<bool,40> represented{};
        int best=0;
        for(int i=0;i<size;++i) {
            if(items[i].gap<items[best].gap) best=i;
            dist[i]=1e12;
        }
        for(int k=0;k<limit;++k) {
            Hit h=patch.hits[k]=items[best];
            dist[best]=-1;
            double score=-1;
            for(int i=0;i<size;++i) {
                if(dist[i]<0) continue;
                const Hit& p=items[i];
                represented[i]=represented[i] || dot(p.normal,h.normal)>.94;
                dist[i]=std::min(dist[i],lengthSquared(p.point-h.point));
                double value=p.gap<0 && !represented[i]?1e6-p.gap:dist[i];
                if(value>score) { score=value; best=i; }
            }
        }
        patch.count=limit;
    }
};

void face(const Shape& ref,const Shape& other,int normal_axis,Vec3 toward,Vec3 normal,
          double margin,Pool& pool) {
    int k=0;
    for(int i=1;i<3;++i)
        if(std::abs(dot(other.axis[i],toward))>std::abs(dot(other.axis[k],toward))) k=i;
    const Vec3 a=other.center-ref.center-
        other.axis[k]*std::copysign(other.half[k],dot(other.axis[k],toward));
    int u=(k+1)%3,v=(k+2)%3;
    Vec3 du=other.axis[u]*other.half[u],dv=other.axis[v]*other.half[v];
    // The four incident vertices and each clip overwrite the entire
    // live prefix. Retain storage per worker across adjacent run pairs.
    thread_local Polygon p,q;
    p[0]=a+du+dv;p[1]=a-du+dv;p[2]=a-du-dv;p[3]=a+du-dv;
    int count=4;
    for(int i=0;i<3;++i) if(i!=normal_axis) {
        count=clip(p,count,ref.axis[i],ref.half[i],q);
        if(!count) return;
        count=clip(q,count,-ref.axis[i],ref.half[i],p);
        if(!count) return;
    }
    for(int i=0;i<count;++i) {
        double gap=dot(toward,p[i])-ref.half[normal_axis];
        if(gap<=margin)
            pool.add({p[i]+ref.center-toward*(.5*gap),normal,gap});
    }
}

Vec3 edgeCenter(const Shape& box,int axis,Vec3 toward) {
    Vec3 p=box.center;
    for(int i=0;i<3;++i) if(i!=axis)
        p+=box.axis[i]*std::copysign(box.half[i],dot(box.axis[i],toward));
    return p;
}

void edge(const Shape& a,const Shape& b,Candidate best,Pool& pool) {
    int ia=(best.axis-6)/3,ib=(best.axis-6)%3;
    Vec3 u=a.axis[ia],v=b.axis[ib];
    Vec3 p=edgeCenter(a,ia,best.normal),q=edgeCenter(b,ib,-best.normal);
    double du=dot(q-p,u),dv=dot(q-p,v),c=dot(u,v);
    double x=std::clamp((du-c*dv)/std::max(1e-18,1-c*c),-a.half[ia],a.half[ia]);
    double y=std::clamp(c*x-dv,-b.half[ib],b.half[ib]);
    x=std::clamp(du+c*y,-a.half[ia],a.half[ia]);
    pool.add({(p+u*x+q+v*y)*.5,best.normal,best.distance});
}

void witnesses(Pool& pool,const Shape& s,const Shape& t,double margin,Candidate best) {
    if(best.axis<3) face(s,t,best.axis,best.normal,best.normal,margin,pool);
    else if(best.axis<6) face(t,s,best.axis-3,-best.normal,best.normal,margin,pool);
    else {
        // Near parallel edges can trade a single support between the
        // two ends on consecutive substeps. Clip the actual adjacent
        // faces when their normal also represents the edge contact.
        int which=0;
        double similarity=0;
        for(int i=0;i<6;++i) {
            Vec3 n=i<3?s.axis[i]:t.axis[i-3];
            double d=std::abs(dot(n,best.normal));
            if(d>similarity) { similarity=d; which=i; }
        }
        int size=pool.size;
        if(similarity>.995) {
            Vec3 n=which<3?s.axis[which]:t.axis[which-3];
            if(dot(n,best.normal)<0) n=-n;
            if(which<3) face(s,t,which,n,n,margin,pool);
            else face(t,s,which-3,-n,n,margin,pool);
        }
        if(pool.size==size) edge(s,t,best,pool);
    }
}
} // namespace

void clipFeature(Patch& patch,const Shape& a,const Shape& b,double margin,Feature feature) {
    thread_local Pool pool;
    pool.size=0;
    witnesses(pool,a,b,margin,{feature.normal,feature.gap,feature.axis});
    pool.reduce(patch,4);
}

Shape transform(Cuboid box,Vec3 position,Quat orientation) {
    Axes axes{rotate(orientation,{1,0,0}),rotate(orientation,{0,1,0}),rotate(orientation,{0,0,1})};
    Vec3 c=position+rotate(orientation,box.center);
    Vec3 e=abs(axes[0])*box.half.x+abs(axes[1])*box.half.y+abs(axes[2])*box.half.z;
    return {axes,c,box.half,{c-e,c+e}};
}

void discover(Patch& patch,std::span<const Shape> a,std::span<const Shape> b,
              double margin,Hints& hints) {
    // Reuse storage per narrowphase thread. Only the prefix written
    // for this pair participates. No geometry or decisions are reused.
    thread_local Pool pool;
    pool.size=0;
    if(a.empty()) {
        for(const auto& box:b) if(box.bounds.min.y<=margin) for(int c=0;c<8;++c) {
            Vec3 p=box.center;
            for(int k=0;k<3;++k) p+=box.axis[k]*((c&(1<<k))?box.half[k]:-box.half[k]);
            if(p.y<=margin) pool.add({{p.x,p.y*.5,p.z},{0,1,0},p.y});
        }
        return pool.reduce(patch,b.size()==1?4:8);
    }
    if(a.size()>2 || b.size()>2) throw std::length_error("too many collision runs");
    int slot=0;
    for(const auto& s:a) for(const auto& t:b) {
        auto& hint=hints[slot++];
        if(!s.bounds.expanded(margin).overlaps(t.bounds)) continue;
        Candidate best;
        if(!separatingAxis(s,t,margin,best,hint)) continue;
        witnesses(pool,s,t,margin,best);
    }
    return pool.reduce(patch,a.size()*b.size()==1?4:8);
}
} // namespace voxics::lab::collapse::collision
