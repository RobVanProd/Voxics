#include "state.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace voxics::lab::mill {
namespace {
double roughness(Cell c) {
    // Two scales of masonry damage. Coherent chips interrupt the edge
    // without expanding the cut into a collection of disconnected specks.
    auto p=index(c);
    return (variation(key(p.x/3,p.y/3,p.z/3))-.5)*.32+
           (variation(c*13u)-.5)*.13;
}
// Below this volume an island becomes one or more ballistic fragments.
constexpr int chipLimit=560;
} // namespace

Engine::Engine(const Site& model,Settings settings):
    site(model),cfg(settings),owner(capacity,-1),fixedMass(model.mass),
    fixedHeight(model.mass*model.com.y),fixedCount(int(model.cells.size())) {
    if(!finite(cfg.gravity) || !(cfg.strength>0) || !std::isfinite(cfg.strength) ||
       cfg.workers<1 || cfg.workers>32) throw std::invalid_argument("mill settings");
    for(Cell c:site.cells) {
        owner[c]=0;
        auto& batch=tiles[tile(c)];
        batch.cells.push_back(c);
        batch.dirty=true;
    }
    bodies.emplace_back();
    aggregate=std::make_unique<Aggregate>(*this);
    graph=std::make_unique<Support>(*this);
    dynamics=std::make_unique<Rigid>(*this);
    dirty=true;
    refresh();
}
Engine::~Engine()=default;

void Engine::set(Cell c,int id) {
    if(owner[c]==0) {
        graph->detach(c);
        --fixedCount;
        double mass=properties(site[c].material).mass;
        fixedMass-=mass;
        fixedHeight-=center(c).y*mass;
        tiles[tile(c)].dirty=true;
        for(int d:adj) if(owner[c+d]==0) tiles[tile(c+d)].dirty=true;
        dirty=true;
    }
    if(id<0) {
        debrisMass+=properties(site[c].material).mass;
        ++debrisCount;
    }
    owner[c]=id;
}
void Engine::refresh() {
    if(!dirty) return;
    auto start=Clock::now();
    for(auto& batch:tiles) if(batch.dirty) {
        batch.dirty=false;
        batch.skin=baker.bake(site,owner,0,batch.cells);
    }
    dirty=false;
    remesh=true;
    changed=true;
    stats.build_ms+=ms(start);
}

Body* Engine::release(std::vector<Cell>&& cells,const Body* parent) {
    if(cells.empty()) return nullptr;
    if(!parent) stats.shed+=int(cells.size());
    changed=true;
    if(int(cells.size())<chipLimit) {
        disperse(cells,parent,{},0);
        return nullptr;
    }
    auto t=Clock::now();
    int id=int(bodies.size());
    auto& b=bodies.emplace_back();
    b.cells=std::move(cells);
    std::sort(b.cells.begin(),b.cells.end());
    for(Cell c:b.cells) set(c,id);
    b.skin=baker.bake(site,owner,id,b.cells);
    b.position=b.skin->center;
    if(parent) {
        b.position=parent->pose().apply(b.position);
        b.rotation=parent->rotation;
        b.velocity=parent->at(b.position);
        b.omega=parent->omega;
        b.grounded=parent->grounded;
    }
    live.push_back(id);
    ++stats.released;
    stats.build_ms+=ms(t);
    return &b;
}

// Split at material that actually took an impact. Cut pieces also go
// through the connectivity check, so no invisible bonds span a new hole.
void Engine::breakUp(int id,std::vector<Cell> cells,const Edit* tool) {
    auto& b=bodies[id];
    Vec3 point=b.pose().inverse(tool?tool->point:b.stressPoint);
    Vec3 axis{};
    if(!tool) {
        auto size=b.skin->bounds.max-b.skin->bounds.min;
        unsigned seed=scatter(unsigned(id));
        Vec3 bias=(point-b.skin->center)*.4;
        Vec3 axis0{size.x*(variation(seed)-.5),size.y*(variation(seed+1)-.5),
                   size.z*(variation(seed+2)-.5)};
        axis=normalized(bias+axis0);
        point=b.skin->center+bias*.55;
        ++stats.fractures;
    }
    auto& mask=baker.marks;
    std::vector<Cell> splinters;
    double gap=.064;
    for(Cell c:cells) {
        double d=dot(center(c)-point,axis);
        if(!tool && std::abs(d+.53*roughness(c))<gap) splinters.push_back(c);
        else mask[c]=tool?1:(d+roughness(c)<0?1:2);
    }
    if(!splinters.empty()) {
        stats.crushed+=int(splinters.size());
        disperse(splinters,&b,{},0);
    }
    std::vector<std::vector<Cell>> pieces;
    for(Cell c:cells) if(mask[c]) {
        int side=mask[c];
        auto& next=pieces.emplace_back();
        next.push_back(c);
        mask[c]=0;
        for(size_t k=0;k<next.size();++k) for(int a:adj) {
            Cell n=next[k]+a;
            if(mask[n]==side) {
                mask[n]=0;
                next.push_back(n);
            }
        }
    }
    for(auto& p:pieces) release(std::move(p),&b);
    b.cells={};
    b.skin.reset();
    changed=true;
}

void Engine::edit(const Edit& e) {
    double r=e.radius;
    if(!finite(e.point) || !finite(e.normal) || !(r>=.08 && r<=5.) || lengthSquared(e.normal)>1.01)
        throw std::invalid_argument("invalid mill brush");
    const double reach=r+.23,outer2=reach*reach,inner2=std::max(0.,r-.23)*std::max(0.,r-.23);
    auto hit=[&](Vec3 origin,Cell c) {
        double d=lengthSquared(center(c)-origin);
        if(d>outer2) return false;
        if(d<=inner2) return true;
        double radius=std::max(r*.6,r+roughness(c));
        return d<radius*radius;
    };
    auto nearby=[&](const Aabb& box,Vec3 p) {
        return lengthSquared(p-min(box.max,max(box.min,p)))<=outer2;
    };
    std::vector<Cell> removed;
    for(auto& batch:tiles) if(batch.skin && nearby(batch.skin->bounds,e.point))
        for(Cell c:batch.cells) if(!owner[c] && hit(e.point,c)) removed.push_back(c);
    if(!removed.empty()) {
        stats.removed+=int(removed.size());
        disperse(removed,nullptr,e,1);
    }
    size_t n=live.size();
    for(size_t i=0;i<n;++i) {
        int id=live[i];
        auto& b=bodies[id];
        if(!b.skin) continue;
        Vec3 p=b.pose().inverse(e.point);
        if(!nearby(b.skin->bounds,p)) continue;
        removed.clear();
        std::vector<Cell> keep;
        for(Cell c:b.cells) (hit(p,c)?removed:keep).push_back(c);
        if(!removed.empty()) {
            stats.removed+=int(removed.size());
            disperse(removed,&b,e,1);
            breakUp(id,std::move(keep),&e);
        }
    }
}

void Engine::damage() {
    size_t n=live.size();
    for(size_t i=0;i<n;++i) {
        int id=live[i];
        auto& b=bodies[id];
        if(!b.skin) continue;
        constexpr double extent=1200.;
        double resistance=cfg.strength*b.skin->mass*(1.+extent/b.cells.size());
        if(b.load>0) {
            constexpr double strength=2.65;
            double factor=b.load/(resistance*tickTime*9.81*strength);
            if(factor>1.) {
                b.strain+=std::min(.32,(factor-1)*tickTime*9.);
                b.quiet=0;
            }
            b.load=b.peakLoad=0;
        }
        constexpr double energy=34.;
        if(b.shock>resistance*energy || b.strain>=1) {
            if(b.shock<=resistance*energy) b.stressPoint=b.fulcrum;
            breakUp(id,std::move(b.cells),nullptr);
        }
        b.shock=0;
    }
}

Metrics Engine::step(Edit action) {
    stats={};
    auto t=Clock::now();
    if(action.radius!=0) edit(action);
    damage();
    stats.edit_ms=ms(t)-stats.build_ms;
    t=Clock::now();
    double before=stats.build_ms;
    graph->advance(action);
    stats.structure_ms=ms(t)-(stats.build_ms-before);
    refresh();
    if(changed) {
        std::erase_if(live,[&](int id){return !bodies[id].skin;});
        dynamics->wake();
    }
    dynamics->advance();
    t=Clock::now();
    aggregate->advance();
    stats.chips_ms=ms(t);
    changed=false;
    stats.fixed=fixedCount;
    stats.grains=debrisCount;
    stats.debris=int(aggregate->grains.size());
    stats.bodies=int(live.size());
    double total=fixedHeight;
    for(int id:live) {
        auto& b=bodies[id];
        if(!b.sleeping) ++stats.awake;
        stats.detached+=int(b.cells.size());
        total+=b.position.y*b.skin->mass;
    }
    for(auto& g:aggregate->grains) {
        total+=g.mass*g.chip.position.y;
        stats.active_chips+=!g.asleep;
    }
    stats.vertical_loss=1-total/(site.mass*site.com.y);
    if(stats.fixed+stats.grains+stats.detached!=int(site.cells.size()))
        throw std::logic_error("mill voxel accounting mismatch");
    ++tick;
    return stats;
}

void Engine::capture(Frame& frame) const {
    frame.tick=tick;
    frame.parts.clear();
    frame.chips.clear();
    frame.dust.clear();
    frame.loose=int(live.size());
    frame.awake=stats.awake;
    frame.retained=fixedMass/site.mass;
    frame.drop=stats.vertical_loss;
    for(auto& batch:tiles) if(batch.skin) frame.parts.push_back({0,batch.skin,{},true});
    for(int id:live) {
        const auto& b=bodies[id];
        frame.parts.push_back({id,b.skin,b.pose(),b.sleeping});
    }
    for(auto& g:aggregate->grains) frame.chips.push_back(g.chip);
    for(auto& a:dust) {
        double age=a.age/a.life;
        frame.dust.push_back({a.point,a.size*(.3+age),(1-age)*(1-age),a.seed});
    }
}
std::uint64_t Engine::hash() const {
    std::uint64_t h=14695981039346656037ull;
    mixHash(h,tick);
    mixHash(h,bodies.size());
    hashReal(h,fixedMass);hashReal(h,fixedHeight);hashReal(h,debrisMass);
    mixHash(h,fixedCount);mixHash(h,debrisCount);
    for(Cell c:site.cells) mixHash(h,owner[c]);
    for(int id:live) {
        const auto& b=bodies[id];
        mixHash(h,id);
        hashVec(h,b.position);hashVec(h,b.velocity);hashVec(h,b.omega);
        hashQuat(h,b.rotation);
        mixHash(h,b.sleeping);mixHash(h,b.quiet);mixHash(h,b.grounded);
        hashReal(h,b.shock);hashVec(h,b.stressPoint);
        hashReal(h,b.strain);hashReal(h,b.load);hashReal(h,b.peakLoad);
        hashVec(h,b.fulcrum);
    }
    mixHash(h,aggregate->grains.size());
    for(auto& g:aggregate->grains) {
        hashVec(h,g.chip.position);hashQuat(h,g.chip.rotation);hashVec(h,g.chip.half);
        hashVec(h,g.velocity);hashVec(h,g.omega);hashReal(h,g.mass);
        hashReal(h,g.radius);mixHash(h,g.chip.seed);mixHash(h,unsigned(g.chip.material));
        mixHash(h,g.count);mixHash(h,g.quiet);mixHash(h,g.asleep);mixHash(h,g.support);
        mixHash(h,g.second);hashVec(h,g.normal);
    }
    mixHash(h,dust.size());
    for(auto& a:dust) {
        hashVec(h,a.point);hashVec(h,a.velocity);hashReal(h,a.age);
        hashReal(h,a.life);hashReal(h,a.size);mixHash(h,a.seed);
    }
    return dynamics->hash(graph->hash(h));
}

World::World(const Site& site,Settings settings):site_(site),settings_(settings) {reset();}
World::~World()=default;
void World::reset() {engine_=std::make_unique<Engine>(site_,settings_);}
Metrics World::step(Edit edit) {return engine_->step(edit);}
void World::capture(Frame& frame) const {engine_->capture(frame);}
std::uint64_t World::tick() const {return engine_->tick;}
std::uint64_t World::hash() const {return engine_->hash();}
std::span<const int> World::owners() const {return engine_->owner;}
} // namespace voxics::lab::mill
