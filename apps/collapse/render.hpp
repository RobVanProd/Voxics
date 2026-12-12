#pragma once

#include "scene.hpp"

#include <memory>
#include <span>

namespace voxics::game {

struct RenderTime { double project{},sun{},paint{},effects{}; };
class Renderer {
public:
    Renderer(const Scenery& scenery,int width,int height,unsigned workers=1);
    ~Renderer();
    void draw(const Snapshot&,const Camera&,const Hud&);
    RenderTime timing() const;
    int width() const;
    int height() const;
    std::span<const Color> pixels() const; // 0xXXRRGGBB
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace voxics::game
