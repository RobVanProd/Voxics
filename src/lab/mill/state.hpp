#pragma once

#include "voxics/lab/mill/world.hpp"
#include "voxics/lab/publish/ordinals.hpp"
#ifndef __EMSCRIPTEN__
#include "voxics/narrowphase_executor.hpp"
#endif

#include <array>
#include <bit>
#include <chrono>
#include <deque>
#include <limits>
#include <memory>
#include <optional>
#include <utility>

namespace voxics::lab::mill {
using Clock=std::chrono::steady_clock;
inline double ms(Clock::time_point t) {
    return std::chrono::duration<double,std::milli>(Clock::now()-t).count();
}

inline constexpr int side=24;
inline constexpr int tileX=(sx+side-1)/side,tileZ=(sz+side-1)/side;
inline constexpr int tileCount=tileX*tileZ*((sy+side-1)/side);
inline int tile(Cell c) {
    return (c% sx)/side+tileX*((c/sx%sz)/side+tileZ*((c/plane)/side));
}

struct Baker {
    // Below this volume an island goes to the granular layer.
    static constexpr int chipLimit=560;
    struct Strip {Cell begin,end;};
    std::vector<Strip> strips;
    std::vector<unsigned char> marks=std::vector<unsigned char>(capacity);
    publish::Ordinals order{capacity};
    void canonicalize(std::span<Cell> cells);
    std::vector<std::vector<Cell>> islands(std::span<const Cell> cells,bool ordered);
};
struct Tile {
    std::vector<Cell> cells;
    std::shared_ptr<const Skin> skin;
    int count{};
    bool dirty{};
};

struct Body {
    std::shared_ptr<const Skin> skin;
    std::vector<Cell> cells;
    Vec3 position{},velocity{},omega{};
    Quat rotation{};
    bool sleeping{},grounded{};
    int quiet{};
    double shock{},strain{},load{},peakLoad{};
    Vec3 fulcrum{};
    Vec3 stressPoint{};
    Transform pose() const {return {position-rotate(rotation,skin->center),rotation};}
    Vec3 at(Vec3 p) const {return velocity+cross(omega,p-position);}
};

// Preserve the motion at the instant of separation. The source body can
// retire before the new centers and inertia tensors finish building.
struct Birth {
    int id{};
    int parent{};
    Transform pose{};
    Vec3 position{},velocity{},omega{},angularImpulse{};
    std::shared_ptr<const Skin> prepared;
};

// One possible next-step split. No owner, support, inventory or published
// skin changes until the ordinary edit and damage decisions have run.
struct ReleasePlan {
    static constexpr std::size_t minimum=32768;
    struct Member {
        std::vector<Cell> cells;
        std::shared_ptr<const Skin> skin;
    };
    int parent=-1;
    Vec3 point{},axis{};
    std::vector<Cell> source,crushed;
    std::vector<std::vector<Cell>> groups;
    std::vector<Member> members;
};

struct Grain {
    Chip chip;
    Vec3 velocity,omega;
    double mass{};
    int count{};
    double radius{};
    int quiet{},support=-2,second=-2;
    bool asleep{};
    Vec3 normal{};
    int parent{};
    Origin origin{};
};
struct Dust {
    Vec3 point,velocity;
    double age,life,size;
    unsigned seed;
};
struct Support;
struct Rigid;
struct Aggregate;
struct Engine {
    const Site& site;
    const Settings cfg;
    std::vector<int> owner;
    std::vector<Contribution> contributions;
    Inventory stock{};
    Baker baker;
    std::vector<Baker> helpers;
    std::vector<Birth> births;
    ReleasePlan plan;
#ifndef __EMSCRIPTEN__
    std::unique_ptr<DeterministicPairExecutor> workers;
#endif
    template<class F> void run(std::size_t count,F fn) {
#ifndef __EMSCRIPTEN__
        if(workers && count>1) return workers->parallelFor(count,fn);
#endif
        for(std::size_t i=0;i<count;++i) fn(i);
    }
    std::array<Tile,tileCount> tiles;
    std::deque<Body> bodies;
    std::vector<int> live;
    std::unique_ptr<Support> graph;
    std::unique_ptr<Rigid> dynamics;
    std::unique_ptr<Aggregate> aggregate;
    std::vector<Dust> dust;
    // Impacts of mobile bodies on standing material, recorded by the rigid
    // solver and consumed by the next step's damage pass (glass panes).
    std::vector<Vec3> glassHits;
    Metrics stats{};
    double fixedMass{},fixedHeight{},debrisMass{};
    int fixedCount{},debrisCount{};
    bool changed{},dirty{},remesh{};
    std::uint64_t tick{},revision{};

    Engine(const Site&,Settings);
    ~Engine();
    void cutCell(Cell c);
    void refresh(bool rebalance=false);
    Metrics step(Edit,Publication* publication=nullptr);
    void capture(Frame&,bool beforeMotion=false,bool hasChips=false) const;
    std::uint64_t hash() const;
    void edit(const Edit&);
    // Rigid islands arrive in source order, small fragments in flood order.
    Birth* release(std::vector<Cell>&&,int parent=0);
    void disperse(std::span<const Cell> cells,const Body* parent,Origin,Edit edit={});
    void puff(Vec3 point,Vec3 velocity,double amount,unsigned seed);
    void damage();
    void prepareRelease();
    void breakUp(int id,std::vector<Cell> remainder,const Edit* tool);
    void wholePanes(std::vector<Cell>& cells,int id) const;
    void shatterStanding();
};

struct Support {
    struct Impl;
    std::unique_ptr<Impl> impl;
    explicit Support(Engine&);
    ~Support();
    void detach(Cell c);
    bool connect(const Edit&);
    void propose(ReleasePlan&);
    void balance();
    void advance();
    void stress(Vec3 point,double impulse,double speed);
    std::uint64_t hash(std::uint64_t seed) const;
};
struct Rigid {
    struct Impl;
    std::unique_ptr<Impl> impl;
    explicit Rigid(Engine&);
    ~Rigid();
    void publish();
    void advance();
    void wake();
    std::uint64_t hash(std::uint64_t seed) const;
};
struct Aggregate {
    Engine& world;
    std::vector<Grain> grains;
    struct Data;
    std::unique_ptr<Data> data;
    explicit Aggregate(Engine&);
    ~Aggregate();
    void publish();
    void advance();
};

inline void mixHash(std::uint64_t& s,std::uint64_t v) {s=(s^v)*1099511628211ull;}
inline void hashReal(std::uint64_t& s,double v) {mixHash(s,std::bit_cast<std::uint64_t>(v));}
inline void hashVec(std::uint64_t& s,Vec3 v) {hashReal(s,v.x);hashReal(s,v.y);hashReal(s,v.z);}
inline void hashQuat(std::uint64_t& s,Quat q) {hashReal(s,q.w);hashReal(s,q.x);hashReal(s,q.y);hashReal(s,q.z);}
} // namespace voxics::lab::mill
