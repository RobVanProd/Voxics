#include "voxics/lab/collapse/simulation.hpp"
#include "dynamics.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <stdexcept>

namespace voxics::lab::collapse {
namespace {

using Clock=std::chrono::steady_clock;
constexpr double joint_strength = 653000.0;
constexpr double seam_strength = 178000.0;

// Small, symmetric positive definite grounded spring network. One vertical
// degree of freedom per connected bay, with compressive/tensile pier links
// and weaker shear links between neighbouring decks. All forces are signed.
using Vector=std::array<double,nodes>;
using Matrix=std::array<Vector,nodes>;
void solve(Matrix& m,Vector& rhs) {
    for(int k=0;k<nodes;++k) {
        if(!(m[k][k]>0)) throw std::runtime_error("ungrounded support matrix");
        for(int i=k+1;i<nodes;++i) if(m[i][k]!=0) {
            const double f=m[i][k]/m[k][k];
            for(int j=k+1;j<nodes;++j) m[i][j]-=f*m[k][j];
            rhs[i]-=f*rhs[k];
        }
    }
    for(int i=nodes-1;i>=0;--i) {
        for(int j=i+1;j<nodes;++j) rhs[i]-=m[i][j]*rhs[j];
        rhs[i]/=m[i][i];
    }
}

} // namespace

Simulation::Simulation(const Building& scene,Config config): scene_(scene),config_(config) {
    if(!finite(config_.gravity) || config_.gravity.x!=0 || config_.gravity.z!=0 ||
       config_.gravity.y>0 || !(config_.strength>0) || !std::isfinite(config_.strength))
        throw std::invalid_argument("invalid collapse settings");
    body_.resize(scene_.pieces.size());
    shocks_.resize(body_.size());
    dynamics_=std::make_unique<Dynamics>(*this);
    reset();
}

Simulation::~Simulation()=default;

void Simulation::reset() {
    tick_=crumbled_=0;
    stats_={};
    events_.clear();
    links_.clear();
    std::fill(shocks_.begin(),shocks_.end(),0);
    for(size_t i=0;i<body_.size();++i) {
        auto& p=scene_.pieces[i];
        body_[i]={p.parent<0?Phase::Fixed:Phase::Dormant,p.rest};
    }
    // Each pier's link index is its bay index. Ground is the only anchor.
    for(int i=0;i<nodes;++i)
        links_.push_back({i,i<bays?-1:i-bays,true,60e6,joint_strength*config_.strength});
    for(int i=0;i<nodes;++i) {
        if(i%nx) links_.push_back({i,i-1,false,29e6,seam_strength*config_.strength});
        if((i% bays)>=nx) links_.push_back({i,i-nx,false,32e6,seam_strength*config_.strength});
    }
    dynamics_->reset();
    balance();
}

void Simulation::release(int id) {
    if(!fixed(id)) return;
    dynamics_->wake(id);
    auto& b=body_[id];
    b.phase=Phase::Loose;
    events_.push_back({Event::Release,id,b.position,{},0});
    ++stats_.releases;
    dirty_=true;
}

void Simulation::fracture(int id,double energy) {
    const Part& p=scene_.pieces[id];
    auto& b=body_[id];
    if(!p.splittable() || !b.visible()) return;
    release(id);
    dynamics_->wake(id);
    b.phase=Phase::Spent;
    const auto [a,c]=p.children;
    std::uint64_t cells=p.map.solidVoxelCount();
    for(int child:p.children) {
        const Part& q=scene_.pieces[child];
        cells-=q.map.solidVoxelCount();
        const Vec3 offset=rotate(b.rotation,q.rest-p.rest);
        body_[child]={Phase::Loose,b.position+offset,b.velocity+cross(b.omega,offset),b.omega,b.rotation};
    }
    const Vec3 point=(body_[a].position+body_[c].position)*0.5;
    if(energy>0) {
        // Buckling at a keyed joint releases stored strain energy at a
        // common point. Paired opposite impulses conserve linear and angular
        // momentum. No angular lock or velocity kick on ordinary release.
        const Vec3 axis=rotate(b.rotation,normalized(Vec3{
            (p.node%nx<2?-1.0:1.0)*.42,0,(p.node%bays<nx?-1.:1.)}));
        const Mat3 r=rotationMatrix(b.rotation);
        double k=0;
        for(int child:p.children) {
            const auto& m=scene_.pieces[child].mass;
            Vec3 arm=cross(point-body_[child].position,axis);
            k+=m.inverse_mass+dot(arm,r*m.inverse_inertia*transpose(r)*arm);
        }
        Vec3 impulse=axis*std::sqrt(2*energy/k);
        for(int child:p.children) {
            auto& z=body_[child];
            const auto& m=scene_.pieces[child].mass;
            z.velocity+=impulse*m.inverse_mass;
            z.omega+=r*m.inverse_inertia*transpose(r)*cross(point-z.position,impulse);
            impulse=-impulse;
        }
    }
    crumbled_+=cells;
    ++stats_.fractures;
    events_.push_back({cells?Event::Crush:Event::Crack,id,point,b.velocity,energy,cells});
}

void Simulation::sever(int edge) {
    auto& link=links_[edge];
    if(link.broken) return;
    link.broken=true;
    link.damage=1;
    ++stats_.links_failed;
    dirty_=true;
    if(link.axial) {
        int pier=scene_.cells[link.a].pier;
        if(fixed(pier)) fracture(pier,0.5*link.force*link.force/link.stiffness);
    } else {
        int a=scene_.cells[link.a].slab,b=scene_.cells[link.b].slab;
        events_.push_back({Event::Crack,a,(body_[a].position+body_[b].position)*0.5,{},0});
    }
}

void Simulation::edit(int id) {
    if(id<0 || id>=int(body_.size()) || !body_[id].visible()) return;
    const auto& p=scene_.pieces[id];
    const auto& b=body_[id];
    events_.push_back({Event::Cut,id,b.position,b.velocity,0});
    if(fixed(id) && p.kind==Kind::Pier) {
        sever(p.node);
    } else if(p.splittable()) {
        fracture(id,0);
    } else if(fixed(id) && p.kind!=Kind::Trim) {
        release(id);
    } else {
        // A direct player cut mills trim or a loose non-divisible piece.
        // Nothing fades or gets deleted by the physics or sleep system.
        dynamics_->wake(id);
        dirty_=dirty_ || fixed(id);
        body_[id].phase=Phase::Spent;
        auto count=p.map.solidVoxelCount();
        crumbled_+=count;
        events_.push_back({Event::Crush,id,b.position,b.velocity,0,count});
    }
}

void Simulation::balance() {
    std::array<bool,nodes> live{},grounded{};
    for(int i=0;i<nodes;++i) live[i]=fixed(scene_.cells[i].slab);
    // Flood through surviving links in either direction. An overhang can
    // be supported by its neighbours, including through an upper deck.
    bool changed;
    do {
        changed=false;
        for(const auto& e:links_) {
            if(e.broken || !live[e.a] || (e.b>=0 && !live[e.b])) continue;
            if(!grounded[e.a] && (e.b<0 || grounded[e.b])) grounded[e.a]=changed=true;
            if(grounded[e.a] && e.b>=0 && !grounded[e.b]) grounded[e.b]=changed=true;
        }
    } while(changed);
    Matrix m{};
    Vector loads{};
    for(int i=0;i<nodes;++i) {
        const Bay& bay=scene_.cells[i];
        if(!grounded[i]) {
            for(int id:bay.parts()) release(id);
            m[i][i]=1;
        } else {
            if(i>=bays && !grounded[i-bays]) release(bay.pier);
            for(int id:bay.parts()) if(fixed(id)) loads[i]-=scene_.pieces[id].mass.mass*config_.gravity.y;
        }
    }
    for(auto& e:links_) {
        if(!grounded[e.a] || (e.b>=0 && !grounded[e.b])) e.broken=true;
        if(e.broken) { e.force=0; continue; }
        m[e.a][e.a]+=e.stiffness;
        if(e.b>=0) {
            m[e.b][e.b]+=e.stiffness;
            m[e.a][e.b]-=e.stiffness;
            m[e.b][e.a]-=e.stiffness;
        }
    }
    solve(m,loads);
    stress_.fill(0);
    for(auto& e:links_) if(!e.broken) {
        e.force=e.stiffness*(loads[e.a]-(e.b>=0?loads[e.b]:0));
        double ratio=std::abs(e.force)/e.capacity;
        stress_[e.a]=std::max(stress_[e.a],ratio);
        if(e.b>=0) stress_[e.b]=std::max(stress_[e.b],ratio);
    }
    dirty_=false;
}

double Simulation::stress(int id) const {
    if(id<0 || id>=int(body_.size()) || !fixed(id)) return 0;
    auto& p=scene_.pieces[id];
    if(p.kind==Kind::Pier) {
        auto& edge=links_[p.node];
        return std::abs(edge.force)/edge.capacity;
    }
    return stress_[p.node];
}

void Simulation::structure() {
    for(int id=0;id<int(shocks_.size());++id) {
        if(shocks_[id]<=0) continue;
        const auto& p=scene_.pieces[id];
        if(fixed(id) && p.kind==Kind::Pier) sever(p.node);
        else if(p.splittable()) fracture(id,0);
        else release(id);
        shocks_[id]=0;
    }
    if(dirty_) balance();
    // Damage integrates excess load. All decisions in this pass see the
    // same equilibrium. Only a broken link or a mass change invalidates it.
    for(int k=0;k<int(links_.size());++k) {
        Link& e=links_[k];
        if(e.broken) continue;
        double excess=std::abs(e.force)/e.capacity-1;
        if(excess<=0) continue;
        e.damage+=dt*32*excess;
        if(e.damage>=1) sever(k);
    }
    if(dirty_) balance();
}

void Simulation::impact(int id,Vec3 point,double impulse,double closing) {
    if(id<0 || closing<1.25) return;
    const auto& p=scene_.pieces[id];
    double severity=impulse/p.mass.mass;
    if(severity>0.25) events_.push_back({Event::Impact,id,point,body_[id].velocity,severity});
    if( severity>(p.kind==Kind::Slab?1.6:1.0) * (fixed(id)?1.7:1.0) *config_.strength )
        shocks_[id]=std::max(shocks_[id],severity);
}

Metrics Simulation::step(int cut) {
    const auto begin=Clock::now();
    events_.clear();
    stats_={};
    edit(cut);
    structure();
    stats_.structure_ms=std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
    dynamics_->solve();
    ++tick_;
    for(auto& b:body_) if(b.phase==Phase::Loose) {
        ++stats_.loose;
        stats_.sleeping+=b.sleeping;
        stats_.awake+=!b.sleeping;
        stats_.peak_speed=std::max(stats_.peak_speed,length(b.velocity));
    }
    return stats_;
}

int Simulation::pick(Vec3 eye,Vec3 direction) const {
    int best=-1;
    double nearest=1e6;
    for(int i=0;i<int(body_.size());++i) {
        const auto& b=body_[i];
        if(!b.visible()) continue;
        Vec3 ray=inverseRotate(b.rotation,direction);
        Vec3 local=inverseRotate(b.rotation,eye-b.position);
        for(const auto& box:scene_.pieces[i].solids) {
            double lo=0,hi=nearest;
            Vec3 from=local-box.center;
            for(int k=0;k<3;++k) {
                if(std::abs(ray[k])<1e-12) {
                    if(std::abs(from[k])>box.half[k]) hi=-1;
                } else {
                    double t=-from[k]/ray[k],r=box.half[k]/std::abs(ray[k]);
                    lo=std::max(lo,t-r);
                    hi=std::min(hi,t+r);
                }
            }
            if(lo<hi) { nearest=lo; best=i; }
        }
    }
    return best;
}

std::uint64_t Simulation::hash() const {
    std::uint64_t h=14695981039346656037ULL;
    auto add=[&](std::uint64_t w){ h=(h^w)*1099511628211ULL; };
    auto real=[&](double v){ add(std::bit_cast<std::uint64_t>(v)); };
    auto vec=[&](Vec3 v){ real(v.x);real(v.y);real(v.z); };
    add(tick_);add(crumbled_);add(config_.sleep);real(config_.strength);vec(config_.gravity);
    for(const auto& b:body_) {
        add(unsigned(b.phase));add(b.sleeping);add(b.quiet);add(b.touched_ground);
        vec(b.position);vec(b.velocity);vec(b.omega);
        real(b.rotation.w);real(b.rotation.x);real(b.rotation.y);real(b.rotation.z);
    }
    for(const auto& e:links_) { real(e.force);real(e.damage);add(e.broken); }
    for(double v:shocks_) real(v);
    return dynamics_->hash(h);
}
} // namespace voxics::lab::collapse
