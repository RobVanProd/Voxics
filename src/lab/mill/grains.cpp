#include "state.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace voxics::lab::mill {
namespace {
// The secondary debris layer uses one-way granular contacts. A spray of
// small chips can settle on other chips and on a falling wall. It cannot
// carry a wall or change the momentum of the structural simulation.
constexpr int binSize=6;
constexpr int nx=(sx+binSize-1)/binSize,nz=(sz+binSize-1)/binSize;
constexpr int bins=nx*nz*((sy+binSize-1)/binSize);
constexpr int bin(Cell c) {
    return (c%sx)/binSize+nx*((c/sx%sz)/binSize+nz*(c/plane/binSize));
}
struct Cluster {
    int slot,count{};
    Vec3 p{};
    Aabb box{};
    double mass{};
    Material material{};
    unsigned seed{};
};
double cubeRoot(double x) {
    double y=1;
    for(int i=0;i<10;++i) y=(2*y+x/(y*y))/3;
    return y;
}
constexpr double signedNoise(unsigned i) {return 2*variation(i)-1;}
constexpr Vec3 random3(unsigned i) {return {signedNoise(i),signedNoise(i+1),signedNoise(i+2)};}
constexpr int hashSize=65536;
constexpr double grid=.19;
int floorInt(double x) {return int(std::floor(x));}
IVec3 bucket(Vec3 v) {return {floorInt(v.x/grid),floorInt(v.y),floorInt(v.z/grid)};}
int hashBin(IVec3 p) {
    return (unsigned(p.x)*73856093u ^ unsigned(p.y)*19349663u ^ unsigned(p.z)*83492791u)&(hashSize-1);
}
struct Zone {
    int id;
    Aabb bounds;
    Transform transform;
};
constexpr int columns=64;
int region(double a) {return std::clamp(floorInt(a)+columns/2,0,columns-1);}
constexpr int region(int x,int z) {return x+columns*z;}
} // namespace

struct Aggregate::Data {
    std::array<int,bins> slots{};
    std::vector<Cluster> batch;
    std::array<int,hashSize> bed;
    std::array<std::vector<Zone>,columns*columns> zones;
    double highest{};
    void add(std::span<Grain> grains,int i) {
        auto& g=grains[i];
        auto p=g.chip.position;
        auto b=bucket(p);
        double r=g.radius+.075;
        int left=floorInt((p.x-r)/grid),right=floorInt((p.x+r)/grid);
        int back=floorInt((p.z-r)/grid),front=floorInt((p.z+r)/grid);
        for(int x=left;x<=right;++x) for(int z=back;z<=front;++z) {
            double dx=(x+.5)*grid-p.x,dz=(z+.5)*grid-p.z;
            if(dx*dx+dz*dz>r*r && (x!=b.x||z!=b.z)) continue;
            auto& head=bed[hashBin({x,b.y,z})];
            if(head<0 || grains[head].chip.position.y+grains[head].radius<=p.y+g.radius) head=i;
        }
        highest=std::max(highest,g.chip.position.y+g.radius);
    }
};

Aggregate::Aggregate(Engine& w):world(w),data(std::make_unique<Data>()) {}
Aggregate::~Aggregate()=default;

void Engine::puff(Vec3 point,Vec3 velocity,double amount,unsigned seed) {
    if(dust.size()>960) return;
    int count=1+int(amount*3);
    for(int i=0;i<count;++i) {
        unsigned s=scatter(seed+unsigned(i));
        auto drift=random3(s)*.72;
        drift.y=std::abs(drift.y)+.15;
        dust.push_back({point+random3(s+3)*.19,velocity*.15+drift,0,.46+variation(s+6)*.82,
                        (.48+amount*.3)*(.72+variation(s+7)*.48),s});
    }
}

void Engine::disperse(std::span<const Cell> cells,const Body* parent,Edit edit,double speed) {
    if(cells.empty()) return;
    auto& a=*aggregate->data;
    a.batch.clear();
    for(Cell c:cells) {
        int k=bin(c);
        bool speck=(scatter(unsigned(c)*23)%181)==0;
        if(speck || !a.slots[k]) {
            auto& item=a.batch.emplace_back();
            item.slot=speck?-1:k;
            item.seed=scatter(unsigned(c)+1871u*unsigned(tick));
            if(!speck) a.slots[k]=int(a.batch.size());
        }
        auto& item=speck?a.batch.back():a.batch[a.slots[k]-1];
        Vec3 p=center(c);
        auto material=site[c].material;
        double m=properties(material).mass;
        item.p+=p*m;
        item.mass+=m;
        item.box.include(p);
        if(item.count++==0 || properties(item.material).mass<m) item.material=material;
        set(c,-1);
    }
    auto transform=parent?parent->pose():Transform{};
    for(auto& item:a.batch) {
        if(item.slot>=0) a.slots[item.slot]=0;
        unsigned seed=item.seed;
        auto p=transform.apply(item.p/item.mass);
        auto v=parent?parent->at(p):Vec3{};
        auto spin=parent?parent->omega:Vec3{};
        if(speed>0) {
            Vec3 dir=p-edit.point;
            double distance=length(dir);
            dir=dir/std::max(.15,distance);
            double activity=.9-.45*std::min(1.,distance/edit.radius);
            double scale=(2+5.*variation(seed+9))*speed*activity;
            v+=(dir*.87+edit.normal*(.45+signedNoise(seed+12)*1.15)+random3(seed)*.52+axes[1]*.38)*scale;
            spin+=random3(seed+3)*(6+variation(seed+7)*16);
        }
        double size=cubeRoot(item.count)*pitch;
        Vec3 shape=(item.box.max-item.box.min+Vec3{pitch,pitch,pitch})/size;
        shape=max(Vec3{.68,.68,.68},min(shape,{1.4,1.4,1.4}));
        auto half=shape*(.475*size/cubeRoot(shape.x*shape.y*shape.z));
        Grain g{{p,transform.rotation,half,item.material,seed},v,spin,item.mass,item.count};
        g.radius=size*.53;
        aggregate->grains.push_back(g);
        if(item.count>15 && (seed%8)==0) puff(p,v,.4,seed);
    }
}


namespace {
struct Fall {
    Grain& g;
    double impact{};
    int support=-2;
    bool still=true;
    void resolve(Vec3 n,double depth,Vec3 surface,int id,bool stationary) {
        if(depth<0) return;
        Vec3 arm=-n*g.radius;
        g.chip.position+=n*depth;
        Vec3 relative=g.velocity+cross(g.omega,arm)-surface;
        double approach=-dot(relative,n);
        if(n.y>.32) {support=id;still&=stationary;}
        if(approach<=0) return;
        impact=std::max(impact,approach);
        double normal=(approach>1.05?1.22:1.)*approach;
        Vec3 friction=-(relative+n*approach)*(2./7);
        double bound=normal*.65;
        if(lengthSquared(friction)>bound*bound) friction*=bound/length(friction);
        g.velocity+=n*normal+friction;
        g.omega+=cross(arm,friction)*(2.5/(g.radius*g.radius));
        double rolling=.62*normal/g.radius;
        double w2=lengthSquared(g.omega);
        if(w2<=rolling*rolling) g.omega={};
        else g.omega*=1-rolling/std::sqrt(w2);
    }

    // Sample the original occupied volume, even when it is rotating.
    // These are inexpensive sphere probes for non-load-bearing debris.
    void sample(Engine& w,int id,Vec3 p,const Transform& pose) {
        double r=g.radius;
        Cell closest=-1;
        Vec3 offset{};
        double best=r*r;
        auto axis=[](double v){return floorInt(v*10.);};
        IVec3 mid{axis(p.x),axis(p.y),axis(p.z)};
        for(int i=-1;i<6;++i) {
            IVec3 q=mid;
            if(i>=0) q[i/2]=axis(p[i/2]+((i&1)?-r:r));
            if(!inside(q)) continue;
            Cell c=key(q);
            if(w.owner[c]!=id) continue;
            Vec3 a=corner(q);
            Vec3 d=p-min(a+Vec3{pitch,pitch,pitch},max(a,p));
            double t=lengthSquared(d);
            if(t<best) {closest=c;best=t;offset=d;}
            if(best<1.e-15) break;
        }
        if(closest<0) return;
        double depth=0;
        if(best>1.e-15) {
            auto distance=std::sqrt(best);
            depth=r-distance;
            offset/=distance;
        } else {
            auto q=p-center(closest);
            double nearest=1.e10;
            for(int k=0;k<6;++k) {
                int count=1;
                while(count<8 && w.owner[closest+adj[k]*count]==id) ++count;
                double sign=(k&1)?-1.:1.;
                double d=pitch*(count-.5)-sign*q[k/2];
                if(d<nearest) {nearest=d;offset=axes[k/2]*sign;}
            }
            depth=r+nearest;
        }
        Vec3 surface=id?w.bodies[id].at(g.chip.position):Vec3{};
        resolve(rotate(pose.rotation,offset),depth,surface,id,!id||w.bodies[id].sleeping);
    }

    void bed(Aggregate& a) {
        auto& data=*a.data;
        Vec3& p=g.chip.position;
        if(p.y>data.highest+g.radius) return;
        IVec3 b=bucket(p);
        for(int y=b.y-1;y<=b.y;++y) {
            int i=data.bed[hashBin({b.x,y,b.z})];
            if(i<0) continue;
            auto& other=a.grains[i];
            Vec3 d=p-other.chip.position;
            double span=g.radius+other.radius;
            double d2=lengthSquared(d);
            if(d2>=span*span || d.y<0 || d2<1.e-15) continue;
            double l=std::sqrt(d2);
            if(d.y>.85*l) resolve(d/l,span-l,{},-3-i,true);
            else if(d.y>.12*l) resolve(normalized(Vec3{d.x,.92*l,d.z}),span-l,{},-3-i,true);
        }
    }
};
} // namespace

void Aggregate::advance() {
    auto& w=world;
    for(auto& d:w.dust) {
        d.age+=tickTime;
        d.point+=d.velocity*tickTime;
        d.velocity*=.983;
        d.velocity.y+=.005;
    }
    std::erase_if(w.dust,[](auto& d){return d.age>=d.life;});
    if(grains.empty()) return;
    auto& a=*data;
    a.bed.fill(-1);
    a.highest=-1.e5;
    for(auto& v:a.zones) v.clear();
    for(int id:w.live) {
        auto& b=w.bodies[id];
        Transform t=b.pose();
        auto box=transformed(b.skin->bounds,t).expanded(.30);
        for(int x=region(box.min.x);x<=region(box.max.x);++x)
            for(int z=region(box.min.z);z<=region(box.max.z);++z)
                a.zones[region(x,z)].push_back({id,box,t});
    }
    constexpr Aabb siteBox{{-9.1,-.30,-4.6},{9.1,16.7,4.6}};
    for(int i=0;i<int(grains.size());++i) {
        auto& g=grains[i];
        if(!g.asleep) continue;
        if((w.changed && g.support==0) || (g.support>0 && (!w.bodies[g.support].skin || !w.bodies[g.support].sleeping)) || (g.support<=-3 && !grains[-3-g.support].asleep))
            g.asleep=false;
        if(g.asleep) a.add(grains,i);
        else g.quiet=0;
    }
    for(int i=0;i<int(grains.size());++i) {
        auto& g=grains[i];
        if(g.asleep) continue;
        auto& p=g.chip.position;
        Fall f{g};
        double speed=length(g.velocity);
        if(!(speed<200)) throw std::runtime_error("invalid secondary speed");
        int steps=std::max(1,int(std::ceil(speed*tickTime/.14)));
        double h=tickTime/steps;
        for(int step=0;step<steps;++step) {
            g.velocity+=w.cfg.gravity*h;
            p+=g.velocity*h;
            auto& q=g.chip.rotation;
            auto angle=g.omega*(h*.5);
            q=normalized(Quat{1,angle.x,angle.y,angle.z}*q);
            f.support=-2;
            if(siteBox.contains(p)) f.sample(w,0,p,{});
            for(auto& zone:a.zones[region(region(p.x),region(p.z))]) if(zone.bounds.contains(p))
                f.sample(w,zone.id,zone.transform.inverse(p),zone.transform);
            f.bed(*this);
            if(p.y<g.radius) f.resolve(axes[1],g.radius-p.y,{},-1,true);
        }
        if(f.impact>5 && g.count>12 && g.chip.seed%4==0)
            w.puff(p,g.velocity,.32,g.chip.seed);
        g.support=f.support;
        bool stable=f.still && f.support!=-2 && lengthSquared(g.velocity)<.05*.05 &&
                    lengthSquared(g.omega)<.05*.05;
        g.quiet=stable?g.quiet+1:0;
        if(g.quiet>=24) {
            g.asleep=true;g.velocity={};g.omega={};
        }
        if(f.support!=-2 && f.still && lengthSquared(g.velocity)<.25*.25) a.add(grains,i);
        if(!finite(p) || !finite(g.omega) || !finite(g.velocity))
            throw std::runtime_error("nonfinite secondary debris");
    }
}
} // namespace voxics::lab::mill
