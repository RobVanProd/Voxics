#pragma once

#include "scene.hpp"

#include <memory>
#include <span>

namespace voxics::game {

struct RenderTime { double project{},sun{},paint{},effects{}; };
enum class PixelPath { Auto, Portable };
class Renderer {
public:
    Renderer(const Scenery& scenery,int width,int height,unsigned workers=1,PixelPath=PixelPath::Auto);
    ~Renderer();
    // At a frame boundary, after replacing the skins in the same Scenery.
    void refreshSkins();
    void draw(const Snapshot&,const Camera&,const Hud&);
    // Render directly to a tightly packed, writable XRGB8888 surface.
    // The caller owns this storage until drawTo returns. pixels() always
    // refers to the internal buffer used by draw().
    void drawTo(std::span<Color> target,const Snapshot&,const Camera&,const Hud&);
    RenderTime timing() const;
    bool acceleratedPixels() const;
    int width() const;
    int height() const;
    std::span<const Color> pixels() const; // 0xXXRRGGBB
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace voxics::game
