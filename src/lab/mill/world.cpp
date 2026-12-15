#include "state.hpp"
#include "voxics/lab/publish/products.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <ctime>
#include <unordered_set>

namespace voxics::lab::mill {
namespace {
double callerCpu() {
#ifdef CLOCK_THREAD_CPUTIME_ID
    timespec t;
    if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)==0)
        return t.tv_sec*1000.+t.tv_nsec*1.e-6;
#endif
    return -1;
}

struct Field {
    using Tag=Material;
    const Site& site;
    constexpr double spacing() const {return pitch;}
    constexpr std::array<int,3> steps() const {return {1,plane,sx};}
    constexpr IVec3 coordinates(Cell c) const {return index(c);}
    Tag tag(Cell c) const {return site[c].material;}
    double weight(Cell c) const {return properties(tag(c)).mass;}
};

double roughness(Cell c) {
    // Two scales of masonry damage. Coherent chips interrupt the edge
    // without expanding the cut into a collection of disconnected specks.
    auto p=index(c);
    return (variation(key(p.x/3,p.y/3,p.z/3))-.5)*.32+
           (variation(c*13u)-.5)*.13;
}
} // namespace

Engine::Engine(const Site& model,Settings settings):
    site(model),cfg(settings),owner(capacity,-1),fixedMass(model.mass),
    fixedHeight(model.mass*model.com.y),fixedCount(int(model.cells.size())) {
    if(!finite(cfg.gravity) || !(cfg.strength>0) || !std::isfinite(cfg.strength) ||
       cfg.workers<1 || cfg.workers>32) throw std::invalid_argument("mill settings");
#ifndef __EMSCRIPTEN__
    if(cfg.workers>1) workers=std::make_unique<DeterministicPairExecutor>(cfg.workers);
    helpers.resize(std::min(cfg.workers,4u)-1);
#else
    if(cfg.workers!=1) throw std::invalid_argument("one mill physics worker in wasm");
#endif
    contributions.reserve(site.cells.size());
    for(Cell c:site.cells) {
        owner[c]=0;
        ++stock[std::size_t(site[c].material)].fixed;
        auto& batch=tiles[tile(c)];
        batch.cells.push_back(c);
        ++batch.count;
        batch.dirty=true;
    }
    bodies.emplace_back();
    aggregate=std::make_unique<Aggregate>(*this);
    graph=std::make_unique<Support>(*this);
    dynamics=std::make_unique<Rigid>(*this);
    dirty=true;
    refresh();
    dynamics->publish();
    aggregate->publish();
    changed=false;
}
Engine::~Engine()=default;

// A local carve can split a patch and expose any of its neighbors. A
// whole-patch release handles the same work once, in Support::connected.
void Engine::cutCell(Cell c) {
    graph->detach(c);
    auto& t=tiles[tile(c)];
    --t.count;
    t.dirty=dirty=true;
    for(int d:adj) if(owner[c+d]==0) tiles[tile(c+d)].dirty=true;
}

void Engine::refresh(bool rebalance) {
    if(!dirty && births.empty()) {
        if(rebalance) graph->balance();
        return;
    }
    auto start=Clock::now();
    // The complete owner map is now immutable through the join. Local
    // meshes, occupied collision runs and mass all see that same version.
    publish::Products<Material> jobs;
    for(auto& birth:births) {
        auto& b=bodies[birth.id];
        // Compare the entire ordered member and each live assignment.
        // Its rest material comes from the same immutable Site. A pose,
        // velocity and collision index are always installed per new ID.
        if(birth.parent==plan.parent) for(auto& m:plan.members) {
            if(!m.skin || m.cells!=b.cells) continue;
            for(Cell c:b.cells) if(owner[c]!=birth.id)
                throw std::logic_error("prepared member owner mismatch");
            birth.prepared=std::move(m.skin);
            break;
        }
        if(!birth.prepared) jobs.addMember(birth.id,b.cells,b.skin);
    }
    if(dirty) for(auto& batch:tiles) if(batch.dirty) {
        auto cells=std::span<const Cell>(batch.cells);
        jobs.add(0,batch.count,cells,batch.skin);
        ++stats.rebuilt_tiles;
    }
    auto total=jobs.finish(Field{site},owner,helpers.size()+1,
        [&](auto n,auto fn){run(n,fn);},
        [&]{if(rebalance) graph->balance();},
        [&](std::size_t lane){return std::span((lane?helpers[lane-1]:baker).marks);});
    stats.rebuilt_cells+=int(total.cells);
    stats.new_boxes+=int(total.boxes);
    stats.new_panels+=int(total.panels);
    for(auto& birth:births) {
        auto& b=bodies[birth.id];
        if(birth.prepared) {
            b.skin=std::move(birth.prepared);
            stats.reused_cells+=b.skin->count;
            stats.rebuilt_cells+=b.skin->count;
            stats.new_boxes+=int(b.skin->solids.size());
            stats.new_panels+=int(b.skin->panels.size());
        }
        b.position=b.skin->center;
        if(birth.parent) {
            b.position=birth.pose.apply(b.position);
            b.rotation=birth.pose.rotation;
            b.omega=birth.omega;
            b.velocity=birth.velocity+cross(b.omega,b.position-birth.position);
        } else {
            b.velocity=birth.velocity;
            b.omega+=b.skin->inverse*birth.angularImpulse;
        }
    }
    births.clear();
    if(dirty) {
        for(auto& batch:tiles) batch.dirty=false;
        dirty=false;
        remesh=true;
    }
    changed=true;
    stats.build_ms+=ms(start);
}

Birth* Engine::release(std::vector<Cell>&& cells,int source) {
    if(cells.empty()) return nullptr;
    const Body* parent=source?&bodies[source]:nullptr;
    if(!parent) stats.shed+=int(cells.size());
    changed=true;
    if(int(cells.size())<Baker::chipLimit) {
        disperse(cells,parent,Origin::SmallIsland);
        return nullptr;
    }
    auto t=Clock::now();
    int id=int(bodies.size());
    auto& b=bodies.emplace_back();
    b.cells=std::move(cells);
    stats.transfers+=int(b.cells.size());
    if(parent) {
        // Both owners are mobile. No standing voxel or bond changes.
        for(Cell c:b.cells) owner[c]=id;
    } else {
        // All cells here come from the standing structure. Debit the
        // totals in the original source order, including roundoff.
        double mass=fixedMass,moment=fixedHeight;
        for(Cell c:b.cells) {
            if(owner[c]) throw std::logic_error("invalid standing transfer");
            auto material=site[c].material;
            auto& bin=stock[std::size_t(material)];
            --bin.fixed;
            ++bin.rigid;
            double m=properties(material).mass;
            mass-=m;
            moment-=center(c).y*m;
            owner[c]=id;
        }
        fixedCount-=int(b.cells.size());
        fixedMass=mass;
        fixedHeight=moment;
    }
    auto& birth=births.emplace_back();
    birth.id=id;
    if(parent) {
        birth.parent=source;
        birth.pose=parent->pose();
        birth.position=parent->position;
        birth.velocity=parent->velocity;
        birth.omega=parent->omega;
        b.grounded=parent->grounded;
    }
    live.push_back(id);
    ++stats.released;
    stats.build_ms+=ms(t);
    return &birth;
}

namespace {
struct ImpactPlane {Vec3 point,axis;};
ImpactPlane impactPlane(const Body& b,int id,Vec3 hit) {
    auto size=b.skin->bounds.max-b.skin->bounds.min;
    unsigned seed=scatter(unsigned(id));
    Vec3 bias=(b.pose().inverse(hit)-b.skin->center)*.4;
    Vec3 axis0{size.x*(variation(seed)-.5),size.y*(variation(seed+1)-.5),
               size.z*(variation(seed+2)-.5)};
    return {b.skin->center+bias*.55,normalized(bias+axis0)};
}
void splitImpact(std::span<const Cell> cells,ImpactPlane cut,std::span<unsigned char> mask,
                 std::vector<Cell>& splinters) {
    auto [point,axis]=cut;
    for(std::size_t i=0;i<cells.size();) {
        Cell first=cells[i++],end=first+1;
        // The empty apron separates X runs. Keep the dot product in
        // X,Y,Z order while sharing the two constant terms in a run.
        while(i<cells.size() && cells[i]==end) {++i;++end;}
        auto p=center(first)-point;
        double dy=p.y*axis.y,dz=p.z*axis.z;
        for(Cell c=first;c<end;++c) {
            double d=(center(c).x-point.x)*axis.x+dy+dz;
            // Both variations lie in [0,1). The largest perturbation
            // is .225 m, and .064 + .53 * .225 is inside that bound.
            if(std::abs(d)>.23) {
                mask[c]=d<0?1:2;
                continue;
            }
            double edge=roughness(c);
            if(std::abs(d+.53*edge)<.064) splinters.push_back(c);
            else mask[c]=d+edge<0?1:2;
        }
    }
}
} // namespace

// Split at material that actually took an impact. Cut pieces also go
// through the connectivity check, so no invisible bonds span a new hole.
void Engine::breakUp(int id,std::vector<Cell> cells,const Edit* tool) {
    auto& b=bodies[id];
    std::vector<Cell> splinters;
    bool reuse=false;
    if(tool) {
        for(Cell c:cells) baker.marks[c]=1;
    } else {
        ++stats.fractures;
        auto cut=impactPlane(b,id,b.stressPoint);
        reuse=plan.parent==id && plan.point==cut.point && plan.axis==cut.axis && plan.source==cells;
        if(reuse) splinters=std::move(plan.crushed);
        else splitImpact(cells,cut,baker.marks,splinters);
    }
    if(!splinters.empty()) {
        stats.crushed+=int(splinters.size());
        disperse(splinters,&b,Origin::Impact);
    }
    auto pieces=reuse?std::move(plan.groups):baker.islands(cells,false);
    for(auto& p:pieces) release(std::move(p),id);
    b.cells={};
    b.skin.reset();
    changed=true;
}

// Glass is brittle: a pane (a lite between trim bars) fails as a whole.
// Grow every glass cell in `cells` to its 6-connected glass component of
// the same owner. Order is the breadth-first order from the given cells.
void Engine::wholePanes(std::vector<Cell>& cells,int id) const {
    std::vector<Cell> queue;
    std::unordered_set<Cell> seen(cells.begin(),cells.end());
    for(Cell c:cells) if(site[c].material==Material::Glass) queue.push_back(c);
    for(std::size_t q=0;q<queue.size();++q) for(int d:adj) {
        Cell n=queue[q]+d;
        if(owner[n]!=id || site[n].material!=Material::Glass || !seen.insert(n).second) continue;
        queue.push_back(n);
        cells.push_back(n);
    }
}

// A mobile body that struck standing material shatters standing panes
// within half a metre of the contact centre on the next step.
void Engine::shatterStanding() {
    if(!cfg.brittleGlass) glassHits.clear();
    if(glassHits.empty()) return;
    constexpr double reach=.5;
    std::vector<Cell> panes;
    std::unordered_set<Cell> taken;
    for(Vec3 point:glassHits) {
        std::vector<Cell> seeds;
        for(auto& batch:tiles) {
            if(!batch.skin) continue;
            const auto& box=batch.skin->bounds;
            if(lengthSquared(point-min(box.max,max(box.min,point)))>reach*reach) continue;
            for(Cell c:batch.cells)
                if(!owner[c] && site[c].material==Material::Glass && !taken.count(c) &&
                   lengthSquared(center(c)-point)<=reach*reach) seeds.push_back(c);
        }
        if(seeds.empty()) continue;
        std::sort(seeds.begin(),seeds.end());
        wholePanes(seeds,0);
        for(Cell c:seeds) if(taken.insert(c).second) panes.push_back(c);
    }
    glassHits.clear();
    if(panes.empty()) return;
    stats.shattered+=int(panes.size());
    for(Cell c:panes) cutCell(c);
    disperse(panes,nullptr,Origin::Impact);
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
        auto hit_cells=removed.size();
        if(cfg.brittleGlass) wholePanes(removed,0);
        stats.shattered+=int(removed.size()-hit_cells);
        stats.removed+=int(removed.size());
        disperse(removed,nullptr,Origin::Cut,e);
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
            auto hit_cells=removed.size();
            if(cfg.brittleGlass) wholePanes(removed,id);
            if(removed.size()>hit_cells) {
                stats.shattered+=int(removed.size()-hit_cells);
                std::unordered_set<Cell> gone(removed.begin()+std::ptrdiff_t(hit_cells),removed.end());
                std::erase_if(keep,[&](Cell c){return gone.count(c)>0;});
            }
            stats.removed+=int(removed.size());
            disperse(removed,&b,Origin::Cut,e);
            breakUp(id,std::move(keep),&e);
        }
    }
}

namespace {
struct Damage {
    double strain;
    bool loaded,fracture;
    Vec3 hit;
};
Damage assess(const Body& b,double strength) {
    constexpr double extent=1200.,limit=2.65,energy=34.;
    double resistance=strength*b.skin->mass*(1.+extent/b.cells.size());
    double strain=b.strain;
    bool loaded=false;
    if(b.load>0) {
        double factor=b.load/(resistance*tickTime*9.81*limit);
        if(factor>1.) {
            strain+=std::min(.32,(factor-1)*tickTime*9.);
            loaded=true;
        }
    }
    bool impact=b.shock>resistance*energy;
    return {strain,loaded,impact || strain>=1,impact?b.stressPoint:b.fulcrum};
}
} // namespace

void Engine::damage() {
    shatterStanding();
    size_t n=live.size();
    for(size_t i=0;i<n;++i) {
        int id=live[i];
        auto& b=bodies[id];
        if(!b.skin) continue;
        auto next=assess(b,cfg.strength);
        b.strain=next.strain;
        if(next.loaded) b.quiet=0;
        if(b.load>0) b.load=b.peakLoad=0;
        // Any contact the solver counts as an impact (closing speed of at
        // least 1.25 m/s) shatters every pane the body carries. The frame
        // that remains is regrouped, and fractures if the impact demands.
        if(cfg.brittleGlass && b.shock>0) {
            std::vector<Cell> glass,keep;
            for(Cell c:b.cells) (site[c].material==Material::Glass?glass:keep).push_back(c);
            if(!glass.empty()) {
                stats.shattered+=int(glass.size());
                disperse(glass,&b,Origin::Impact);
                if(next.fracture) b.stressPoint=next.hit;
                const Edit regroup{};
                breakUp(id,std::move(keep),next.fracture?nullptr:&regroup);
                b.shock=0;
                continue;
            }
        }
        if(next.fracture) {
            b.stressPoint=next.hit;
            breakUp(id,std::move(b.cells),nullptr);
        }
        b.shock=0;
    }
}

void Engine::prepareRelease() {
    if(!cfg.prepareReleases || cfg.workers<2) return;
    auto start=Clock::now();
    // At most one source. Only the just-completed tick's bonds, loads
    // and shocks are available here. User edits always take priority.
    if(stats.bonds_failed) graph->propose(plan);
    if(plan.parent<0) for(int id:live) {
        const auto& b=bodies[id];
        if(b.cells.size()<ReleasePlan::minimum) continue;
        auto next=assess(b,cfg.strength);
        if(!next.fracture) continue;
        auto cut=impactPlane(b,id,next.hit);
        plan.parent=id;
        plan.point=cut.point;
        plan.axis=cut.axis;
        plan.source=b.cells;
        splitImpact(b.cells,cut,baker.marks,plan.crushed);
        plan.groups=baker.islands(b.cells,false);
        break;
    }
    for(const auto& group:plan.groups) if(group.size()>=8192) {
        auto& m=plan.members.emplace_back();
        m.cells=group;
        m.skin=publish::prepareMember(Field{site},owner,plan.parent,m.cells,
            [&](auto n,auto fn){run(n,fn);},
            [&](std::size_t lane){return std::span((lane?helpers[lane-1]:baker).marks);});
        stats.prepared_cells+=m.skin->count;
    }
    stats.prepare_ms=ms(start);
}

Metrics Engine::step(Edit action,Publication* publication) {
    stats={};
    auto t=Clock::now();
    auto start=t;
    if(action.radius!=0) {
        plan={};
        edit(action);
    }
    damage();
    stats.edit_ms=ms(t)-stats.build_ms;
    t=Clock::now();
    double before=stats.build_ms;
    bool rebalance=graph->connect(action);
    stats.ownership_ms=ms(start);
    // The edit and the support split have created all of this tick's
    // fragments. The next change to them will be motion, after ready().
    bool early=publication && publication->chipsReady && changed && !aggregate->grains.empty();
    double copied=0;
    if(early) {
        auto copy=Clock::now();
        auto& chips=publication->frame.chips;
        chips.clear();
        chips.reserve(aggregate->grains.size());
        for(const auto& g:aggregate->grains) chips.push_back(g.chip);
        copied=ms(copy);
        publication->chipsReady();
    }
    refresh(rebalance);
    plan={};
    graph->advance();
    stats.structure_ms=ms(t)-(stats.build_ms-before)-copied;
    if(stats.transfers) revision=tick+1;
    auto snapshot=[&] {
        auto copy=Clock::now();
        capture(publication->frame,true,early);
        publication->snapshotMs=ms(copy)+copied;
    };
    bool stage=changed && publication && publication->surfacesReady;
    if(changed) {
        std::erase_if(live,[&](int id){return !bodies[id].skin;});
        dynamics->wake();
        // Skins now contain both the draw panels and the exact occupied
        // runs. The following acceleration structures read those skins
        // and cannot alter the frame, including its wake state.
        if(stage) {
            snapshot();
            stats.surfaces_ms=ms(start);
            publication->surfacesReady();
        }
        auto cpu=callerCpu();
        auto treeStart=Clock::now();
        dynamics->publish();
        aggregate->publish();
        stats.tree_ms=ms(treeStart);
        auto end=callerCpu();
        if(cpu>=0 && end>=cpu) stats.tree_caller_cpu_ms=end-cpu;
        stats.collision_ms+=stats.tree_ms;
    }
    stats.ready_ms=ms(start);
    if(publication) {
        if(!stage) snapshot();
        if(publication->ready) publication->ready();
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
    prepareRelease();
    ++tick;
    return stats;
}

void Engine::capture(Frame& frame,bool beforeMotion,bool hasChips) const {
    frame.tick=tick+beforeMotion;
    frame.poseTick=tick;
    frame.revision=revision;
    frame.inventory=stock;
    frame.parts.clear();
    if(!hasChips) frame.chips.clear();
    frame.dust.clear();
    frame.loose=int(live.size());
    frame.awake=0;
    frame.retained=fixedMass/site.mass;
    double total=fixedHeight;
    for(auto& batch:tiles) if(batch.skin) frame.parts.push_back({0,batch.skin,{},true});
    for(int id:live) {
        const auto& b=bodies[id];
        frame.parts.push_back({id,b.skin,b.pose(),b.sleeping});
        frame.awake+=!b.sleeping;
        if(beforeMotion) total+=b.position.y*b.skin->mass;
    }
    for(const auto& g:aggregate->grains) {
        if(!hasChips) frame.chips.push_back(g.chip);
        if(beforeMotion) total+=g.mass*g.chip.position.y;
    }
    frame.drop=beforeMotion?1-total/(site.mass*site.com.y):stats.vertical_loss;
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
    if(cfg.brittleGlass) {
        mixHash(h,glassHits.size());
        for(Vec3 p:glassHits) hashVec(h,p);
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
Metrics World::step(Edit edit,Publication* publication) {return engine_->step(edit,publication);}
void World::capture(Frame& frame) const {engine_->capture(frame);}
std::uint64_t World::tick() const {return engine_->tick;}
std::uint64_t World::hash() const {return engine_->hash();}
std::span<const int> World::owners() const {return engine_->owner;}
std::span<const Contribution> World::contributions() const {return engine_->contributions;}
const Inventory& World::inventory() const {return engine_->stock;}
Fragment World::fragment(std::size_t chip) const {
    auto& g=engine_->aggregate->grains.at(chip);
    return {g.parent,g.count,g.mass,g.origin};
}
} // namespace voxics::lab::mill
