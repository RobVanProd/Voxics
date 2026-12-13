#pragma once

#include "voxics/lab/mill/world.hpp"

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
    std::vector<unsigned char> marks=std::vector<unsigned char>(capacity);
    std::shared_ptr<const Skin> bake(const Site&,std::span<const int> owner,int id,
                                     std::span<const Cell> list);
};
struct Tile {
    std::vector<Cell> cells;
    std::shared_ptr<const Skin> skin;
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

struct Grain {
    Chip chip;
    Vec3 velocity,omega;
    double mass{};
    int count{};
    double radius{};
    int quiet{},support=-2,second=-2;
    bool asleep{};
    Vec3 normal{};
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
    Baker baker;
    std::array<Tile,tileCount> tiles;
    std::deque<Body> bodies;
    std::vector<int> live;
    std::unique_ptr<Support> graph;
    std::unique_ptr<Rigid> dynamics;
    std::unique_ptr<Aggregate> aggregate;
    std::vector<Dust> dust;
    Metrics stats{};
    double fixedMass{},fixedHeight{},debrisMass{};
    int fixedCount{},debrisCount{};
    bool changed{},dirty{},remesh{};
    std::uint64_t tick{};

    Engine(const Site&,Settings);
    ~Engine();
    void set(Cell c,int id);
    void refresh();
    Metrics step(Edit);
    void capture(Frame&) const;
    std::uint64_t hash() const;
    void edit(const Edit&);
    Body* release(std::vector<Cell>&&,const Body* parent=nullptr);
    void disperse(std::span<const Cell> cells,const Body* parent,Edit edit,double speed);
    void puff(Vec3 point,Vec3 velocity,double amount,unsigned seed);
    void damage();
    void breakUp(int id,std::vector<Cell> remainder,const Edit* tool);
};

struct Support {
    struct Impl;
    std::unique_ptr<Impl> impl;
    explicit Support(Engine&);
    ~Support();
    void detach(Cell c);
    void advance(const Edit&);
    void stress(Vec3 point,double impulse,double speed);
    std::uint64_t hash(std::uint64_t seed) const;
};
struct Rigid {
    struct Impl;
    std::unique_ptr<Impl> impl;
    explicit Rigid(Engine&);
    ~Rigid();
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
    void advance();
};

inline void mixHash(std::uint64_t& s,std::uint64_t v) {s=(s^v)*1099511628211ull;}
inline void hashReal(std::uint64_t& s,double v) {mixHash(s,std::bit_cast<std::uint64_t>(v));}
inline void hashVec(std::uint64_t& s,Vec3 v) {hashReal(s,v.x);hashReal(s,v.y);hashReal(s,v.z);}
inline void hashQuat(std::uint64_t& s,Quat q) {hashReal(s,q.w);hashReal(s,q.x);hashReal(s,q.y);hashReal(s,q.z);}
} // namespace voxics::lab::mill
