#include "state.hpp"
#include "grain_grid.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
#include <unordered_map>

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
// Glass breaks into shards of about two cells across, never mixed with
// other material.
constexpr int shardSize=2;
constexpr int shardBin(Cell c) {
    constexpr int mx=(sx+shardSize-1)/shardSize,mz=(sz+shardSize-1)/shardSize;
    return (c%sx)/shardSize+mx*((c/sx%sz)/shardSize+mz*(c/plane/shardSize));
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
int floorInt(double x) {
    int k=int(x);
    return k-(x<k);
}
IVec3 bucket(Vec3 v) {return {floorInt(v.x/grid),floorInt(v.y),floorInt(v.z/grid)};}
int hashBin(IVec3 p) {
    return (unsigned(p.x)*73856093u ^ unsigned(p.y)*19349663u ^ unsigned(p.z)*83492791u)&(hashSize-1);
}
struct Contact {
    double impact{};
    int support=-2,second=-2,side=-2;
    bool still=true;
    Vec3 normalAxis{},sideAxis{};
};
struct Arrival {
    Contact result;
    int steps{};
};
struct Zone {
    int id;
    Aabb bounds;
    Transform transform;
    Aabb rest;
};
constexpr int columns=64;
int region(double a) {return std::clamp(floorInt(a)+columns/2,0,columns-1);}
constexpr int region(int x,int z) {return x+columns*z;}

} // namespace

struct Aggregate::Data {
    std::array<int,bins> slots{};
    std::vector<Arrival> first;
    std::vector<Cluster> batch;
    // Only sleepers survive in settled. Copy it into bed before the first
    // active arrival, which can then change the current tick's bed only.
    std::array<int,hashSize> bed,settled;
    std::vector<unsigned char> deposited;
    std::vector<int> additions;
    double settledTop=-1.e5;
    std::array<std::vector<unsigned>,columns*columns> zones;
    std::vector<Zone> shapes;
    detail::GrainGrid probes;
    size_t marked{};
    double highest{};
    Data() {settled.fill(-1);}
    template<bool stable=false>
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
            // On a fresh bed, equal heights go to the later deposit.
            // Sleepers used to be deposited in ascending grain order.
            // A newly settled grain might precede a cached one.
            auto& head=(stable?settled:bed)[hashBin({x,b.y,z})];
            if(head<0) head=i;
            else {
                auto h=grains[head].chip.position.y+grains[head].radius;
                if(h<p.y+g.radius || (h==p.y+g.radius && (!stable || i>head))) head=i;
            }
        }
        auto& high=stable?settledTop:highest;
        high=std::max(high,g.chip.position.y+g.radius);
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

void Engine::disperse(std::span<const Cell> cells,const Body* parent,Origin origin,Edit edit) {
    if(cells.empty()) return;
    auto& a=*aggregate->data;
    const auto parentId=owner[cells.front()];
    const auto first=int(aggregate->grains.size());
    stats.transfers+=int(cells.size());
    a.batch.clear();
    std::unordered_map<int,int> shards; // glass bin -> batch index + 1
    for(Cell c:cells) {
        if(owner[c]!=parentId || parentId<0) throw std::logic_error("invalid grain transfer");
        auto material=site[c].material;
        bool glass=cfg.brittleGlass && material==Material::Glass;
        int k=bin(c);
        int& slot=glass?shards[shardBin(c)]:a.slots[k];
        bool speck=!glass && (scatter(unsigned(c)*23)%181)==0;
        if(speck || !slot) {
            auto& item=a.batch.emplace_back();
            item.slot=speck||glass?-1:k;
            item.seed=scatter(unsigned(c)+1871u*unsigned(tick));
            if(!speck) slot=int(a.batch.size());
        }
        auto& item=speck?a.batch.back():a.batch[slot-1];
        Vec3 p=center(c);
        double m=properties(material).mass;
        item.p+=p*m;
        item.mass+=m;
        item.box.include(p);
        if(item.count++==0 || properties(item.material).mass<m) item.material=material;
        contributions.push_back({c,first+int(&item-a.batch.data())});
        auto& bin=stock[std::size_t(material)];
        ++bin.chips[std::size_t(origin)];
        if(!parent && origin==Origin::Cut) cutCell(c);
        if(parentId) --bin.rigid;
        else {
            --bin.fixed;
            --fixedCount;
            fixedMass-=m;
            fixedHeight-=p.y*m;
        }
        debrisMass+=m;
        ++debrisCount;
        owner[c]=-1;
    }
    auto transform=parent?parent->pose():Transform{};
    for(auto& item:a.batch) {
        if(item.slot>=0) a.slots[item.slot]=0;
        unsigned seed=item.seed;
        auto p=transform.apply(item.p/item.mass);
        auto v=parent?parent->at(p):Vec3{};
        auto spin=parent?parent->omega:Vec3{};
        if(origin==Origin::Cut) {
            Vec3 dir=p-edit.point;
            double distance=length(dir);
            dir=dir/std::max(.15,distance);
            double activity=.9-.45*std::min(1.,distance/edit.radius);
            double scale=(2+5.*variation(seed+9))*activity;
            v+=(dir*.87+edit.normal*(.45+signedNoise(seed+12)*1.15)+random3(seed)*.52+axes[1]*.38)*scale;
            spin+=random3(seed+3)*(6+variation(seed+7)*16);
        }
        if(cfg.brittleGlass && item.material==Material::Glass) {
            // Released strain energy scatters the shards a little.
            v+=random3(seed+21)*.6+axes[1]*.15;
            spin+=random3(seed+24)*(4+variation(seed+27)*10);
        }
        double size=cubeRoot(item.count)*pitch;
        Vec3 shape=(item.box.max-item.box.min+Vec3{pitch,pitch,pitch})/size;
        shape=max(Vec3{.68,.68,.68},min(shape,{1.4,1.4,1.4}));
        auto half=shape*(.475*size/cubeRoot(shape.x*shape.y*shape.z));
        Grain g{{p,transform.rotation,half,item.material,seed},v,spin,item.mass,item.count};
        g.radius=size*.53;
        g.parent=parentId;
        g.origin=origin;
        aggregate->grains.push_back(g);
        if(item.count>15 && (seed%8)==0) puff(p,v,.4,seed);
    }
}


namespace {
struct Fall : Contact {
    Grain& g;
    explicit Fall(Grain& item):g(item) {}
    static constexpr double sliding=.90,rolling=.80;
    // Test whether the contact can cancel both the tangential velocity
    // and the remaining spin. This uses the sphere's I/(m r²) = 2/5.
    // A contact without sufficient normal impulse cannot hold the chip.
    bool sticks(Vec3 n,Vec3 trial) const {
        double approach=-dot(n,trial);
        if(approach<=0) return false;
        Vec3 tangent=-trial-n*approach;
        double cap=sliding*approach;
        if(lengthSquared(tangent)>cap*cap) return false;
        Vec3 torque=g.omega*(.4*g.radius)+cross(-n,tangent);
        double limit=approach*rolling;
        return lengthSquared(torque)<=limit*limit;
    }
    void resolve(Vec3 n,double depth,Vec3 surface,int id,bool stationary) {
        if(depth<0) return;
        Vec3 arm=-n*g.radius;
        g.chip.position+=n*depth;
        Vec3 relative=g.velocity+cross(g.omega,arm)-surface;
        double approach=-dot(relative,n);
        if(n.y>.32) {
            support=id;second=-2;
            normalAxis=n;
            still&=stationary;
        }
        if(approach<=0) return;
        impact=std::max(impact,approach);
        // A large correction in a crevice is not new impact energy.
        bool bounce=approach>1.05 && depth<approach*tickTime+.006;
        if(!bounce && stationary) {
            if(sticks(n,g.velocity-surface)) {
                g.velocity=surface;g.omega={};
                return;
            }
            // A resting wedge may need both sides to carry its weight.
            // Test the upward reaction in the cone of the two normals.
            if(side!=-2) {
                Vec3 diff=sideAxis-n;
                diff.y=0;
                double span=lengthSquared(diff);
                if(span>1.e-8) {
                    double t=-dot(n,diff)/span;
                    if(t>0 && t<1) {
                        Vec3 up=n*(1-t)+sideAxis*t;
                        if(up.y>.06 && sticks(normalized(up),g.velocity)) {
                            support=id;second=side;normalAxis=normalized(up);
                            g.velocity={};g.omega={};
                            return;
                        }
                    }
                }
            }
            side=id;
            sideAxis=n;
        }
        double normal=(bounce?1.22:1.)*approach;
        Vec3 friction=-(relative+n*approach)*(2./7);
        double bound=normal*.65;
        if(lengthSquared(friction)>bound*bound) friction*=bound/length(friction);
        g.velocity+=n*normal+friction;
        g.omega+=cross(arm,friction)*(2.5/(g.radius*g.radius));
        double resist=2.5*rolling*normal/g.radius;
        double w2=lengthSquared(g.omega);
        if(w2<=resist*resist) g.omega={};
        else g.omega*=1-resist/std::sqrt(w2);
    }

    // Axial sphere probes in the moving run's rest coordinates. Visit
    // intervening cells as well as the tips so that a chip wider than a
    // pane cannot repeatedly fall partway through it and bounce back.
    void sample(Engine& w,int id,Vec3 p,const Transform& pose) {
        double r=g.radius;
        IVec3 mid{floorInt(p.x*10),floorInt(p.y*10),floorInt(p.z*10)};
        if(r<.4) {
            if(mid.x< -sx/2-4||mid.x>=sx/2+4||mid.y< -4||mid.y>=sy+4||
               mid.z< -sz/2-4||mid.z>=sz/2+4) return;
            if(!w.aggregate->data->probes.possible(id,mid)) return;
        }
        int c=key(mid),face=-1;
        bool valid=inside(mid);
        bool within=valid && w.owner[c]==id;
        double depth=within?1.e10:0;
        Vec3 sub=p-corner(mid);
        // Every occupied cell is inside a one-cell air apron. A ray
        // starting in this body must stop at or before that apron.
        // An exterior probe can start farther out and enter the grid.
        // Below two pitches the ray cannot reach a third neighbor.
        // Leave clearance for roundoff when computing sub. Check one
        // extra cell of margin so even the second read stays in the
        // grid (possibly in the empty apron).
        const bool interior=r<1.99*pitch && inside({mid.x-1,mid.y-1,mid.z-1}) &&
                            inside({mid.x+1,mid.y+1,mid.z+1});
        auto probe=[&]<int k>() {
            constexpr int axis=k/2,sign=k&1?-1:1;
            double distance=(k&1)?sub[axis]:pitch-sub[axis];
            IVec3 next=mid;
            if(within) {
                for(int n=1;n<10;++n) {
                    if(w.owner[c+n*adj[k]]!=id) break;
                    distance+=pitch;
                }
                if(distance+r<depth) {face=k;depth=distance+r;}
            } else if(interior) {
                bool near=w.owner[c+adj[k]]==id;
                if(near | (w.owner[c+2*adj[k]]==id)) {
                    if(!near) distance+=pitch;
                    if(distance<r-depth) {
                        face=k^1;
                        depth=r-distance;
                    }
                }
            } else {
                for(int n=1;distance<r-depth;++n,distance+=pitch) {
                    next[axis]+=sign;
                    if(((n==1 && valid) || inside(next)) && w.owner[c+n*adj[k]]==id) {
                        face=k^1;
                        depth=r-distance;
                        break;
                    }
                }
            }
        };
        probe.operator()<0>();probe.operator()<1>();
        probe.operator()<2>();probe.operator()<3>();
        probe.operator()<4>();probe.operator()<5>();
        if(face<0) return;
        Vec3 offset=axes[face/2]*(face&1?-1.:1.);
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
            else if(d.y>.12*l) resolve(normalized(Vec3{d.x,1.5*l,d.z}),span-l,{},-3-i,true);
        }
    }
};
} // namespace

void Aggregate::publish() {
    auto& a=*data;
    if(!a.marked) a.probes.include(0,world.site.cells);
    for(;a.marked<world.bodies.size();++a.marked) if(a.marked) {
        const auto& body=world.bodies[a.marked];
        // Highly fragmented material can cost less to scan directly.
        if(body.skin && body.skin->solids.size()<=body.cells.size()/8)
            a.probes.include(int(a.marked),body.skin->solids);
        else a.probes.include(int(a.marked),body.cells);
    }
}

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
    // No change in the supports and no free motion. Skip rebuilding the
    // bed until another edit, a new fragment, or a moving body needs it.
    if(!w.changed && std::all_of(w.live.begin(),w.live.end(),[&](int i){return w.bodies[i].sleeping;})
       && std::all_of(grains.begin(),grains.end(),[](auto& g){return g.asleep;})) return;
    auto& a=*data;
    a.deposited.resize(grains.size());
    a.additions.clear();
    for(auto& v:a.zones) v.clear();
    a.shapes.clear();
    for(int id:w.live) {
        auto& b=w.bodies[id];
        Transform t=b.pose();
        auto box=transformed(b.skin->bounds,t).expanded(.30);
        auto index=unsigned(a.shapes.size());
        a.shapes.push_back({id,box,t,b.skin->bounds});
        for(int x=region(box.min.x);x<=region(box.max.x);++x)
            for(int z=region(box.min.z);z<=region(box.max.z);++z)
                a.zones[region(x,z)].push_back(index);
    }
    constexpr Aabb siteBox{{-sx*pitch*.5-.4,-.4,-sz*pitch*.5-.4},
                           { sx*pitch*.5+.4,sy*pitch+.4,sz*pitch*.5+.4}};
    auto supported=[&](int id) {
        if(id==-1) return true;
        if(id==0) return !w.changed;
        if(id>0) return w.bodies[id].skin && w.bodies[id].sleeping;
        return id<=-3 && grains[-3-id].asleep;
    };
    auto anchored=[&](const Grain& g) {
        return supported(g.support) && (g.second==-2 || supported(g.second));
    };
    // Grains are appended, and an asleep grain cannot move until
    // this source-ordered support walk wakes it. Any such removal can
    // expose a lower chip whose ID was hidden by the departing one.
    bool rebuild=false;
    for(int i=0;i<int(grains.size());++i) {
        auto& g=grains[i];
        if(!g.asleep) continue;
        if(!anchored(g)) {
            g.asleep=false;
            g.quiet=0;
            rebuild|=a.deposited[i]!=0;
            a.deposited[i]=0;
        } else if(!a.deposited[i]) {
            a.deposited[i]=1;
            a.additions.push_back(i);
        }
    }
    if(rebuild) {
        a.settled.fill(-1);
        a.settledTop=-1.e5;
        for(int i=0;i<int(grains.size());++i) if(grains[i].asleep) a.add<true>(grains,i);
    } else for(int i:a.additions) a.add<true>(grains,i);
    a.bed=a.settled;
    a.highest=a.settledTop;
    auto stepsFor=[](const Grain& g) {
        double speed=length(g.velocity);
        if(!(speed<200)) throw std::runtime_error("invalid secondary speed");
        return std::max(1,int(std::ceil(speed*tickTime/.14)));
    };
    auto fly=[&](Fall& f,double h) {
        auto& g=f.g;
        auto& p=g.chip.position;
        g.velocity+=w.cfg.gravity*h;
        p+=g.velocity*h;
        auto& q=g.chip.rotation;
        auto angle=g.omega*(h*.5);
        q=normalized(Quat{1,angle.x,angle.y,angle.z}*q);
        f.support=f.second=f.side=-2;
        if(siteBox.contains(p)) f.sample(w,0,p,{});
        for(auto i:a.zones[region(region(p.x),region(p.z))]) {
            const auto& zone=a.shapes[i];
            const auto& box=zone.bounds;
            // A column already narrows X and Z. Reject height first.
            if(!(p.y>=box.min.y && p.y<=box.max.y && p.x>=box.min.x &&
                 p.x<=box.max.x && p.z>=box.min.z && p.z<=box.max.z)) continue;
            // A tilted slab can occupy very little of its world AABB.
            // Every axial probe ends within a radius of its start in
            // local coordinates. Include a rounding allowance at faces.
            auto local=zone.transform.inverse(p);
            if(zone.rest.expanded(g.radius+1.e-7).contains(local))
                f.sample(w,zone.id,local,zone.transform);
        }
    };
    // Only the flight to the first contact with the chip bed is
    // independent. All bed reads, support checks and deposits keep
    // their original source order, even between different workers.
    const bool parallel=w.cfg.workers>1 && grains.size()>=512;
    auto settle=[&](int begin,int end) {
        for(int i=begin;i<end;++i) {
            auto& g=grains[i];
            if(g.asleep) continue;
            auto& p=g.chip.position;
            Fall f{g};
            // Retain a static contact while its supports and friction cone
            // still carry the load. Integrating through it anew every tick
            // can push a trapped piece back and forth between nearby faces.
            if(g.quiet>0 && anchored(g) && f.sticks(g.normal,g.velocity+w.cfg.gravity*tickTime)) {
                g.velocity=g.omega={};
                if(++g.quiet>=24) g.asleep=true;
                a.add(grains,i);
                continue;
            }
            bool arrived=parallel && !g.quiet;
            int steps=arrived?a.first[i].steps:stepsFor(g);
            double h=tickTime/steps;
            if(arrived) static_cast<Contact&>(f)=a.first[i].result;
            for(int step=0;step<steps;++step) {
                if(!arrived || step) fly(f,h);
                f.bed(*this);
                if(p.y<g.radius) f.resolve(axes[1],g.radius-p.y,{},-1,true);
            }
            if(f.impact>5 && g.count>12 && g.chip.seed%4==0)
                w.puff(p,g.velocity,.32,g.chip.seed);
            g.support=f.support;
            g.second=f.second;
            g.normal=f.normalAxis;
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
    };
    if(!parallel) {
        settle(0,int(grains.size()));
        return;
    }
    a.first.resize(grains.size());
    constexpr size_t group=96;
    const size_t jobs=(grains.size()+group-1)/group;
    auto ready=std::make_unique<std::atomic<bool>[]>(jobs);
    std::mutex bed;
    size_t next=0;
    // Only the contiguous prefix of finished flights can see the bed.
    // It contains pre-existing sleepers and earlier deposits. A support
    // may also name a later grain, but only its asleep flag is consulted,
    // and only this ordered pass can change that flag.
    auto drain=[&] {
        size_t first=next;
        while(next<jobs && ready[next].load(std::memory_order_acquire)) ++next;
        if(first<next) settle(int(first*group),int(std::min(grains.size(),next*group)));
    };
    w.run(jobs,[&](size_t j) {
        auto end=std::min(grains.size(),(j+1)*group);
        for(std::size_t i=j*group;i<end;++i) {
            auto& g=grains[i];
            if(g.asleep || g.quiet>0) continue;
            auto& item=a.first[i];
            item.steps=stepsFor(g);
            Fall f(g);
            fly(f,tickTime/item.steps);
            item.result=f;
        }
        ready[j].store(true,std::memory_order_release);
        // Other workers can keep preparing flights while one settles
        // the available prefix. No worker waits for a lower job index.
        std::unique_lock lock(bed,std::try_to_lock);
        if(lock.owns_lock()) drain();
    });
    drain();
}
} // namespace voxics::lab::mill
