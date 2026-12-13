#pragma once

#include "voxics/lab/mill/world.hpp"

#include <span>

namespace voxics::millgame {
using namespace lab::mill;
using Color=std::uint32_t;
struct Camera {
    Vec3 focus{.6,6.85,0};
    double yaw=.71,pitch=.176,distance=41.5,fov=.635;
    bool operator==(const Camera&) const=default;
};
struct View {
    Vec3 eye,right,down,forward;
    double focal,cx,cy;
    View(Camera,int width,int height);
    Vec3 ray(double x,double y) const;
    Vec3 project(Vec3 p) const;
};
struct Timings {
    double project{},shadow{},paint{},light{},dust{};
    int faces{},casters{};
};
class Renderer {
public:
    Renderer(int width,int height,unsigned workers);
    ~Renderer();
    Timings draw(const Frame&,Camera,std::span<Color>);
private:
    struct Impl;
    std::unique_ptr<Impl> renderer_;
};
} // namespace voxics::millgame
