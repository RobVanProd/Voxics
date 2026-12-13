#pragma once

#include "voxics/lab/collapse/skin.hpp"
#include "voxics/lab/collapse/targets.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace voxics::game {
using namespace lab::collapse;
using Color=std::uint32_t;
constexpr Vec3 X{1,0,0},Y{0,1,0},Z{0,0,1};

struct Camera {
    Vec3 focus{0,6.45,0};
    double yaw{.67},pitch{.205},distance{38},fov{.67};
    // Off-axis projection in fractions of the image height. It can
    // follow the changing mass center without changing the eye or zoom.
    static constexpr double travel=.152;
    double shift{};
    double track(double drop);
    bool operator==(const Camera&) const=default;
};
struct View {
    Vec3 eye,right,up,forward;
    double focal,hw,hh,cy;
    View(const Camera&,int w,int h);
    Vec3 ray(double x,double y) const;
    Vec3 project(Vec3 p) const;
};

enum class Finish : std::uint8_t { Solid, Stone, Metal, Pane, Louvers, Hazard, Stripe, Block, Ribbed, Asphalt, Broken };
struct UV { float u{},v{}; };
struct Face {
    Vec3 center,u,v; // corners center +/- u +/- v, winding cross(u,v)
    Color color;
    Finish finish;
    bool fragile; // nonstructural glazing and infill break on impact
    bool casts;
    int joint{-1}; // optional tool target for a painted access plate
    bool triangle{}; // omit the +u+v corner for arbitrary artist geometry
    bool textured{};
    std::array<UV,3> uv{}; // optional explicit triangle UVs in glTF orientation
};
using Mesh=std::vector<Face>;
struct Scenery {
    explicit Scenery(const Building&);
    std::vector<Mesh> skins; // in rest-frame coordinates
    Mesh yard;
};

struct Particle {
    Vec3 center,velocity;
    double size,age,life;
    Color color;
    unsigned seed;
    bool dust;
};
struct Shard {
    Vec3 center;
    double size;
    Color color;
    unsigned seed;
};
struct Effects {
    std::vector<Particle> particles;
    std::vector<Shard> chips;
    std::vector<std::uint8_t> shattered;
    Effects();
    void update(const Simulation&);
    bool broken(int id) const { return size_t(id)<shattered.size() && shattered[id]; }
    void clear() { particles.clear(); chips.clear(); shattered.clear(); }
};

// The renderer consumes an immutable snapshot. It never borrows mutable
// state while a different thread advances the world.
struct Snapshot {
    std::vector<SkinPose> poses;
    std::vector<float> stress;
    Effects effects;
    std::uint64_t tick{};
    int loose{},sleeping{};
    bool overloaded{};
    double fallen{},contained{},height{};
    void capture(const Simulation&,const Effects&);
    bool settled() const { return loose>0 && sleeping==loose && !overloaded; }
    bool won() const { return settled() && fallen>=.75 && contained>=.8; }
    int targetOf(int id,const Face& f) const {
        return f.joint>=0 && poses[id].phase==Phase::Fixed && poses[f.joint].phase==Phase::Fixed
               ?f.joint:id;
    }
};

struct Hud {
    int selected{-1};
    bool stress{},paused{},slow{},muted{},visible{true};
    double fps{};
    int edits{},missed{};
};
} // namespace voxics::game
