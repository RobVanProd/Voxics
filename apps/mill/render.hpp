#pragma once

#include "voxics/lab/mill/world.hpp"

#include <functional>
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
    double early{},wait{};
    bool prepared{},layer{};
};
class Renderer {
public:
    Renderer(int width,int height,unsigned workers);
    ~Renderer();
    // Project fragments into private storage. If the world is still
    // building, also rasterize an unlit layer. draw() rechecks all
    // inputs and displays only the complete material revision.
    void prepare(std::span<const Chip>,Camera,const std::function<bool()>& building={});
    // While the index is outstanding we may also fill private shadow
    // buffers. Always pass the publication barrier before writing pixels.
    Timings draw(const Frame&,Camera,std::span<Color>,const std::function<void()>& beforePaint={},
                 const std::function<bool()>& awaitingIndex={});
private:
    struct Impl;
    std::unique_ptr<Impl> renderer_;
};
} // namespace voxics::millgame
